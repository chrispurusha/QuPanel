/*
 * QuPanel - looks for a mixer on this Mac's own network.
 *
 * Copyright (C) 2026 Chris Turner <chris_purusha@icloud.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
// Notes: Docs/code-notes/quFind.md - "// notes §k" refers there.

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "quFind.h"
#include "quProtocol.h"

#define AT_ONCE       (64)          // an application may have 256 files open
#define CONNECT_MS    (400)
#define LISTEN_MS     (900)
#define GOODBYE_MS    (400)
#define HOSTS_MAX     (1024)
#define SENSING       (0xFE)

static int milliseconds(void) {
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int)(((t.tv_sec % 100000) * 1000) + (t.tv_nsec / 1000000));
}

static int open_to(uint32_t address, int port) {
    struct sockaddr_in to = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port), .sin_addr.s_addr = address};
    int                s = socket(AF_INET, SOCK_STREAM, 0), on = 1;

    if (s < 0) {
        return -1;
    }
    (void)fcntl(s, F_SETFL, O_NONBLOCK);
    (void)fcntl(s, F_SETFD, FD_CLOEXEC);
    (void)setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));

    if ((connect(s, (struct sockaddr *)&to, sizeof(to)) != 0) && (errno != EINPROGRESS)) {
        close(s);
        return -1;
    }
    return s;
}

static int put(tQuFound found[QU_FOUND_MAX], int count, tQuFound one) {
    int at = one.sure ? 0 : count;

    if (count >= QU_FOUND_MAX) {
        return count;
    }
    memmove(&found[at + 1], &found[at], (size_t)(count - at) * sizeof(found[0]));
    found[at] = one;
    return count + 1;
}

// Not a reset, which the mixer takes badly: quLink notes §6
static void say_goodbye(int s) {
    int began = milliseconds();

    (void)shutdown(s, SHUT_WR);

    while ((milliseconds() - began) < GOODBYE_MS) {
        struct pollfd wait = {s, POLLIN, 0};
        uint8_t       rest[256];

        if ((poll(&wait, 1, 50) > 0) && (recv(s, rest, sizeof(rest), 0) <= 0)) {
            return;
        }
    }
}

static int try_some(const uint32_t * addresses, int count, int port, tQuFound found[QU_FOUND_MAX], int had, tQuFindStop stop, void * user) {
    struct pollfd fds[AT_ONCE];
    bool          open[AT_ONCE] = {false};
    int           began         = milliseconds();

    for (int i = 0; i < count; i++) {
        fds[i] = (struct pollfd){
            open_to(addresses[i], port), POLLOUT, 0
        };
    }

    while (!stop(user)) {
        int  since   = milliseconds() - began;
        bool waiting = false;

        for (int i = 0; i < count; i++) {
            if ((fds[i].fd >= 0) && (since >= (open[i] ? LISTEN_MS : CONNECT_MS))) {
                if (open[i]) {
                    had = put(found, had, (tQuFound){addresses[i], false});
                }
                close(fds[i].fd);
                fds[i].fd = -1;
            }
            waiting = waiting || (fds[i].fd >= 0);
        }

        if (!waiting) {
            break;
        }

        if (poll(fds, (nfds_t)count, 50) <= 0) {
            continue;
        }

        for (int i = 0; i < count; i++) {
            if ((fds[i].fd < 0) || (fds[i].revents == 0)) {
                continue;
            }

            if (!open[i]) {
                int       error  = 0;
                socklen_t length = sizeof(error);

                (void)getsockopt(fds[i].fd, SOL_SOCKET, SO_ERROR, &error, &length);

                if (error == 0) {
                    open[i]       = true;
                    fds[i].events = POLLIN;
                    continue;
                }
            } else {
                uint8_t first = 0;
                bool    spoke = (recv(fds[i].fd, &first, 1, 0) == 1) && (first == SENSING);

                had = put(found, had, (tQuFound){addresses[i], spoke});
                say_goodbye(fds[i].fd);
            }
            close(fds[i].fd);
            fds[i].fd = -1;
        }
    }

    for (int i = 0; i < count; i++) {
        if (fds[i].fd >= 0) {
            close(fds[i].fd);
        }
    }

    return had;
}

int qu_find_among(const uint32_t * addresses, int count, int port, tQuFound found[QU_FOUND_MAX], tQuFindStop stop, void * user) {
    int had = 0;

    for (int i = 0; (i < count) && !stop(user); i += AT_ONCE) {
        had = try_some(addresses + i, ((count - i) < AT_ONCE) ? (count - i) : AT_ONCE, port, found, had, stop, user);
    }

    return had;
}

// 10.x, 172.16-31.x and 192.168.x: a network of one's own
static bool is_private(uint32_t host) {
    return ((host >> 24) == 10) || ((host >> 20) == 0xAC1) || ((host >> 16) == 0xC0A8);
}

static int add_network(uint32_t own, uint32_t mask, uint32_t * hosts, int count) {
    if (~mask > 0x3FF) {                // a large one: only the part this Mac is in
        mask = 0xFFFFFF00;
    }

    for (uint32_t host = (own & mask) + 1; (host < (own | ~mask)) && (count < HOSTS_MAX); host++) {
        bool have = (host == own);

        for (int i = 0; (i < count) && !have; i++) {        // two interfaces on one network
            have = (hosts[i] == htonl(host));
        }

        if (!have) {
            hosts[count++] = htonl(host);
        }
    }

    return count;
}

int qu_find(tQuFound found[QU_FOUND_MAX], tQuFindStop stop, void * user) {
    struct ifaddrs * all   = NULL;
    uint32_t *       hosts = calloc(HOSTS_MAX, sizeof(*hosts));
    int              count = 0;

    if ((hosts == NULL) || (getifaddrs(&all) != 0)) {
        free(hosts);
        return 0;
    }

    for (const struct ifaddrs * each = all; each != NULL; each = each->ifa_next) {
        const unsigned int wanted = IFF_UP | IFF_RUNNING | IFF_BROADCAST;       // no tunnels

        if ((each->ifa_addr != NULL) && (each->ifa_netmask != NULL) && (each->ifa_addr->sa_family == AF_INET) && ((each->ifa_flags & wanted) == wanted)) {
            struct sockaddr_in own, mask;

            memcpy(&own, each->ifa_addr, sizeof(own));
            memcpy(&mask, each->ifa_netmask, sizeof(mask));

            if (is_private(ntohl(own.sin_addr.s_addr))) {
                count = add_network(ntohl(own.sin_addr.s_addr), ntohl(mask.sin_addr.s_addr), hosts, count);
            }
        }
    }

    freeifaddrs(all);
    count = qu_find_among(hosts, count, QU_PORT, found, stop, user);
    free(hosts);
    return count;
}

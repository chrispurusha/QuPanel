/*
 * QuPanel - the few network calls that differ between systems.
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
// Notes: Docs/code-notes/quNet.md - "// notes §k" refers there.

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>

#include "quNet.h"

#if defined (_WIN32)

#define POLL_MOST    (128)

static pthread_once_t gOnce = PTHREAD_ONCE_INIT;
static bool           gReady;

static void start(void) {
    WSADATA about;

    gReady = WSAStartup(MAKEWORD(2, 2), &about) == 0;
}

bool qu_net_start(void) {
    (void)pthread_once(&gOnce, start);
    return gReady;
}

static int as_errno(int error) {
    switch (error) {
        case 0:               return 0;

        case WSAEWOULDBLOCK:  return EAGAIN;

        case WSAEINPROGRESS:  return EINPROGRESS;

        case WSAECONNREFUSED: return ECONNREFUSED;

        case WSAECONNRESET:   return ECONNRESET;

        case WSAEINTR:        return EINTR;

        case WSAETIMEDOUT:    return ETIMEDOUT;

        default:              return EIO;
    }
}

void qu_net_set_up(int socket) {
    u_long yes = 1;
    BOOL   on  = TRUE;

    (void)ioctlsocket((SOCKET)socket, FIONBIO, &yes);
    (void)SetHandleInformation((HANDLE)(intptr_t)socket, HANDLE_FLAG_INHERIT, 0);
    (void)setsockopt((SOCKET)socket, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof(on));
}

static int number_of(SOCKET s) {
    return (s == INVALID_SOCKET) ? -1 : (int)s;
}

int qu_net_open(void) {
    int s = qu_net_start() ? number_of(socket(AF_INET, SOCK_STREAM, 0)) : -1;

    if (s >= 0) {
        qu_net_set_up(s);
    }
    return s;
}

int qu_net_connect(int socket, const struct sockaddr * to, socklen_t length) {
    if (connect((SOCKET)socket, to, length) == 0) {
        return 0;
    }
    int error = WSAGetLastError();

    return (error == WSAEWOULDBLOCK) ? EINPROGRESS : as_errno(error);
}

int qu_net_failure(int socket) {
    int error = 0, length = sizeof(error);

    (void)getsockopt((SOCKET)socket, SOL_SOCKET, SO_ERROR, (char *)&error, &length);
    return as_errno(error);
}

// Not SO_REUSEADDR, which on Windows lets another program take the port over
bool qu_net_listen(int socket, const struct sockaddr_in * at, int waiting) {
    BOOL on = TRUE;

    (void)setsockopt((SOCKET)socket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&on, sizeof(on));
    return (bind((SOCKET)socket, (const struct sockaddr *)at, sizeof(*at)) == 0) && (listen((SOCKET)socket, waiting) == 0);
}

int qu_net_accept(int socket) {
    return number_of(accept((SOCKET)socket, NULL, NULL));
}

ssize_t qu_net_send(int socket, const void * bytes, size_t length) {
    return send((SOCKET)socket, bytes, (int)length, 0);
}

ssize_t qu_net_recv(int socket, void * bytes, size_t length) {
    return recv((SOCKET)socket, bytes, (int)length, 0);
}

bool qu_net_would_wait(void) {
    int error = as_errno(WSAGetLastError());

    return (error == EAGAIN) || (error == EINTR);
}

bool qu_net_half_close(int socket) {
    return shutdown((SOCKET)socket, SD_SEND) == 0;
}

void qu_net_close(int socket) {
    (void)closesocket((SOCKET)socket);
}

// Those below 0 are kept from Windows, which would answer for them at once
int qu_net_poll(tQuPoll * fds, int count, int milliseconds) {
    WSAPOLLFD asked[POLL_MOST];
    int       which[POLL_MOST], n = 0;

    for (int i = 0; i < count; i++) {
        fds[i].revents = 0;

        if ((fds[i].fd >= 0) && (n < POLL_MOST)) {
            asked[n]   = (WSAPOLLFD){
                (SOCKET)fds[i].fd, fds[i].events, 0
            };
            which[n++] = i;
        }
    }

    if (n == 0) {
        Sleep((DWORD)milliseconds);
        return 0;
    }
    int       answered = WSAPoll(asked, (ULONG)n, milliseconds);

    for (int i = 0; (answered > 0) && (i < n); i++) {
        fds[which[i]].revents = asked[i].revents;
    }

    return answered;
}

// No pipe can be polled here: a socket that talks to itself
bool qu_net_wake_open(int wake[2]) {
    struct sockaddr_in at     = {.sin_family = AF_INET};
    int                length = sizeof(at);
    int                s      = qu_net_start() ? number_of(socket(AF_INET, SOCK_DGRAM, 0)) : -1;
    u_long             yes    = 1;

    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    wake[0]            = wake[1] = s;

    if (s < 0) {
        return false;
    }

    if (  (bind((SOCKET)s, (struct sockaddr *)&at, sizeof(at)) != 0) || (getsockname((SOCKET)s, (struct sockaddr *)&at, &length) != 0)
       || (connect((SOCKET)s, (struct sockaddr *)&at, sizeof(at)) != 0)) {
        qu_net_close(s);
        return false;
    }
    (void)ioctlsocket((SOCKET)s, FIONBIO, &yes);
    (void)SetHandleInformation((HANDLE)(intptr_t)s, HANDLE_FLAG_INHERIT, 0);
    return true;
}

void qu_net_wake(const int wake[2]) {
    (void)send((SOCKET)wake[1], "", 1, 0);
}

void qu_net_wake_clear(const int wake[2]) {
    char byte[8];

    while (recv((SOCKET)wake[0], byte, sizeof(byte), 0) > 0) {
    }
}

void qu_net_wake_close(const int wake[2]) {
    qu_net_close(wake[0]);
}

int qu_net_networks(tQuNetwork * out, int most) {
    INTERFACE_INFO all[64];
    DWORD          bytes = 0;
    int            count = 0, s = qu_net_open();

    if (s < 0) {
        return 0;
    }

    if (WSAIoctl((SOCKET)s, SIO_GET_INTERFACE_LIST, NULL, 0, all, sizeof(all), &bytes, NULL, NULL) != 0) {
        bytes = 0;
    }
    qu_net_close(s);

    for (size_t i = 0; (i < (bytes / sizeof(all[0]))) && (count < most); i++) {
        const u_long wanted = IFF_UP | IFF_BROADCAST;

        if (((all[i].iiFlags & wanted) == wanted) && ((all[i].iiFlags & (IFF_LOOPBACK | IFF_POINTTOPOINT)) == 0) && (all[i].iiAddress.Address.sa_family == AF_INET)) {
            out[count++] = (tQuNetwork){
                ntohl(all[i].iiAddress.AddressIn.sin_addr.s_addr), ntohl(all[i].iiNetmask.AddressIn.sin_addr.s_addr)
            };
        }
    }

    return count;
}

#else

#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/tcp.h>

#if !defined (MSG_NOSIGNAL)
#define MSG_NOSIGNAL    (0)     // the Mac has SO_NOSIGPIPE
#endif

bool qu_net_start(void) {
    return true;
}

void qu_net_set_up(int socket) {
    int on = 1;

    (void)fcntl(socket, F_SETFL, fcntl(socket, F_GETFL, 0) | O_NONBLOCK);
    (void)fcntl(socket, F_SETFD, FD_CLOEXEC);
#if defined (SO_NOSIGPIPE)
    (void)setsockopt(socket, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
    (void)setsockopt(socket, IPPROTO_TCP, TCP_NODELAY, &on, sizeof(on));
}

int qu_net_open(void) {
    int s = socket(AF_INET, SOCK_STREAM, 0);

    if (s >= 0) {
        qu_net_set_up(s);
    }
    return s;
}

int qu_net_connect(int socket, const struct sockaddr * to, socklen_t length) {
    return (connect(socket, to, length) == 0) ? 0 : errno;
}

int qu_net_failure(int socket) {
    int       error  = 0;
    socklen_t length = sizeof(error);

    (void)getsockopt(socket, SOL_SOCKET, SO_ERROR, &error, &length);
    return error;
}

bool qu_net_listen(int socket, const struct sockaddr_in * at, int waiting) {
    int on = 1;

    (void)setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    return (bind(socket, (const struct sockaddr *)at, sizeof(*at)) == 0) && (listen(socket, waiting) == 0);
}

int qu_net_accept(int socket) {
    return accept(socket, NULL, NULL);
}

ssize_t qu_net_send(int socket, const void * bytes, size_t length) {
    return send(socket, bytes, length, MSG_NOSIGNAL);
}

ssize_t qu_net_recv(int socket, void * bytes, size_t length) {
    return recv(socket, bytes, length, 0);
}

bool qu_net_would_wait(void) {
    return (errno == EAGAIN) || (errno == EWOULDBLOCK) || (errno == EINTR);
}

bool qu_net_half_close(int socket) {
    return shutdown(socket, SHUT_WR) == 0;
}

void qu_net_close(int socket) {
    (void)close(socket);
}

int qu_net_poll(tQuPoll * fds, int count, int milliseconds) {
    return poll(fds, (nfds_t)count, milliseconds);
}

bool qu_net_wake_open(int wake[2]) {
    if (pipe(wake) != 0) {
        return false;
    }

    for (int i = 0; i < 2; i++) {
        (void)fcntl(wake[i], F_SETFL, O_NONBLOCK);
        (void)fcntl(wake[i], F_SETFD, FD_CLOEXEC);
    }

    return true;
}

void qu_net_wake(const int wake[2]) {
    (void)!write(wake[1], "", 1);
}

void qu_net_wake_clear(const int wake[2]) {
    char bytes[64];

    while (read(wake[0], bytes, sizeof(bytes)) > 0) {
    }
}

void qu_net_wake_close(const int wake[2]) {
    (void)close(wake[0]);
    (void)close(wake[1]);
}

int qu_net_networks(tQuNetwork * out, int most) {
    struct ifaddrs * all   = NULL;
    int              count = 0;

    if (getifaddrs(&all) != 0) {
        return 0;
    }

    for (const struct ifaddrs * each = all; (each != NULL) && (count < most); each = each->ifa_next) {
        const unsigned int wanted = IFF_UP | IFF_RUNNING | IFF_BROADCAST;

        if ((each->ifa_addr != NULL) && (each->ifa_netmask != NULL) && (each->ifa_addr->sa_family == AF_INET) && ((each->ifa_flags & wanted) == wanted)) {
            struct sockaddr_in own, mask;

            memcpy(&own, each->ifa_addr, sizeof(own));
            memcpy(&mask, each->ifa_netmask, sizeof(mask));
            out[count++] = (tQuNetwork){
                ntohl(own.sin_addr.s_addr), ntohl(mask.sin_addr.s_addr)
            };
        }
    }

    freeifaddrs(all);
    return count;
}

#endif

void qu_name_thread(const char * name) {
#if defined (__APPLE__)
    pthread_setname_np(name);
#else
    (void)pthread_setname_np(pthread_self(), name);
#endif
}

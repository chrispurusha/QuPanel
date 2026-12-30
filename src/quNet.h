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

#ifndef QU_NET_H
#define QU_NET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if defined (_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <sys/types.h>

typedef struct {
    int   fd;                               // below 0: passed over
    short events, revents;
} tQuPoll;
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>

typedef struct pollfd tQuPoll;
#endif

// Errors are errno's numbers everywhere. A socket is an int everywhere: notes §1
bool qu_net_start(void);                                                      // before any other; as often as wanted
int qu_net_open(void);                                                        // TCP, never waits, never raises a signal; -1 none
void qu_net_set_up(int socket);                                               // the same for one that came by accept()
int qu_net_connect(int socket, const struct sockaddr * to, socklen_t length); // 0, EINPROGRESS or what went wrong
int qu_net_failure(int socket);                                               // how a connect that was in progress ended, 0 well
bool qu_net_listen(int socket, const struct sockaddr_in * at, int waiting);
int qu_net_accept(int socket);
ssize_t qu_net_send(int socket, const void * bytes, size_t length);
ssize_t qu_net_recv(int socket, void * bytes, size_t length);
bool qu_net_would_wait(void);               // the last send or recv only had nothing to do yet
bool qu_net_half_close(int socket);         // no more from here; the other end can still speak
void qu_net_close(int socket);
int qu_net_poll(tQuPoll * fds, int count, int milliseconds);

// Something to put in a poll that another thread can wake: notes §2
bool qu_net_wake_open(int wake[2]);
void qu_net_wake(const int wake[2]);
void qu_net_wake_clear(const int wake[2]);
void qu_net_wake_close(const int wake[2]);

// The networks this computer is on, tunnels left out. How many
typedef struct {
    uint32_t own, mask;                     // the host's byte order
} tQuNetwork;
int qu_net_networks(tQuNetwork * out, int most);

void qu_name_thread(const char * name);     // the one that calls

#endif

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

#ifndef QU_FIND_H
#define QU_FIND_H

#include <stdbool.h>
#include <stdint.h>

#define QU_FOUND_MAX    (8)

typedef struct {
    uint32_t address;       // IPv4, the network's byte order
    bool     sure;          // it spoke as a Qu does; otherwise its port is open and it said nothing
} tQuFound;

typedef bool (*tQuFindStop)(void * user);

// notes §1. Says nothing to anyone: it opens the port, listens and hangs up. How many, the sure ones first
int qu_find(tQuFound found[QU_FOUND_MAX], tQuFindStop stop, void * user);
int qu_find_among(const uint32_t * addresses, int count, int port, tQuFound found[QU_FOUND_MAX], tQuFindStop stop, void * user);

#endif

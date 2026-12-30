/*
 * QuPanel - what every window in this process shares.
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
// Notes: Docs/code-notes/quLog.md - "// notes §k" refers there.

#ifndef QU_LOG_H
#define QU_LOG_H

#include "quProtocol.h"

// What passes between here and the mixer, in a text file, when the user asks for it. No names in it: notes §1. Any thread
bool qu_log_start(const char * path, const char * about);      // about: its first line
void qu_log_stop(void);
bool qu_log_on(void);
void qu_log(const char * format, ...) __attribute__((format(printf, 1, 2)));
void qu_log_event(const char * way, const tQuEvent * event);            // "in" or "out"
void qu_log_sent(const uint8_t * bytes, size_t length);                 // the same from what was written

#endif

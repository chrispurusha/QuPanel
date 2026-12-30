/*
 * QuPanel - the few file calls that differ between systems. Paths are UTF-8.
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
// Notes: Docs/code-notes/quPlatform.md - "// notes §k" refers there.


#ifndef QU_FILES_H
#define QU_FILES_H

#include <stdbool.h>
#include <stdio.h>
#include <time.h>

FILE * qu_file_open(const char * path, const char * mode);                                         // "r" or "w", never with other line ends
bool qu_file_settle(FILE * f);                                                                     // onto the disk, not only on its way
bool qu_file_move(const char * from, const char * to);                                             // over what is there
void qu_file_remove(const char * path);
bool qu_file_when(const char * path, time_t * when);                                               // false: there is none
bool qu_folder_make(const char * path);                                                            // and those above it; true if it is there
void qu_folder_each(const char * path, bool (*each)(void * user, const char * name), void * user); // until each says false

#endif

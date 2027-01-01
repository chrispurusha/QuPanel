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
// Notes: Docs/code-notes/quApp.md - "// notes §k" refers there.

#ifndef QU_APP_H
#define QU_APP_H

#include "quLink.h"

// One connection for the process, however many windows: notes §1. Main thread
tQuLink * qu_link(void);
#define gModel    (qu_link_model(qu_link()))

bool qu_app_start(const char * prefsName); // false: no memory or no thread for it, and nothing here can be used
void qu_app_end(void);
void qu_app_shown(bool shown);             // a window opened or closed: the mixer is called while there is one
void qu_app_turn_connection(void);         // the Connect button
bool qu_app_connected_wanted(void);
void qu_app_tick(void);                    // each frame: what is worth remembering
void qu_app_set_locked(bool locked);
void qu_app_turn_tooltips(void);
void qu_app_keep_tooltips(void);           // after the ? key turned them
bool qu_app_log_start(const char * path);  // quLog notes §1
void qu_app_status(char * out, size_t length);

#endif

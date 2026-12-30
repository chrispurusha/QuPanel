/*
 * QuPanel - a mixer in software, for the tests.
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
// Notes: Docs/code-notes/tests.md - "// notes §k" refers there.

#ifndef QU_PRETEND_H
#define QU_PRETEND_H

#include "quModel.h"

typedef struct tQuPretend tQuPretend;

// Replays a saved state, takes edits, sends meters. On 127.0.0.1 only; port 0 picks one
tQuPretend * qu_pretend_new(const char * stateFile, int port);
void qu_pretend_free(tQuPretend * mixer);
int qu_pretend_port(const tQuPretend * mixer);
const tQuModel * qu_pretend_model(const tQuPretend * mixer);

int qu_pretend_edits(const tQuPretend * mixer);                                 // messages that would have changed a real one
int qu_pretend_requests(const tQuPretend * mixer);                              // for the state
int qu_pretend_wrong(const tQuPretend * mixer);                                 // messages a Qu would not know, or that must never be sent
int qu_pretend_callers(const tQuPretend * mixer);                               // connections taken so far
int qu_pretend_scene(const tQuPretend * mixer);                                 // the last asked for, -1 none

void qu_pretend_send(tQuPretend * mixer, const uint8_t * bytes, size_t length); // as when somebody moves a fader
void qu_pretend_mute(tQuPretend * mixer, bool silent);                          // stops saying anything, the connection stays
void qu_pretend_hang_up(tQuPretend * mixer);

#endif

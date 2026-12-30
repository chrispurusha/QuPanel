/*
 * QuPanel - runs a list of presses for tests; not in the application.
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

#ifndef QU_SCRIPT_H
#define QU_SCRIPT_H

#include <stdbool.h>
#include <stddef.h>

#include "synthlibPanelView.h"

// Lines of $QUPANEL_SCRIPT, one a tick: notes §2
void qu_script_start(void);
void qu_script_tick(void);
void qu_script_pick(void * menu);                                       // an NSMenu: presses what `choose` named
bool qu_script_answer(const char * title, char * text, size_t length);  // to a question, as `answer` said
bool qu_script_mouse_down(void);
const tSynthLibPanel * qu_script_panel(void);

#endif

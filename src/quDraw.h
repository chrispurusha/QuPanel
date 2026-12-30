/*
 * QuPanel - the window.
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
// Notes: Docs/code-notes/quDraw.md - "// notes §k" refers there.

#ifndef QU_DRAW_H
#define QU_DRAW_H

#include "quAutomation.h"
#include "synthlibPanelView.h"

#define QU_WINDOW_W    (1280.0)
#define QU_WINDOW_H    (800.0)

void * qu_window_new(void);                                                                        // the user of gQuPanel
void qu_window_free(void * ui);
void qu_window_automates(void * ui, tQuAutomation * automation);                                   // NULL: it has gone

void qu_automation_name(const tQuAutomation * automation, int control, char * out, size_t length); // "Ch 1 Fader", or "Control 1"
void qu_automation_text(int channel, int id, int value, char * out, size_t length);

void qu_ask_address(void);
void qu_ask_find(void);
void qu_turn_log(void);              // the Log button
void qu_library_save(void);

extern const tSynthLibPanel gQuPanel;

#endif

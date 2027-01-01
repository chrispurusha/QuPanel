/*
 * QuPanel - questions, help and the zoom sizes, drawn in the panel itself: Windows and Linux. notes §4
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

#ifndef QU_SHEET_H
#define QU_SHEET_H

#include <stdbool.h>

#if defined (__APPLE__)

// The Mac has its own alerts and menus
static inline void qu_sheet_draw(void) {
}

static inline bool qu_sheet_up(void) {
    return false;
}

static inline bool qu_sheet_press(double x, double y) {
    (void)x;
    (void)y;
    return false;
}

static inline bool qu_sheet_key(int key, unsigned int codepoint) {
    (void)key;
    (void)codepoint;
    return false;
}

static inline void qu_sheet_forget(const void * ui) {
    (void)ui;
}
#else
void qu_sheet_draw(void);                // over everything, last
bool qu_sheet_up(void);                  // one is open in the window being drawn
bool qu_sheet_press(double x, double y); // true: a sheet is open here, and nothing under it is pressed
bool qu_sheet_key(int key, unsigned int codepoint);
void qu_sheet_forget(const void * ui);   // its window goes
#endif

#endif

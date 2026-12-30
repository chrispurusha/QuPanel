/*
 * QuPanel - what is asked of the Mac.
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

#ifndef QU_PLATFORM_H
#define QU_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>

#if defined (__APPLE__)
#define QU_THIS          "this Mac"
#define QU_BIN           "Trash"
#define QU_BIN_BUTTON    "Trash..."
#elif defined (_WIN32)
#define QU_THIS          "this PC"
#define QU_BIN           "Recycle Bin"
#define QU_BIN_BUTTON    "Delete..."
#else
#define QU_THIS          "this computer"
#define QU_BIN           "Trash"
#define QU_BIN_BUTTON    "Trash..."
#endif

extern const char *const gQuHelp;

// Each answers later, on the main thread, and not at all when it is refused
void qu_ask(const char * title, const char * message, const char * button, void (*done)(int what), int what);
void qu_ask_text(const char * title, const char * message, const char * now, void (*done)(int what, const char * text), int what);
void qu_show_help(void);
bool qu_library_folder(char * out, size_t length);      // made if need be
void qu_show_library(void);
bool qu_log_path(char * out, size_t length);            // a new one, dated
void qu_show_file(const char * path);
const char * qu_system(void);                           // "macOS 14.1"
bool qu_trash(const char * path);
bool qu_mouse_down(void);
double qu_seconds(void);

// notes §1: the window's size in percent. The application and the plug-in each say how it is set; ui names the window
void qu_choose_zoom(void * ui);
int qu_zoom(void * ui);
#if !defined (__APPLE__)
void qu_screen(void * view, double * width, double * height);       // what there is room for, in pixels
double qu_screen_scale(void * view);                                // pixels for each of the drawing's, 0 not known
void qu_linux_scale(double scale);                                  // the application says; a plug-in's DAW does the scaling
#endif
void qu_zoom_with(void * (*viewOf)(void * ui), bool (*resize)(void * ui, double width, double height));

#endif

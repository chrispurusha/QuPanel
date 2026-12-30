/*
 * QuPanel - what is asked of Linux.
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

#if defined (__linux__)

#include <X11/Xlib.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "quDraw.h"
#include "quFiles.h"
#include "quPlatform.h"
#include "synthlibUpdateLinux.h"
#include "synthlibViewX11.h"

#define APP_NAME      "QuPanel"
#define PATH_BYTES    (1200)

// The desktop's folder of that kind, as its environment or its habit has it
static bool base_folder(const char * variable, const char * habit, char * out, size_t length) {
    const char * given = getenv(variable), * home = getenv("HOME");

    if ((given != NULL) && (given[0] == '/')) {
        return snprintf(out, length, "%s", given) < (int)length;
    }
    return (home != NULL) && (snprintf(out, length, "%s/%s", home, habit) < (int)length);
}

static bool folder_in(const char * variable, const char * habit, const char * within, char * out, size_t length) {
    char base[PATH_BYTES];

#if defined (QU_TEST)
    const char * given = getenv("QUPANEL_FOLDER");          // tests keep theirs apart

    if (given != NULL) {
        return (snprintf(out, length, "%s", given) < (int)length) && qu_folder_make(out);
    }
    return base_folder(variable, habit, base, sizeof(base)) && (snprintf(out, length, "%s/" APP_NAME "Test%s", base, within) < (int)length) && qu_folder_make(out);
#else
    return base_folder(variable, habit, base, sizeof(base)) && (snprintf(out, length, "%s/" APP_NAME "%s", base, within) < (int)length) && qu_folder_make(out);
#endif
}

bool qu_library_folder(char * out, size_t length) {
    return folder_in("XDG_DATA_HOME", ".local/share", "/Library", out, length);
}

static void show(const char * path) {
    const char * argv[] = {"setsid", "-f", "xdg-open", path, NULL};

    (void)synthlib_linux_run(argv, NULL, 0, NULL, 0);
}

void qu_show_library(void) {
    char folder[PATH_BYTES];

    if (qu_library_folder(folder, sizeof(folder))) {
        show(folder);
    }
}

bool qu_log_path(char * out, size_t length) {
    char      folder[PATH_BYTES], when[32];
    time_t    now = time(NULL);
    struct tm parts;

    if (!folder_in("XDG_STATE_HOME", ".local/state", "", folder, sizeof(folder))) {
        return false;
    }
    (void)localtime_r(&now, &parts);
    (void)strftime(when, sizeof(when), "%Y-%m-%d %H.%M.%S", &parts);
    return snprintf(out, length, "%s/QuPanel %s.txt", folder, when) < (int)length;
}

// No desktop agrees on how to point one file out: its folder
void qu_show_file(const char * path) {
    char   folder[PATH_BYTES];
    char * slash;

    snprintf(folder, sizeof(folder), "%s", path);
    slash = strrchr(folder, '/');

    if (slash != NULL) {
        *slash = '\0';
        show(folder);
    }
}

const char * qu_system(void) {
    static char text[96] = "Linux";
    char        line[200];
    FILE *      f        = fopen("/etc/os-release", "r");

    while ((f != NULL) && (fgets(line, sizeof(line), f) != NULL)) {
        if (sscanf(line, "PRETTY_NAME=\"%80[^\"\n]", line) == 1) {
            snprintf(text, sizeof(text), "Linux, %.80s", line);
        }
    }

    if (f != NULL) {
        (void)fclose(f);
    }
    return text;
}

// notes §5: the desktop's Trash, as freedesktop.org describes it
bool qu_trash(const char * path) {
    char         trash[PATH_BYTES], part[PATH_BYTES + 200], note[PATH_BYTES + 200], when[32];
    const char * slash = strrchr(path, '/');
    char         name[160];
    time_t       now   = time(NULL), there;
    struct tm    parts;

    if ((slash == NULL) || (path[0] != '/') || !base_folder("XDG_DATA_HOME", ".local/share", trash, sizeof(trash) - 20)) {
        return false;
    }
    strcat(trash, "/Trash");

    for (int i = 0; ; i++) {
        snprintf(name, sizeof(name), (i == 0) ? "%.140s" : "%.140s.%d", slash + 1, i);
        snprintf(part, sizeof(part), "%s/files", trash);
        snprintf(note, sizeof(note), "%s/info", trash);

        if ((i > 999) || !qu_folder_make(part) || !qu_folder_make(note)) {
            return false;
        }
        snprintf(part, sizeof(part), "%s/files/%s", trash, name);
        snprintf(note, sizeof(note), "%s/info/%s.trashinfo", trash, name);

        if (!qu_file_when(part, &there) && !qu_file_when(note, &there)) {
            break;
        }
    }

    FILE *       f     = fopen(note, "wx");

    if (f == NULL) {
        return false;
    }
    (void)localtime_r(&now, &parts);
    (void)strftime(when, sizeof(when), "%Y-%m-%dT%H:%M:%S", &parts);
    fprintf(f, "[Trash Info]\nPath=");

    for (const unsigned char * p = (const unsigned char *)path; *p != '\0'; p++) {
        bool plain = ((*p >= '0') && (*p <= '9')) || ((*p >= 'A') && (*p <= 'Z')) || ((*p >= 'a') && (*p <= 'z')) || (strchr("/-_.~", *p) != NULL);

        fprintf(f, plain ? "%c" : "%%%02X", *p);
    }

    fprintf(f, "\nDeletionDate=%s\n", when);

    if ((fclose(f) == 0) && qu_file_move(path, part)) {
        return true;
    }
    qu_file_remove(note);
    return false;
}

// X11 gives the release to the window that had the press, wherever it happens
bool qu_mouse_down(void) {
    return true;
}

double qu_seconds(void) {
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + ((double)t.tv_nsec / 1.0e9);
}

void qu_screen(void * view, double * width, double * height) {
    Display * display = XOpenDisplay(NULL);

    (void)view;
    *width = *height = 1.0e6;

    if (display != NULL) {
        *width  = DisplayWidth(display, DefaultScreen(display));
        *height = DisplayHeight(display, DefaultScreen(display)) * 0.93;    // less a panel and a title
        XCloseDisplay(display);
    }
}

static double gScale;

void qu_linux_scale(double scale) {
    gScale = scale;
}

double qu_screen_scale(void * view) {
    (void)view;
    return gScale;
}

#endif // __linux__

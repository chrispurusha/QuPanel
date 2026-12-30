/*
 * QuPanel - the application's window on Linux.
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
#include <X11/Xresource.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "prefs.h"
#include "quApp.h"
#include "quDraw.h"
#include "quPlatform.h"
#include "synthlibGlobals.h"
#include "synthlibPanelView.h"
#include "synthlibViewX11.h"

#define APP_NAME      "QuPanel"
#define FRAME_MS      (33)
#define ICON_SIDE     (64)
#define PREF_WIDTH    "windowWidth"         // of the drawing, in its own units

#if defined (QU_TEST)
#define PREFS         "QuPanelTest"
#else
#define PREFS         "QuPanel"
#endif

__asm__ (".section .rodata\n"
         ".balign 4\n"
         "qu_icon_pixels:\n"
         ".incbin \"" QU_ICON_FILE "\"\n"
         ".previous\n");

extern const unsigned        qu_icon_pixels[ICON_SIDE * ICON_SIDE] __attribute__((visibility("hidden"))); // ARGB

static Display *             gDisplay;
static Window                gWindow;
static Window                gHolder;     // the view's own: a window as wide as the view may be, in the middle of the other
static tSynthLibViewX11 *    gView;
static double                gScale = 1.0;
static int                   gWidth;
static volatile sig_atomic_t gEnding;

static void end_asked(int signal) {       // from outside: still a proper goodbye to the mixer
    (void)signal;
    gEnding = 1;
}

static long now_ms(void) {
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec * 1000L) + (t.tv_nsec / 1000000L);
}

// What the desktop scales everything by, for a dense screen
static double desktop_scale(void) {
    const char * text  = XResourceManagerString(gDisplay);
    double       dpi   = 96.0;
    char *       kind  = NULL;
    XrmValue     value = {0};

    XrmInitialize();

    XrmDatabase  all   = (text != NULL) ? XrmGetStringDatabase(text) : NULL;

    if ((all != NULL) && XrmGetResource(all, "Xft.dpi", "Xft.Dpi", &kind, &value) && (value.addr != NULL)) {
        dpi = atof(value.addr);
    }

    if (all != NULL) {
        XrmDestroyDatabase(all);
    }
    return ((dpi >= 96.0) && (dpi <= 384.0)) ? (dpi / 96.0) : 1.0;
}

// The drawing as large as fits, in the middle: a maximised window is another shape
static void place_view(int width, int height) {
    int w = (int)(height * (QU_WINDOW_W / QU_WINDOW_H));

    w      = (w < width) ? w : width;

    int h = (int)(w * (QU_WINDOW_H / QU_WINDOW_W));

    gWidth = width;

    if ((w > 0) && (h > 0)) {
        XMoveResizeWindow(gDisplay, gHolder, (width - w) / 2, (height - h) / 2, (unsigned)w, (unsigned)h);
        XSync(gDisplay, False);

        if (gView != NULL) {
            gView->resize(gView->self, w, h);
        }
    }
}

static bool resize_window(void * ui, double width, double height) {
    (void)ui;
    XResizeWindow(gDisplay, gWindow, (unsigned)(width * gScale), (unsigned)(height * gScale));
    XFlush(gDisplay);
    return true;
}

static void name_window(Atom deleteWindow) {
    static long icon[2 + (ICON_SIDE * ICON_SIDE)] = {ICON_SIDE, ICON_SIDE};    // longs, whatever their size: X's rule
    XSizeHints  size                              = {.flags = PMinSize | PAspect};
    XClassHint  class                             = {.res_name = (char *)APP_NAME, .res_class = (char *)APP_NAME};

    size.min_width    = (int)(QU_WINDOW_W * gScale * 0.5);
    size.min_height   = (int)(QU_WINDOW_H * gScale * 0.5);
    size.min_aspect.x = (int)QU_WINDOW_W;
    size.min_aspect.y = (int)QU_WINDOW_H;
    size.max_aspect   = size.min_aspect;
    XStoreName(gDisplay, gWindow, APP_NAME);
    XSetWMNormalHints(gDisplay, gWindow, &size);
    XSetClassHint(gDisplay, gWindow, &class);
    XSetWMProtocols(gDisplay, gWindow, &deleteWindow, 1);

    for (int i = 0; i < ICON_SIDE * ICON_SIDE; i++) {
        icon[2 + i] = (long)qu_icon_pixels[i];
    }

    XChangeProperty(gDisplay, gWindow, XInternAtom(gDisplay, "_NET_WM_ICON", False), XA_CARDINAL, 32, PropModeReplace,
                    (const unsigned char *)icon, 2 + (ICON_SIDE * ICON_SIDE));
}

static bool open_window(Atom deleteWindow, void * ui) {
    int    screen = DefaultScreen(gDisplay);
    double wide = DisplayWidth(gDisplay, screen) * 0.95, high = DisplayHeight(gDisplay, screen) * 0.88;
    double most   = (wide < (high * QU_WINDOW_W / QU_WINDOW_H)) ? wide : (high * QU_WINDOW_W / QU_WINDOW_H);
    double w      = (double)prefs_get_int(PREF_WIDTH, (long)QU_WINDOW_W);

    // As it was left, or as large as the screen has room for
    gScale  = desktop_scale();
    qu_linux_scale(gScale);
    w       = ((w >= (QU_WINDOW_W * 0.5)) ? w : (QU_WINDOW_W * 0.5)) * gScale;
    w       = (w < most) ? w : most;
    gWidth  = (int)w;

    int    h      = (int)(w * QU_WINDOW_H / QU_WINDOW_W);

    gWindow = XCreateSimpleWindow(gDisplay, RootWindow(gDisplay, screen), 0, 0, (unsigned)gWidth, (unsigned)h, 0, 0, BlackPixel(gDisplay, screen));
    gHolder = XCreateSimpleWindow(gDisplay, gWindow, 0, 0, (unsigned)gWidth, (unsigned)h, 0, 0, BlackPixel(gDisplay, screen));
    name_window(deleteWindow);
    XSelectInput(gDisplay, gWindow, StructureNotifyMask);
    XMapWindow(gDisplay, gHolder);
    XSync(gDisplay, False);    // the view has a connection of its own, and must find them there
    gView   = (tSynthLibViewX11 *)synthlib_panel_view_create(&gQuPanel, ui, gWidth, h);

    if (gView == NULL) {
        return false;
    }
    gView->attach(gView->self, gHolder);
    XMapWindow(gDisplay, gWindow);
    XFlush(gDisplay);
    return true;
}

int main(void) {
    bool   quit         = false;
    long   next         = 0;
    void * ui;

    gDisplay = XOpenDisplay(NULL);

    if (gDisplay == NULL) {
        fputs("No X display: this needs X11, or a Wayland desktop with XWayland.\n", stderr);
        return 1;
    }
    ui       = qu_app_start(PREFS) ? qu_window_new() : NULL;

    if (ui == NULL) {
        fputs("QuPanel could not start: out of memory.\n", stderr);
        return 1;
    }
    Atom   deleteWindow = XInternAtom(gDisplay, "WM_DELETE_WINDOW", False);

    if (!open_window(deleteWindow, ui)) {
        fputs("The window could not be drawn: this needs OpenGL.\n", stderr);
        qu_app_end();
        return 1;
    }
    signal(SIGTERM, end_asked);
    signal(SIGINT, end_asked);
    signal(SIGHUP, end_asked);
    qu_zoom_with(NULL, resize_window);
    qu_app_shown(true);

    while (!quit && (gEnding == 0)) {
        struct pollfd both[2] = {{ConnectionNumber(gDisplay), POLLIN, 0}, {gView->fd, POLLIN, 0}};
        long          wait    = next - now_ms();

        if (XPending(gDisplay) == 0) {
            (void)poll(both, 2, (wait > 0) ? (int)wait : 0);
        }

        while (XPending(gDisplay) > 0) {
            XEvent event;

            XNextEvent(gDisplay, &event);

            if ((event.type == ConfigureNotify) && (event.xconfigure.window == gWindow)) {
                while (XCheckTypedWindowEvent(gDisplay, gWindow, ConfigureNotify, &event)) {      // only the last of a drag's
                }
                place_view(event.xconfigure.width, event.xconfigure.height);
            } else if ((event.type == ClientMessage) && ((Atom)event.xclient.data.l[0] == deleteWindow)) {
                quit = true;
            }
        }

        if (now_ms() < next) {
            gView->dispatch(gView->self);
            continue;
        }
        next = now_ms() + FRAME_MS;
        gView->tick(gView->self);
    }
    prefs_set_int(PREF_WIDTH, (long)(gWidth / gScale));
    qu_app_end();                       // the mixer's one connection is let go at once
    gView->destroy(gView->self);
    XDestroyWindow(gDisplay, gWindow);
    XCloseDisplay(gDisplay);
    return 0;
}

#endif // __linux__

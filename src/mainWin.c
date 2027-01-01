/*
 * QuPanel - the application's window on Windows.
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

#if defined (_WIN32)

#include <windows.h>
#include <stdlib.h>

#include "prefs.h"
#include "quApp.h"
#include "quDraw.h"
#include "quLog.h"
#include "quPlatform.h"
#include "synthlibGlobals.h"
#include "synthlibPanelView.h"
#include "synthlibUpdate.h"
#include "tooltip.h"

#define APP_WIDE      L"QuPanel"
#define PREF_WIDTH    "windowWidth"         // of the drawing, in its own units

#if defined (QU_TEST)
#define PREFS         "QuPanelTest"
#else
#define PREFS         "QuPanel"
#endif

enum {
    eMenuConnect = 100,
    eMenuFind,
    eMenuAddress,
    eMenuReadAgain,
    eMenuSave,
    eMenuLock,
    eMenuExit,
    eMenuZoom,
    eMenuHelp,
    eMenuTips,
    eMenuLog,
};

static HWND   gView;
static void * gWindowUi;

static void * window_view(void * ui) {
    (void)ui;
    return gView;
}

// What the frame and menu add to the drawing
static SIZE frame_extra(HWND hwnd) {
    RECT all, inside;

    GetWindowRect(hwnd, &all);
    GetClientRect(hwnd, &inside);
    return (SIZE){
        (all.right - all.left) - inside.right, (all.bottom - all.top) - inside.bottom
    };
}

// The top left corner stays, unless that puts it off the screen
static bool resize_window(void * ui, double width, double height) {
    HWND        hwnd  = GetAncestor(gView, GA_ROOT);
    double      scale = GetDpiForWindow(hwnd) / 96.0;
    MONITORINFO about = {.cbSize = sizeof(about)};
    RECT        now;

    (void)ui;
    ShowWindow(hwnd, SW_RESTORE);           // one that fills the screen has no size of its own

    SIZE        extra = frame_extra(hwnd);
    int         w = (int)(width * scale) + extra.cx, h = (int)(height * scale) + extra.cy;

    GetWindowRect(hwnd, &now);
    GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &about);
    now.left = max(about.rcWork.left, min(now.left, about.rcWork.right - w));
    now.top  = max(about.rcWork.top, min(now.top, about.rcWork.bottom - h));
    return SetWindowPos(hwnd, NULL, now.left, now.top, w, h, SWP_NOZORDER | SWP_NOACTIVATE) != 0;
}

// Dragging an edge keeps the drawing's shape
static void keep_shape(HWND hwnd, WPARAM edge, RECT * r) {
    SIZE extra = frame_extra(hwnd);
    LONG w     = r->right - r->left - extra.cx;
    LONG h     = r->bottom - r->top - extra.cy;

    if ((edge == WMSZ_TOP) || (edge == WMSZ_BOTTOM)) {
        w        = MulDiv(h, (int)QU_WINDOW_W, (int)QU_WINDOW_H);
        r->right = r->left + w + extra.cx;
        return;
    }
    h = MulDiv(w, (int)QU_WINDOW_H, (int)QU_WINDOW_W);

    if ((edge == WMSZ_TOPLEFT) || (edge == WMSZ_TOPRIGHT)) {
        r->top = r->bottom - h - extra.cy;
    } else {
        r->bottom = r->top + h + extra.cy;
    }
}

// The drawing as large as fits, in the middle: a maximised window is another shape
static void place_view(HWND hwnd) {
    RECT r;

    GetClientRect(hwnd, &r);

    int  w = min((int)r.right, MulDiv(r.bottom, (int)QU_WINDOW_W, (int)QU_WINDOW_H));
    int  h = MulDiv(w, (int)QU_WINDOW_H, (int)QU_WINDOW_W);

    if ((gView != NULL) && (w > 0)) {
        SetWindowPos(gView, NULL, (r.right - w) / 2, (r.bottom - h) / 2, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

static void menu_chosen(HWND hwnd, int item) {
    switch (item) {
        case eMenuConnect:   qu_app_turn_connection();
            break;
        case eMenuFind:      qu_ask_find();
            break;
        case eMenuAddress:   qu_ask_address();
            break;
        case eMenuReadAgain: qu_link_read_again(qu_link());
            break;
        case eMenuSave:      qu_library_save();
            break;
        case eMenuLock:      qu_app_set_locked(!qu_link_locked(qu_link()));
            break;
        case eMenuExit:      PostMessageW(hwnd, WM_CLOSE, 0, 0);
            break;
        case eMenuZoom:      qu_choose_zoom(gWindowUi);
            break;
        case eMenuHelp:      qu_show_help();
            break;
        case eMenuTips:      qu_app_turn_tooltips();
            break;
        case eMenuLog:       qu_turn_log();
            break;
        default:
            break;
    }
}

static void name_items(HMENU menu) {
    UINT live = MF_BYCOMMAND | ((qu_link_state(qu_link()) == eQuLive) ? MF_ENABLED : MF_GRAYED);

    ModifyMenuW(menu, eMenuConnect, MF_BYCOMMAND | MF_STRING, eMenuConnect, qu_app_connected_wanted() ? L"&Disconnect" : L"&Connect");
    ModifyMenuW(menu, eMenuLock, MF_BYCOMMAND | MF_STRING, eMenuLock, qu_link_locked(qu_link()) ? L"&Unlock: Allow Changes" : L"&Lock: Look Only");
    ModifyMenuW(menu, eMenuLog, MF_BYCOMMAND | MF_STRING, eMenuLog, qu_log_on() ? L"Stop &Debug Log" : L"&Debug Log...");
    CheckMenuItem(menu, eMenuTips, MF_BYCOMMAND | (tooltip_on() ? MF_CHECKED : MF_UNCHECKED));
    EnableMenuItem(menu, eMenuReadAgain, live);
    EnableMenuItem(menu, eMenuSave, live);
}

static void leave(HWND hwnd) {
    static bool left;

    if (left) {
        return;
    }
    left = true;

    if (IsZoomed(hwnd) == 0) {
        RECT r;

        GetClientRect(hwnd, &r);
        prefs_set_int(PREF_WIDTH, MulDiv(r.right, 96, (int)GetDpiForWindow(hwnd)));
    }
    qu_app_end();                   // the mixer's one connection is let go at once
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SIZE:
            place_view(hwnd);
            return 0;

        case WM_SIZING:
            keep_shape(hwnd, wParam, (RECT *)lParam);
            return TRUE;

        case WM_GETMINMAXINFO:
        {
            UINT dpi = GetDpiForWindow(hwnd);

            ((MINMAXINFO *)lParam)->ptMinTrackSize = (POINT){
                MulDiv((int)(QU_WINDOW_W * 0.5), (int)dpi, 96), MulDiv((int)(QU_WINDOW_H * 0.5), (int)dpi, 96)
            };
            return 0;
        }

        case WM_DPICHANGED:
        {
            const RECT * r = (const RECT *)lParam;

            SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }

        case WM_SETFOCUS:           // typing is the drawing's
            SetFocus(gView);
            return 0;

        case WM_MOUSEWHEEL:
            return (gView != NULL) ? SendMessageW(gView, msg, wParam, lParam) : 0;

        case WM_INITMENUPOPUP:
            name_items(GetMenu(hwnd));
            return 0;

        case WM_COMMAND:
            menu_chosen(hwnd, LOWORD(wParam));
            return 0;

        case WM_ENDSESSION:         // Windows is shutting down, and will not wait for the loop below

            if (wParam != 0) {
                leave(hwnd);
            }
            return 0;

        case WM_CLOSE:
            leave(hwnd);
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            gView = NULL;
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

static HMENU build_menu(void) {
    HMENU bar    = CreateMenu();
    HMENU mixer  = CreatePopupMenu();
    HMENU window = CreatePopupMenu();
    HMENU help   = CreatePopupMenu();

    AppendMenuW(mixer, MF_STRING, eMenuConnect, L"&Disconnect");
    AppendMenuW(mixer, MF_STRING, eMenuFind, L"&Find Mixer");
    AppendMenuW(mixer, MF_STRING, eMenuAddress, L"&Address...");
    AppendMenuW(mixer, MF_STRING, eMenuReadAgain, L"&Read Everything Again");
    AppendMenuW(mixer, MF_SEPARATOR, 0, NULL);
    AppendMenuW(mixer, MF_STRING, eMenuSave, L"&Save Settings...");
    AppendMenuW(mixer, MF_SEPARATOR, 0, NULL);
    AppendMenuW(mixer, MF_STRING, eMenuLock, L"&Unlock");
    AppendMenuW(mixer, MF_SEPARATOR, 0, NULL);
    AppendMenuW(mixer, MF_STRING, eMenuExit, L"E&xit");
    AppendMenuW(window, MF_STRING, eMenuZoom, L"&Zoom Size...");
    AppendMenuW(help, MF_STRING, eMenuHelp, L"&How It Works");
    AppendMenuW(help, MF_STRING, eMenuTips, L"&Tooltips (?)");
    AppendMenuW(help, MF_STRING, eMenuLog, L"&Debug Log...");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)mixer, L"&Mixer");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)window, L"&Window");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)help, L"&Help");
    return bar;
}

static HWND open_window(HINSTANCE instance) {
    WNDCLASSEXW wc    = {
        .cbSize        = sizeof(wc),                          .lpfnWndProc   = window_proc, .hInstance = instance, .hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW), .hIcon = LoadIconW(instance, L"APP_ICON"),
        .hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH), .lpszClassName = APP_WIDE
    };
    DWORD       style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    UINT        dpi   = GetDpiForSystem();
    long        kept  = prefs_get_int(PREF_WIDTH, (long)QU_WINDOW_W);
    RECT        work;

    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);

    // As it was left, or as large as the screen has room for
    int         most  = min((int)((work.right - work.left) * 95 / 100), MulDiv((work.bottom - work.top) * 90 / 100, (int)QU_WINDOW_W, (int)QU_WINDOW_H));
    int         w     = min(max(MulDiv((int)kept, (int)dpi, 96), MulDiv((int)QU_WINDOW_W, (int)dpi, 192)), most);
    RECT        r     = {0, 0, w, MulDiv(w, (int)QU_WINDOW_H, (int)QU_WINDOW_W)};

    AdjustWindowRectExForDpi(&r, style, TRUE, 0, dpi);

    if (RegisterClassExW(&wc) == 0) {
        return NULL;
    }
    int         width = r.right - r.left, height = r.bottom - r.top;

    return CreateWindowExW(0, APP_WIDE, APP_WIDE, style, work.left + ((work.right - work.left - width) / 2), work.top + ((work.bottom - work.top - height) / 2),
                           width, height, NULL, build_menu(), instance, NULL);
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int show) {
    MSG  msg;

    (void)previous;
    (void)commandLine;

    bool ready  = qu_app_start(PREFS);

    gWindowUi = ready ? qu_window_new() : NULL;

    if (gWindowUi == NULL) {
        MessageBoxW(NULL, L"QuPanel could not start: the PC is out of memory, or has no network.", APP_WIDE, MB_OK | MB_ICONERROR);
        return 1;
    }
    HWND window = open_window(instance);
    HWND view   = (window != NULL) ? (HWND)synthlib_panel_view_create(&gQuPanel, gWindowUi, QU_WINDOW_W, QU_WINDOW_H) : NULL;

    if (view == NULL) {
        MessageBoxW(NULL, L"The window could not be drawn: this needs OpenGL.", APP_WIDE, MB_OK | MB_ICONERROR);
        qu_app_end();
        return 1;
    }
    SetWindowLongPtrW(view, GWL_STYLE, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN);
    SetParent(view, window);
    gView     = view;
    place_view(window);
    qu_zoom_with(window_view, resize_window);
    ShowWindow(window, show);
    qu_app_shown(true);

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

#endif // _WIN32

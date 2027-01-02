/*
 * QuPanel - what is asked of Windows.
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
#include <shellapi.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

#include "synthlibFolder.h"
#include "quFiles.h"
#include "quPlatform.h"

#define APP_NAME     "QuPanel"
#define PATH_WIDE    (1200)

static void wide(const char * s, wchar_t * out, int length) {
    if (MultiByteToWideChar(CP_UTF8, 0, s, -1, out, length) == 0) {
        out[0] = L'\0';
    }
}

// One of the account's own folders, and ours within it, made if need be
static bool folder_in(int which, const char * within, char * out, size_t length) {
    wchar_t      base[MAX_PATH];
    char         narrow[MAX_PATH * 3];

    if (  (SHGetFolderPathW(NULL, which | CSIDL_FLAG_CREATE, NULL, SHGFP_TYPE_CURRENT, base) != S_OK)
       || (WideCharToMultiByte(CP_UTF8, 0, base, -1, narrow, sizeof(narrow), NULL, NULL) == 0)) {
        return false;
    }
#if defined (QU_TEST)
    const char * given = getenv("QUPANEL_FOLDER");          // tests keep theirs apart

    if (given != NULL) {
        return (snprintf(out, length, "%s", given) < (int)length) && qu_folder_make(out);
    }
    return (snprintf(out, length, "%s\\" APP_NAME "Test\\%s", narrow, within) < (int)length) && qu_folder_make(out);
#else
    return (snprintf(out, length, "%s\\" APP_NAME "\\%s", narrow, within) < (int)length) && qu_folder_make(out);
#endif
}

bool qu_library_folder(char * out, size_t length) {
#if defined (QU_TEST)
    return folder_in(CSIDL_APPDATA, "Library", out, length);
#else
    synthlib_folder_make(APP_NAME);
    synthlib_folder_file(APP_NAME, "Library", out, length);

    for (char * c = out; *c != '\0'; c++) {
        if (*c == '/') {
            *c = '\\';
        }
    }
    return qu_folder_make(out);
#endif
}

void qu_show_library(void) {
    char    folder[PATH_WIDE];
    wchar_t name[PATH_WIDE];

    if (qu_library_folder(folder, sizeof(folder))) {
        wide(folder, name, PATH_WIDE);
        (void)ShellExecuteW(NULL, L"open", name, NULL, NULL, SW_SHOWNORMAL);
    }
}

bool qu_log_path(char * out, size_t length) {
    char      folder[PATH_WIDE], when[32];
    time_t    now = time(NULL);
    struct tm parts;

    if (!folder_in(CSIDL_LOCAL_APPDATA, "Logs", folder, sizeof(folder))) {
        return false;
    }
    (void)localtime_r(&now, &parts);
    (void)strftime(when, sizeof(when), "%Y-%m-%d %H.%M.%S", &parts);
    return snprintf(out, length, "%s\\QuPanel %s.txt", folder, when) < (int)length;
}

void qu_show_file(const char * path) {
    wchar_t name[PATH_WIDE], asked[PATH_WIDE + 16];

    wide(path, name, PATH_WIDE);
    (void)swprintf(asked, PATH_WIDE + 16, L"/select,\"%ls\"", name);
    (void)ShellExecuteW(NULL, L"open", L"explorer.exe", asked, NULL, SW_SHOWNORMAL);
}

// GetVersionEx() says 8 to a program that does not name each one since
const char * qu_system(void) {
    static char    text[64];

    LONG(WINAPI * ask)(OSVERSIONINFOW * about) = NULL;
    OSVERSIONINFOW v  = {.dwOSVersionInfoSize = sizeof(v)};
    HMODULE        nt = GetModuleHandleW(L"ntdll.dll");

    if (nt != NULL) {
        ask = (LONG(WINAPI *)(OSVERSIONINFOW *))(void *) GetProcAddress(nt, "RtlGetVersion");
    }

    if ((ask == NULL) || (ask(&v) != 0)) {
        return "Windows";
    }
    snprintf(text, sizeof(text), "Windows %lu.%lu.%lu", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber);
    return text;
}

bool qu_trash(const char * path) {
    wchar_t         name[PATH_WIDE + 1] = {0};      // a list, ended by a second 0
    SHFILEOPSTRUCTW what                = {.wFunc = FO_DELETE, .pFrom = name, .fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT};

    wide(path, name, PATH_WIDE);

    for (wchar_t * p = name; *p != L'\0'; p++) {
        *p = (*p == L'/') ? L'\\' : *p;             // the shell takes no other
    }

    return (SHFileOperationW(&what) == 0) && !what.fAnyOperationsAborted;
}

bool qu_mouse_down(void) {
    return (GetAsyncKeyState((GetSystemMetrics(SM_SWAPBUTTON) != 0) ? VK_RBUTTON : VK_LBUTTON) & 0x8000) != 0;
}

double qu_seconds(void) {
    return (double)GetTickCount64() / 1000.0;
}

void qu_screen(void * view, double * width, double * height) {
    MONITORINFO about = {.cbSize = sizeof(about)};

    if (GetMonitorInfoW(MonitorFromWindow((HWND)view, MONITOR_DEFAULTTOPRIMARY), &about) == 0) {
        *width = *height = 1.0e6;
        return;
    }
    *width  = about.rcWork.right - about.rcWork.left;
    *height = about.rcWork.bottom - about.rcWork.top - GetSystemMetrics(SM_CYCAPTION);
}

// Since Windows 10 1607, so looked up
double qu_screen_scale(void * view) {
    UINT(WINAPI * ask)(HWND window) = NULL;
    HMODULE user = GetModuleHandleW(L"user32.dll");

    if (user != NULL) {
        ask = (UINT(WINAPI *)(HWND))(void *) GetProcAddress(user, "GetDpiForWindow");
    }
    return ((ask != NULL) && (view != NULL)) ? (ask((HWND)view) / 96.0) : 1.0;
}

#endif // _WIN32

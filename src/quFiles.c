/*
 * QuPanel - the few file calls that differ between systems.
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


#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "quFiles.h"

#define PATH_BYTES    (1200)

#if defined (_WIN32)

#include <io.h>
#include <wchar.h>
#include <windows.h>

// The narrow calls take the PC's old code page: a name with an accent would not be found
static const wchar_t * wide(const char * path, wchar_t out[PATH_BYTES]) {
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, out, PATH_BYTES) == 0) {
        out[0] = L'\0';
    }
    return out;
}

FILE * qu_file_open(const char * path, const char * mode) {
    wchar_t name[PATH_BYTES];

    return _wfopen(wide(path, name), (mode[0] == 'w') ? L"wb" : L"rb");
}

bool qu_file_settle(FILE * f) {
    return _commit(_fileno(f)) == 0;
}

bool qu_file_move(const char * from, const char * to) {
    wchar_t one[PATH_BYTES], other[PATH_BYTES];

    return MoveFileExW(wide(from, one), wide(to, other), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

void qu_file_remove(const char * path) {
    wchar_t name[PATH_BYTES];

    (void)DeleteFileW(wide(path, name));
}

bool qu_file_when(const char * path, time_t * when) {
    wchar_t        name[PATH_BYTES];
    struct _stat64 about;

    if (_wstat64(wide(path, name), &about) != 0) {
        return false;
    }
    *when = (time_t)about.st_mtime;
    return true;
}

static bool make_one(const char * path) {
    wchar_t name[PATH_BYTES];

    return (CreateDirectoryW(wide(path, name), NULL) != 0) || (GetLastError() == ERROR_ALREADY_EXISTS);
}

void qu_folder_each(const char * path, bool ( *each )(void * user, const char * name), void * user) {
    char             all[PATH_BYTES], name[PATH_BYTES];
    wchar_t          pattern[PATH_BYTES];
    WIN32_FIND_DATAW found;

    if (snprintf(all, sizeof(all), "%s/*", path) >= (int)sizeof(all)) {
        return;
    }
    HANDLE           search = FindFirstFileW(wide(all, pattern), &found);
    bool             more   = search != INVALID_HANDLE_VALUE;

    while (more) {
        more = (WideCharToMultiByte(CP_UTF8, 0, found.cFileName, -1, name, sizeof(name), NULL, NULL) == 0) || each(user, name);
        more = more && (FindNextFileW(search, &found) != 0);
    }

    if (search != INVALID_HANDLE_VALUE) {
        (void)FindClose(search);
    }
}

#else

#include <dirent.h>
#include <errno.h>

FILE * qu_file_open(const char * path, const char * mode) {
    return fopen(path, mode);
}

bool qu_file_settle(FILE * f) {
    return fsync(fileno(f)) == 0;
}

bool qu_file_move(const char * from, const char * to) {
    return rename(from, to) == 0;
}

void qu_file_remove(const char * path) {
    (void)unlink(path);
}

bool qu_file_when(const char * path, time_t * when) {
    struct stat about;

    if (stat(path, &about) != 0) {
        return false;
    }
    *when = about.st_mtime;
    return true;
}

static bool make_one(const char * path) {
    return (mkdir(path, 0755) == 0) || (errno == EEXIST);
}

void qu_folder_each(const char * path, bool ( *each )(void * user, const char * name), void * user) {
    DIR *           dir = opendir(path);
    struct dirent * one;

    while ((dir != NULL) && ((one = readdir(dir)) != NULL) && each(user, one->d_name)) {
    }

    if (dir != NULL) {
        (void)closedir(dir);
    }
}

#endif

bool qu_folder_make(const char * path) {
    char part[PATH_BYTES];

    if (snprintf(part, sizeof(part), "%s", path) >= (int)sizeof(part)) {
        return false;
    }

    for (char * p = part + 1; *p != '\0'; p++) {
        if ((*p == '/') || (*p == '\\')) {
            char was = *p;

            *p = '\0';
            (void)make_one(part);       // one above may be there and not ours to make
            *p = was;
        }
    }

    return make_one(part);
}

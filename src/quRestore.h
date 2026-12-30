/*
 * QuPanel - putting kept settings back, on a thread of its own.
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
// Notes: Docs/code-notes/quRestore.md - "// notes §k" refers there.

#ifndef QU_RESTORE_H
#define QU_RESTORE_H

#include "quLink.h"
#include "quStore.h"

typedef enum {
    eQuRestoreNone = 0,
    eQuRestoreSending,
    eQuRestoreChecking,         // reading the mixer again
    eQuRestoreDone,
    eQuRestoreUnread,           // sent, and the mixer could not be read again
    eQuRestoreStopped,          // by the button
    eQuRestoreBroken,           // locked or lost on the way
} tQuRestorePhase;

typedef struct {
    tQuRestorePhase phase;
    int             sent, count;
    int             wrong;      // not as asked, once read again
} tQuRestoreState;

// One at a time in a process: notes §1. The changes are copied
bool qu_restore_start(tQuLink * link, const tQuChange * changes, int count);
void qu_restore_stop(void);
tQuRestoreState qu_restore_state(void);
bool qu_restore_busy(void);
void qu_restore_end(void);      // stops, and waits for it: before the link goes

#endif

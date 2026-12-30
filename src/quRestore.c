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

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "quRestore.h"

#define EACH_US         (4000)      // notes §2
#define TICK_US         (10000)
#define WAITING_MOST    (32)
#define SETTLES_US      (700000)    // past the time the link holds what was just sent
#define READ_TICKS      (1000)

static struct {
    pthread_t    thread;
    bool         made;              // and not yet joined
    tQuLink *    link;
    tQuChange *  changes;
    _Atomic int  phase, sent, count, wrong;
    _Atomic bool stop;
} gJob;

static bool send_one(const tQuChange * change) {
    if (change->id == QU_MUTE_ID) {
        return qu_edit_mute(gJob.link, change->channel, change->saved != 0);
    }

    if (change->id == QU_NAME_ID) {
        return qu_edit_name(gJob.link, change->channel, change->name);
    }

    if (qu_is_groups(change->id)) {
        return qu_edit_group(gJob.link, change->channel, change->id, change->index, change->saved != 0);
    }
    return qu_edit(gJob.link, change->channel, change->id, change->index, change->saved);
}

// Until no more than that many wait to go. What stands in the way, if anything
static tQuRestorePhase room(int most) {
    while (true) {
        if (atomic_load(&gJob.stop)) {
            return eQuRestoreStopped;
        }

        if (!qu_link_can_edit(gJob.link)) {
            return eQuRestoreBroken;
        }

        if (qu_link_waiting(gJob.link) <= most) {
            return eQuRestoreSending;
        }
        usleep(TICK_US);
    }
}

static tQuRestorePhase send_all(int count) {
    for (int i = 0; i < count; i++) {
        tQuRestorePhase phase = room(WAITING_MOST);

        if (phase != eQuRestoreSending) {
            return phase;
        }

        if (!send_one(&gJob.changes[i]) && !qu_link_can_edit(gJob.link)) {
            return eQuRestoreBroken;            // any other refusal shows as wrong afterwards
        }
        atomic_store(&gJob.sent, i + 1);
        usleep(EACH_US);
    }

    return room(0);
}

static tQuRestorePhase check(int count) {
    int      wrong = 0;

    usleep(SETTLES_US);

    if (qu_link_relayed(gJob.link)) {           // the other copy would answer from what it was told: notes §3
        return eQuRestoreUnread;
    }
    uint32_t reads = qu_link_reads(gJob.link);

    qu_link_read_again(gJob.link);

    for (int i = 0; (i < READ_TICKS) && (qu_link_reads(gJob.link) == reads); i++) {
        if (atomic_load(&gJob.stop) || (qu_link_state(gJob.link) != eQuLive)) {
            return eQuRestoreUnread;
        }
        usleep(TICK_US);
    }

    if (qu_link_reads(gJob.link) == reads) {
        return eQuRestoreUnread;
    }

    for (int i = 0; i < count; i++) {
        wrong += qu_store_same(qu_link_model(gJob.link), &gJob.changes[i]) ? 0 : 1;
    }

    atomic_store(&gJob.wrong, wrong);
    return eQuRestoreDone;
}

static void * run(void * user) {
    int             count = atomic_load(&gJob.count);
    tQuRestorePhase phase = send_all(count);

    (void)user;

    if (phase == eQuRestoreSending) {
        atomic_store(&gJob.phase, eQuRestoreChecking);
        phase = check(count);
    }
    atomic_store(&gJob.phase, phase);
    return NULL;
}

bool qu_restore_busy(void) {
    int phase = atomic_load(&gJob.phase);

    return (phase == eQuRestoreSending) || (phase == eQuRestoreChecking);
}

static void put_away(void) {
    if (gJob.made) {
        pthread_join(gJob.thread, NULL);
        gJob.made = false;
    }
    free(gJob.changes);
    gJob.changes = NULL;
}

bool qu_restore_start(tQuLink * link, const tQuChange * changes, int count) {
    if (qu_restore_busy() || (count <= 0) || !qu_link_can_edit(link)) {
        return false;
    }
    put_away();
    gJob.changes = malloc((size_t)count * sizeof(changes[0]));

    if (gJob.changes == NULL) {
        return false;
    }
    memcpy(gJob.changes, changes, (size_t)count * sizeof(changes[0]));
    qu_store_order(gJob.changes, count);
    gJob.link    = link;
    atomic_store(&gJob.count, count);
    atomic_store(&gJob.sent, 0);
    atomic_store(&gJob.wrong, 0);
    atomic_store(&gJob.stop, false);
    atomic_store(&gJob.phase, eQuRestoreSending);
    gJob.made    = pthread_create(&gJob.thread, NULL, run, NULL) == 0;

    if (!gJob.made) {
        atomic_store(&gJob.phase, eQuRestoreNone);
    }
    return gJob.made;
}

void qu_restore_stop(void) {
    atomic_store(&gJob.stop, true);
}

tQuRestoreState qu_restore_state(void) {
    return (tQuRestoreState){
        (tQuRestorePhase)atomic_load(&gJob.phase), atomic_load(&gJob.sent), atomic_load(&gJob.count), atomic_load(&gJob.wrong)
    };
}

void qu_restore_end(void) {
    qu_restore_stop();
    put_away();
    atomic_store(&gJob.phase, eQuRestoreNone);
}

/*
 * QuPanel - the plug-in's parameters, each moving what the user gave it, and when they may.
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
// Notes: Docs/code-notes/quAutomation.md - "// notes §k" refers there.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "quAutomation.h"
#include "quLaws.h"
#include "quRestore.h"
#include "quStore.h"

#define FIRST_LINE    "QUP2"
#define QUIET         (1.0)         // notes §1
#define HAND_HOLDS    (0.4)         // notes §3

void qu_automation_init(tQuAutomation * automation) {
    memset((void *)automation, 0, sizeof(*automation));

    for (int i = 0; i < QU_CONTROLS; i++) {
        atomic_store(&automation->want[i], -1.0f);
        automation->last[i] = -1;
    }

    atomic_store(&automation->loaded, true);
}

// ---- What moves what -----------------------------------------------------------------------------------------------

bool qu_may_automate(int channel, int id, int index) {
    if (id == QU_MUTE_ID) {
        return qu_kind(channel) != eQuNone;
    }

    if (!qu_may_edit(NULL, channel, id, index)) {
        return false;
    }

    switch (qu_part_of(id)) {
        case eQuPartLevels:
        case eQuPartProcessing:
            return true;

        case eQuPartInputs:
            return (id != eQuUsbSource) && (id != eQuSnakeSource);

        default:
            return false;
    }
}

bool qu_automation_give(tQuAutomation * automation, int control, int channel, int id, int index) {
    uint32_t what = (uint32_t)((channel << 16) | (id << 8) | index) + 1;

    if ((control < 0) || (control >= QU_CONTROLS) || !qu_may_automate(channel, id, index)) {
        return false;
    }

    for (int i = 0; i < QU_CONTROLS; i++) {
        if ((i != control) && (atomic_load(&automation->what[i]) == what)) {
            qu_automation_take_away(automation, i);
        }
    }

    atomic_store(&automation->want[control], -1.0f);
    atomic_store(&automation->what[control], what);
    atomic_store(&automation->fresh[control], true);
    return true;
}

void qu_automation_take_away(tQuAutomation * automation, int control) {
    if ((control >= 0) && (control < QU_CONTROLS)) {
        atomic_store(&automation->what[control], 0);
        atomic_store(&automation->want[control], -1.0f);
    }
}

static bool split(uint32_t what, int * channel, int * id, int * index) {
    *channel = (int)((what - 1) >> 16);
    *id      = (int)(((what - 1) >> 8) & 0xFF);
    *index   = (int)((what - 1) & 0xFF);
    return what != 0;
}

bool qu_automation_has(const tQuAutomation * automation, int control, int * channel, int * id, int * index) {
    return (control >= 0) && (control < QU_CONTROLS) && split(atomic_load(&automation->what[control]), channel, id, index);
}

int qu_automation_count(const tQuAutomation * automation) {
    int count = 0;

    for (int i = 0; i < QU_CONTROLS; i++) {
        count += (atomic_load(&automation->what[i]) != 0) ? 1 : 0;
    }

    return count;
}

static bool two_way(int id) {
    return (id == QU_MUTE_ID) || (id == eQuLfType) || (id == eQuHfType) || qu_is_switch(id);
}

static int top_of(int channel, int id) {
    return (id == QU_MUTE_ID) ? 1 : qu_top(channel, id);
}

int qu_automation_value(int channel, int id, double along) {
    int top = top_of(channel, id);

    if (two_way(id)) {
        return (along >= 0.5) ? top : 0;
    }
    return (int)lround(fmax(0.0, fmin(1.0, along)) * top);
}

int qu_automation_now(const tQuModel * model, int channel, int id, int index) {
    if (id == QU_MUTE_ID) {
        return qu_muted(model, channel) ? 1 : 0;
    }
    return qu_value(model, channel, id, index);
}

// ---- The host ------------------------------------------------------------------------------------------------------

void qu_automation_set(tQuAutomation * automation, int control, double along) {
    if ((control >= 0) && (control < QU_CONTROLS)) {
        atomic_store(&automation->given[control], (float)along);
    }
}

double qu_automation_get(const tQuAutomation * automation, int control) {
    return ((control >= 0) && (control < QU_CONTROLS)) ? (double)atomic_load(&automation->given[control]) : 0.0;
}

void qu_automation_loaded(tQuAutomation * automation) {
    atomic_store(&automation->loaded, true);
}

void qu_automation_block(tQuAutomation * automation, double seconds, bool playing, bool offline) {
    if (atomic_exchange(&automation->loaded, false)) {
        automation->quiet = QUIET;
    }
    bool listen = !offline && (automation->quiet <= 0.0) && (playing || atomic_load(&automation->whenStopped));

    atomic_store(&automation->playing, playing);

    for (int i = 0; i < QU_CONTROLS; i++) {
        float given = atomic_load(&automation->given[i]);

        if (given != automation->taken[i]) {
            automation->taken[i] = given;

            if (listen) {
                atomic_store(&automation->want[i], given);
            }
        }
    }

    automation->quiet = fmax(0.0, automation->quiet - seconds);
}

void qu_automation_send_all(tQuAutomation * automation) {
    for (int i = 0; i < QU_CONTROLS; i++) {
        atomic_store(&automation->want[i], atomic_load(&automation->given[i]));
    }
}

// ---- The mixer -----------------------------------------------------------------------------------------------------

static bool send(tQuLink * link, int channel, int id, int index, int value) {
    return (id == QU_MUTE_ID) ? qu_edit_mute(link, channel, value != 0) : qu_edit(link, channel, id, index, value);
}

void qu_automation_pump(tQuAutomation * automation, tQuLink * link, double seconds, tQuMoved moved, void * user) {
    // While all of it is being read or put back, what changes was moved by nobody
    bool live = (qu_link_state(link) == eQuLive) && !qu_link_reading(link) && !qu_restore_busy();

    for (int i = 0; i < QU_CONTROLS; i++) {
        uint32_t what  = atomic_load(&automation->what[i]);
        float    want  = atomic_exchange(&automation->want[i], -1.0f);
        int      channel, id, index;

        if ((what != automation->known[i]) || !live) {
            automation->known[i]  = what;
            automation->last[i]   = -1;
            automation->byHand[i] = 0.0;
        }

        if (!live || !split(what, &channel, &id, &index)) {
            continue;
        }
        int      now   = qu_automation_now(qu_link_model(link), channel, id, index);

        if (now < 0) {
            continue;
        }
        bool     hand  = (automation->last[i] >= 0) && (now != automation->last[i]);

        if (atomic_exchange(&automation->fresh[i], false) || hand) {
            moved(user, i, (double)now / top_of(channel, id));
            automation->byHand[i] = seconds + HAND_HOLDS;
        }
        automation->last[i] = now;

        if ((want < 0.0f) || (seconds < automation->byHand[i])) {
            continue;
        }
        int      value = qu_automation_value(channel, id, (double)want);

        if ((value != now) && send(link, channel, id, index, value)) {
            automation->last[i] = value;
        }
    }
}

// ---- The project ---------------------------------------------------------------------------------------------------

size_t qu_automation_write(const tQuAutomation * automation, char * out, size_t length) {
    size_t at = (size_t)snprintf(out, length, FIRST_LINE "\n");

    for (int i = 0; (i < QU_CONTROLS) && (at < length); i++) {
        int channel, id, index;

        if (qu_automation_has(automation, i, &channel, &id, &index)) {
            at += (size_t)snprintf(out + at, length - at, "control %d %02x %02x %02x\n", i, channel, id, index);
        }
    }

    return (at < length) ? at : (length - 1);
}

void qu_automation_read(tQuAutomation * automation, const char * text, size_t length) {
    char   whole[QU_STATE_BYTES] = "";
    char * rest                  = whole;

    if (text != NULL) {
        snprintf(whole, sizeof(whole), "%.*s", (int)((length < (sizeof(whole) - 1)) ? length : (sizeof(whole) - 1)), text);
    }

    for (int i = 0; i < QU_CONTROLS; i++) {
        qu_automation_take_away(automation, i);
        atomic_store(&automation->fresh[i], false);
    }

    if (strncmp(whole, FIRST_LINE "\n", strlen(FIRST_LINE) + 1) == 0) {
        for (char * line = strsep(&rest, "\n"); line != NULL; line = strsep(&rest, "\n")) {
            int          control;
            unsigned int channel, id, index;

            if (  (sscanf(line, "control %d %x %x %x", &control, &channel, &id, &index) == 4) && (channel < QU_CHANNELS) && (id <= QU_MUTE_ID) && (index < QU_INDEXES)
               && qu_automation_give(automation, control, (int)channel, (int)id, (int)index)) {
                atomic_store(&automation->fresh[control], false);       // a project opening tells the host nothing
            }
        }
    }
    qu_automation_loaded(automation);
}

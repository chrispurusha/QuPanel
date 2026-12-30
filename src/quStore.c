/*
 * QuPanel - the mixer's settings kept in a file, and what differs from them.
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
// Notes: Docs/code-notes/quStore.md - "// notes §k" refers there.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "quFiles.h"
#include "quLaws.h"
#include "quStore.h"

#define FIRST_LINE    "QuPanel settings 1"
#define PATH_BYTES    (1100)
#define LINE_BYTES    (128)

// ---- Files ---------------------------------------------------------------------------------------------------------

static void write_values(FILE * f, const tQuModel * model, int channel) {
    for (int id = 0; id < QU_IDS; id++) {
        for (int index = 0; index < (qu_has_index((uint8_t)id) ? QU_INDEXES : 1); index++) {
            int value = qu_value(model, channel, id, index);

            if (value >= 0) {
                fprintf(f, "set %02x %02x %02x %d\n", channel, id, index, value);
            }
        }
    }
}

bool qu_store_write(const tQuModel * model, const char * path) {
    char   part[PATH_BYTES], name[QU_NAME_BYTES];

    if (snprintf(part, sizeof(part), "%s.part", path) >= (int)sizeof(part)) {
        return false;
    }
    FILE * f    = qu_file_open(part, "w");

    if (f == NULL) {
        return false;
    }
    fprintf(f, FIRST_LINE "\nmixer %d %d %d\n", atomic_load(&model->model), atomic_load(&model->major), atomic_load(&model->minor));

    for (int i = 0; i < qu_channels(model); i++) {
        int channel = qu_channel_at(model, i);

        qu_name(model, channel, name);
        fprintf(f, "name %02x %s\nmute %02x %d\n", channel, name, channel, qu_muted(model, channel) ? 1 : 0);
        write_values(f, model, channel);
    }

    fprintf(f, "end\n");

    bool   good = (fflush(f) == 0) && (ferror(f) == 0) && qu_file_settle(f);

    good = (fclose(f) == 0) && good && qu_file_move(part, path);

    if (!good) {
        qu_file_remove(part);
    }
    return good;
}

static bool take_line(tQuModel * model, const char * line) {
    unsigned int channel = 0, id = 0, index = 0, value = 0, minor = 0;
    char         name[QU_NAME_BYTES] = "";

    if (sscanf(line, "set %x %x %x %u", &channel, &id, &index, &value) == 4) {
        if ((channel >= QU_CHANNELS) || (id >= QU_IDS) || (index >= QU_INDEXES) || (value > 127)) {
            return false;
        }
        qu_put(model, (int)channel, (int)id, (int)index, (int)value);
        return true;
    }

    if (sscanf(line, "mute %x %u", &channel, &value) == 2) {
        if ((channel >= QU_CHANNELS) || (value > 1)) {
            return false;
        }
        atomic_store(&model->mute[channel], (uint8_t)value);
        return true;
    }

    if ((strncmp(line, "name ", 5) == 0) && (sscanf(line, "name %x", &channel) == 1)) {
        if ((channel >= QU_CHANNELS) || (strlen(line) < 8)) {
            return false;
        }
        snprintf(name, sizeof(name), "%s", line + 8);           // spaces and all
        qu_put_name(model, (int)channel, name);
        return true;
    }

    if (sscanf(line, "mixer %u %u %u", &id, &value, &minor) == 3) {
        atomic_store(&model->model, (uint8_t)id);
        atomic_store(&model->major, (uint8_t)value);
        atomic_store(&model->minor, (uint8_t)minor);
        return true;
    }
    return false;
}

bool qu_store_read(tQuModel * model, const char * path) {
    char   line[LINE_BYTES];
    bool   good = false, ended = false;
    FILE * f = qu_file_open(path, "r");

    qu_model_clear(model);

    if (f == NULL) {
        return false;
    }

    if (fgets(line, sizeof(line), f) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';     // saved again in Notepad, it has both
        good                        = strcmp(line, FIRST_LINE) == 0;
    }

    while (good && !ended && (fgets(line, sizeof(line), f) != NULL)) {
        line[strcspn(line, "\r\n")] = '\0';
        ended                       = strcmp(line, "end") == 0;
        good                        = ended || take_line(model, line);
    }
    fclose(f);
    return good && ended;
}

// ---- What differs --------------------------------------------------------------------------------------------------

int qu_part_of(int id) {
    switch (id) {
        case QU_MUTE_ID: case eQuFader: case eQuPan: case eQuLrAssign: case eQuSend: case eQuPre: case eQuAssign:
            return eQuPartLevels;

        case eQuGain: case eQuUsbSource: case eQuUsbTrim: case eQuStereoTrim: case eQuSnakeSource: case eQuSnakeGain: case eQuSnakePad: case eQuPolarity:
            return eQuPartInputs;

        case eQuDcaGroups: case eQuMuteGroups:
            return eQuPartGroups;

        case eQuPhantom: case eQuSnakePhantom:
            return eQuPartPhantom;

        case QU_NAME_ID:
            return eQuPartNames;

        case eQuPafl:                   // for the ear of the moment, and not in the state
            return -1;

        default:
            return eQuPartProcessing;   // qu_may_edit() keeps out what is nothing's
    }
}

const char * qu_part_name(int part) {
    static const char *const kNames[eQuParts] = {"Levels", "Processing", "Inputs", "Groups", "Names", "48V"};

    return ((part >= 0) && (part < eQuParts)) ? kNames[part] : "";
}

typedef struct {
    tQuChange *  out;
    int          count, most;
    unsigned int parts;
} tList;

static void put(tList * list, int channel, int id, int index, int now, int saved, const char * name) {
    int         part   = qu_part_of(id);

    if ((part < 0) || ((list->parts & (1u << part)) == 0) || (list->count >= list->most)) {
        return;
    }
    tQuChange * change = &list->out[list->count++];

    *change = (tQuChange){
        .channel = (uint8_t)channel, .id = (uint8_t)id, .index = (uint8_t)index, .part = (uint8_t)part, .now = now, .saved = saved
    };
    snprintf(change->name, sizeof(change->name), "%s", name);
}

static void compare_value(tList * list, const tQuModel * now, const tQuModel * saved, int channel, int id, int index) {
    int was = qu_value(saved, channel, id, index), is = qu_value(now, channel, id, index);

    if ((was < 0) || (is < 0) || (was == is) || !qu_may_edit(now, channel, id, index)) {
        return;
    }

    if (!qu_is_groups((uint8_t)id)) {
        if (was <= qu_top(channel, id)) {
            put(list, channel, id, index, is, was, "");
        }
        return;
    }

    for (int group = 0; group < 4; group++) {
        int one = (is >> group) & 1, other = (was >> group) & 1;

        if (one != other) {
            put(list, channel, id, group, one, other, "");
        }
    }
}

int qu_store_compare(const tQuModel * now, const tQuModel * saved, unsigned int parts, int onlyChannel, tQuChange * out, int most) {
    tList list = {out, 0, most, parts};

    for (int i = 0; i < qu_channels(now); i++) {
        int  channel = qu_channel_at(now, i);
        char one[QU_NAME_BYTES], other[QU_NAME_BYTES];

        if (((onlyChannel >= 0) && (channel != onlyChannel)) || !qu_has_channel(saved, channel)) {      // notes §4
            continue;
        }

        if (qu_muted(now, channel) != qu_muted(saved, channel)) {
            put(&list, channel, QU_MUTE_ID, 0, qu_muted(now, channel) ? 1 : 0, qu_muted(saved, channel) ? 1 : 0, "");
        }
        qu_name(now, channel, one);
        qu_name(saved, channel, other);

        if (strcmp(one, other) != 0) {
            put(&list, channel, QU_NAME_ID, 0, 0, 0, other);
        }

        for (int id = 0; id < QU_IDS; id++) {
            for (int index = 0; index < (qu_has_index((uint8_t)id) ? QU_INDEXES : 1); index++) {
                compare_value(&list, now, saved, channel, id, index);
            }
        }
    }

    return list.count;
}

int qu_store_beyond(const tQuModel * now, const tQuModel * saved, int onlyChannel) {
    int count = 0;

    for (int i = 0; i < qu_channels(now); i++) {
        int channel = qu_channel_at(now, i);

        for (int id = 0; ((onlyChannel < 0) || (channel == onlyChannel)) && (id < QU_IDS); id++) {
            for (int index = 0; index < (qu_has_index((uint8_t)id) ? QU_INDEXES : 1); index++) {
                int was = qu_value(saved, channel, id, index), is = qu_value(now, channel, id, index);

                count += ((was >= 0) && (is >= 0) && (was != is) && !qu_may_edit(now, channel, id, index)) ? 1 : 0;
            }
        }
    }

    return count;
}

// notes §2
static int turn_of(const tQuChange * change) {
    if (change->id == QU_MUTE_ID) {
        return (change->saved != 0) ? 0 : 5;
    }

    switch (change->part) {
        case eQuPartPhantom: return 1;

        case eQuPartInputs:  return 2;

        case eQuPartLevels:  return 4;

        default:             return 3;
    }
}

static int by_turn(const void * a, const void * b) {
    const tQuChange * one = a, * other = b;
    int               turn = turn_of(one) - turn_of(other);

    if (turn == 0) {
        turn = (one->channel != other->channel) ? (one->channel - other->channel) : ((one->id != other->id) ? (one->id - other->id) : (one->index - other->index));
    }
    return turn;
}

void qu_store_order(tQuChange * changes, int count) {
    qsort(changes, (size_t)count, sizeof(changes[0]), by_turn);
}

bool qu_store_same(const tQuModel * now, const tQuChange * change) {
    char name[QU_NAME_BYTES];

    if (change->id == QU_MUTE_ID) {
        return qu_muted(now, change->channel) == (change->saved != 0);
    }

    if (change->id == QU_NAME_ID) {
        qu_name(now, change->channel, name);
        return strcmp(name, change->name) == 0;
    }

    if (qu_is_groups(change->id)) {
        int bits = qu_value(now, change->channel, change->id, 0);

        return (bits >= 0) && (((bits >> change->index) & 1) == change->saved);
    }
    return qu_value(now, change->channel, change->id, change->index) == change->saved;
}

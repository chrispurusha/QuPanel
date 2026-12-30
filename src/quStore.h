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

#ifndef QU_STORE_H
#define QU_STORE_H

#include "quModel.h"

#define QU_MUTE_ID        (0x80)        // beside the NRPN's numbers
#define QU_NAME_ID        (0x81)
#define QU_CHANGES_MAX    (8192)

// Text, one setting a line: notes §1. Written whole or not at all
bool qu_store_write(const tQuModel * model, const char * path);
bool qu_store_read(tQuModel * model, const char * path);        // false: not one of these, or damaged; the model is then not to be used

// The parts that can be put back by themselves
typedef enum {
    eQuPartLevels = 0,      // faders, mutes, sends, pan
    eQuPartProcessing,      // EQ, gate, compressor, delay, insert
    eQuPartInputs,          // gains, trims, sources
    eQuPartGroups,          // DCA and mute groups
    eQuPartNames,
    eQuPartPhantom,         // 48V
    eQuParts,
} tQuPart;

typedef struct {
    uint8_t channel, id, index;         // of DCA and mute groups the index is the group, and the value 0 or 1
    uint8_t part;
    int     now, saved;
    char    name[QU_NAME_BYTES];        // saved, for QU_NAME_ID
} tQuChange;

int qu_part_of(int id);                                 // -1: none, as PAFL
const char * qu_part_name(int part);

// What would change if saved were put back: only what may be sent and both know. How many; those past most are left out
int qu_store_compare(const tQuModel * now, const tQuModel * saved, unsigned int parts, int onlyChannel, tQuChange * out, int most);
int qu_store_beyond(const tQuModel * now, const tQuModel * saved, int onlyChannel); // how many differ that cannot be sent: notes §3
void qu_store_order(tQuChange * changes, int count);                                // notes §2: the order to send them in
bool qu_store_same(const tQuModel * now, const tQuChange * change);                 // it is as saved

#endif

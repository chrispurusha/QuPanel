/*
 * QuPanel - the one connection to the mixer.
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
// Notes: Docs/code-notes/quLink.md - "// notes §k" refers there.

#ifndef QU_LINK_H
#define QU_LINK_H

#include "quModel.h"

#define QU_ADDRESS_BYTES    (64)
#define QU_RELAY_PORT       (51327)

typedef enum {
    eQuOff = 0,             // not wanted
    eQuSearching,
    eQuNotFound,            // on this network, and no address is known
    eQuCalling,
    eQuReading,             // the state is on its way
    eQuLive,
    eQuAbsent,              // nobody answers
    eQuInUse,               // something answers, and hangs up or says nothing: notes §2
    eQuLost,                // it was there
} tQuLinkState;

typedef struct {
    int  relayPort;         // 0: none given, none looked for
    bool editsAtHomeOnly;   // tests: an edit goes to a mixer on this Mac or nowhere
    bool locked;            // at the start
    int  searchPort;        // tests: search this Mac alone, on this port. 0: the network
} tQuLinkSetup;

typedef struct tQuLink tQuLink;

tQuLink * qu_link_new(const tQuLinkSetup * setup);      // idle until it is wanted
void qu_link_free(tQuLink * link);

void qu_link_set_address(tQuLink * link, const char * address);     // a name or a number, ":port" if not the usual
void qu_link_address(tQuLink * link, char * out, size_t length);
void qu_link_search(tQuLink * link);                                // now, whatever is known; the address changes if one is found
void qu_link_want(tQuLink * link, bool wanted);
bool qu_link_wanted(tQuLink * link);
tQuLinkState qu_link_state(const tQuLink * link);
bool qu_link_relayed(const tQuLink * link);                         // through another copy of this program
int qu_link_guests(const tQuLink * link);                           // copies going through this one
void qu_link_read_again(tQuLink * link);
uint32_t qu_link_reads(const tQuLink * link);                       // how often all of the state has come
bool qu_link_reading(const tQuLink * link);                         // all of it is coming again: what changes was moved by nobody
int qu_link_waiting(tQuLink * link);                                // edits not yet sent

const tQuModel * qu_link_model(const tQuLink * link);

// notes §3. The lock is one for every copy joined to the mixer
bool qu_link_locked(const tQuLink * link);
void qu_link_set_locked(tQuLink * link, bool locked);
bool qu_link_can_edit(const tQuLink * link);

// Each shows at once and goes out in its turn; false: refused, and nothing changed
bool qu_edit(tQuLink * link, int channel, int id, int index, int value);
bool qu_edit_mute(tQuLink * link, int channel, bool muted);
bool qu_edit_group(tQuLink * link, int channel, int id, int group, bool in);     // id: eQuDcaGroups or eQuMuteGroups
bool qu_edit_name(tQuLink * link, int channel, const char * name);
bool qu_recall_scene(tQuLink * link, int scene);

#endif

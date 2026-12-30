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

#ifndef QU_AUTOMATION_H
#define QU_AUTOMATION_H

#include "quLink.h"

#define QU_CONTROLS       (32)
#define QU_STATE_BYTES    (1024)

typedef struct {
    _Atomic uint32_t what[QU_CONTROLS];         // a place and one more; 0: nothing given
    _Atomic float    given[QU_CONTROLS];        // what the host last said, 0 .. 1
    _Atomic float    want[QU_CONTROLS];         // to be sent, -1 none
    _Atomic bool     fresh[QU_CONTROLS];        // given by hand just now: the host is told where it stands
    _Atomic bool     loaded;                    // notes §1
    _Atomic bool     whenStopped;               // never saved
    _Atomic bool     playing;

    // the audio thread's
    float            taken[QU_CONTROLS];
    double           quiet;                     // seconds left of taking and not sending

    // qu_automation_pump()'s
    uint32_t         known[QU_CONTROLS];
    int              last[QU_CONTROLS];
    double           byHand[QU_CONTROLS];       // until then the host is not listened to
} tQuAutomation;

void qu_automation_init(tQuAutomation * automation);

// What a control can move: nothing that asks a question first
bool qu_may_automate(int channel, int id, int index);
bool qu_automation_give(tQuAutomation * automation, int control, int channel, int id, int index);   // the same thing twice moves here
void qu_automation_take_away(tQuAutomation * automation, int control);
bool qu_automation_has(const tQuAutomation * automation, int control, int * channel, int * id, int * index);
int qu_automation_count(const tQuAutomation * automation);
int qu_automation_value(int channel, int id, double along);     // the mixer's, of 0 .. 1
int qu_automation_now(const tQuModel * model, int channel, int id, int index);

// The host's side, on its threads
void qu_automation_set(tQuAutomation * automation, int control, double along);
double qu_automation_get(const tQuAutomation * automation, int control);
void qu_automation_block(tQuAutomation * automation, double seconds, bool playing, bool offline);
void qu_automation_loaded(tQuAutomation * automation);          // what comes now is a project opening

void qu_automation_send_all(tQuAutomation * automation);        // the song's values, all of them, at the next pump

// One thread, every few ms: sends what is wanted, and says what was moved by hand
typedef void (*tQuMoved)(void * user, int control, double along);
void qu_automation_pump(tQuAutomation * automation, tQuLink * link, double seconds, tQuMoved moved, void * user);

size_t qu_automation_write(const tQuAutomation * automation, char * out, size_t length);     // what is given to what, and nothing else
void qu_automation_read(tQuAutomation * automation, const char * text, size_t length);

#endif

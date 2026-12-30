/*
 * QuPanel - what is known of the mixer.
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
// Notes: Docs/code-notes/quModel.md - "// notes §k" refers there.

#ifndef QU_MODEL_H
#define QU_MODEL_H

#include <stdatomic.h>

#include "quProtocol.h"

typedef enum {
    eQuNone = 0,
    eQuInput,
    eQuStereo,
    eQuFxReturn,
    eQuFxSend,
    eQuMix,
    eQuLr,
    eQuGroup,
    eQuMatrix,
    eQuDca,
    eQuMuteGroup,
} tQuKind;

typedef enum {
    eQuFx1    = 0x00,
    eQuRet1   = 0x08,
    eQuDca1   = 0x10,
    eQuIn1    = 0x20,
    eQuSt1    = 0x40,
    eQuMg1    = 0x50,
    eQuMix1   = 0x60,
    eQuMix5   = 0x64,           // the first stereo one
    eQuMainLr = 0x67,
    eQuGrp1   = 0x68,
    eQuMtx1   = 0x6C,
} tQuChannel;

// Written by the connection's thread and by edits, read by anyone: every field stands alone. notes §1
typedef struct {
    _Atomic uint8_t  value[QU_CHANNELS][QU_IDS][QU_INDEXES];    // QU_UNKNOWN until heard
    _Atomic uint8_t  mute[QU_CHANNELS];
    _Atomic uint8_t  socket[QU_CHANNELS];                       // of the dSNAKE
    _Atomic uint64_t name[QU_CHANNELS];                         // its bytes
    _Atomic int16_t  meter[QU_METERS];
    _Atomic uint32_t meters;                                    // frames heard; 0: none to show
    _Atomic int      oddMeters;                                 // how many came, when not what this model should send; else 0
    _Atomic int      scene;                                     // last recalled, -1 not known
    _Atomic uint8_t  midi, model, major, minor;
} tQuModel;

void qu_model_clear(tQuModel * model);
void qu_model_take(tQuModel * model, const tQuEvent * event);

int qu_value(const tQuModel * model, int channel, int id, int index);       // -1 not known
void qu_put(tQuModel * model, int channel, int id, int index, int value);
bool qu_muted(const tQuModel * model, int channel);
int qu_socket(const tQuModel * model, int channel);
void qu_name(const tQuModel * model, int channel, char out[QU_NAME_BYTES]);  // "" none
void qu_put_name(tQuModel * model, int channel, const char * name);

// All of it as the mixer would send it, piece by piece
typedef void (*tQuSay)(void * user, const uint8_t * bytes, size_t length);
void qu_model_say(const tQuModel * model, tQuSay say, void * user);

// ---- Channels: the numbers mean the same on every Qu ----
tQuKind qu_kind(int channel);
const char * qu_default_name(int channel);          // "Ch 1"
bool qu_is_source(int channel);                     // it feeds mixes: an input, a stereo or an FX return, or a group
int qu_send_index(int mix);                         // of a mix, FX send, group or matrix; -1 for LR

// ---- What this one has: notes §3. No model: what any Qu has ----
const char * qu_model_name(int model);              // "Qu-24"
bool qu_model_known(const tQuModel * model);
bool qu_has_channel(const tQuModel * model, int channel);
int qu_count(const tQuModel * model, tQuKind kind);
int qu_channels(const tQuModel * model);
int qu_channel_at(const tQuModel * model, int place);                       // in the state's own order
int qu_meters_sent(const tQuModel * model);
bool qu_may_edit(const tQuModel * model, int channel, int id, int index);   // notes §2: what may be sent at all

typedef enum {
    eQuMeterIn = 0,
    eQuMeterOut,
    eQuMeterGateKey,
    eQuMeterGate,           // gain reduction
    eQuMeterCompKey,
    eQuMeterComp,
} tQuMeter;

bool qu_meter(const tQuModel * model, int channel, tQuMeter which, bool right, double * db);
bool qu_meter_pafl(const tQuModel * model, bool right, double * db);
bool qu_meter_rta(const tQuModel * model, int band, double * db);           // 0 .. 27, as the GEQ's

#endif

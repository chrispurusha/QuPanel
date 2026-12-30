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

#include <stdio.h>
#include <string.h>

#include "quModel.h"

#define GROUPS             (4)
#define METER_INPUT        (10)     // meters in a mono block, and in half a stereo one
#define METER_STEREO       (METER_INPUT * 2)
#define METER_RTA          (16)     // the rest from the PAFL's
#define METER_RTA_BANDS    (31)
#define METER_RTA_FIRST    (2)      // its first bands are below the GEQ's
#define METER_FX           (18)
#define METER_FX_AT        (78)
#define FIRST_INPUTS       (24)     // those after come apart
#define ANY_MODEL          (0)

// Where each block of meters starts: protocol notes §2
typedef struct {
    int stereo, inputs25, mix, wide, group, matrix, pafl, all;
} tMeterMap;

typedef struct {
    const char * name;
    int          inputs, groups, matrices, fxSends;
    tMeterMap    at;
} tSpec;

static const tSpec kSpecs[QU_MODELS] = {
    {"Qu mixer", 32, 4, 2, 4, {  0,   0,   0,   0,   0,   0,   0,   0}},
    {"Qu-16",    16, 0, 0, 2, {240,  -1, 320, 360,  -1,  -1, 440, 590}},
    {"Qu-24",    24, 2, 2, 4, {240,  -1, 480, 520, 600, 640, 680, 830}},
    {"Qu-32",    32, 4, 2, 4, {240, 320, 400, 440, 520, 600, 640, 790}},
    {"Qu-Pac",   32, 4, 2, 4, {240, 320, 400, 440, 520, 600, 640, 790}},
    {"Qu-SB",    32, 4, 2, 4, {240, 320, 400, 440, 520, 600, 640, 790}},
};

static const struct {
    int     first;
    tQuKind kind;
}                  kRanges[]         = {
    {eQuIn1,  eQuInput}, {eQuSt1,  eQuStereo}, {eQuRet1, eQuFxReturn}, {eQuMix1, eQuMix      }, {eQuMainLr, eQuLr },
    {eQuGrp1, eQuGroup}, {eQuMtx1, eQuMatrix}, {eQuFx1,  eQuFxSend  }, {eQuMg1,  eQuMuteGroup}, {eQuDca1,   eQuDca}
};
#define RANGES    ((int)(sizeof(kRanges) / sizeof(kRanges[0])))

// ---- What each model has: notes §3 ---------------------------------------------------------------------------------

bool qu_model_known(const tQuModel * model) {
    int number = atomic_load(&model->model);

    return (number > ANY_MODEL) && (number < QU_MODELS);
}

const char * qu_model_name(int model) {
    return kSpecs[((model > ANY_MODEL) && (model < QU_MODELS)) ? model : ANY_MODEL].name;
}

static const tSpec * spec_of(const tQuModel * model) {
    if (model == NULL) {
        return &kSpecs[ANY_MODEL];
    }
    return &kSpecs[qu_model_known(model) ? atomic_load(&model->model) : QU_MODEL_QU24];
}

static int count_of(const tSpec * spec, tQuKind kind) {
    switch (kind) {
        case eQuInput:     return spec->inputs;

        case eQuStereo:    return 3;

        case eQuMix:       return 7;

        case eQuLr:        return 1;

        case eQuGroup:     return spec->groups;

        case eQuMatrix:    return spec->matrices;

        case eQuFxSend:    return spec->fxSends;

        case eQuFxReturn:
        case eQuMuteGroup:
        case eQuDca:       return GROUPS;

        case eQuNone:      break;
    }
    return 0;
}

static tQuKind kind_in(const tSpec * spec, int channel) {
    for (int i = 0; i < RANGES; i++) {
        if ((channel >= kRanges[i].first) && (channel < (kRanges[i].first + count_of(spec, kRanges[i].kind)))) {
            return kRanges[i].kind;
        }
    }

    return eQuNone;
}

int qu_count(const tQuModel * model, tQuKind kind) {
    return count_of(spec_of(model), kind);
}

bool qu_has_channel(const tQuModel * model, int channel) {
    return kind_in(spec_of(model), channel) != eQuNone;
}

int qu_meters_sent(const tQuModel * model) {
    return spec_of(model)->at.all;
}

int qu_channels(const tQuModel * model) {
    int count = 0;

    for (int i = 0; i < RANGES; i++) {
        count += qu_count(model, kRanges[i].kind);
    }

    return count;
}

int qu_channel_at(const tQuModel * model, int place) {
    for (int i = 0; (i < RANGES) && (place >= 0); i++) {
        int count = qu_count(model, kRanges[i].kind);

        if (place < count) {
            return kRanges[i].first + place;
        }
        place -= count;
    }

    return -1;
}

// ---- Channels ------------------------------------------------------------------------------------------------------

tQuKind qu_kind(int channel) {
    return kind_in(&kSpecs[ANY_MODEL], channel);
}

const char * qu_default_name(int channel) {
    static const char *const kInputs[] = {
        "Ch 1",  "Ch 2",  "Ch 3",  "Ch 4",  "Ch 5",  "Ch 6",  "Ch 7",  "Ch 8",  "Ch 9",  "Ch 10", "Ch 11", "Ch 12",
        "Ch 13", "Ch 14", "Ch 15", "Ch 16", "Ch 17", "Ch 18", "Ch 19", "Ch 20", "Ch 21", "Ch 22", "Ch 23", "Ch 24",
        "Ch 25", "Ch 26", "Ch 27", "Ch 28", "Ch 29", "Ch 30", "Ch 31", "Ch 32"
    };
    static const char *const kStereo[] = {"ST 1", "ST 2", "ST 3"};
    static const char *const kReturn[] = {"FX Ret 1", "FX Ret 2", "FX Ret 3", "FX Ret 4"};
    static const char *const kFx[]     = {"FX 1", "FX 2", "FX 3", "FX 4"};
    static const char *const kMixes[]  = {"Mix 1", "Mix 2", "Mix 3", "Mix 4", "Mix 5-6", "Mix 7-8", "Mix 9-10", "LR"};
    static const char *const kGroups[] = {"Grp 1-2", "Grp 3-4", "Grp 5-6", "Grp 7-8"};
    static const char *const kMatrix[] = {"Mtx 1-2", "Mtx 3-4"};
    static const char *const kDcas[]   = {"DCA 1", "DCA 2", "DCA 3", "DCA 4"};
    static const char *const kMutes[]  = {"Mute 1", "Mute 2", "Mute 3", "Mute 4"};

    switch (qu_kind(channel)) {
        case eQuInput:     return kInputs[channel - eQuIn1];

        case eQuStereo:    return kStereo[channel - eQuSt1];

        case eQuFxReturn:  return kReturn[channel - eQuRet1];

        case eQuFxSend:    return kFx[channel - eQuFx1];

        case eQuMix:
        case eQuLr:        return kMixes[channel - eQuMix1];

        case eQuGroup:     return kGroups[channel - eQuGrp1];

        case eQuMatrix:    return kMatrix[channel - eQuMtx1];

        case eQuDca:       return kDcas[channel - eQuDca1];

        case eQuMuteGroup: return kMutes[channel - eQuMg1];

        case eQuNone:      break;
    }
    return "?";
}

bool qu_is_source(int channel) {
    tQuKind kind = qu_kind(channel);

    return (kind == eQuInput) || (kind == eQuStereo) || (kind == eQuFxReturn) || (kind == eQuGroup);
}

int qu_send_index(int mix) {
    switch (qu_kind(mix)) {
        case eQuMix:    return mix - eQuMix1;

        case eQuFxSend: return 0x10 + (mix - eQuFx1);

        case eQuGroup:  return 0x08 + (mix - eQuGrp1);

        case eQuMatrix: return 0x0C + (mix - eQuMtx1);

        default:        return -1;
    }
}

// Whether this mixer has the mix an index stands for
static bool has_index(const tQuModel * model, int index) {
    if (index >= 0x10) {
        return (index - 0x10) < qu_count(model, eQuFxSend);
    }

    if (index >= 0x0C) {
        return (index - 0x0C) < qu_count(model, eQuMatrix);
    }

    if (index >= 0x08) {
        return (index - 0x08) < qu_count(model, eQuGroup);
    }
    return true;
}

static bool may_index(const tQuModel * model, tQuKind kind, int id, int index) {
    if (!has_index(model, index)) {
        return false;
    }

    if ((index == 0x0C) || (index == 0x0D)) {           // the matrix, fed by the outputs
        return (kind == eQuMix) || (kind == eQuLr) || (kind == eQuGroup);
    }

    if ((kind == eQuMix) || (kind == eQuLr)) {
        return false;
    }

    if ((index >= 0x08) && (index <= 0x0B)) {
        return kind != eQuGroup;
    }
    return (index <= 0x06) || ((index == 0x07) && (id == eQuPan)) || (index >= 0x10);
}

bool qu_may_edit(const tQuModel * model, int channel, int id, int index) {
    tQuKind kind = kind_in(spec_of(model), channel);

    if ((kind == eQuNone) || (index < 0) || (index >= QU_INDEXES)) {
        return false;
    }

    switch (id) {
        case eQuFader:
        case eQuPafl:
            return kind != eQuMuteGroup;

        case eQuUsbSource:
        case eQuHpfFreq:
        case eQuHpfIn:
        case eQuUsbTrim:
        case eQuSnakeSource:
        case eQuSnakeGain:
        case eQuSnakePad:
        case eQuSnakePhantom:
        case eQuPhantom:
        case eQuPolarity:
        case eQuStereoTrim:
        case eQuGain:
            return (kind == eQuInput) || (kind == eQuStereo) || (kind == eQuFxReturn);

        case eQuGateAttack:
        case eQuGateRelease:
        case eQuGateHold:
        case eQuGateThresh:
        case eQuGateDepth:
        case eQuGateIn:
            return (kind == eQuInput) || (kind == eQuStereo);

        case eQuGeqGain:
            return (index < QU_BANDS) && ((kind == eQuMix) || (kind == eQuLr) || (kind == eQuGroup) || (kind == eQuMatrix));

        case eQuGeqIn:
            return (kind == eQuMix) || (kind == eQuLr) || (kind == eQuGroup) || (kind == eQuMatrix);

        case eQuDcaGroups:
        case eQuMuteGroups:
        case eQuInsertIn:
        case eQuDelayTime:
        case eQuDelayIn:
            return (kind != eQuDca) && (kind != eQuMuteGroup);

        case eQuLrAssign:
            return qu_is_source(channel);

        case eQuPan:
        case eQuSend:
        case eQuPre:
        case eQuAssign:
            return (qu_is_source(channel) || (kind == eQuMix) || (kind == eQuLr)) && may_index(model, kind, id, index);

        case eQuCompType:
        case eQuCompAttack:
        case eQuCompRelease:
        case eQuCompKnee:
        case eQuCompRatio:
        case eQuCompThresh:
        case eQuCompGain:
        case eQuCompIn:
            return (kind != eQuDca) && (kind != eQuMuteGroup) && (kind != eQuFxSend) && (kind != eQuFxReturn);

        default:
            return (id >= eQuLfGain) && (id <= eQuPeqIn) && (id != 0x08) && (id != 0x0C) && (kind != eQuDca) && (kind != eQuMuteGroup) && (kind != eQuFxSend);
    }
}

// ---- Values --------------------------------------------------------------------------------------------------------

void qu_model_clear(tQuModel * model) {
    for (int channel = 0; channel < QU_CHANNELS; channel++) {
        for (int id = 0; id < QU_IDS; id++) {
            for (int index = 0; index < QU_INDEXES; index++) {
                atomic_store_explicit(&model->value[channel][id][index], QU_UNKNOWN, memory_order_relaxed);
            }
        }

        atomic_store(&model->mute[channel], 0);
        atomic_store(&model->socket[channel], QU_UNKNOWN);
        atomic_store(&model->name[channel], 0);
    }

    atomic_store(&model->meters, 0);
    atomic_store(&model->oddMeters, 0);
    atomic_store(&model->model, ANY_MODEL);
    atomic_store(&model->scene, -1);
}

static bool in_range(int channel, int id, int index) {
    return (channel >= 0) && (channel < QU_CHANNELS) && (id >= 0) && (id < QU_IDS) && (index >= 0) && (index < QU_INDEXES);
}

int qu_value(const tQuModel * model, int channel, int id, int index) {
    if (!in_range(channel, id, index)) {
        return -1;
    }
    uint8_t value = atomic_load_explicit(&model->value[channel][id][qu_has_index((uint8_t)id) ? index : 0], memory_order_relaxed);

    return (value == QU_UNKNOWN) ? -1 : value;
}

void qu_put(tQuModel * model, int channel, int id, int index, int value) {
    if (in_range(channel, id, index)) {
        atomic_store_explicit(&model->value[channel][id][qu_has_index((uint8_t)id) ? index : 0], (uint8_t)value, memory_order_relaxed);
    }
}

bool qu_muted(const tQuModel * model, int channel) {
    return (channel >= 0) && (channel < QU_CHANNELS) && (atomic_load(&model->mute[channel]) != 0);
}

int qu_socket(const tQuModel * model, int channel) {
    uint8_t socket = atomic_load(&model->socket[channel & 0x7F]);

    return (socket < QU_INDEXES) ? socket : -1;
}

void qu_name(const tQuModel * model, int channel, char out[QU_NAME_BYTES]) {
    uint64_t name = atomic_load(&model->name[channel & 0x7F]);

    memcpy(out, &name, QU_NAME_BYTES);
    out[QU_NAME_BYTES - 1] = '\0';
}

void qu_put_name(tQuModel * model, int channel, const char * name) {
    char     bytes[QU_NAME_BYTES] = {0};
    uint64_t whole                = 0;

    for (int i = 0; (i < (QU_NAME_BYTES - 1)) && (name[i] != '\0'); i++) {
        bytes[i] = name[i];
    }

    memcpy(&whole, bytes, sizeof(whole));
    atomic_store(&model->name[channel & 0x7F], whole);
}

static void take_nrpn(tQuModel * model, const tQuEvent * event) {
    if (qu_is_groups(event->id)) {              // protocol notes §3: one group a message
        int bit = 1 << (event->value & (GROUPS - 1));
        int now = qu_value(model, event->channel, event->id, 0);

        now = (now < 0) ? 0 : now;
        qu_put(model, event->channel, event->id, 0, ((event->value & 0x40) != 0) ? (now | bit) : (now & ~bit));
        return;
    }

    if (event->id == eQuSnakePatch) {
        atomic_store(&model->socket[event->channel & 0x7F], event->value);
    } else if (event->id == eQuSnakeGain) {
        atomic_store(&model->socket[event->channel & 0x7F], event->index);
    }
    qu_put(model, event->channel, event->id, qu_has_index(event->id) ? event->index : 0, event->value & 0x7F);
}

static void take_meters(tQuModel * model, const tQuEvent * event) {
    int16_t meters[QU_SYSEX_BYTES / 2];
    int     count = qu_unpack_meters(event->data, event->length, meters, QU_SYSEX_BYTES / 2);

    if (count != qu_meters_sent(model)) {               // a wrong meter is worse than none: protocol notes §2
        atomic_store(&model->oddMeters, count);
        return;
    }
    atomic_store(&model->oddMeters, 0);

    for (int i = 0; i < count; i++) {
        atomic_store_explicit(&model->meter[i], meters[i], memory_order_relaxed);
    }

    atomic_fetch_add(&model->meters, 1);
}

void qu_model_take(tQuModel * model, const tQuEvent * event) {
    switch (event->kind) {
        case eQuNrpn:
            take_nrpn(model, event);
            break;

        case eQuMute:
            atomic_store(&model->mute[event->channel & 0x7F], event->value);
            break;

        case eQuSceneRecalled:
            atomic_store(&model->scene, event->value);
            break;

        case eQuHello:
            atomic_store(&model->midi, event->midi);
            atomic_store(&model->model, event->value);
            atomic_store(&model->major, event->major);
            atomic_store(&model->minor, event->minor);
            break;

        case eQuName:
        case eQuSetName:
            qu_put_name(model, event->channel, event->text);
            break;

        case eQuMeters:
            take_meters(model, event);
            break;

        default:
            break;
    }
}

static void say_channel(const tQuModel * model, uint8_t midi, int channel, tQuSay say, void * user) {
    uint8_t out[QU_MESSAGE_BYTES];

    for (int id = 0; id < QU_IDS; id++) {
        for (int index = 0; index < (qu_has_index((uint8_t)id) ? QU_INDEXES : 1); index++) {
            int value = qu_value(model, channel, id, index);

            if (value < 0) {
                continue;
            }

            for (int group = 0; group < (qu_is_groups((uint8_t)id) ? GROUPS : 1); group++) {
                int sent = qu_is_groups((uint8_t)id) ? (group | ((((value >> group) & 1) != 0) ? 0x40 : 0)) : value;

                say(user, out, qu_write_nrpn(out, midi, (uint8_t)channel, (uint8_t)id, qu_wire_index((uint8_t)id, (uint8_t)index), (uint8_t)sent));
            }
        }
    }

    say(user, out, qu_write_mute(out, midi, (uint8_t)channel, qu_muted(model, channel)));
}

void qu_model_say(const tQuModel * model, tQuSay say, void * user) {
    uint8_t out[QU_MESSAGE_BYTES];
    char    name[QU_NAME_BYTES];
    uint8_t midi  = atomic_load(&model->midi);
    int     scene = atomic_load(&model->scene);

    say(user, out, qu_write_hello(out, midi, atomic_load(&model->model), atomic_load(&model->major), atomic_load(&model->minor)));

    for (int i = 0; i < qu_channels(model); i++) {
        int channel = qu_channel_at(model, i);

        say_channel(model, midi, channel, say, user);
        qu_name(model, channel, name);
        say(user, out, qu_write_name(out, midi, true, (uint8_t)channel, name));
    }

    if (scene >= 0) {
        say(user, out, qu_write_scene(out, midi, (uint8_t)scene));
    }
    say(user, out, qu_write_end_sync(out, midi));
}

// ---- Meters: protocol notes §2 --------------------------------------------------------------------------------------

static bool read_meter(const tQuModel * model, int at, double * db) {
    if ((at < 0) || (atomic_load(&model->meters) == 0)) {
        return false;
    }
    *db = atomic_load_explicit(&model->meter[at], memory_order_relaxed) / 256.0;
    return true;
}

bool qu_meter(const tQuModel * model, int channel, tQuMeter which, bool right, double * db) {
    static const int  kInput[]  = {0, 3, 4, 7, 5, 8};       // by tQuMeter
    static const int  kOutput[] = {1, 5, -1, -1, 7, 8};
    const tSpec *     spec      = spec_of(model);
    const tMeterMap * from      = &spec->at;
    int               side      = right ? METER_INPUT : 0;
    int               at        = -1;

    switch (kind_in(spec, channel)) {
        case eQuInput:
            at = channel - eQuIn1;
            at = ((at < FIRST_INPUTS) ? (at * METER_INPUT) : (from->inputs25 + ((at - FIRST_INPUTS) * METER_INPUT))) + kInput[which];
            break;

        case eQuStereo:
            at = from->stereo + ((channel - eQuSt1) * METER_STEREO) + side + kInput[which];
            break;

        case eQuMix:
        case eQuLr:

            if (kOutput[which] >= 0) {
                at = kOutput[which] + ((channel < eQuMix5) ? (from->mix + ((channel - eQuMix1) * METER_INPUT)) : (from->wide + ((channel - eQuMix5) * METER_STEREO) + side));
            }
            break;

        case eQuGroup:
            at = (kOutput[which] >= 0) ? (from->group + ((channel - eQuGrp1) * METER_STEREO) + side + kOutput[which]) : -1;
            break;

        case eQuMatrix:
            at = (kOutput[which] >= 0) ? (from->matrix + ((channel - eQuMtx1) * METER_STEREO) + side + kOutput[which]) : -1;
            break;

        case eQuFxSend:
            at = (which <= eQuMeterOut) ? (from->pafl + METER_FX_AT + ((channel - eQuFx1) * METER_FX) + (right ? 1 : 0)) : -1;
            break;

        case eQuFxReturn:
            at = (which <= eQuMeterOut) ? (from->pafl + METER_FX_AT + ((channel - eQuRet1) * METER_FX) + ((which == eQuMeterIn) ? 3 : 7) + (right ? 1 : 0)) : -1;
            break;

        default:
            break;
    }
    return read_meter(model, at, db);
}

bool qu_meter_pafl(const tQuModel * model, bool right, double * db) {
    return read_meter(model, spec_of(model)->at.pafl + (right ? 1 : 0), db);
}

bool qu_meter_rta(const tQuModel * model, int band, double * db) {
    double other = 0.0;
    int    at    = spec_of(model)->at.pafl + METER_RTA + METER_RTA_FIRST + band;

    if ((band < 0) || (band >= QU_BANDS) || !read_meter(model, at, db) || !read_meter(model, at + METER_RTA_BANDS, &other)) {
        return false;
    }
    *db = (other > *db) ? other : *db;
    return true;
}

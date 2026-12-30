/*
 * QuPanel - checks of the messages, the model and the laws.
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
// Notes: Docs/code-notes/tests.md - "// notes §k" refers there.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "quBlocks.h"
#include "quLaws.h"
#include "quLog.h"
#include "quStore.h"

#if defined (_WIN32)
#define random     rand
#define srandom    srand
#endif

static int gFailed;

#define CHECK(what)    do {if (!(what)) {printf("FAILED %s:%d %s\n", __FILE__, __LINE__, # what); gFailed++;}} while (0)

typedef struct {
    tQuModel * model;
    int        kinds[eQuLock + 1];
    tQuEvent   last;
} tHeard;

typedef struct {
    uint8_t * bytes;
    size_t    length;
} tBytes;

static void heard(void * user, const tQuEvent * event) {
    tHeard * to = user;

    to->kinds[event->kind]++;
    to->last = *event;

    if (to->model != NULL) {
        qu_model_take(to->model, event);
    }
}

static void keep(void * user, const uint8_t * bytes, size_t length) {
    tBytes * to = user;

    memcpy(to->bytes + to->length, bytes, length);
    to->length += length;
}

static size_t load(const char * file, uint8_t * out, size_t most) {
    FILE *       f = fopen(file, "r");
    size_t       n = 0;
    unsigned int byte;

    while ((f != NULL) && (n < most) && (fscanf(f, "%2x", &byte) == 1)) {
        out[n++] = (uint8_t)byte;
    }

    if (f != NULL) {
        fclose(f);
    }
    return n;
}

static bool same(const tQuModel * a, const tQuModel * b) {
    for (int channel = 0; channel < QU_CHANNELS; channel++) {
        char one[QU_NAME_BYTES], two[QU_NAME_BYTES];

        qu_name(a, channel, one);
        qu_name(b, channel, two);

        if ((qu_muted(a, channel) != qu_muted(b, channel)) || (strcmp(one, two) != 0)) {
            printf("channel %02x differs\n", channel);
            return false;
        }

        for (int id = 0; id < QU_IDS; id++) {
            for (int index = 0; index < QU_INDEXES; index++) {
                if (qu_value(a, channel, id, index) != qu_value(b, channel, id, index)) {
                    printf("%02x %02x %02x differs\n", channel, id, index);
                    return false;
                }
            }
        }
    }

    return true;
}

static void test_state(const char * file) {
    static uint8_t bytes[80000], again[80000];
    size_t         length = load(file, bytes, sizeof(bytes));
    tQuModel *     model = malloc(sizeof(*model)), * copy = malloc(sizeof(*copy));
    tHeard         to     = {.model = model};
    tQuParser      parser;
    tBytes         said   = {again, 0};

    qu_model_clear(model);
    qu_model_clear(copy);
    qu_parser_init(&parser);
    qu_parse(&parser, bytes, length, heard, &to);
    CHECK(to.kinds[eQuNrpn] == 4108);
    CHECK(to.kinds[eQuHello] == 1);
    CHECK(to.kinds[eQuEndSync] == 1);
    CHECK(to.kinds[eQuName] == 55);
    CHECK(to.kinds[eQuMute] == 59);         // the FX sends' come twice
    CHECK(atomic_load(&model->model) == QU_MODEL_QU24);
    CHECK((atomic_load(&model->major) == 1) && (atomic_load(&model->minor) == 99));
    CHECK(qu_value(model, eQuIn1, eQuGain, 0) == 29);
    CHECK(qu_value(model, eQuSt1, eQuGateIn, 0) == 1);
    CHECK(qu_value(model, eQuSt1 + 2, eQuUsbSource, 0) == 1);
    CHECK(qu_value(model, eQuIn1, eQuDcaGroups, 0) == 0);
    CHECK(qu_socket(model, eQuIn1 + 5) == 5);
    CHECK(qu_socket(model, eQuSt1 + 1) == 0x1A);
    CHECK(qu_value(model, eQuIn1, eQuPafl, 0) == -1);

    int    values = 0;

    for (int channel = 0; channel < QU_CHANNELS; channel++) {
        for (int id = 0; id < QU_IDS; id++) {
            for (int index = 0; index < QU_INDEXES; index++) {
                values += (qu_value(model, channel, id, index) >= 0) && ((index == 0) || qu_has_index((uint8_t)id));
            }
        }
    }

    CHECK(values == 3758);                          // some of the 4108 come twice, and groups are four messages each

    // said again, and in pieces of every size with active sensing between: the same model
    qu_put(model, eQuIn1, eQuDcaGroups, 0, 0x0A);
    qu_put(model, eQuIn1, eQuMuteGroups, 0, 0x05);
    qu_put_name(model, eQuIn1, "Kick");
    qu_model_say(model, keep, &said);

    tHeard then   = {.model = copy};

    qu_parser_init(&parser);

    for (size_t at = 0, step = 1; at < said.length; at += step, step = (step % 13) + 1) {
        qu_parse(&parser, again + at, ((at + step) > said.length) ? (said.length - at) : step, heard, &then);
        qu_parse(&parser, (const uint8_t[]){0xFE}, 1, heard, &then);
    }

    CHECK(then.kinds[eQuEndSync] == 1);
    CHECK(same(model, copy));
    free(model);
    free(copy);
}

static void test_messages(void) {
    uint8_t   out[128];
    tQuParser parser;
    tHeard    to = {0};

    qu_parser_init(&parser);
    CHECK(qu_write_nrpn(out, 3, eQuIn1, eQuFader, 7, 0x62) == 12);
    CHECK(memcmp(out, (const uint8_t[]){0xB3, 0x63, 0x20, 0xB3, 0x62, 0x17, 0xB3, 0x06, 0x62, 0xB3, 0x26, 0x07}, 12) == 0);
    CHECK(qu_write_mute(out, 0, eQuIn1, false) == 6);
    CHECK(memcmp(out, (const uint8_t[]){0x90, 0x20, 0x3F, 0x90, 0x20, 0x00}, 6) == 0);
    CHECK(qu_write_scene(out, 0, 99) == 8);
    qu_parse(&parser, out, 8, heard, &to);
    CHECK((to.kinds[eQuSceneRecalled] == 1) && (to.last.value == 99));
    qu_parse(&parser, out, qu_write_ask_state(out), heard, &to);
    CHECK(memcmp(out, (const uint8_t[]){0xF0, 0x00, 0x00, 0x1A, 0x50, 0x11, 0x01, 0x00, 0x7F, 0x10, 0x00, 0xF7}, 12) == 0);
    CHECK(to.kinds[eQuAskState] == 1);
    qu_parse(&parser, out, qu_write_name(out, 0, false, eQuIn1, "Snare top"), heard, &to);
    CHECK((to.kinds[eQuSetName] == 1) && (strcmp(to.last.text, "Snare ") == 0));
    qu_parse(&parser, out, qu_write_relay(out, true, "192.168.1.20"), heard, &to);
    CHECK((to.kinds[eQuRelay] == 1) && (to.last.value == 1) && (strcmp(to.last.text, "192.168.1.20") == 0));
    qu_parse(&parser, out, qu_write_lock(out, false), heard, &to);
    CHECK((to.kinds[eQuLock] == 1) && (to.last.value == 0));

    // running status, a value without its channel, and nonsense
    qu_parser_init(&parser);
    memset(&to, 0, sizeof(to));
    qu_parse(&parser, (const uint8_t[]){0xB0, 0x06, 0x10, 0x26, 0x07}, 5, heard, &to);
    CHECK(to.kinds[eQuNrpn] == 0);
    qu_parse(&parser, (const uint8_t[]){0x63, 0x20, 0x62, 0x17, 0x06, 0x10, 0x26, 0x07}, 8, heard, &to);
    CHECK((to.kinds[eQuNrpn] == 1) && (to.last.value == 0x10));
    qu_parse(&parser, (const uint8_t[]){0xF0, 0xF7, 0xF0, 0x00, 0x00, 0x1A, 0x50, 0x11, 0x01, 0x00, 0x00, 0x02, 0xF7, 0xF7, 0x55}, 15, heard, &to);
    CHECK(to.kinds[eQuName] == 0);

    srandom(1);

    for (int i = 0; i < 300000; i++) {
        uint8_t byte = (uint8_t)random();

        qu_parse(&parser, &byte, 1, heard, &to);
    }

    for (int i = 0; i < (QU_SYSEX_BYTES * 2); i++) {
        qu_parse(&parser, (i == 0) ? (const uint8_t[]){0xF0}
                                                             : (const uint8_t[]){0x11}, 1, heard, &to);
    }
}

static void test_meters(void) {
    static uint8_t out[QU_METERS * 3];
    int16_t        in[QU_METERS], back[QU_METERS];
    tQuModel *     model  = malloc(sizeof(*model));
    tHeard         to     = {.model = model};
    tQuParser      parser;
    double         db     = 0.0;

    // from a real Qu-24: silence, silence, and no gain reduction
    CHECK(qu_unpack_meters((const uint8_t[]){0x02, 0x01, 0x12, 0x01, 0x12, 0x01, 0x12, 0x01, 0x02, 0x12, 0x00}, 11, back, 9) >= 3);
    CHECK((back[0] / 256.0) < -109.0);

    for (int i = 0; i < QU_METERS; i++) {
        in[i] = (int16_t)((i * 79) - 32768);
    }

    size_t         length = qu_pack_meters(out, 0, in, QU_METERS);

    qu_model_clear(model);
    atomic_store(&model->model, QU_MODEL_QU24);
    CHECK(!qu_meter(model, eQuIn1, eQuMeterIn, false, &db));
    qu_parser_init(&parser);
    qu_parse(&parser, out, length, heard, &to);
    CHECK(length == (10 + 1898 + 1));               // as many as a real Qu-24 sends
    CHECK(atomic_load(&model->meters) == 1);

    for (int i = 0; i < QU_METERS; i++) {
        CHECK(atomic_load(&model->meter[i]) == in[i]);
    }

    CHECK(qu_meter(model, eQuIn1 + 23, eQuMeterComp, false, &db) && (db == (in[238] / 256.0)));
    CHECK(qu_meter(model, eQuMainLr, eQuMeterOut, true, &db) && (db == (in[595] / 256.0)));
    CHECK(qu_meter(model, eQuRet1 + 3, eQuMeterOut, true, &db) && (db == (in[758 + 54 + 8] / 256.0)));
    CHECK(!qu_meter(model, eQuDca1, eQuMeterOut, false, &db));
    CHECK(qu_meter_rta(model, 27, &db) && !qu_meter_rta(model, 28, &db));
    free(model);
}

static bool reads(int channel, int id, int value, const char * wanted) {
    char text[40];

    qu_text(channel, id, value, text, sizeof(text));

    if (strcmp(text, wanted) != 0) {
        printf("%02x at %d reads %s, not %s\n", id, value, text, wanted);
    }
    return strcmp(text, wanted) == 0;
}

static bool near(double a, double b, double by) {
    return fabs(a - b) <= by;
}

static void test_laws(void) {
    CHECK(reads(eQuIn1, eQuFader, 0x62, "0.0 dB"));
    CHECK(reads(eQuIn1, eQuFader, 0x7F, "+10.0 dB"));
    CHECK(reads(eQuIn1, eQuFader, 0x00, "-inf dB"));
    CHECK(reads(eQuIn1, eQuFader, 0x27, "-25.0 dB"));
    CHECK(reads(eQuIn1, eQuGain, 0x1D, "+9.8 dB"));
    CHECK(reads(eQuIn1, eQuLfGain, 0x40, "0.0 dB"));
    CHECK(reads(eQuIn1, eQuLfGain, 0x00, "-12.0 dB"));
    CHECK(reads(eQuIn1, eQuLfGain, 0x7F, "+12.0 dB"));
    CHECK(reads(eQuIn1, eQuPan, 0x25, "Centre"));
    CHECK(reads(eQuIn1, eQuPan, 0x4A, "R 100%"));
    CHECK(reads(eQuIn1, eQuPan, 0x00, "L 100%"));
    CHECK(reads(eQuIn1, eQuDelayTime, 0x40, "85.7 ms"));
    CHECK(reads(eQuIn1, eQuCompRatio, 0x7F, "inf : 1"));
    CHECK(reads(eQuIn1, eQuCompType, 2, "Auto SlowOpto"));
    CHECK(reads(eQuIn1, eQuGateAttack, 0, "0.05 ms"));
    CHECK(reads(eQuIn1, eQuGateHold, 127, "5.00 s"));
    CHECK(reads(eQuIn1, eQuLfFreq, 127, "20.00 kHz"));
    CHECK(near(qu_comp_ratio(0x50), 2.6, 0.15));
    CHECK(near(qu_gate_depth(0x2A), 19.9, 0.1));        // what the mixer's own gain reduction meter shows

    for (int id = 0; id < QU_IDS; id++) {
        for (int value = -1; value < 128; value++) {
            char text[12];

            qu_text(eQuIn1, id, value, text, sizeof(text));
            CHECK(strlen(text) > 0);
        }
    }

    tQuModel * model = malloc(sizeof(*model));

    qu_model_clear(model);
    CHECK(qu_peq_response(model, eQuIn1, 1000.0) == 0.0);

    for (int band = 0; band < 4; band++) {
        for (int part = 0; part < 3; part++) {
            qu_put(model, eQuIn1, qu_band_id(band, part), 0, (part == 1) ? 72 : 64);
        }
    }

    double     f     = qu_frequency(72);

    CHECK(near(qu_peq_response(model, eQuIn1, f), 0.0, 1e-9));
    qu_put(model, eQuIn1, eQuLmGain, 0, 127);
    CHECK(near(qu_peq_response(model, eQuIn1, f), 12.0, 0.01));
    CHECK(near(qu_peq_response(model, eQuIn1, 20.0), 0.0, 0.2));
    qu_put(model, eQuIn1, eQuLfGain, 0, 0);
    qu_put(model, eQuIn1, eQuLfType, 0, QU_SHELF);
    CHECK(near(qu_band_response(model, eQuIn1, 0, 20.0), -12.0, 0.1));
    CHECK(near(qu_band_response(model, eQuIn1, 0, f), -6.0, 0.2));
    CHECK(near(qu_band_response(model, eQuIn1, 0, 18000.0), 0.0, 0.1));
    qu_put(model, eQuIn1, eQuHfGain, 0, 127);
    qu_put(model, eQuIn1, eQuHfType, 0, QU_SHELF);
    CHECK(near(qu_band_response(model, eQuIn1, 3, 20.0), 0.0, 0.1));
    CHECK(near(qu_band_response(model, eQuIn1, 3, 18000.0), 12.0, 0.1));
    qu_put(model, eQuIn1, eQuHpfFreq, 0, 72);
    CHECK(near(qu_hpf_response(model, eQuIn1, f), -3.0, 0.02));
    free(model);
}

// Each meter says where it is, so that one read says whether it is the right one
static void test_meters_of(int number) {
    static uint8_t out[(QU_METERS + 1) * 3];
    int16_t        meters[QU_METERS + 1] = {0};
    tQuModel *     model                 = malloc(sizeof(*model));
    tHeard         to                    = {.model = model};
    tQuParser      parser;
    int            n = 0, seen = 0;
    double         db;

    qu_model_clear(model);
    atomic_store(&model->model, (uint8_t)number);

    for (const tQuBlock * block = kQuBlocks[number]; block->count > 0; block++) {
        for (int i = 0; i < (block->count * block->size); i++) {
            meters[n++] = (block->first < 0) ? (int16_t)(-20000 + (i % block->size) + (block->first == BLOCK_MONITOR ? 1000 : 0)) : (int16_t)(((block->first + (i / block->size)) * 32) + (i % block->size));
        }
    }

    CHECK(n == qu_meters_sent(model));
    qu_parser_init(&parser);
    qu_parse(&parser, out, qu_pack_meters(out, 0, meters, n), heard, &to);
    CHECK((atomic_load(&model->meters) == 1) && (atomic_load(&model->oddMeters) == 0));

    for (int channel = 0; channel < QU_CHANNELS; channel++) {
        tQuKind kind = qu_kind(channel);
        bool    has  = qu_has_channel(model, channel);
        bool    source = (kind == eQuInput) || (kind == eQuStereo), fx = (kind == eQuFxSend) || (kind == eQuFxReturn);
        bool    wide = has && (kind != eQuInput) && !((kind == eQuMix) && (channel < eQuMix5));

        for (int side = 0; side < (wide ? 2 : 1); side++) {
            bool   there  = qu_meter(model, channel, eQuMeterIn, side == 1, &db);
            double wanted = fx ? ((((channel & 3) * 32) + ((kind == eQuFxSend) ? 0 : 3) + side)) : ((channel * 32) + (side * 10) + (source ? 0 : 1));

            CHECK(there == (has && (kind != eQuDca) && (kind != eQuMuteGroup)));
            CHECK(!there || ((db * 256.0) == wanted));
            seen += there ? 1 : 0;
        }
    }

    CHECK(seen > 30);
    CHECK(qu_meter_pafl(model, true, &db) && ((db * 256.0) == -18999.0));
    CHECK(qu_meter_rta(model, 0, &db) && ((db * 256.0) == (-19000.0 + 16.0 + 31.0 + 2.0)));

    // another number of them: none shown, and it is said
    qu_parse(&parser, out, qu_pack_meters(out, 0, meters, n + 1), heard, &to);
    CHECK((atomic_load(&model->meters) == 1) && (atomic_load(&model->oddMeters) == (n + 1)));
    free(model);
}

static void log_heard(void * user, const tQuEvent * event) {
    (void)user;
    qu_log_event("in", event);
}

static void test_limits(void) {
    static const int kChannels[QU_MODELS] = {0, 41, 55, 65, 65, 65};
    tQuModel *       model                = malloc(sizeof(*model));

    qu_model_clear(model);
    CHECK((qu_channels(model) == 55) && !qu_model_known(model));        // not known: as a Qu-24

    for (int number = 0; number < QU_MODELS; number++) {
        atomic_store(&model->model, (uint8_t)number);

        for (int channel = 0; channel < QU_CHANNELS; channel++) {
            for (int index = 0; index < QU_INDEXES; index++) {
                CHECK(!qu_may_edit(model, channel, eQuShutdown, index));
                CHECK(!qu_may_edit(model, channel, eQuGroupMode, index));
                CHECK(!qu_may_edit(model, channel, eQuSnakePatch, index));

                for (int id = 0; id < QU_IDS; id++) {
                    CHECK(!qu_may_edit(model, channel, id, index) || (qu_has_channel(model, channel) && qu_may_edit(NULL, channel, id, index)));
                }
            }
        }

        if (number > 0) {
            CHECK(qu_channels(model) == kChannels[number]);
            CHECK(qu_channel_at(model, kChannels[number]) == -1);
            test_meters_of(number);
        }
    }

    atomic_store(&model->model, QU_MODEL_QU24);
    CHECK(qu_may_edit(model, eQuIn1 + 23, eQuFader, 0));
    CHECK(!qu_may_edit(model, eQuIn1 + 24, eQuFader, 0));
    CHECK(!qu_may_edit(model, eQuIn1, eQuGeqGain, 3));
    CHECK(!qu_may_edit(model, eQuMainLr, eQuSend, 0));
    CHECK(qu_may_edit(model, eQuMainLr, eQuSend, 0x0C));
    CHECK(qu_may_edit(model, eQuIn1, eQuAssign, 0x09) && !qu_may_edit(model, eQuIn1, eQuAssign, 0x0A));

    atomic_store(&model->model, QU_MODEL_QU16);
    CHECK(qu_may_edit(model, eQuIn1 + 15, eQuFader, 0) && !qu_may_edit(model, eQuIn1 + 16, eQuFader, 0));
    CHECK(qu_may_edit(model, eQuIn1, eQuSend, 0x11) && !qu_may_edit(model, eQuIn1, eQuSend, 0x12));
    CHECK(!qu_may_edit(model, eQuIn1, eQuAssign, 0x08) && !qu_may_edit(model, eQuMainLr, eQuSend, 0x0C));
    CHECK(!qu_has_channel(model, eQuGrp1) && !qu_has_channel(model, eQuMtx1) && !qu_has_channel(model, eQuFx1 + 2) && qu_has_channel(model, eQuRet1 + 3));

    atomic_store(&model->model, QU_MODEL_QU32);
    CHECK(qu_may_edit(model, eQuIn1 + 31, eQuFader, 0) && qu_may_edit(model, eQuIn1, eQuAssign, 0x0B) && qu_may_edit(model, eQuGrp1 + 3, eQuGeqGain, 27));
    free(model);
}

// A file from a bigger mixer, and one from a smaller, against this one
static void test_other_model(void) {
    static tQuChange changes[QU_CHANGES_MAX];
    tQuModel *       small = malloc(sizeof(*small)), * big = malloc(sizeof(*big));
    unsigned int     all  = (1u << eQuParts) - 1;

    qu_model_clear(small);
    qu_model_clear(big);
    atomic_store(&small->model, QU_MODEL_QU16);
    atomic_store(&big->model, QU_MODEL_QU32);

    for (int i = 0; i < qu_channels(big); i++) {
        qu_put(big, qu_channel_at(big, i), eQuFader, 0, 98);
        qu_put_name(big, qu_channel_at(big, i), "Abc");
        atomic_store(&big->mute[qu_channel_at(big, i)], 1);
    }

    for (int i = 0; i < qu_channels(small); i++) {
        qu_put(small, qu_channel_at(small, i), eQuFader, 0, 10);
    }

    int              down = qu_store_compare(small, big, all, -1, changes, QU_CHANGES_MAX);

    for (int i = 0; i < down; i++) {
        CHECK(qu_has_channel(small, changes[i].channel));
    }

    int              up   = qu_store_compare(big, small, all, -1, changes, QU_CHANGES_MAX);

    for (int i = 0; i < up; i++) {
        CHECK(qu_has_channel(small, changes[i].channel));               // no name emptied or mute lifted that the file has not
    }

    CHECK((down == up) && (down == ((41 * 3) - 4)));                    // a mute group has no fader
    free(small);
    free(big);
}

// All of a session's kinds, and nothing in it that says whose it is
static void test_log(const char * file) {
    static uint8_t bytes[80000];
    static char    text[600000];
    const char *   path        = "build/quTest-log.txt";
    size_t         length      = load(file, bytes, sizeof(bytes));
    uint8_t        out[QU_MESSAGE_BYTES];
    int16_t        meters[590] = {0};
    static uint8_t frame[QU_METERS * 3];
    tQuParser      parser;
    const uint8_t  odd[]       = {0xF0, 0x00, 0x00, 0x1A, 0x50, 0x11, 0x01, 0x00, 0x00, 0x33, 0x05, 0xF7};

    qu_log("nowhere to go");
    CHECK(!qu_log_on() && !qu_log_start("build/no such folder/log.txt", "x") && !qu_log_on());
    CHECK(qu_log_start(path, "about") && qu_log_on());
    qu_parser_init(&parser);
    qu_parse(&parser, bytes, length, log_heard, NULL);
    qu_parse(&parser, out, qu_write_name(out, 0, true, eQuIn1, "Secret"), log_heard, NULL);
    qu_parse(&parser, odd, sizeof(odd), log_heard, NULL);
    qu_parse(&parser, frame, qu_pack_meters(frame, 0, meters, 590), log_heard, NULL);
    qu_parse(&parser, frame, qu_pack_meters(frame, 0, meters, 590), log_heard, NULL);
    qu_log_sent(out, qu_write_nrpn(out, 0, eQuIn1, eQuFader, 7, 98));
    qu_log_stop();
    CHECK(!qu_log_on());

    FILE *         f           = fopen(path, "r");
    size_t         n           = fread(text, 1, sizeof(text) - 1, f);

    fclose(f);
    remove(path);
    text[n] = '\0';
    CHECK(strncmp(text, "about\n", 6) == 0);
    CHECK((strstr(text, "in hello: model 2 (Qu-24), firmware 1.99") != NULL) && (strstr(text, "in end of state") != NULL));
    CHECK((strstr(text, "in name 20, 6 letters") != NULL) && (strstr(text, "Secret") == NULL));
    CHECK(strstr(text, "in not understood, 11 bytes: f0 00 00 1a 50 11 01 00 00 33 05") != NULL);
    CHECK(strstr(text, "out set 20 17 07 98") != NULL);

    char *         first       = strstr(text, "in meters, 590 values");

    CHECK((first != NULL) && (strstr(first + 1, "in meters") == NULL));         // now and then only
}

static bool reads_as(const char * path, const char * text) {
    tQuModel * model = malloc(sizeof(*model));
    FILE *     f     = fopen(path, "w");

    fputs(text, f);
    fclose(f);

    bool       good  = qu_store_read(model, path);

    free(model);
    return good;
}

static void test_store(const char * file) {
    static uint8_t   bytes[80000];
    static tQuChange changes[QU_CHANGES_MAX];
    const char *     path   = "build/quTest.quset";
    size_t           length = load(file, bytes, sizeof(bytes));
    tQuModel *       model = malloc(sizeof(*model)), * kept = malloc(sizeof(*kept));
    tHeard           to     = {.model = model};
    tQuParser        parser;
    unsigned int     all    = (1u << eQuParts) - 1;

    qu_model_clear(model);
    qu_parser_init(&parser);
    qu_parse(&parser, bytes, length, heard, &to);
    qu_put_name(model, eQuIn1, " A  b");
    atomic_store(&model->mute[eQuIn1 + 5], 1);
    CHECK(qu_store_write(model, path) && qu_store_read(kept, path));
    CHECK(same(model, kept));
    CHECK(qu_store_compare(model, kept, all, -1, changes, QU_CHANGES_MAX) == 0);
    CHECK(!qu_store_write(model, "build/no such folder/x.quset"));

    // one of each part, and what is never put back
    atomic_store(&model->mute[eQuIn1 + 5], 0);
    atomic_store(&model->mute[eQuMainLr], 1);
    qu_put(model, eQuIn1, eQuFader, 0, 99);
    qu_put(model, eQuIn1, eQuLfGain, 0, 99);
    qu_put(model, eQuIn1, eQuGain, 0, 99);
    qu_put(model, eQuIn1, eQuPhantom, 0, 1);
    qu_put(model, eQuIn1 + 1, eQuDcaGroups, 0, 0x05);
    qu_put(kept, eQuIn1 + 1, eQuDcaGroups, 0, 0x06);
    qu_put_name(model, eQuIn1, "Kick");
    qu_put(model, eQuGrp1, eQuGroupMode, 0, 1 - qu_value(kept, eQuGrp1, eQuGroupMode, 0));
    qu_put(model, eQuIn1, eQuPafl, 0, 1);
    qu_put(kept, eQuIn1, eQuPafl, 0, 0);
    CHECK(qu_store_compare(model, kept, all, -1, changes, QU_CHANGES_MAX) == 9);
    CHECK(qu_store_compare(model, kept, all & ~(1u << eQuPartPhantom), -1, changes, QU_CHANGES_MAX) == 8);
    CHECK(qu_store_compare(model, kept, 1u << eQuPartGroups, -1, changes, QU_CHANGES_MAX) == 2);
    CHECK(qu_store_compare(model, kept, all, eQuIn1, changes, QU_CHANGES_MAX) == 5);
    CHECK(qu_store_compare(model, kept, all, -1, changes, 3) == 3);

    CHECK((qu_store_beyond(model, kept, -1) == 1) && (qu_store_beyond(model, kept, eQuIn1) == 0) && (qu_store_beyond(kept, kept, -1) == 0));

    int count = qu_store_compare(model, kept, all, -1, changes, QU_CHANGES_MAX);

    qu_store_order(changes, count);
    CHECK((changes[0].id == QU_MUTE_ID) && (changes[0].saved == 1));
    CHECK((changes[count - 1].id == QU_MUTE_ID) && (changes[count - 1].saved == 0));
    CHECK(changes[count - 2].part == eQuPartLevels);

    for (int i = 0; i < count; i++) {
        CHECK(!qu_store_same(model, &changes[i]) && qu_store_same(kept, &changes[i]));
    }

    CHECK(reads_as(path, "QuPanel settings 1\nset 20 17 00 98\nend\n"));
    CHECK(reads_as(path, "QuPanel settings 1\r\nset 20 17 00 98\r\nend\r\n"));
    CHECK(!reads_as(path, "QuPanel settings 1\nset 20 17 00 98\n"));          // cut short
    CHECK(!reads_as(path, "QuPanel settings 1\nset 20 17 00 128\nend\n"));
    CHECK(!reads_as(path, "QuPanel settings 1\nset 80 17 00 1\nend\n"));
    CHECK(!reads_as(path, "QuPanel settings 1\nset 20 17 40 1\nend\n"));
    CHECK(!reads_as(path, "QuPanel settings 1\nmute 20 -1\nend\n"));
    CHECK(!reads_as(path, "QuPanel settings 1\nrubbish\nend\n"));
    CHECK(!reads_as(path, "QuPanel settings 2\nend\n") && !reads_as(path, ""));
    remove(path);
    free(model);
    free(kept);
}

int main(int argc, char ** argv) {
    test_messages();
    test_meters();
    test_laws();
    test_limits();
    test_other_model();
    test_log((argc > 1) ? argv[1] : "test/state.hex");
    test_state((argc > 1) ? argv[1] : "test/state.hex");
    test_store((argc > 1) ? argv[1] : "test/state.hex");
    printf(gFailed ? "%d failed\n" : "messages, model and laws: passed\n", gFailed);
    return gFailed ? 1 : 0;
}

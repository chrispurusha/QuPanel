/*
 * QuPanel - the mixer's MIDI messages.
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
// Notes: Docs/code-notes/quProtocol.md - "// notes §k" refers there.

#ifndef QU_PROTOCOL_H
#define QU_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define QU_PORT             (51325)
#define QU_CHANNELS         (128)
#define QU_IDS              (128)
#define QU_INDEXES          (40)       // the dSNAKE's sockets need the most
#define QU_NAME_BYTES       (8)        // 7 and a 0
#define QU_NAME_WRITTEN     (6)
#define QU_SCENES           (100)
#define QU_BANDS            (28)
#define QU_METERS           (830)      // the most a model sends, the Qu-24: notes §2
#define QU_MODEL_QU16       (1)        // as the greeting numbers them
#define QU_MODEL_QU24       (2)
#define QU_MODEL_QU32       (3)
#define QU_MODEL_QUPAC      (4)
#define QU_MODEL_QUSB       (5)
#define QU_MODELS           (6)        // 0 is none of them
#define QU_UNKNOWN          (0xFF)
#define QU_SYSEX_BYTES      (4096)
#define QU_MESSAGE_BYTES    (32)
#define QU_ALL_CALL         (0x7F)

typedef enum {              // the NRPN's parameter numbers
    eQuLfGain       = 0x01,
    eQuLfFreq       = 0x02,
    eQuLfWidth      = 0x03,
    eQuLfType       = 0x04,
    eQuLmGain       = 0x05,
    eQuLmFreq       = 0x06,
    eQuLmWidth      = 0x07,
    eQuHmGain       = 0x09,
    eQuHmFreq       = 0x0A,
    eQuHmWidth      = 0x0B,
    eQuHfGain       = 0x0D,
    eQuHfFreq       = 0x0E,
    eQuHfWidth      = 0x0F,
    eQuHfType       = 0x10,
    eQuPeqIn        = 0x11,
    eQuUsbSource    = 0x12,
    eQuHpfFreq      = 0x13,
    eQuHpfIn        = 0x14,
    eQuPan          = 0x16,
    eQuFader        = 0x17,
    eQuLrAssign     = 0x18,
    eQuGain         = 0x19,
    eQuSend         = 0x20,
    eQuDcaGroups    = 0x40, // four bits here: notes §3
    eQuGateAttack   = 0x41,
    eQuGateRelease  = 0x42,
    eQuGateHold     = 0x43,
    eQuGateThresh   = 0x44,
    eQuGateDepth    = 0x45,
    eQuGateIn       = 0x46,
    eQuFxTime       = 0x48,
    eQuFxTimeFine   = 0x49,
    eQuPre          = 0x50,
    eQuPafl         = 0x51,
    eQuUsbTrim      = 0x52,
    eQuStereoTrim   = 0x54,
    eQuAssign       = 0x55,
    eQuSnakeSource  = 0x57,
    eQuSnakeGain    = 0x58,
    eQuSnakePad     = 0x59,
    eQuSnakePhantom = 0x5A,
    eQuMuteGroups   = 0x5C, // and here
    eQuSnakePatch   = 0x5D,
    eQuGroupMode    = 0x5E,
    eQuShutdown     = 0x5F, // never sent
    eQuCompType     = 0x61,
    eQuCompAttack   = 0x62,
    eQuCompRelease  = 0x63,
    eQuCompKnee     = 0x64,
    eQuCompRatio    = 0x65,
    eQuCompThresh   = 0x66,
    eQuCompGain     = 0x67,
    eQuCompIn       = 0x68,
    eQuPhantom      = 0x69,
    eQuPolarity     = 0x6A,
    eQuInsertIn     = 0x6B,
    eQuDelayTime    = 0x6C,
    eQuDelayIn      = 0x6D,
    eQuGeqGain      = 0x70,
    eQuGeqIn        = 0x71,
} tQuId;

typedef enum {
    eQuNrpn = 0,
    eQuMute,                // value: 1 muted
    eQuSceneRecalled,       // value: 0 .. 99
    eQuHello,               // the start of a state: midi, value the model, major, minor
    eQuEndSync,
    eQuName,                // from the mixer
    eQuMeters,              // data: as sent
    eQuOther,               // a system exclusive message not known here. data: all of it
    eQuAskState,            // the rest go to the mixer
    eQuAskName,
    eQuSetName,
    eQuAskMeters,           // value: on
    eQuRelay,               // between copies of this program: notes §4. value: locked; text: the mixer's address
    eQuLock,                // value: locked
} tQuEventKind;

typedef struct {
    tQuEventKind    kind;
    uint8_t         channel, id, index, value;
    uint8_t         midi, major, minor;
    char            text[64];
    const uint8_t * data;
    size_t          length;
} tQuEvent;

typedef void (*tQuHeard)(void * user, const tQuEvent * event);

typedef struct {
    uint8_t status, data[2];
    int     have;
    bool    inSysex;
    size_t  length;
    uint8_t sysex[QU_SYSEX_BYTES];
    int     channel, id, value;         // of the NRPN being put together, -1 none
} tQuParser;

void qu_parser_init(tQuParser * parser);
void qu_parse(tQuParser * parser, const uint8_t * bytes, size_t length, tQuHeard heard, void * user);

// Each writes one message, QU_MESSAGE_BYTES at the most unless said, and gives its length
size_t qu_write_nrpn(uint8_t * out, uint8_t midi, uint8_t channel, uint8_t id, uint8_t index, uint8_t value);
size_t qu_write_mute(uint8_t * out, uint8_t midi, uint8_t channel, bool muted);
size_t qu_write_scene(uint8_t * out, uint8_t midi, uint8_t scene);
size_t qu_write_name(uint8_t * out, uint8_t midi, bool fromMixer, uint8_t channel, const char * name);
size_t qu_write_ask_state(uint8_t * out);
size_t qu_write_ask_meters(uint8_t * out, bool on);
size_t qu_write_hello(uint8_t * out, uint8_t midi, uint8_t model, uint8_t major, uint8_t minor);
size_t qu_write_end_sync(uint8_t * out, uint8_t midi);
size_t qu_write_relay(uint8_t * out, bool locked, const char * address);        // up to 80 bytes
size_t qu_write_lock(uint8_t * out, bool locked);

int qu_unpack_meters(const uint8_t * data, size_t length, int16_t * out, int most);      // 1/256 dB; how many
size_t qu_pack_meters(uint8_t * out, uint8_t midi, const int16_t * meters, int count);   // the whole message; count x 2.3 + 12 bytes

// notes §3
bool qu_has_index(uint8_t id);
bool qu_is_groups(uint8_t id);
uint8_t qu_wire_index(uint8_t id, uint8_t index);

#endif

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

#include <string.h>

#include "quProtocol.h"

#define HEADER_BYTES    (9)
#define RELAY_BYTES     (4)
#define METER_OFFSET    (0x8000)

static const uint8_t kHeader[HEADER_BYTES - 1] = {0xF0, 0x00, 0x00, 0x1A, 0x50, 0x11, 0x01, 0x00};   // then the MIDI channel
static const uint8_t kRelay[RELAY_BYTES]       = {0xF0, 0x7D, 'Q', 'P'};

typedef enum {
    eSayAskName   = 0x01,
    eSayName      = 0x02,
    eSaySetName   = 0x03,
    eSayAskState  = 0x10,
    eSayHello     = 0x11,
    eSayAskMeters = 0x12,
    eSayMeters    = 0x13,
    eSayEndSync   = 0x14,
} tSay;

// ---- What a parameter's index means --------------------------------------------------------------------------------

bool qu_has_index(uint8_t id) {
    switch (id) {
        case eQuPan:
        case eQuSend:
        case eQuPre:
        case eQuAssign:
        case eQuSnakeGain:
        case eQuSnakePad:
        case eQuSnakePhantom:
        case eQuGeqGain:
        case eQuFxTime:
        case eQuFxTimeFine:
            return true;

        default:
            return false;
    }
}

bool qu_is_groups(uint8_t id) {
    return (id == eQuDcaGroups) || (id == eQuMuteGroups);
}

uint8_t qu_wire_index(uint8_t id, uint8_t index) {
    if (qu_has_index(id)) {
        return index;
    }

    switch (id) {
        case eQuPeqIn:
        case eQuUsbSource:
        case eQuHpfIn:
        case eQuGateIn:
        case eQuSnakeSource:
        case eQuSnakePatch:
        case eQuGroupMode:
        case eQuCompIn:
        case eQuDelayIn:
        case eQuGeqIn:
            return 0;

        default:
            return 7;
    }
}

// ---- Reading -------------------------------------------------------------------------------------------------------

void qu_parser_init(tQuParser * parser) {
    memset(parser, 0, sizeof(*parser));
    parser->channel = -1;
    parser->id      = -1;
    parser->value   = -1;
}

static void copy_text(tQuEvent * event, const uint8_t * from, size_t length) {
    size_t n = 0;

    for (size_t i = 0; (i < length) && (from[i] != 0) && (n < (sizeof(event->text) - 1)); i++) {
        event->text[n++] = ((from[i] >= 0x20) && (from[i] < 0x7F)) ? (char)from[i] : '?';
    }

    event->text[n] = '\0';
}

// s: from F0 to the byte before F7
static void read_sysex(const uint8_t * s, size_t length, tQuHeard heard, void * user) {
    tQuEvent        event = {0};

    if ((length > (RELAY_BYTES + 1)) && (memcmp(s, kRelay, RELAY_BYTES) == 0)) {
        event.kind  = (s[RELAY_BYTES] == 1) ? eQuRelay : eQuLock;
        event.value = s[RELAY_BYTES + 1];
        copy_text(&event, s + RELAY_BYTES + 2, length - RELAY_BYTES - 2);
        heard(user, &event);
        return;
    }

    if ((length <= HEADER_BYTES) || (memcmp(s, kHeader, HEADER_BYTES - 1) != 0)) {
        event = (tQuEvent){
            .kind = eQuOther, .data = s, .length = length
        };
        heard(user, &event);
        return;
    }
    const uint8_t * body  = s + HEADER_BYTES + 1;
    size_t          rest  = length - HEADER_BYTES - 1;

    event.midi = s[HEADER_BYTES - 1] & 0x0F;

    switch (s[HEADER_BYTES]) {
        case eSayHello:

            if (rest < 3) {
                return;
            }
            event.kind    = eQuHello;
            event.value   = body[0];
            event.major   = body[1];
            event.minor   = body[2];
            break;

        case eSayEndSync:
            event.kind    = eQuEndSync;
            break;

        case eSayName:
        case eSaySetName:

            if (rest < 1) {
                return;
            }
            event.kind    = (s[HEADER_BYTES] == eSayName) ? eQuName : eQuSetName;
            event.channel = body[0];
            copy_text(&event, body + 1, rest - 1);
            break;

        case eSayAskName:

            if (rest < 1) {
                return;
            }
            event.kind    = eQuAskName;
            event.channel = body[0];
            break;

        case eSayMeters:
            event.kind    = eQuMeters;
            event.data    = body;
            event.length  = rest;
            break;

        case eSayAskState:
            event.kind    = eQuAskState;
            break;

        case eSayAskMeters:
            event.kind    = eQuAskMeters;
            event.value   = (rest > 0) ? body[0] : 0;
            break;

        default:
            event.kind    = eQuOther;
            event.data    = s;
            event.length  = length;
            break;
    }
    heard(user, &event);
}

static void read_control(tQuParser * parser, tQuHeard heard, void * user) {
    uint8_t value = parser->data[1];

    switch (parser->data[0]) {
        case 0x63:
            parser->channel = value;
            parser->id      = -1;
            parser->value   = -1;
            break;

        case 0x62:
            parser->id      = value;
            parser->value   = -1;
            break;

        case 0x06:
            parser->value   = value;
            break;

        case 0x26:

            if ((parser->channel >= 0) && (parser->id >= 0) && (parser->value >= 0)) {
                tQuEvent event = {.kind = eQuNrpn, .channel = (uint8_t)parser->channel, .id = (uint8_t)parser->id, .value = (uint8_t)parser->value, .index = value};

                event.midi    = parser->status & 0x0F;
                parser->value = -1;
                heard(user, &event);
            }
            break;

        default:            // the scenes' bank: only the first is used
            break;
    }
}

static void read_message(tQuParser * parser, tQuHeard heard, void * user) {
    tQuEvent event = {.midi = parser->status & 0x0F};

    switch (parser->status & 0xF0) {
        case 0x90:

            if (parser->data[1] != 0) {         // 0 is the key let go
                event.kind    = eQuMute;
                event.channel = parser->data[0];
                event.value   = (parser->data[1] >= 0x40);
                heard(user, &event);
            }
            break;

        case 0xB0:
            read_control(parser, heard, user);
            break;

        case 0xC0:

            if (parser->data[0] < QU_SCENES) {
                event.kind  = eQuSceneRecalled;
                event.value = parser->data[0];
                heard(user, &event);
            }
            break;

        default:
            break;
    }
}

static int data_bytes(uint8_t status) {
    return ((status & 0xE0) == 0xC0) ? 1 : 2;
}

void qu_parse(tQuParser * parser, const uint8_t * bytes, size_t length, tQuHeard heard, void * user) {
    for (size_t i = 0; i < length; i++) {
        uint8_t b = bytes[i];

        if (b >= 0xF8) {                        // active sensing may come in the middle of anything
            continue;
        }

        if (b == 0xF0) {
            parser->inSysex = true;
            parser->length  = 0;
            parser->status  = 0;
        } else if ((b == 0xF7) && parser->inSysex) {
            parser->inSysex = false;

            if (parser->length <= QU_SYSEX_BYTES) {
                read_sysex(parser->sysex, parser->length, heard, user);
            }
            continue;
        } else if (b >= 0x80) {
            parser->inSysex = false;            // cut short
            parser->status  = (b < 0xF0) ? b : 0;
            parser->have    = 0;
            continue;
        }

        if (parser->inSysex) {
            if (parser->length < QU_SYSEX_BYTES) {
                parser->sysex[parser->length] = b;
            }
            parser->length += (parser->length <= QU_SYSEX_BYTES) ? 1 : 0;       // one over: too long, and dropped
        } else if (parser->status != 0) {
            parser->data[parser->have++] = b;

            if (parser->have == data_bytes(parser->status)) {
                parser->have = 0;
                read_message(parser, heard, user);
            }
        }
    }
}

// ---- Writing -------------------------------------------------------------------------------------------------------

static size_t header(uint8_t * out, uint8_t midi, tSay say) {
    memcpy(out, kHeader, HEADER_BYTES - 1);
    out[HEADER_BYTES - 1] = midi;
    out[HEADER_BYTES]     = (uint8_t)say;
    return HEADER_BYTES + 1;
}

size_t qu_write_nrpn(uint8_t * out, uint8_t midi, uint8_t channel, uint8_t id, uint8_t index, uint8_t value) {
    const uint8_t pairs[4][2] = {{0x63, channel}, {0x62, id}, {0x06, value}, {0x26, index}};

    for (int i = 0; i < 4; i++) {
        *out++ = 0xB0 | (midi & 0x0F);
        *out++ = pairs[i][0];
        *out++ = pairs[i][1] & 0x7F;
    }

    return 12;
}

size_t qu_write_mute(uint8_t * out, uint8_t midi, uint8_t channel, bool muted) {
    const uint8_t message[6] = {0x90 | (midi & 0x0F), channel & 0x7F, muted ? 0x7F : 0x3F, 0x90 | (midi & 0x0F), channel & 0x7F, 0x00};

    memcpy(out, message, sizeof(message));
    return sizeof(message);
}

size_t qu_write_scene(uint8_t * out, uint8_t midi, uint8_t scene) {
    const uint8_t control    = 0xB0 | (midi & 0x0F);
    const uint8_t message[8] = {control, 0x00, 0x00, control, 0x20, 0x00, 0xC0 | (midi & 0x0F), scene & 0x7F};

    memcpy(out, message, sizeof(message));
    return sizeof(message);
}

size_t qu_write_name(uint8_t * out, uint8_t midi, bool fromMixer, uint8_t channel, const char * name) {
    size_t n     = header(out, midi, fromMixer ? eSayName : eSaySetName);
    int    bytes = fromMixer ? (QU_NAME_BYTES - 1) : QU_NAME_WRITTEN;
    bool   ended = false;

    out[n++] = channel & 0x7F;

    for (int i = 0; i < bytes; i++) {
        ended    = ended || (name[i] == '\0');
        out[n++] = ended ? 0 : ((uint8_t)name[i] & 0x7F);
    }

    out[n++] = 0xF7;
    return n;
}

size_t qu_write_ask_state(uint8_t * out) {
    size_t n = header(out, QU_ALL_CALL, eSayAskState);

    out[n++] = 0;
    out[n++] = 0xF7;
    return n;
}

size_t qu_write_ask_meters(uint8_t * out, bool on) {
    size_t n = header(out, QU_ALL_CALL, eSayAskMeters);

    out[n++] = on ? 1 : 0;
    out[n++] = 0xF7;
    return n;
}

size_t qu_write_hello(uint8_t * out, uint8_t midi, uint8_t model, uint8_t major, uint8_t minor) {
    size_t n = header(out, midi, eSayHello);

    out[n++] = model & 0x7F;
    out[n++] = major & 0x7F;
    out[n++] = minor & 0x7F;
    out[n++] = 0xF7;
    return n;
}

size_t qu_write_end_sync(uint8_t * out, uint8_t midi) {
    size_t n = header(out, midi, eSayEndSync);

    out[n++] = 0xF7;
    return n;
}

size_t qu_write_relay(uint8_t * out, bool locked, const char * address) {
    size_t n = RELAY_BYTES;

    memcpy(out, kRelay, RELAY_BYTES);
    out[n++] = 1;
    out[n++] = locked ? 1 : 0;

    for (int i = 0; (i < 63) && (address[i] != '\0'); i++) {
        out[n++] = (uint8_t)address[i] & 0x7F;
    }

    out[n++] = 0xF7;
    return n;
}

size_t qu_write_lock(uint8_t * out, bool locked) {
    memcpy(out, kRelay, RELAY_BYTES);
    out[RELAY_BYTES]     = 2;
    out[RELAY_BYTES + 1] = locked ? 1 : 0;
    out[RELAY_BYTES + 2] = 0xF7;
    return RELAY_BYTES + 3;
}

// ---- Meters: notes §2 ----------------------------------------------------------------------------------------------

int qu_unpack_meters(const uint8_t * data, size_t length, int16_t * out, int most) {
    int     count = 0, half = 0;
    uint8_t low = 0;

    for (size_t i = 0; i < length; i += 8) {
        for (size_t k = 1; (k < 8) && ((i + k) < length); k++) {
            uint8_t whole = (uint8_t)(data[i + k] | (((data[i] >> (7 - k)) & 1) << 7));

            if (half == 0) {
                low  = whole;
                half = 1;
            } else {
                half = 0;

                if (count < most) {
                    out[count++] = (int16_t)((low | (whole << 8)) - METER_OFFSET);
                }
            }
        }
    }

    return count;
}

size_t qu_pack_meters(uint8_t * out, uint8_t midi, const int16_t * meters, int count) {
    size_t n   = header(out, midi, eSayMeters);
    size_t top = 0;

    for (int i = 0; i < (count * 2); i++) {
        uint16_t raw   = (uint16_t)(meters[i / 2] + METER_OFFSET);
        uint8_t  whole = (uint8_t)(((i % 2) == 0) ? (raw & 0xFF) : (raw >> 8));

        if ((i % 7) == 0) {
            top      = n++;
            out[top] = 0;
        }
        out[top] |= (uint8_t)((whole >> 7) << (6 - (i % 7)));
        out[n++]  = whole & 0x7F;
    }

    out[n++] = 0xF7;
    return n;
}

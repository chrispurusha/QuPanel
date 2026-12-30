/*
 * QuPanel - what the mixer's numbers mean.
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
// Notes: Docs/code-notes/quLaws.md - "// notes §k" refers there.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "quLaws.h"
#include "quStore.h"

#define TOP            (127.0)
#define RATE           (48000.0)
#define PAN_MIDDLE     (0x25)
#define PAN_TOP        (0x4A)
#define INPUT_DELAY    (0x40)
#define ZERO           (0x40)
#define TEXT_NONE      "--"

typedef struct {
    int    value;
    double db;
} tPoint;

// ---- Numbers -------------------------------------------------------------------------------------------------------

double qu_fader_db(int value) {
    static const tPoint kPoints[] = {{0x01, -58.75}, {0x0C, -45}, {0x10, -40}, {0x17, -35}, {0x1F, -30}, {0x27, -25}, {0x2F, -20}, {0x36, -15}, {0x3F, -10}, {0x4F, -5}, {0x62, 0}, {0x72, 5}, {0x7F, 10}};
    int                 last      = (int)(sizeof(kPoints) / sizeof(kPoints[0])) - 1;

    if (value <= 0) {
        return QU_MINUS_INFINITY;
    }

    for (int i = 0; i < last; i++) {
        if (value <= kPoints[i + 1].value) {
            double along = (double)(value - kPoints[i].value) / (kPoints[i + 1].value - kPoints[i].value);

            return kPoints[i].db + (along * (kPoints[i + 1].db - kPoints[i].db));
        }
    }

    return kPoints[last].db;
}

static double line(int value, double low, double high) {
    return low + ((high - low) * value / TOP);
}

static double curve(int value, double low, double high) {
    return low * pow(high / low, value / TOP);
}

// 0 is at 0x40, so the two halves differ by a step
static double about_zero(int value, double most) {
    return (value - ZERO) * most / ((value < ZERO) ? 64.0 : 63.0);
}

double qu_frequency(int value) {
    return curve(value, 20.0, 20000.0);
}

double qu_width(int value) {
    return curve(value, 1.5, 1.0 / 9.0);
}

double qu_eq_db(int value) {
    return about_zero(value, 12.0);
}

double qu_gate_threshold(int value) {
    return line(value, -72.0, 18.0);
}

double qu_gate_depth(int value) {
    return line(value, 0.0, 60.0);
}

double qu_comp_threshold(int value) {
    return line(value, -46.0, 18.0);
}

double qu_comp_ratio(int value) {           // notes §1
    return (value >= 127) ? INFINITY : (1.0 / (1.0 - (value / TOP)));
}

double qu_comp_gain(int value) {
    return line(value, 0.0, 18.0);
}

static double delay_ms(int value) {
    return value * 170.0 / TOP;
}

// ---- Words ---------------------------------------------------------------------------------------------------------

const char * qu_label(int id) {
    switch (id) {
        case eQuLfGain: case eQuLmGain: case eQuHmGain: case eQuHfGain: case eQuGain: case eQuSnakeGain: case eQuCompGain: case eQuGeqGain:
            return "Gain";

        case eQuLfFreq: case eQuLmFreq: case eQuHmFreq: case eQuHfFreq: case eQuHpfFreq:
            return "Freq";

        case eQuLfWidth: case eQuLmWidth: case eQuHmWidth: case eQuHfWidth:
            return "Width";

        case eQuGateAttack: case eQuCompAttack:   return "Attack";

        case eQuGateRelease: case eQuCompRelease: return "Release";

        case eQuGateHold:                         return "Hold";

        case eQuGateThresh: case eQuCompThresh:   return "Threshold";

        case eQuGateDepth:                        return "Depth";

        case eQuCompRatio:                        return "Ratio";

        case eQuUsbTrim: case eQuStereoTrim:      return "Trim";

        case eQuDelayTime:                        return "Delay";

        case eQuPan:                              return "Pan";

        case eQuFader:                            return "Fader";

        case eQuSend:                             return "Send";

        default:                                  return "";
    }
}

const char * qu_full_label(int id) {
    static const struct {
        int          id;
        const char * text;
    } kLabels[] = {
        {QU_MUTE_ID,      "Mute"           }, {QU_NAME_ID,     "Name"            }, {eQuPeqIn,      "PEQ in"            }, {eQuUsbSource,  "Source USB"     },
        {eQuHpfFreq,      "High-pass freq" }, {eQuHpfIn,       "High-pass in"    }, {eQuLrAssign,   "On in LR"          }, {eQuGateAttack, "Gate attack"    },
        {eQuGateRelease,  "Gate release"   }, {eQuGateHold,    "Gate hold"       }, {eQuGateThresh, "Gate threshold"    }, {eQuGateDepth,  "Gate depth"     },
        {eQuGateIn,       "Gate in"        }, {eQuPre,         "Pre"             }, {eQuPafl,       "PAFL"              }, {eQuUsbTrim,    "USB trim"       },
        {eQuAssign,       "On"             }, {eQuSnakeSource, "Source dSNAKE"   }, {eQuSnakeGain,  "dSNAKE gain"       }, {eQuSnakePad,   "dSNAKE pad"     },
        {eQuSnakePhantom, "dSNAKE 48V"     }, {eQuCompType,    "Compressor type" }, {eQuCompAttack, "Compressor attack" }, {eQuCompKnee,   "Soft knee"      },
        {eQuCompRelease,  "Compressor rel."}, {eQuCompRatio,   "Compressor ratio"}, {eQuCompThresh, "Compressor thresh."}, {eQuCompGain,   "Compressor gain"},
        {eQuCompIn,       "Compressor in"  }, {eQuPhantom,     "48V"             }, {eQuPolarity,   "Polarity"          }, {eQuInsertIn,   "Insert in"      },
        {eQuDelayIn,      "Delay in"       }, {eQuGeqGain,     "GEQ "            }, {eQuGeqIn,      "GEQ in"            }, {eQuLfType,     "shape"          },
        {eQuHfType,       "shape"          },
    };

    for (size_t i = 0; i < (sizeof(kLabels) / sizeof(kLabels[0])); i++) {
        if (kLabels[i].id == id) {
            return kLabels[i].text;
        }
    }

    return qu_label(id);
}

bool qu_is_switch(int id) {
    switch (id) {
        case eQuPeqIn: case eQuUsbSource: case eQuHpfIn: case eQuLrAssign: case eQuGateIn: case eQuPre: case eQuPafl: case eQuAssign: case eQuSnakeSource:
        case eQuSnakePad: case eQuSnakePhantom: case eQuCompKnee: case eQuCompIn: case eQuPhantom: case eQuPolarity: case eQuInsertIn: case eQuDelayIn: case eQuGeqIn:
            return true;

        default:
            return false;
    }
}

int qu_top(int channel, int id) {
    if (qu_is_switch(id)) {
        return 1;
    }

    switch (id) {
        case eQuPan:       return PAN_TOP;

        case eQuCompType:  return 3;

        case eQuLfType:
        case eQuHfType:    return QU_SHELF;

        case eQuDelayTime:
        {
            tQuKind kind = qu_kind(channel);

            return ((kind == eQuInput) || (kind == eQuStereo) || (kind == eQuFxReturn)) ? INPUT_DELAY : 127;
        }

        default:           return 127;
    }
}

int qu_middle(int id) {
    switch (id) {
        case eQuPan:
            return PAN_MIDDLE;

        case eQuLfGain: case eQuLmGain: case eQuHmGain: case eQuHfGain: case eQuGeqGain: case eQuUsbTrim: case eQuStereoTrim:
            return ZERO;

        default:
            return -1;
    }
}

static void say_db(double db, char * out, size_t length) {
    if (db <= QU_MINUS_INFINITY) {
        snprintf(out, length, "-inf dB");
    } else {
        snprintf(out, length, (fabs(db) < 0.05) ? "0.0 dB" : "%+.1f dB", db);
    }
}

static void say_seconds(double seconds, char * out, size_t length) {
    if (seconds >= 0.9995) {
        snprintf(out, length, "%.2f s", seconds);
    } else {
        double ms = seconds * 1000.0;

        snprintf(out, length, (ms < 1.0) ? "%.2f ms" : ((ms < 100.0) ? "%.1f ms" : "%.0f ms"), ms);
    }
}

const char * qu_comp_type(int value) {
    static const char *const kTypes[] = {"Manual Peak", "Manual RMS", "Auto SlowOpto", "Auto PunchBag"};

    return ((value >= 0) && (value < 4)) ? kTypes[value] : TEXT_NONE;
}

const char * qu_band_name(int band) {
    static const char *const kBands[QU_BANDS] = {
        "31",  "40", "50",   "63",  "80", "100", "125",  "160", "200", "250", "315", "400", "500",  "630",
        "800", "1k", "1k25", "1k6", "2k", "2k5", "3k15", "4k",  "5k",  "6k3", "8k",  "10k", "12k5", "16k"
    };

    return kBands[band % QU_BANDS];
}

void qu_text(int channel, int id, int value, char * out, size_t length) {
    (void)channel;

    if (value < 0) {
        snprintf(out, length, TEXT_NONE);
        return;
    }

    switch (id) {
        case eQuFader:
        case eQuSend:
            say_db(qu_fader_db(value), out, length);
            break;

        case eQuLfGain: case eQuLmGain: case eQuHmGain: case eQuHfGain: case eQuGeqGain:
            say_db(qu_eq_db(value), out, length);
            break;

        case eQuUsbTrim:
        case eQuStereoTrim:
            say_db(about_zero(value, 24.0), out, length);
            break;

        case eQuGain:
            say_db(line(value, -5.0, 60.0), out, length);
            break;

        case eQuSnakeGain:
            say_db(line(value, 5.0, 60.0), out, length);
            break;

        case eQuCompGain:
            say_db(qu_comp_gain(value), out, length);
            break;

        case eQuCompThresh:
            say_db(qu_comp_threshold(value), out, length);
            break;

        case eQuGateThresh:
            say_db(qu_gate_threshold(value), out, length);
            break;

        case eQuGateDepth:
            snprintf(out, length, "%.1f dB", qu_gate_depth(value));
            break;

        case eQuCompRatio:

            if (value >= 127) {
                snprintf(out, length, "inf : 1");
            } else {
                snprintf(out, length, (qu_comp_ratio(value) < 10.0) ? "%.1f : 1" : "%.0f : 1", qu_comp_ratio(value));
            }
            break;

        case eQuLfFreq: case eQuLmFreq: case eQuHmFreq: case eQuHfFreq: case eQuHpfFreq:
        {
            double hertz = qu_frequency(value);

            if (hertz >= 999.5) {
                snprintf(out, length, "%.2f kHz", hertz / 1000.0);
            } else {
                snprintf(out, length, "%.0f Hz", hertz);
            }
            break;
        }

        case eQuLfWidth: case eQuLmWidth: case eQuHmWidth: case eQuHfWidth:
            snprintf(out, length, "%.2f oct", qu_width(value));
            break;

        case eQuLfType:
        case eQuHfType:
            snprintf(out, length, (value == QU_SHELF) ? "Shelf" : "Bell");
            break;

        case eQuGateAttack:
            say_seconds(curve(value, 0.00005, 0.3), out, length);
            break;

        case eQuGateRelease:
            say_seconds(curve(value, 0.01, 1.0), out, length);
            break;

        case eQuGateHold:
            say_seconds(curve(value, 0.01, 5.0), out, length);
            break;

        case eQuCompAttack:
            say_seconds(curve(value, 0.0003, 0.3), out, length);
            break;

        case eQuCompRelease:
            say_seconds(curve(value, 0.1, 2.0), out, length);
            break;

        case eQuDelayTime:
            snprintf(out, length, "%.1f ms", delay_ms(value));
            break;

        case eQuPan:

            if (value == PAN_MIDDLE) {
                snprintf(out, length, "Centre");
            } else {
                snprintf(out, length, "%c %d%%", (value < PAN_MIDDLE) ? 'L' : 'R', (abs(value - PAN_MIDDLE) * 100) / PAN_MIDDLE);
            }
            break;

        case eQuCompType:
            snprintf(out, length, "%s", qu_comp_type(value));
            break;

        case eQuCompKnee:
            snprintf(out, length, (value != 0) ? "Soft" : "Hard");
            break;

        default:

            if (qu_is_switch(id)) {
                snprintf(out, length, (value != 0) ? "In" : "Out");
            } else {
                snprintf(out, length, "%d", value);
            }
            break;
    }
}

// ---- Curves: notes §2 ----------------------------------------------------------------------------------------------

typedef struct {
    double b0, b1, b2, a0, a1, a2;
} tFilter;

static double response(const tFilter * f, double hertz) {
    double w = 2.0 * M_PI * fmin(hertz, RATE * 0.499) / RATE;
    double c1 = cos(w), c2 = cos(2.0 * w), s1 = sin(w), s2 = sin(2.0 * w);
    double topR = f->b0 + (f->b1 * c1) + (f->b2 * c2), topI = (f->b1 * s1) + (f->b2 * s2);
    double lowR = f->a0 + (f->a1 * c1) + (f->a2 * c2), lowI = (f->a1 * s1) + (f->a2 * s2);

    return 10.0 * log10(((topR * topR) + (topI * topI) + 1e-30) / ((lowR * lowR) + (lowI * lowI) + 1e-30));
}

static tFilter bell(double hertz, double db, double octaves) {
    double a = pow(10.0, db / 40.0), w = 2.0 * M_PI * hertz / RATE;
    double alpha = sin(w) * sinh(0.5 * log(2.0) * octaves * w / sin(w));

    return (tFilter){
        1.0 + (alpha * a), -2.0 * cos(w), 1.0 - (alpha * a), 1.0 + (alpha / a), -2.0 * cos(w), 1.0 - (alpha / a)
    };
}

static tFilter shelf(double hertz, double db, bool high) {
    double a = pow(10.0, db / 40.0), w = 2.0 * M_PI * hertz / RATE, c = cos(w) * (high ? -1.0 : 1.0);
    double root = 2.0 * sqrt(a) * sin(w) * M_SQRT1_2;
    double sign = high ? -1.0 : 1.0;

    return (tFilter){
        a * ((a + 1.0) - ((a - 1.0) * c) + root), sign * 2.0 * a * ((a - 1.0) - ((a + 1.0) * c)), a * ((a + 1.0) - ((a - 1.0) * c) - root),
        (a + 1.0) + ((a - 1.0) * c) + root, sign * -2.0 * ((a - 1.0) + ((a + 1.0) * c)), (a + 1.0) + ((a - 1.0) * c) - root
    };
}

int qu_band_id(int band, int part) {
    static const int kIds[4][4] = {{eQuLfGain, eQuLfFreq, eQuLfWidth, eQuLfType}, {eQuLmGain, eQuLmFreq, eQuLmWidth,        -1},
                                   {eQuHmGain, eQuHmFreq, eQuHmWidth,        -1}, {eQuHfGain, eQuHfFreq, eQuHfWidth, eQuHfType}};

    return kIds[band & 3][part & 3];
}

double qu_band_response(const tQuModel * model, int channel, int band, double hertz) {
    int     gain = qu_value(model, channel, qu_band_id(band, 0), 0), freq = qu_value(model, channel, qu_band_id(band, 1), 0);
    int     wide = qu_value(model, channel, qu_band_id(band, 2), 0), type = qu_value(model, channel, qu_band_id(band, 3), 0);
    tFilter filter;

    if ((gain < 0) || (freq < 0) || (wide < 0) || (gain == ZERO)) {
        return 0.0;
    }
    filter = (type == QU_SHELF) ? shelf(qu_frequency(freq), qu_eq_db(gain), band == 3) : bell(qu_frequency(freq), qu_eq_db(gain), qu_width(wide));
    return response(&filter, hertz);
}

double qu_peq_response(const tQuModel * model, int channel, double hertz) {
    double db = 0.0;

    for (int band = 0; band < 4; band++) {
        db += qu_band_response(model, channel, band, hertz);
    }

    return db;
}

double qu_hpf_response(const tQuModel * model, int channel, double hertz) {
    int    freq = qu_value(model, channel, eQuHpfFreq, 0);

    if (freq < 0) {
        return 0.0;
    }
    double r    = pow(qu_frequency(freq) / hertz, 4.0);     // two poles

    return -10.0 * log10(1.0 + r);
}

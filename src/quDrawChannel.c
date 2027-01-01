/*
 * QuPanel - the chosen channel's processing.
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
// Notes: Docs/code-notes/quDraw.md - "// notes §k" refers there.

#include <math.h>
#include <stdio.h>

#include "quDrawParts.h"
#include "synthlibDefs.h"
#include "utilsGraphics.h"

#define X               (QU_PANE_X + 10.0)
#define Y               (QU_PANE_Y + 26.0)
#define GRAPH_X         (250.0)
#define GRAPH_W         (690.0)
#define GRAPH_Y         (QU_PANE_Y + 8.0)
#define GRAPH_H         (184.0)
#define EQ_DB           (15.0)
#define DOT             (13.0)
#define HERTZ_LOW       (20.0)
#define HERTZ_RANGE     (1000.0)
#define CURVE_STEP      (3.0)
#define DYN_X           (110.0)
#define DYN_SIZE        (250.0)
#define DYN_LOW         (-60.0)
#define DYN_HIGH        (18.0)
#define METER_X         (962.0)
#define GEQ_X           (112.0)
#define GEQ_STEP        (33.4)
#define GEQ_Y           (QU_PANE_Y + 42.0)
#define GEQ_H           (216.0)
#define SEND_WIDEST     (56.0)
#define GROUPS_X        (912.0)
#define SEND_LEVEL_H    (104.0)

static const tRgb kBands[5] = {{0.30, 0.85, 0.40}, {0.25, 0.80, 0.85}, {0.42, 0.52, 1.00}, {0.95, 0.36, 0.34}, {0.85, 0.35, 0.80}};

static int val(int id) {
    return qu_value(gModel, gUi->channel, id, 0);
}

static void line_to(double x0, double y0, double x1, double y1, double thick) {
    render_line(mainArea, (tCoord){x0, y0}, (tCoord){x1, y1}, thick);
}

// ---- Tabs ----------------------------------------------------------------------------------------------------------

bool qu_tab_fits(int tab, int channel) {
    switch (tab) {
        case eTabChannel: return (qu_kind(channel) != eQuDca) && (qu_kind(channel) != eQuMuteGroup);

        case eTabGate:    return qu_may_edit(gModel, channel, eQuGateIn, 0);

        case eTabPeq:     return qu_may_edit(gModel, channel, eQuPeqIn, 0);

        case eTabGeq:     return qu_may_edit(gModel, channel, eQuGeqIn, 0);

        case eTabComp:    return qu_may_edit(gModel, channel, eQuCompIn, 0);

        case eTabRouting: return qu_may_edit(gModel, channel, eQuDcaGroups, 0);

        case eTabMembers: return (qu_kind(channel) == eQuDca) || (qu_kind(channel) == eQuMuteGroup);

        default:          return false;
    }
}

const char * qu_tab_name(int tab, int channel) {
    static const char *const kNames[eTabCount] = {"", "Gate", "PEQ", "GEQ", "Compressor", "Routing", "Members"};

    return (tab == eTabChannel) ? qu_default_name(channel) : kNames[tab];
}

static void draw_in_out_meters(void) {
    int channel = gUi->channel;

    qu_middle_text(METER_X, 40.0, QU_PANE_Y + 6.0, QU_TINY, gSimpleSoft, "In");
    qu_middle_text(METER_X + 48.0, 40.0, QU_PANE_Y + 6.0, QU_TINY, gSimpleSoft, "Out");
    qu_channel_meter(METER_X + 10.0, QU_PANE_Y + 18.0, 20.0, QU_PANE_H - 28.0, channel, false);
    qu_channel_meter(METER_X + 58.0, QU_PANE_Y + 18.0, 20.0, QU_PANE_H - 28.0, channel, true);
}

// ---- The channel itself --------------------------------------------------------------------------------------------

tQuSource qu_source(int channel) {
    if (qu_value(gModel, channel, eQuUsbSource, 0) == 1) {
        return eSourceUsb;
    }
    return (qu_value(gModel, channel, eQuSnakeSource, 0) == 1) ? eSourceSnake : eSourceLocal;
}

static void draw_source(double x, double w) {
    static const char *const kSources[] = {"Local", "dSNAKE", "USB"};
    int                      channel    = gUi->channel;
    tQuSource                source     = qu_source(channel);
    int                      socket     = qu_socket(gModel, channel);
    char                     line[40];

    qu_pane(x, QU_PANE_Y, w, QU_PANE_H, "Input Source");

    for (int i = 0; i < 3; i++) {
        qu_button(x + 12.0 + (i * 84.0), Y + 6.0, 78.0, 24.0, eHitSource, i, (i == (int)source) ? gQuGreen : gQuOff, kSources[i]);
    }

    if (source == eSourceUsb) {
        qu_box(x + 12.0, Y + 48.0, 246.0, channel, eQuUsbTrim, 0);
        simple_text(x + 12.0, Y + 100.0, QU_TEXT, w - 24.0, gSimpleSoft, "The preamp is not in use: the channel plays the computer.");
    } else if (source == eSourceSnake) {
        qu_box(x + 12.0, Y + 48.0, 246.0, channel, eQuSnakeGain, (socket < 0) ? 0 : socket);
        qu_switch(x + 12.0, Y + 106.0, 78.0, 24.0, channel, eQuSnakePhantom, (socket < 0) ? 0 : socket, gQuRed, "48V...");
        qu_switch(x + 96.0, Y + 106.0, 78.0, 24.0, channel, eQuSnakePad, (socket < 0) ? 0 : socket, gQuAmber, "Pad");
        snprintf(line, sizeof(line), "dSNAKE socket %d", socket + 1);
        simple_text(x + 12.0, Y + 146.0, QU_TEXT, w - 24.0, gSimpleSoft, line);
    } else if (qu_kind(channel) == eQuStereo) {
        qu_box(x + 12.0, Y + 48.0, 246.0, channel, eQuStereoTrim, 0);
    } else {
        qu_box(x + 12.0, Y + 48.0, 246.0, channel, eQuGain, 0);
        qu_switch(x + 12.0, Y + 106.0, 78.0, 24.0, channel, eQuPhantom, 0, gQuRed, "48V...");
    }
    qu_switch(x + 180.0, Y + 106.0, 78.0, 24.0, channel, eQuPolarity, 0, gQuAmber, "Polarity");
}

static void draw_name_block(double x, double w) {
    char name[16];

    qu_pane(x, QU_PANE_Y, w, QU_PANE_H, "Name");
    qu_shown_name(gUi->channel, name);
    qu_rect(x + 12.0, Y + 8.0, w - 24.0, 30.0, gQuInk);
    qu_middle_text(x + 12.0, w - 24.0, Y + 15.0, 16.0, gSimpleWhite, name);
    qu_button(x + 12.0, Y + 52.0, w - 24.0, 24.0, eHitRename, 0, gQuOff, "Rename...");
}

static void draw_channel(void) {
    int    channel = gUi->channel;
    double x       = QU_PANE_X;

    if ((qu_kind(channel) == eQuInput) || (qu_kind(channel) == eQuStereo)) {
        draw_source(x, 380.0);
        x += 384.0;
    } else if (qu_kind(channel) == eQuFxReturn) {
        qu_pane(x, QU_PANE_Y, 200.0, QU_PANE_H, "Return");
        qu_switch(x + 12.0, Y + 6.0, 90.0, 24.0, channel, eQuPolarity, 0, gQuAmber, "Polarity");
        x += 204.0;
    }
    qu_pane(x, QU_PANE_Y, 170.0, QU_PANE_H, "Delay");
    qu_switch(x + 12.0, Y + 6.0, 78.0, 24.0, channel, eQuDelayIn, 0, gQuGreen, "In");
    qu_box(x + 12.0, Y + 48.0, 146.0, channel, eQuDelayTime, 0);
    x += 174.0;
    qu_pane(x, QU_PANE_Y, 110.0, QU_PANE_H, "Insert");
    qu_switch(x + 12.0, Y + 6.0, 86.0, 24.0, channel, eQuInsertIn, 0, gQuGreen, "In");
    x += 114.0;
    draw_name_block(x, 170.0);
    x += 174.0;
    qu_pane(x, QU_PANE_Y, (QU_PANE_X + QU_PANE_W) - x, QU_PANE_H, "");
    draw_in_out_meters();
}

// ---- PEQ -----------------------------------------------------------------------------------------------------------

static double x_of(double hertz) {
    return GRAPH_X + (GRAPH_W * log(hertz / HERTZ_LOW) / log(HERTZ_RANGE));
}

static double y_of(double db) {
    return GRAPH_Y + (GRAPH_H * 0.5 * (1.0 - (fmax(-EQ_DB, fmin(EQ_DB, db)) / EQ_DB)));
}

static void draw_eq_grid(void) {
    static const double      kLines[] = {50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0};
    static const char *const kNames[] = {"50", "100", "200", "500", "1k", "2k", "5k", "10k"};
    char                     text[8];

    qu_rect(GRAPH_X, GRAPH_Y, GRAPH_W, GRAPH_H, gQuInk);

    for (int i = 0; i < 8; i++) {
        qu_rect(x_of(kLines[i]), GRAPH_Y, 1.0, GRAPH_H, (tRgb){0.17, 0.17, 0.19});
        simple_text(x_of(kLines[i]) + 3.0, GRAPH_Y + GRAPH_H - 11.0, QU_TINY, 40.0, (tRgb){0.45, 0.45, 0.48}, kNames[i]);
    }

    for (int db = -12; db <= 12; db += 6) {
        qu_rect(GRAPH_X, y_of(db), GRAPH_W, 1.0, (db == 0) ? (tRgb){0.36, 0.36, 0.40}
                                                                                      : (tRgb){0.17, 0.17, 0.19});
        snprintf(text, sizeof(text), "%+d", db);
        simple_text(GRAPH_X + 3.0, y_of(db) - 10.0, QU_TINY, 40.0, (tRgb){0.45, 0.45, 0.48}, text);
    }
}

typedef double (*tCurve)(double hertz);

static double whole_curve(double hertz) {
    return ((val(eQuPeqIn) == 1) ? qu_peq_response(gModel, gUi->channel, hertz) : 0.0) + ((val(eQuHpfIn) == 1) ? qu_hpf_response(gModel, gUi->channel, hertz) : 0.0);
}

static double set_curve(double hertz) {
    return qu_peq_response(gModel, gUi->channel, hertz);
}

static double cut_curve(double hertz) {
    return qu_hpf_response(gModel, gUi->channel, hertz);
}

static void draw_curve(tCurve curve, tRgba colour, double thick, bool filled) {
    double was = 0.0;

    set_rgba_colour(colour);

    for (double x = 0.0; x <= GRAPH_W; x += CURVE_STEP) {
        double db = curve(HERTZ_LOW * pow(HERTZ_RANGE, x / GRAPH_W));

        if (filled) {
            double y = fmin(y_of(db), y_of(0.0));

            render_rectangle(mainArea, (tRectangle){{GRAPH_X + x, y}, {fmin(CURVE_STEP, GRAPH_W - x), fabs(y_of(db) - y_of(0.0))}});
        } else if (x > 0.0) {
            if ((was > -EQ_DB) || (db > -EQ_DB)) {
                line_to(GRAPH_X + x - CURVE_STEP, y_of(was), GRAPH_X + x, y_of(db), thick);
            }
        }
        was = db;
    }
}

static void draw_dot(int band, double hertz, double db, bool lit) {
    double x = x_of(hertz), y = y_of(db);

    set_rgb_colour(gQuInk);
    render_circle_part(mainArea, (tCoord){x, y}, (DOT * 0.5) + 1.5, 20, 0, 20);
    set_rgba_colour((tRgba){kBands[band].red, kBands[band].green, kBands[band].blue, lit ? 1.0 : 0.45});
    render_circle_part(mainArea, (tCoord){x, y}, DOT * 0.5, 20, 0, 20);
    qu_hit(x - DOT, y - DOT, DOT * 2.0, DOT * 2.0, eHitDot, band);
}

static void draw_peq(void) {
    static const char *const kNames[] = {"LF", "LM", "HM", "HF"};
    int                      channel  = gUi->channel;
    bool                     in = val(eQuPeqIn) == 1, cuts = qu_may_edit(gModel, channel, eQuHpfIn, 0), cutIn = val(eQuHpfIn) == 1;

    qu_pane(QU_PANE_X, QU_PANE_Y, QU_PANE_W, QU_PANE_H, NULL);
    qu_switch(X, QU_PANE_Y + 10.0, 124.0, 24.0, channel, eQuPeqIn, 0, gQuGreen, in ? "PEQ In" : "PEQ Out");
    qu_button(X, QU_PANE_Y + 40.0, 124.0, 22.0, eHitFlatPeq, 0, gQuOff, "Flat...");

    if (cuts) {
        qu_switch(X, QU_PANE_Y + 92.0, 124.0, 24.0, channel, eQuHpfIn, 0, gQuGreen, cutIn ? "High Pass In" : "High Pass Out");
        qu_box(X, QU_PANE_Y + 122.0, 124.0, channel, eQuHpfFreq, 0);
    }
    draw_eq_grid();
    qu_tip(GRAPH_X, GRAPH_Y, GRAPH_W, GRAPH_H, "EQ curve\nThe yellow line is what the EQ and the high-pass do together to each pitch, low to the left: above the middle is louder, below it quieter. Drag a dot to move its band.");

    if (val(eQuLfGain) < 0) {
        return;
    }

    if (cuts) {
        draw_curve(cut_curve, (tRgba){kBands[4].red, kBands[4].green, kBands[4].blue, cutIn ? 0.40 : 0.10}, 1.0, true);
    }
    draw_curve(set_curve, (tRgba){0.25, 0.80, 0.85, in ? 0.30 : 0.10}, 1.0, true);
    draw_curve(whole_curve, (tRgba){0.98, 0.86, 0.30, 1.0}, 2.0, false);

    for (int band = 0; band < 4; band++) {
        double x = GRAPH_X + (band * (GRAPH_W / 4.0)), y = GRAPH_Y + GRAPH_H + 8.0;

        draw_dot(band, qu_frequency(val(qu_band_id(band, 1))), qu_eq_db(val(qu_band_id(band, 0))), in);
        simple_text(x + 2.0, y + 2.0, QU_TEXT, 40.0, kBands[band], kNames[band]);

        if (qu_band_id(band, 3) >= 0) {
            qu_switch(x + 28.0, y - 1.0, 56.0, 17.0, channel, qu_band_id(band, 3), 0, gQuBlue, (val(qu_band_id(band, 3)) == QU_SHELF) ? "Shelf" : "Bell");
        }

        for (int part = 0; part < 3; part++) {
            qu_box(x + (part * 56.0), y + 18.0, 53.0, channel, qu_band_id(band, part), 0);
        }
    }

    if (cuts) {
        draw_dot(4, qu_frequency(val(eQuHpfFreq)), -3.0, cutIn);
    }
    draw_in_out_meters();
}

// ---- Gate and compressor -------------------------------------------------------------------------------------------

typedef double (*tLaw)(double in);

static double gate_law(double in) {
    return (in < qu_gate_threshold(val(eQuGateThresh))) ? (in - qu_gate_depth(val(eQuGateDepth))) : in;
}

static double comp_law(double in) {
    double over = in - qu_comp_threshold(val(eQuCompThresh)), slope = 1.0 - (1.0 / qu_comp_ratio(val(eQuCompRatio)));
    double knee = (val(eQuCompKnee) == 1) ? 6.0 : 0.0, cut = 0.0;

    if (over >= knee) {
        cut = over * slope;
    } else if (over > -knee) {
        cut = slope * (over + knee) * (over + knee) / (4.0 * knee);
    }
    return in - cut + qu_comp_gain(val(eQuCompGain));
}

static double dyn_y(double db) {
    return GRAPH_Y + (DYN_SIZE * (DYN_HIGH - fmax(DYN_LOW, fmin(DYN_HIGH, db))) / (DYN_HIGH - DYN_LOW));
}

static double dyn_x(double db) {
    return DYN_X + (DYN_SIZE * (fmax(DYN_LOW, fmin(DYN_HIGH, db)) - DYN_LOW) / (DYN_HIGH - DYN_LOW));
}

static void draw_law(tLaw law, double threshold, bool in, bool known) {
    double was = 0.0;

    qu_rect(DYN_X, GRAPH_Y, DYN_SIZE, DYN_SIZE, gQuInk);

    for (int db = -60; db <= 12; db += 12) {
        qu_rect(dyn_x(db), GRAPH_Y, 1.0, DYN_SIZE, (tRgb){0.17, 0.17, 0.19});
        qu_rect(DYN_X, dyn_y(db), DYN_SIZE, 1.0, (tRgb){0.17, 0.17, 0.19});
    }

    if (!known) {
        return;
    }
    qu_rect(dyn_x(threshold), GRAPH_Y, 1.0, DYN_SIZE, (tRgb){0.55, 0.45, 0.25});

    if (in) {
        set_rgb_colour(gQuYellow);
    } else {
        set_rgb_colour((tRgb){0.45, 0.45, 0.48});
    }

    for (double x = 0.0; x <= DYN_SIZE; x += 2.0) {
        double out = law(DYN_LOW + ((DYN_HIGH - DYN_LOW) * x / DYN_SIZE));

        if ((x > 0.0) && ((out > DYN_LOW) || (was > DYN_LOW))) {
            line_to(DYN_X + x - 2.0, dyn_y(was), DYN_X + x, dyn_y(out), 2.0);
        }
        was = out;
    }
}

static void draw_gate(void) {
    static const int kBoxes[] = {eQuGateThresh, eQuGateDepth, eQuGateAttack, eQuGateHold, eQuGateRelease};
    int              channel  = gUi->channel;
    bool             in       = val(eQuGateIn) == 1;

    qu_pane(QU_PANE_X, QU_PANE_Y, QU_PANE_W, QU_PANE_H, NULL);
    draw_law(gate_law, qu_gate_threshold(val(eQuGateThresh)), in, val(eQuGateThresh) >= 0);
    qu_tip(DYN_X, GRAPH_Y, DYN_SIZE, DYN_SIZE, "What the gate does\nThe level going in, left to right, against the level coming out. Under the threshold, the upright line, the sound drops by the depth. Grey while the gate is out.");
    qu_switch(390.0, QU_PANE_Y + 10.0, 124.0, 24.0, channel, eQuGateIn, 0, gQuGreen, in ? "Gate In" : "Gate Out");

    for (int i = 0; i < 5; i++) {
        qu_box(390.0 + ((i % 3) * 172.0), QU_PANE_Y + 60.0 + ((i / 3) * 60.0), 160.0, channel, kBoxes[i], 0);
    }

    qu_reduction(916.0, QU_PANE_Y + 18.0, 20.0, QU_PANE_H - 28.0, channel, eQuMeterGate, in);
    draw_in_out_meters();
}

static void draw_comp(void) {
    static const int kBoxes[] = {eQuCompThresh, eQuCompRatio, eQuCompGain, eQuCompAttack, eQuCompRelease};
    int              channel  = gUi->channel;
    bool             in       = val(eQuCompIn) == 1;

    qu_pane(QU_PANE_X, QU_PANE_Y, QU_PANE_W, QU_PANE_H, NULL);
    draw_law(comp_law, qu_comp_threshold(val(eQuCompThresh)), in, val(eQuCompThresh) >= 0);
    qu_tip(DYN_X, GRAPH_Y, DYN_SIZE, DYN_SIZE, "What the compressor does\nThe level going in, left to right, against the level coming out. Over the threshold, the upright line, it climbs more slowly: the flatter, the firmer. Grey while it is out.");
    qu_switch(390.0, QU_PANE_Y + 10.0, 124.0, 24.0, channel, eQuCompIn, 0, gQuGreen, in ? "Comp In" : "Comp Out");
    qu_switch(530.0, QU_PANE_Y + 10.0, 124.0, 24.0, channel, eQuCompKnee, 0, gQuBlue, (val(eQuCompKnee) == 1) ? "Soft Knee" : "Hard Knee");

    for (int i = 0; i < 4; i++) {
        qu_button(390.0 + (i * 126.0), QU_PANE_Y + 50.0, 120.0, 24.0, eHitType, i, (val(eQuCompType) == i) ? gQuGreen : gQuOff, qu_comp_type(i));
    }

    for (int i = 0; i < 5; i++) {
        qu_box(390.0 + ((i % 3) * 172.0), QU_PANE_Y + 96.0 + ((i / 3) * 60.0), 160.0, channel, kBoxes[i], 0);
    }

    qu_reduction(916.0, QU_PANE_Y + 18.0, 20.0, QU_PANE_H - 28.0, channel, eQuMeterComp, in);
    draw_in_out_meters();
}

// ---- GEQ -----------------------------------------------------------------------------------------------------------

static void draw_geq(void) {
    int    channel = gUi->channel;
    bool   in      = val(eQuGeqIn) == 1;
    double db      = 0.0;
    char   text[16];

    qu_pane(QU_PANE_X, QU_PANE_Y, QU_PANE_W, QU_PANE_H, NULL);
    qu_switch(X, QU_PANE_Y + 8.0, 110.0, 24.0, channel, eQuGeqIn, 0, gQuGreen, in ? "GEQ In" : "GEQ Out");
    qu_button(X + 118.0, QU_PANE_Y + 8.0, 80.0, 24.0, eHitFlatGeq, 0, gQuOff, "Flat...");
    simple_text(X + 214.0, QU_PANE_Y + 14.0, QU_TEXT, 600.0, gSimpleSoft, "Behind the sliders: what is being listened to with PAFL, band by band");

    for (int band = 0; band < QU_BANDS; band++) {
        double x = GEQ_X + (band * GEQ_STEP), w = GEQ_STEP - 4.0;
        int    value = qu_value(gModel, channel, eQuGeqGain, band);
        bool   mine  = (gUi->drag == eDragUp) && (gUi->place == qu_place(channel, eQuGeqGain, band));

        qu_rect(x, GEQ_Y, w, GEQ_H, gQuInk);

        if (qu_meter_rta(gModel, band, &db)) {
            double up = GEQ_H * fmax(0.0, fmin(1.0, (db + 60.0) / 78.0));

            qu_rect(x + 1.0, GEQ_Y + GEQ_H - up, w - 2.0, up, (tRgb){0.12, 0.32, 0.18});
        }
        qu_rect(x + 2.0, GEQ_Y + (GEQ_H * 0.5), w - 4.0, 1.0, (tRgb){0.42, 0.42, 0.46});
        qu_middle_text(x, w, GEQ_Y + GEQ_H + 4.0, QU_TINY, gSimpleSoft, qu_band_name(band));

        if (value < 0) {
            continue;
        }
        double y = GEQ_Y + 6.0 + ((GEQ_H - 12.0) * (127 - value) / 127.0), middle = GEQ_Y + (GEQ_H * 0.5);

        qu_rect(x + (w * 0.5) - 2.0, fmin(y, middle), 4.0, fabs(y - middle), in ? gQuYellow : gQuOff);
        qu_rect(x + 3.0, y - 4.0, w - 6.0, 8.0, in ? gSimpleWhite : (tRgb){0.62, 0.62, 0.65});
        qu_hit(x, GEQ_Y, w, GEQ_H, eHitFader, qu_place(channel, eQuGeqGain, band));

        if (mine || (value != 64)) {
            snprintf(text, sizeof(text), "%+.1f", qu_eq_db(value));
            qu_middle_text(x, w, (y > middle) ? (y - 16.0) : (y + 7.0), QU_TINY, gSimpleWhite, text);
        }
    }
}

// ---- Routing -------------------------------------------------------------------------------------------------------

static double gSendWidth = SEND_WIDEST;

static bool draw_send(int mix, double x) {
    int    channel = gUi->channel, index = qu_send_index(mix);
    int    level = (index >= 0) ? qu_value(gModel, channel, eQuSend, index) : -1;
    double y     = QU_PANE_Y + 26.0;
    char   text[16];

    if (index < 0) {                    // LR
        if (!qu_may_edit(gModel, channel, eQuLrAssign, 0)) {
            return false;
        }
    } else if (!qu_may_edit(gModel, channel, eQuAssign, index)) {
        return false;
    }
    qu_shown_name(mix, text);
    qu_middle_text(x, gSendWidth - 4.0, QU_PANE_Y + 9.0, QU_SMALL, gSimpleWhite, text);

    if ((qu_kind(mix) == eQuGroup) && (qu_value(gModel, mix, eQuGroupMode, 0) == 0)) {
        qu_middle_text(x, gSendWidth - 4.0, y + 46.0, QU_TINY, gSimpleSoft, "group");
    } else if (index >= 0) {
        qu_rect(x + 20.0, y, 12.0, SEND_LEVEL_H, gQuInk);

        if (level >= 0) {
            double up = (SEND_LEVEL_H - 4.0) * level / 127.0;

            qu_rect(x + 22.0, y + SEND_LEVEL_H - 2.0 - up, 8.0, up, gQuBlue);
            qu_rect(x + 14.0, y + SEND_LEVEL_H - 5.0 - up, 24.0, 6.0, gSimpleWhite);
            qu_hit(x, y - 4.0, gSendWidth - 4.0, SEND_LEVEL_H + 18.0, eHitFader, qu_place(channel, eQuSend, index));
        }
        qu_text(channel, eQuSend, level, text, sizeof(text));
        qu_middle_text(x, gSendWidth - 4.0, y + SEND_LEVEL_H + 4.0, QU_TINY, gSimpleSoft, text);
        qu_switch(x, y + 150.0, gSendWidth - 6.0, 20.0, channel, eQuPre, index, gQuAmber, (qu_value(gModel, channel, eQuPre, index) == 1) ? "Pre" : "Post");
    }
    qu_switch(x, y + 124.0, gSendWidth - 6.0, 20.0, channel, (index < 0) ? eQuLrAssign : eQuAssign, (index < 0) ? 0 : index, gQuGreen, "On");

    if (qu_value(gModel, channel, eQuPan, (index < 0) ? 7 : index) >= 0) {
        qu_pan(x, y + 180.0, gSendWidth - 6.0, channel, (index < 0) ? 7 : index);
    }
    return true;
}

static void draw_routing(void) {
    static const int kMixes[] = {eQuMainLr, 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x68, 0x69, 0x6A, 0x6B, 0x6C, 0x6D, 0, 1, 2, 3};
    int              channel  = gUi->channel;
    double           x        = X;
    char             text[16];

    int              sends    = qu_may_edit(gModel, channel, eQuLrAssign, 0) ? 1 : 0;

    qu_pane(QU_PANE_X, QU_PANE_Y, QU_PANE_W, QU_PANE_H, NULL);

    for (size_t i = 1; i < (sizeof(kMixes) / sizeof(kMixes[0])); i++) {
        sends += qu_may_edit(gModel, channel, eQuAssign, qu_send_index(kMixes[i])) ? 1 : 0;
    }

    gSendWidth = fmin(SEND_WIDEST, (GROUPS_X - 6.0 - X) / ((sends > 0) ? sends : 1));

    for (size_t i = 0; i < (sizeof(kMixes) / sizeof(kMixes[0])); i++) {
        x += draw_send(kMixes[i], x) ? gSendWidth : 0.0;
    }

    if (x == X) {
        simple_text(X, QU_PANE_Y + 40.0, QU_TEXT, 600.0, gSimpleSoft, "This one feeds nothing else.");
    }

    for (int kind = 0; kind < 2; kind++) {
        int id = (kind == 0) ? eQuDcaGroups : eQuMuteGroups, first = (kind == 0) ? eQuDca1 : eQuMg1, bits = val(id);

        simple_text(GROUPS_X + (kind * 72.0), QU_PANE_Y + 9.0, QU_SMALL, 70.0, gSimpleWhite, (kind == 0) ? "DCA" : "Mute group");

        for (int group = 0; group < 4; group++) {
            bool lit = (bits >= 0) && (((bits >> group) & 1) != 0);

            qu_shown_name(first + group, text);
            qu_button(GROUPS_X + (kind * 72.0), QU_PANE_Y + 26.0 + (group * 30.0), 66.0, 24.0, eHitGroup, qu_place(channel, id, group), lit ? ((kind == 0) ? gQuGreen : gQuRed) : gQuOff, text);
        }
    }
}

static void draw_members(void) {
    int    channel = gUi->channel;
    bool   dca     = qu_kind(channel) == eQuDca;
    int    id = dca ? eQuDcaGroups : eQuMuteGroups, group = channel - (dca ? eQuDca1 : eQuMg1), shown = 0;
    double step    = (qu_count(gModel, eQuInput) > 24) ? 46.0 : 56.0;  // five rows, or four
    char   name[16], line[80];

    qu_pane(QU_PANE_X, QU_PANE_Y, QU_PANE_W, QU_PANE_H, NULL);
    qu_shown_name(channel, name);
    snprintf(line, sizeof(line), "%s: %s these channels. Press one to put it in or take it out.", name, dca ? "moves" : "mutes");
    simple_text(X, QU_PANE_Y + 14.0, QU_TEXT, 700.0, gSimpleSoft, line);
    qu_button(QU_PANE_X + QU_PANE_W - 110.0, QU_PANE_Y + 8.0, 100.0, 24.0, eHitRename, 0, gQuOff, "Rename...");

    for (int i = 0; i < qu_channels(gModel); i++) {
        int member = qu_channel_at(gModel, i), bits = qu_value(gModel, member, id, 0);

        if (qu_may_edit(gModel, member, id, 0)) {
            bool in = (bits >= 0) && (((bits >> group) & 1) != 0);

            qu_shown_name(member, name);
            qu_button(X + ((shown % 12) * 78.5), QU_PANE_Y + 44.0 + ((shown / 12) * step), 74.0, step - 10.0, eHitGroup, qu_place(member, id, group), in ? (dca ? gQuGreen : gQuRed) : gQuOff, name);
            shown++;
        }
    }
}

void qu_channel_draw(void) {
    switch (gUi->tab) {
        case eTabChannel: draw_channel();
            break;
        case eTabGate:    draw_gate();
            break;
        case eTabPeq:     draw_peq();
            break;
        case eTabGeq:     draw_geq();
            break;
        case eTabComp:    draw_comp();
            break;
        case eTabRouting: draw_routing();
            break;
        default:          draw_members();
            break;
    }
}

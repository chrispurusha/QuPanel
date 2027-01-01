/*
 * QuPanel - the window.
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
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "inputState.h"
#include "quDrawParts.h"
#include "quLog.h"
#include "quPlatform.h"
#include "quSheet.h"
#include "synthlibDefs.h"
#include "synthlibPanelView.h"
#include "tooltip.h"
#include "utilsGraphics.h"

#define SIDE_X          (4.0)
#define SIDE_W          (90.0)
#define MASTER_X        (1066.0)
#define STRIP_W         (80.0)
#define MIXES_X         (1156.0)
#define MIXES_W         (118.0)
#define FADER_Y         (120.0)         // from the strips' top
#define FADER_H         (256.0)
#define HINT_Y          (782.0)
#define TIPS_W          (90.0)
#define FINE            (0.2)
#define MIXES_ROOM      (712.0)
#define DOUBLE_CLICK    (0.35)
#define NOTE_SECONDS    (5.0)
#define METER_LOW       (-60.0)         // dBu: notes §2
#define METER_HIGH      (18.0)
#define SYNTHLIB_LOW    (48.0)
#define LAYERS_MAX      (8)
#define LAYER_STRIPS    (12)

const tRgb        gQuPane    = {0.205, 0.215, 0.230};
const tRgb        gQuPaneLow = {0.165, 0.175, 0.190};
const tRgb        gQuInk     = {0.070, 0.075, 0.085};
const tRgb        gQuBlue    = {0.22, 0.42, 0.78};
const tRgb        gQuGreen   = {0.20, 0.56, 0.32};
const tRgb        gQuRed     = {0.80, 0.22, 0.20};
const tRgb        gQuAmber   = {0.74, 0.50, 0.14};
const tRgb        gQuYellow  = {0.98, 0.86, 0.30};
const tRgb        gQuOff     = {0.32, 0.33, 0.36};
const tRgb        gQuTeal    = {0.06, 0.25, 0.26};
static const tRgb kNote      = {1.00, 0.55, 0.48};

tQuUi *           gUi;
static bool       gFontReady;
static tCoord     gMouse;

// ---- Places --------------------------------------------------------------------------------------------------------

static int place_channel(int place) {
    return place >> 16;
}

static int place_id(int place) {
    return (place >> 8) & 0xFF;
}

static int place_index(int place) {
    return place & 0xFF;
}

int qu_at(int place) {
    if (place_id(place) == QU_MUTE_ID) {
        return qu_muted(gModel, place_channel(place)) ? 1 : 0;
    }
    return qu_value(gModel, place_channel(place), place_id(place), place_index(place));
}

void qu_tell(const char * note) {
    if (gUi != NULL) {
        snprintf(gUi->note, sizeof(gUi->note), "%s", note);
        gUi->noteUntil = qu_seconds() + NOTE_SECONDS;
    }
}

// Whether a press may change anything, and if not, why
bool qu_may_edit_now(void) {
    if (qu_link_can_edit(qu_link())) {
        return true;
    }

    if (qu_link_state(qu_link()) != eQuLive) {
        qu_tell("Nothing changed: the mixer is not connected.");
    } else if (qu_link_locked(qu_link())) {
        qu_tell("Nothing changed: this panel is locked. Press Locked, at the top, to allow changes to the mixer.");
    } else {
        qu_tell("Nothing changed: this test build edits only a mixer in software.");
    }
    return false;
}

static void put(int place, int value) {
    bool done = (place_id(place) == QU_MUTE_ID) ? qu_edit_mute(qu_link(), place_channel(place), value != 0)
                                                : qu_edit(qu_link(), place_channel(place), place_id(place), place_index(place), value);

    if (!done && qu_may_edit_now()) {
        qu_tell("The mixer has no such setting on this channel.");
    }
}

// ---- Drawing parts -------------------------------------------------------------------------------------------------

void qu_rect(double x, double y, double w, double h, tRgb colour) {
    set_rgb_colour(colour);
    render_rectangle(mainArea, (tRectangle){{x, y}, {w, h}});
}

void qu_middle_text(double x, double w, double y, double height, tRgb colour, const char * s) {
    double width = get_text_width(s, height, eNoCache);

    simple_text(x + fmax(0.0, (w - width) * 0.5), y, height, w + 2.0, colour, s);
}

void qu_pane(double x, double y, double w, double h, const char * title) {
    qu_rect(x, y, w, h, gQuPane);

    if (title != NULL) {
        simple_text(x + 12.0, y + 7.0, QU_TEXT, w - 16.0, gSimpleWhite, title);
    }
}

void qu_hit(double x, double y, double w, double h, int kind, int row) {
    if (gUi->window.hitCount < SIMPLE_HITS_MAX) {
        gUi->window.hits[gUi->window.hitCount++] = (tSimpleHit){
            {{
                 x, y
             }, {
                 w, h
             }
            }, kind, row, -1
        };
    }
}

void qu_button(double x, double y, double w, double h, int kind, int row, tRgb colour, const char * label) {
    double size = (h < 18.0) ? QU_SMALL : QU_TEXT;

    while ((size > 7.0) && (get_text_width(label, size, eNoCache) > (w - 6.0))) {
        size -= 0.5;
    }
    draw_button_face(mainArea, (tRectangle){{x, y}, {w, h}}, colour);
    qu_middle_text(x, w, y + ((h - size) * 0.5), size, gSimpleWhite, label);

    if (kind >= 0) {
        qu_hit(x, y, w, h, kind, row);
    }
}

void qu_switch(double x, double y, double w, double h, int channel, int id, int index, tRgb lit, const char * label) {
    int  value = qu_value(gModel, channel, id, index);
    bool known = (value >= 0) || (id == eQuPafl);       // which the mixer says only when it changes

    qu_button(x, y, w, h, known ? eHitSwitch : -1, qu_place(channel, id, index), !known ? (tRgb){0.24, 0.245, 0.26}
                                                                                                                    : ((value > 0) ? lit : gQuOff), label);
}

void qu_box(double x, double y, double w, int channel, int id, int index) {
    int  place = qu_place(channel, id, index), value = qu_at(place), top = qu_top(channel, id);
    char text[32];

    if (w > 70.0) {
        simple_text(x, y, QU_SMALL, w, gSimpleSoft, qu_label(id));
    } else {
        qu_middle_text(x, w, y + 1.0, QU_TINY, gSimpleSoft, qu_label(id));
    }
    qu_rect(x, y + 13.0, w, 24.0, (gUi->chosen == place) ? (tRgb){0.42, 0.44, 0.50}
                                                                                    : gQuInk);
    qu_rect(x + 1.0, y + 14.0, w - 2.0, 22.0, gQuInk);

    if (value >= 0) {
        qu_rect(x + 1.0, y + 32.0, (w - 2.0) * value / top, 4.0, gQuGreen);
        qu_hit(x, y, w, QU_BOX_H - 2.0, eHitValue, place);
    }
    qu_text(channel, id, value, text, sizeof(text));

    if ((gUi->chosen == place) && gUi->typing.on) {
        snprintf(text, sizeof(text), "%s_", gUi->typing.text);
    }
    qu_middle_text(x, w, y + 17.0, (w > 70.0) ? QU_TEXT : 9.5, gSimpleWhite, text);
}

void qu_pan(double x, double y, double w, int channel, int index) {
    int    place = qu_place(channel, eQuPan, index), value = qu_at(place), top = qu_top(channel, eQuPan);
    double knob = 8.0;

    if (value < 0) {
        return;
    }
    qu_rect(x, y, w, 14.0, gQuInk);
    qu_rect(x + (w * 0.5) - 0.5, y, 1.0, 14.0, gQuOff);
    qu_rect(x + ((w - knob) * value / top), y + 1.0, knob, 12.0, (value == qu_middle(eQuPan)) ? gSimpleSoft : gQuYellow);
    qu_hit(x, y - 2.0, w, 18.0, eHitValue, place);
}

void qu_shown_name(int channel, char out[16]) {
    char given[QU_NAME_BYTES];

    qu_name(gModel, channel, given);
    snprintf(out, 16, "%s", (given[0] != '\0') ? given : qu_default_name(channel));
}

static void draw_meter(double x, double y, double w, double h, tSynthLibMeter * meter, bool known, double db) {
    double shown = known ? ((fmin(db, METER_HIGH) - METER_HIGH) * SYNTHLIB_LOW / (METER_HIGH - METER_LOW)) : -200.0;

    synthlib_meter_update(meter, (float)pow(10.0, shown / 20.0), qu_seconds());
    synthlib_meter_draw((tRectangle){{x, y}, {w, h}}, meter);
}

static bool is_wide(int channel) {
    tQuKind kind = qu_kind(channel);

    return (kind != eQuInput) && !((kind == eQuMix) && (channel < eQuMix5));
}

void qu_channel_meter(double x, double y, double w, double h, int channel, bool out) {
    bool   wide = is_wide(channel);
    double each = wide ? (w * 0.5) : w, db = 0.0;

    for (int side = 0; side < (wide ? 2 : 1); side++) {
        bool known = qu_meter(gModel, channel, out ? eQuMeterOut : eQuMeterIn, side == 1, &db);

        // the two places a channel's meter is shown at once keep a needle each
        draw_meter(x + (side * each), y, each - (wide ? 0.5 : 0.0), h, &gUi->meters[(channel & 0x7F)][side], known, db);
    }

    qu_tip(x, y, w, h, out ? "Output level\nThe level after the processing and the fader, on a scale from -60 to +18 dBu. Keep the loudest parts well below the top."
                           : "Input level\nThe level as it comes in, before the processing, on a scale from -60 to +18 dBu. Set the gain so that the loudest parts stay well below the top.");
}

// From the top down, as much as is taken away
void qu_reduction(double x, double y, double w, double h, int channel, tQuMeter which, bool in) {
    double db = 0.0;
    char   text[16];

    qu_rect(x, y, w, h, gQuInk);
    qu_middle_text(x - 14.0, w + 28.0, y - 12.0, QU_TINY, gSimpleSoft, "Reduct.");

    for (int mark = 10; mark < 40; mark += 10) {
        qu_rect(x, y + (h * mark / 40.0), w, 1.0, gQuOff);
        snprintf(text, sizeof(text), "%d", mark);
        simple_text(x - 14.0, y + (h * mark / 40.0) - 4.0, QU_TINY, 20.0, gSimpleSoft, text);
    }

    if (in && qu_meter(gModel, channel, which, false, &db) && (db < -0.2)) {
        qu_rect(x + 3.0, y + 1.0, w - 6.0, fmin(h - 2.0, h * -db / 40.0), gQuAmber);
    }
    qu_tip(x - 14.0, y - 12.0, w + 28.0, h + 12.0, (which == eQuMeterGate) ? "Gate reduction\nHow many dB the gate takes away now. It should be empty while there is something to hear, and fill in the gaps."
                                                                           : "Compressor reduction\nHow many dB the compressor takes away now. A few dB on the loud parts is gentle; always more than 10 is squashed.");
}

// ---- Strips --------------------------------------------------------------------------------------------------------

typedef struct {
    int level, on, pre, pan;        // places, -1 none
} tFeed;

// What a strip's controls are when the faders show that mix
static tFeed feed(int channel, int mix) {
    int   index = qu_send_index(mix);
    tFeed f     = {-1, -1, -1, -1};

    if (channel == mix) {                                   // the master's own
        f.level = qu_may_edit(gModel, channel, eQuFader, 0) ? qu_place(channel, eQuFader, 0) : -1;
        return f;
    }

    if (index < 0) {
        f.level = qu_may_edit(gModel, channel, eQuFader, 0) ? qu_place(channel, eQuFader, 0) : -1;
        f.on    = qu_may_edit(gModel, channel, eQuLrAssign, 0) ? qu_place(channel, eQuLrAssign, 0) : -1;
        index   = 7;
    } else if (qu_may_edit(gModel, channel, eQuAssign, index)) {
        bool group = (qu_kind(mix) == eQuGroup) && (qu_value(gModel, mix, eQuGroupMode, 0) == 0);

        f.on    = qu_place(channel, eQuAssign, index);
        f.level = group ? -1 : qu_place(channel, eQuSend, index);
        f.pre   = group ? -1 : qu_place(channel, eQuPre, index);
    }
    f.pan = (qu_value(gModel, channel, eQuPan, index) >= 0) ? qu_place(channel, eQuPan, index) : -1;
    return f;
}

static tRgb blend(tRgb a, tRgb b, double amount) {
    return (tRgb){
        a.red + ((b.red - a.red) * amount), a.green + ((b.green - a.green) * amount), a.blue + ((b.blue - a.blue) * amount)
    };
}

static double fader_y(int value) {
    return QU_STRIPS_Y + FADER_Y + 10.0 + ((FADER_H - 20.0) * (127 - value) / 127.0);
}

static void draw_fader(double x, int place, tRgb colour) {
    static const struct {
        int          value;
        const char * text;
    }    kMarks[] = {{0x7F, "10"}, {0x72, "5"}, {0x62, "0"}, {0x4F, "5"}, {0x3F, "10"}, {0x2F, "20"}, {0x1F, "30"}, {0x10, "40"}, {0, "inf"}};
    int  value    = qu_at(place);
    char text[24];

    for (size_t i = 0; i < (sizeof(kMarks) / sizeof(kMarks[0])); i++) {
        double y = fader_y(kMarks[i].value);

        qu_rect(x + 20.0, y, 26.0, 1.0, (kMarks[i].value == 0x62) ? gSimpleWhite : (tRgb){0.40, 0.41, 0.44});
        simple_text(x + 4.0, y - 4.5, QU_TINY, 20.0, gSimpleSoft, kMarks[i].text);
    }

    qu_rect(x + 31.0, QU_STRIPS_Y + FADER_Y + 4.0, 4.0, FADER_H - 8.0, gQuInk);

    if (value >= 0) {
        double y = fader_y(value);

        draw_button_face(mainArea, (tRectangle){{x + 18.0, y - 10.0}, {30.0, 20.0}}, (tRgb){0.78, 0.79, 0.82});
        qu_rect(x + 18.0, y - 1.0, 30.0, 2.0, colour);
        qu_hit(x, QU_STRIPS_Y + FADER_Y, 56.0, FADER_H, eHitFader, place);
    }
    qu_text(place_channel(place), place_id(place), value, text, sizeof(text));

    if ((gUi->chosen == place) && gUi->typing.on) {
        snprintf(text, sizeof(text), "%s_", gUi->typing.text);
    }
    qu_middle_text(x, STRIP_W - 4.0, QU_STRIPS_Y + FADER_Y + FADER_H + 3.0, QU_TEXT, gSimpleWhite, text);
}

static void draw_groups(int channel, double x) {
    char text[32] = "";
    int  dca = qu_value(gModel, channel, eQuDcaGroups, 0), mute = qu_value(gModel, channel, eQuMuteGroups, 0);

    for (int group = 0; group < 8; group++) {
        int bits = (group < 4) ? dca : mute;

        if ((bits > 0) && (((bits >> (group & 3)) & 1) != 0)) {
            snprintf(text + strlen(text), sizeof(text) - strlen(text), "%s%d ", (group < 4) ? "D" : "M", (group & 3) + 1);
        }
    }

    qu_middle_text(x, STRIP_W - 4.0, QU_STRIPS_Y + FADER_Y + FADER_H + 19.0, QU_TINY, gSimpleSoft, text);
}

static void draw_strip(int channel, double x, bool master) {
    double y = QU_STRIPS_Y, w = STRIP_W - 4.0;
    bool   chosen = channel == gUi->channel, sends = !master && (gUi->mix != eQuMainLr);
    bool   muted = qu_muted(gModel, channel);
    tFeed  f     = feed(channel, master ? channel : gUi->mix);
    char   name[16];

    qu_rect(x, y, w, QU_STRIPS_H, chosen ? blend(gQuPane, gQuGreen, 0.30) : (sends ? blend(gQuPane, gQuBlue, 0.28) : gQuPane));
    qu_button(x + 3.0, y + 4.0, w - 6.0, 20.0, eHitSwitch, qu_place(channel, QU_MUTE_ID, 0), muted ? gQuRed : gQuOff, "Mute");

    qu_shown_name(channel, name);
    qu_rect(x + 3.0, y + 28.0, w - 6.0, 34.0, chosen ? gQuGreen : (master ? gQuAmber : gQuInk));
    bool   named = strcmp(name, qu_default_name(channel)) != 0;

    qu_middle_text(x + 3.0, w - 6.0, y + (named ? 32.0 : 38.0), 14.0, gSimpleWhite, name);
    qu_middle_text(x + 3.0, w - 6.0, y + 49.0, QU_TINY, chosen ? gSimpleWhite : gSimpleSoft, named ? qu_default_name(channel) : "");
    qu_hit(x, y + 26.0, w, 38.0, eHitChannel, channel);

    if (f.pan >= 0) {
        qu_pan(x + 4.0, y + 68.0, w - 8.0, channel, place_index(f.pan));
    }

    if (f.on >= 0) {
        qu_switch(x + 3.0, y + 92.0, (f.pre >= 0) ? 34.0 : (w - 6.0), 20.0, channel, place_id(f.on), place_index(f.on), gQuGreen, "On");
    }

    if (f.pre >= 0) {
        qu_switch(x + 39.0, y + 92.0, 34.0, 20.0, channel, eQuPre, place_index(f.pre), gQuAmber, (qu_at(f.pre) == 1) ? "Pre" : "Post");
    }

    if (f.level >= 0) {
        draw_fader(x, f.level, sends ? gQuBlue : gQuInk);
    } else if (sends) {
        qu_middle_text(x, w, y + 220.0, QU_SMALL, gSimpleSoft, (f.on >= 0) ? "to the group" : "no send");
    }

    if ((qu_kind(channel) != eQuDca) && (qu_kind(channel) != eQuMuteGroup)) {
        tQuKind kind = qu_kind(channel);

        qu_channel_meter(x + 56.0, y + FADER_Y, 16.0, FADER_H, channel, (kind != eQuInput) && (kind != eQuStereo));
        draw_groups(channel, x);
    }

    if (qu_may_edit(gModel, channel, eQuPafl, 0)) {
        qu_switch(x + 3.0, y + QU_STRIPS_H - 26.0, w - 6.0, 20.0, channel, eQuPafl, 0, gQuAmber, "PAFL");
    }
}

typedef struct {
    char name[16];
    int  channels[LAYER_STRIPS], count;
} tLayer;

static void add_strips(tLayer * layer, int first, int count) {
    for (int i = 0; (i < count) && (layer->count < LAYER_STRIPS); i++) {
        layer->channels[layer->count++] = first + i;
    }
}

// As many as this mixer needs, and how many: notes §5
static int layers(tLayer out[LAYERS_MAX]) {
    int inputs = qu_count(gModel, eQuInput), groups = qu_count(gModel, eQuGroup), matrices = qu_count(gModel, eQuMatrix), n = 0;

    memset(out, 0, sizeof(tLayer) * LAYERS_MAX);

    for (int from = 0; from < inputs; from += LAYER_STRIPS, n++) {
        int to = (inputs < (from + LAYER_STRIPS)) ? inputs : (from + LAYER_STRIPS);

        snprintf(out[n].name, sizeof(out[n].name), "Ch %d-%d", from + 1, to);
        add_strips(&out[n], eQuIn1 + from, to - from);
    }

    snprintf(out[n].name, sizeof(out[n].name), "ST and FX");
    add_strips(&out[n], eQuSt1, qu_count(gModel, eQuStereo));
    add_strips(&out[n], eQuRet1, qu_count(gModel, eQuFxReturn));
    add_strips(&out[n++], eQuFx1, qu_count(gModel, eQuFxSend));

    snprintf(out[n].name, sizeof(out[n].name), "Mixes");
    add_strips(&out[n], eQuMix1, qu_count(gModel, eQuMix) + 1);

    if ((out[n].count + groups + matrices) > LAYER_STRIPS) {
        n++;
        snprintf(out[n].name, sizeof(out[n].name), "Grp, Mtx");
    }
    add_strips(&out[n], eQuGrp1, groups);
    add_strips(&out[n++], eQuMtx1, matrices);

    snprintf(out[n].name, sizeof(out[n].name), "DCA, Mute");
    add_strips(&out[n], eQuDca1, qu_count(gModel, eQuDca));
    add_strips(&out[n++], eQuMg1, qu_count(gModel, eQuMuteGroup));
    return n;
}

static void draw_strips(void) {
    tLayer all[LAYERS_MAX];

    (void)layers(all);

    for (int i = 0; i < LAYER_STRIPS; i++) {
        double x = QU_PANE_X + 2.0 + (i * STRIP_W);

        if (i < all[gUi->layer].count) {
            draw_strip(all[gUi->layer].channels[i], x, false);
        } else {
            qu_rect(x, QU_STRIPS_Y, STRIP_W - 4.0, QU_STRIPS_H, gQuPaneLow);
        }
    }
}

// ---- The sides and the top -----------------------------------------------------------------------------------------

static void draw_left(void) {
    qu_rect(0.0, 40.0, QU_PANE_X - 2.0, QU_WINDOW_H - 60.0, gQuTeal);

    if (gUi->page != ePageMixer) {
        return;
    }
    double y     = QU_PANE_Y + 2.0;

    for (int tab = 0; tab < eTabCount; tab++) {
        if (qu_tab_fits(tab, gUi->channel)) {
            qu_button(SIDE_X, y, SIDE_W, 32.0, eHitTab, tab, (tab == gUi->tab) ? gQuGreen : gQuOff, qu_tab_name(tab, gUi->channel));
            y += 38.0;
        }
    }

    tLayer all[LAYERS_MAX];
    int    count = layers(all);

    for (int layer = 0; layer < count; layer++) {
        qu_button(SIDE_X, QU_STRIPS_Y + 4.0 + (layer * 42.0), SIDE_W, 36.0, eHitLayer, layer, (layer == gUi->layer) ? gQuGreen : gQuOff, all[layer].name);
    }
}

static void draw_right(void) {
    static const tQuKind  kKinds[] = {eQuLr, eQuFxSend, eQuGroup, eQuMix, eQuMatrix};
    static const int      kFirst[] = {eQuMainLr, eQuFx1, eQuGrp1, eQuMix1, eQuMtx1};
    static tSynthLibMeter gPafl[2];
    double                y = QU_PANE_Y + 20.0, db = 0.0;
    char                  name[16];

    qu_rect(MASTER_X - 4.0, 40.0, QU_WINDOW_W - MASTER_X + 4.0, QU_WINDOW_H - 60.0, gQuTeal);
    qu_rect(MASTER_X, QU_PANE_Y, STRIP_W - 4.0, QU_PANE_H, gQuPane);
    qu_middle_text(MASTER_X, STRIP_W - 4.0, QU_PANE_Y + 6.0, QU_SMALL, gSimpleSoft, "PAFL");

    for (int side = 0; side < 2; side++) {
        bool known = qu_meter_pafl(gModel, side == 1, &db);

        draw_meter(MASTER_X + 20.0 + (side * 20.0), QU_PANE_Y + 20.0, 16.0, QU_PANE_H - 28.0, &gPafl[side], known, db);
    }

    qu_tip(MASTER_X, QU_PANE_Y, STRIP_W - 4.0, QU_PANE_H, "PAFL level\nWhat is being listened to with PAFL, left and right, on a scale from -60 to +18 dBu.");

    draw_strip(gUi->mix, MASTER_X, true);
    qu_middle_text(MIXES_X, MIXES_W, QU_PANE_Y + 4.0, QU_SMALL, gSimpleSoft, "Faders show");

    int                   buttons  = 0;

    for (int k = 0; k < 5; k++) {
        buttons += qu_count(gModel, kKinds[k]);
    }

    double                step     = fmin(40.6, (MIXES_ROOM - 56.0) / buttons);

    for (int k = 0; k < 5; k++) {
        int count = qu_count(gModel, kKinds[k]);

        for (int i = 0; i < count; i++) {
            int mix = kFirst[k] + i;

            qu_shown_name(mix, name);
            qu_button(MIXES_X, y, MIXES_W, step - 6.6, eHitMix, mix, (mix == gUi->mix) ? gQuBlue : gQuOff, name);
            y += step;
        }

        y += (count > 0) ? 14.0 : 0.0;
    }
}

static double gPadding = 20.0;       // in the buttons at the top: less where the letters are wider than the Mac's

static double top_button(double x, int kind, int row, tRgb colour, const char * label) {
    double w = get_text_width(label, QU_TEXT, eNoCache) + gPadding;

    qu_button(x, 8.0, w, 24.0, kind, row, colour, label);
    return x + w + 6.0;
}

static void draw_top(void) {
    tQuLinkState state  = qu_link_state(qu_link());
    bool         locked = qu_link_locked(qu_link());
    char         line[200];
    double       x      = 6.0;

    qu_rect(0.0, 0.0, QU_WINDOW_W, 40.0, gQuInk);
    x = top_button(x, eHitConnect, 0, gQuOff, qu_app_connected_wanted() ? "Disconnect" : "Connect");
    qu_rect(x + 2.0, 15.0, 10.0, 10.0, (state == eQuLive) ? (tRgb){0.30, 0.85, 0.40}
                                                                                     : (((state == eQuReading) || (state == eQuCalling) || (state == eQuSearching)) ? gQuYellow : gQuRed));
    qu_app_status(line, sizeof(line));
    simple_text(x + 20.0, 14.0, QU_TEXT, (gUi->automation != NULL) ? 262.0 : 345.0, (state == eQuLive) ? gSimpleSoft : gSimpleWhite, line);
    qu_hit(x, 4.0, 360.0, 32.0, -1, 0);
    qu_tip(x, 4.0, (gUi->automation != NULL) ? 282.0 : 365.0, 32.0, "Mixer\nGreen: connected, and what is shown is the mixer as it is. Yellow: looking for it, calling it or reading its settings. Red: not connected.");

    double       gap    = (gUi->automation != NULL) ? 6.0 : 14.0;

    x = (gUi->automation != NULL) ? 386.0 : 470.0;
    x = top_button(x, eHitPage, ePageMixer, (gUi->page == ePageMixer) ? gQuGreen : gQuOff, "Mixer");
    x = top_button(x, eHitPage, ePageScenes, (gUi->page == ePageScenes) ? gQuGreen : gQuOff, "Scenes");
    x = top_button(x, eHitPage, ePageMeters, (gUi->page == ePageMeters) ? gQuGreen : gQuOff, "Meters");
    x = top_button(x, eHitPage, ePageLibrary, (gUi->page == ePageLibrary) ? gQuGreen : gQuOff, "Library");

    if (gUi->automation != NULL) {
        x = top_button(x, eHitPage, ePageAutomation, (gUi->page == ePageAutomation) ? gQuGreen : gQuOff, "Automation");
    }
    x = x + gap;
    x = top_button(x, eHitLock, 0, locked ? gQuRed : gQuGreen, locked ? "Locked: looks only" : "Unlocked: moves the mixer") + gap;
    x = top_button(x, eHitFind, 0, gQuOff, "Find Mixer");
    x = top_button(x, eHitAddress, 0, gQuOff, "Address...");
    snprintf(line, sizeof(line), "Zoom: %d%%", qu_zoom(gUi));
    x = top_button(x, eHitZoom, 0, gQuOff, line);
    x = top_button(x, eHitLog, 0, qu_log_on() ? gQuAmber : gQuOff, "Log");
    x = top_button(x, eHitHelp, 0, gQuOff, "Help");

    if (((x - 6.0) > QU_WINDOW_W) && (gPadding > 8.0)) {
        gPadding -= 1.0;
    }
}

// ---- What a thing under the pointer does ---------------------------------------------------------------------------

void qu_whole_name(int channel, char * out, size_t length) {
    char name[QU_NAME_BYTES];

    qu_name(gModel, channel, name);
    snprintf(out, length, "%s%s%s", qu_default_name(channel), (name[0] != '\0') ? "  " : "", name);
}

void qu_setting_name(int channel, int id, int index, char * out, size_t length) {
    static const char *const kBands[] = {"LF", "LM", "HM", "HF"};
    char                     mix[16]  = "";
    const char *             band     = "";

    if (qu_is_groups((uint8_t)id)) {
        qu_shown_name(((id == eQuDcaGroups) ? eQuDca1 : eQuMg1) + index, mix);
        snprintf(out, length, "In %s", mix);
        return;
    }

    if ((id == eQuSend) || (id == eQuAssign) || (id == eQuPre) || ((id == eQuPan) && (index != 7))) {
        for (int i = 0; i < qu_channels(gModel); i++) {
            if (qu_send_index(qu_channel_at(gModel, i)) == index) {
                qu_shown_name(qu_channel_at(gModel, i), mix);
            }
        }
    }

    for (int b = 0; b < 4; b++) {
        for (int part = 0; part < 4; part++) {
            band = (qu_band_id(b, part) == id) ? kBands[b] : band;
        }
    }

    (void)channel;
    snprintf(out, length, "%s%s%s%s%s%s", band, (band[0] != '\0') ? " " : "", qu_full_label(id), (id == eQuGeqGain) ? qu_band_name(index) : "", (mix[0] != '\0') ? " to " : "", mix);
}

static void name_place(int place, char * out, size_t length) {
    char channel[16], what[64];

    qu_shown_name(place_channel(place), channel);
    qu_setting_name(place_channel(place), place_id(place), place_index(place), what, sizeof(what));
    snprintf(out, length, "%s %s", channel, what);
}

static const char * switch_hint(int id) {
    switch (id) {
        case QU_MUTE_ID:      return "Mute, or let it sound again";

        case eQuPafl:         return "Listen to this one, before or after its fader as the mixer is set. Shown lit once it has changed while connected";

        case eQuLrAssign:
        case eQuAssign:       return "Whether the channel goes to this mix at all";

        case eQuPre:          return "Where the send is taken: before the channel's fader, or after it";

        case eQuPhantom:
        case eQuSnakePhantom: return "48 volts for a microphone that needs it. Asks first";

        case eQuPolarity:     return "Turn the signal upside down";

        case eQuInsertIn:     return "Put the insert, an FX unit or the ducker, in or out of the channel";

        case eQuDelayIn:      return "Put the delay in or out";

        case eQuCompKnee:     return "How gently the compressor comes in";

        case eQuLfType:
        case eQuHfType:       return "A bell, or a shelf for all beyond it";

        case eQuSnakePad:     return "Turn a loud signal down before the preamp";

        default:              return "Press to put it in or out";
    }
}

static const char * hint_for(const tSimpleHit * hit, char * line, size_t length) {
    char name[80], value[32];

    switch ((tHitKind)hit->kind) {
        case eHitValue:
        case eHitFader:
            name_place(hit->row, name, sizeof(name));
            qu_text(place_channel(hit->row), place_id(hit->row), qu_at(hit->row), value, sizeof(value));
            snprintf(line, length, "%s: %s.  Drag %s, with Shift for fine steps, or click and type a value%s", name, value, (hit->kind == eHitFader) ? "up or down" : "left or right",
                     (qu_middle(place_id(hit->row)) >= 0) ? ". A double click puts it in the middle" : "");
            return line;

        case eHitSwitch:      return switch_hint(place_id(hit->row));

        case eHitGroup:       return (place_id(hit->row) == eQuDcaGroups) ? "Whether the DCA's fader and mute act on this channel" : "Whether the mute group silences this channel";

        case eHitDot:         return (hit->row == 4) ? "The high-pass: drag it left or right" : "Drag this band: up and down for gain, sideways for frequency. Shift for fine steps";

        case eHitChannel:     return "Show this one's processing above";

        case eHitMix:         return "Make the faders the sends to this mix. Press it again for LR";

        case eHitLayer:       return "Which channels the faders are";

        case eHitTab:         return "Which part of the chosen channel is shown";

        case eHitPage:        return (hit->row == ePageMixer) ? "Faders and processing" : ((hit->row == ePageScenes) ? "Recall a scene stored in the mixer" : ((hit->row == ePageMeters) ? "Every meter at once" : ((hit->row == ePageLibrary) ? "Settings saved on " QU_THIS ": compare them with the mixer, or put them back" : "What your DAW can move on the mixer")));

        case eHitScene:       return "Choose this scene. Nothing happens until Recall";

        case eHitRecall:      return "Recall the chosen scene. Asks first";

        case eHitType:        return "How the compressor listens and lets go";

        case eHitSource:      return "Where the channel's sound comes from. Asks first";

        case eHitFlatPeq:
        case eHitFlatGeq:     return "Put every gain here to 0 dB. Asks first";

        case eHitRename:      return "Give it a name of up to six letters, kept in the mixer";

        case eHitConnect:     return qu_app_connected_wanted() ? "Hang up. The mixer has one such connection, so another program or computer can then use it" : "Call the mixer again";

        case eHitLock:        return qu_link_locked(qu_link()) ? "Locked: nothing here moves the mixer. Press to allow changes" : "Changes here move the mixer. Press to lock, for every QuPanel window on " QU_THIS;

        case eHitFind:        return "Look for a Qu mixer on this network, and use the one found";

        case eHitAddress:     return "Say where the mixer is, if it cannot be found";

        case eHitZoom:        return "Make everything larger or smaller";

        case eHitHelp:        return "How it all works";

        case eHitTips:        return "Show what a thing does when the pointer rests on it, or not";

        case eHitLog:         return qu_log_on() ? "Logging. Press to stop, and see the file" : "Write what passes between here and the mixer to a file, to report a problem";

        case eHitReadAgain:   return "Read every setting from the mixer again";

        default:
        {
            const char * hint = qu_library_hint(hit->kind);

            hint = (hint != NULL) ? hint : qu_automation_hint(hit->kind);
            return (hint != NULL) ? hint : "";
        }
    }
}

static void draw_hint(void) {
    const tSimpleHit * hit  = simple_window_hit(&gUi->window, gMouse.x, gMouse.y);
    char               line[400], name[80], value[32];
    double             room = QU_WINDOW_W - 24.0 - TIPS_W;

    qu_rect(0.0, QU_WINDOW_H - 20.0, QU_WINDOW_W, 20.0, gQuInk);

    if (qu_seconds() < gUi->noteUntil) {
        simple_text(12.0, HINT_Y + 2.0, QU_TEXT, room, kNote, gUi->note);
    } else if ((gUi->drag != eDragNone) && (gUi->drag != eDragDot)) {
        name_place(gUi->place, name, sizeof(name));
        qu_text(place_channel(gUi->place), place_id(gUi->place), qu_at(gUi->place), value, sizeof(value));
        snprintf(line, sizeof(line), "%s: %s", name, value);
        simple_text(12.0, HINT_Y + 2.0, QU_TEXT, room, gSimpleWhite, line);
    } else if ((gUi->chosen >= 0) && gUi->typing.on) {
        name_place(gUi->chosen, name, sizeof(name));
        snprintf(line, sizeof(line), "%s: %s_   Return sets it, Escape leaves it", name, gUi->typing.text);
        simple_text(12.0, HINT_Y + 2.0, QU_TEXT, room, gSimpleWhite, line);
    } else if ((hit != NULL) && (hit->kind >= 0)) {
        simple_text(12.0, HINT_Y + 2.0, QU_TEXT, room, gSimpleSoft, hint_for(hit, line, sizeof(line)));
    }

    if (gUi->learning < 0) {                // whose Cancel is there
        qu_button(QU_WINDOW_W - TIPS_W - 4.0, QU_WINDOW_H - 19.0, TIPS_W, 18.0, eHitTips, 0, gQuOff, tooltip_on() ? "Tooltips: On" : "Tooltips: Off");
    }
}

// ---- One frame -----------------------------------------------------------------------------------------------------

static void end_drag(void) {
    gUi->drag = eDragNone;
}

// Another mixer than before may have less
static void keep_to_model(void) {
    tLayer all[LAYERS_MAX];

    gUi->channel = qu_has_channel(gModel, gUi->channel) ? gUi->channel : eQuIn1;
    gUi->mix     = qu_has_channel(gModel, gUi->mix) ? gUi->mix : eQuMainLr;
    gUi->layer   = (gUi->layer < layers(all)) ? gUi->layer : 0;
}

static bool gPressed;               // the tooltip has been told of a press

static void draw_frame(void * user, int pixelWidth, int pixelHeight) {
    gUi = user;
    qu_app_tick();
    keep_to_model();

    if ((gUi->drag != eDragNone) && (!qu_mouse_down() || !qu_link_can_edit(qu_link()))) {
        end_drag();                 // the release went elsewhere, or the mixer did
    }

    if (gPressed && !qu_mouse_down()) {
        gPressed = false;
        tooltip_pressed(false);     // a release is only told of after a drag
    }

    if (!gFontReady || !simple_window_begin(&gUi->window, pixelWidth, pixelHeight, QU_WINDOW_W)) {
        return;
    }
    tooltip_begin((synthlib_panel_view_pointed_at() == user) && !qu_sheet_up(), gMouse, qu_seconds());
    qu_rect(0.0, 0.0, QU_WINDOW_W, QU_WINDOW_H, gQuPaneLow);
    draw_left();

    if (!qu_tab_fits(gUi->tab, gUi->channel)) {
        gUi->tab = qu_tab_fits(eTabChannel, gUi->channel) ? eTabChannel : eTabMembers;
    }

    if (gUi->page == ePageScenes) {
        qu_scenes_draw();
    } else if (gUi->page == ePageMeters) {
        qu_meters_draw();
    } else if (gUi->page == ePageLibrary) {
        qu_library_draw();
    } else if (gUi->page == ePageAutomation) {
        qu_automation_draw();
    } else {
        qu_channel_draw();
        draw_strips();
    }
    draw_right();
    draw_top();
    draw_hint();
    gUi->pixelWidth = pixelWidth;

    if ((gUi->learning >= 0) && (qu_seconds() >= gUi->noteUntil)) {
        qu_automation_learning_draw();
    }
    qu_tip_hit(simple_window_hit(&gUi->window, gMouse.x, gMouse.y));
    tooltip_draw(QU_WINDOW_W, QU_WINDOW_H, 0.0);
    qu_sheet_draw();
    simple_window_end();
}

// ---- After a question ----------------------------------------------------------------------------------------------

static void phantom_agreed(int place) {
    put(place, (qu_at(place) == 1) ? 0 : 1);
}

static void source_agreed(int what) {
    int       channel = what >> 8;
    tQuSource source  = (tQuSource)(what & 0xFF);

    if (source != eSourceUsb) {
        put(qu_place(channel, eQuSnakeSource, 0), (source == eSourceSnake) ? 1 : 0);
    }
    put(qu_place(channel, eQuUsbSource, 0), (source == eSourceUsb) ? 1 : 0);
}

static void flat_agreed(int what) {
    int channel = what >> 8;

    if ((what & 0xFF) == eHitFlatGeq) {
        for (int band = 0; band < QU_BANDS; band++) {
            put(qu_place(channel, eQuGeqGain, band), qu_middle(eQuGeqGain));
        }
    } else {
        for (int band = 0; band < 4; band++) {
            put(qu_place(channel, qu_band_id(band, 0), 0), qu_middle(eQuLfGain));
        }
    }
}

static void scene_agreed(int scene) {
    if (!qu_recall_scene(qu_link(), scene)) {
        (void)qu_may_edit_now();
    }
}

static void name_given(int channel, const char * name) {
    if (!qu_edit_name(qu_link(), channel, name)) {
        (void)qu_may_edit_now();
    }
}

static void address_given(int what, const char * address) {
    (void)what;
    qu_link_set_address(qu_link(), address);
}

void qu_ask_address(void) {
    char address[QU_ADDRESS_BYTES];

    qu_link_address(qu_link(), address, sizeof(address));
    qu_ask_text("Where is the mixer?", "Its network address, as its own Setup, Control, Network screen shows it. Leave this empty to look for it.", address, address_given, 0);
}

void qu_ask_find(void) {
    if (!qu_app_connected_wanted()) {
        qu_app_turn_connection();
    }
    qu_link_search(qu_link());
}

static char gLogPath[1024];

static void log_agreed(int what) {
    (void)what;
    qu_tell((qu_log_path(gLogPath, sizeof(gLogPath)) && qu_app_log_start(gLogPath)) ? "Logging. Do what goes wrong, then press Log again." : "The log could not be written.");
}

void qu_turn_log(void) {
    if (qu_log_on()) {
        qu_log_stop();
        qu_show_file(gLogPath);
        return;
    }
    qu_ask("Turn on the debug log?", "It writes what passes between QuPanel and the mixer to a text file, to go with a report of a problem. It has the mixer's settings and meters in it, "
           "but not your channel names or network addresses. A message QuPanel does not know is written as it came. Nothing is sent anywhere: you choose whether to share the file. "
           "Press Log again to stop and see it.", "Turn On", log_agreed, 0);
}

// ---- Pressing ------------------------------------------------------------------------------------------------------

static void grab(tQuDrag drag, int place, double x, double y, double room) {
    gUi->drag  = drag;
    gUi->place = place;
    gUi->lastX = x;
    gUi->lastY = y;
    gUi->along = qu_at(place);
    gUi->room  = room;
}

static bool press_value(const tSimpleHit * hit, double x, double y) {
    int  place = hit->row, id = place_id(place), middle = qu_middle(id);
    bool twice = (gUi->pressed == place) && ((qu_seconds() - gUi->pressedAt) < DOUBLE_CLICK);

    if (!qu_may_edit_now()) {
        return false;
    }
    gUi->pressed   = twice ? -1 : place;
    gUi->pressedAt = qu_seconds();
    gUi->chosen    = place;
    synthlib_typing_aim(&gUi->typing, eTypedAny, true);

    if (twice && (middle >= 0)) {
        put(place, middle);
        return false;
    }

    if (hit->kind == eHitFader) {
        grab(eDragUp, place, x, y, (id == eQuFader) || ((id == eQuSend) && (y > QU_STRIPS_Y)) ? (FADER_H - 20.0) : hit->where.size.h);
    } else {
        grab(eDragSideways, place, x, y, fmax(hit->where.size.w, 120.0));
    }
    return true;
}

static void press_switch(int place) {
    int  id = place_id(place), now = qu_at(place), on = ((id == eQuLfType) || (id == eQuHfType)) ? QU_SHELF : 1;
    char name[16], title[80];

    if (!qu_may_edit_now()) {
        return;
    }

    if ((id == eQuPhantom) || (id == eQuSnakePhantom)) {
        qu_shown_name(place_channel(place), name);
        snprintf(title, sizeof(title), "Turn 48V %s on %s?", (now == 1) ? "off" : "on", name);
        qu_ask(title, "The channel may thump, so mute it first. A synthesizer or a ribbon microphone on it could be harmed by 48 volts.", (now == 1) ? "Turn Off" : "Turn On", phantom_agreed, place);
        return;
    }
    put(place, (now > 0) ? 0 : on);
}

static void press_source(int source) {
    static const char *const kNames[] = {"the mixer's own input", "the dSNAKE", "the computer, over USB"};
    char                     name[16], title[120];

    if ((source == (int)qu_source(gUi->channel)) || !qu_may_edit_now()) {
        return;
    }
    qu_shown_name(gUi->channel, name);
    snprintf(title, sizeof(title), "Take %s from %s?", name, kNames[source]);
    qu_ask(title, "What it plays now stops, and the other source may be louder.", "Change", source_agreed, (gUi->channel << 8) | source);
}

static void ask_flat(int kind) {
    char name[16], title[80];

    if (qu_may_edit_now()) {
        qu_shown_name(gUi->channel, name);
        snprintf(title, sizeof(title), "Make the %s of %s flat?", (kind == eHitFlatGeq) ? "GEQ" : "PEQ", name);
        qu_ask(title, "Every gain goes to 0 dB. This panel cannot bring them back.", "Make Flat", flat_agreed, (gUi->channel << 8) | kind);
    }
}

static void ask_recall(void) {
    char title[60];

    if (qu_may_edit_now() && (gUi->scene >= 0)) {
        snprintf(title, sizeof(title), "Recall scene %d?", gUi->scene + 1);
        qu_ask(title, "It replaces the mix as it now is: faders, processing and routing. What is not stored in a scene is lost.", "Recall", scene_agreed, gUi->scene);
    }
}

static void ask_name(void) {
    char name[QU_NAME_BYTES];

    if (qu_may_edit_now()) {
        qu_name(gModel, gUi->channel, name);
        qu_ask_text(qu_default_name(gUi->channel), "A name of up to six letters. Leave it empty for none.", name, name_given, gUi->channel);
    }
}

static bool press_dot(int band, double x, double y) {
    if (!qu_may_edit_now()) {
        return false;
    }
    grab(eDragDot, band, x, y, 0.0);
    gUi->along  = (band == 4) ? 0.0 : qu_value(gModel, gUi->channel, qu_band_id(band, 0), 0);
    gUi->across = qu_value(gModel, gUi->channel, (band == 4) ? eQuHpfFreq : qu_band_id(band, 1), 0);
    return true;
}

static bool press_hit(const tSimpleHit * hit, double x, double y) {
    switch ((tHitKind)hit->kind) {
        case eHitValue:
        case eHitFader:     return press_value(hit, x, y);

        case eHitDot:       return press_dot(hit->row, x, y);

        case eHitSwitch:    press_switch(hit->row);
            break;

        case eHitGroup:
        {
            int bits = qu_value(gModel, place_channel(hit->row), place_id(hit->row), 0), group = place_index(hit->row);

            if (qu_may_edit_now()) {
                (void)qu_edit_group(qu_link(), place_channel(hit->row), place_id(hit->row), group, (bits < 0) || (((bits >> group) & 1) == 0));
            }
            break;
        }

        case eHitChannel:
            gUi->channel               = hit->row;
            gUi->page                  = ePageMixer;
            break;

        case eHitMix:       gUi->mix   = (gUi->mix == hit->row) ? eQuMainLr : hit->row;
            break;
        case eHitLayer:     gUi->layer = hit->row;
            break;
        case eHitTab:       gUi->tab   = hit->row;
            break;
        case eHitPage:      gUi->page  = hit->row;
            break;
        case eHitScene:     gUi->scene = hit->row;
            break;
        case eHitRecall:    ask_recall();
            break;

        case eHitType:

            if (qu_may_edit_now()) {
                put(qu_place(gUi->channel, eQuCompType, 0), hit->row);
            }
            break;

        case eHitSource:    press_source(hit->row);
            break;
        case eHitFlatPeq:
        case eHitFlatGeq:   ask_flat(hit->kind);
            break;
        case eHitRename:    ask_name();
            break;
        case eHitConnect:   qu_app_turn_connection();
            break;
        case eHitLock:      qu_app_set_locked(!qu_link_locked(qu_link()));
            break;
        case eHitFind:      qu_ask_find();
            break;
        case eHitAddress:   qu_ask_address();
            break;
        case eHitZoom:      qu_choose_zoom(gUi);
            break;
        case eHitHelp:      qu_show_help();
            break;
        case eHitTips:      qu_app_turn_tooltips();
            break;
        case eHitLog:       qu_turn_log();
            break;
        case eHitReadAgain: qu_link_read_again(qu_link());
            break;

        default:            (void)(qu_library_press(hit->kind, hit->row) || qu_automation_press(hit->kind, hit->row));
            break;
    }
    return false;
}

static bool draw_press(void * user, double x, double y) {
    gUi            = user;
    gPressed       = true;
    tooltip_pressed(true);

    if (qu_sheet_press(x, y)) {
        return false;
    }
    end_drag();
    gUi->chosen    = -1;
    gUi->typing.on = false;
    gUi->noteUntil = 0.0;

    const tSimpleHit * hit     = simple_window_hit(&gUi->window, x, y);

    if ((hit == NULL) || (hit->kind < 0)) {
        return false;
    }
    tSimpleHit         pressed = *hit;

    if ((gUi->learning >= 0) && qu_automation_learn(pressed.kind, pressed.row)) {
        return false;
    }
    return press_hit(&pressed, x, y);
}

static double within(double value, double top) {
    return fmax(0.0, fmin(top, value));
}

static void drag_dot(double dx, double dy) {
    int channel = gUi->channel, band = gUi->place;

    gUi->across = within(gUi->across + (dx * 127.0 / 690.0), 127.0);            // the graph's width
    put(qu_place(channel, (band == 4) ? eQuHpfFreq : qu_band_id(band, 1), 0), (int)lround(gUi->across));

    if (band < 4) {
        gUi->along = within(gUi->along - (dy * (30.0 / 184.0) * (127.0 / 24.0)), 127.0);     // its dB
        put(qu_place(channel, qu_band_id(band, 0), 0), (int)lround(gUi->along));
    }
}

static void draw_drag_to(void * user, double x, double y) {
    gUi        = user;

    if (gUi->drag == eDragNone) {
        return;
    }
    double fine = shift_modifier_held() ? FINE : 1.0;
    double dx = (x - gUi->lastX) * fine, dy = (y - gUi->lastY) * fine;

    gUi->lastX = x;
    gUi->lastY = y;

    if (gUi->drag == eDragDot) {
        drag_dot(dx, dy);
        return;
    }
    int    top  = qu_top(place_channel(gUi->place), place_id(gUi->place));

    gUi->along = within(gUi->along + (((gUi->drag == eDragUp) ? -dy : dx) * top / gUi->room), top);
    put(gUi->place, (int)lround(gUi->along));
}

static void draw_release(void * user, double x, double y) {
    (void)x;
    (void)y;
    gUi      = user;
    gPressed = false;
    tooltip_pressed(false);
    end_drag();
}

static void draw_scrolled(void * user, double x, double y, double dy) {
    (void)y;
    gUi = user;

    if (gUi->page == ePageLibrary) {            // nowhere else: a wheel never moves the mixer
        gUi->wheel += dy / (SYNTHLIB_WHEEL_NOTCH / 3.0);
        qu_library_scroll(x, trunc(gUi->wheel));
        gUi->wheel -= trunc(gUi->wheel);
    }
}

static bool draw_keeps_pointer(void * user) {
    (void)user;
    return true;
}

static void draw_pointer(double x, double y) {
    gMouse = (tCoord){
        x, y
    };
}

// ---- Typing --------------------------------------------------------------------------------------------------------

static void show_place(void * user, double along, char * out, size_t length) {
    int place = *(const int *)user;

    qu_text(place_channel(place), place_id(place), (int)lround(along * qu_top(place_channel(place), place_id(place))), out, length);
}

static bool key_taken(void * user, int key, unsigned int codepoint, bool isRepeat) {
    gUi = user;
    (void)isRepeat;

    if (qu_sheet_key(key, codepoint)) {
        return true;
    }

    if (gUi->chosen < 0) {
        return false;
    }

    if (codepoint != 0) {
        return synthlib_typing_char(&gUi->typing, codepoint);
    }

    if (!gUi->typing.on) {
        return false;
    }

    if (synthlib_typing_key(&gUi->typing, key) == eTypingGive) {
        int    top   = qu_top(place_channel(gUi->chosen), place_id(gUi->chosen));
        double along = 0.0;

        if (!qu_may_edit_now()) {
            return true;
        }

        if (synthlib_typed_match(gUi->typing.text, fmax(0.0, (double)qu_at(gUi->chosen)) / top, top, show_place, &gUi->chosen, &along)) {
            put(gUi->chosen, (int)lround(along * top));
        } else {
            qu_tell("That is not a value for this one.");
        }
        gUi->typing.on = false;
    }
    return true;
}

static bool draw_key(void * user, int key, unsigned int codepoint, bool isRepeat) {
    if (key_taken(user, key, codepoint, isRepeat)) {
        return true;
    }

    if (isRepeat || cmd_modifier_held() || ctrl_modifier_held() || qu_sheet_up() || !tooltip_key(codepoint)) {
        return false;
    }
    qu_app_keep_tooltips();
    return true;
}

// ---- The window ----------------------------------------------------------------------------------------------------

static void mouse_coord(tCoord * coord) {
    if (coord != NULL) {
        *coord = gMouse;
    }
}

static void draw_init(void) {
    render_backend_init();
    gFontReady = simple_window_set_up(mouse_coord);
}

void * qu_window_new(void) {
    static const tSimpleList kNone = {0};
    tQuUi *                  ui    = calloc(1, sizeof(*ui));

    if (ui != NULL) {
        simple_window_init(&ui->window, &kNone, 0);
        ui->channel  = eQuIn1;
        ui->mix      = eQuMainLr;
        ui->tab      = eTabPeq;
        ui->scene    = -1;
        ui->chosen   = -1;
        ui->pressed  = -1;
        ui->learning = -1;
        ui->parts    = ((1u << eQuParts) - 1) & ~(1u << eQuPartPhantom);    // that one only when asked for
    }
    return ui;
}

void qu_window_automates(void * ui, tQuAutomation * automation) {
    ((tQuUi *)ui)->automation = automation;
    ((tQuUi *)ui)->learning   = -1;
}

void qu_window_free(void * ui) {
    gUi = (gUi == ui) ? NULL : gUi;
    qu_sheet_forget(ui);

    if (ui != NULL) {
        free(((tQuUi *)ui)->saved);
    }
    free(ui);
}

const tSynthLibPanel gQuPanel = {
    .canvasWidth  = QU_WINDOW_W,
    .init         = draw_init,
    .frame        = draw_frame,
    .press        = draw_press,
    .release      = draw_release,
    .scroll       = draw_scrolled,
    .pointer      = draw_pointer,
    .keepsPointer = draw_keeps_pointer,
    .dragTo       = draw_drag_to,
    .key          = draw_key,
};

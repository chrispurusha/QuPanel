/*
 * QuPanel - what the window's pages share.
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

#ifndef QU_DRAW_PARTS_H
#define QU_DRAW_PARTS_H

#include <time.h>

#include "meterView.h"
#include "quApp.h"
#include "quAutomation.h"
#include "quDraw.h"
#include "quLaws.h"
#include "quStore.h"
#include "synthlibSimpleWindow.h"
#include "typedValue.h"

#define QU_PANE_X        (100.0)
#define QU_PANE_W        (960.0)
#define QU_PANE_Y        (44.0)
#define QU_PANE_H        (284.0)
#define QU_STRIPS_Y      (336.0)
#define QU_STRIPS_H      (440.0)
#define QU_TEXT          (12.0)
#define QU_SMALL         (10.0)
#define QU_TINY          (8.5)
#define QU_BOX_H         (40.0)
#define QU_KEPT_BYTES    (80)

typedef enum {
    eHitValue = 0,          // row: a place. Dragged sideways
    eHitFader,              // dragged up and down
    eHitSwitch,             // turned over
    eHitGroup,              // row: a place, its index the group
    eHitDot,                // row: a band of the EQ, 4 the high-pass
    eHitChannel,            // row: a channel
    eHitMix,
    eHitLayer,
    eHitTab,
    eHitPage,
    eHitScene,
    eHitRecall,
    eHitType,               // row: the compressor's
    eHitSource,             // row: a tQuSource
    eHitFlatPeq,
    eHitFlatGeq,
    eHitRename,
    eHitConnect,
    eHitLock,
    eHitFind,
    eHitAddress,
    eHitZoom,
    eHitHelp,
    eHitTips,
    eHitLog,
    eHitReadAgain,
    eHitKeep,               // the library's
    eHitFile,
    eHitFiles,              // row: how many further down
    eHitLines,
    eHitPart,
    eHitScope,
    eHitRestore,
    eHitStop,
    eHitKeptName,
    eHitTrash,
    eHitFolder,
    eHitGive,               // the automation's. row: a control
    eHitGiveUp,
    eHitTakeAway,
    eHitWhenStopped,
    eHitSendAll,
} tHitKind;

typedef enum {
    ePageMixer = 0,
    ePageScenes,
    ePageMeters,
    ePageLibrary,
    ePageAutomation,        // in a plug-in
} tQuPage;

typedef enum {
    eTabChannel = 0,
    eTabGate,
    eTabPeq,
    eTabGeq,
    eTabComp,
    eTabRouting,
    eTabMembers,
    eTabCount,
} tQuTab;

typedef enum {
    eSourceLocal = 0,
    eSourceSnake,
    eSourceUsb,
} tQuSource;

typedef enum {
    eDragNone = 0,
    eDragSideways,
    eDragUp,
    eDragDot,
} tQuDrag;

typedef struct {
    tSimpleWindow   window;
    int             page, layer, channel, tab, mix, scene;
    tQuDrag         drag;
    int             place;              // dragged
    double          lastX, lastY;
    double          along, across;      // the value being dragged, finer than its steps; a dot's frequency
    double          room;               // how far the pointer goes for all of it
    int             pressed;            // the place last pressed, for a double click
    double          pressedAt;
    int             chosen;             // the place typing goes to, -1 none
    tTyping         typing;
    char            note[160];          // why something was refused
    double          noteUntil;
    int             pixelWidth;         // of the last frame
    tSynthLibMeter  meters[QU_CHANNELS][2];

    // the library
    char            kept[QU_KEPT_BYTES]; // the file chosen, "" none
    tQuModel *      saved;               // what is in it
    bool            keptRead, keptGood;
    time_t          keptWhen;
    unsigned int    parts;              // a bit a tQuPart
    bool            oneChannel;
    int             fileTop, lineTop;
    double          wheel;

    tQuAutomation * automation;         // the instance's; NULL in the application, and once it has gone
    int             learning;           // the control being given something, -1 none
} tQuUi;

extern tQuUi *    gUi;                  // the window being drawn or pressed

extern const tRgb gQuPane, gQuPaneLow, gQuInk, gQuBlue, gQuGreen, gQuRed, gQuAmber, gQuYellow, gQuOff, gQuTeal;

// A place: a channel, a parameter and an index in one number
static inline int qu_place(int channel, int id, int index) {
    return (channel << 16) | (id << 8) | index;
}

int qu_at(int place);                   // the value now, -1 not known

void qu_rect(double x, double y, double w, double h, tRgb colour);
void qu_pane(double x, double y, double w, double h, const char * title);
void qu_middle_text(double x, double w, double y, double height, tRgb colour, const char * s);
void qu_hit(double x, double y, double w, double h, int kind, int row);
void qu_button(double x, double y, double w, double h, int kind, int row, tRgb colour, const char * label);
void qu_switch(double x, double y, double w, double h, int channel, int id, int index, tRgb lit, const char * label);  // grey when off, faint when there is none
void qu_box(double x, double y, double w, int channel, int id, int index);
void qu_pan(double x, double y, double w, int channel, int index);
void qu_shown_name(int channel, char out[16]);
void qu_whole_name(int channel, char * out, size_t length);     // "Ch 1  Kick", as several may share a name
void qu_channel_meter(double x, double y, double w, double h, int channel, bool out);
void qu_reduction(double x, double y, double w, double h, int channel, tQuMeter which, bool in);

void qu_channel_draw(void);             // the upper pane
bool qu_tab_fits(int tab, int channel);
const char * qu_tab_name(int tab, int channel);
tQuSource qu_source(int channel);

void qu_scenes_draw(void);
void qu_meters_draw(void);

void qu_library_draw(void);
bool qu_library_press(int kind, int row);       // false: not one of its own
const char * qu_library_hint(int kind);         // NULL likewise
void qu_library_scroll(double x, double rows);

void qu_automation_draw(void);
void qu_automation_learning_draw(void);         // over the foot
bool qu_automation_press(int kind, int row);
bool qu_automation_learn(int kind, int row);
const char * qu_automation_hint(int kind);

void qu_tip(double x, double y, double w, double h, const char * text);          // notes §6
void qu_tip_hit(const tSimpleHit * hit);                                         // the last, NULL: none

void qu_tell(const char * note);                                                 // in red, at the foot
bool qu_may_edit_now(void);                                                      // and if not, says why
void qu_setting_name(int channel, int id, int index, char * out, size_t length); // "Gate threshold", "Send to Mix 1"

#endif

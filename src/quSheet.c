/*
 * QuPanel - questions, help and the zoom sizes, drawn in the panel itself: Windows and Linux.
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
// Notes: Docs/code-notes/quPlatform.md - "// notes §k" refers there.

#if !defined (__APPLE__)

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "quApp.h"
#include "quDraw.h"
#include "quDrawParts.h"
#include "quPlatform.h"
#include "quSheet.h"
#include "synthlibGlobals.h"
#include "utilsGraphics.h"

#define LINES_MAX      (120)
#define LINE_H         (16.0)
#define TITLE_H        (16.0)
#define EDGE           (20.0)
#define NARROW         (520.0)
#define WIDE           (1040.0)
#define BUTTON_W       (150.0)
#define BUTTON_H       (28.0)
#define FIELD_H        (28.0)
#define KEY_ESCAPE     (256)            // GLFW's numbers
#define KEY_RETURN     (257)
#define KEY_BACK       (259)
#define KEY_ENTER      (335)

typedef enum {
    eSheetNone = 0,
    eSheetSays,                         // only OK
    eSheetAsks,
    eSheetText,
    eSheetZoom,
} tSheetKind;

typedef struct {
    int start, length;                  // of the message
} tLine;

static struct {
    tSheetKind   kind;
    tQuUi *      ui;                    // the window it is in
    char         title[200];
    char         message[8000];
    char         button[40];
    char         text[128];
    bool         fresh;                 // the text is as it came: the first letter typed replaces it
    void         (*done)(int what);
    void         (*doneText)(int what, const char * text);
    int          what;
    double       roomW, roomH;          // the screen's, in pixels
    tLine        lines[LINES_MAX];
    int          lineCount;             // 0 until it is drawn, as that needs the font
    double       x, y, w, h;
} gSheet;

static const int kPercents[] = {50, 60, 75, 90, 100, 110, 125, 150, 175, 200};
#define PERCENTS    ((int)(sizeof(kPercents) / sizeof(kPercents[0])))

static void * (*gViewOf)(void * ui);
static bool (*gResize)(void * ui, double width, double height);

// ---- Opening -------------------------------------------------------------------------------------------------------

static bool open_sheet(tSheetKind kind, const char * title, const char * message, const char * button) {
    if (gUi == NULL) {
        return false;
    }
    memset(&gSheet, 0, sizeof(gSheet));
    gSheet.kind = kind;
    gSheet.ui   = gUi;
    snprintf(gSheet.title, sizeof(gSheet.title), "%s", title);
    snprintf(gSheet.message, sizeof(gSheet.message), "%s", message);
    snprintf(gSheet.button, sizeof(gSheet.button), "%s", button);
    return true;
}

void qu_ask(const char * title, const char * message, const char * button, void ( *done )(int what), int what) {
    if (open_sheet(eSheetAsks, title, message, button)) {
        gSheet.done = done;
        gSheet.what = what;
    }
}

void qu_ask_text(const char * title, const char * message, const char * now, void ( *done )(int what, const char * text), int what) {
    if (open_sheet(eSheetText, title, message, "OK")) {
        snprintf(gSheet.text, sizeof(gSheet.text), "%s", now);
        gSheet.fresh    = true;
        gSheet.doneText = done;
        gSheet.what     = what;
    }
}

void qu_show_help(void) {
    (void)open_sheet(eSheetSays, "QuPanel " SYNTHLIB_VERSION_STRING, gQuHelp, "OK");
}

void qu_sheet_forget(const void * ui) {
    if (gSheet.ui == ui) {
        memset(&gSheet, 0, sizeof(gSheet));
    }
}

static bool here(void) {
    return (gSheet.kind != eSheetNone) && (gSheet.ui == gUi);
}

// ---- Zoom: notes §1 ------------------------------------------------------------------------------------------------

void qu_zoom_with(void * ( *viewOf )(void * ui), bool ( *resize )(void * ui, double width, double height)) {
    gViewOf = viewOf;
    gResize = resize;
}

static double scale_of(void * ui) {
    double scale = qu_screen_scale((gViewOf != NULL) ? gViewOf(ui) : NULL);

    return (scale > 0.0) ? scale : 1.0;
}

int qu_zoom(void * ui) {
    int pixels = ((tQuUi *)ui)->pixelWidth;

    return (pixels > 0) ? (int)lround(pixels * 100.0 / (QU_WINDOW_W * scale_of(ui))) : 100;
}

void qu_choose_zoom(void * ui) {
    if (open_sheet(eSheetZoom, "Zoom", "How large the window is. Sizes that would not fit this screen are grey.", "")) {
        qu_screen((gViewOf != NULL) ? gViewOf(ui) : NULL, &gSheet.roomW, &gSheet.roomH);
    }
}

static bool percent_fits(int percent) {
    double scale = scale_of(gSheet.ui) * percent / 100.0;

    return ((QU_WINDOW_W * scale) <= gSheet.roomW) && ((QU_WINDOW_H * scale) <= gSheet.roomH);
}

// ---- Drawing -------------------------------------------------------------------------------------------------------

static double width_of(const char * s, int length) {
    char part[400];

    snprintf(part, sizeof(part), "%.*s", length, s);
    return get_text_width(part, QU_TEXT, eNoCache);
}

static void add_line(int start, int length) {
    if (gSheet.lineCount < LINES_MAX) {
        gSheet.lines[gSheet.lineCount++] = (tLine){
            start, length
        };
    }
}

static void break_lines(double room) {
    const char * s     = gSheet.message;
    int          start = 0, end = 0;        // the line so far

    for (int at = 0; ; ) {
        int word = (int)strcspn(s + at, " \n");

        if ((end > start) && ((((at + word) - start) > 390) || (width_of(s + start, (at + word) - start) > room))) {
            add_line(start, end - start);
            start = at;
        }
        end = at + word;

        if (s[end] != ' ') {
            add_line(start, end - start);
            start = end + 1;
        }

        if (s[end] == '\0') {
            return;
        }
        at  = end + 1;
        end = (s[end] == '\n') ? at : end;
    }
}

static double button_y(void) {
    return gSheet.y + gSheet.h - EDGE - BUTTON_H;
}

static void lay_out(void) {
    bool   large = strlen(gSheet.message) > 1000;
    double below = (gSheet.kind == eSheetText) ? (FIELD_H + 14.0) : ((gSheet.kind == eSheetZoom) ? ((BUTTON_H + 10.0) * 2.0) : 0.0);

    gSheet.w = large ? WIDE : NARROW;
    break_lines(gSheet.w - (EDGE * 2.0));
    gSheet.h = (EDGE * 2.0) + TITLE_H + 14.0 + (gSheet.lineCount * LINE_H) + 14.0 + below + BUTTON_H;
    gSheet.x = (QU_WINDOW_W - gSheet.w) * 0.5;
    gSheet.y = fmax(4.0, (QU_WINDOW_H - gSheet.h) * 0.4);
}

static double percent_x(int i) {
    return gSheet.x + EDGE + ((i % 5) * ((gSheet.w - (EDGE * 2.0) + 8.0) / 5.0));
}

static double percent_y(int i) {                // two rows above Cancel
    return button_y() - ((BUTTON_H + 10.0) * ((i < 5) ? 2.0 : 1.0));
}

#define PERCENT_W    (((gSheet.w - (EDGE * 2.0) + 8.0) / 5.0) - 8.0)

static double yes_x(void) {
    return gSheet.x + gSheet.w - EDGE - BUTTON_W;
}

static void draw_field(void) {
    double x = gSheet.x + EDGE, y = button_y() - FIELD_H - 14.0, w = gSheet.w - (EDGE * 2.0);
    char   shown[132];

    qu_rect(x, y, w, FIELD_H, gQuPane);

    if (gSheet.fresh && (gSheet.text[0] != '\0')) {
        qu_rect(x + 6.0, y + 6.0, fmin(w - 12.0, width_of(gSheet.text, (int)strlen(gSheet.text)) + 4.0), FIELD_H - 12.0, gQuBlue);
        simple_text(x + 8.0, y + 8.0, QU_TEXT, w - 16.0, gSimpleWhite, gSheet.text);
        return;
    }
    snprintf(shown, sizeof(shown), "%s%s", gSheet.text, (fmod(qu_seconds(), 1.0) < 0.6) ? "_" : "");
    simple_text(x + 8.0, y + 8.0, QU_TEXT, w - 16.0, gSimpleWhite, shown);
}

void qu_sheet_draw(void) {
    if (!here()) {
        return;
    }

    if (gSheet.lineCount == 0) {
        lay_out();
    }
    qu_rect(gSheet.x - 2.0, gSheet.y - 2.0, gSheet.w + 4.0, gSheet.h + 4.0, gQuBlue);
    qu_rect(gSheet.x, gSheet.y, gSheet.w, gSheet.h, gQuInk);
    simple_text(gSheet.x + EDGE, gSheet.y + EDGE, TITLE_H, gSheet.w - (EDGE * 2.0), gSimpleWhite, gSheet.title);

    for (int i = 0; i < gSheet.lineCount; i++) {
        char line[400];

        snprintf(line, sizeof(line), "%.*s", gSheet.lines[i].length, gSheet.message + gSheet.lines[i].start);
        simple_text(gSheet.x + EDGE, gSheet.y + EDGE + TITLE_H + 14.0 + (i * LINE_H), QU_TEXT, gSheet.w - EDGE, gSimpleSoft, line);
    }

    if (gSheet.kind == eSheetZoom) {
        int now = qu_zoom(gSheet.ui);

        for (int i = 0; i < PERCENTS; i++) {
            char text[8];
            bool fits = percent_fits(kPercents[i]);

            snprintf(text, sizeof(text), "%d%%", kPercents[i]);

            if (fits) {
                qu_button(percent_x(i), percent_y(i), PERCENT_W, BUTTON_H, -1, 0, (kPercents[i] == now) ? gQuGreen : gQuOff, text);
            } else {
                qu_rect(percent_x(i), percent_y(i), PERCENT_W, BUTTON_H, gQuPaneLow);
                qu_middle_text(percent_x(i), PERCENT_W, percent_y(i) + 8.0, QU_TEXT, (tRgb){0.45, 0.45, 0.48}, text);
            }
        }
    }

    if (gSheet.kind == eSheetText) {
        draw_field();
    }

    if (gSheet.kind != eSheetSays) {
        qu_button(gSheet.x + EDGE, button_y(), BUTTON_W, BUTTON_H, -1, 0, gQuOff, "Cancel");
    }

    if (gSheet.kind != eSheetZoom) {
        qu_button(yes_x(), button_y(), BUTTON_W, BUTTON_H, -1, 0, (gSheet.kind == eSheetAsks) ? gQuAmber : gQuGreen, gSheet.button);
    }
}

// ---- Answering -----------------------------------------------------------------------------------------------------

// Closed first: what is done next may ask something else
static void answer(bool agreed) {
    void         (*done)(int what)                           = gSheet.done;
    void         (*doneText)(int what, const char * text)    = gSheet.doneText;
    int          what                                        = gSheet.what;
    char         text[sizeof(gSheet.text)];
    const char * from                                        = gSheet.text + strspn(gSheet.text, " ");
    size_t       length                                      = strlen(from);

    while ((length > 0) && (from[length - 1] == ' ')) {
        length--;
    }
    snprintf(text, sizeof(text), "%.*s", (int)length, from);
    memset(&gSheet, 0, sizeof(gSheet));

    if (!agreed || (qu_link() == NULL)) {
        return;
    }

    if (done != NULL) {
        done(what);
    } else if (doneText != NULL) {
        doneText(what, text);
    }
}

static bool in(double x, double y, double left, double top, double w, double h) {
    return (x >= left) && (x < (left + w)) && (y >= top) && (y < (top + h));
}

static void press_percent(double x, double y) {
    for (int i = 0; i < PERCENTS; i++) {
        if (in(x, y, percent_x(i), percent_y(i), PERCENT_W, BUTTON_H) && percent_fits(kPercents[i])) {
            void * ui = gSheet.ui;

            answer(false);

            if ((gResize != NULL) && !gResize(ui, QU_WINDOW_W * kPercents[i] / 100.0, QU_WINDOW_H * kPercents[i] / 100.0)) {
                qu_tell("Your DAW keeps this window as it is.");
            }
            return;
        }
    }
}

bool qu_sheet_press(double x, double y) {
    if (!here()) {
        return false;
    }

    if ((gSheet.kind != eSheetSays) && in(x, y, gSheet.x + EDGE, button_y(), BUTTON_W, BUTTON_H)) {
        answer(false);
    } else if ((gSheet.kind != eSheetZoom) && in(x, y, yes_x(), button_y(), BUTTON_W, BUTTON_H)) {
        answer(true);
    } else if (gSheet.kind == eSheetZoom) {
        press_percent(x, y);
    } else {
        gSheet.fresh = false;           // a click in the text: what is typed now goes on from it
    }
    return true;
}

// Return agrees only to what changes nothing on the mixer: the text and OK. As on the Mac, a question wants a press
bool qu_sheet_key(int key, unsigned int codepoint) {
    size_t length = strlen(gSheet.text);

    if (!here()) {
        return false;
    }

    if (key == KEY_ESCAPE) {
        answer(false);
    } else if ((key == KEY_RETURN) || (key == KEY_ENTER)) {
        answer((gSheet.kind == eSheetText) || (gSheet.kind == eSheetSays));
    } else if (gSheet.kind != eSheetText) {
        return true;
    } else if (key == KEY_BACK) {
        gSheet.text[(gSheet.fresh || (length == 0)) ? 0 : (length - 1)] = '\0';
        gSheet.fresh                                                    = false;
    } else if ((codepoint >= 0x20) && (codepoint < 0x7F)) {
        length       = gSheet.fresh ? 0 : length;
        gSheet.fresh = false;

        if (length < (sizeof(gSheet.text) - 1)) {
            gSheet.text[length]     = (char)codepoint;
            gSheet.text[length + 1] = '\0';
        }
    }
    return true;
}

#endif // not __APPLE__

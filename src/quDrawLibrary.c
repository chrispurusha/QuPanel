/*
 * QuPanel - the settings kept on this Mac: saving them, seeing what differs, and putting them back.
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
// Notes: Docs/code-notes/quDrawLibrary.md - "// notes §k" refers there.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "quDrawParts.h"
#include "quFiles.h"
#include "quPlatform.h"
#include "quRestore.h"

#define TOP             (QU_PANE_Y)
#define WHOLE           ((QU_STRIPS_Y + QU_STRIPS_H) - TOP)
#define FILES_W         (300.0)
#define RIGHT_X         (QU_PANE_X + FILES_W + 8.0)
#define RIGHT_W         (QU_PANE_W - FILES_W - 8.0)
#define FILES_Y         (TOP + 76.0)
#define FILE_H          (26.0)
#define FILE_ROWS       (21)
#define LIST_Y          (TOP + 178.0)
#define LINE_H          (19.0)
#define LINES           (22)
#define FILES_MAX       (500)
#define SUFFIX          ".quset"
#define SCAN_EVERY      (1.0)
#define FOLDER_BYTES    (1024)

typedef struct {
    char   name[QU_KEPT_BYTES];
    time_t when;
} tFile;

static tFile     gFiles[FILES_MAX];
static int       gFileCount;
static double    gScanned = -100.0;
static tQuChange gChanges[QU_CHANGES_MAX];              // of the window being drawn
static int       gChangeCount;
static tQuChange gAsked[QU_CHANGES_MAX];                // what the question on screen is about
static int       gAskedCount;
static char      gTarget[QU_KEPT_BYTES];

// ---- Files ---------------------------------------------------------------------------------------------------------

static bool path_of(const char * name, char * out, size_t length) {
    char folder[FOLDER_BYTES];

    return qu_library_folder(folder, sizeof(folder)) && (snprintf(out, length, "%s/%s" SUFFIX, folder, name) < (int)length);
}

static int newest_first(const void * a, const void * b) {
    const tFile * one = a, * other = b;

    return (one->when != other->when) ? ((one->when < other->when) ? 1 : -1) : strcmp(other->name, one->name);
}

static bool take_file(void * user, const char * found) {
    size_t  length = strlen(found), end = strlen(SUFFIX);
    char    path[FOLDER_BYTES + 128];
    tFile * file   = &gFiles[gFileCount];

    (void)user;

    if ((found[0] == '.') || (length <= end) || ((length - end) >= QU_KEPT_BYTES) || (strcmp(found + length - end, SUFFIX) != 0)) {
        return true;
    }
    snprintf(file->name, sizeof(file->name), "%.*s", (int)(length - end), found);

    if (path_of(file->name, path, sizeof(path)) && qu_file_when(path, &file->when)) {
        gFileCount++;
    }
    return gFileCount < FILES_MAX;
}

static void scan(void) {
    char folder[FOLDER_BYTES];

    gFileCount = 0;
    gScanned   = qu_seconds();

    if (qu_library_folder(folder, sizeof(folder))) {
        qu_folder_each(folder, take_file, NULL);
    }
    qsort(gFiles, (size_t)gFileCount, sizeof(gFiles[0]), newest_first);
}

// Beyond a slash and a colon, what Windows keeps for itself
static bool may_be_in_a_name(unsigned char c) {
#if defined (_WIN32)

    if (strchr("\\*?\"<>|", c) != NULL) {
        return false;
    }
#endif
    return (c >= 0x20) && (c != '/') && (c != ':') && (c != 0x7F);
}

// What a file may be called, and what can be drawn
static void tidy(const char * given, char out[QU_KEPT_BYTES]) {
    size_t n = 0;

    while (*given == ' ' || *given == '.') {
        given++;
    }

    for ( ; (*given != '\0') && (n < (QU_KEPT_BYTES - 8)); given++) {
        unsigned char c = (unsigned char)*given;

        if (c < 0x80) {
            out[n++] = may_be_in_a_name(c) ? (char)c : '-';
        } else if (c >= 0xC0) {
            out[n++] = '_';                     // once for each letter that cannot be drawn
        }
    }

    while ((n > 0) && (out[n - 1] == ' ')) {
        n--;
    }
    out[n] = '\0';
}

static bool there_is(const char * name) {
    char   path[FOLDER_BYTES + 128];
    time_t when;

    return path_of(name, path, sizeof(path)) && qu_file_when(path, &when);
}

// Never over another
static void free_name(char name[QU_KEPT_BYTES]) {
    char tried[QU_KEPT_BYTES];

    snprintf(tried, sizeof(tried), "%s", name);

    for (int i = 2; there_is(tried) && (i < 1000); i++) {
        snprintf(tried, sizeof(tried), "%.*s %d", QU_KEPT_BYTES - 6, name, i);
    }

    snprintf(name, QU_KEPT_BYTES, "%s", tried);
}

static void dated(const char * before, char out[QU_KEPT_BYTES]) {
    char      when[32];
    time_t    now = time(NULL);
    struct tm parts;

    (void)localtime_r(&now, &parts);
    (void)strftime(when, sizeof(when), "%Y-%m-%d %H.%M", &parts);
    snprintf(out, QU_KEPT_BYTES, "%s %s", before, when);
}

static void choose(tQuUi * ui, const char * name) {
    snprintf(ui->kept, sizeof(ui->kept), "%s", name);
    ui->keptRead = false;
    ui->lineTop  = 0;
}

// The file chosen, read when it is first wanted and when it has changed
static bool chosen_is_read(void) {
    char   path[FOLDER_BYTES + 128];
    time_t when;

    if ((gUi->kept[0] == '\0') || !path_of(gUi->kept, path, sizeof(path)) || !qu_file_when(path, &when)) {
        gUi->kept[0] = '\0';
        return false;
    }

    if (gUi->saved == NULL) {
        gUi->saved = malloc(sizeof(*gUi->saved));
    }

    if ((gUi->saved != NULL) && (!gUi->keptRead || (when != gUi->keptWhen))) {
        gUi->keptGood = qu_store_read(gUi->saved, path);
        gUi->keptWhen = when;
        gUi->keptRead = true;
    }
    return (gUi->saved != NULL) && gUi->keptGood;
}

// ---- What is asked -------------------------------------------------------------------------------------------------

static bool save_as(const char * name) {
    char path[FOLDER_BYTES + 128];

    if (qu_link_state(qu_link()) != eQuLive) {
        qu_tell("Nothing saved: the mixer is not connected.");
        return false;
    }

    if (!path_of(name, path, sizeof(path)) || !qu_store_write(gModel, path)) {
        qu_tell("Nothing saved: the file could not be written. Is the disk full?");
        return false;
    }
    gScanned = -100.0;
    return true;
}

static void save_named(int what, const char * given) {
    char name[QU_KEPT_BYTES];

    (void)what;
    tidy(given, name);

    if (name[0] == '\0') {
        dated("Mixer", name);
    }
    free_name(name);

    if (save_as(name) && (gUi != NULL)) {
        choose(gUi, name);
    }
}

void qu_library_save(void) {
    char name[QU_KEPT_BYTES];

    if (qu_link_state(qu_link()) != eQuLive) {
        qu_tell("Nothing to save: the mixer is not connected.");
        return;
    }
    dated("Mixer", name);
    qu_ask_text("Save the mixer's settings", "Everything the mixer has said of itself as it is now, in a file on " QU_THIS ". The mixer is only read. Its stored scenes are not part of it.", name, save_named, 0);
}

static void renamed(int what, const char * given) {
    char name[QU_KEPT_BYTES], from[FOLDER_BYTES + 128], to[FOLDER_BYTES + 128];

    (void)what;
    tidy(given, name);

    if ((name[0] == '\0') || (strcmp(name, gTarget) == 0)) {
        return;
    }
    free_name(name);

    if (!path_of(gTarget, from, sizeof(from)) || !path_of(name, to, sizeof(to)) || !qu_file_move(from, to)) {
        qu_tell("It could not be renamed.");
        return;
    }
    gScanned = -100.0;

    if ((gUi != NULL) && (strcmp(gUi->kept, gTarget) == 0)) {
        choose(gUi, name);
    }
}

static void trashed(int what) {
    char path[FOLDER_BYTES + 128];

    (void)what;

    if (!path_of(gTarget, path, sizeof(path)) || !qu_trash(path)) {
        qu_tell("It could not be moved to the " QU_BIN ".");
    }
    gScanned = -100.0;
}

// A way back first: without it nothing is sent
static void restore_agreed(int what) {
    char name[QU_KEPT_BYTES];

    (void)what;
    dated("Before restore", name);
    free_name(name);

    if (!qu_may_edit_now() || !save_as(name)) {
        return;
    }

    if (!qu_restore_start(qu_link(), gAsked, gAskedCount)) {
        qu_tell("Nothing was put back: another restore is under way.");
    }
}

static void ask_restore(void) {
    char title[120], message[360];
    bool phantom = false;

    if (!qu_may_edit_now() || qu_restore_busy() || (gChangeCount == 0)) {
        return;
    }
    memcpy(gAsked, gChanges, (size_t)gChangeCount * sizeof(gChanges[0]));
    gAskedCount = gChangeCount;

    for (int i = 0; i < gAskedCount; i++) {
        phantom = phantom || (gAsked[i].part == eQuPartPhantom);
    }

    snprintf(title, sizeof(title), "Put %d setting%s back from \"%s\"?", gAskedCount, (gAskedCount == 1) ? "" : "s", gUi->kept);
    snprintf(message, sizeof(message), "Faders and gains may go up, so turn your speakers down first.%s The settings as they are now are saved before anything is sent, so you can return to them.",
             phantom ? " 48V will change too." : "");
    qu_ask(title, message, "Put Back", restore_agreed, 0);
}

bool qu_library_press(int kind, int row) {
    char title[QU_KEPT_BYTES + 40];

    switch (kind) {
        case eHitKeep:
            qu_library_save();
            return true;

        case eHitFile:

            if (row < gFileCount) {
                choose(gUi, gFiles[row].name);
            }
            return true;

        case eHitFiles:
            gUi->fileTop   += row;
            return true;

        case eHitLines:
            gUi->lineTop   += row;
            return true;

        case eHitPart:
            gUi->parts     ^= 1u << row;
            gUi->lineTop    = 0;
            return true;

        case eHitScope:
            gUi->oneChannel = !gUi->oneChannel;
            gUi->lineTop    = 0;
            return true;

        case eHitRestore:
            ask_restore();
            return true;

        case eHitStop:
            qu_restore_stop();
            return true;

        case eHitKeptName:
            snprintf(gTarget, sizeof(gTarget), "%s", gUi->kept);
            qu_ask_text("Rename", "A new name for these settings.", gTarget, renamed, 0);
            return true;

        case eHitTrash:
            snprintf(gTarget, sizeof(gTarget), "%s", gUi->kept);
            snprintf(title, sizeof(title), "Move \"%s\" to the " QU_BIN "?", gTarget);
            qu_ask(title, "It can be taken out of the " QU_BIN " again until that is emptied.", "Move to " QU_BIN, trashed, 0);
            return true;

        case eHitFolder:
            qu_show_library();
            return true;

        default:
            return false;
    }
}

const char * qu_library_hint(int kind) {
    switch (kind) {
        case eHitKeep:     return "Save every setting of the mixer as it is now. Only reads";

        case eHitFile:     return "Show what differs between this and the mixer. Nothing is sent";

        case eHitFiles:
        case eHitLines:    return "Further up or down the list";

        case eHitPart:     return "Whether this part is compared and put back";

        case eHitScope:    return "Every channel, or only the one chosen on the Mixer page";

        case eHitRestore:  return "Send the settings listed to the mixer. Asks first, and saves the present ones";

        case eHitStop:     return "Stop here. What was sent stays; \"Before restore\" has how it was";

        case eHitKeptName: return "Give it another name";

        case eHitTrash:    return "Move it to the " QU_BIN ". Asks first";

        case eHitFolder:   return "Show the files in the Finder";

        default:           return NULL;
    }
}

// ---- Drawing -------------------------------------------------------------------------------------------------------

static int kept_within(int top, int count, int shown) {
    int most = count - shown;

    return (top > most) ? ((most > 0) ? most : 0) : ((top < 0) ? 0 : top);
}

static void draw_scroll(double x, double y, int kind, int top, int count, int shown) {
    char text[48];

    if (count > shown) {
        qu_button(x, y, 60.0, 22.0, (top > 0) ? kind : -1, -shown, gQuOff, "Up");
        qu_button(x + 66.0, y, 60.0, 22.0, ((top + shown) < count) ? kind : -1, shown, gQuOff, "Down");
        snprintf(text, sizeof(text), "%d to %d of %d", top + 1, top + shown, count);
        simple_text(x + 136.0, y + 6.0, QU_SMALL, 160.0, gSimpleSoft, text);
    }
}

static void draw_files(void) {
    double x = QU_PANE_X, y = FILES_Y;
    char   shown[QU_KEPT_BYTES];

    qu_pane(x, TOP, FILES_W, WHOLE, "Library");
    qu_button(x + 12.0, TOP + 32.0, FILES_W - 116.0, 32.0, eHitKeep, 0, gQuGreen, "Save Mixer's Settings...");
    qu_button(x + FILES_W - 96.0, TOP + 32.0, 84.0, 32.0, eHitReadAgain, 0, gQuOff, "Read Again");

    if ((qu_seconds() - gScanned) > SCAN_EVERY) {
        scan();
    }
    gUi->fileTop = kept_within(gUi->fileTop, gFileCount, FILE_ROWS);

    if (gFileCount == 0) {
        simple_text(x + 14.0, y + 8.0, QU_TEXT, FILES_W - 28.0, gSimpleSoft, "Nothing saved yet.");
    }

    for (int i = 0; (i < FILE_ROWS) && ((gUi->fileTop + i) < gFileCount); i++) {
        const char * name   = gFiles[gUi->fileTop + i].name;
        bool         chosen = strcmp(name, gUi->kept) == 0;

        tidy(name, shown);
        qu_rect(x + 12.0, y, FILES_W - 24.0, FILE_H - 2.0, chosen ? gQuBlue : gQuInk);
        simple_text(x + 20.0, y + 6.0, QU_TEXT, FILES_W - 40.0, gSimpleWhite, shown);
        qu_hit(x + 12.0, y, FILES_W - 24.0, FILE_H, eHitFile, gUi->fileTop + i);
        y += FILE_H;
    }

    draw_scroll(x + 12.0, FILES_Y + (FILE_ROWS * FILE_H) + 6.0, eHitFiles, gUi->fileTop, gFileCount, FILE_ROWS);
    y            = TOP + WHOLE - 40.0;
    bool any = gUi->kept[0] != '\0';

    qu_button(x + 12.0, y, 84.0, 28.0, any ? eHitKeptName : -1, 0, gQuOff, "Rename...");
    qu_button(x + 102.0, y, 84.0, 28.0, any ? eHitTrash : -1, 0, gQuOff, QU_BIN_BUTTON);
    qu_button(x + 192.0, y, 96.0, 28.0, eHitFolder, 0, gQuOff, "Show Folder");
}

static void value_text(const tQuChange * change, bool saved, char * out, size_t length) {
    int  value = saved ? change->saved : change->now;
    char name[QU_NAME_BYTES];

    if (change->id == QU_NAME_ID) {
        if (saved) {
            snprintf(name, sizeof(name), "%s", change->name);
        } else {
            qu_name(gModel, change->channel, name);
        }
        snprintf(out, length, "%s", (name[0] != '\0') ? name : "(none)");
    } else if ((change->id == QU_MUTE_ID) || qu_is_groups(change->id) || qu_is_switch(change->id)) {
        snprintf(out, length, "%s", (value != 0) ? "On" : "Off");
    } else {
        qu_text(change->channel, change->id, value, out, length);
    }
}

static void draw_changes(void) {
    double y = LIST_Y;
    char   channel[40], what[80], text[48];

    qu_rect(RIGHT_X + 12.0, LIST_Y - 20.0, RIGHT_W - 24.0, 18.0, gQuPaneLow);
    simple_text(RIGHT_X + 20.0, LIST_Y - 16.0, QU_SMALL, 80.0, gSimpleSoft, "Channel");
    simple_text(RIGHT_X + 150.0, LIST_Y - 16.0, QU_SMALL, 200.0, gSimpleSoft, "Setting");
    simple_text(RIGHT_X + 360.0, LIST_Y - 16.0, QU_SMALL, 120.0, gSimpleSoft, "On the mixer now");
    simple_text(RIGHT_X + 500.0, LIST_Y - 16.0, QU_SMALL, 120.0, gSimpleSoft, "Saved");
    gUi->lineTop = kept_within(gUi->lineTop, gChangeCount, LINES);

    for (int i = 0; (i < LINES) && ((gUi->lineTop + i) < gChangeCount); i++) {
        const tQuChange * change = &gChanges[gUi->lineTop + i];

        qu_whole_name(change->channel, channel, sizeof(channel));
        qu_setting_name(change->channel, change->id, change->index, what, sizeof(what));
        qu_rect(RIGHT_X + 12.0, y, RIGHT_W - 24.0, LINE_H - 1.0, gQuInk);
        simple_text(RIGHT_X + 20.0, y + 3.0, QU_TEXT, 126.0, gSimpleWhite, channel);
        simple_text(RIGHT_X + 150.0, y + 3.0, QU_TEXT, 205.0, gSimpleWhite, what);
        value_text(change, false, text, sizeof(text));
        simple_text(RIGHT_X + 360.0, y + 3.0, QU_TEXT, 130.0, gSimpleSoft, text);
        value_text(change, true, text, sizeof(text));
        simple_text(RIGHT_X + 500.0, y + 3.0, QU_TEXT, 130.0, gQuYellow, text);
        y += LINE_H;
    }

    draw_scroll(RIGHT_X + 12.0, LIST_Y + (LINES * LINE_H) + 6.0, eHitLines, gUi->lineTop, gChangeCount, LINES);
}

static void progress(char * out, size_t length) {
    tQuRestoreState now = qu_restore_state();

    switch (now.phase) {
        case eQuRestoreNone:     snprintf(out, length, " ");
            break;
        case eQuRestoreSending:  snprintf(out, length, "Putting back: %d of %d", now.sent, now.count);
            break;
        case eQuRestoreChecking: snprintf(out, length, "All sent. Reading the mixer again to be sure...");
            break;
        case eQuRestoreUnread:   snprintf(out, length, "All %d sent. They could not be read back from the mixer to be sure.", now.count);
            break;
        case eQuRestoreStopped:  snprintf(out, length, "Stopped after %d of %d. \"Before restore\" has how it was.", now.sent, now.count);
            break;
        case eQuRestoreBroken:   snprintf(out, length, "Broken off after %d of %d: locked, or the mixer was lost.", now.sent, now.count);
            break;

        case eQuRestoreDone:

            if (now.wrong == 0) {
                snprintf(out, length, "Done: %d put back, and read back from the mixer.", now.count);
            } else {
                snprintf(out, length, "%d put back, but %d %s not as saved. They are listed above.", now.count - now.wrong, now.wrong, (now.wrong == 1) ? "is" : "are");
            }
            break;
    }
}

static void draw_restore(void) {
    double y = TOP + WHOLE - 44.0;
    char   text[120];

    if (qu_restore_busy()) {
        qu_button(RIGHT_X + 12.0, y, 200.0, 32.0, eHitStop, 0, gQuRed, "Stop");
    } else {
        snprintf(text, sizeof(text), "Put Back %d Setting%s...", gChangeCount, (gChangeCount == 1) ? "" : "s");
        qu_button(RIGHT_X + 12.0, y, 200.0, 32.0, (gChangeCount > 0) ? eHitRestore : -1, 0, (gChangeCount > 0) ? gQuAmber : gQuOff, (gChangeCount > 0) ? text : "Put Back...");
    }
    progress(text, sizeof(text));
    simple_text(RIGHT_X + 226.0, y + 10.0, QU_TEXT, RIGHT_W - 240.0, gSimpleSoft, text);
}

void qu_library_draw(void) {
    char   name[40], text[QU_KEPT_BYTES];
    double x    = RIGHT_X + 12.0;

    draw_files();
    qu_pane(RIGHT_X, TOP, RIGHT_W, WHOLE, NULL);
    gChangeCount = 0;
    bool   good = chosen_is_read();

    if (gUi->kept[0] == '\0') {
        simple_text(x, TOP + 12.0, QU_TEXT, RIGHT_W - 24.0, gSimpleSoft, "Choose saved settings on the left to see how the mixer differs from them.");
        draw_restore();
        return;
    }
    tidy(gUi->kept, text);
    simple_text(x, TOP + 10.0, 15.0, RIGHT_W - 24.0, gSimpleWhite, text);

    if (!good) {
        simple_text(x, TOP + 40.0, QU_TEXT, RIGHT_W - 24.0, gSimpleWhite, "This file is damaged, or is not one of QuPanel's. It cannot be used.");
        draw_restore();
        return;
    }

    for (int part = 0; part < eQuParts; part++) {
        bool in = (gUi->parts & (1u << part)) != 0;

        qu_button(x + (part * 105.0), TOP + 40.0, 99.0, 28.0, eHitPart, part, in ? ((part == eQuPartPhantom) ? gQuRed : gQuGreen) : gQuOff, qu_part_name(part));
    }

    qu_whole_name(gUi->channel, name, sizeof(name));
    snprintf(text, sizeof(text), "Only %s", name);
    qu_button(x, TOP + 76.0, 204.0, 28.0, eHitScope, 0, gUi->oneChannel ? gQuBlue : gQuOff, gUi->oneChannel ? text : "Every Channel");

    if (qu_link_state(qu_link()) != eQuLive) {
        simple_text(x, TOP + 124.0, QU_TEXT, RIGHT_W - 24.0, gSimpleWhite, "The mixer is not connected, so there is nothing to compare with.");
        draw_restore();
        return;
    }
    int savedOn = atomic_load(&gUi->saved->model), now = atomic_load(&gModel->model);

    if (savedOn != now) {
        snprintf(text, sizeof(text), "Saved on a %s: only what this mixer has too", qu_model_name(savedOn));
        simple_text(x + 218.0, TOP + 124.0, QU_TEXT, RIGHT_W - 242.0, gQuYellow, text);
    }
    gChangeCount = qu_store_compare(gModel, gUi->saved, gUi->parts, gUi->oneChannel ? gUi->channel : -1, gChanges, QU_CHANGES_MAX);

    int beyond = qu_store_beyond(gModel, gUi->saved, gUi->oneChannel ? gUi->channel : -1);

    if (beyond > 0) {
        snprintf(text, sizeof(text), "%d more differ%s that can only be set on the mixer, as the FX", beyond, (beyond == 1) ? "s" : "");
        simple_text(x + 218.0, TOP + 84.0, QU_TEXT, RIGHT_W - 242.0, gSimpleSoft, text);
    }

    if (gChangeCount == 0) {
        simple_text(x, TOP + 124.0, QU_TEXT, RIGHT_W - 24.0, gSimpleWhite, "The mixer is just as saved, in the parts lit above.");
    } else {
        snprintf(text, sizeof(text), "%d differ%s", gChangeCount, (gChangeCount == 1) ? "s" : "");
        simple_text(x, TOP + 124.0, QU_TEXT, RIGHT_W - 24.0, gSimpleWhite, text);
        draw_changes();
    }
    draw_restore();
}

void qu_library_scroll(double x, double rows) {
    int by = (int)lround(rows);

    if (x < RIGHT_X) {
        gUi->fileTop += by;
    } else {
        gUi->lineTop += by;
    }
}

/*
 * QuPanel - the plug-in's page: what each of its parameters moves.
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
// Notes: Docs/code-notes/quDrawAutomation.md - "// notes §k" refers there.

#include <math.h>
#include <stdio.h>

#include "quDrawParts.h"
#include "quPlatform.h"

#define TOP         (QU_PANE_Y)
#define WHOLE       ((QU_STRIPS_Y + QU_STRIPS_H) - TOP)
#define ROWS        (16)
#define ROW_H       (36.0)
#define ROWS_Y      (TOP + 136.0)
#define COLUMN_W    (474.0)

static tQuAutomation * gAskedFor;       // what the question on screen is about

static void send_all_agreed(int what) {
    (void)what;

    if ((gUi != NULL) && (gUi->automation == gAskedFor) && (gAskedFor != NULL) && qu_may_edit_now()) {
        qu_automation_send_all(gAskedFor);
    }
}

bool qu_automation_press(int kind, int row) {
    tQuAutomation * automation = gUi->automation;

    if ((automation == NULL) && (kind != eHitGiveUp)) {
        return false;
    }

    switch (kind) {
        case eHitGive:
            gUi->learning = row;
            gUi->page     = ePageMixer;
            return true;

        case eHitGiveUp:
            gUi->learning = -1;
            gUi->page     = ePageAutomation;
            return true;

        case eHitTakeAway:
            qu_automation_take_away(automation, row);
            return true;

        case eHitWhenStopped:
            atomic_store(&automation->whenStopped, !atomic_load(&automation->whenStopped));
            return true;

        case eHitSendAll:

            if (qu_may_edit_now()) {
                gAskedFor = automation;
                qu_ask("Send the song's values now?", "Every control assigned here goes to where the song has it. Faders may go up, so turn your speakers down first.", "Send", send_all_agreed, 0);
            }
            return true;

        default:
            return false;
    }
}

const char * qu_automation_hint(int kind) {
    switch (kind) {
        case eHitGive:        return "Choose what this moves: press it here, then press the control on the Mixer page";

        case eHitGiveUp:      return "Assign nothing, and go back";

        case eHitTakeAway:    return "This control then moves nothing";

        case eHitWhenStopped: return "Whether the mixer also follows your DAW while the song is stopped. Off again each time a project opens";

        case eHitSendAll:     return "Put every assigned control where the song has it. Asks first";

        default:              return NULL;
    }
}

// A press while a control is being given something. false: it was a way to get about, and does what it always does
bool qu_automation_learn(int kind, int row) {
    switch (kind) {
        case eHitChannel: case eHitMix: case eHitLayer: case eHitTab: case eHitGiveUp: case eHitHelp: case eHitTips: case eHitLog: case eHitZoom: case eHitPage:
            gUi->learning = ((kind == eHitPage) && (row != ePageMixer)) ? -1 : gUi->learning;
            return false;

        case eHitValue: case eHitFader: case eHitSwitch:
            break;

        default:
            qu_tell("That cannot be assigned. Choose a fader, a value or a switch.");
            return true;
    }

    if ((gUi->automation == NULL) || !qu_automation_give(gUi->automation, gUi->learning, row >> 16, (row >> 8) & 0xFF, row & 0xFF)) {
        qu_tell("That one asks before it changes, so it cannot be assigned.");
        return true;
    }
    gUi->learning = -1;
    gUi->page     = ePageAutomation;
    return true;
}

void qu_automation_name(const tQuAutomation * automation, int control, char * out, size_t length) {
    char channel[40], what[80];
    int  c, id, index;

    if ((automation == NULL) || !qu_automation_has(automation, control, &c, &id, &index)) {
        snprintf(out, length, "Control %d", control + 1);
        return;
    }
    qu_setting_name(c, id, index, what, sizeof(what));

    if (qu_link() != NULL) {
        qu_whole_name(c, channel, sizeof(channel));
    } else {
        snprintf(channel, sizeof(channel), "%s", qu_default_name(c));       // the plug-in with no window open
    }
    snprintf(out, length, "%s %s", channel, what);
}

void qu_automation_text(int channel, int id, int value, char * out, size_t length) {
    if ((id == QU_MUTE_ID) || qu_is_switch(id)) {
        snprintf(out, length, "%s", (value > 0) ? "On" : "Off");
    } else {
        qu_text(channel, id, value, out, length);
    }
}

static void draw_row(double x, double y, int control) {
    char number[8], name[128], value[32];
    int  channel, id, index;
    bool given = qu_automation_has(gUi->automation, control, &channel, &id, &index);

    qu_rect(x, y, COLUMN_W - 10.0, ROW_H - 4.0, gQuInk);
    snprintf(number, sizeof(number), "%d", control + 1);
    simple_text(x + 8.0, y + 9.0, QU_TEXT, 22.0, gSimpleSoft, number);

    if (given) {
        qu_automation_name(gUi->automation, control, name, sizeof(name));
        simple_text(x + 32.0, y + 9.0, QU_TEXT, 226.0, gSimpleWhite, name);
        qu_automation_text(channel, id, qu_automation_now(gModel, channel, id, index), value, sizeof(value));
        simple_text(x + 262.0, y + 9.0, QU_TEXT, 72.0, gQuYellow, value);
    } else {
        simple_text(x + 32.0, y + 9.0, QU_TEXT, 226.0, gSimpleSoft, "Moves nothing");
    }
    qu_button(x + 338.0, y + 4.0, 66.0, 24.0, eHitGive, control, gQuOff, "Assign...");
    qu_button(x + 408.0, y + 4.0, 52.0, 24.0, given ? eHitTakeAway : -1, control, gQuOff, "Clear");
}

static const char * what_goes_on(void) {
    if (qu_link_state(qu_link()) != eQuLive) {
        return "The mixer is not connected, so nothing is sent.";
    }

    if (qu_automation_count(gUi->automation) == 0) {
        return "Nothing is assigned yet.";
    }

    if (!qu_link_can_edit(qu_link())) {
        return "Locked: the mixer does not follow the song.";
    }

    if (atomic_load(&gUi->automation->playing)) {
        return "The song is playing, and the mixer follows it.";
    }
    return atomic_load(&gUi->automation->whenStopped) ? "The song is stopped, and the mixer still follows." : "The song is stopped: nothing is sent until it plays.";
}

void qu_automation_draw(void) {
    double x       = QU_PANE_X + 12.0;

    if (gUi->automation == NULL) {                  // the instance went, its window did not
        gUi->page = ePageMixer;
        return;
    }
    bool   stopped = atomic_load(&gUi->automation->whenStopped);

    qu_pane(QU_PANE_X, TOP, QU_PANE_W, WHOLE, "Automation");
    simple_text(x, TOP + 30.0, QU_TEXT, QU_PANE_W - 24.0, gSimpleSoft, "Your DAW sees 32 controls. Assign one to something on the mixer, and the song can move it.");
    simple_text(x, TOP + 48.0, QU_TEXT, QU_PANE_W - 24.0, gSimpleSoft, "Moving it here or on the mixer tells the DAW too, so it can be recorded. Opening a project never moves the mixer.");
    qu_button(x, TOP + 74.0, 220.0, 28.0, eHitWhenStopped, 0, stopped ? gQuAmber : gQuOff, stopped ? "When Stopped: Follows Too" : "When Stopped: Sends Nothing");
    qu_button(x + 230.0, TOP + 74.0, 180.0, 28.0, (qu_automation_count(gUi->automation) > 0) ? eHitSendAll : -1, 0, gQuOff, "Send Song's Values...");
    simple_text(x + 426.0, TOP + 82.0, QU_TEXT, QU_PANE_W - 450.0, gSimpleWhite, what_goes_on());

    for (int i = 0; i < QU_CONTROLS; i++) {
        draw_row(x + ((i / ROWS) * COLUMN_W), ROWS_Y - 20.0 + ((i % ROWS) * ROW_H), i);
    }
}

void qu_automation_learning_draw(void) {
    char text[160];

    snprintf(text, sizeof(text), "Press the fader, value or switch that Control %d should move. It will not change. Channels, mixes and tabs work as usual.", gUi->learning + 1);
    qu_rect(0.0, QU_WINDOW_H - 24.0, QU_WINDOW_W, 24.0, gQuBlue);
    simple_text(12.0, QU_WINDOW_H - 18.0, QU_TEXT, QU_WINDOW_W - 140.0, gSimpleWhite, text);
    qu_button(QU_WINDOW_W - 100.0, QU_WINDOW_H - 22.0, 90.0, 20.0, eHitGiveUp, 0, gQuOff, "Cancel");
}

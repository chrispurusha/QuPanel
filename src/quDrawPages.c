/*
 * QuPanel - the scenes, and all the meters.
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

#include <stdio.h>

#include "quDrawParts.h"

#define TOP       (QU_PANE_Y)
#define WHOLE     ((QU_STRIPS_Y + QU_STRIPS_H) - TOP)
#define ACROSS    (10)

void qu_scenes_draw(void) {
    int  last = atomic_load(&gModel->scene);
    char text[80];

    qu_pane(QU_PANE_X, TOP, QU_PANE_W, WHOLE, "Scenes");
    simple_text(QU_PANE_X + 12.0, TOP + 32.0, QU_TEXT, 900.0, gSimpleSoft,
                "Choose a scene, then Recall. The mixer does not say what its scenes are called, and storing one is done at the mixer.");

    for (int i = 0; i < QU_SCENES; i++) {
        double x = QU_PANE_X + 12.0 + ((i % ACROSS) * 94.0), y = TOP + 62.0 + ((i / ACROSS) * 56.0);

        snprintf(text, sizeof(text), "%d", i + 1);
        qu_button(x, y, 88.0, 48.0, eHitScene, i, (i == gUi->scene) ? gQuBlue : ((i == last) ? gQuGreen : gQuOff), text);
    }

    if (gUi->scene >= 0) {
        snprintf(text, sizeof(text), "Recall Scene %d...", gUi->scene + 1);
        qu_button(QU_PANE_X + 12.0, TOP + 642.0, 220.0, 36.0, eHitRecall, 0, gQuAmber, text);
    } else {
        qu_button(QU_PANE_X + 12.0, TOP + 642.0, 220.0, 36.0, -1, 0, gQuOff, "Recall...");
    }

    if (last >= 0) {
        snprintf(text, sizeof(text), "Last recalled: scene %d", last + 1);
    } else {
        snprintf(text, sizeof(text), "No scene recalled since this window connected.");
    }
    simple_text(QU_PANE_X + 250.0, TOP + 653.0, QU_TEXT, 600.0, gSimpleSoft, text);
}

static void draw_row(int from, int count, double y, double h) {
    double step = (QU_PANE_W - 24.0) / ((count > 24) ? count : 24);
    char   name[16];

    for (int i = 0; i < count; i++) {
        int    channel = qu_channel_at(gModel, from + i);
        bool   muted   = qu_muted(gModel, channel);
        double x       = QU_PANE_X + 12.0 + (i * step);

        qu_shown_name(channel, name);
        qu_channel_meter(x + (step * 0.2), y, step * 0.6, h, channel, (qu_kind(channel) != eQuInput) && (qu_kind(channel) != eQuStereo));
        qu_middle_text(x, step, y + h + 5.0, QU_TINY, muted ? gQuRed : gSimpleSoft, name);
        qu_hit(x, y, step, h + 18.0, eHitChannel, channel);
    }
}

void qu_meters_draw(void) {
    qu_pane(QU_PANE_X, TOP, QU_PANE_W, WHOLE, "Meters");
    simple_text(QU_PANE_X + 90.0, TOP + 8.0, QU_SMALL, 800.0, gSimpleSoft, "Inputs before their processing, everything else at its output. A muted channel's name is red. Click one to work on it.");

    int odd = atomic_load(&gModel->oddMeters), inputs = qu_count(gModel, eQuInput);
    int others = qu_channels(gModel) - inputs - qu_count(gModel, eQuMuteGroup) - qu_count(gModel, eQuDca);

    draw_row(0, inputs, TOP + 34.0, 300.0);
    draw_row(inputs, others, TOP + 376.0, 300.0);

    if (odd > 0) {
        char text[160];

        snprintf(text, sizeof(text), "No meters: this mixer sends %d values where %d were expected. Please report this number, with the model and its firmware.", odd, qu_meters_sent(gModel));
        simple_text(QU_PANE_X + 90.0, TOP + 356.0, QU_TEXT, 860.0, gQuYellow, text);
    }
}

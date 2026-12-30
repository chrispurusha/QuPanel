/*
 * QuPanel - runs a list of presses for tests; not in the application.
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
// Notes: Docs/code-notes/tests.md - "// notes §k" refers there.

#import <Cocoa/Cocoa.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "quApp.h"
#include "quDraw.h"
#include "quPlatform.h"
#include "quScript.h"
#include "utilsGraphics.h"

static tSynthLibPanel gPanel;
static void *         gUser;
static FILE *         gScript;
static int            gWait;
static bool           gDown;
static char           gShot[1024];
static char           gChoice[128];
static char           gAnswer[128] = "no";

static void save_shot(int w, int h) {
    uint8_t *          pixels = malloc((size_t)w * (size_t)h * 3);
    NSBitmapImageRep * image  = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:w pixelsHigh:h bitsPerSample:8 samplesPerPixel:3
                                 hasAlpha:NO isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w * 3 bitsPerPixel:24];

    if ((pixels != NULL) && render_backend_read_pixels_rgb(0, 0, w, h, pixels)) {
        for (int y = 0; y < h; y++) {
            memcpy(image.bitmapData + ((size_t)y * (size_t)w * 3), pixels + ((size_t)(h - 1 - y) * (size_t)w * 3), (size_t)w * 3);
        }

        [[image representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@(gShot) atomically:YES];
    } else {
        printf("no picture\n");
    }
    free(pixels);
    gShot[0] = '\0';
}

static void frame(void * user, int w, int h) {
    gUser = user;
    gQuPanel.frame(user, w, h);

    if (gShot[0] != '\0') {
        save_shot(w, h);
    }
}

const tSynthLibPanel * qu_script_panel(void) {
    gPanel       = gQuPanel;
    gPanel.frame = frame;
    return &gPanel;
}

bool qu_script_mouse_down(void) {
    return gDown;
}

void qu_script_pick(void * menu) {
    NSInteger at = [(__bridge NSMenu *)menu indexOfItemWithTitle:@(gChoice)];

    if (at < 0) {
        printf("no such item: %s\n", gChoice);
    } else {
        [(__bridge NSMenu *)menu performActionForItemAtIndex:at];
    }
}

bool qu_script_answer(const char * title, char * text, size_t length) {
    bool agreed = strcmp(gAnswer, "no") != 0;

    printf("asked: %s -> %s\n", title, gAnswer);

    if (agreed && (text != NULL)) {
        snprintf(text, length, "%s", gAnswer);
    }
    snprintf(gAnswer, sizeof(gAnswer), "no");
    return agreed;
}

// A host in small: `song on` or `off`, `param` control value
static tQuAutomation gAutomation;
static bool          gSong;

static void moved(void * user, int control, double along) {
    (void)user;
    printf("told the host: control %d at %.3f\n", control + 1, along);
}

static void host_tick(void) {
    if (getenv("QUPANEL_AUTOMATION") != NULL) {
        static bool given;

        if (!given) {
            qu_automation_init(&gAutomation);
            qu_window_automates(gUser, &gAutomation);
            given = true;
        }
        qu_automation_block(&gAutomation, 0.05, gSong, false);
        qu_automation_pump(&gAutomation, qu_link(), qu_seconds(), moved, NULL);
    }
}

void qu_script_start(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    gScript = (getenv("QUPANEL_SCRIPT") != NULL) ? fopen(getenv("QUPANEL_SCRIPT"), "r") : NULL;
}

void qu_script_tick(void) {
    char   line[1200], word[32] = "", rest[1100] = "";
    double x                                     = 0.0, y = 0.0;

    host_tick();

    if ((gWait-- > 0) || (gShot[0] != '\0')) {
        return;
    }
    gWait = 0;

    if ((gScript == NULL) || (fgets(line, sizeof(line), gScript) == NULL)) {
        [NSApp terminate:nil];
        return;
    }
    (void)sscanf(line, "%31s %1099[^\n]", word, rest);
    (void)sscanf(rest, "%lf %lf", &x, &y);

    if (strcmp(word, "press") == 0) {
        gDown = true;
        (void)gQuPanel.press(gUser, x, y);
    } else if (strcmp(word, "drag") == 0) {
        gQuPanel.dragTo(gUser, x, y);
    } else if (strcmp(word, "release") == 0) {
        gDown = false;
        gQuPanel.release(gUser, x, y);
    } else if (strcmp(word, "click") == 0) {
        (void)gQuPanel.press(gUser, x, y);
        gQuPanel.release(gUser, x, y);
    } else if (strcmp(word, "lost") == 0) {         // a release that never came
        gDown = false;
    } else if (strcmp(word, "point") == 0) {
        gQuPanel.pointer(x, y);
    } else if (strcmp(word, "choose") == 0) {
        snprintf(gChoice, sizeof(gChoice), "%s", rest);
    } else if (strcmp(word, "answer") == 0) {
        snprintf(gAnswer, sizeof(gAnswer), "%s", rest);
    } else if (strcmp(word, "type") == 0) {
        for (const char * c = rest; *c != '\0'; c++) {
            (void)gQuPanel.key(gUser, -1, (unsigned int)*c, false);
        }
    } else if (strcmp(word, "keyed") == 0) {
        (void)gQuPanel.key(gUser, (int)x, 0, false);
    } else if (strcmp(word, "size") == 0) {
        [NSApp.windows.firstObject setContentSize:NSMakeSize(x, y)];
    } else if (strcmp(word, "shot") == 0) {
        snprintf(gShot, sizeof(gShot), "%s", rest);
    } else if (strcmp(word, "wait") == 0) {
        gWait = (int)x;
    } else if (strcmp(word, "live") == 0) {         // waits for the mixer, for up to 15 s
        static int tries;

        if ((qu_link_state(qu_link()) != eQuLive) && (++tries < 300)) {
            (void)fseek(gScript, -(long)strlen(line), SEEK_CUR);
        }
    } else if (strcmp(word, "song") == 0) {
        gSong = strcmp(rest, "on") == 0;
    } else if (strcmp(word, "param") == 0) {
        qu_automation_set(&gAutomation, (int)x - 1, y);
    } else if (strcmp(word, "say") == 0) {
        printf("%s\n", rest);
    } else if (strcmp(word, "status") == 0) {
        char status[200];

        qu_app_status(status, sizeof(status));
        printf("%s\n", status);
    }
}

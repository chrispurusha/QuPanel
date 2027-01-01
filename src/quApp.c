/*
 * QuPanel - what every window in this process shares.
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
// Notes: Docs/code-notes/quApp.md - "// notes §k" refers there.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "prefs.h"
#include "quApp.h"
#include "quLog.h"
#include "quPlatform.h"
#include "quRestore.h"
#include "tooltip.h"

#define ADDRESS_PREF     "address"
#define LOCKED_PREF      "locked"
#define TOOLTIPS_PREF    "tooltips"

static tQuLink * gLink;
static int       gShown;
static bool      gHungUp;           // by the button
static char      gSaved[QU_ADDRESS_BYTES];

tQuLink * qu_link(void) {
    return gLink;
}

bool qu_app_start(const char * prefsName) {
    if (gLink != NULL) {
        return true;
    }
    prefs_init(prefsName);
    tooltip_turn(prefs_get_int(TOOLTIPS_PREF, 1) != 0);

    tQuLinkSetup setup = {.relayPort = QU_RELAY_PORT, .locked = prefs_get_int(LOCKED_PREF, 1) != 0};

    snprintf(gSaved, sizeof(gSaved), "%s", prefs_get_string(ADDRESS_PREF, ""));
#if defined (QU_TEST)
    const char * relay = getenv("QUPANEL_RELAY"), * search = getenv("QUPANEL_SEARCH"), * address = getenv("QUPANEL_ADDRESS");

    setup.relayPort       = (relay != NULL) ? atoi(relay) : 0;
    setup.searchPort      = (search != NULL) ? atoi(search) : 1;
    setup.editsAtHomeOnly = true;
    setup.locked          = getenv("QUPANEL_UNLOCKED") == NULL;
    snprintf(gSaved, sizeof(gSaved), "%s", (address != NULL) ? address : "");
#endif
    gLink                 = qu_link_new(&setup);

    if (gLink == NULL) {
        return false;
    }
    qu_link_set_address(gLink, gSaved);
    return true;
}

void qu_app_keep_tooltips(void) {
    prefs_set_int(TOOLTIPS_PREF, tooltip_on() ? 1 : 0);
}

void qu_app_turn_tooltips(void) {
    tooltip_turn(!tooltip_on());
    qu_app_keep_tooltips();
}

void qu_app_end(void) {
    qu_log_stop();
    qu_restore_end();
    qu_link_free(gLink);
    gLink  = NULL;
    gShown = 0;
}

void qu_app_shown(bool shown) {
    gShown += shown ? 1 : -1;
    qu_link_want(gLink, (gShown > 0) && !gHungUp);
}

void qu_app_turn_connection(void) {
    gHungUp = !gHungUp;
    qu_link_want(gLink, (gShown > 0) && !gHungUp);
}

bool qu_app_connected_wanted(void) {
    return !gHungUp;
}

void qu_app_tick(void) {
    static const char *const kStates[] = {"off", "searching", "not found", "calling", "reading", "live", "absent", "in use", "lost"};
    static int               last      = -1;
    char                     address[QU_ADDRESS_BYTES];
    int                      state     = (int)qu_link_state(gLink);

    if (!qu_log_on()) {
        last = -1;
    } else if (state != last) {
        last = state;
        qu_log("connection: %s%s", kStates[state], qu_link_relayed(gLink) ? ", through another window" : "");
    }

    if (qu_link_state(gLink) != eQuLive) {      // only one that answered as a mixer does
        return;
    }
    qu_link_address(gLink, address, sizeof(address));

    if ((address[0] != '\0') && (strcmp(address, gSaved) != 0)) {
        snprintf(gSaved, sizeof(gSaved), "%s", address);
        prefs_set_string(ADDRESS_PREF, address);
    }
}

void qu_app_set_locked(bool locked) {
    qu_link_set_locked(gLink, locked);
    prefs_set_int(LOCKED_PREF, locked ? 1 : 0);
}

// All of the state again, so that the log has it from the start
bool qu_app_log_start(const char * path) {
    char about[160];

    snprintf(about, sizeof(about), "QuPanel %s, %s. Numbers are the protocol's: channel, setting and index in hex, then the value", SYNTHLIB_VERSION_STRING, qu_system());

    if (!qu_log_start(path, about)) {
        return false;
    }
    qu_log("mixer: %s, model %d, firmware %d.%d", qu_model_name(atomic_load(&gModel->model)), atomic_load(&gModel->model), atomic_load(&gModel->major), atomic_load(&gModel->minor));
    qu_link_read_again(gLink);
    return true;
}

void qu_app_status(char * out, size_t length) {
    char address[QU_ADDRESS_BYTES];
    int  model = atomic_load(&gModel->model);

    qu_link_address(gLink, address, sizeof(address));

    switch (qu_link_state(gLink)) {
        case eQuOff:       snprintf(out, length, "Disconnected. The mixer's network connection is free for others");
            break;
        case eQuSearching: snprintf(out, length, "Looking for a Qu mixer on this network...");
            break;
        case eQuNotFound:  snprintf(out, length, "No Qu mixer found on this network. Still looking");
            break;
        case eQuCalling:   snprintf(out, length, "Calling %s...", address);
            break;
        case eQuReading:   snprintf(out, length, "Reading the mixer at %s...", address);
            break;
        case eQuAbsent:    snprintf(out, length, "No answer from %s. Is the mixer on? Trying again", address);
            break;
        case eQuInUse:     snprintf(out, length, "%s is in use by another program or computer. Trying again", address);
            break;
        case eQuLost:      snprintf(out, length, "Lost the mixer at %s. Trying again", address);
            break;

        case eQuLive:
            snprintf(out, length, "%s V%d.%d at %s%s%s", qu_model_name(model), atomic_load(&gModel->major), atomic_load(&gModel->minor), address,
                     qu_link_relayed(gLink) ? ", through another window" : "", (model == QU_MODEL_QU24) ? "" : (qu_model_known(gModel) ? " (untried)" : " (unknown model)"));
            break;
    }
}

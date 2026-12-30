/*
 * QuPanel - the plug-in: the same window, on a track.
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
// Notes: Docs/code-notes/quPlugin.md - "// notes §k" refers there.

#include <stdbool.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "quApp.h"
#include "quAutomation.h"
#include "quDraw.h"
#include "quPlatform.h"
#include "synthlibPlugin.h"
#include "synthlibUpdate.h"

#ifndef QU_VERSION_STRING
#define QU_VERSION_STRING    "0.0.0"
#endif
#ifndef QU_AU_VERSION
#define QU_AU_VERSION        (0)
#endif

static const uint8_t kProcessorUid[16]  = {0x47, 0x6A, 0xE2, 0xFB, 0x46, 0x9E, 0x47, 0x17, 0xA3, 0x38, 0xAC, 0xA3, 0x77, 0xA1, 0x16, 0xDB};
static const uint8_t kControllerUid[16] = {0x39, 0xDA, 0x73, 0xBF, 0x40, 0x0B, 0x43, 0x2A, 0xA1, 0x74, 0x82, 0xE8, 0x1F, 0x08, 0xDC, 0xD4};

#define PUMP_US    (10000)

typedef struct {
    tQuAutomation automation;
    double        rate;
    bool          offline;
    bool          opened;               // its window, once: notes §3
    bool          runs;                 // the thread, and this instance's share of the connection
    _Atomic bool  stop;
    pthread_t     thread;
} tInstance;

// One open window. A host may take it away after the instance it showed: notes §2
typedef struct tPane {
    struct tPane * next;
    void *         inst;
    void *         view;
    void *         ui;
} tPane;

static tPane * gPanes;       // main thread
static int     gUsers;       // windows, and instances still following their song

static tPane * pane_of(const void * ui) {
    tPane * pane = gPanes;

    while ((pane != NULL) && (pane->ui != ui)) {
        pane = pane->next;
    }
    return pane;
}

static void * view_of(void * ui) {
    tPane * pane = pane_of(ui);

    return (pane != NULL) ? pane->view : NULL;
}

static bool resize_view(void * ui, double width, double height) {
    tPane * pane = pane_of(ui);

    return (pane != NULL) && (pane->inst != NULL) && synthlib_plugin_request_resize(pane->inst, width, height);
}

// Main thread. The connection is there while somebody uses it
static bool use(void) {
    synthlib_update_use_native_dialogs();
#if defined (QU_TEST)
    bool ready = qu_app_start("QuPanelTest");
#else
    bool ready = qu_app_start("QuPanel");       // the application's own settings
#endif

    if (ready) {
        gUsers++;
        qu_app_shown(true);
    }
    return ready;
}

static void leave(void) {
    qu_app_shown(false);

    if (--gUsers == 0) {
        qu_app_end();                           // a host may unload this code next: no thread stays behind
    }
}

static void moved(void * user, int control, double along) {
    synthlib_plugin_param_edited(user, (uint32_t)control, along);
}

static void * pump(void * user) {
    tInstance * inst = user;
    char        text[SYNTHLIB_PARAM_TITLE_MAX * 2];
    uint32_t    said = 0;

    while (!atomic_load(&inst->stop)) {
        uint32_t sum = 0;

        qu_automation_pump(&inst->automation, qu_link(), qu_seconds(), moved, inst);

        for (int i = 0; i < QU_CONTROLS; i++) {         // a name given on the mixer is part of the host's too
            qu_automation_name(&inst->automation, i, text, sizeof(text));

            for (const char * c = text; *c != '\0'; c++) {
                sum = (sum * 31u) + (uint8_t)*c;
            }
        }

        if (sum != said) {
            said = sum;
            synthlib_plugin_param_titles_changed(inst);
        }
        usleep(PUMP_US);
    }
    return NULL;
}

static bool has_pane(const tInstance * inst) {
    for (tPane * pane = gPanes; pane != NULL; pane = pane->next) {
        if (pane->inst == inst) {
            return true;
        }
    }

    return false;
}

// notes §3
static void settle(tInstance * inst, bool going) {
    bool wanted = !going && (has_pane(inst) || (inst->opened && (qu_automation_count(&inst->automation) > 0)));

    if (wanted && !inst->runs && use()) {
        atomic_store(&inst->stop, false);
        inst->runs = pthread_create(&inst->thread, NULL, pump, inst) == 0;

        if (!inst->runs) {
            leave();
        }
    } else if (!wanted && inst->runs) {
        atomic_store(&inst->stop, true);
        pthread_join(inst->thread, NULL);
        inst->runs = false;
        leave();
    }
}

static void * plugin_create(const tSynthLibPluginDesc * desc) {
    tInstance * inst = calloc(1, sizeof(*inst));

    (void)desc;

    if (inst != NULL) {
        qu_automation_init(&inst->automation);
        inst->rate = 48000.0;
    }
    return inst;
}

static void plugin_destroy(void * user) {
    for (tPane * pane = gPanes; pane != NULL; pane = pane->next) {
        if (pane->inst == user) {
            pane->inst = NULL;
            qu_window_automates(pane->ui, NULL);
        }
    }

    settle(user, true);
    free(user);
}

static void plugin_prepare(void * user, const tSynthLibSetup * setup) {
    tInstance * inst = user;

    inst->rate    = (setup->sampleRate > 0.0) ? setup->sampleRate : inst->rate;
    inst->offline = setup->offline;
}

static void plugin_set_active(void * user, bool active) {
    if (active) {
        qu_automation_loaded(&((tInstance *)user)->automation);         // hosts send every value again: notes §1
    }
}

// The track goes on as it came
static void plugin_process(void * inst, const float *const * in, uint32_t numIn, float ** out, uint32_t numOut, uint32_t frames, const tSynthLibTransport * transport) {
    tInstance * self = inst;

    qu_automation_block(&self->automation, frames / self->rate, (transport != NULL) && transport->valid && transport->playing, self->offline);

    for (uint32_t c = 0; (out != NULL) && (c < numOut); c++) {
        const float * from = ((in != NULL) && (numIn > 0)) ? in[(c < numIn) ? c : (numIn - 1)] : NULL;

        if (out[c] == NULL) {
            continue;
        }

        if (from == NULL) {
            memset(out[c], 0, frames * sizeof(float));
        } else if (out[c] != from) {
            memmove(out[c], from, frames * sizeof(float));
        }
    }
}

static uint32_t plugin_param_count(const tSynthLibPluginDesc * desc, void * inst) {
    (void)desc;
    (void)inst;
    return QU_CONTROLS;
}

static bool plugin_param_info(const tSynthLibPluginDesc * desc, void * inst, uint32_t index, tSynthLibParamDesc * out) {
    (void)desc;

    if (index >= QU_CONTROLS) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->id          = index;
    out->unit        = eSynthLibUnitGeneric;
    out->plainMax    = 1.0;
    out->midiControl = SYNTHLIB_MIDI_NONE;
    qu_automation_name((inst != NULL) ? &((tInstance *)inst)->automation : NULL, (int)index, out->title, sizeof(out->title));
    snprintf(out->shortTitle, sizeof(out->shortTitle), "%d", (int)index + 1);
    return true;
}

static bool plugin_param_text(const tSynthLibPluginDesc * desc, void * inst, uint32_t id, double normalized, char * out, size_t length) {
    int channel, setting, index;

    (void)desc;

    if ((inst == NULL) || !qu_automation_has(&((tInstance *)inst)->automation, (int)id, &channel, &setting, &index)) {
        return false;
    }
    qu_automation_text(channel, setting, qu_automation_value(channel, setting, normalized), out, length);
    return true;
}

static void plugin_set_param(void * inst, uint32_t id, double normalized) {
    qu_automation_set(&((tInstance *)inst)->automation, (int)id, normalized);
}

static double plugin_get_param(void * inst, uint32_t id) {
    return qu_automation_get(&((tInstance *)inst)->automation, (int)id);
}

static size_t plugin_get_state(void * inst, void * out, size_t length) {
    char   text[QU_STATE_BYTES];
    size_t size = qu_automation_write(&((tInstance *)inst)->automation, text, sizeof(text));

    if ((out != NULL) && (length >= size)) {
        memcpy(out, text, size);
    }
    return size;
}

static void plugin_set_state(void * inst, const void * data, size_t length) {
    qu_automation_read(&((tInstance *)inst)->automation, data, length);
    synthlib_plugin_param_titles_changed(inst);
}

static void * plugin_create_view(const tSynthLibPluginDesc * desc, void * inst, double width, double height) {
    tPane * pane  = calloc(1, sizeof(*pane));
    bool    ready = (pane != NULL) && use();

    (void)desc;

    if (!ready) {
        free(pane);
        return NULL;
    }
    pane->ui   = qu_window_new();
    pane->inst = inst;
    pane->view = (pane->ui != NULL) ? synthlib_panel_view_create(&gQuPanel, pane->ui, width, height) : NULL;

    if (pane->view == NULL) {
        qu_window_free(pane->ui);
        free(pane);
        leave();
        return NULL;
    }
    pane->next = gPanes;
    gPanes     = pane;
    qu_zoom_with(view_of, resize_view);

    if (inst != NULL) {
        qu_window_automates(pane->ui, &((tInstance *)inst)->automation);
        ((tInstance *)inst)->opened = true;
        settle(inst, false);
    }
    return pane->view;
}

static void plugin_destroy_view(void * inst, void * view) {
    (void)inst;

    for (tPane ** at = &gPanes; *at != NULL; at = &(*at)->next) {
        tPane * pane = *at;

        if (pane->view == view) {
            void * shown = pane->inst;

            *at = pane->next;
            qu_window_free(pane->ui);
            free(pane);

            if (shown != NULL) {
                settle(shown, false);
            }
            leave();
            return;
        }
    }
}

static const tSynthLibBus        kInputs[1]  = {{"In", 2, false, true}};
static const tSynthLibBus        kOutputs[1] = {{"Out", 2, false, true}};

static const tSynthLibPluginDesc kDescriptor = {
    .name               = "QuPanel",
    .vendor             = "Chris Purusha",
    .url                = "",
    .email              = "",
    .version            = QU_VERSION_STRING,

    .isInstrument       = false,
    .vst3SubCategory    = "Fx|Tools",
    .inputs             = kInputs,
    .numInputs          =                             1,
    .outputs            = kOutputs,
    .numOutputs         =                             1,

    .wantsTransport     = true,

    .vst3ProcessorUid   = kProcessorUid,
    .vst3ControllerUid  = kControllerUid,
    .auType             = 'aufx',
    .auSubType          = 'QuPn',
    .auManufacturer     = 'CPur',
    .auVersion          = QU_AU_VERSION,
    .auBundleId         = "com.chrispurusha.qupanel.au",

    .editorDefaultWidth = QU_WINDOW_W,
    .editorMinWidth     = QU_WINDOW_W * 0.5,
    .editorMaxWidth     = QU_WINDOW_W * 2.0,
    .editorAspect       = QU_WINDOW_W / QU_WINDOW_H,

    .cb                 = {
        .create      = plugin_create,
        .destroy     = plugin_destroy,
        .prepare     = plugin_prepare,
        .setActive   = plugin_set_active,
        .process     = plugin_process,
        .paramCount  = plugin_param_count,
        .paramInfo   = plugin_param_info,
        .paramText   = plugin_param_text,
        .setParam    = plugin_set_param,
        .getParam    = plugin_get_param,
        .getState    = plugin_get_state,
        .setState    = plugin_set_state,
        .createView  = plugin_create_view,
        .destroyView = plugin_destroy_view,
    }
};

static const tSynthLibPluginSet  kSet = {.variants = &kDescriptor, .count = 1};

static const tSynthLibPluginSet * plugin_variants(void) {
    return &kSet;
}

SYNTHLIB_PLUGIN_REGISTER(plugin_variants, "qupanel")

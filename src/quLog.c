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
// Notes: Docs/code-notes/quLog.md - "// notes §k" refers there.

#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "quFiles.h"
#include "quLog.h"
#include "quModel.h"

#define SIZE_MOST       (20 * 1024 * 1024)
#define METERS_EVERY    (5.0)
#define SHOWN_BYTES     (64)

static pthread_mutex_t gMutex = PTHREAD_MUTEX_INITIALIZER;      // over the rest
static FILE *          gFile;
static double          gStarted, gMetersAt;
static _Atomic bool    gOn;

static double seconds(void) {
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + ((double)t.tv_nsec * 1e-9);
}

bool qu_log_on(void) {
    return atomic_load(&gOn);
}

static void close_file(void) {
    if (gFile != NULL) {
        fclose(gFile);
    }
    gFile = NULL;
    atomic_store(&gOn, false);
}

bool qu_log_start(const char * path, const char * about) {
    pthread_mutex_lock(&gMutex);
    close_file();
    gFile     = qu_file_open(path, "w");
    gStarted  = seconds();
    gMetersAt = 0.0;

    if (gFile != NULL) {
        fprintf(gFile, "%s\n", about);
        atomic_store(&gOn, true);
    }
    bool good = gFile != NULL;

    pthread_mutex_unlock(&gMutex);
    return good;
}

void qu_log_stop(void) {
    qu_log("log ends");
    pthread_mutex_lock(&gMutex);
    close_file();
    pthread_mutex_unlock(&gMutex);
}

void qu_log(const char * format, ...) {
    va_list args;

    if (!qu_log_on()) {
        return;
    }
    va_start(args, format);
    pthread_mutex_lock(&gMutex);

    if (gFile != NULL) {
        fprintf(gFile, "%.3f ", seconds() - gStarted);
        vfprintf(gFile, format, args);
        fputc('\n', gFile);

        if (ftell(gFile) > SIZE_MOST) {
            fprintf(gFile, "log full\n");
            close_file();
        } else {
            fflush(gFile);              // it must be there after a crash
        }
    }
    pthread_mutex_unlock(&gMutex);
    va_end(args);
}

static void log_bytes(const char * way, const tQuEvent * event) {
    char   text[(SHOWN_BYTES * 3) + 1] = "";
    size_t n                           = 0;

    for (size_t i = 0; (i < event->length) && (i < SHOWN_BYTES); i++) {
        n += (size_t)snprintf(text + n, sizeof(text) - n, "%02x ", event->data[i]);
    }

    qu_log("%s not understood, %zu bytes: %s", way, event->length, text);
}

// All of one frame now and then: which meter is which is told from these. notes §2
static void log_meters(const tQuEvent * event) {
    int16_t meters[QU_SYSEX_BYTES / 2];
    int     count = qu_unpack_meters(event->data, event->length, meters, QU_SYSEX_BYTES / 2);
    bool    due;

    pthread_mutex_lock(&gMutex);
    due       = (seconds() - gMetersAt) > METERS_EVERY;
    gMetersAt = due ? seconds() : gMetersAt;
    pthread_mutex_unlock(&gMutex);

    if (!due) {
        return;
    }
    qu_log("in meters, %d values", count);

    for (int from = 0; from < count; from += 10) {
        char   text[160] = "";
        size_t n         = 0;

        for (int i = from; (i < count) && (i < (from + 10)); i++) {
            n += (size_t)snprintf(text + n, sizeof(text) - n, " %.1f", meters[i] / 256.0);
        }

        qu_log("  %d:%s", from, text);
    }
}

void qu_log_event(const char * way, const tQuEvent * event) {
    if (!qu_log_on()) {
        return;
    }

    switch (event->kind) {
        case eQuNrpn:
            qu_log("%s set %02x %02x %02x %d", way, event->channel, event->id, event->index, event->value);
            break;

        case eQuMute:
            qu_log("%s mute %02x %d", way, event->channel, event->value);
            break;

        case eQuName:
        case eQuSetName:
            qu_log("%s name %02x, %zu letters", way, event->channel, strlen(event->text));
            break;

        case eQuSceneRecalled:
            qu_log("%s scene %d", way, event->value);
            break;

        case eQuHello:
            qu_log("%s hello: model %d (%s), firmware %d.%d, MIDI channel %d", way, event->value, qu_model_name(event->value), event->major, event->minor, event->midi + 1);
            break;

        case eQuEndSync:
            qu_log("%s end of state", way);
            break;

        case eQuMeters:
            log_meters(event);
            break;

        case eQuOther:
            log_bytes(way, event);
            break;

        default:
            qu_log("%s message of kind %d", way, event->kind);
            break;
    }
}

static void sent(void * user, const tQuEvent * event) {
    (void)user;
    qu_log_event("out", event);
}

void qu_log_sent(const uint8_t * bytes, size_t length) {
    tQuParser parser;

    if (qu_log_on()) {
        qu_parser_init(&parser);
        qu_parse(&parser, bytes, length, sent, NULL);
    }
}

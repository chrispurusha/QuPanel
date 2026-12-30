/*
 * QuPanel - a mixer in software, for the tests.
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

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "quBlocks.h"
#include "quLaws.h"
#include "quPretend.h"

#define STATE_BYTES    (160000)
#define TICK_MS        (10)
#define EXTRA_BYTES    (4096)

struct tQuPretend {
    tQuModel        model;
    uint8_t *       state;          // as saved, without its last message
    size_t          stateBytes;
    int             listener, caller, port;
    pthread_t       thread;
    _Atomic bool    stop, silent, hangUp;
    _Atomic int     edits, requests, wrong, callers, scene;
    pthread_mutex_t mutex;
    uint8_t         extra[EXTRA_BYTES];
    size_t          extraBytes;
    bool            meters;
    int             ticks;
};

static void nothing(void * user, const tQuEvent * event) {
    qu_model_take(user, event);
}

static void store(void * user, const uint8_t * bytes, size_t length) {
    tQuPretend * mixer = user;

    if ((mixer->stateBytes + length) <= STATE_BYTES) {
        memcpy(mixer->state + mixer->stateBytes, bytes, length);
        mixer->stateBytes += length;
    }
}

static int usual(int id) {
    switch (id) {
        case eQuFader:    return 0x62;

        case eQuLfFreq:   return 0x24;

        case eQuLmFreq:   return 0x40;

        case eQuHmFreq:   return 0x54;

        case eQuHfFreq:   return 0x6C;

        case eQuLrAssign: return 1;

        default:          return (qu_middle(id) >= 0) ? qu_middle(id) : 0;
    }
}

// A model by its name: one nobody has touched, with all that qu_may_edit() lists. notes §4
static bool make_up(tQuPretend * mixer, const char * name) {
    tQuModel * model  = &mixer->model;
    int        number = 1;
    uint8_t    end[QU_MESSAGE_BYTES];

    while ((number < QU_MODELS) && (strcmp(name, qu_model_name(number)) != 0)) {
        number++;
    }

    if (number == QU_MODELS) {
        return false;
    }
    atomic_store(&model->model, (uint8_t)number);
    atomic_store(&model->major, 1);
    atomic_store(&model->minor, 90);

    for (int i = 0; i < qu_channels(model); i++) {
        int channel = qu_channel_at(model, i);

        for (int id = 0; id < QU_IDS; id++) {
            for (int index = 0; index < QU_INDEXES; index++) {
                if ((id != eQuPafl) && qu_may_edit(model, channel, id, index)) {
                    qu_put(model, channel, id, index, usual(id));
                }
            }
        }

        if (qu_kind(channel) == eQuGroup) {
            qu_put(model, channel, eQuGroupMode, 0, 0);
        }
    }

    mixer->state       = malloc(STATE_BYTES);
    qu_model_say(model, store, mixer);
    mixer->stateBytes -= qu_write_end_sync(end, 0);
    return true;
}

static bool load(tQuPretend * mixer, const char * file) {
    if (make_up(mixer, file)) {
        return true;
    }
    FILE *       f = fopen(file, "r");
    unsigned int byte;
    uint8_t      end[QU_MESSAGE_BYTES];
    tQuParser    parser;

    if (f == NULL) {
        return false;
    }
    mixer->state       = malloc(STATE_BYTES);

    while ((mixer->stateBytes < STATE_BYTES) && (fscanf(f, "%2x", &byte) == 1)) {
        mixer->state[mixer->stateBytes++] = (uint8_t)byte;
    }
    fclose(f);
    qu_parser_init(&parser);
    qu_parse(&parser, mixer->state, mixer->stateBytes, nothing, &mixer->model);
    mixer->stateBytes -= qu_write_end_sync(end, 0);
    return true;
}

static void put(tQuPretend * mixer, const uint8_t * bytes, size_t length) {
    size_t done = 0;

    while ((mixer->caller >= 0) && (done < length)) {
        ssize_t n = send(mixer->caller, bytes + done, length - done, 0);

        if (n > 0) {
            done += (size_t)n;
        } else if (!((n < 0) && (errno == EINTR))) {
            return;
        }
    }
}

static void say(void * user, const uint8_t * bytes, size_t length) {
    put(user, bytes, length);
}

// The saved bytes first, then all as it now is, which has the edits since
static void answer(tQuPretend * mixer) {
    atomic_fetch_add(&mixer->requests, 1);

    if (atomic_load(&mixer->edits) == 0) {
        uint8_t end[QU_MESSAGE_BYTES];

        put(mixer, mixer->state, mixer->stateBytes);
        put(mixer, end, qu_write_end_sync(end, 0));
    } else {
        qu_model_say(&mixer->model, say, mixer);
    }
}

static void heard(void * user, const tQuEvent * event) {
    tQuPretend * mixer = user;
    uint8_t      out[QU_MESSAGE_BYTES];
    char         name[QU_NAME_BYTES];

    switch (event->kind) {
        case eQuAskState:
            answer(mixer);
            break;

        case eQuAskMeters:
            mixer->meters = event->value != 0;
            break;

        case eQuAskName:
            qu_name(&mixer->model, event->channel, name);
            put(mixer, out, qu_write_name(out, 0, true, event->channel, name));
            break;

        case eQuNrpn:

            if (!qu_may_edit(&mixer->model, event->channel, event->id, event->index == 7 && !qu_has_index(event->id) ? 0 : event->index) || (event->index != qu_wire_index(event->id, event->index))) {
                atomic_fetch_add(&mixer->wrong, 1);
                printf("pretend mixer: wrong message %02x %02x %02x %02x\n", event->channel, event->id, event->value, event->index);
                break;
            }
            atomic_fetch_add(&mixer->edits, 1);
            qu_model_take(&mixer->model, event);
            break;

        case eQuMute:
        case eQuSetName:

            if (!qu_has_channel(&mixer->model, event->channel)) {
                atomic_fetch_add(&mixer->wrong, 1);
                break;
            }
            atomic_fetch_add(&mixer->edits, 1);
            qu_model_take(&mixer->model, event);
            break;

        case eQuSceneRecalled:
            atomic_fetch_add(&mixer->edits, 1);
            atomic_store(&mixer->scene, event->value);
            qu_put(&mixer->model, eQuIn1, eQuFader, 0, 0x4F);       // what a scene changes
            put(mixer, out, qu_write_scene(out, 0, event->value));
            break;

        default:
            atomic_fetch_add(&mixer->wrong, 1);
            printf("pretend mixer: a message it does not know, kind %d\n", event->kind);
            break;
    }
}

static double swell(int block, int size, int channel, int at, double t) {
    int part = at % 10;

    if (block == BLOCK_UNUSED) {
        return -110.0;
    }

    if (block == BLOCK_MONITOR) {
        return (at < 2) ? (-10.0 + (6.0 * sin(t * 2.0))) : ((at < 16) ? -110.0 : (-30.0 + (20.0 * sin((t * 2.0) + (((at - 16) % 31) * 0.4)))));
    }

    if (size == 18) {
        return -30.0;
    }

    if (part >= 7) {
        return ((part == 8) && (channel < eQuMg1)) ? (-4.0 + (3.0 * sin(t))) : 0.0;
    }
    return -20.0 + (30.0 * sin((t * 1.3) - (channel * 0.35)));
}

// A slow swell, each channel a little behind the last
static void send_meters(tQuPretend * mixer) {
    static uint8_t out[QU_METERS * 3];
    int16_t        meters[QU_METERS];
    double         t = mixer->ticks * TICK_MS / 1000.0;
    int            n = 0;

    for (const tQuBlock * block = kQuBlocks[atomic_load(&mixer->model.model)]; block->count > 0; block++) {
        for (int i = 0; i < (block->count * block->size); i++) {
            meters[n++] = (int16_t)lround(swell(block->first, block->size, block->first + (i / block->size), i % block->size, t) * 256.0);
        }
    }

    put(mixer, out, qu_pack_meters(out, 0, meters, n));
}

static void leave(tQuPretend * mixer) {
    if (mixer->caller >= 0) {
        close(mixer->caller);
        mixer->caller = -1;
        mixer->meters = false;
    }
}

static void * run(void * user) {
    tQuPretend * mixer = user;
    tQuParser    parser;

    while (!atomic_load(&mixer->stop)) {
        struct pollfd fds[2] = {{mixer->listener, POLLIN, 0}, {mixer->caller, POLLIN, 0}};

        (void)poll(fds, 2, TICK_MS);
        mixer->ticks++;

        if (fds[0].revents != 0) {
            int come = accept(mixer->listener, NULL, NULL), on = 1;

            if (mixer->caller >= 0) {               // one at a time
                close(come);
            } else {
                (void)setsockopt(come, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
                mixer->caller = come;
                atomic_fetch_add(&mixer->callers, 1);
                qu_parser_init(&parser);
                put(mixer, (const uint8_t[]){0xFE}, 1);
            }
        } else if ((mixer->caller >= 0) && (fds[1].revents != 0)) {
            uint8_t bytes[4096];
            ssize_t n = recv(mixer->caller, bytes, sizeof(bytes), 0);

            if (n <= 0) {
                leave(mixer);
            } else if (!atomic_load(&mixer->silent)) {
                qu_parse(&parser, bytes, (size_t)n, heard, mixer);
            }
        }

        if (atomic_exchange(&mixer->hangUp, false)) {
            leave(mixer);
        }

        if (atomic_load(&mixer->silent) || (mixer->caller < 0)) {
            continue;
        }
        pthread_mutex_lock(&mixer->mutex);
        put(mixer, mixer->extra, mixer->extraBytes);
        mixer->extraBytes = 0;
        pthread_mutex_unlock(&mixer->mutex);

        if ((mixer->ticks % 30) == 0) {
            put(mixer, (const uint8_t[]){0xFE}, 1);
        }

        if (mixer->meters && ((mixer->ticks % 4) == 0)) {
            send_meters(mixer);
        }
    }
    leave(mixer);
    return NULL;
}

tQuPretend * qu_pretend_new(const char * stateFile, int port) {
    tQuPretend *       mixer  = calloc(1, sizeof(*mixer));
    struct sockaddr_in at     = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port)};
    socklen_t          length = sizeof(at);
    int                on     = 1;

    if (mixer == NULL) {
        return NULL;
    }
    qu_model_clear(&mixer->model);
    atomic_store(&mixer->scene, -1);
    pthread_mutex_init(&mixer->mutex, NULL);
    mixer->caller      = -1;
    mixer->listener    = socket(AF_INET, SOCK_STREAM, 0);
    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    (void)setsockopt(mixer->listener, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));

    if (!load(mixer, stateFile) || (bind(mixer->listener, (struct sockaddr *)&at, sizeof(at)) != 0) || (listen(mixer->listener, 4) != 0)) {
        close(mixer->listener);
        free(mixer->state);
        free(mixer);
        return NULL;
    }
    (void)getsockname(mixer->listener, (struct sockaddr *)&at, &length);
    mixer->port        = ntohs(at.sin_port);
    pthread_create(&mixer->thread, NULL, run, mixer);
    return mixer;
}

void qu_pretend_free(tQuPretend * mixer) {
    atomic_store(&mixer->stop, true);
    pthread_join(mixer->thread, NULL);
    close(mixer->listener);
    pthread_mutex_destroy(&mixer->mutex);
    free(mixer->state);
    free(mixer);
}

int qu_pretend_port(const tQuPretend * mixer) {
    return mixer->port;
}

const tQuModel * qu_pretend_model(const tQuPretend * mixer) {
    return &mixer->model;
}

int qu_pretend_edits(const tQuPretend * mixer) {
    return atomic_load(&((tQuPretend *)mixer)->edits);
}

int qu_pretend_requests(const tQuPretend * mixer) {
    return atomic_load(&((tQuPretend *)mixer)->requests);
}

int qu_pretend_wrong(const tQuPretend * mixer) {
    return atomic_load(&((tQuPretend *)mixer)->wrong);
}

int qu_pretend_callers(const tQuPretend * mixer) {
    return atomic_load(&((tQuPretend *)mixer)->callers);
}

int qu_pretend_scene(const tQuPretend * mixer) {
    return atomic_load(&((tQuPretend *)mixer)->scene);
}

void qu_pretend_send(tQuPretend * mixer, const uint8_t * bytes, size_t length) {
    pthread_mutex_lock(&mixer->mutex);

    if ((mixer->extraBytes + length) <= EXTRA_BYTES) {
        memcpy(mixer->extra + mixer->extraBytes, bytes, length);
        mixer->extraBytes += length;
    }
    pthread_mutex_unlock(&mixer->mutex);
}

void qu_pretend_mute(tQuPretend * mixer, bool silent) {
    atomic_store(&mixer->silent, silent);
}

void qu_pretend_hang_up(tQuPretend * mixer) {
    atomic_store(&mixer->hangUp, true);
}

#if defined (QU_PRETEND_MAIN)

// quPretend <state.hex, or a model as Qu-32> <port>: for the window's own tests. A line of what it holds after each change
int main(int argc, char ** argv) {
    tQuPretend * mixer = (argc > 2) ? qu_pretend_new(argv[1], atoi(argv[2])) : NULL;
    int          shown = -1;

    if (mixer == NULL) {
        fprintf(stderr, "usage: quPretend <state.hex, or a model as Qu-32> <port>\n");
        return 2;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("listening on 127.0.0.1:%d\n", qu_pretend_port(mixer));

    while (true) {
        usleep(100000);
        int edits = qu_pretend_edits(mixer);

        if (edits != shown) {
            shown = edits;
            printf("edits %d wrong %d scene %d | ch1 fader %d mute %d pan %d phantom %d lf %d@%d comp %d dca %d | lr %d | ch1 to mix1 %d\n", edits, qu_pretend_wrong(mixer), qu_pretend_scene(mixer),
                   qu_value(&mixer->model, 0x20, eQuFader, 0), qu_muted(&mixer->model, 0x20), qu_value(&mixer->model, 0x20, eQuPan, 7), qu_value(&mixer->model, 0x20, eQuPhantom, 0),
                   qu_value(&mixer->model, 0x20, eQuLfGain, 0), qu_value(&mixer->model, 0x20, eQuLfFreq, 0), qu_value(&mixer->model, 0x20, eQuCompType, 0),
                   qu_value(&mixer->model, 0x20, eQuDcaGroups, 0), qu_value(&mixer->model, 0x67, eQuFader, 0), qu_value(&mixer->model, 0x20, eQuSend, 0));
        }
    }
}

#endif

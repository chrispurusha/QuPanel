/*
 * QuPanel - the one connection to the mixer.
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
// Notes: Docs/code-notes/quLink.md - "// notes §k" refers there.

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "quFind.h"
#include "quLaws.h"
#include "quLink.h"
#include "quLog.h"

#define QUEUE_MAX        (1024)
#define HELD_MAX         (128)
#define GUESTS_MAX       (8)
#define SAY_EVERY        (0.3)      // active sensing
#define CALL_WAIT        (2.0)
#define GOODBYE          (1.0)
#define RELAY_WAIT       (0.4)
#define FIRST_WAIT       (4.0)      // for the first word of the state
#define READ_WAIT        (10.0)     // for all of it
#define SILENCE          (5.0)
#define AGAIN_AFTER      (2.0)
#define HELD_FOR         (0.4)      // notes §4
#define SEND_EVERY       (0.01)
#define SEND_AT_ONCE     (8)
#define SEARCH_AFTER     (3)        // calls nobody answered
#define SCENE_SETTLES    (1.0)
#define SCENE_READS      (4.0)      // settled, and read again
#define GUEST_BUFFER     (2 * 1024 * 1024)
#define MUTE_ID          (0x80)     // in the queue and the held: beside the NRPN's numbers
#define NAME_ID          (0x81)
#define SCENE_ID         (0x82)
#define FROM_HERE        (-1)
#define FROM_MANY        (-2)

typedef struct {
    uint8_t channel, id, index, value;      // value: a group's number and state, a scene; the rest is read as it goes
    int     from;                           // a guest, FROM_HERE or FROM_MANY
} tWaiting;

typedef struct {
    uint8_t channel, id, index;
    bool    heard;
    uint8_t value;
    double  until;
} tHeld;

typedef struct {
    uint8_t * bytes;
    size_t    length, room;
} tBuffer;

typedef struct {
    int       socket;
    tQuParser parser;
    tBuffer   out;
    bool      meters;
    double    said, heard;
} tGuest;

struct tQuLink {
    tQuModel         model;
    tQuLinkSetup     setup;
    pthread_t        thread;
    int              wake[2];

    _Atomic int      state;
    _Atomic bool     relayed, locked, wanted, stop, moved, again, search;
    _Atomic int      guestCount;
    _Atomic uint32_t reads;
    _Atomic double   readsUntil;            // notes §7

    pthread_mutex_t  mutex;                 // for these
    char             address[QU_ADDRESS_BYTES];
    tWaiting         queue[QUEUE_MAX];
    int              queued;
    tHeld            held[HELD_MAX];
    int              heldCount;

    // the thread's own
    char             called[QU_ADDRESS_BYTES];
    int              socket, listener;
    tQuParser        parser;
    tBuffer          out;
    tGuest           guests[GUESTS_MAX];
    double           said, heard, sent, began, asked, readAt;
    bool             hello, ended, isRelay, first;
    int              unanswered;
};

static double now(void) {
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + ((double)t.tv_nsec * 1e-9);
}

static void wake(tQuLink * link) {
    (void)!write(link->wake[1], "", 1);
}

// ---- Bytes on their way out ----------------------------------------------------------------------------------------

static bool add(tBuffer * buffer, const uint8_t * bytes, size_t length, size_t most) {
    if ((buffer->length + length) > most) {
        return false;
    }

    if ((buffer->length + length) > buffer->room) {
        size_t    room  = (buffer->length + length) * 2;
        uint8_t * grown = realloc(buffer->bytes, room);

        if (grown == NULL) {
            return false;
        }
        buffer->bytes = grown;
        buffer->room  = room;
    }
    memcpy(buffer->bytes + buffer->length, bytes, length);
    buffer->length += length;
    return true;
}

// false: the other end has gone
static bool drain(int socket, tBuffer * buffer) {
    size_t done = 0;

    while (done < buffer->length) {
        ssize_t n = send(socket, buffer->bytes + done, buffer->length - done, 0);

        if (n > 0) {
            done += (size_t)n;
        } else if ((n < 0) && (errno == EINTR)) {
            continue;
        } else if ((n < 0) && ((errno == EAGAIN) || (errno == EWOULDBLOCK))) {
            break;
        } else {
            return false;
        }
    }
    memmove(buffer->bytes, buffer->bytes + done, buffer->length - done);
    buffer->length -= done;
    return true;
}

static void say(tQuLink * link, const uint8_t * bytes, size_t length) {
    (void)add(&link->out, bytes, length, GUEST_BUFFER);
}

// ---- Guests: other copies of this program, notes §1 ----------------------------------------------------------------

static void guest_leaves(tQuLink * link, int g) {
    tGuest * guest = &link->guests[g];

    if (guest->socket >= 0) {
        close(guest->socket);
        guest->socket = -1;
        free(guest->out.bytes);
        guest->out    = (tBuffer){
            0
        };
        atomic_fetch_sub(&link->guestCount, 1);
    }
}

static void tell_guest(tQuLink * link, int g, const uint8_t * bytes, size_t length) {
    if ((link->guests[g].socket >= 0) && !add(&link->guests[g].out, bytes, length, GUEST_BUFFER)) {
        guest_leaves(link, g);          // it has stopped reading
    }
}

static void tell_guests(tQuLink * link, int except, const uint8_t * bytes, size_t length) {
    for (int g = 0; g < GUESTS_MAX; g++) {
        if (g != except) {
            tell_guest(link, g, bytes, length);
        }
    }
}

static void stop_listening(tQuLink * link) {
    for (int g = 0; g < GUESTS_MAX; g++) {
        guest_leaves(link, g);
    }

    if (link->listener >= 0) {
        close(link->listener);
        link->listener = -1;
    }
}

static void set_up(int socket) {
    int on = 1;

    (void)fcntl(socket, F_SETFL, fcntl(socket, F_GETFL, 0) | O_NONBLOCK);
    (void)fcntl(socket, F_SETFD, FD_CLOEXEC);
    (void)setsockopt(socket, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
    (void)setsockopt(socket, IPPROTO_TCP, TCP_NODELAY, &on, sizeof(on));
}

static struct sockaddr_in home_port(int port) {
    struct sockaddr_in to = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port)};

    to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);        // never the network: the port asks for no password
    return to;
}

static void start_listening(tQuLink * link) {
    struct sockaddr_in at = home_port(link->setup.relayPort);
    int                on = 1;

    if ((link->setup.relayPort == 0) || link->isRelay || (link->listener >= 0)) {
        return;
    }
    link->listener = socket(AF_INET, SOCK_STREAM, 0);

    if (link->listener < 0) {
        return;
    }
    (void)setsockopt(link->listener, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    set_up(link->listener);

    if ((bind(link->listener, (struct sockaddr *)&at, sizeof(at)) != 0) || (listen(link->listener, GUESTS_MAX) != 0)) {
        close(link->listener);
        link->listener = -1;
    }
}

static void guest_comes(tQuLink * link) {
    uint8_t hello[96];
    int     come = accept(link->listener, NULL, NULL);

    if (come < 0) {
        return;
    }

    for (int g = 0; g < GUESTS_MAX; g++) {
        tGuest * guest = &link->guests[g];

        if (guest->socket < 0) {
            set_up(come);
            qu_parser_init(&guest->parser);
            guest->socket = come;
            guest->meters = false;
            guest->said   = guest->heard = now();
            atomic_fetch_add(&link->guestCount, 1);
            tell_guest(link, g, hello, qu_write_relay(hello, atomic_load(&link->locked), link->called));
            return;
        }
    }

    close(come);
}

// ---- Edits ---------------------------------------------------------------------------------------------------------

static bool is_home(const char * address) {
    return (strncmp(address, "127.", 4) == 0) || (strncmp(address, "localhost", 9) == 0);
}

bool qu_link_can_edit(const tQuLink * link) {
    tQuLink * inside = (tQuLink *)link;
    bool      can    = (atomic_load(&inside->state) == eQuLive) && !atomic_load(&inside->locked);

    if (can && link->setup.editsAtHomeOnly) {
        pthread_mutex_lock(&inside->mutex);
        can = is_home(inside->address);
        pthread_mutex_unlock(&inside->mutex);
    }
    return can;
}

static void hold(tQuLink * link, uint8_t channel, uint8_t id, uint8_t index) {
    double until = now() + HELD_FOR;

    for (int i = 0; i < link->heldCount; i++) {
        tHeld * held = &link->held[i];

        if ((held->channel == channel) && (held->id == id) && (held->index == index)) {
            held->until = until;
            held->heard = false;            // what came before this edit is older than it
            return;
        }
    }

    if (link->heldCount < HELD_MAX) {
        link->held[link->heldCount++] = (tHeld){
            channel, id, index, false, 0, until
        };
    }
}

// The mutex is held. A value already waiting goes out once, as it then is
static bool queue_edit(tQuLink * link, tWaiting edit, bool whole) {
    for (int i = 0; whole && (i < link->queued); i++) {
        tWaiting * waiting = &link->queue[i];

        if ((waiting->channel == edit.channel) && (waiting->id == edit.id) && (waiting->index == edit.index)) {
            waiting->from = (waiting->from == edit.from) ? edit.from : FROM_MANY;
            return true;
        }
    }

    if (link->queued >= QUEUE_MAX) {
        return false;
    }
    link->queue[link->queued++] = edit;
    return true;
}

static bool take_edit(tQuLink * link, const tQuEvent * event, int from) {
    tWaiting edit = {.channel = event->channel, .from = from};
    bool     whole = true, may = qu_has_channel(&link->model, event->channel);

    switch (event->kind) {
        case eQuNrpn:
            edit.id    = event->id;
            edit.index = qu_has_index(event->id) ? event->index : 0;
            may        = qu_may_edit(&link->model, event->channel, event->id, edit.index) && (qu_is_groups(event->id) || (event->value <= qu_top(event->channel, event->id)));

            if (qu_is_groups(event->id)) {          // each group is a message of its own
                edit.value = event->value & 0x43;
                edit.index = event->value & 0x03;
                whole      = false;
            }
            break;

        case eQuMute:
            edit.id    = MUTE_ID;
            break;

        case eQuSetName:
            edit.id    = NAME_ID;
            break;

        case eQuSceneRecalled:
            edit.id    = SCENE_ID;
            edit.value = event->value;
            may        = event->value < QU_SCENES;
            whole      = false;
            break;

        default:
            return false;
    }

    if (!may) {
        qu_log("refused: this model has no %02x %02x %02x %d", event->channel, event->id, event->index, event->value);
    }

    if (!may || !qu_link_can_edit(link)) {
        return false;
    }
    pthread_mutex_lock(&link->mutex);
    bool taken = queue_edit(link, edit, whole);

    if (taken) {
        hold(link, edit.channel, edit.id, edit.index);

        if (event->kind != eQuSceneRecalled) {
            qu_model_take(&link->model, event);
        }
    }
    pthread_mutex_unlock(&link->mutex);
    return taken;
}

static bool edit_here(tQuLink * link, const tQuEvent * event) {
    bool taken = take_edit(link, event, FROM_HERE);

    if (taken) {
        wake(link);
    }
    return taken;
}

bool qu_edit(tQuLink * link, int channel, int id, int index, int value) {
    int known = qu_value(&link->model, channel, id, index);

    if ((channel < 0) || (channel >= QU_CHANNELS) || (id < 0) || (id >= QU_IDS) || (value < 0) || qu_is_groups((uint8_t)id) || (value > qu_top(channel, id))) {
        return false;
    }

    if ((known == value) && qu_link_can_edit(link)) {
        return true;
    }
    return edit_here(link, &(tQuEvent){.kind = eQuNrpn, .channel = (uint8_t)channel, .id = (uint8_t)id, .index = (uint8_t)index, .value = (uint8_t)value});
}

bool qu_edit_mute(tQuLink * link, int channel, bool muted) {
    return edit_here(link, &(tQuEvent){.kind = eQuMute, .channel = (uint8_t)channel, .value = muted ? 1 : 0});
}

bool qu_edit_group(tQuLink * link, int channel, int id, int group, bool in) {
    if (!qu_is_groups((uint8_t)id) || (group < 0) || (group > 3)) {
        return false;
    }
    return edit_here(link, &(tQuEvent){.kind = eQuNrpn, .channel = (uint8_t)channel, .id = (uint8_t)id, .value = (uint8_t)(group | (in ? 0x40 : 0))});
}

bool qu_edit_name(tQuLink * link, int channel, const char * name) {
    tQuEvent event = {.kind = eQuSetName, .channel = (uint8_t)channel};

    for (int i = 0; (i < QU_NAME_WRITTEN) && (name[i] != '\0'); i++) {
        event.text[i] = ((name[i] >= 0x20) && (name[i] < 0x7F)) ? name[i] : '?';
    }

    return edit_here(link, &event);
}

bool qu_recall_scene(tQuLink * link, int scene) {
    return (scene >= 0) && (scene < QU_SCENES) && edit_here(link, &(tQuEvent){.kind = eQuSceneRecalled, .value = (uint8_t)scene});
}

static size_t write_edit(tQuLink * link, const tWaiting * edit, uint8_t * out, bool toGuest) {
    uint8_t midi = atomic_load(&link->model.midi);
    char    name[QU_NAME_BYTES];

    switch (edit->id) {
        case MUTE_ID:
            return qu_write_mute(out, midi, edit->channel, qu_muted(&link->model, edit->channel));

        case NAME_ID:
            qu_name(&link->model, edit->channel, name);
            return qu_write_name(out, midi, toGuest, edit->channel, name);

        case SCENE_ID:
            return qu_write_scene(out, midi, edit->value);

        default:

            if (qu_is_groups(edit->id)) {
                return qu_write_nrpn(out, midi, edit->channel, edit->id, qu_wire_index(edit->id, 0), edit->value);
            }
            return qu_write_nrpn(out, midi, edit->channel, edit->id, qu_wire_index(edit->id, edit->index), (uint8_t)qu_value(&link->model, edit->channel, edit->id, edit->index));
    }
}

static void send_edits(tQuLink * link, double at) {
    tWaiting edits[SEND_AT_ONCE];
    uint8_t  out[QU_MESSAGE_BYTES];
    int      count = 0;

    if (((at - link->sent) < SEND_EVERY) || (link->out.length > 0)) {
        return;
    }
    pthread_mutex_lock(&link->mutex);
    count         = (link->queued < SEND_AT_ONCE) ? link->queued : SEND_AT_ONCE;

    if (atomic_load(&link->locked)) {       // locked since
        count        = 0;
        link->queued = 0;
    }
    memcpy(edits, link->queue, (size_t)count * sizeof(edits[0]));
    link->queued -= count;
    memmove(link->queue, link->queue + count, (size_t)link->queued * sizeof(edits[0]));
    pthread_mutex_unlock(&link->mutex);

    for (int i = 0; i < count; i++) {
        size_t length = write_edit(link, &edits[i], out, false);

        say(link, out, length);
        qu_log_sent(out, length);

        if (edits[i].id == SCENE_ID) {
            atomic_store(&link->readsUntil, at + SCENE_READS);
            link->readAt = at + SCENE_SETTLES;
        } else {
            tell_guests(link, edits[i].from, out, write_edit(link, &edits[i], out, true));
        }
    }

    if (count > 0) {
        link->sent = at;
    }
}

uint32_t qu_link_reads(const tQuLink * link) {
    return atomic_load(&((tQuLink *)link)->reads);
}

bool qu_link_reading(const tQuLink * link) {
    return now() < atomic_load(&((tQuLink *)link)->readsUntil);
}

int qu_link_waiting(tQuLink * link) {
    pthread_mutex_lock(&link->mutex);
    int waiting = link->queued;

    pthread_mutex_unlock(&link->mutex);
    return waiting;
}

bool qu_link_locked(const tQuLink * link) {
    return atomic_load(&((tQuLink *)link)->locked);
}

void qu_link_set_locked(tQuLink * link, bool locked) {
    if (atomic_exchange(&link->locked, locked) != locked) {
        atomic_store(&link->moved, true);       // the others hear of it: notes §3
        wake(link);
    }
}

// ---- What is heard -------------------------------------------------------------------------------------------------

static bool is_held(tQuLink * link, uint8_t channel, uint8_t id, uint8_t index, uint8_t value) {
    double at = now();

    for (int i = 0; i < link->heldCount; i++) {
        tHeld * held = &link->held[i];

        if ((held->channel == channel) && (held->id == id) && (held->index == index) && (at < held->until)) {
            held->heard = true;
            held->value = value;
            return true;
        }
    }

    return false;
}

static void let_go(tQuLink * link, double at) {
    pthread_mutex_lock(&link->mutex);

    for (int i = 0; i < link->heldCount; i++) {
        tHeld held = link->held[i];

        if (at < held.until) {
            continue;
        }

        if (held.heard) {
            tQuEvent event = {.kind = (held.id == MUTE_ID) ? eQuMute : eQuNrpn, .channel = held.channel, .id = held.id, .index = held.index, .value = held.value};

            qu_model_take(&link->model, &event);
        }
        link->held[i--] = link->held[--link->heldCount];
    }

    pthread_mutex_unlock(&link->mutex);
}

static void take_value(tQuLink * link, const tQuEvent * event) {
    uint8_t id    = (event->kind == eQuMute) ? MUTE_ID : event->id;
    uint8_t index = qu_has_index(event->id) ? event->index : 0;

    if ((event->kind == eQuNrpn) && qu_is_groups(event->id)) {
        index = event->value & 0x03;
    }
    pthread_mutex_lock(&link->mutex);

    if (!is_held(link, event->channel, id, (event->kind == eQuMute) ? 0 : index, event->value)) {
        qu_model_take(&link->model, event);
    }
    pthread_mutex_unlock(&link->mutex);
}

static void mixer_said(void * user, const tQuEvent * event) {
    tQuLink * link = user;
    uint8_t   out[QU_MESSAGE_BYTES];
    uint8_t   midi = atomic_load(&link->model.midi);

    qu_log_event("in", event);

    switch (event->kind) {
        case eQuNrpn:
            take_value(link, event);
            tell_guests(link, -1, out, qu_write_nrpn(out, midi, event->channel, event->id, event->index, event->value));
            break;

        case eQuMute:
            take_value(link, event);
            tell_guests(link, -1, out, qu_write_mute(out, midi, event->channel, event->value != 0));
            break;

        case eQuName:
            qu_model_take(&link->model, event);
            tell_guests(link, -1, out, qu_write_name(out, midi, true, event->channel, event->text));
            break;

        case eQuSceneRecalled:
            atomic_store(&link->readsUntil, now() + SCENE_READS);
            qu_model_take(&link->model, event);
            tell_guests(link, -1, out, qu_write_scene(out, midi, event->value));

            if (!link->isRelay && link->ended) {
                link->readAt = now() + SCENE_SETTLES;       // notes §5
            }
            break;

        case eQuMeters:
            qu_model_take(&link->model, event);
            break;

        case eQuHello:

            if (link->first) {                  // another mixer, or another day
                qu_model_clear(&link->model);
                link->first = false;
            }
            qu_model_take(&link->model, event);
            link->hello = true;
            break;

        case eQuEndSync:

            if (link->hello) {
                link->ended = true;
                atomic_fetch_add(&link->reads, 1);
                atomic_store(&link->readsUntil, 0.0);
            }
            break;

        case eQuLock:

            if (link->isRelay) {
                atomic_store(&link->locked, event->value != 0);
            }
            break;

        default:
            break;
    }
}

typedef struct {
    tQuLink * link;
    int       guest;
} tSpeaker;

static void say_to_guest(void * user, const uint8_t * bytes, size_t length) {
    tSpeaker * to = user;

    tell_guest(to->link, to->guest, bytes, length);
}

// What was refused is put back in the guest's own picture
static void refuse_guest(tQuLink * link, int g, const tQuEvent * event) {
    uint8_t  out[QU_MESSAGE_BYTES];
    tWaiting edit = {.channel = event->channel, .id = event->id, .index = event->index};

    if (event->kind == eQuMute) {
        edit.id = MUTE_ID;
    } else if (event->kind == eQuSetName) {
        edit.id = NAME_ID;
    } else if ((event->kind != eQuNrpn) || (qu_value(&link->model, event->channel, event->id, event->index) < 0)) {
        return;
    } else if (qu_is_groups(event->id)) {
        int group = event->value & 0x03;

        edit.value = (uint8_t)(group | ((((qu_value(&link->model, event->channel, event->id, 0) >> group) & 1) != 0) ? 0x40 : 0));
    }
    tell_guest(link, g, out, write_edit(link, &edit, out, true));
}

static void guest_said(void * user, const tQuEvent * event) {
    tSpeaker * from = user;
    tQuLink *  link = from->link;
    uint8_t    out[QU_MESSAGE_BYTES];

    switch (event->kind) {
        case eQuAskState:
            qu_model_say(&link->model, say_to_guest, from);
            break;

        case eQuAskMeters:
            link->guests[from->guest].meters = event->value != 0;
            break;

        case eQuAskName:
        {
            char name[QU_NAME_BYTES];

            qu_name(&link->model, event->channel, name);
            tell_guest(link, from->guest, out, qu_write_name(out, atomic_load(&link->model.midi), true, event->channel, name));
            break;
        }

        case eQuLock:
            qu_link_set_locked(link, event->value != 0);
            break;

        case eQuNrpn:
        case eQuMute:
        case eQuSetName:
        case eQuSceneRecalled:

            if (!take_edit(link, event, from->guest)) {
                refuse_guest(link, from->guest, event);
            }
            break;

        default:
            break;
    }
}

// The guests that asked for meters have them as the mixer sent them
static void pass_meters(tQuLink * link) {
    int16_t meters[QU_METERS];
    uint8_t out[QU_METERS * 3];
    size_t  length = 0;

    for (int g = 0; g < GUESTS_MAX; g++) {
        if ((link->guests[g].socket < 0) || !link->guests[g].meters || (link->guests[g].out.length > 0)) {
            continue;                           // behind already: it can miss one
        }

        if (length == 0) {
            for (int i = 0; i < qu_meters_sent(&link->model); i++) {
                meters[i] = atomic_load_explicit(&link->model.meter[i], memory_order_relaxed);
            }

            length = qu_pack_meters(out, atomic_load(&link->model.midi), meters, qu_meters_sent(&link->model));
        }
        tell_guest(link, g, out, length);
    }
}

// ---- Calling -------------------------------------------------------------------------------------------------------

static bool interrupted(tQuLink * link) {
    return atomic_load(&link->stop) || !atomic_load(&link->wanted);
}

static void clear_wakes(tQuLink * link) {
    char bytes[64];

    while (read(link->wake[0], bytes, sizeof(bytes)) > 0) {
    }
}

// Waits for the socket, or for something to do. poll()'s answer for the socket
static int wait_for(tQuLink * link, int socket, short events, double seconds) {
    double until = now() + seconds;

    while (!interrupted(link)) {
        struct pollfd fds[2] = {{link->wake[0], POLLIN, 0}, {socket, events, 0}};
        double        left   = until - now();

        if (left <= 0.0) {
            return 0;
        }

        if (poll(fds, (socket >= 0) ? 2 : 1, (int)(left * 1000.0) + 1) < 0) {
            continue;
        }

        if (fds[0].revents != 0) {
            clear_wakes(link);

            if (socket < 0) {
                return 0;
            }
        }

        if (fds[1].revents != 0) {
            return fds[1].revents;
        }
    }
    return 0;
}

static int call(tQuLink * link, const struct sockaddr * to, socklen_t length, double seconds, bool * answered) {
    int       s     = socket(to->sa_family, SOCK_STREAM, 0);
    int       error = 0;
    socklen_t bytes = sizeof(error);

    *answered = false;

    if (s < 0) {
        return -1;
    }
    set_up(s);

    if (connect(s, to, length) != 0) {
        if (errno != EINPROGRESS) {
            error = errno;
        } else if (wait_for(link, s, POLLOUT, seconds) == 0) {
            error = ETIMEDOUT;
        } else {
            (void)getsockopt(s, SOL_SOCKET, SO_ERROR, &error, &bytes);
        }
    }

    if (error != 0) {
        *answered = (error == ECONNREFUSED) || (error == ECONNRESET);
        close(s);
        return -1;
    }
    *answered = true;
    return s;
}

typedef struct {
    bool heard, right;
    bool locked;
    char address[QU_ADDRESS_BYTES];
} tRelayHello;

static void relay_said(void * user, const tQuEvent * event) {
    tRelayHello * hello = user;

    if (event->kind == eQuRelay) {
        hello->heard  = true;
        hello->locked = event->value != 0;
        snprintf(hello->address, sizeof(hello->address), "%s", event->text);
    }
}

// Another copy may have the mixer already
static bool call_relay(tQuLink * link) {
    struct sockaddr_in to    = home_port(link->setup.relayPort);
    tRelayHello        hello = {0};
    uint8_t            bytes[128];
    double             until = now() + RELAY_WAIT;
    bool               answered;
    int                s;

    if (link->setup.relayPort == 0) {
        return false;
    }
    s = call(link, (struct sockaddr *)&to, sizeof(to), RELAY_WAIT, &answered);

    if (s < 0) {
        return false;
    }
    qu_parser_init(&link->parser);

    while (!hello.heard && (now() < until) && !interrupted(link)) {
        if (wait_for(link, s, POLLIN, until - now()) == 0) {
            break;
        }
        ssize_t n = recv(s, bytes, sizeof(bytes), 0);

        if (n <= 0) {
            break;
        }
        qu_parse(&link->parser, bytes, (size_t)n, relay_said, &hello);
    }

    if (!hello.heard || (hello.address[0] == '\0') || ((link->called[0] != '\0') && (strcmp(hello.address, link->called) != 0))) {
        close(s);
        return false;
    }

    if (link->called[0] == '\0') {              // it knows where the mixer is
        pthread_mutex_lock(&link->mutex);

        if (link->address[0] == '\0') {
            snprintf(link->address, sizeof(link->address), "%s", hello.address);
        }
        pthread_mutex_unlock(&link->mutex);
        snprintf(link->called, sizeof(link->called), "%s", hello.address);
    }
    atomic_store(&link->locked, hello.locked);
    link->socket  = s;
    link->isRelay = true;
    return true;
}

static void call_mixer(tQuLink * link) {
    char              host[QU_ADDRESS_BYTES], port[16];
    struct addrinfo   like  = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    struct addrinfo * found = NULL;
    bool              answered;
    char *            colon;

    snprintf(host, sizeof(host), "%s", link->called);
    snprintf(port, sizeof(port), "%d", QU_PORT);
    colon         = strchr(host, ':');

    if (colon != NULL) {
        *colon = '\0';
        snprintf(port, sizeof(port), "%s", colon + 1);
    }

    if ((getaddrinfo(host, port, &like, &found) != 0) || (found == NULL)) {
        atomic_store(&link->state, eQuAbsent);
        return;
    }
    link->isRelay = false;
    link->socket  = call(link, found->ai_addr, found->ai_addrlen, CALL_WAIT, &answered);
    freeaddrinfo(found);

    if (link->socket < 0) {
        atomic_store(&link->state, answered ? eQuInUse : eQuAbsent);
        return;
    }
    qu_parser_init(&link->parser);
}

// ---- Connected -----------------------------------------------------------------------------------------------------

static void ask_state(tQuLink * link) {
    uint8_t out[QU_MESSAGE_BYTES];

    link->hello = false;
    link->asked = now();
    atomic_store(&link->readsUntil, link->asked + READ_WAIT);
    say(link, out, qu_write_ask_state(out));
}

static bool hear_mixer(tQuLink * link) {
    uint8_t  bytes[16384];
    uint32_t frames = atomic_load(&link->model.meters);
    ssize_t  n      = recv(link->socket, bytes, sizeof(bytes), 0);

    if (n <= 0) {
        return (n < 0) && ((errno == EAGAIN) || (errno == EINTR));
    }
    link->heard = now();
    qu_parse(&link->parser, bytes, (size_t)n, mixer_said, link);

    if (atomic_load(&link->model.meters) != frames) {
        pass_meters(link);
    }
    return true;
}

static void hear_guest(tQuLink * link, int g) {
    uint8_t  bytes[4096];
    tSpeaker from = {link, g};
    ssize_t  n    = recv(link->guests[g].socket, bytes, sizeof(bytes), 0);

    if ((n == 0) || ((n < 0) && (errno != EAGAIN) && (errno != EINTR))) {
        guest_leaves(link, g);
        return;
    }

    if (n > 0) {
        link->guests[g].heard = now();
        qu_parse(&link->guests[g].parser, bytes, (size_t)n, guest_said, &from);
    }
}

static void tend_guests(tQuLink * link, double at) {
    for (int g = 0; g < GUESTS_MAX; g++) {
        tGuest * guest = &link->guests[g];

        if (guest->socket < 0) {
            continue;
        }

        if ((at - guest->said) > SAY_EVERY) {
            tell_guest(link, g, (const uint8_t[]){0xFE}, 1);
            guest->said = at;
        }

        if ((guest->socket >= 0) && (!drain(guest->socket, &guest->out) || ((at - guest->heard) > SILENCE))) {
            guest_leaves(link, g);
        }
    }
}

static void now_live(tQuLink * link) {
    uint8_t out[QU_MESSAGE_BYTES];

    if (atomic_load(&link->state) != eQuLive) {
        say(link, out, qu_write_ask_meters(out, true));
        atomic_store(&link->relayed, link->isRelay);
        atomic_store(&link->state, eQuLive);
        start_listening(link);
    }
}

// What the clock asks for. false: give up on this connection
static bool tend(tQuLink * link, double at) {
    uint8_t out[QU_MESSAGE_BYTES];
    bool    live = atomic_load(&link->state) == eQuLive;

    if ((at - link->said) > SAY_EVERY) {
        say(link, (const uint8_t[]){0xFE}, 1);
        link->said = at;
    }

    if ((link->asked == 0.0) && ((link->heard > link->began) || ((at - link->began) > SAY_EVERY))) {
        ask_state(link);
    }

    if (atomic_exchange(&link->again, false) || ((link->readAt > 0.0) && (at > link->readAt))) {
        link->readAt = 0.0;

        if (live) {
            ask_state(link);
        }
    }

    if (atomic_exchange(&link->moved, false)) {
        size_t length = qu_write_lock(out, atomic_load(&link->locked));

        if (link->isRelay) {
            say(link, out, length);
        }
        tell_guests(link, -1, out, length);
    }

    if (!live && link->ended) {
        now_live(link);
    } else if (!live && (((at - link->began) > READ_WAIT) || (!link->hello && ((at - link->began) > FIRST_WAIT)))) {
        return false;
    }
    let_go(link, at);

    if (live) {
        send_edits(link, at);
    }
    tend_guests(link, at);
    return drain(link->socket, &link->out) && ((at - fmax(link->heard, link->began)) < SILENCE);
}

static void stay_connected(tQuLink * link) {
    struct pollfd fds[GUESTS_MAX + 3];
    int           who[GUESTS_MAX + 3];
    bool          moved;

    while (!interrupted(link)) {
        int  count   = 0;

        pthread_mutex_lock(&link->mutex);
        moved        = strcmp(link->address, link->called) != 0;
        bool waiting = link->queued > 0;
        pthread_mutex_unlock(&link->mutex);

        if (moved || atomic_load(&link->search)) {
            return;
        }
        fds[count++] = (struct pollfd){
            link->wake[0], POLLIN, 0
        };
        fds[count++] = (struct pollfd){
            link->socket, (short)(POLLIN | ((link->out.length > 0) ? POLLOUT : 0)), 0
        };

        if (link->listener >= 0) {
            who[count]   = -1;
            fds[count++] = (struct pollfd){
                link->listener, POLLIN, 0
            };
        }

        for (int g = 0; g < GUESTS_MAX; g++) {
            if (link->guests[g].socket >= 0) {
                who[count]   = g;
                fds[count++] = (struct pollfd){
                    link->guests[g].socket, (short)(POLLIN | ((link->guests[g].out.length > 0) ? POLLOUT : 0)), 0
                };
            }
        }

        if (poll(fds, (nfds_t)count, waiting ? 10 : 50) < 0) {
            continue;
        }

        if (fds[0].revents != 0) {
            clear_wakes(link);
        }

        if (((fds[1].revents & (POLLIN | POLLHUP | POLLERR)) != 0) && !hear_mixer(link)) {
            return;
        }

        for (int i = 2; i < count; i++) {
            if ((fds[i].revents & (POLLIN | POLLHUP | POLLERR)) == 0) {
                continue;
            }

            if (who[i] < 0) {
                guest_comes(link);
            } else if (link->guests[who[i]].socket >= 0) {
                hear_guest(link, who[i]);
            }
        }

        if (!tend(link, now())) {
            return;
        }
    }
}

// notes §6: a close with meters still coming in would reset the connection, and the mixer then takes no call for half a minute
static void say_goodbye(tQuLink * link) {
    uint8_t out[QU_MESSAGE_BYTES], rest[4096];
    double  until = now() + GOODBYE;
    ssize_t n     = 1;

    say(link, out, qu_write_ask_meters(out, false));

    if (!drain(link->socket, &link->out) || (shutdown(link->socket, SHUT_WR) != 0)) {
        return;
    }

    while ((n != 0) && (now() < until)) {
        struct pollfd wait = {link->socket, POLLIN, 0};

        if (poll(&wait, 1, 50) > 0) {
            n = recv(link->socket, rest, sizeof(rest), 0);

            if ((n < 0) && (errno != EAGAIN) && (errno != EINTR)) {
                return;
            }
        }
    }
}

static void hang_up(tQuLink * link) {
    say_goodbye(link);
    close(link->socket);
    link->socket     = -1;
    link->out.length = 0;
    stop_listening(link);
    atomic_store(&link->relayed, false);
    atomic_store(&link->model.meters, 0);

    pthread_mutex_lock(&link->mutex);           // an edit not sent by now is never sent
    link->queued     = 0;
    link->heldCount  = 0;
    pthread_mutex_unlock(&link->mutex);
}

static bool enough(void * user) {
    return interrupted(user);
}

// quFind notes §2. true: there is an address to call
static bool search(tQuLink * link) {
    tQuFound found[QU_FOUND_MAX];
    uint32_t home  = htonl(INADDR_LOOPBACK);
    char     text[QU_ADDRESS_BYTES];
    int      was   = atomic_exchange(&link->state, eQuSearching);
    int      port  = link->setup.searchPort;
    int      count = (port != 0) ? qu_find_among(&home, 1, port, found, enough, link) : qu_find(found, enough, link);
    int      sure  = 0;

    for (int i = 0; i < count; i++) {
        sure += found[i].sure ? 1 : 0;
    }

    qu_log("search: %d found, %d of them certain", count, sure);

    link->unanswered = 0;

    if ((sure != 1) && (count != 1)) {          // none, or no telling which
        atomic_store(&link->state, (link->called[0] == '\0') ? eQuNotFound : ((was == eQuSearching) ? eQuAbsent : was));
        return link->called[0] != '\0';
    }
    inet_ntop(AF_INET, &found[0].address, text, sizeof(text));

    if (port != 0) {
        snprintf(text + strlen(text), sizeof(text) - strlen(text), ":%d", port);
    }
    pthread_mutex_lock(&link->mutex);

    if (strcmp(link->address, link->called) == 0) {     // not given another meanwhile
        snprintf(link->address, sizeof(link->address), "%s", text);
    }
    snprintf(link->called, sizeof(link->called), "%s", link->address);
    pthread_mutex_unlock(&link->mutex);
    atomic_store(&link->state, eQuCalling);
    return true;
}

static void try_once(tQuLink * link) {
    pthread_mutex_lock(&link->mutex);
    snprintf(link->called, sizeof(link->called), "%s", link->address);
    pthread_mutex_unlock(&link->mutex);

    bool asked  = atomic_exchange(&link->search, false);

    bool joined = !asked && call_relay(link);

    if (!joined && (asked || (link->called[0] == '\0') || (link->unanswered >= SEARCH_AFTER)) && !search(link)) {
        return;
    }

    if (atomic_load(&link->state) < eQuAbsent) {        // what went wrong stays shown through the next tries
        atomic_store(&link->state, eQuCalling);
    }

    if (!joined) {
        call_mixer(link);
    }

    if (link->socket < 0) {
        link->unanswered += (atomic_load(&link->state) == eQuAbsent) ? 1 : 0;
        return;
    }
    link->unanswered = 0;
    link->hello      = link->ended = false;
    link->first      = true;
    link->began      = now();
    link->heard      = link->said = link->asked = link->readAt = link->sent = 0.0;
    atomic_store(&link->moved, false);

    if (atomic_load(&link->state) != eQuInUse) {
        atomic_store(&link->state, eQuReading);
    }
    stay_connected(link);

    bool wasLive = atomic_load(&link->state) == eQuLive;

    atomic_store(&link->state, wasLive ? eQuLost : (link->hello ? eQuLost : eQuInUse));
    hang_up(link);
}

static void * run(void * user) {
    tQuLink * link = user;

    pthread_setname_np("QuPanel link");

    while (!atomic_load(&link->stop)) {
        if (!atomic_load(&link->wanted)) {
            struct pollfd fd = {link->wake[0], POLLIN, 0};

            atomic_store(&link->state, eQuOff);
            (void)poll(&fd, 1, 1000);
            clear_wakes(link);
            continue;
        }
        try_once(link);

        if (!interrupted(link)) {
            (void)wait_for(link, -1, 0, AGAIN_AFTER);
        }
    }
    return NULL;
}

// ---- From outside --------------------------------------------------------------------------------------------------

tQuLink * qu_link_new(const tQuLinkSetup * setup) {
    tQuLink * link = calloc(1, sizeof(*link));

    if (link == NULL) {
        return NULL;
    }
    link->setup  = *setup;
    link->socket = link->listener = -1;

    for (int g = 0; g < GUESTS_MAX; g++) {
        link->guests[g].socket = -1;
    }

    qu_model_clear(&link->model);
    atomic_store(&link->locked, setup->locked);

    if (pipe(link->wake) != 0) {
        free(link);
        return NULL;
    }

    for (int i = 0; i < 2; i++) {
        (void)fcntl(link->wake[i], F_SETFL, O_NONBLOCK);
        (void)fcntl(link->wake[i], F_SETFD, FD_CLOEXEC);
    }

    pthread_mutex_init(&link->mutex, NULL);

    if (pthread_create(&link->thread, NULL, run, link) != 0) {
        close(link->wake[0]);
        close(link->wake[1]);
        pthread_mutex_destroy(&link->mutex);
        free(link);
        return NULL;
    }
    return link;
}

void qu_link_free(tQuLink * link) {
    if (link == NULL) {
        return;
    }
    atomic_store(&link->stop, true);
    wake(link);
    pthread_join(link->thread, NULL);
    close(link->wake[0]);
    close(link->wake[1]);
    pthread_mutex_destroy(&link->mutex);
    free(link->out.bytes);
    free(link);
}

void qu_link_set_address(tQuLink * link, const char * address) {
    pthread_mutex_lock(&link->mutex);
    snprintf(link->address, sizeof(link->address), "%s", address);
    pthread_mutex_unlock(&link->mutex);
    wake(link);
}

void qu_link_address(tQuLink * link, char * out, size_t length) {
    pthread_mutex_lock(&link->mutex);
    snprintf(out, length, "%s", link->address);
    pthread_mutex_unlock(&link->mutex);
}

void qu_link_search(tQuLink * link) {
    atomic_store(&link->search, true);
    wake(link);
}

void qu_link_want(tQuLink * link, bool wanted) {
    atomic_store(&link->wanted, wanted);
    wake(link);
}

bool qu_link_wanted(tQuLink * link) {
    return atomic_load(&link->wanted);
}

tQuLinkState qu_link_state(const tQuLink * link) {
    return (tQuLinkState)atomic_load(&((tQuLink *)link)->state);
}

bool qu_link_relayed(const tQuLink * link) {
    return atomic_load(&((tQuLink *)link)->relayed);
}

int qu_link_guests(const tQuLink * link) {
    return atomic_load(&((tQuLink *)link)->guestCount);
}

void qu_link_read_again(tQuLink * link) {
    atomic_store(&link->again, true);
    wake(link);
}

const tQuModel * qu_link_model(const tQuLink * link) {
    return &link->model;
}

/*
 * QuPanel - checks of the connection against a mixer in software.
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
#include <math.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "quAutomation.h"
#include "quFind.h"
#include "quLaws.h"
#include "quLink.h"
#include "quPretend.h"
#include "quRestore.h"

static int          gFailed;
static int          gRelayPort;
static const char * gState;

#define CHECK(what)          do {if (!(what)) {printf("FAILED %s:%d %s\n", __FILE__, __LINE__, # what); gFailed++;}} while (0)
#define SOON(what)           SOON_IN(what, 5000)
#define SOON_IN(what, ms)    do {int left_ = (ms) / 5; while (!(what) && (left_-- > 0)) {usleep(5000);} \
                                 CHECK(what);} while (0)

static tQuLink * open_link(const tQuPretend * mixer, bool locked, int relay) {
    tQuLinkSetup setup = {.relayPort = relay, .editsAtHomeOnly = true, .locked = locked};
    tQuLink *    link  = qu_link_new(&setup);
    char         address[QU_ADDRESS_BYTES];

    snprintf(address, sizeof(address), "127.0.0.1:%d", qu_pretend_port(mixer));
    qu_link_set_address(link, address);
    qu_link_want(link, true);
    return link;
}

static int in(const tQuLink * link, int channel, int id, int index) {
    return qu_value(qu_link_model(link), channel, id, index);
}

static int has(const tQuPretend * mixer, int channel, int id, int index) {
    return qu_value(qu_pretend_model(mixer), channel, id, index);
}

static void test_reading(void) {
    tQuPretend * mixer = qu_pretend_new(gState, 0);
    tQuLink *    link  = open_link(mixer, true, 0);
    uint8_t      out[QU_MESSAGE_BYTES];
    double       db;

    SOON(qu_link_state(link) == eQuLive);
    CHECK(in(link, eQuIn1, eQuGain, 0) == 29);
    CHECK(!qu_link_relayed(link));
    SOON(qu_meter(qu_link_model(link), eQuIn1, eQuMeterIn, false, &db));

    // somebody at the mixer
    qu_pretend_send(mixer, out, qu_write_nrpn(out, 0, eQuIn1, eQuFader, 7, 0x62));
    SOON(in(link, eQuIn1, eQuFader, 0) == 0x62);
    qu_pretend_send(mixer, out, qu_write_mute(out, 0, eQuIn1 + 1, true));
    SOON(qu_muted(qu_link_model(link), eQuIn1 + 1));
    qu_pretend_send(mixer, out, qu_write_nrpn(out, 0, eQuIn1, eQuDcaGroups, 7, 0x42));
    SOON(in(link, eQuIn1, eQuDcaGroups, 0) == 4);

    // locked: nothing leaves, nothing changes here
    CHECK(!qu_edit(link, eQuIn1, eQuFader, 0, 10));
    CHECK(!qu_edit_mute(link, eQuIn1, true));
    CHECK(!qu_edit_group(link, eQuIn1, eQuDcaGroups, 0, true));
    CHECK(!qu_edit_name(link, eQuIn1, "Kick"));
    CHECK(!qu_recall_scene(link, 3));
    CHECK(in(link, eQuIn1, eQuFader, 0) == 0x62);
    usleep(400000);
    CHECK(qu_pretend_edits(mixer) == 0);
    CHECK(qu_pretend_wrong(mixer) == 0);
    CHECK(qu_pretend_requests(mixer) == 1);
    qu_link_free(link);
    qu_pretend_free(mixer);
}

static void test_editing(void) {
    tQuPretend * mixer = qu_pretend_new(gState, 0);
    tQuLink *    link  = open_link(mixer, false, 0);
    uint8_t      out[QU_MESSAGE_BYTES];
    char         name[QU_NAME_BYTES];

    CHECK(!qu_edit(link, eQuIn1, eQuFader, 0, 10));         // not yet read
    SOON(qu_link_state(link) == eQuLive);
    CHECK(qu_pretend_edits(mixer) == 0);                    // connecting moves nothing

    // a quick drag: it all shows, and only the last of it must arrive
    for (int i = 0; i <= 100; i++) {
        CHECK(qu_edit(link, eQuIn1, eQuFader, 0, i));
        CHECK(in(link, eQuIn1, eQuFader, 0) == i);
        usleep(1000);
    }

    SOON(has(mixer, eQuIn1, eQuFader, 0) == 100);
    CHECK(qu_pretend_edits(mixer) < 60);

    // the mixer's own word about it a moment later is not older news: notes §4
    qu_pretend_send(mixer, out, qu_write_nrpn(out, 0, eQuIn1, eQuFader, 7, 90));
    usleep(100000);
    CHECK(in(link, eQuIn1, eQuFader, 0) == 100);
    SOON(in(link, eQuIn1, eQuFader, 0) == 90);

    CHECK(qu_edit_mute(link, eQuIn1 + 2, true));
    CHECK(qu_edit_group(link, eQuIn1, eQuDcaGroups, 1, true));
    CHECK(qu_edit_group(link, eQuIn1, eQuDcaGroups, 3, true));
    CHECK(qu_edit_group(link, eQuIn1, eQuDcaGroups, 1, false));
    CHECK(qu_edit_group(link, eQuIn1, eQuMuteGroups, 0, true));
    CHECK(qu_edit(link, eQuIn1, eQuSend, 0x12, 77));
    CHECK(qu_edit(link, eQuMainLr, eQuGeqGain, 27, 99));
    CHECK(qu_edit_name(link, eQuIn1, "Kick drum"));
    SOON(qu_muted(qu_pretend_model(mixer), eQuIn1 + 2));
    SOON(has(mixer, eQuIn1, eQuDcaGroups, 0) == 8);
    SOON(has(mixer, eQuIn1, eQuMuteGroups, 0) == 1);
    SOON(has(mixer, eQuIn1, eQuSend, 0x12) == 77);
    SOON(has(mixer, eQuMainLr, eQuGeqGain, 27) == 99);
    SOON((qu_name(qu_pretend_model(mixer), eQuIn1, name), strcmp(name, "Kick d") == 0));

    // what must not leave
    int before = qu_pretend_edits(mixer);

    CHECK(!qu_edit(link, 0, eQuShutdown, 0, 0));
    CHECK(!qu_edit(link, eQuIn1, eQuPan, 7, 0x4B));
    CHECK(!qu_edit(link, eQuIn1, eQuDelayTime, 0, 0x41));
    CHECK(!qu_edit(link, eQuIn1, eQuFader, 0, 128));
    CHECK(!qu_edit(link, 0x38, eQuFader, 0, 1));
    CHECK(!qu_recall_scene(link, 100));
    usleep(200000);
    CHECK(qu_pretend_edits(mixer) == before);

    // every fader at once
    for (int i = 0; i < qu_channels(qu_link_model(link)); i++) {
        if (qu_may_edit(qu_link_model(link), qu_channel_at(qu_link_model(link), i), eQuFader, 0)) {
            CHECK(qu_edit(link, qu_channel_at(qu_link_model(link), i), eQuFader, 0, 33));
        }
    }

    SOON(has(mixer, eQuDca1 + 3, eQuFader, 0) == 33);

    // a scene, and what it changed is read
    CHECK(qu_recall_scene(link, 41));
    SOON(qu_pretend_scene(mixer) == 41);
    SOON(in(link, eQuIn1, eQuFader, 0) == 0x4F);
    CHECK(atomic_load(&((tQuModel *)qu_link_model(link))->scene) == 41);

    qu_link_set_locked(link, true);
    CHECK(!qu_edit(link, eQuIn1, eQuFader, 0, 1));
    CHECK(qu_pretend_wrong(mixer) == 0);
    qu_link_free(link);
    qu_pretend_free(mixer);
}

static void test_losing(void) {
    tQuPretend * mixer = qu_pretend_new(gState, 0);
    tQuLink *    link  = open_link(mixer, false, 0);

    SOON(qu_link_state(link) == eQuLive);
    qu_pretend_hang_up(mixer);
    SOON(qu_link_state(link) == eQuLost);
    CHECK(!qu_edit(link, eQuIn1, eQuFader, 0, 1));
    SOON(qu_link_state(link) == eQuLive);               // by itself
    CHECK(qu_pretend_callers(mixer) == 2);

    // gone quiet, as when its power goes: an edit made meanwhile must not come out later
    qu_pretend_mute(mixer, true);
    CHECK(qu_edit(link, eQuIn1, eQuFader, 0, 55));
    SOON_IN(qu_link_state(link) == eQuLost, 9000);
    qu_pretend_mute(mixer, false);
    SOON_IN(qu_link_state(link) == eQuLive, 9000);

    // one connection: a second caller is told it is in use, and gets in when the first leaves
    tQuLink *    other = open_link(mixer, true, 0);

    SOON(qu_link_state(other) == eQuInUse);
    qu_link_want(link, false);
    SOON(qu_link_state(link) == eQuOff);
    SOON_IN(qu_link_state(other) == eQuLive, 9000);
    qu_link_free(other);
    qu_link_free(link);

    int          port  = qu_pretend_port(mixer);

    qu_pretend_free(mixer);

    // no mixer there, then one
    tQuLinkSetup setup = {.locked = true};
    char         address[QU_ADDRESS_BYTES];

    link  = qu_link_new(&setup);
    snprintf(address, sizeof(address), "127.0.0.1:%d", port);
    qu_link_set_address(link, address);
    qu_link_want(link, true);
    SOON((qu_link_state(link) == eQuInUse) || (qu_link_state(link) == eQuAbsent));
    mixer = qu_pretend_new(gState, port);
    CHECK(mixer != NULL);
    SOON_IN(qu_link_state(link) == eQuLive, 9000);
    qu_link_free(link);
    qu_pretend_free(mixer);
}

static void test_relay(void) {
    tQuPretend * mixer  = qu_pretend_new(gState, 0);
    tQuLink *    first  = open_link(mixer, false, gRelayPort);
    uint8_t      out[QU_MESSAGE_BYTES];
    double       db;

    SOON(qu_link_state(first) == eQuLive);
    usleep(100000);

    tQuLink *    second = open_link(mixer, true, gRelayPort);       // joining takes the lock as it is

    SOON(qu_link_state(second) == eQuLive);

    tQuLinkSetup setup  = {.relayPort = gRelayPort, .editsAtHomeOnly = true, .locked = true};
    tQuLink *    third  = qu_link_new(&setup);                      // not told where the mixer is

    qu_link_want(third, true);
    SOON(qu_link_state(third) == eQuLive);
    CHECK(qu_link_relayed(second) && qu_link_relayed(third) && !qu_link_relayed(first));
    SOON(qu_link_guests(first) == 2);
    CHECK(qu_pretend_callers(mixer) == 1);
    CHECK(!qu_link_locked(second));

    for (int i = 0; i < qu_channels(qu_link_model(first)); i++) {
        int channel = qu_channel_at(qu_link_model(first), i);

        for (int id = 0; id < QU_IDS; id++) {
            for (int index = 0; index < QU_INDEXES; index++) {
                CHECK(in(second, channel, id, index) == has(mixer, channel, id, index));
            }
        }
    }

    SOON(qu_meter(qu_link_model(second), eQuIn1, eQuMeterIn, false, &db));

    // an edit in one shows in all, and reaches the mixer once
    CHECK(qu_edit(second, eQuIn1, eQuFader, 0, 71));
    SOON(has(mixer, eQuIn1, eQuFader, 0) == 71);
    SOON(in(first, eQuIn1, eQuFader, 0) == 71);
    SOON(in(third, eQuIn1, eQuFader, 0) == 71);
    CHECK(qu_pretend_edits(mixer) == 1);
    CHECK(qu_edit(first, eQuIn1, eQuFader, 0, 72));
    SOON(in(second, eQuIn1, eQuFader, 0) == 72);
    CHECK(qu_edit_mute(third, eQuIn1, true));
    SOON(qu_muted(qu_link_model(second), eQuIn1));
    CHECK(qu_edit_group(third, eQuIn1, eQuDcaGroups, 2, true));
    SOON(in(second, eQuIn1, eQuDcaGroups, 0) == 4);
    qu_pretend_send(mixer, out, qu_write_nrpn(out, 0, eQuIn1 + 4, eQuFader, 7, 20));
    SOON(in(third, eQuIn1 + 4, eQuFader, 0) == 20);
    CHECK(qu_recall_scene(second, 7));
    SOON(qu_pretend_scene(mixer) == 7);
    SOON(in(third, eQuIn1, eQuFader, 0) == 0x4F);

    // one lock for all
    qu_link_set_locked(third, true);
    SOON(qu_link_locked(first) && qu_link_locked(second));
    CHECK(!qu_edit(first, eQuIn1, eQuFader, 0, 5));
    qu_link_set_locked(first, false);
    SOON(!qu_link_locked(second) && !qu_link_locked(third));

    // the one with the connection goes: the others keep the mixer between them
    qu_link_free(first);
    SOON_IN((qu_link_state(second) == eQuLive) && (qu_link_state(third) == eQuLive) && (qu_link_relayed(second) != qu_link_relayed(third)), 15000);
    CHECK(qu_edit(second, eQuIn1, eQuFader, 0, 44));
    SOON(in(third, eQuIn1, eQuFader, 0) == 44);
    CHECK(qu_pretend_wrong(mixer) == 0);
    qu_link_free(second);
    qu_link_free(third);
    qu_pretend_free(mixer);
}

static bool never(void * user) {
    (void)user;
    return false;
}

static void test_finding(void) {
    tQuPretend *       mixer    = qu_pretend_new(gState, 0);
    uint32_t           hosts[2] = {htonl(INADDR_LOOPBACK), htonl(0x7F000002)};
    tQuFound           found[QU_FOUND_MAX];
    tQuLinkSetup       setup    = {.editsAtHomeOnly = true, .locked = true, .searchPort = qu_pretend_port(mixer)};
    char               address[QU_ADDRESS_BYTES], wanted[QU_ADDRESS_BYTES];

    CHECK((qu_find_among(hosts, 2, qu_pretend_port(mixer), found, never, NULL) == 1) && found[0].sure && (found[0].address == hosts[0]));
    CHECK(qu_pretend_requests(mixer) == 0);

    // something else on that port, which says nothing
    struct sockaddr_in at       = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t          length   = sizeof(at);
    int                mute     = socket(AF_INET, SOCK_STREAM, 0);

    CHECK((bind(mute, (struct sockaddr *)&at, sizeof(at)) == 0) && (listen(mute, 1) == 0));
    (void)getsockname(mute, (struct sockaddr *)&at, &length);
    CHECK((qu_find_among(hosts, 1, ntohs(at.sin_port), found, never, NULL) == 1) && !found[0].sure);
    close(mute);
    CHECK(qu_find_among(hosts, 1, ntohs(at.sin_port), found, never, NULL) == 0);

    // no address at all
    tQuLink *          link     = qu_link_new(&setup);

    qu_link_want(link, true);
    SOON_IN(qu_link_state(link) == eQuLive, 9000);
    snprintf(wanted, sizeof(wanted), "127.0.0.1:%d", qu_pretend_port(mixer));
    qu_link_address(link, address, sizeof(address));
    CHECK(strcmp(address, wanted) == 0);
    qu_link_free(link);

    // it has moved: called where it was, then looked for. .invalid never has an address
    link = qu_link_new(&setup);
    qu_link_set_address(link, "nobody.invalid");
    qu_link_want(link, true);
    SOON_IN(qu_link_state(link) == eQuLive, 20000);

    // and asked to, while connected
    int                callers  = qu_pretend_callers(mixer);

    qu_link_search(link);
    SOON(qu_pretend_callers(mixer) > callers);          // the state may be back before anybody looks
    SOON_IN(qu_link_state(link) == eQuLive, 9000);
    qu_link_free(link);
    qu_pretend_free(mixer);

    link = qu_link_new(&setup);
    qu_link_want(link, true);
    SOON(qu_link_state(link) == eQuNotFound);
    qu_link_free(link);
}

// All of it changed, and all put back
static void test_restore(void) {
    static tQuChange changes[QU_CHANGES_MAX];
    tQuPretend *     mixer = qu_pretend_new(gState, 0);
    tQuLink *        link  = open_link(mixer, false, 0);
    tQuModel *       kept  = malloc(sizeof(*kept));
    unsigned int     all   = (1u << eQuParts) - 1;
    char             path[64];

    snprintf(path, sizeof(path), "build/quLinkTest-%d.quset", (int)getpid());
    SOON(qu_link_state(link) == eQuLive);
    CHECK(qu_store_write(qu_link_model(link), path) && qu_store_read(kept, path));
    remove(path);

    for (int i = 0; i < qu_channels(kept); i++) {                   // the wrong way round on purpose: the kept is what changes
        int channel = qu_channel_at(kept, i);

        for (int id = 0; id < QU_IDS; id++) {
            for (int index = 0; index < QU_INDEXES; index++) {
                int value = qu_value(kept, channel, id, index);

                if ((value >= 0) && qu_may_edit(kept, channel, id, index) && (i < 12)) {
                    qu_put(kept, channel, id, index, qu_is_groups((uint8_t)id) ? (value ^ 0x0A) : ((value > 0) ? (value - 1) : 1));
                }
            }
        }

        atomic_store(&kept->mute[channel], (uint8_t)(i & 1));
        qu_put_name(kept, channel, "Abcdef");
    }

    int count = qu_store_compare(qu_link_model(link), kept, all, -1, changes, QU_CHANGES_MAX);

    CHECK(count > 900);
    CHECK(qu_restore_start(link, changes, count));
    CHECK(!qu_restore_start(link, changes, count));             // one at a time
    SOON_IN(!qu_restore_busy(), 40000);
    CHECK((qu_restore_state().phase == eQuRestoreDone) && (qu_restore_state().wrong == 0) && (qu_restore_state().sent == count));
    CHECK(qu_store_compare(qu_pretend_model(mixer), kept, all, -1, changes, QU_CHANGES_MAX) == 0);
    CHECK((qu_pretend_wrong(mixer) == 0) && (qu_pretend_requests(mixer) == 2));

    // locked on the way: it ends there
    for (int i = 0; i < 200; i++) {
        changes[i] = (tQuChange){
            .channel = (uint8_t)(eQuIn1 + (i % 24)), .id = (uint8_t)(eQuLfGain + (i / 24)), .now = 0, .saved = 11
        };
    }

    CHECK(qu_restore_start(link, changes, 72));
    usleep(60000);
    qu_link_set_locked(link, true);
    SOON(!qu_restore_busy());
    CHECK((qu_restore_state().phase == eQuRestoreBroken) && (qu_restore_state().sent < 72));
    CHECK(!qu_restore_start(link, changes, 72));
    qu_link_set_locked(link, false);

    CHECK(qu_restore_start(link, changes, 72));
    qu_restore_stop();
    SOON(!qu_restore_busy());
    CHECK(qu_restore_state().phase == eQuRestoreStopped);

    CHECK(qu_restore_start(link, changes, 72));                 // and the link goes with one under way
    qu_restore_end();
    qu_link_free(link);
    qu_pretend_free(mixer);
    free(kept);
}

static int    gTold, gToldControl;
static double gToldAlong, gClock;

static void told(void * user, int control, double along) {
    (void)user;
    gTold++;
    gToldControl = control;
    gToldAlong   = along;
}

// So many hundredths of a second in a host
static void pass(tQuAutomation * a, tQuLink * link, int count, bool playing, bool offline) {
    for (int i = 0; i < count; i++) {
        qu_automation_block(a, 0.01, playing, offline);
        qu_automation_pump(a, link, gClock += 0.01, told, NULL);
        usleep(1000);
    }
}

static void test_automation(void) {
    tQuPretend *  mixer = qu_pretend_new(gState, 0);
    tQuLink *     link  = open_link(mixer, false, 0);
    tQuAutomation a, b;
    char          text[QU_STATE_BYTES];
    int           channel, id, index;
    uint8_t       out[QU_MESSAGE_BYTES];

    SOON(qu_link_state(link) == eQuLive);
    qu_automation_init(&a);
    CHECK(!qu_automation_give(&a, 0, eQuIn1, eQuPhantom, 0) && !qu_automation_give(&a, 0, eQuIn1, eQuUsbSource, 0) && !qu_automation_give(&a, 0, eQuIn1, eQuDcaGroups, 0));
    CHECK(!qu_automation_give(&a, 0, eQuIn1, eQuPafl, 0) && !qu_automation_give(&a, 0, 0, eQuShutdown, 0) && !qu_automation_give(&a, QU_CONTROLS, eQuIn1, eQuFader, 0));
    CHECK(qu_automation_give(&a, 0, eQuIn1, eQuFader, 0) && qu_automation_give(&a, 1, eQuIn1, QU_MUTE_ID, 0) && qu_automation_give(&a, 2, eQuIn1, eQuFader, 0));
    CHECK((qu_automation_count(&a) == 2) && !qu_automation_has(&a, 0, &channel, &id, &index));      // the fader moved to the third

    // given by hand: the host hears where it stands, and nothing moves
    pass(&a, link, 1, false, false);
    CHECK((gTold == 2) && (gToldControl == 2) && (gToldAlong == 0.0));
    qu_automation_set(&a, 2, gToldAlong);

    // kept and opened again: what the host sends then is only noted, playing or not
    qu_automation_init(&b);
    qu_automation_read(&b, text, qu_automation_write(&a, text, sizeof(text)));
    CHECK((qu_automation_count(&b) == 2) && qu_automation_has(&b, 2, &channel, &id, &index) && (channel == eQuIn1) && (id == eQuFader));
    gTold = 0;
    qu_automation_set(&b, 1, 1.0);
    qu_automation_set(&b, 2, 0.25);
    pass(&b, link, 50, true, false);
    qu_automation_set(&b, 2, 0.30);
    pass(&b, link, 60, true, false);
    CHECK((gTold == 0) && (qu_pretend_edits(mixer) == 0));

    // stopped, nothing; playing, it follows; bouncing offline, nothing
    qu_automation_set(&b, 2, 0.40);
    pass(&b, link, 5, false, false);
    pass(&b, link, 5, true, false);
    CHECK(qu_pretend_edits(mixer) == 0);
    qu_automation_set(&b, 2, 0.45);
    pass(&b, link, 5, true, true);
    CHECK(qu_pretend_edits(mixer) == 0);
    qu_automation_set(&b, 2, 0.5);
    qu_automation_set(&b, 1, 0.9);
    pass(&b, link, 5, true, false);
    CHECK((in(link, eQuIn1, eQuFader, 0) == 64) && qu_muted(qu_link_model(link), eQuIn1));
    SOON((has(mixer, eQuIn1, eQuFader, 0) == 64) && qu_muted(qu_pretend_model(mixer), eQuIn1));
    CHECK(gTold == 0);                                              // its own doing is no hand

    // asked for: also when stopped
    atomic_store(&b.whenStopped, true);
    qu_automation_set(&b, 2, 0.6);
    pass(&b, link, 5, false, false);
    SOON(has(mixer, eQuIn1, eQuFader, 0) == 76);
    atomic_store(&b.whenStopped, false);

    // a hand here, against the song: the host is told, and is not listened to for a moment
    usleep(500000);
    CHECK(qu_edit(link, eQuIn1, eQuFader, 0, 20));
    qu_automation_set(&b, 2, 0.8);
    pass(&b, link, 5, true, false);
    CHECK((gTold == 1) && (gToldControl == 2) && (in(link, eQuIn1, eQuFader, 0) == 20));
    pass(&b, link, 60, true, false);
    CHECK(in(link, eQuIn1, eQuFader, 0) == 20);
    qu_automation_set(&b, 2, 0.81);
    pass(&b, link, 5, true, false);
    CHECK(in(link, eQuIn1, eQuFader, 0) == 103);

    // a hand on the mixer
    usleep(600000);
    pass(&b, link, 1, true, false);
    gTold = 0;
    qu_pretend_send(mixer, out, qu_write_nrpn(out, atomic_load(&((tQuModel *)qu_link_model(link))->midi), eQuIn1, eQuFader, qu_wire_index(eQuFader, 0), 30));
    SOON(in(link, eQuIn1, eQuFader, 0) == 30);
    pass(&b, link, 1, true, false);
    CHECK((gTold == 1) && (fabs(gToldAlong - (30.0 / 127.0)) < 1e-6));

    // a scene, and the reading after it, are nobody's hand
    gTold = 0;
    CHECK(qu_recall_scene(link, 5));
    pass(&b, link, 1, true, false);
    int requests = qu_pretend_requests(mixer);

    for (int i = 0; (i < 400) && ((qu_pretend_requests(mixer) == requests) || qu_link_reading(link)); i++) {
        pass(&b, link, 5, true, false);
    }

    CHECK(!qu_link_reading(link) && (gTold == 0));

    // locked: nothing, and nothing saved up for later
    pass(&b, link, 50, true, false);
    qu_link_set_locked(link, true);
    qu_automation_set(&b, 2, 0.1);
    pass(&b, link, 5, true, false);
    qu_link_set_locked(link, false);
    int edits    = qu_pretend_edits(mixer);

    pass(&b, link, 5, true, false);
    CHECK(qu_pretend_edits(mixer) == edits);
    qu_automation_send_all(&b);
    pass(&b, link, 2, false, false);
    SOON(has(mixer, eQuIn1, eQuFader, 0) == 13);

    // nonsense from a project file
    qu_automation_read(&b, "QUP2\ncontrol 40 20 17 00\ncontrol 1 ff 17 00\ncontrol 2 20 69 00\ncontrol x\n", 74);
    CHECK(qu_automation_count(&b) == 0);
    qu_automation_read(&b, "QUP1", 4);
    qu_automation_read(&b, NULL, 0);
    CHECK((qu_automation_count(&b) == 0) && (qu_pretend_wrong(mixer) == 0));
    qu_link_free(link);
    qu_pretend_free(mixer);
}

// Each of the others: read, every setting it has changed and arrived, nothing sent that it has not, and the same through a second window
static void test_model(int m) {
    static const char *const kModels[] = {"Qu-16", "Qu-24", "Qu-32", "Qu-Pac", "Qu-SB"};

    int                      port      = (gRelayPort > 0) ? (gRelayPort + (10 * (m + 1))) : 0; // the parts run side by side
    tQuPretend *             mixer     = qu_pretend_new(kModels[m], 0);
    tQuLink *                link      = open_link(mixer, false, port);
    const tQuModel *         model = qu_link_model(link), * held = qu_pretend_model(mixer);
    double                   db;
    int                      sent      = 0;

    SOON(qu_link_state(link) == eQuLive);
    CHECK(strcmp(qu_model_name(atomic_load(&model->model)), kModels[m]) == 0);
    SOON(qu_meter(model, eQuMainLr, eQuMeterOut, true, &db));
    CHECK(atomic_load(&model->oddMeters) == 0);

    tQuLink *                second    = open_link(mixer, false, port);

    SOON(qu_link_state(second) == eQuLive);
    CHECK(qu_link_relayed(second) && (atomic_load(&qu_link_model(second)->model) == atomic_load(&model->model)));
    SOON(qu_meter(qu_link_model(second), eQuMainLr, eQuMeterOut, true, &db));

    for (int channel = 0; channel < QU_CHANNELS; channel++) {
        CHECK(qu_edit_mute(second, channel, true) == qu_has_channel(model, channel));
        CHECK(qu_edit_name(link, channel, "Abc") == qu_has_channel(model, channel));
    }

    SOON_IN((qu_muted(held, eQuMg1 + 3) && qu_muted(held, eQuMainLr)), 20000);

    for (int channel = 0; channel < QU_CHANNELS; channel++) {
        for (int id = 0; id < QU_IDS; id++) {
            for (int index = 0; index < (qu_has_index((uint8_t)id) ? QU_INDEXES : 1); index++) {
                bool may = qu_may_edit(model, channel, id, index);

                if (qu_is_groups((uint8_t)id) || (id == eQuPafl)) {
                    continue;
                }

                while (!qu_edit(link, channel, id, index, 1) && may) {      // the queue is full: it goes at the wire's pace
                    usleep(2000);
                }
                sent += may ? 1 : 0;
            }
        }
    }

    CHECK(sent > 1000);
    SOON_IN(has(mixer, eQuMainLr, eQuGeqIn, 0) == 1, 20000);

    for (int channel = 0; channel < QU_CHANNELS; channel++) {
        for (int id = 0; id < QU_IDS; id++) {
            for (int index = 0; index < (qu_has_index((uint8_t)id) ? QU_INDEXES : 1); index++) {
                if (qu_may_edit(model, channel, id, index) && !qu_is_groups((uint8_t)id) && (id != eQuPafl)) {
                    SOON(has(mixer, channel, id, index) == 1);
                }
            }
        }
    }

    CHECK(qu_pretend_wrong(mixer) == 0);
    qu_link_free(second);
    qu_link_free(link);
    qu_pretend_free(mixer);
}

static void test_qu16(void) {
    test_model(0);
}

static void test_qu24(void) {
    test_model(1);
}

static void test_qu32(void) {
    test_model(2);
}

static void test_qupac(void) {
    test_model(3);
}

static void test_qusb(void) {
    test_model(4);
}

// quLinkTest <state.hex> <relay port> [part]: they wait more than they work, so do-test runs them side by side
int main(int argc, char ** argv) {
    static void(*const kParts[])(void) = {test_reading, test_editing, test_losing, test_relay, test_finding, test_restore, test_automation, test_qu16, test_qu24, test_qu32, test_qupac, test_qusb};
    static const char *const kNames[] = {"reading", "editing", "losing", "relay", "finding", "restore", "automation", "Qu-16", "Qu-24", "Qu-32", "Qu-Pac", "Qu-SB"};
    int                      only     = (argc > 3) ? atoi(argv[3]) : -1;

    gState                             = (argc > 1) ? argv[1] : "test/state.hex";
    gRelayPort                         = (argc > 2) ? atoi(argv[2]) : 51401;

    for (int i = 0; i < (int)(sizeof(kParts) / sizeof(kParts[0])); i++) {
        if ((only < 0) || (only == i)) {
            kParts[i]();
            printf("%s: %s\n", kNames[i], (gFailed != 0) ? "FAILED" : "passed");
        }
    }

    return (gFailed != 0) ? 1 : 0;
}

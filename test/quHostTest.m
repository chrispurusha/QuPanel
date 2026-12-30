/*
 * QuPanel - the built Audio Unit in a small host: a project opened, played and stopped.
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
// Notes: Docs/code-notes/quHostTest.md - "// notes §k" refers there.

#import <AudioToolbox/AudioToolbox.h>
#import <AudioUnit/AUCocoaUIView.h>
#import <Cocoa/Cocoa.h>

#include <dlfcn.h>
#include <unistd.h>

#include "quPretend.h"

#define FRAMES    (512)
#define FADER     (0)
#define MUTE      (1)

static int  gFailed;
static bool gPlaying;
static int  gHeard[32];         // moves the plug-in told this host of

#define CHECK(what)    do {if (!(what)) {printf("FAILED %s:%d %s\n", __FILE__, __LINE__, # what); gFailed++;}} while (0)

static OSStatus transport(void * user, Boolean * playing, Boolean * changed, Float64 * sample, Boolean * cycling, Float64 * from, Float64 * to) {
    (void)user;

    if (playing != NULL) {
        *playing = gPlaying;
    }

    if (changed != NULL) {
        *changed = false;
    }

    if (sample != NULL) {
        *sample = 0.0;
    }

    if (cycling != NULL) {
        *cycling = false;
    }

    if (from != NULL) {
        *from = 0.0;
    }

    if (to != NULL) {
        *to = 0.0;
    }
    return noErr;
}

static void told(void * user, void * object, const AudioUnitEvent * event, UInt64 when, Float32 value) {
    (void)user;
    (void)object;
    (void)when;
    (void)value;

    if ((event->mEventType == kAudioUnitEvent_ParameterValueChange) && (event->mArgument.mParameter.mParameterID < 32)) {
        gHeard[event->mArgument.mParameter.mParameterID]++;
    }
}

static OSStatus silence(void * user, AudioUnitRenderActionFlags * flags, const AudioTimeStamp * at, UInt32 bus, UInt32 frames, AudioBufferList * data) {
    (void)user;
    (void)flags;
    (void)at;
    (void)bus;
    (void)frames;

    for (UInt32 i = 0; i < data->mNumberBuffers; i++) {
        memset(data->mBuffers[i].mData, 0, data->mBuffers[i].mDataByteSize);
    }

    return noErr;
}

static void run(AudioUnit au, double seconds) {
    static double sample;
    static float  left[FRAMES], right[FRAMES];

    for (int i = 0; i < (int)(seconds * 48000.0 / FRAMES); i++) {
        struct { AudioBufferList list; AudioBuffer second; } out;
        AudioUnitRenderActionFlags                           flags = 0;
        AudioTimeStamp                                       at    = {.mSampleTime = sample, .mFlags = kAudioTimeStampSampleTimeValid};

        out.list.mNumberBuffers = 2;
        out.list.mBuffers[0]    = (AudioBuffer){
            1, sizeof(left), left
        };
        out.list.mBuffers[1]    = (AudioBuffer){
            1, sizeof(right), right
        };
        CHECK(AudioUnitRender(au, &flags, &at, 0, FRAMES, &out.list) == noErr);
        sample                 += FRAMES;
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:FRAMES / 48000.0]];
    }
}

static AudioUnit open_unit(AudioComponent component) {
    AudioUnit              au     = NULL;
    HostCallbackInfo       host   = {.transportStateProc = transport};
    AURenderCallbackStruct input  = {silence, NULL};

    CHECK(AudioComponentInstanceNew(component, &au) == noErr);
    CHECK(AudioUnitSetProperty(au, kAudioUnitProperty_HostCallbacks, kAudioUnitScope_Global, 0, &host, sizeof(host)) == noErr);
    CHECK(AudioUnitSetProperty(au, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &input, sizeof(input)) == noErr);
    return au;
}

static NSView * open_view(AudioUnit au) {
    AudioUnitCocoaViewInfo info = {0};
    UInt32                 size = sizeof(info);

    CHECK(AudioUnitGetProperty(au, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, &info, &size) == noErr);
    id<AUCocoaUIBase>      made = [[NSClassFromString((__bridge NSString *)info.mCocoaAUViewClass[0]) alloc] init];

    return [made uiViewForAudioUnit:au withSize:NSMakeSize(0.0, 0.0)];
}

static NSString * title_of(AudioUnit au, UInt32 id) {
    AudioUnitParameterInfo info = {0};
    UInt32                 size = sizeof(info);

    CHECK(AudioUnitGetProperty(au, kAudioUnitProperty_ParameterInfo, kAudioUnitScope_Global, id, &info, &size) == noErr);
    return (info.cfNameString != NULL) ? (__bridge NSString *)info.cfNameString : @(info.name);
}

static int fader(const tQuPretend * mixer) {
    return qu_value(qu_pretend_model(mixer), eQuIn1, eQuFader, 0);
}

static void set(AudioUnit au, UInt32 id, float value) {
    CHECK(AudioUnitSetParameter(au, id, kAudioUnitScope_Global, 0, value, 0) == noErr);
}

// A project as this plug-in saves one, with the fader and the mute of the first channel given to its first two controls
static CFPropertyListRef project_of(AudioUnit au) {
    CFPropertyListRef state = NULL;
    UInt32            size  = sizeof(state);

    CHECK(AudioUnitGetProperty(au, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &state, &size) == noErr);
    return state;
}

static NSData * swapped(NSData * data, NSString * from, NSString * to) {
    NSMutableData * out = [data mutableCopy];
    NSRange         at  = [out rangeOfData:[from dataUsingEncoding:NSASCIIStringEncoding] options:0 range:NSMakeRange(0, out.length)];

    if (at.location != NSNotFound) {
        uint32_t length = (uint32_t)to.length;                      // it stands before it

        [out replaceBytesInRange:at withBytes:to.UTF8String length:to.length];
        [out replaceBytesInRange:NSMakeRange(at.location - 4, 4) withBytes:&length];
    }
    return out;
}

static CFPropertyListRef give(CFPropertyListRef project) {
    NSMutableDictionary * all = [(__bridge NSDictionary *)project mutableCopy];

    for (NSString * key in all.allKeys) {
        if ([all[key] isKindOfClass:[NSData class]]) {
            all[key] = swapped(all[key], @"QUP2\n", @"QUP2\ncontrol 0 20 17 00\ncontrol 1 20 80 00\n");
        }
    }

    return CFBridgingRetain(all);
}

int main(int argc, char ** argv) {
    @autoreleasepool {
        [NSApplication sharedApplication];

        tQuPretend *              mixer     = qu_pretend_new((argc > 2) ? argv[2] : "test/state.hex", 0);
        NSBundle *                bundle    = [NSBundle bundleWithPath:@((argc > 1) ? argv[1] : "build/test/QuPanel.component")];
        char                      address[32];
        AudioComponentDescription about     = {'aufx', 'QuPn', 'CPur', 0, 0};

        snprintf(address, sizeof(address), "127.0.0.1:%d", qu_pretend_port(mixer));
        setenv("QUPANEL_ADDRESS", address, 1);
        setenv("QUPANEL_UNLOCKED", "1", 1);
        CHECK([bundle load]);

        AudioComponentFactoryFunction made = (AudioComponentFactoryFunction)dlsym(dlopen(bundle.executablePath.UTF8String, RTLD_NOW), "SynthLibAUFactory");

        CHECK(made != NULL);

        if (made == NULL) {
            return 1;
        }
        AudioComponent    component = AudioComponentRegister(&about, CFSTR("test: QuPanel"), 1, made);     // this build, not the installed one
        AudioUnit         first     = open_unit(component);

        CHECK([title_of(first, FADER) isEqualToString:@"Control 1"]);
        CFPropertyListRef project   = give(project_of(first));

        AudioComponentInstanceDispose(first);

        // opened as a host does it: the state, then every value, then playing at once
        AudioUnit         au        = open_unit(component);
        AUEventListenerRef listener = NULL;

        CHECK(AudioUnitSetProperty(au, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &project, sizeof(project)) == noErr);
        CHECK([title_of(au, FADER) isEqualToString:@"Ch 1 Fader"] && [title_of(au, MUTE) isEqualToString:@"Ch 1 Mute"]);
        CHECK(AUEventListenerCreate(told, NULL, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode, 0.01f, 0.01f, &listener) == noErr);

        for (UInt32 i = 0; i < 2; i++) {
            AudioUnitEvent event = {.mEventType = kAudioUnitEvent_ParameterValueChange, .mArgument.mParameter = {au, i, kAudioUnitScope_Global, 0}};

            CHECK(AUEventListenerAddEventType(listener, NULL, &event) == noErr);
        }

        CHECK(AudioUnitInitialize(au) == noErr);
        CHECK(qu_pretend_callers(mixer) == 0);                  // a project opening does not even call the mixer
        NSView *          view      = open_view(au);

        CHECK(view != nil);
        gPlaying = true;
        set(au, FADER, 0.9f);
        set(au, MUTE, 1.0f);
        run(au, 0.9);
        CHECK((qu_pretend_callers(mixer) == 1) && (qu_pretend_edits(mixer) == 0));
        run(au, 1.6);
        CHECK(qu_pretend_edits(mixer) == 0);

        // the song goes on
        set(au, FADER, 0.5f);
        run(au, 0.3);
        CHECK((fader(mixer) == 64) && (qu_pretend_edits(mixer) == 1));

        // its window shut, it still follows
        [view removeFromSuperview];
        view = nil;
        run(au, 0.3);
        set(au, FADER, 0.25f);
        run(au, 0.3);
        CHECK(fader(mixer) == 32);

        // stopped
        gPlaying = false;
        run(au, 0.1);
        set(au, FADER, 0.75f);
        run(au, 0.3);
        CHECK((fader(mixer) == 32) && (qu_pretend_edits(mixer) == 2));

        // a hand on the mixer: this host hears of it, and it comes back as no move
        uint8_t           out[QU_MESSAGE_BYTES];
        AudioUnitParameterValue value = 0.0f;

        memset(gHeard, 0, sizeof(gHeard));
        qu_pretend_send(mixer, out, qu_write_nrpn(out, 0, eQuIn1, eQuFader, qu_wire_index(eQuFader, 0), 100));
        run(au, 0.8);
        CHECK(AudioUnitGetParameter(au, FADER, kAudioUnitScope_Global, 0, &value) == noErr);
        CHECK((gHeard[FADER] > 0) && (gHeard[MUTE] == 0) && (fabsf(value - (100.0f / 127.0f)) < 0.001f));
        CHECK((qu_pretend_edits(mixer) == 2) && (qu_pretend_wrong(mixer) == 0));

        // another beside it, and both gone: nothing left behind
        AudioUnit         other     = open_unit(component);
        NSView *          second    = open_view(other);

        CHECK((AudioUnitInitialize(other) == noErr) && (second != nil));
        run(other, 0.2);
        CHECK(qu_pretend_callers(mixer) == 1);
        AudioComponentInstanceDispose(au);
        run(other, 0.2);
        AudioComponentInstanceDispose(other);
        second = nil;
        usleep(200000);
        CHECK(qu_pretend_edits(mixer) == 2);
        AUListenerDispose(listener);
        qu_pretend_free(mixer);
        printf("the Audio Unit in a host: %s\n", (gFailed != 0) ? "FAILED" : "passed");
    }
    return (gFailed != 0) ? 1 : 0;
}

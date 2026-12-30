/*
 * QuPanel - what the application and the plug-in both ask of the Mac.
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
// Notes: Docs/code-notes/quPlatform.md - "// notes §k" refers there.

#import <Cocoa/Cocoa.h>

#include "quApp.h"
#include "quDraw.h"
#include "quPlatform.h"
#include "synthlibRuntimeClass.h"
#include "synthlibUpdate.h"

#if defined (QU_TEST)
#include "quScript.h"
#endif

#define APP_NAME    "QuPanel"

static const char *const kHelp =
    "QuPanel shows and works an Allen & Heath Qu mixer over your network. It is made on a Qu-24; the Qu-16, Qu-32, Qu-Pac and Qu-SB follow Allen & Heath's document and are untried.\n\n"
    "LOCKED: while the button at the top says Locked, this panel only looks: nothing pressed or dragged here reaches the mixer. Press it to allow changes. From then on every fader, switch and curve here moves the real one, at once. The lock is shared by every QuPanel window on this Mac.\n\n"
    "FADERS: choose which channels they are with the buttons at the lower left. Choose LR or a mix on the right: with a mix chosen the strips turn blue, and the faders are the channels' sends to it. The strip on its own at the right is the master of what is chosen.\n\n"
    "PROCESSING: click a channel's name to choose it. Its preamp, gate, EQ, compressor and routing are above, by the buttons at the upper left.\n\n"
    "Drag a fader up or down, and a value left or right; a drag never makes a jump. Hold Shift for fine steps. Or click it, type a value and press Return. A double click puts an EQ gain or a pan in the middle.\n\n"
    "48V, a change of input source, Flat, and recalling a scene ask first.\n\n"
    "LIBRARY: Save keeps every setting of the mixer in a file on this Mac, without changing anything. Choose one later to see what differs, and Put Back sends those settings to the mixer. It asks first, and saves the present settings as \"Before restore\", so there is a way back. Choose which parts, and every channel or one. 48V is left alone unless you light it. The mixer's hundred stored scenes are not part of this.\n\n"
    "AUTOMATION, in the plug-in: assign up to 32 controls to things on the mixer, and your DAW can record and play them. The mixer follows while the song plays and QuPanel is unlocked; opening a project moves nothing. Open the plug-in's window once after loading, so that it connects.\n\n"
    "FINDING THE MIXER: it is looked for on this network by itself. Press Find Mixer to look again, or Address to say where it is. If nothing is found, look in System Settings, Privacy & Security, Local Network, and allow QuPanel (or your music program, for the plug-in).\n\n"
    "The mixer has one connection of this kind. Press Disconnect to leave it to another program or computer. QuPanel windows and plug-ins on this Mac share one between them.\n\n"
    "LOG: for reporting a problem, above all with a model other than the Qu-24. It writes what passes between QuPanel and the mixer to a text file, until pressed again. It has the mixer's settings and meters in it, but not your channel names or network addresses.\n\n"
    "The mixer says when a PAFL is changed but not how it stood before, so one lit before you connected shows as off here.";

void qu_show_help(void) {
    synthlib_update_native_dialog(APP_NAME " " SYNTHLIB_VERSION_STRING, kHelp, "OK", NULL, NULL, NULL);
}

bool qu_library_folder(char * out, size_t length) {
    NSString *   support = NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES).firstObject;
    NSString *   folder  = [support stringByAppendingPathComponent:@APP_NAME "/Library"];

#if defined (QU_TEST)
    const char * given   = getenv("QUPANEL_FOLDER");            // tests keep theirs apart

    folder = (given != NULL) ? @(given) : [support stringByAppendingPathComponent:@APP_NAME "Test/Library"];
#endif
    return [[NSFileManager defaultManager] createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:nil]
           && [folder getFileSystemRepresentation:out maxLength:length];
}

void qu_show_library(void) {
    char folder[1024];

    if (qu_library_folder(folder, sizeof(folder))) {
        [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:@(folder)]];
    }
}

bool qu_log_path(char * out, size_t length) {
    NSString *        library = NSSearchPathForDirectoriesInDomains(NSLibraryDirectory, NSUserDomainMask, YES).firstObject;
    NSString *        folder  = [library stringByAppendingPathComponent:@"Logs/" APP_NAME];
    NSDateFormatter * date    = [[NSDateFormatter alloc] init];

#if defined (QU_TEST)
    const char *      given   = getenv("QUPANEL_FOLDER");

    folder          = (given != NULL) ? @(given) : [library stringByAppendingPathComponent:@"Logs/" APP_NAME "Test"];
#endif
    date.locale     = [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
    date.dateFormat = @"yyyy-MM-dd HH.mm.ss";

    NSString *        path    = [folder stringByAppendingPathComponent:[NSString stringWithFormat:@"QuPanel %@.txt", [date stringFromDate:NSDate.date]]];

    return [[NSFileManager defaultManager] createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:nil]
           && [path getFileSystemRepresentation:out maxLength:length];
}

void qu_show_file(const char * path) {
#if !defined (QU_TEST)
    [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[[NSURL fileURLWithPath:@(path)]]];
#else
    (void)path;
#endif
}

const char * qu_system(void) {
    static char              text[32];
    NSOperatingSystemVersion v = NSProcessInfo.processInfo.operatingSystemVersion;

    snprintf(text, sizeof(text), "macOS %ld.%ld", (long)v.majorVersion, (long)v.minorVersion);
    return text;
}

bool qu_trash(const char * path) {
    return [[NSFileManager defaultManager] trashItemAtURL:[NSURL fileURLWithPath:@(path)] resultingItemURL:nil error:nil];
}

bool qu_mouse_down(void) {
#if defined (QU_TEST)
    return qu_script_mouse_down();
#else
    return ([NSEvent pressedMouseButtons] & 1) != 0;
#endif
}

double qu_seconds(void) {
    return NSProcessInfo.processInfo.systemUptime;
}

// ---- Questions: each waits for the click that asked to be over, as it runs an event loop of its own -----------------

void qu_ask(const char * title, const char * message, const char * button, void ( *done )(int what), int what) {
    NSString * says = @(title), * more = @(message), * yes = @(button);

    dispatch_async(dispatch_get_main_queue(), ^{
        bool agreed;

#if defined (QU_TEST)
        agreed = qu_script_answer(says.UTF8String, NULL, 0);
        (void)more;
        (void)yes;
#else
        NSAlert * alert = [[NSAlert alloc] init];

        alert.messageText = says;
        alert.informativeText = more;
        [alert addButtonWithTitle:@"Cancel"];           // the first is what Return presses
        [alert addButtonWithTitle:yes].keyEquivalent = @"";
        agreed = [alert runModal] == NSAlertSecondButtonReturn;
#endif

        if (agreed && (qu_link() != NULL)) {
            done(what);
        }
    });
}

void qu_ask_text(const char * title, const char * message, const char * now, void ( *done )(int what, const char * text), int what) {
    NSString * says = @(title), * more = @(message), * first = @(now);

    dispatch_async(dispatch_get_main_queue(), ^{
        char text[128];
        bool agreed;

#if defined (QU_TEST)
        snprintf(text, sizeof(text), "%s", first.UTF8String);
        agreed = qu_script_answer(says.UTF8String, text, sizeof(text));
        (void)more;
#else
        NSAlert *     alert = [[NSAlert alloc] init];
        NSTextField * field = [[NSTextField alloc] initWithFrame:NSMakeRect(0.0, 0.0, 260.0, 24.0)];

        field.stringValue = first;
        alert.messageText = says;
        alert.informativeText = more;
        alert.accessoryView = field;
        [alert addButtonWithTitle:@"OK"];
        [alert addButtonWithTitle:@"Cancel"];
        alert.window.initialFirstResponder = field;
        agreed = [alert runModal] == NSAlertFirstButtonReturn;
        snprintf(text, sizeof(text), "%s", [field.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet].UTF8String);
#endif

        if (agreed && (qu_link() != NULL)) {
            done(what, text);
        }
    });
}

// ---- Zoom: notes §1 ------------------------------------------------------------------------------------------------

typedef struct {
    NSInteger chosen;
} tTarget;

static Class gTargetClass;      // made at run time: notes §2
static void * (*gViewOf)(void * ui);
static bool (* gResize)(void * ui, double width, double height);

static void target_choose(id self, SEL _cmd, NSMenuItem * item) {
    (void)_cmd;
    ((tTarget *)synthlib_runtime_class_state(gTargetClass, self))->chosen = item.tag;
}

static id new_target(void) {
    if (gTargetClass == Nil) {
        gTargetClass = synthlib_runtime_class_begin([NSObject class], "QuMenuTarget", sizeof(tTarget), &gTargetClass);
        class_addMethod(gTargetClass, @selector(choose:), (IMP)target_choose, "v@:@");
        objc_registerClassPair(gTargetClass);
    }
    return [[gTargetClass alloc] init];
}

void qu_zoom_with(void * ( *viewOf )(void * ui), bool ( *resize )(void * ui, double width, double height)) {
    gViewOf = viewOf;
    gResize = resize;
}

static NSView * view_of(void * ui) {
    return (gViewOf != NULL) ? (__bridge NSView *)gViewOf(ui) : nil;
}

int qu_zoom(void * ui) {
    NSView * view = view_of(ui);

    return (view != nil) ? (int)lround(view.bounds.size.width * 100.0 / QU_WINDOW_W) : 100;
}

// Only sizes that fit the screen it is on
void qu_choose_zoom(void * ui) {
    static const int kPercents[] = {50, 60, 75, 90, 100, 110, 125, 150, 175, 200};
    NSScreen *       screen      = view_of(ui).window.screen;
    NSMenu *         menu        = [[NSMenu alloc] initWithTitle:@""];
    id               target      = new_target();
    int              now         = qu_zoom(ui);

    screen                = (screen != nil) ? screen : [NSScreen mainScreen];
    menu.autoenablesItems = NO;

    for (size_t i = 0; i < (sizeof(kPercents) / sizeof(kPercents[0])); i++) {
        NSMenuItem * item = [menu addItemWithTitle:[NSString stringWithFormat:@"%d%%", kPercents[i]] action:@selector(choose:) keyEquivalent:@""];

        item.target  = target;
        item.tag     = kPercents[i];
        item.state   = (kPercents[i] == now) ? NSControlStateValueOn : NSControlStateValueOff;
        item.enabled = ((QU_WINDOW_W * kPercents[i] / 100.0) <= screen.visibleFrame.size.width)
                       && (((QU_WINDOW_H * kPercents[i] / 100.0) + 28.0) <= screen.visibleFrame.size.height);
    }

    dispatch_async(dispatch_get_main_queue(), ^{
        tTarget * chosen = synthlib_runtime_class_state(gTargetClass, target);

        chosen->chosen = 0;
#if defined (QU_TEST)
        qu_script_pick((__bridge void *)menu);
#else
        [menu popUpMenuPositioningItem:nil atLocation:[NSEvent mouseLocation] inView:nil];
#endif

        // the window may have gone meanwhile: gResize looks for it
        if ((chosen->chosen > 0) && (gResize != NULL) && !gResize(ui, QU_WINDOW_W * chosen->chosen / 100.0, QU_WINDOW_H * chosen->chosen / 100.0)) {
            NSBeep();
        }
    });
}

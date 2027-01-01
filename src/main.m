/*
 * QuPanel - the application.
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
// Notes: Docs/code-notes/main.md - "// notes §k" refers there.

#import <Cocoa/Cocoa.h>

#include "quApp.h"
#include "quDraw.h"
#include "quLog.h"
#include "quPlatform.h"
#include "synthlibUpdate.h"
#include "tooltip.h"

#if defined (QU_TEST)
#include "quScript.h"
#endif

#define APP_NAME    "QuPanel"

@interface QuAppDelegate : NSObject<NSApplicationDelegate, NSMenuItemValidation>
@property (strong) NSWindow * window;
@property (strong) NSTimer *  ticker;
@property (assign) void *     ui;
@property (strong) dispatch_source_t ending;
@end

static void * window_view(void * ui) {
    (void)ui;
    return (__bridge void *)((QuAppDelegate *)NSApp.delegate).window.contentView;
}

// The top left corner stays, unless that puts it off the screen
static bool resize_window(void * ui, double width, double height) {
    NSWindow * window = ((QuAppDelegate *)NSApp.delegate).window;
    NSRect     frame  = [window frameRectForContentRect:NSMakeRect(0, 0, width, height)];
    NSRect     screen = window.screen.visibleFrame;

    (void)ui;
    frame.origin.x = MAX(NSMinX(screen), MIN(NSMinX(window.frame), NSMaxX(screen) - frame.size.width));
    frame.origin.y = MAX(NSMinY(screen), MIN(NSMaxY(window.frame) - frame.size.height, NSMaxY(screen) - frame.size.height));
    [window setFrame:frame display:YES];
    return true;
}

@implementation QuAppDelegate

- (void)turnConnection:(id)sender {
    (void)sender;
    qu_app_turn_connection();
}

- (void)turnLock:(id)sender {
    (void)sender;
    qu_app_set_locked(!qu_link_locked(qu_link()));
}

- (void)findMixer:(id)sender {
    (void)sender;
    qu_ask_find();
}

- (void)askAddress:(id)sender {
    (void)sender;
    qu_ask_address();
}

- (void)readAgain:(id)sender {
    (void)sender;
    qu_link_read_again(qu_link());
}

- (void)saveSettings:(id)sender {
    (void)sender;
    qu_library_save();
}

- (void)zoomWindow:(id)sender {
    (void)sender;
    qu_choose_zoom(self.ui);
}

- (void)turnTooltips:(id)sender {
    (void)sender;
    qu_app_turn_tooltips();
}

- (void)turnLog:(id)sender {
    (void)sender;
    qu_turn_log();
}

- (void)showHelp:(id)sender {
    (void)sender;
    qu_show_help();
}

- (BOOL)validateMenuItem:(NSMenuItem *)item {
    if (item.action == @selector(turnConnection:)) {
        item.title = qu_app_connected_wanted() ? @"Disconnect" : @"Connect";
    } else if (item.action == @selector(turnLock:)) {
        item.title = qu_link_locked(qu_link()) ? @"Unlock: Allow Changes" : @"Lock: Look Only";
    } else if (item.action == @selector(turnTooltips:)) {
        item.state = tooltip_on() ? NSControlStateValueOn : NSControlStateValueOff;
    } else if (item.action == @selector(turnLog:)) {
        item.title = qu_log_on() ? @"Stop Debug Log" : @"Debug Log...";
    } else if ((item.action == @selector(readAgain:)) || (item.action == @selector(saveSettings:))) {
        return qu_link_state(qu_link()) == eQuLive;
    }
    return YES;
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    const tSynthLibPanel * panel = &gQuPanel;

    (void)notification;
    synthlib_update_use_native_dialogs();
#if defined (QU_TEST)
    bool                   ready = qu_app_start("QuPanelTest");

    qu_script_start();
    panel                          = qu_script_panel();
#else
    bool                   ready = qu_app_start(APP_NAME);
#endif
    self.ui                        = ready ? qu_window_new() : NULL;

    if (self.ui == NULL) {
        NSAlert * alert = [[NSAlert alloc] init];

        alert.messageText = @"QuPanel could not start: the Mac is out of memory.";
        [alert runModal];
        [NSApp terminate:nil];
        return;
    }
    self.window                    = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, QU_WINDOW_W, QU_WINDOW_H)
                                      styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable)
                                      backing:NSBackingStoreBuffered
                                      defer:NO];
    self.window.title              = @APP_NAME;
    self.window.contentAspectRatio = NSMakeSize(QU_WINDOW_W, QU_WINDOW_H);
    self.window.contentMinSize     = NSMakeSize(QU_WINDOW_W * 0.5, QU_WINDOW_H * 0.5);
    self.window.contentView        = (__bridge_transfer NSView *)synthlib_panel_view_create(panel, self.ui, QU_WINDOW_W, QU_WINDOW_H);
    qu_zoom_with(window_view, resize_window);
#if !defined (QU_TEST)
    [self.window center];
    [self.window setFrameAutosaveName:@"QuPanelWindow"];
#endif
    [self.window makeKeyAndOrderFront:nil];
    qu_app_shown(true);
    signal(SIGTERM, SIG_IGN);       // asked to end from outside: still a proper goodbye to the mixer
    self.ending                    = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, SIGTERM, 0, dispatch_get_main_queue());
    dispatch_source_set_event_handler(self.ending, ^{
        [NSApp terminate:nil];
    });
    dispatch_resume(self.ending);
#if defined (QU_TEST)
    self.ticker                    = [NSTimer scheduledTimerWithTimeInterval:0.05 repeats:YES block:^(NSTimer * timer) {
                                          (void)timer;
                                          qu_script_tick();
                                      }];
#else
    [NSApp activateIgnoringOtherApps:YES];
#endif
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    (void)sender;
    return YES;
}

- (void)applicationWillTerminate:(NSNotification *)notification {
    (void)notification;

    if (qu_link() != NULL) {
        qu_app_end();               // the mixer's one connection is let go at once
    }
}

@end

static NSMenu * add_menu(NSMenu * bar, NSString * title) {
    NSMenuItem * item = [[NSMenuItem alloc] init];
    NSMenu *     menu = [[NSMenu alloc] initWithTitle:title];

    item.submenu = menu;
    [bar addItem:item];
    return menu;
}

static void build_menu(void) {
    NSMenu * bar    = [[NSMenu alloc] init];
    NSMenu * app    = add_menu(bar, @"");
    NSMenu * mixer  = add_menu(bar, @"Mixer");
    NSMenu * window = add_menu(bar, @"Window");
    NSMenu * help   = add_menu(bar, @"Help");

    [app addItemWithTitle:@"About " APP_NAME action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
    [app addItem:[NSMenuItem separatorItem]];
    [app addItemWithTitle:@"Hide " APP_NAME action:@selector(hide:) keyEquivalent:@"h"];
    [app addItemWithTitle:@"Quit " APP_NAME action:@selector(terminate:) keyEquivalent:@"q"];
    [mixer addItemWithTitle:@"Disconnect" action:@selector(turnConnection:) keyEquivalent:@""];
    [mixer addItemWithTitle:@"Find Mixer" action:@selector(findMixer:) keyEquivalent:@""];
    [mixer addItemWithTitle:@"Address..." action:@selector(askAddress:) keyEquivalent:@""];
    [mixer addItemWithTitle:@"Read Everything Again" action:@selector(readAgain:) keyEquivalent:@""];
    [mixer addItem:[NSMenuItem separatorItem]];
    [mixer addItemWithTitle:@"Save Settings..." action:@selector(saveSettings:) keyEquivalent:@"s"];
    [mixer addItem:[NSMenuItem separatorItem]];
    [mixer addItemWithTitle:@"Unlock" action:@selector(turnLock:) keyEquivalent:@""];
    [window addItemWithTitle:@"Zoom Size..." action:@selector(zoomWindow:) keyEquivalent:@""];
    [window addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    [window addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
    [help addItemWithTitle:@"How It Works" action:@selector(showHelp:) keyEquivalent:@"?"];
    [help addItemWithTitle:@"Tooltips (?)" action:@selector(turnTooltips:) keyEquivalent:@""];
    [help addItemWithTitle:@"Debug Log..." action:@selector(turnLog:) keyEquivalent:@""];
    NSApp.mainMenu = bar;
}

int main(void) {
    @autoreleasepool {
        QuAppDelegate * delegate = [[QuAppDelegate alloc] init];

        [[NSApplication sharedApplication] setActivationPolicy:NSApplicationActivationPolicyRegular];
        build_menu();
        NSApp.delegate = delegate;
        [NSApp run];
    }
    return 0;
}

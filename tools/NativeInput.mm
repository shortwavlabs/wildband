// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
#import <AppKit/AppKit.h>
#include "NativeInput.h"
#include <string>

namespace native
{
static NSTimeInterval now() { return [[NSProcessInfo processInfo] systemUptime]; }
static NSEventModifierFlags flags (bool shift) { return shift ? NSEventModifierFlagShift : 0; }

void mouse (void* v, Mouse what, float x, float y, bool shift)
{
    NSView* view = (NSView*) v;
    static const NSEventType types[] = { NSEventTypeLeftMouseDown, NSEventTypeLeftMouseDragged, NSEventTypeLeftMouseUp, NSEventTypeMouseMoved };
    NSEvent* e = [NSEvent mouseEventWithType: types[what] location: [view convertPoint: NSMakePoint (x, y) toView: nil] modifierFlags: flags (shift)
                                   timestamp: now() windowNumber: view.window.windowNumber context: nil eventNumber: 0
                                  clickCount: what == move ? 0 : 1 pressure: what == down || what == drag ? 1.0f : 0.0f];
    [NSApp postEvent: (NSEvent* _Nonnull) e atStart: NO];
}
static void key (NSView* view, NSEventType type, unsigned short code, NSString* chars, NSEventModifierFlags f)
{
    NSEvent* e = [NSEvent keyEventWithType: type location: NSZeroPoint modifierFlags: f timestamp: now() windowNumber: view.window.windowNumber
                                   context: nil characters: chars charactersIgnoringModifiers: chars isARepeat: NO keyCode: code];
    [NSApp postEvent: (NSEvent* _Nonnull) e atStart: NO];
}
void shift (void* v, bool down) { key ((NSView*) v, NSEventTypeFlagsChanged, 56, @"", flags (down)); }      // kVK_Shift
void escape (void* v, bool shift)
{
    key ((NSView*) v, NSEventTypeKeyDown, 53, @"\x1b", flags (shift));      // kVK_Escape
    key ((NSView*) v, NSEventTypeKeyUp, 53, @"\x1b", flags (shift));
}
bool keyTarget (void* v) { NSView* view = (NSView*) v; return view.window.isKeyWindow && view.window.firstResponder == view; }
void keysToHost (void* v) { NSView* view = (NSView*) v; [view.window makeFirstResponder: view]; }
void activate() { [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular]; [NSApp activateIgnoringOtherApps: YES]; }
const char* responder (void* v)
{
    NSView* view = (NSView*) v;
    NSResponder* r = view.window.firstResponder;
    static std::string chain;
    chain = view.window.isKeyWindow ? "" : "(the window is not where keys go) ";
    if (r == view) return (chain += "the window's own view (the host's)").c_str();
    if ([r isKindOfClass: [NSView class]] && [(NSView*) r isDescendantOf: view])
    {
        chain += "a view inside it:";
        for (NSView* u = (NSView*) r; u != nil; u = u.superview) chain += std::string (" ") + NSStringFromClass ([u class]).UTF8String + (u == view ? "(host)" : "") + (u.acceptsFirstResponder ? "[first]" : "");
        return chain.c_str();
    }
    return (chain += "something else (the window itself)").c_str();
}
}

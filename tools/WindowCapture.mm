// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// The pixels of a window of this process, the hosted plug-in's own view included, as AppKit draws them into a bitmap
// (docs/p1/PLUGIN-UI.md). No screen recording: only this process's own window is drawn. Used by wildband_plugin_check.
#import <AppKit/AppKit.h>

#include <juce_gui_basics/juce_gui_basics.h>

int captureWindow (juce::Component& c, const juce::String& path);

/** Draws the window holding `c` into a PNG at `path`. Returns the number of distinct colours in it (sampled), or -1. */
int captureWindow (juce::Component& c, const juce::String& path)
{
    auto* peer = c.getPeer();
    if (peer == nullptr) return -1;
    NSView* view = (NSView*) peer->getNativeHandle();
    NSView* root = view.window.contentView != nil ? view.window.contentView.superview : view;
    if (root == nil) root = view;
    const NSRect bounds = root.bounds;
    NSBitmapImageRep* rep = [root bitmapImageRepForCachingDisplayInRect: bounds];
    if (rep == nil) return -1;
    [root cacheDisplayInRect: bounds toBitmapImageRep: rep];
    NSData* png = [rep representationUsingType: NSBitmapImageFileTypePNG properties: @{}];
    NSString* file = [NSString stringWithUTF8String: path.toRawUTF8()];
    if (png == nil || file == nil || ! [png writeToFile: file atomically: YES]) return -1;
    std::set<unsigned long> seen;
    for (NSInteger y = 0; y < rep.pixelsHigh; y += 4)
        for (NSInteger x = 0; x < rep.pixelsWide; x += 4)
        {
            NSUInteger p[4] = {};
            [rep getPixel: p atX: x y: y];
            seen.insert ((unsigned long) ((p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]));
        }
    return (int) seen.size();
}

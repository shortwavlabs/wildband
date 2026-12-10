// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
#import <AppKit/AppKit.h>
#include "KeyWatch.h"

#include <memory>

namespace wildband
{
void EscapeWatch::arm (std::function<bool()> use)
{
    disarm();
    auto f = std::make_shared<std::function<bool()>> (std::move (use));
    monitor = (void*) CFBridgingRetain ([NSEvent addLocalMonitorForEventsMatchingMask: NSEventMaskKeyDown handler: ^NSEvent* _Nullable (NSEvent* e) {
        return e.keyCode == 53 && (*f)() ? nil : e;      // kVK_Escape, used: nobody else sees it
    }]);
}
void EscapeWatch::disarm()
{
    if (monitor == nullptr) return;
    [NSEvent removeMonitor: (id) CFBridgingRelease (monitor)];
    monitor = nullptr;
}
}

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// AppKit events for the window checks (A63): made as the window server makes them and handed to NSApplication, so the
// window, its first responder and JUCE's view take them as they take the real mouse and keyboard's: posted to the queue, so
// they reach the run loop, and any event monitor, as the hardware's do; pump the message loop after each. The modifier flags
// travel in the events, as they do from the hardware; nothing sets JUCE's modifier state directly. The real pointer does
// not move and no other application receives them. Not covered: the window server itself, and a host's own key routing.
#pragma once

namespace native
{
enum Mouse { down, drag, up, move };
/** A left-button event at (x, y) in the view's coordinates (JUCE's: from its top-left) */
void mouse (void* nsView, Mouse what, float x, float y, bool shift);
/** Shift pressed or released: the flags-changed event a keyboard sends */
void shift (void* nsView, bool down);
/** Escape pressed and released, with Shift's flag as given */
void escape (void* nsView, bool shift = false);
/** Whether the view's window is the key window and the view its first responder: where key events go */
bool keyTarget (void* nsView);
const char* responder (void* nsView);
void activate();
/** A diagnostic (A65), off unless asked: every event this process dispatches, written to `path` with the fields that tell
    an event posted here from one the system sent (its source process, its event number, the buttons really held) */
/** A66: counts, from now on, the mouse and key events dispatched to this process that it did not post itself (the
    physical mouse or keyboard). A run of posted gestures crossed by one is interrupted, and inconclusive (D19) */
void watch();
long foreign();
void trace (const char* path);
void traceMark (const char* text);
bool tracing();
void keysToHost (void* nsView);      // the window's own view takes the keyboard, as a host that keeps it      // a console check: an ordinary application, in front, so its windows can take keys      // where the window sends keys now
}

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// Escape for the patch field's gestures, wherever the keyboard is (A63): from the press to the release only. A key reaches
// the field only while its view holds the keyboard, and a host may keep it in its own view or window while the plug-in's
// field is dragged. macOS: a local event monitor, which sees a key before the window it goes to; it takes Escape only when
// `use` says it was used (a gesture cancelled), and nothing else, ever.
#pragma once

#include <functional>

namespace wildband
{
class EscapeWatch
{
public:
    EscapeWatch() = default;
    EscapeWatch (const EscapeWatch&) = delete;
    EscapeWatch& operator= (const EscapeWatch&) = delete;
    ~EscapeWatch() { disarm(); }
#if defined (__APPLE__)
    void arm (std::function<bool()> use);
    void disarm();
#else
    void arm (std::function<bool()>) {}      // elsewhere: the field's own keyPressed, as before
    void disarm() {}
#endif
private:
    void* monitor = nullptr;
};
}

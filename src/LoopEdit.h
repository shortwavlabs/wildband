// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// LOOP's waveform and splice editor (docs/p1/LOOP-EDITOR.md): what the audio thread shows the UI (LoopView, through a
// Mailbox), the queue that carries the UI's edits to it (LoopEdits), and the editor's geometry and gestures (LoopMap,
// markerNear, LoopGestures). No JUCE: the tests run without a window.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "Loop.h"

namespace wildband
{

/** The loop as the last callback left it. */
struct LoopView
{
    int state = 0;                                  // loop::State
    int count = 0, current = 0;                     // splices; the current one
    uint32_t revision = 0;                          // the splice list's, for the UI's edits
    size_t starts[loop::Splices::kMax + 1] {};      // each splice's start; starts[count] is the last one's end
    size_t used = 0, capacity = 0;                  // frames captured; the reel's capacity
    double playhead = 0.0;                          // frames
    float ratio = 0.0f;                             // the speed ratio, signed (reverse below 0); 0 in the dead zone
    bool plain = false;                             // N1's plain loop; otherwise grains
    int voices = 0;                                 // grains: how many may sound
    double grain[loop::Loop::kVoices] {};           // each grain's position (frames)
    float window[loop::Loop::kVoices] {};           // and its window, 0 when silent
};

/** The UI's edits to the audio thread: one producer (the UI), one consumer (the callback), a fixed array, wait-free. */
class LoopEdits
{
public:
    static constexpr uint32_t kSize = 32;

    /** Producer only: false when full (the edit is dropped). */
    bool push (const loop::Edit& e) noexcept
    {
        const uint32_t h = head.load (std::memory_order_relaxed);
        if (h - tail.load (std::memory_order_acquire) == kSize)
            return false;
        items[h % kSize] = e;
        head.store (h + 1, std::memory_order_release);
        return true;
    }
    /** Consumer only: the oldest edit, left in the queue. */
    bool peek (loop::Edit& e) const noexcept
    {
        const uint32_t t = tail.load (std::memory_order_relaxed);
        if (head.load (std::memory_order_acquire) == t)
            return false;
        e = items[t % kSize];
        return true;
    }
    /** Consumer only, after peek. */
    void pop() noexcept { tail.store (tail.load (std::memory_order_relaxed) + 1, std::memory_order_release); }

private:
    std::array<loop::Edit, kSize> items {};
    std::atomic<uint32_t> head { 0 }, tail { 0 };
};

/** Frames to pixels across the captured length, and back. */
struct LoopMap
{
    float x0 = 0.0f, width = 1.0f;
    size_t frames = 0;

    float x (double frame) const noexcept { return frames == 0 ? x0 : x0 + width * (float) (frame / (double) frames); }
    /** The frame under a pixel, clamped to the loop. */
    size_t frame (float px) const noexcept
    {
        if (frames == 0 || ! (width > 0.0f))
            return 0;
        const double u = std::clamp ((double) (px - x0) / (double) width, 0.0, 1.0);
        return std::min (frames - 1, (size_t) (u * (double) frames));
    }
};

/** The marker (a splice's start; the loop's start is none) nearest a pixel, within reach; or -1. */
inline int markerNear (const LoopView& v, const LoopMap& m, float px, float reach) noexcept
{
    int best = -1;
    for (int i = 1; i < v.count; ++i)
    {
        const float d = std::fabs (m.x ((double) v.starts[i]) - px);
        if (d <= reach)
        {
            reach = d;
            best = i;
        }
    }
    return best;
}

/** The editor's mouse (LOOP-EDITOR.md, section 2): a click selects the splice there; a double-click adds a marker; a drag
    moves a marker, on release; alt-click or right-click on a marker removes it. Each returns the edit to send, if any, for
    the snapshot it was made on. Nothing while EMPTY or CAPTURING. */
class LoopGestures
{
public:
    static constexpr float kReach = 5.0f, kDrag = 3.0f;      // pixels

    std::optional<loop::Edit> down (const LoopView& v, const LoopMap& m, float px, bool remove) noexcept
    {
        dragging_ = -1;
        moved_ = false;
        consumed_ = remove || ! editable (v);
        downX_ = x_ = px;
        const int k = editable (v) ? markerNear (v, m, px, kReach) : -1;
        if (remove)
            return k > 0 ? std::optional<loop::Edit> (loop::Edit { loop::Edit::remove, v.starts[k], 0, v.revision }) : std::nullopt;
        if (k > 0)
        {
            dragging_ = k;
            from_ = v.starts[k];
        }
        return std::nullopt;
    }
    void drag (float px) noexcept
    {
        x_ = px;
        if (dragging_ > 0 && std::fabs (px - downX_) >= kDrag)
            moved_ = true;
    }
    /** clicks: the release's click count (a double-click's second release does nothing more). */
    std::optional<loop::Edit> up (const LoopView& v, const LoopMap& m, float px, int clicks) noexcept
    {
        const bool move = dragging_ > 0 && moved_, skip = consumed_ || clicks > 1 || ! editable (v);
        dragging_ = -1;
        moved_ = consumed_ = false;
        if (skip)
            return std::nullopt;
        if (move)
            return loop::Edit { loop::Edit::move, from_, m.frame (px), v.revision };
        return loop::Edit { loop::Edit::select, m.frame (px), 0, v.revision };
    }
    std::optional<loop::Edit> doubleClick (const LoopView& v, const LoopMap& m, float px) const noexcept
    {
        if (! editable (v))
            return std::nullopt;
        return loop::Edit { loop::Edit::add, m.frame (px), 0, v.revision };
    }
    /** Where a dragged marker is going (pixels); negative when none is. */
    float dragX() const noexcept { return dragging_ > 0 && moved_ ? x_ : -1.0f; }
    /** The marker being dragged, or -1. */
    int dragged() const noexcept { return dragging_ > 0 && moved_ ? dragging_ : -1; }

private:
    static bool editable (const LoopView& v) noexcept { return v.used > 0 && (v.state == (int) loop::State::playing || v.state == (int) loop::State::stopped); }
    int dragging_ = -1;
    size_t from_ = 0;
    float downX_ = 0.0f, x_ = 0.0f;
    bool moved_ = false, consumed_ = false;
};

} // namespace wildband

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// Two Rings engines at 48 kHz, so that changing the model does not cut what is ringing (docs/p1/RINGS-PRODUCTION-PLAN.md, section 8):
// upstream clears its resonators when the model changes. The new model starts on the resting engine, the excitation crosses over in
// 10 ms, and the old engine rings out with nothing coming in, following the controls, until it is 60 dB down. After 8 s, if it is still
// above that, it is faded over 1 s. A switch during a ring-out fades the older tail over 20 ms first: there is at most one tail.
// 24 samples late, like one engine. No allocation after construction.
#pragma once

#include "RingsVoice.h"

namespace wildband
{

class RingsModels
{
public:
    using Params = RingsVoice::Params;
    static constexpr int kCross = 480, kRoom = 960, kLongest = 8 * 48000, kFarewell = 48000;       // 10 ms, 20 ms, 8 s, 1 s

    void reset() noexcept
    {
        for (auto& v : voice) v.reset();
        model[0] = model[1] = -1;
        level[0] = level[1] = 0.0f;
        now = cross = 0;
        tail = kNone;
    }
    void process (float input, float& left, float& right, const Params& p) noexcept
    {
        const int wanted = std::min (2, std::max (0, p.model));
        if (model[now] < 0) model[now] = wanted;                            // the first sample: nothing to leave
        if (wanted != model[now])
        {
            if (tail == kRinging) fade (kRoom);                             // an older tail: make room for this one
            else if (tail == kFading && fadeLength > kRoom) fade (kRoom);
            else if (tail == kNone) { now = 1 - now; model[now] = wanted; level[now] = 0.0f; atSwitch = level[1 - now]; tail = kRinging; age = 0; cross = kCross; gain = 1.0f; }
        }
        float into = input, out = 0.0f;                                     // what excites the model in use, and the one left
        if (cross > 0) { const float e = 0.5f * (1.0f + std::cos (kPi48 * (float) cross / kCross)); into = e * input; out = (1.0f - e) * input; --cross; }
        run (now, into, left, right, p);
        if (tail == kNone) return;

        const int old = 1 - now;
        float l, r;
        run (old, out, l, r, p);
        ++age;
        if (tail == kRinging && cross == 0 && level[old] < std::max (1.0e-6f * atSwitch, 1.0e-12f)) fade (kRoom);
        else if (tail == kRinging && age >= kLongest) fade (kFarewell);
        float g = gain;
        if (tail == kFading)
        {
            g = fadeFrom * 0.5f * (1.0f + std::cos (kPi48 * (float) ++fadeAt / (float) fadeLength));
            gain = g;
        }
        left += g * l;
        right += g * r;
        if (tail == kFading && fadeAt >= fadeLength) { voice[old].reset(); model[old] = -1; tail = kNone; }
    }

private:
    static constexpr float kPi48 = 3.14159265358979f;
    enum Tail : int { kNone, kRinging, kFading };
    void run (int v, float x, float& l, float& r, const Params& p) noexcept
    {
        Params own = p;
        own.model = model[v];
        if (v == now) struck[v] = p.hits; else own.hits = struck[v];        // a tail is not plucked
        voice[v].process (x, l, r, own);
        level[v] += 2.1e-4f * (l * l + r * r - level[v]);                   // mean square over about 100 ms
    }
    void fade (int samples) noexcept { tail = kFading; fadeFrom = gain; fadeAt = 0; fadeLength = samples; }

    RingsVoice voice[2];
    int model[2] = { -1, -1 };
    float level[2] = {};
    int struck[2] = {};
    int now = 0, cross = 0, age = 0, fadeAt = 0, fadeLength = 0;
    float atSwitch = 0, gain = 1, fadeFrom = 1;
    Tail tail = kNone;
};

} // namespace wildband

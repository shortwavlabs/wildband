// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// Rings at its native 48 kHz, at any device rate (docs/p1/RINGS-PRODUCTION-PLAN.md, section 3): one sample in, one stereo sample
// out, always latency() samples later. At 48 kHz there is no resampler and the output is upstream's, 24 samples late. Elsewhere the
// input and the output go through linear-phase resamplers. The latency is a whole number of device samples and depends only on
// the device rate. Everything is scheduled per sample, so host block sizes do not matter. No allocation after prepare.
#pragma once

#include <utility>

#include "Resampler.h"
#include "RingsModels.h"

namespace wildband
{

class RingsPath
{
public:
    static constexpr int kRate = 48000;
    using Params = RingsVoice::Params;

    void prepare (double sampleRate)
    {
        rate = std::max (8000, (int) std::lround (sampleRate));
        direct = rate == kRate;
        if (direct) { late = RingsVoice::kBlock; reset(); return; }
        in.prepare (rate, kRate);
        out.prepare (kRate, rate);
        // Device sample n makes 48 kHz input m available once n >= floor (m * rate / 48000) + in.half(); m completes output m - 24
        // of Rings; and device output k needs Rings' output floor (k * 48000 / rate) + out.half(). So this many samples late, the
        // next output is always there (checked at every rate: RP-04).
        told.assign ((size_t) in.half(), {});
        late = (int) (((int64_t) (out.half() + RingsVoice::kBlock) * rate) / kRate) + in.half();
        reset();
    }
    void reset() noexcept
    {
        voice.reset();
        if (! direct) { in.reset(); out.reset(); }
        empty = RingsVoice::kBlock;
        toldAt = 0;
        wait = late;
    }
    int latency() const noexcept { return late; }

    void process (float input, float& left, float& right, const Params& p) noexcept
    {
        if (direct) { voice.process (input, left, right, p); return; }
        in.push ({ std::isfinite (input) ? input : 0.0f });
        // the input converter holds in.half() samples back, so what is said of them now is heard with the audio it was said of
        const Params then = std::exchange (told[(size_t) toldAt], p);
        if (++toldAt == (int) told.size()) toldAt = 0;
        while (in.ready())
        {
            float l, r;
            voice.process (in.next()[0], l, r, then);
            if (empty > 0) { --empty; continue; }            // the 24 samples before its first block: `late` already contains them
           #ifdef WILDBAND_TEST_TAP
            WILDBAND_TEST_TAP::native (l, r);
           #endif
            out.push ({ l, r });
        }
        left = right = 0.0f;
        if (wait > 0) { --wait; return; }
        if (! out.ready()) { ++starved; return; }            // cannot happen; the gates look at the count
        const auto y = out.next();
        left = y[0];
        right = y[1];
       #ifdef WILDBAND_TEST_TAP
        WILDBAND_TEST_TAP::device (left, right);      // RP-21 gates only (tests/RingsTests.cpp): records, or replaces, what leaves the converters
       #endif
    }

private:
    RingsModels voice;
    Resampler<1> in;
    Resampler<2> out;
    std::vector<Params> told;
    int toldAt = 0;
    int rate = kRate, late = RingsVoice::kBlock, empty = 0, wait = 0, starved = 0;
    bool direct = true;
};

} // namespace wildband

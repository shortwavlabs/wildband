// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Stephane P. Pericat
//
// DRIFT DQ-01 (docs/p2/DRIFT-AUDIT.md): the port's core against the ORIGINAL, step for step, bit for bit. The original
// (Tapestry's Drift, src/dsp/generated/drift_core.cpp at 48517c8, Vult's output of src/dsp/vult/drift_core.vult) is
// compiled in place from its own repository (CMake -DTAPESTRY_DIR), in this same binary and with the same flags
// (-ffp-contract=off; the port turns contraction off itself). Nothing of it is in this repository. ctest:
// wildband_drift_reference, only when TAPESTRY_DIR is given.
// Each comparison is of the four values the original returns (random, mixed, output, activity), by their bits, and of
// where its segments begin (its phase wraps) against the port's event (D10). Inputs are finite, as the instrument's are.
#include "dsp/generated/drift_core.h"      // the original, from TAPESTRY_DIR
#include "../src/Drift.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>
#include <string>

namespace
{
int checks = 0, failures = 0;
void check (bool ok, const std::string& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.c_str()); std::fflush (stdout); }

struct In { float speed, range, offset, input, mix, connected; };

/** The original's context as its first call leaves it, but for the seed: its own initialisation (drift_core.cpp,
    `if (bool_not (_ctx.initialized))`), written out, with `seed` in place of 0.374151 */
void originalSeeded (Drift_core__ctx_type_7& o, float seed, const In& first)
{
    Drift_core_process_init (o);
    auto clip = [] (float x, float lo, float hi) { return Drift_core_clip (x, lo, hi); };
    o.initialized = true;
    o.seed = seed; o.phase = 0.0f; o.segmentStart = -0.21f; o.segmentTarget = 0.34f; o.segmentBend = 0.0f;
    o.amp = 0.82f; o.targetAmp = 0.82f; o.jitter = 0.0f; o.jitterTarget = 0.0f; o.jitterTimer = 0.08f; o.glitchEnv = 0.0f;
    o.interferencePhase = 0.173f;
    o.speedSmooth = clip (first.speed, 0.0f, 1.0f); o.rangeSmooth = clip (first.range, 0.0f, 1.0f);
    o.offsetSmooth = clip (first.offset, 0.0f, 1.0f); o.mixSmooth = clip (first.mix, -1.0f, 1.0f);
}

struct Tally { long long steps = 0, segments = 0, differ = 0, eventsDiffer = 0; };

/** One run: `next` gives each step's inputs. The original's first step initialises it (seed 0.374151), unless a seed is
    given, when it starts as originalSeeded() leaves it and the port restarts from that seed */
template <typename Next> Tally run (double rate, long long steps, Next next, bool seeded = false, float seed = 0.0f)
{
    Tally t;
    Drift_core__ctx_type_7 o;
    Drift_core_process_init (o);
    drift::Core p;
    In in = next (0);
    if (seeded) { originalSeeded (o, seed, in); p.restart (seed); }
    for (long long i = 0; i < steps; ++i)
    {
        if (i > 0) in = next (i);
        const float before = o.phase;
        Drift_core_process (o, in.speed, in.range, in.offset, in.input, in.mix, in.connected, (float) rate);
        p.process (in.speed, in.range, in.offset, in.input, in.mix, in.connected, (float) rate);
        const bool wrapped = o.phase < before;      // a new segment: the phase wrapped (it only ever moves up otherwise)
        t.segments += wrapped;
        t.differ += std::bit_cast<uint32_t> (o.process_ret_0) != std::bit_cast<uint32_t> (p.random)
                  || std::bit_cast<uint32_t> (o.process_ret_1) != std::bit_cast<uint32_t> (p.mixed)
                  || std::bit_cast<uint32_t> (o.process_ret_2) != std::bit_cast<uint32_t> (p.output)
                  || std::bit_cast<uint32_t> (o.process_ret_3) != std::bit_cast<uint32_t> (p.activity);
        t.eventsDiffer += wrapped != p.wrapped;
        ++t.steps;
    }
    return t;
}

std::string describe (const Tally& t) { return std::to_string (t.steps) + " steps, " + std::to_string (t.segments) + " segments: " + std::to_string (t.differ) + " differ, "
                                               + std::to_string (t.eventsDiffer) + " events differ"; }
} // namespace

int main()
{
    std::printf ("DRIFT DQ-01: the port's core against Tapestry's Drift as written (48517c8), bit for bit\n");
    // the instrument's control rates (fs / 16) at 44.1, 48, 96 and 192 kHz, the original's own rate in Rack at 48 kHz, and
    // the core's lowest (it clips the rate at 1000 Hz)
    const double rates[] = { 44100.0 / 16.0, 48000.0 / 16.0, 96000.0 / 16.0, 192000.0 / 16.0, 48000.0, 1000.0 };
    for (double rate : rates)
    {
        const std::string at = " at " + std::to_string ((int) std::lround (rate)) + " Hz";
        const long long tenMinutes = (long long) (600.0 * rate);
        // (1) the original's own test setting: SPEED 1, RANGE 1, OFFSET centred, nothing in Signal B
        const Tally fast = run (rate, std::min (tenMinutes, 4000000LL), [] (long long) { return In { 1.0f, 1.0f, 0.5f, 0.0f, 0.0f, 0.0f }; });
        check (fast.differ == 0 && fast.eventsDiffer == 0 && fast.segments >= 300, "DQ-01 SPEED 1, RANGE 1" + at + ": " + describe (fast));
        // (2) its defaults (OFFSET 0.5, SPEED 0.38, RANGE 0.72, MIX 0)
        const Tally defaults = run (rate, std::min (tenMinutes, 4000000LL), [] (long long) { return In { 0.38f, 0.72f, 0.5f, 0.0f, 0.0f, 0.0f }; });
        check (defaults.differ == 0 && defaults.eventsDiffer == 0 && defaults.segments >= 5, "DQ-01 the original's defaults" + at + ": " + describe (defaults));
        // (3) every control and Signal B moving: a random walk, Signal B plugged and pulled, past its clip (+-1.4) and the controls' ranges
        std::mt19937 rng (12345u + (unsigned) rate);
        std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        In w { 0.5f, 0.5f, 0.5f, 0.0f, 0.0f, 0.0f };
        const Tally swept = run (rate, std::min (tenMinutes, 4000000LL), [&] (long long i)
        {
            auto walk = [&] (float& v, float lo, float hi, float step) { v = std::fmin (hi, std::fmax (lo, v + step * u (rng))); };
            walk (w.speed, -0.1f, 1.1f, 0.01f); walk (w.range, -0.1f, 1.1f, 0.01f); walk (w.offset, -0.1f, 1.1f, 0.01f); walk (w.mix, -1.1f, 1.1f, 0.02f);
            w.input = 1.6f * u (rng);
            if (i % 997 == 0) w.connected = w.connected > 0.5f ? 0.0f : 1.0f;
            return w;
        });
        check (swept.differ == 0 && swept.eventsDiffer == 0 && swept.segments >= 10, "DQ-01 every control and Signal B moving" + at + ": " + describe (swept));
        // (4) generator B's seed, and two others: the original's initialisation with only its seed replaced
        for (float seed : { drift::kSeedB, 0.0f, 0.999999f })
        {
            const Tally s = run (rate, std::min ((long long) (120.0 * rate), 1000000LL), [] (long long) { return In { 0.8f, 0.9f, 0.5f, 0.0f, 0.0f, 0.0f }; }, true, seed);
            check (s.differ == 0 && s.eventsDiffer == 0 && s.segments >= 30, "DQ-01 seed " + std::to_string (seed) + at + ": " + describe (s));
        }
    }
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Stephane P. Pericat
//
// DRIFT (docs/p2/DRIFT-AUDIT.md): the generator as the instrument plays it, with no engine. DQ-03, the original's five
// tests (src/tests/test_drift.cpp at 48517c8) re-typed: the same settings and durations, at the instrument's control rate
// at 48 kHz (3000 Hz), in the instrument's units (1 = the original's 5 V). DQ-04 to DQ-07: its event, C, the seed, and
// what its wrapper does with what is not finite. DQ-14: the original's range, +-10 V (A69). ctest: wildband_drift_tests
#include "../src/Drift.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

namespace
{
int checks = 0, failures = 0;
void check (bool ok, const std::string& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.c_str()); std::fflush (stdout); }
std::string f3 (double v) { char b[32]; std::snprintf (b, sizeof b, "%.3f", v); return b; }

constexpr float kRate = 48000.0f / 16.0f;      // the control rate at 48 kHz
drift::Controls centred() { drift::Controls k; k.offset = 0.5f; k.speed = 0.5f; k.range = 0.72f; k.mix = 0.0f; return k; }      // the original tests' centredControls()
} // namespace

int main()
{
    std::printf ("DRIFT: the generator (DQ-03 to DQ-07, DQ-14)\n");
    // ---- DQ-03, the original's five tests
    {
        drift::Controls up = centred(), down = centred();
        up.range = 0.0f; up.offset = 1.0f; down.range = 0.0f; down.offset = 0.0f;
        drift::Generator a, b;
        a.process (up, 0.0f, false, kRate); b.process (down, 0.0f, false, kRate);
        check (a.out == 1.0f && b.out == -1.0f, "DQ-03 (1, the original's offset and range test) RANGE 0, OFFSET at each end: " + f3 (a.out) + " and " + f3 (b.out) + " (the original's +5 V and -5 V: +1 and -1)");
    }
    {
        drift::Controls plus = centred(), minus = centred();
        plus.range = 1.0f; plus.mix = 1.0f; minus.range = 1.0f; minus.mix = -1.0f;
        drift::Generator a, b;
        a.process (plus, 1.0f, true, kRate); b.process (minus, 1.0f, true, kRate);
        check (std::abs (a.out - 1.0f) <= 0.0002f && std::abs (b.out + 1.0f) <= 0.0002f,
               "DQ-03 (2, Signal B's attenuverter) Signal B at +1 (5 V), MIX at each end, RANGE 1: " + f3 (a.out) + " and " + f3 (b.out) + " (the original's +-5 V within 1 mV: +-1 within 0.0002)");
    }
    {
        drift::Controls k = centred();
        k.speed = 1.0f; k.range = 1.0f;
        drift::Generator g;
        float lo = 100.0f, hi = -100.0f;
        bool bounded = true;
        for (int i = 0; i < 96000 / 16; ++i)
        {
            g.process (k, 0.0f, false, kRate);
            lo = std::min (lo, g.out); hi = std::max (hi, g.out);
            bounded = bounded && std::isfinite (g.out) && g.out >= -2.0002f && g.out <= 2.0002f;
        }
        check (bounded && hi - lo > 0.6f, "DQ-03 (3, moves and stays bounded) SPEED 1, RANGE 1, 2 s: within the original's +-10.001 V (+-2.0002), every value finite; it spans " + f3 (hi - lo) + " (the original's more than 3 V: 0.6)");
    }
    {
        drift::Controls k = centred();
        k.speed = 1.0f; k.range = 1.0f;
        drift::Generator g;
        float most = 0.0f;
        for (int i = 0; i < 192000 / 16; ++i) { g.process (k, 0.0f, false, kRate); most = std::max (most, g.core.activity); }
        check (most > 0.03f, "DQ-03 (4, activity) SPEED 1, RANGE 1, 4 s: its activity reaches " + f3 (most) + " (more than 0.03; the instrument has no activity output, C3.4)");
    }
    {
        drift::Controls k = centred();
        drift::Generator g;
        bool ok = true;
        for (int i = 0; i < 60000 / 16; ++i)
        {
            const float t = (float) i / kRate;
            k.offset = 0.5f + 0.5f * std::sin (t * 1.7f);
            k.speed = 0.5f + 0.5f * std::sin (t * 2.3f + 0.2f);
            k.range = 0.5f + 0.5f * std::sin (t * 3.1f + 0.7f);
            k.mix = std::sin (t * 4.9f);
            g.process (k, 2.0f * std::sin (t * 8.0f), true, kRate);      // the original's 10 V: 2
            ok = ok && std::isfinite (g.out) && std::isfinite (g.core.random) && std::isfinite (g.core.mixed) && g.out >= -2.0002f && g.out <= 2.0002f;
        }
        check (ok, "DQ-03 (5, extreme controls) every control and Signal B swept, 1.25 s: every value finite, the output within the original's +-10.001 V (+-2.0002)");
    }

    // ---- DQ-04, the event (D10): one control interval at each new segment, as often as SPEED's law says
    for (const auto& [speed, seconds, expected] : { std::tuple { 1.0f, 60.0f, 0.01 * std::exp (6.39692965522) }, std::tuple { 0.5f, 600.0f, 0.01 * std::exp (6.39692965522 * 0.5) },
                                                    std::tuple { 0.0f, 60.0f, 0.01 } })
    {
        drift::Controls k = centred();
        k.speed = speed;
        drift::Generator g;
        int events = 0, wraps = 0;
        bool single = true, last = false;
        for (int i = 0; i < (int) (seconds * kRate); ++i)
        {
            const float phase = g.core.phase;
            g.process (k, 0.0f, false, kRate);
            wraps += g.core.phase < phase;
            events += g.event;
            single = single && ! (last && g.event);      // never two intervals in a row at these rates
            last = g.event;
        }
        const int floorCount = (int) std::floor (expected * seconds);
        check (events == wraps && events >= floorCount - 1 && events <= floorCount && single,
               "DQ-04 SPEED " + f3 (speed) + ", " + f3 (seconds) + " s: " + std::to_string (events) + " events, one at each of its " + std::to_string (wraps) + " new segments ("
               + f3 (expected) + " Hz by the original's law: " + std::to_string (floorCount) + " or one fewer), each one interval long");
    }

    // ---- DQ-14, the original's range (the owner, A68's review): A and B are the core's output, 1 = 5 V, never clipped
    // short of the original's +-10 V. RANGE 1 with OFFSET off-centre takes it past 5 V on that side
    for (const float offset : { 0.85f, 0.15f })
    {
        drift::Controls k = centred();
        k.speed = 0.9f; k.range = 1.0f; k.offset = offset;
        drift::Generator g;
        int differ = 0, beyond = 0, n = 0;
        float most = 0.0f;
        for (int i = 0; i < (int) (120.0f * kRate); ++i, ++n)
        {
            g.process (k, 0.0f, false, kRate);
            differ += g.out != g.core.output;
            beyond += std::abs (g.out) > 1.0f;
            most = std::max (most, std::abs (g.out));
        }
        check (differ == 0 && beyond > 0 && most <= 2.0f, "DQ-14 RANGE 1, OFFSET " + f3 (offset) + ", 120 s: the output is the core's at every interval (" + std::to_string (differ) + " differ), past 5 V (1) in "
                                                             + std::to_string (beyond) + " of " + std::to_string (n) + " intervals, |out| at most " + f3 (most) + " (the original's 10 V: 2)");
    }

    // ---- DQ-05, C (D5): (A + B) / sqrt 2, clamped to -1 .. +1; uncorrelated, correlated and cross-modulated
    {
        bool formula = true;
        for (float a = -2.0f; a <= 2.0f; a += 0.125f)
            for (float b = -2.0f; b <= 2.0f; b += 0.125f)
                formula = formula && drift::normalizedSum (a, b) == std::clamp ((a + b) / std::sqrt (2.0f), -1.0f, 1.0f);
        check (formula, "DQ-05 C is (A + B) / sqrt 2, clamped to -1 .. +1, at each of 1089 pairs over the original's +-2");
        auto rms = [] (const std::vector<float>& v) { double s = 0; for (float x : v) s += (double) x * x; return std::sqrt (s / (double) v.size()); };
        drift::Controls k = centred();
        k.speed = 0.9f; k.range = 0.8f;
        // uncorrelated: A and B from their own seeds
        {
            drift::Generator a (drift::kSeedA), b (drift::kSeedB);
            std::vector<float> va, vb, vc;
            for (int i = 0; i < (int) (300.0f * kRate); ++i)
            {
                a.process (k, 0.0f, false, kRate); b.process (k, 0.0f, false, kRate);
                va.push_back (a.out); vb.push_back (b.out); vc.push_back (drift::normalizedSum (a.out, b.out));
            }
            const double ra = rms (va), rb = rms (vb), rc = rms (vc);
            check (rc > 0.8 * std::min (ra, rb) && rc < 1.25 * std::max (ra, rb),
                   "DQ-05 A and B uncorrelated (their own seeds), 300 s: C's RMS " + f3 (rc) + " is about A's " + f3 (ra) + " and B's " + f3 (rb) + " (within 0.8 to 1.25 times)");
        }
        // correlated: B takes A whole through Signal B (MIX 1, RANGE 1), so B is A and C would be A times sqrt 2: the clamp holds it
        {
            drift::Generator a (drift::kSeedA), b (drift::kSeedB);
            drift::Controls kb = k;
            kb.mix = 1.0f; kb.range = 1.0f;
            int clamped = 0, n = 0;
            float most = 0.0f;
            for (int i = 0; i < (int) (300.0f * kRate); ++i)
            {
                const float previous = a.out;      // one interval late, as the instrument reads it (C3.7)
                a.process (k, 0.0f, false, kRate); b.process (kb, previous, true, kRate);
                const float c = drift::normalizedSum (a.out, b.out);
                clamped += std::abs (c) == 1.0f; most = std::max (most, std::abs (c)); ++n;
            }
            check (most <= 1.0f && clamped > 0, "DQ-05 B fed A whole (correlated), 300 s: |C| at most " + f3 (most) + ", held at 1 in " + std::to_string (clamped) + " of " + std::to_string (n) + " intervals");
        }
        // cross-modulated: each modulates the other's SPEED and OFFSET, and its own RANGE, one interval late; 10 minutes
        {
            drift::Generator a (drift::kSeedA), b (drift::kSeedB);
            bool finite = true;
            float lo = 1.0f, hi = -1.0f;
            int eventsA = 0, eventsB = 0;
            for (int i = 0; i < (int) (600.0f * kRate); ++i)
            {
                const float pa = a.out, pb = b.out;
                drift::Controls ka = k, kb = k;
                ka.speed = std::clamp (k.speed + pb, 0.0f, 1.0f); ka.offset = std::clamp (k.offset + 0.5f * pb, 0.0f, 1.0f); ka.range = std::clamp (k.range + pa, 0.0f, 1.0f);
                kb.speed = std::clamp (k.speed + pa, 0.0f, 1.0f); kb.offset = std::clamp (k.offset + 0.5f * pa, 0.0f, 1.0f); kb.range = std::clamp (k.range + pb, 0.0f, 1.0f);
                a.process (ka, 0.0f, false, kRate); b.process (kb, 0.0f, false, kRate);
                const float c = drift::normalizedSum (a.out, b.out);
                finite = finite && std::isfinite (a.out) && std::isfinite (b.out) && std::abs (c) <= 1.0f;
                lo = std::min (lo, c); hi = std::max (hi, c);
                eventsA += a.event; eventsB += b.event;
            }
            check (finite && hi - lo > 0.5f && eventsA > 10 && eventsB > 10,
                   "DQ-05 A and B modulating each other's SPEED and OFFSET and their own RANGE, 600 s: every value finite and bounded; C spans " + f3 (hi - lo) + "; "
                   + std::to_string (eventsA) + " and " + std::to_string (eventsB) + " events");
        }
    }

    // ---- DQ-06, the seed (C3.8, D6): a restart from a seed replays its trajectory; A's and B's differ
    {
        drift::Controls k = centred();
        k.speed = 0.8f;
        auto take = [&] (drift::Generator& g, int n) { std::vector<float> v; for (int i = 0; i < n; ++i) { g.process (k, 0.0f, false, kRate); v.push_back (g.out); } return v; };
        drift::Generator a (drift::kSeedA), b (drift::kSeedB), c (0.25f);
        const auto first = take (a, 30000), other = take (b, 30000);
        take (a, 12345);
        a.restart (drift::kSeedA);
        const auto again = take (a, 30000);
        c.restart (drift::kSeedB);
        const auto fromB = take (c, 30000);
        check (first == again && fromB == other && first != other && a.seed == drift::kSeedA && drift::kSeedA == 0.374151f,
               "DQ-06 a restart from its seed replays 10 s exactly (A from 0.374151, the original's; B from its own, " + f3 (drift::kSeedB) + "); A's and B's differ");
    }

    // ---- DQ-07, what is not finite: the original's wrapper (drif-dsp.h) takes each control's default and 0 for Signal B
    {
        const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
        drift::Controls bad;
        bad.speed = nan; bad.range = inf; bad.offset = nan; bad.mix = -inf;
        drift::Generator g, d;
        bool same = true;
        for (int i = 0; i < 3000; ++i)
        {
            g.process (bad, nan, true, kRate);
            d.process (drift::Controls {}, 0.0f, true, kRate);      // the defaults: SPEED 0.38, RANGE 0.72, OFFSET 0.5, MIX 0
            same = same && g.out == d.out && std::isfinite (g.out);
        }
        check (same, "DQ-07 controls and Signal B not finite: each read as the original's wrapper reads it (its default; Signal B 0), 1 s identical to the defaults");
    }

    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

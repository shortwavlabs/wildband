// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Stephane P. Pericat
//
// KORUPT KQ-01 (docs/p1/KORUPT.md): the port, corrections off, against the ORIGINAL, sample for sample and bit for bit.
// The original is compiled in place from its own repository (CMake -DTAPESTRY_DIR, at 48517c8) with the VCV Rack SDK's
// headers (-DRACK_SDK_DIR), in this same binary and with the same flags (-ffp-contract=off; the port turns contraction
// off itself). Nothing of either is in this repository. ctest: wildband_korupt_reference, only when both are given.
// The comparison starts at the module's normalized input (its volts / 5): that division is the module's interface, not ported.
#include "dsp/korupt-dsp.h"          // the original, from TAPESTRY_DIR
#include <dsp/digital.hpp>           // Rack's SchmittTrigger, as the module uses it
#include "../src/Korupt.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace orig = ShortwavDSP;

/** The module's path for one channel (Korupt.cpp, process()), from its normalized input. */
struct Original
{
    orig::KoruptInputStage stage;
    orig::KoruptDSP core;
    rack::dsp::SchmittTrigger trigger;
    orig::KoruptConditionedInput conditioned;
    void prepare (float rate) { stage.setSampleRate (rate); core.setSampleRate (rate); }
    void reset() { stage.reset(); core.reset(); trigger.reset(); }
    orig::KoruptResult process (float x, const orig::KoruptParams& p)
    {
        conditioned = stage.process (rack::math::clamp (x, -1.5f, 1.5f));
        const auto event = trigger.processEvent (conditioned.comparator, -0.18f, 0.18f);
        return core.process (conditioned.audio, event == rack::dsp::SchmittTrigger::TRIGGERED, trigger.isHigh(), p);
    }
};

static uint32_t bits (float v) { uint32_t u; std::memcpy (&u, &v, 4); return u; }

struct Tally { long runs = 0, samples = 0, mismatchedRuns = 0, lockedSamples = 0, trackingOnSilence = 0; std::string first; };

/** One run: both from fresh construction, the same calls; every output compared every sample. */
static void run (Tally& t, const std::string& label, float rate, const std::vector<float>& x, const korupt::Params& kp,
                 bool resetFirst, bool prepareTwice, long resetAt)
{
    orig::KoruptParams op;
    op.level = kp.level; op.squareMix = kp.squareMix; op.oscillatorMix = kp.oscillatorMix; op.subharmonicMix = kp.subharmonicMix;
    op.rate = kp.rate; op.oscillatorProgram = kp.oscillatorProgram; op.oscillatorRoot = kp.oscillatorRoot;
    op.subharmonicProgram = kp.subharmonicProgram; op.subharmonicRoot = kp.subharmonicRoot; op.vibratoMode = kp.vibratoMode;
    auto o = std::make_unique<Original>();
    auto p = std::make_unique<korupt::Channel>();
    p->params = kp;
    o->prepare (rate); p->prepare (rate);
    if (prepareTwice) { o->prepare (rate); p->prepare (rate); }
    if (resetFirst) { o->reset(); p->reset(); }
    ++t.runs;
    for (long i = 0; i < (long) x.size(); ++i)
    {
        if (i == resetAt) { o->reset(); p->reset(); }
        const auto a = o->process (x[i], op);
        const auto b = p->process (x[i]);
        const float av[] = { a.mixed, a.square, a.oscillator, a.subharmonic, a.lock, a.tracking, a.glitch, o->conditioned.audio, o->conditioned.comparator, o->conditioned.envelope };
        const float bv[] = { b.mixed, b.square, b.oscillator, b.subharmonic, b.lock, b.tracking, b.glitch, p->conditioned.audio, p->conditioned.comparator, p->conditioned.envelope };
        ++t.samples;
        t.lockedSamples += a.lock > 0.f;
        t.trackingOnSilence += x[i] == 0.f && a.tracking > 0.5f;
        for (int k = 0; k < 10; ++k)
            if (bits (av[k]) != bits (bv[k]))
            {
                static const char* names[] = { "mixed", "square", "oscillator", "subharmonic", "lock", "tracking", "glitch", "stage audio", "stage comparator", "stage envelope" };
                if (t.first.empty()) { char m[300]; std::snprintf (m, sizeof (m), "%s: sample %ld, %s: original %.9g, port %.9g", label.c_str(), i, names[k], av[k], bv[k]); t.first = m; }
                ++t.mismatchedRuns;
                return;
            }
    }
}

int main()
{
    std::printf ("KORUPT KQ-01: the port (corrections off) against the original, bit for bit\n");
    const float rates[] = { 44100.f, 48000.f, 96000.f };
    Tally t;
    int gapChecked = 0;
    for (float fs : rates)
    {
        const long n = (long) fs;   // one second per fixture
        auto make = [&] (auto f) { std::vector<float> v ((size_t) n); for (long i = 0; i < n; ++i) v[(size_t) i] = f (i, (double) i / fs); return v; };
        auto silenceThenSine = [&] (float level, double hz) { return make ([=] (long, double s) { return s < 0.25 ? 0.f : level * (float) std::sin (2 * M_PI * hz * (s - 0.25)); }); };
        std::mt19937 rng (1234);
        std::uniform_real_distribution<float> uni (-1.f, 1.f);
        std::vector<float> noise ((size_t) n); for (auto& v : noise) v = 0.7f * uni (rng);
        const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
        // longer than the others: the root estimate ignores a period of two seconds or more, and only a gap exercises that
        std::vector<float> gap ((size_t) (3.5 * fs));
        for (size_t i = 0; i < gap.size(); ++i) { const double s = (double) i / fs; gap[i] = s < 0.5 ? 0.6f * (float) std::sin (2 * M_PI * 220 * s) : s < 3.0 ? 0.f : 0.6f * (float) std::sin (2 * M_PI * 330 * (s - 3.0)); }
        {   // the fixture does what it is for: the longest time between two of the trigger's rising edges, in the port
            korupt::Channel ch; korupt::Schmitt edges; ch.prepare (fs); ch.reset();
            long last = -1, longest = 0;
            for (size_t i = 0; i < gap.size(); ++i)
            {
                ch.process (gap[i]);
                if (edges.process (ch.conditioned.comparator, -0.18f, 0.18f) == korupt::Schmitt::Event::rose) { if (last >= 0) longest = std::max (longest, (long) i - last); last = (long) i; }
            }
            gapChecked += longest > 2 * (long) fs;
            std::printf ("  long-gap fixture at %.0f Hz: longest time between rising edges %.3f s\n", fs, longest / fs);
        }
        const std::vector<std::pair<std::string, std::vector<float>>> fixtures = {
            { "sine 55 Hz at 0.05", silenceThenSine (0.05f, 55) },
            { "sine 220 Hz at 0.5", silenceThenSine (0.5f, 220) },
            { "sine 1760 Hz at 1.2", silenceThenSine (1.2f, 1760) },
            { "sweep 20 Hz to 10 kHz", make ([] (long, double s) { return 0.5f * (float) std::sin (2 * M_PI * 20 * (std::pow (500.0, s) - 1) / std::log (500.0)); }) },
            { "white noise", noise },
            { "square 330 Hz", make ([] (long, double s) { return std::fmod (s * 330, 1.0) < 0.5 ? 0.7f : -0.7f; }) },
            { "burst then silence", make ([] (long, double s) { return s < 0.3 ? 0.8f * (float) std::sin (2 * M_PI * 220 * s) : 0.f; }) },
            { "hostile", make ([=] (long i, double s) { const float h[] = { 1e6f, -1e6f, nan, inf, -inf, 3.f }; return i % 997 < 6 ? h[i % 997] : 0.4f * (float) std::sin (2 * M_PI * 440 * s); }) },
            { "long gap: 0.5 s of 220 Hz, 2.5 s of silence, 0.5 s of 330 Hz", gap },
        };
        const auto& burst = fixtures[6].second;
        // A: the parameter grid on the burst
        for (int vib : { 0, 1 }) for (float rate : { 0.f, 0.35f, 0.65f, 1.f }) for (int op : { 0, 4, 7 }) for (int orr : { 0, 1, 2 }) for (int sp : { 0, 2, 7 }) for (int sr : { 0, 1 })
        {
            korupt::Params p; p.vibratoMode = vib; p.rate = rate; p.oscillatorProgram = op; p.oscillatorRoot = orr; p.subharmonicProgram = sp; p.subharmonicRoot = sr;
            run (t, "grid, burst", fs, burst, p, false, false, -1);
        }
        // B: every fixture, with defaults, corners, the mixes and LEVEL at their ends, out of range and NaN; fresh, reset first, prepare twice, reset in the middle
        std::vector<korupt::Params> sets (9);
        sets[1].vibratoMode = true; sets[1].rate = 1.f;
        sets[2].oscillatorProgram = 7; sets[2].oscillatorRoot = 2; sets[2].subharmonicProgram = 7; sets[2].subharmonicRoot = 1;
        sets[3].squareMix = sets[3].oscillatorMix = sets[3].subharmonicMix = 0.f; sets[3].level = 0.f;
        sets[4].squareMix = sets[4].oscillatorMix = sets[4].subharmonicMix = 1.f; sets[4].level = 1.f;
        sets[5].squareMix = -1.f; sets[5].oscillatorMix = 2.f; sets[5].subharmonicMix = 9.f; sets[5].level = 12.f; sets[5].rate = 5.f; sets[5].oscillatorProgram = 99; sets[5].oscillatorRoot = -3; sets[5].subharmonicProgram = -99; sets[5].subharmonicRoot = 7;
        sets[6].squareMix = sets[6].oscillatorMix = sets[6].subharmonicMix = sets[6].level = sets[6].rate = nan;
        sets[7].vibratoMode = true; sets[7].rate = 0.35f; sets[7].oscillatorProgram = 3;
        sets[8].rate = 1.f; sets[8].oscillatorRoot = 1; sets[8].subharmonicRoot = 1;
        for (const auto& f : fixtures)
            for (size_t s = 0; s < sets.size(); ++s)
            {
                const std::string label = f.first + ", set " + std::to_string (s);
                run (t, label, fs, f.second, sets[s], false, false, -1);
                run (t, label + ", reset first", fs, f.second, sets[s], true, false, -1);
                run (t, label + ", prepare twice", fs, f.second, sets[s], false, true, -1);
                run (t, label + ", reset in the middle", fs, f.second, sets[s], false, false, n / 2);
            }
    }
    std::printf ("  %ld runs, %ld samples at 44.1, 48 and 96 kHz; samples with lock > 0 in the original: %ld; silent input with tracking > 0.5: %ld\n",
                 t.runs, t.samples, t.lockedSamples, t.trackingOnSilence);
    std::printf ("  %s  the long-gap fixture holds a gap of more than two seconds between edges at every rate\n", gapChecked == 3 ? "pass" : "FAIL");
    const bool ok = t.mismatchedRuns == 0 && gapChecked == 3;
    std::printf ("  %s  KQ-01 every output and the stage's three, bit for bit: %ld of %ld runs differ%s%s\n", ok ? "pass" : "FAIL",
                 t.mismatchedRuns, t.runs, ok ? "" : "; first: ", t.first.c_str());
    std::printf ("2 checks, %d failed\n", (t.mismatchedRuns != 0) + (gapChecked != 3));
    return ok ? 0 : 1;
}

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// LOOP in the instrument (docs/p1/LOOP.md, section 4): the engine-level gates. ctest: wildband_loop_integration_tests.
// LI-01: EMPTY or STOPPED is the accepted instrument. The references are digests of every output sample, rendered by this
// test from the engine at f273d37 (KORUPT accepted, LOOP not yet in the engine) before LOOP's first edit to it, and
// committed with it: each render whole, the same with PANIC at T, and that render from T on. A loop that has sounded leaves
// its mark in the resonator, DISSOLVE and ROOM until PANIC clears them, so a loop that has sounded is held to the tail.
#include "../src/Engine.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <vector>

using namespace wildband;
using Buf = std::vector<float>;

static int checks = 0, failures = 0;
static void check (bool ok, const std::string& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.c_str()); }

static const double kRates[] = { 44100.0, 48000.0, 96000.0 };
constexpr int kRatesN = 3;
// KI-01's configurations (every model with every DISSOLVE place, then DRY and REFERENCE; ROOM off, then on), KORUPT off, then on
constexpr int kVoices = kNumModels * kNumDissolves + 2, kKiConfigs = 2 * kVoices, kConfigs = 2 * kKiConfigs;
constexpr int kBlock = 256;

static uint64_t fnv (uint64_t h, const float* x, size_t n)
{
    for (size_t i = 0; i < n; ++i) { uint32_t b; std::memcpy (&b, &x[i], 4); for (int k = 0; k < 4; ++k) { h ^= (b >> (8 * k)) & 0xffu; h *= 0x100000001b3ull; } }
    return h;
}
static uint64_t digest (const Buf& l, const Buf& r, size_t from) { return fnv (fnv (0xcbf29ce484222325ull, l.data() + from, l.size() - from), r.data() + from, r.size() - from); }

/** PANIC's sample: a block's first, about 3 s in. */
static size_t panicSample (double fs) { return (size_t) kBlock * (size_t) (3.0 * fs / kBlock); }

using Hook = std::function<void (size_t, Controls&, Engine&)>;
struct Render { Buf l, r; };

/** KI-01's render (6 s in blocks of 256, every knob moved every 0.1 to 0.5 s by a seeded script; with KORUPT on, its knobs
    too, from their own randomness, so KORUPT off is KI-01's render exactly). panic: PANIC at panicSample. otherRadio: a
    different radio before it. at: called before each block, given its first sample. */
static Render render (double fs, int config, bool panic, bool otherRadio = false, const Hook& at = {})
{
    const int ki = config % kKiConfigs;
    const bool korupt = config >= kKiConfigs;
    const int voice = ki % kVoices;
    const bool room = ki >= kVoices;
    const int model = voice < kNumModels * kNumDissolves ? voice / kNumDissolves : 0;
    const int place = voice < kNumModels * kNumDissolves ? voice % kNumDissolves : Controls::kPlayedDissolve;
    const Mode mode = voice == kVoices - 2 ? Mode::Dry : voice == kVoices - 1 ? Mode::Reference : Mode::Engine;
    const size_t n = (size_t) (fs * 6.0), t = panicSample (fs);
    Buf radio (n), local (n);
    Render out { Buf (n), Buf (n) };
    TestSource broadcast, test, other;
    broadcast.prepare (fs * 0.73); test.prepare (fs); other.prepare (fs * 0.61);
    for (size_t i = 0; i < n; ++i) { radio[i] = 1.6f * broadcast.next(); local[i] = test.next(); }
    if (otherRadio)
        for (size_t i = 0; i < t; ++i) radio[i] = 1.3f * other.next();
    Engine e;
    e.prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.model = model; c.dissolve = place; c.mode = mode;
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
    c.space = room ? 1 : 0;
    c.korupt = korupt ? 1 : 0;
    std::mt19937 g (7000u + (unsigned) ki), k (9000u + (unsigned) ki);
    auto u = [&] { return (float) (g() % 1000) / 999.0f; };
    size_t nextMove = 0;
    for (size_t s = 0; s < n;)
    {
        if (s >= nextMove)
        {
            c.p[g() % kNumParams] = u();
            c.p[kLevel] = std::max (0.35f, c.p[kLevel]);
            c.detune = g() % 3 == 0 ? u() : 0.0f;
            if (room) c.sp[g() % kNumSpaceParams] = u();
            if (korupt) c.kp[k() % kNumKoruptParams] = (float) (k() % 1000) / 999.0f;
            nextMove = s + (size_t) (fs * (0.1 + 0.4 * u()));
        }
        if (panic && s == t) e.panic();
        if (at) at (s, c, e);
        const int block = (int) std::min<size_t> (kBlock, n - s);
        e.process (radio.data() + s, radio.data() + s, local.data() + s, out.l.data() + s, out.r.data() + s, block, c);
        s += (size_t) block;
    }
    return out;
}

// Captured from f273d37's engine (`wildband_loop_integration_tests --print-digests`), before LOOP's first edit to it.
#include "LoopIntegrationDigests.inc"

static void emptyIsTheInstrument (bool print)      // LI-01, as far as it needs no LOOP: the references, and that PANIC forgets
{
    std::printf ("LI-01 the references: the engine before LOOP, whole, with PANIC at T, and from T on\n");
    if (print) std::printf ("// LI-01's references: [rate][config] for 44.1, 48 and 96 kHz; the configurations as render() numbers them\n");
    uint64_t plain[kRatesN][kConfigs], panic[kRatesN][kConfigs], tail[kRatesN][kConfigs];
    for (int ri = 0; ri < kRatesN; ++ri)
    {
        const double fs = kRates[ri];
        int audible = 0, same = 0;
        for (int config = 0; config < kConfigs; ++config)
        {
            const Render a = render (fs, config, false), b = render (fs, config, true);
            double e = 0, f = 0;
            const size_t t = panicSample (fs);
            for (size_t i = 0; i < a.l.size(); ++i) e += (double) a.l[i] * a.l[i] + (double) a.r[i] * a.r[i];
            for (size_t i = t; i < b.l.size(); ++i) f += (double) b.l[i] * b.l[i] + (double) b.r[i] * b.r[i];
            audible += 10.0 * std::log10 (e / (double) (2 * a.l.size()) + 1e-30) > -40.0 && 10.0 * std::log10 (f / (double) (2 * (b.l.size() - t)) + 1e-30) > -40.0;
            plain[ri][config] = digest (a.l, a.r, 0);
            panic[ri][config] = digest (b.l, b.r, 0);
            tail[ri][config] = digest (b.l, b.r, t);
            same += plain[ri][config] == kPlain[ri][config] && panic[ri][config] == kPanic[ri][config] && tail[ri][config] == kPanicTail[ri][config];
        }
        const std::string at = " at " + std::to_string ((int) fs) + " Hz";
        check (audible == kConfigs, "LI-01" + at + ": every render is audible (above -40 dB RMS), and after PANIC: " + std::to_string (audible) + " of " + std::to_string (kConfigs));
        check (same == kConfigs, "LI-01" + at + ": " + std::to_string (same) + " of " + std::to_string (kConfigs) + " renders (ROOM and KORUPT off and on) identical to the engine before LOOP, whole, with PANIC, and from PANIC on");
    }
    if (print)
        for (int set = 0; set < 3; ++set)
        {
            std::printf ("static const uint64_t %s[kRatesN][kConfigs] = {\n", set == 0 ? "kPlain" : set == 1 ? "kPanic" : "kPanicTail");
            for (int ri = 0; ri < kRatesN; ++ri)
            {
                std::printf ("    {");
                for (int config = 0; config < kConfigs; ++config)
                    std::printf ("%s 0x%016llxull,", config % 6 == 0 ? "\n        " : "", (unsigned long long) (set == 0 ? plain : set == 1 ? panic : tail)[ri][config]);
                std::printf (" },\n");
            }
            std::printf ("};\n");
        }

    // What the tail comparisons rest on: after PANIC nothing of before is heard. A different radio before T, the same after
    int forgets = 0, tried = 0;
    for (int config = 0; config < kConfigs; config += 5, ++tried)
    {
        const Render b = render (48000.0, config, true, true);
        forgets += digest (b.l, b.r, panicSample (48000.0)) == tail[1][config];
    }
    check (forgets == tried, "LI-01 PANIC forgets: with another radio before it, " + std::to_string (forgets) + " of " + std::to_string (tried) + " renders (every 5th, 48 kHz) identical from PANIC on");
}

int main (int argc, char** argv)
{
    const bool print = argc > 1 && std::string (argv[1]) == "--print-digests";
    std::printf ("LOOP in the instrument, docs/p1/LOOP.md section 4\n");
    emptyIsTheInstrument (print);
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

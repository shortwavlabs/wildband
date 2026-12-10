// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// LOOP in the instrument (docs/p1/LOOP.md, section 4): the engine-level gates (LI-01 to LI-04, LI-10, LP-04, and LQ-04's
// allocation gate in the engine). ctest: wildband_loop_integration_tests.
// LI-01: EMPTY or STOPPED is the accepted instrument. The references are digests of every output sample, rendered by this
// test from the engine at f273d37 (KORUPT accepted, LOOP not yet in the engine) before LOOP's first edit to it, and
// committed with it: each render whole, the same with PANIC at T, and that render from T on. A loop that has sounded leaves
// its mark in the resonator, DISSOLVE and ROOM until PANIC clears them, so a loop that has sounded is held to the tail.
#include "../src/Engine.h"
#include "D7Dump.h"      // D7's renders for the historical comparison (A57)
#include "Legacy.h"      // DISSOLVE's place and ROOM's switch of before, by migration (A51, section 16.2)

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <vector>

#include <pthread.h>

using namespace wildband;
using Buf = std::vector<float>;

static int checks = 0, failures = 0;
static void check (bool ok, const std::string& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.c_str()); }

// ---- allocation on the processing thread (malloc_logger, as in RoomSectionTests.cpp)
using MallocLogger = void (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
extern "C" MallocLogger* malloc_logger;
static std::atomic<int> allocs { 0 };
static pthread_t watched;
static void countAllocs (uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) { if ((type & 2) != 0 && pthread_equal (pthread_self(), watched)) ++allocs; }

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
    c.model = model; legacy (c, place, room ? 1 : 0); c.mode = mode;
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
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
// A58: the whole renders (kPlain) of the thirty-eight configurations that RD12's limit at 12 moves, re-baselined in a table of
// their own, kPlain kept (docs/p2/ROUTING.md section 16.10; R3 approved where measured: each render byte-identical to one A57
// measured rounding-level against f273d37's, docs/p2/evidence/A58-rebaseline.txt). kPanic and kPanicTail are not re-baselined:
// those renders were never measured against f273d37's. [rate][kRebaselinedA58's order]
static const int kRebaselinedA58[38] = { 1, 6, 11, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 33, 35, 40, 45, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 67 };
static const uint64_t kPlainA58[3][38] = {
    {
         0xa080bf2332df6549ull, 0xd1b0001c32f0d103ull, 0xe9e392de3b69feb6ull, 0x365d274d36748ea0ull, 0x7aa8b162474be99dull, 0x2b9631d81df69484ull,
         0xf5132fe2cc1d705cull, 0x660327ef7d54355full, 0x777413a7673cb092ull, 0xf49c7f619ae29195ull, 0xe5a65cce8ae1d7bbull, 0x4c7342962be5f5ffull,
         0x39aae6190cd08f18ull, 0xef00ec221467f3ecull, 0x9199e17b200904e4ull, 0x3fd8387f1cd1099bull, 0x81af8d8fdaf026feull, 0xf1e4dcc6d3e55ea5ull,
         0xd5f0b2ffc436ee3aull, 0xb35812fcc61d161dull, 0x3272c7cada606329ull, 0x70d6f5bad34e8a38ull, 0xef4b5b4423838f56ull, 0xce26757312c28684ull,
         0x89a2bfa0fec3e2dbull, 0x6d706227d06b227bull, 0x2d342cd6455e8952ull, 0x22130b697b996fe6ull, 0xb41aac1ec9675284ull, 0x46225c1f4d3a55dfull,
         0x472d396177dee8d8ull, 0xb021abe0f198b788ull, 0x9fb6917c485b46feull, 0x36e7a2b785e8fec1ull, 0x241100dd96d8d007ull, 0x6012eb53041151cdull,
         0x30786b065b233a20ull, 0x281f37eaf39497bbull, },
    {
         0xd86ba7e2cfc19106ull, 0x479030eca8e89ad3ull, 0x7d248aa11ea66e8aull, 0x26727a095e15ba4aull, 0x95b862f9ee49856full, 0xf0aad821424a92c4ull,
         0x672e0b6bb6a548eaull, 0x4e4820c0766db39bull, 0x1fc2d06c2c59ae22ull, 0x14ea61a9bffeb5c6ull, 0x1d4acfeb0aafe9edull, 0xc813e6819fe56baeull,
         0x44444372de07cd02ull, 0x75392ba66a170bb9ull, 0x54e9d43041b57aa3ull, 0xd59a9eff83b1fc22ull, 0xa1dd620d38b7b9ecull, 0xce41c6d7b0292cbdull,
         0xdd5c58e7996522d1ull, 0x50c466f692a16b7bull, 0x2f7844d84bb566e2ull, 0x7ac4a97d4b024217ull, 0x6dfa4116ac3a2ddbull, 0xecc93562fc7283f1ull,
         0xb3130708f867bd13ull, 0x3826456e4f855535ull, 0xdd9894f2de015970ull, 0xe6e31a765d835ce2ull, 0x11270ffb8f1bc2acull, 0x619d06e76c3dd516ull,
         0x5813d0f11df24521ull, 0x3ce164f9b07f7507ull, 0x5112fc24a31e4593ull, 0x0804013fa39edff0ull, 0x3fd2a4d5c9ccdb06ull, 0x0384d5cae874c95dull,
         0xc310076ebd8afcf5ull, 0xea811680d478d9b5ull, },
    {
         0x65f15ea003e3972dull, 0x1f55da8c29ace27cull, 0xdd9af3982e116ef9ull, 0x90a17af4f57be94cull, 0x601f28b9443b7059ull, 0xad5dd0cd12f59d67ull,
         0x3ba222d5f2fb356bull, 0x5b376b4ade5af0c9ull, 0x6db09de92e6d120bull, 0x382bb15a98f022e3ull, 0xfd5d186e15047170ull, 0xa42ae1a2122c9560ull,
         0xc6a665f6e5a503c2ull, 0xde769c0551143b9dull, 0x1a99fabe2bd5e123ull, 0x74fe7228efe1c24bull, 0x04444b3807ea3ddaull, 0x1dc60069e3043141ull,
         0xaa892e9db42598daull, 0x0c6bffe90ccd564dull, 0x18a5456da92b03f9ull, 0x87d0b087fed02dbcull, 0xf209b0c53aad1726ull, 0xad7f698f186df96bull,
         0xd088f615b151f1dbull, 0x50187e688fd6ad5bull, 0x12e8739f40c58dbdull, 0x9f0748563a3c6767ull, 0xcd8d8c022675fdcbull, 0xae230a2d814374a3ull,
         0x35faa4e53d97ec9eull, 0xf2aefdea86d7127aull, 0xadd703abbbb7850dull, 0xe85299b3f3dfc173ull, 0x635b132a1d14f429ull, 0x18ee34a304d6b4edull,
         0xd6e982235a65c273ull, 0x948e968bca6aa1bfull, },
};
/** The whole render's digest a configuration is judged against: its A58 re-baseline for those thirty-eight, kPlain's for the others */
static uint64_t plainInForce (int ri, int config)
{
    for (int k = 0; k < 38; ++k) if (kRebaselinedA58[k] == config) return kPlainA58[ri][k];
    return kPlain[ri][config];
}

static std::string voiceName (int voice)      // a report's name for render()'s voice (A56)
{
    if (voice == kNumModels * kNumDissolves) return "DRY";
    if (voice == kNumModels * kNumDissolves + 1) return "REFERENCE";
    return std::string (modelNames[voice / kNumDissolves]) + ", DISSOLVE " + dissolveNames[voice % kNumDissolves];
}

static int dump (const std::string& dir, const std::string& list)      // D7's renders, for the historical engine's (A57; D7Dump.h)
{
    int failed = 0;
    for (int ri = 0; ri < kRatesN; ++ri)
        for (int config = 0; config < kConfigs; ++config)
            if (d7::listed (list, config))
            {
                const Render a = render (kRates[ri], config, false);
                failed += ! d7::one (dir, "li01", list, config, (int) kRates[ri], digest (a.l, a.r, 0) == kPlain[ri][config], a.l, a.r);
            }
    return failed;
}

static void emptyIsTheInstrument (bool print)      // LI-01, as far as it needs no LOOP: the references, and that PANIC forgets
{
    std::printf ("LI-01 the references: the engine before LOOP, whole, with PANIC at T, and from T on\n");
    if (print) std::printf ("// LI-01's references: [rate][config] for 44.1, 48 and 96 kHz; the configurations as render() numbers them\n");
    uint64_t plain[kRatesN][kConfigs], panic[kRatesN][kConfigs], tail[kRatesN][kConfigs];
    for (int ri = 0; ri < kRatesN; ++ri)
    {
        const double fs = kRates[ri];
        int audible = 0, same = 0, plainNow = 0, panicSame = 0, tailSame = 0;
        std::string differ;      // reported: which renders differ, and in which of the three digests (A56's matrix)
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
            plainNow += plain[ri][config] == plainInForce (ri, config);
            panicSame += panic[ri][config] == kPanic[ri][config];
            tailSame += tail[ri][config] == kPanicTail[ri][config];
            if (! (plain[ri][config] == kPlain[ri][config] && panic[ri][config] == kPanic[ri][config] && tail[ri][config] == kPanicTail[ri][config]))
                differ += (differ.empty() ? "" : "; ") + voiceName (config % kVoices) + ((config % kKiConfigs) >= kVoices ? ", ROOM on" : "") + (config >= kKiConfigs ? ", KORUPT on" : "")
                        + " (" + (plain[ri][config] == kPlain[ri][config] ? "" : "whole ") + (panic[ri][config] == kPanic[ri][config] ? "" : "PANIC ") + (tail[ri][config] == kPanicTail[ri][config] ? "" : "tail") + ")";
        }
        if (! print) std::printf ("  report  LI-01 at %d Hz: against the tables before LOOP (kept), %d of %d identical in all three; the renders that differ: %s\n", (int) fs, same, kConfigs, differ.empty() ? "none" : differ.c_str());
        const std::string at = " at " + std::to_string ((int) fs) + " Hz";
        check (audible == kConfigs, "LI-01" + at + ": every render is audible (above -40 dB RMS), and after PANIC: " + std::to_string (audible) + " of " + std::to_string (kConfigs));
        check (plainNow == kConfigs, "LI-01" + at + ": " + std::to_string (plainNow) + " of " + std::to_string (kConfigs) + " renders (ROOM and KORUPT off and on) identical to the engine before LOOP, whole, or to their A58 re-baseline (thirty-eight)");
        check (panicSame == kConfigs, "LI-01" + at + ": " + std::to_string (panicSame) + " of " + std::to_string (kConfigs) + " renders with PANIC identical to the engine before LOOP's, whole (not re-baselined: unmeasured, A58)");
        check (tailSame == kConfigs, "LI-01" + at + ": " + std::to_string (tailSame) + " of " + std::to_string (kConfigs) + " renders from PANIC on identical to the engine before LOOP's (not re-baselined: unmeasured, A58)");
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

// ---------------------------------------------------------------------------------------------------------------------
// LOOP in the engine. Each action is a press: its counter in Controls changes.
static void press (Controls& c, LoopAction a) { ++c.la[(size_t) a]; }
/** A block's first sample, about x s in. */
static size_t blockAt (double fs, double x) { return (size_t) kBlock * (size_t) (x * fs / kBlock); }
static Controls played()
{
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse; legacy (c, Controls::kPlayedDissolve);
    return c;
}
static Buf sine (double fs, double seconds, double hz, float amplitude)
{
    Buf x ((size_t) (fs * seconds));
    for (size_t i = 0; i < x.size(); ++i) x[i] = amplitude * (float) std::sin (2.0 * M_PI * hz * (double) i / fs);
    return x;
}
/** `in` as the radio (both channels; LOCAL silent) through e, in blocks of kBlock; before each, `at` (given its first sample). */
static Render play (Engine& e, const Buf& in, Controls& c, const Hook& at = {})
{
    Render out { Buf (in.size()), Buf (in.size()) };
    const Buf silent ((size_t) kBlock, 0.0f);
    for (size_t s = 0; s < in.size(); s += kBlock)
    {
        if (at) at (s, c, e);
        const int m = (int) std::min<size_t> (kBlock, in.size() - s);
        e.process (in.data() + s, in.data() + s, silent.data(), out.l.data() + s, out.r.data() + s, m, c);
    }
    return out;
}

static void loopLeavesNoTrace()      // LI-01 with LOOP: EMPTY after CLEAR, STOPPED after PANIC
{
    std::printf ("LI-01 LOOP used: EMPTY after CLEAR and STOPPED after PANIC are the engine before LOOP\n");
    for (int ri = 0; ri < kRatesN; ++ri)
    {
        const double fs = kRates[ri];
        const size_t t = panicSample (fs);
        int clearInCapture = 0, panicInCapture = 0, sounded = 0, soundedCleared = 0, heard = 0, states = 0;
        for (int config = 0; config < kConfigs; ++config)
        {
            bool ok = true;
            // CAPTURE at 1 s, CLEAR at 2 s while capturing (nothing is heard while capturing): the render whole
            const Render a = render (fs, config, false, false, [&] (size_t s, Controls& c, Engine& e)
            {
                if (s == blockAt (fs, 1.0)) press (c, kLoopCapture);
                if (s == blockAt (fs, 2.0)) { ok = ok && e.looper().capturing() && e.looper().capturedFrames() > (size_t) (0.9 * fs); press (c, kLoopClear); }
                if (s == blockAt (fs, 2.1)) ok = ok && e.looper().state() == loop::State::empty;
            });
            clearInCapture += digest (a.l, a.r, 0) == plainInForce (ri, config);
            // CAPTURE at 1 s, PANIC at T while capturing: the render with PANIC, whole; the capture kept, STOPPED
            const Render b = render (fs, config, true, false, [&] (size_t s, Controls& c, Engine& e)
            {
                if (s == blockAt (fs, 1.0)) press (c, kLoopCapture);
                if (s == t + kBlock) ok = ok && e.looper().state() == loop::State::stopped && e.looper().capturedFrames() > (size_t) (1.9 * fs);
            });
            panicInCapture += digest (b.l, b.r, 0) == kPanic[ri][config];
            // CAPTURE from 0.5 to 1.5 s, heard until PANIC at T: from PANIC on
            const Render d = render (fs, config, true, false, [&] (size_t s, Controls& c, Engine& e)
            {
                if (s == blockAt (fs, 0.5) || s == blockAt (fs, 1.5)) press (c, kLoopCapture);
                if (s == t + kBlock) ok = ok && e.looper().state() == loop::State::stopped;
            });
            sounded += digest (d.l, d.r, t) == kPanicTail[ri][config];
            heard += digest (d.l, d.r, 0) != kPanic[ri][config];
            // the same, CLEAR at 2.5 s (its fade ends EMPTY before PANIC): from PANIC on
            const Render f = render (fs, config, true, false, [&] (size_t s, Controls& c, Engine& e)
            {
                if (s == blockAt (fs, 0.5) || s == blockAt (fs, 1.5)) press (c, kLoopCapture);
                if (s == blockAt (fs, 2.5)) { ok = ok && e.looper().state() == loop::State::playing; press (c, kLoopClear); }
                if (s == t) ok = ok && e.looper().state() == loop::State::empty && ! e.loopRunning();
            });
            soundedCleared += digest (f.l, f.r, t) == kPanicTail[ri][config];
            states += ok;
        }
        const std::string at = " at " + std::to_string ((int) fs) + " Hz, of " + std::to_string (kConfigs) + ": ";
        check (clearInCapture == kConfigs, "LI-01" + at + std::to_string (clearInCapture) + " CAPTURE, then CLEAR while capturing: the engine before LOOP, whole (or its A58 re-baseline)");
        check (panicInCapture == kConfigs, "LI-01" + at + std::to_string (panicInCapture) + " CAPTURE, then PANIC while capturing: the engine before LOOP with PANIC, whole");
        check (sounded == kConfigs && heard == kConfigs, "LI-01" + at + std::to_string (sounded) + " a loop heard (" + std::to_string (heard) + " changed the output), then PANIC: from PANIC on, the engine before LOOP");
        check (soundedCleared == kConfigs, "LI-01" + at + std::to_string (soundedCleared) + " a loop heard, then CLEAR, then PANIC: from PANIC on, the engine before LOOP");
        check (states == kConfigs, "LI-01" + at + std::to_string (states) + " with the states expected along the way (capturing, EMPTY, STOPPED, PLAYING)");
    }
}

static void retuneStopsCapture()      // LI-02, LD7
{
    std::printf ("LI-02 a retune stops a capture; a finished loop plays on\n");
    for (double fs : kRates)
    {
        Engine e; e.prepare (fs);
        Controls c = played();
        size_t pressed = 0, retuned = 0, framesAtRetune = 0;
        bool playingAfter = false, keeps = true;
        play (e, sine (fs, 2.0, 300.0, 0.3), c, [&] (size_t s, Controls& k, Engine& en)
        {
            if (s == blockAt (fs, 0.25)) { press (k, kLoopCapture); pressed = s; }
            if (s == blockAt (fs, 0.75)) { ++k.request; retuned = s; }
            if (s == blockAt (fs, 0.75) + kBlock) { playingAfter = en.looper().state() == loop::State::playing; framesAtRetune = en.looper().capturedFrames(); }
            if (s == blockAt (fs, 1.25)) ++k.request;
            if (s > blockAt (fs, 1.25)) keeps = keeps && en.looper().state() == loop::State::playing && en.looper().capturedFrames() == framesAtRetune;
        });
        const long expected = (long) (retuned - pressed);
        const std::string at = std::to_string ((int) fs) + " Hz";
        check (playingAfter && std::labs ((long) framesAtRetune - expected) <= Engine::kControlInterval,
               "LI-02 at " + at + ": the retune stopped the capture within a control tick (" + std::to_string (framesAtRetune) + " frames, " + std::to_string (expected) + " expected) and it plays");
        check (keeps, "LI-02 at " + at + ": a second retune leaves the finished loop playing, unchanged");
    }
}

static void staticIsFlagged()      // LI-03
{
    std::printf ("LI-03 a capture during a retune's static says so\n");
    for (float level : { 0.8f, 0.0f })
    {
        Engine e; e.prepare (48000.0);
        Controls c = played();
        c.p[kStatic] = level;
        play (e, sine (48000.0, 1.0, 300.0, 0.3), c, [&] (size_t s, Controls& k, Engine&)
        {
            if (s == blockAt (48000.0, 0.1)) { ++k.request; k.gap = 1.0f; }      // the receiver fetching: static
            if (s == blockAt (48000.0, 0.3) || s == blockAt (48000.0, 0.6)) press (k, kLoopCapture);
        });
        check (e.loopStatic.load() == (level > 0.0f) && e.looper().capturedFrames() > 0,
               std::string ("LI-03 STATIC at ") + (level > 0.0f ? "0.8: the loop is flagged" : "0: it is not"));
    }
    Engine e; e.prepare (48000.0);
    Controls c = played();
    play (e, sine (48000.0, 1.0, 300.0, 0.3), c, [&] (size_t s, Controls& k, Engine&) { if (s == blockAt (48000.0, 0.3) || s == blockAt (48000.0, 0.6)) press (k, kLoopCapture); });
    check (! e.loopStatic.load() && e.loopState.load() == (int) loop::State::playing, "LI-03 no retune: not flagged; the status says PLAYING");
}

static void panicResetPrepare()      // LI-04, LD8, LP-04
{
    std::printf ("LI-04 PANIC, the host's reset and a re-prepare; LP-04 no hidden capture\n");
    for (double fs : kRates)
    {
        const std::string at = std::to_string ((int) fs) + " Hz";
        Engine e; e.prepare (fs);
        Controls c = played();
        const Buf in = sine (fs, 0.5, 300.0, 0.3);
        play (e, in, c, [&] (size_t s, Controls& k, Engine&) { if (s == blockAt (fs, 0.05) || s == blockAt (fs, 0.3)) press (k, kLoopCapture); });      // (not in the first block, whose counts are not presses: LP-04)
        const size_t frames = e.looper().capturedFrames();
        e.reset();
        play (e, in, c);
        const bool resetKeeps = e.looper().state() == loop::State::playing && e.looper().capturedFrames() == frames;
        e.prepare (fs);
        play (e, in, c);
        check (resetKeeps && e.looper().state() == loop::State::playing && e.looper().capturedFrames() == frames,
               "LI-04 at " + at + ": the host's reset and a re-prepare at the same rate keep the loop playing (LD8)");
        e.panic();
        const Render quiet = play (e, Buf (in.size(), 0.0f), c);
        double peak = 0.0;
        for (size_t i = 0; i < quiet.l.size(); ++i) peak = std::max (peak, (double) std::max (std::fabs (quiet.l[i]), std::fabs (quiet.r[i])));
        check (peak == 0.0 && e.looper().state() == loop::State::stopped && e.looper().capturedFrames() == frames,
               "LI-04 at " + at + ": PANIC: exact silence on silence at once, STOPPED, the loop kept");
        // nothing of IR3's list starts it: the knobs, a retune, the host's reset, a re-prepare, a restore (counters that jump)
        c.lp[kLoopSpeed] = 0.9f; c.lp[kLoopSize] = 0.5f; ++c.request;
        play (e, in, c);
        e.reset();
        c.la = { 7, 9, 11, 13, 15 };
        play (e, in, c);
        e.prepare (fs);
        play (e, in, c);
        const bool held = e.looper().state() == loop::State::stopped && ! e.loopRunning();
        press (c, kLoopPlay);
        play (e, in, c);
        check (held && e.looper().state() == loop::State::playing, "LI-04 at " + at + ": after PANIC, nothing of IR3's list starts it; PLAY does");
        const double other = fs == 48000.0 ? 44100.0 : 48000.0;
        e.prepare (other);
        play (e, sine (other, 0.1, 300.0, 0.3), c);
        check (e.looper().state() == loop::State::empty && e.loopEmptied.load() && e.loopState.load() == (int) loop::State::empty,
               "LI-04 at " + at + ": a re-prepare at another rate empties it, and the status says so");

        // LP-04: CAPTURE never pressed, through start-up (counters already non-zero), retunes, PANIC, a restore, rate changes
        Engine n;
        n.prepare (fs);
        Controls d = played();
        d.la = { 3, 1, 4, 1, 5 };
        bool never = true;
        auto watch = [&] (size_t, Controls&, Engine& en) { never = never && en.looper().capturedFrames() == 0 && ! en.looper().capturing(); };
        play (n, in, d, watch);
        ++d.request; d.gap = 1.0f;
        play (n, in, d, watch);
        n.panic();
        play (n, in, d, watch);
        n.reset();
        d.la = { 0, 0, 0, 0, 0 };
        play (n, in, d, watch);
        n.prepare (other);
        play (n, sine (other, 0.5, 300.0, 0.3), d, watch);
        n.prepare (fs);
        play (n, in, d, watch);
        check (never && n.looper().state() == loop::State::empty && ! n.loopRunning(), "LP-04 at " + at + ": with CAPTURE never pressed, nothing is ever captured");
    }
}

static void neverRecordsItself()      // LI-10
{
    std::printf ("LI-10 LOOP never records itself\n");
    const double fs = 48000.0;
    Buf in = sine (fs, 2.0, 1000.0, 0.4);
    const Buf later = sine (fs, 2.0, 300.0, 0.3);
    for (size_t i = (size_t) fs; i < in.size(); ++i) in[i] = later[i];
    Engine a, b;
    a.prepare (fs); b.prepare (fs);
    Controls ca = played(), cb = played();
    bool loud = false;
    play (a, in, ca, [&] (size_t s, Controls& k, Engine& e)
    {
        if (s == blockAt (fs, 0.2) || s == blockAt (fs, 0.7)) press (k, kLoopCapture);
        if (s == blockAt (fs, 1.0)) { loud = e.looper().state() == loop::State::playing; press (k, kLoopCapture); }
        if (s == blockAt (fs, 1.5)) press (k, kLoopCapture);
    });
    play (b, in, cb, [&] (size_t s, Controls& k, Engine&) { if (s == blockAt (fs, 1.0) || s == blockAt (fs, 1.5)) press (k, kLoopCapture); });
    bool same = a.looper().capturedFrames() == b.looper().capturedFrames() && a.looper().capturedFrames() > 0;
    for (size_t i = 0; same && i < a.looper().capturedFrames(); ++i)
    {
        float al, ar, bl, br;
        a.looper().reel().read (i, al, ar);
        b.looper().reel().read (i, bl, br);
        same = al == bl && ar == br;
    }
    check (loud && same, "LI-10 a capture made while the loop plays is the one made where it never played, frame for frame (" + std::to_string (a.looper().capturedFrames()) + " frames)");
}

static void restoreGivesEmpty()      // LI-06, LP-04: what a shell does on a restore (Engine::clearLoop, in the callback)
{
    std::printf ("LI-06 a restore gives EMPTY, whatever LOOP was doing; a press counted before it is not a press\n");
    const double fs = 48000.0;
    const Buf in = sine (fs, 0.5, 300.0, 0.3), rest = sine (fs, 0.05, 300.0, 0.3);
    int ok = 0;
    for (const loop::State from : { loop::State::capturing, loop::State::playing, loop::State::stopped })
    {
        Engine e; e.prepare (fs);
        Controls c = played();
        play (e, in, c, [&] (size_t s, Controls& k, Engine&)
        {
            if (s == blockAt (fs, 0.05)) press (k, kLoopCapture);
            if (s == blockAt (fs, 0.3) && from != loop::State::capturing) press (k, kLoopCapture);
            if (s == blockAt (fs, 0.4) && from == loop::State::stopped) press (k, kLoopPlay);
        });
        const bool there = e.looper().state() == from;
        e.prepare (fs);           // a host restores, then prepares at the same rate (which keeps the loop: LD8) ...
        e.clearLoop();            // ... and the callback takes the restore's flag
        play (e, rest, c);
        ok += there && e.looper().state() == loop::State::empty && ! e.loopRunning() && e.loopState.load() == (int) loop::State::empty && ! e.loopEmptied.load();
    }
    check (ok == 3, "LI-06 capturing, playing (after its fade) and STOPPED: EMPTY, not running, the status EMPTY and not \"emptied: the sample rate changed\" (" + std::to_string (ok) + " of 3)");
    Engine e; e.prepare (fs);
    Controls c = played();
    play (e, rest, c);
    press (c, kLoopCapture);      // counted before the restore, taken in the same callback
    e.clearLoop();
    play (e, in, c);
    check (e.looper().capturedFrames() == 0 && ! e.looper().capturing(), "LP-04 a CAPTURE counted before a restore captures nothing after it");
    press (c, kLoopCapture);
    play (e, rest, c);
    check (e.looper().capturing(), "LP-04 control: the next CAPTURE does");
}

static void actionsInOneTick()
{
    std::printf ("LOOP's actions: each press once; several in one control tick in a fixed order (CLEAR, CAPTURE, MARK, NEXT, PLAY)\n");
    const double fs = 48000.0;
    const Buf in = sine (fs, 0.5, 300.0, 0.3);
    Engine e; e.prepare (fs);
    Controls c = played();
    play (e, Buf (kBlock, 0.0f), c);      // the first block's counts are not presses (LP-04)
    c.la[kLoopCapture] += 2;      // two presses within one tick count once
    play (e, Buf (kBlock, 0.1f), c);
    const bool once = e.looper().capturing();
    play (e, in, c, [&] (size_t s, Controls& k, Engine&) { if (s == blockAt (fs, 0.25)) press (k, kLoopCapture); });
    const bool playing = e.looper().state() == loop::State::playing;
    press (c, kLoopClear);
    press (c, kLoopCapture);
    play (e, Buf (kBlock, 0.1f), c);
    check (once && playing && e.looper().capturing(), "LOOP actions: two presses in a tick count once; CLEAR and CAPTURE in one tick while playing: a fresh capture");
}

static void overdub()      // LI-11 (LD12): OVERDUB in the instrument
{
    std::printf ("LI-11 OVERDUB: the switch alone; a layer over the loop; PANIC, a retune, the overview and the master\n");
    const double fs = 48000.0;
    auto input = [&] (double seconds) { Buf x = sine (fs, seconds, 300.0, 0.1f); const Buf loud = sine (fs, seconds, 470.0, 0.5f); for (size_t i = (size_t) fs; i < x.size(); ++i) x[i] = loud[i]; return x; };      // louder from 1 s
    {
        Engine a, b; a.prepare (fs); b.prepare (fs);
        Controls ca = played(), cb = played();
        auto script = [&] (bool moves) { return [&, moves] (size_t s, Controls& k, Engine&)
        {
            if (moves) k.loopOverdub = (int) (s / kBlock) % 2;
            if (s == blockAt (fs, 0.25) || s == blockAt (fs, 0.75)) press (k, kLoopCapture);
            if (s == blockAt (fs, 1.5)) press (k, kLoopPlay);
        }; };
        const Buf in = input (2.5);
        const Render x = play (a, in, ca, script (false)), y = play (b, in, cb, script (true));
        check (x.l == y.l && x.r == y.r && a.loopState.load() == b.loopState.load() && a.looper().capturedFrames() == b.looper().capturedFrames() && b.loopState.load() == (int) loop::State::stopped,
               "LI-11 the switch moved every block while EMPTY, CAPTURING (into an empty loop), PLAYING and STOPPED: the master the same sample for sample, the same loop and state");
    }
    auto peak = [] (const Engine& e) { float m = 0.0f; for (const auto& b : e.loopOverview) m = std::max (m, b.load()); return m; };
    {
        Engine e; e.prepare (fs);
        Controls c = played();
        size_t frames = 0;
        float before = 0.0f, heard = 0.0f;
        bool layering = false, kept = true;
        const Render o = play (e, input (2.5), c, [&] (size_t s, Controls& k, Engine& en)
        {
            if (s == blockAt (fs, 0.25) || s == blockAt (fs, 0.75)) press (k, kLoopCapture);
            if (s == blockAt (fs, 1.25)) { frames = en.looper().capturedFrames(); before = peak (en); k.loopOverdub = 1; press (k, kLoopCapture); }
            if (s > blockAt (fs, 1.25) && s <= blockAt (fs, 1.75))
            {
                layering = s == blockAt (fs, 1.25) + kBlock ? en.loopState.load() == (int) loop::State::overdubbing && en.looper().sounding() : layering;
                heard = std::max (heard, std::fabs (en.output (kLoopAudioOut, 0)));
                kept = kept && en.looper().capturedFrames() == frames;
            }
            if (s == blockAt (fs, 1.75)) press (k, kLoopCapture);
        });
        bool finite = true;
        for (size_t i = 0; i < o.l.size(); ++i) finite = finite && std::isfinite (o.l[i]) && std::fabs (o.l[i]) <= Engine::kCeiling;
        check (layering && kept && heard > 1.0e-3f && frames > 0 && e.loopState.load() == (int) loop::State::playing && e.looper().capturedFrames() == frames,
               "LI-11 CAPTURE with OVERDUB on over a playing loop: the status says OVERDUBBING, LOOP is heard meanwhile, its length is kept, and a second CAPTURE leaves it PLAYING");
        check (peak (e) > 3.0f * before && before > 0.0f && finite, "LI-11 the overview follows the layer (its largest bin " + std::to_string (before) + " before, " + std::to_string (peak (e)) + " after); the master finite and under its ceiling");
    }
    auto reelSum = [] (const Engine& e) { double sum = 0.0; for (size_t i = 0; i < e.looper().capturedFrames(); ++i) { float l, r; e.looper().reel().read (i, l, r); sum += std::fabs ((double) l) + std::fabs ((double) r); } return sum; };
    for (int what = 0; what < 2; ++what)      // PANIC; a retune (LD7)
    {
        Engine e; e.prepare (fs);
        Controls c = played();
        size_t frames = 0;
        int state = -1;
        double base = 0.0, written = 0.0;
        bool quiet = true;
        play (e, input (2.5), c, [&] (size_t s, Controls& k, Engine& en)
        {
            if (s == blockAt (fs, 0.25) || s == blockAt (fs, 0.75)) press (k, kLoopCapture);
            if (s == blockAt (fs, 1.25)) { frames = en.looper().capturedFrames(); base = reelSum (en); k.loopOverdub = 1; press (k, kLoopCapture); }
            if (s == blockAt (fs, 1.5)) { if (what == 0) en.panic(); else ++k.request; }
            if (s == blockAt (fs, 1.5) + 2 * kBlock) { state = en.loopState.load(); written = reelSum (en); }
            if (s > blockAt (fs, 1.5)) quiet = quiet && en.output (kLoopAudioOut, 0) == 0.0f && en.output (kLoopAudioOut, 1) == 0.0f;
        });
        const bool kept = e.looper().capturedFrames() == frames && frames > 0 && written != base && reelSum (e) == written;      // layered until then, and nothing written after
        if (what == 0) check (quiet && state == (int) loop::State::stopped && kept, "LI-11 PANIC during a layer: LOOP exactly silent, the layer ends (nothing more is written), the loop and what was layered are kept, STOPPED");
        else check (state == (int) loop::State::playing && kept, "LI-11 a retune during a layer ends it (LD7): nothing more is written, and the loop plays on, its length kept");
    }
    {
        size_t frames = 0;
        float reel = 0.0f;
        bool bounded = true;
        for (int pass = 0; pass < 2; ++pass)      // the first for the loop's length; the second with the radio periodic in the plain loop, so that its passes add up
        {
            Engine e; e.prepare (fs);
            Controls c = played();
            const double period = pass == 0 ? 160.0 : (double) (frames - (size_t) std::lround (0.005 * fs)) / 30.0;
            const Render o = play (e, sine (fs, 6.0, fs / period, 1.0f), c, [&] (size_t s, Controls& k, Engine&)
            {
                if (s == blockAt (fs, 0.25) || s == blockAt (fs, 0.35)) press (k, kLoopCapture);
                if (s == blockAt (fs, 0.5) && pass == 1) { k.loopOverdub = 1; press (k, kLoopCapture); }
            });
            frames = e.looper().capturedFrames();
            if (pass == 0) continue;
            for (size_t i = 0; i < frames; ++i) { float l, r; e.looper().reel().read (i, l, r); reel = std::max ({ reel, std::fabs (l), std::fabs (r) }); bounded = bounded && std::isfinite (l) && std::isfinite (r); }
            for (size_t i = 0; i < o.l.size(); ++i) bounded = bounded && std::isfinite (o.l[i]) && std::isfinite (o.r[i]) && std::fabs (o.l[i]) <= Engine::kCeiling && std::fabs (o.r[i]) <= Engine::kCeiling;
        }
        std::printf ("  info  LI-11 a layer left running 5.5 s over a loop of %zu frames, the radio at full scale and periodic in the loop: the reel's largest frame %.1f; the master never above %.2f\n", frames, (double) reel, (double) Engine::kCeiling);
        check (bounded && reel > 20.0f, "LI-11 a layer left running: the reel grows by what each pass adds (no limiter in LOOP) and stays finite; the master stays finite and under its ceiling");
    }
}

static void allocatesNothing()      // LQ-04 in the engine
{
    std::printf ("LQ-04 no allocation with LOOP in the engine\n");
    watched = pthread_self();
    int total = 0;
    for (double fs : kRates)
    {
        const Buf in = sine (fs, 3.0, 300.0, 0.3);
        Buf l (in.size()), r (in.size()), silent ((size_t) kBlock, 0.0f);
        Engine e; e.prepare (fs);
        Controls c = played();
        c.korupt = 1; legacy (c, Controls::kPlayedDissolve, 1);
        allocs = 0;
        malloc_logger = countAllocs;
        for (size_t i = 0; i + kBlock <= in.size(); i += kBlock)
        {
            const int step = (int) (i / kBlock) % 97;
            if (step == 3 || step == 40) press (c, kLoopCapture);
            if (step == 43 || step == 47) { c.loopOverdub = step == 43 ? 1 : 0; press (c, kLoopCapture); }      // a layer (LI-11)
            if (step == 50) press (c, kLoopMark);
            if (step == 60) press (c, kLoopNext);
            if (step == 70 || step == 75) press (c, kLoopPlay);
            if (step == 80) c.lp[kLoopSize] = c.lp[kLoopSize] > 0.0f ? 0.0f : 0.5f;
            if (step == 85) e.panic();
            if (step == 90) press (c, kLoopPlay);
            if (step == 95) press (c, kLoopClear);
            e.process (in.data() + i, in.data() + i, silent.data(), l.data() + i, r.data() + i, kBlock, c);
        }
        e.reset();
        malloc_logger = nullptr;
        total += allocs.load();
    }
    allocs = 0;
    malloc_logger = countAllocs;
    { std::vector<float> probe (4096, 1.0f); total += probe[3] == 2.0f; }
    malloc_logger = nullptr;
    check (allocs.load() > 0, "LQ-04 control: the hook counts an allocation on this thread");
    check (total == 0, "LQ-04 no allocation in process(), panic() or reset() with LOOP capturing, playing and acted on, three rates: " + std::to_string (total));
}

int main (int argc, char** argv)
{
#ifdef WILDBAND_ENGINE_PROBE
    if (argc > 4 && std::string (argv[1]) == "--dump") Engine::cableLimit = std::stof (argv[4]);      // RD12's limit (A57): the probe's build only
#endif
    if (argc > 3 && std::string (argv[1]) == "--dump") return dump (argv[2], argv[3]) == 0 ? 0 : 1;
    const bool print = argc > 1 && std::string (argv[1]) == "--print-digests";
    std::printf ("LOOP in the instrument, docs/p1/LOOP.md section 4\n");
    emptyIsTheInstrument (print);
    if (print) return 0;
    loopLeavesNoTrace();
    retuneStopsCapture();
    staticIsFlagged();
    panicResetPrepare();
    neverRecordsItself();
    restoreGivesEmpty();
    actionsInOneTick();
    overdub();
    allocatesNothing();
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

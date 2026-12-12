// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// KORUPT in the instrument (docs/p1/KORUPT.md, section 8): the engine-level gates (KI-01; KR-01 to KR-05, KR-10, and KR-11's
// figures). ctest: wildband_korupt_integration_tests.
// KI-01: KORUPT off is the engine as it was before KORUPT, sample for sample. The reference is a digest of every output
// sample, rendered by this test from the engine at e33e4d3 (ROOM accepted, KORUPT not yet in the engine) before
// KORUPT's first edit to it, and committed with it. ROOM off is also held to the engine before ROOM (RoomSectionTests, RQ-01).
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
// every model with every DISSOLVE place, then DRY and REFERENCE; each with ROOM off and with ROOM on
constexpr int kVoices = kNumModels * kNumDissolves + 2, kConfigs = 2 * kVoices;

static uint64_t fnv (uint64_t h, const Buf& x)
{
    for (float v : x) { uint32_t b; std::memcpy (&b, &v, 4); for (int k = 0; k < 4; ++k) { h ^= (b >> (8 * k)) & 0xffu; h *= 0x100000001b3ull; } }
    return h;
}

/** The engine's output for one configuration: 6 s in blocks of 256, every knob (and ROOM's nine, when it is on) moved
    every 0.1 to 0.5 s by a seeded script. alsoMove: further moves, from their own randomness. */
static std::pair<Buf, Buf> render (double fs, int config, const std::function<void (Controls&)>& alsoMove = {})
{
    const int voice = config % kVoices;
    const bool room = config >= kVoices;
    const int model = voice < kNumModels * kNumDissolves ? voice / kNumDissolves : 0;
    const int place = voice < kNumModels * kNumDissolves ? voice % kNumDissolves : Controls::kPlayedDissolve;
    const Mode mode = voice == kVoices - 2 ? Mode::Dry : voice == kVoices - 1 ? Mode::Reference : Mode::Engine;
    const size_t n = (size_t) (fs * 6.0);
    Buf radio (n), local (n), l (n), r (n);
    TestSource broadcast, test;
    broadcast.prepare (fs * 0.73); test.prepare (fs);
    for (size_t i = 0; i < n; ++i) { radio[i] = 1.6f * broadcast.next(); local[i] = test.next(); }
    Engine e;
    e.prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.model = model; legacy (c, place, room ? 1 : 0); c.mode = mode;
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
    std::mt19937 g (7000u + (unsigned) config);
    auto u = [&] { return (float) (g() % 1000) / 999.0f; };
    size_t nextMove = 0;
    for (size_t at = 0; at < n;)
    {
        if (at >= nextMove)
        {
            c.p[g() % kNumParams] = u();
            c.p[kLevel] = std::max (0.35f, c.p[kLevel]);
            c.detune = g() % 3 == 0 ? u() : 0.0f;
            if (room) c.sp[g() % kNumSpaceParams] = u();
            if (alsoMove) alsoMove (c);
            nextMove = at + (size_t) (fs * (0.1 + 0.4 * u()));
        }
        const int block = (int) std::min<size_t> (256, n - at);
        e.process (radio.data() + at, radio.data() + at, local.data() + at, l.data() + at, r.data() + at, block, c);
        at += (size_t) block;
    }
    return { l, r };
}

// Captured from e33e4d3's engine (`wildband_korupt_integration_tests --print-digests`), before KORUPT's first edit to it.
static const uint64_t kBefore[kRatesN][kConfigs] = {
    {
         0x63eb59d1a2a55a7cull, 0x73766586075b0b37ull, 0x82fe73888fe349a0ull, 0x6c42ae8b55984d26ull, 0xeffe451846bcdf66ull, 0x2302463109d605a0ull,
         0x86948b3420fedde2ull, 0x7622f70dcc06ccc9ull, 0x4b33276518abc7dbull, 0x9c4701ab96a0ccb0ull, 0x43a3bdebb922eefbull, 0x6f0948620f577839ull,
         0x9759b266526459c6ull, 0x289ca6f1e4c31546ull, 0xee960e1f34bed0bbull, 0xc5ffd2cdb4ad70e5ull, 0x08e282eb6d47cee5ull, 0xe819238308011cc8ull,
         0xa59b4c72855e7669ull, 0x4824ee00eac6cf7cull, 0x622d02a803dc3caeull, 0x193e4d987eea0ec9ull, 0xa9839a8ca132c533ull, 0xd9e721a7c975700full,
         0x8df967241a51b486ull, 0x84a87ec5b3ab9881ull, 0x1217e86182bb7909ull, 0xd5253957edaace07ull, 0xc2db3098a8a6b331ull, 0x1218a988ef6871b9ull,
         0x36da40c0437c73fdull, 0x33140053611f27f1ull, 0x2b963cf4ac0564e9ull, 0x7cf3ac1d1971cf6eull, },
    {
         0xf3e6403424b1a7c1ull, 0xd702f58bb69d6cb6ull, 0x8638fd700f1bbd4cull, 0x0dac5ae3fa79b36cull, 0xc4dd3707141a857full, 0x807123466017875eull,
         0xed0dce9444b95e88ull, 0x909f4b3a048158bcull, 0x6b73a912a72efd75ull, 0x5c87d9ec5a04ef39ull, 0xcb852baacba6e011ull, 0xb3c8608007968497ull,
         0x2fd49f08c2e51f12ull, 0xbb0e0abe28515fbbull, 0x56139f4b5a4412a1ull, 0xb163a9fa8f249701ull, 0x9c80d3d874dd69a1ull, 0xb7487614586ebc71ull,
         0x1c690e914b56f242ull, 0x86a06bccb190eeceull, 0xf96509676fc535f3ull, 0xe25ae8ceeb06cd61ull, 0xf2fe16da1959851aull, 0xb1eaa45e50184debull,
         0xe671972eb1c4e6d1ull, 0xe3f978e0d250950eull, 0x7f51cda27a9b4b0full, 0x324e60cf608bc4aaull, 0x755f4ba4186f282dull, 0xbfc8e72f7c447c85ull,
         0xa7ae733f9c9fdac8ull, 0xf35929b009c567cfull, 0x15f2560bd2d24805ull, 0xcd67337ed9e17fb4ull, },
    {
         0x1bd22c7b4755a6caull, 0x727fe8ce89b9481cull, 0x011d4edc282fd8f1ull, 0xfeae70c90e0cf74bull, 0xc4c596b0b4e9a44bull, 0xcb0f45e0e3923396ull,
         0xb132fef6ee83039bull, 0x2b696ed73de0fa29ull, 0xb9692122e76795f7ull, 0xeaa268198f108106ull, 0xf2ba49e30bd3645aull, 0x8209f36be98268a8ull,
         0xa0986d9c28bbdc1dull, 0x48584bb3c4632fbfull, 0x7dcf77da3db34419ull, 0x07ad89605d1c8e31ull, 0x398ed71c3e664811ull, 0x29b336b5326391b7ull,
         0x3703dd07c6f6dc37ull, 0x0b4cc73a2cc30c9eull, 0xd0f50c20a20af1e6ull, 0x11ef0bda4ee567eeull, 0xcb3d3582e27848c5ull, 0xe532b667250deb4cull,
         0x3c4d2cb1ca17b755ull, 0x51c8e32665ab5c5aull, 0x9376a8782777fde0ull, 0xd18f9701fd628018ull, 0xdb4a1d9241745a84ull, 0xc8a15fd81dfcdfa7ull,
         0xc5762c923ffc92efull, 0x624d3fafdf114228ull, 0xe69f44f43dfbe4adull, 0x00de5b5a4f2a5d1cull, },
};

// A58: KI-01's nineteen configurations that RD12's limit at 12 moves, re-baselined in a table of their own, kBefore kept
// (docs/p2/ROUTING.md section 16.10; R3 approved where measured: each render byte-identical to one A57 measured rounding-level
// against e33e4d3's, docs/p2/evidence/A58-rebaseline.txt). [rate][kRebaselinedA58's order]
static const int kRebaselinedA58[19] = { 1, 6, 11, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 33 };
static const uint64_t kBeforeA58[3][19] = {
    {
         0xa080bf2332df6549ull, 0xd1b0001c32f0d103ull, 0xe9e392de3b69feb6ull, 0x365d274d36748ea0ull, 0x7aa8b162474be99dull, 0x2b9631d81df69484ull,
         0xf5132fe2cc1d705cull, 0x660327ef7d54355full, 0x777413a7673cb092ull, 0xf49c7f619ae29195ull, 0xe5a65cce8ae1d7bbull, 0x4c7342962be5f5ffull,
         0x39aae6190cd08f18ull, 0xef00ec221467f3ecull, 0x9199e17b200904e4ull, 0x3fd8387f1cd1099bull, 0x81af8d8fdaf026feull, 0xf1e4dcc6d3e55ea5ull,
         0xd5f0b2ffc436ee3aull, },
    {
         0xd86ba7e2cfc19106ull, 0x479030eca8e89ad3ull, 0x7d248aa11ea66e8aull, 0x26727a095e15ba4aull, 0x95b862f9ee49856full, 0xf0aad821424a92c4ull,
         0x672e0b6bb6a548eaull, 0x4e4820c0766db39bull, 0x1fc2d06c2c59ae22ull, 0x14ea61a9bffeb5c6ull, 0x1d4acfeb0aafe9edull, 0xc813e6819fe56baeull,
         0x44444372de07cd02ull, 0x75392ba66a170bb9ull, 0x54e9d43041b57aa3ull, 0xd59a9eff83b1fc22ull, 0xa1dd620d38b7b9ecull, 0xce41c6d7b0292cbdull,
         0xdd5c58e7996522d1ull, },
    {
         0x65f15ea003e3972dull, 0x1f55da8c29ace27cull, 0xdd9af3982e116ef9ull, 0x90a17af4f57be94cull, 0x601f28b9443b7059ull, 0xad5dd0cd12f59d67ull,
         0x3ba222d5f2fb356bull, 0x5b376b4ade5af0c9ull, 0x6db09de92e6d120bull, 0x382bb15a98f022e3ull, 0xfd5d186e15047170ull, 0xa42ae1a2122c9560ull,
         0xc6a665f6e5a503c2ull, 0xde769c0551143b9dull, 0x1a99fabe2bd5e123ull, 0x74fe7228efe1c24bull, 0x04444b3807ea3ddaull, 0x1dc60069e3043141ull,
         0xaa892e9db42598daull, },
};
/** The digest a render is judged against: its A58 re-baseline for those nineteen, kBefore's for the others */
static uint64_t inForce (int ri, int config)
{
    for (int k = 0; k < 19; ++k) if (kRebaselinedA58[k] == config) return kBeforeA58[ri][k];
    return kBefore[ri][config];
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
                const auto y = render (kRates[ri], config);
                failed += ! d7::one (dir, "ki01", list, config, (int) kRates[ri], fnv (fnv (0xcbf29ce484222325ull, y.first), y.second) == kBefore[ri][config], y.first, y.second);
            }
    return failed;
}

static void offIsTheEngineBefore (bool print)      // KI-01
{
    std::printf ("KI-01 KORUPT off: the engine before KORUPT, sample for sample\n");
    if (print) std::printf ("static const uint64_t kBefore[kRatesN][kConfigs] = {\n");
    for (int ri = 0; ri < kRatesN; ++ri)
    {
        if (print) std::printf ("    {");
        int same = 0, now = 0, audible = 0;
        std::string differ;      // reported: which renders differ (A56's matrix)
        for (int config = 0; config < kConfigs; ++config)
        {
            const auto y = render (kRates[ri], config);
            double e = 0;
            for (size_t i = 0; i < y.first.size(); ++i) e += (double) y.first[i] * y.first[i] + (double) y.second[i] * y.second[i];
            audible += 10.0 * std::log10 (e / (double) (2 * y.first.size()) + 1e-30) > -40.0;      // a digest of silence would prove nothing
            const uint64_t d = fnv (fnv (0xcbf29ce484222325ull, y.first), y.second);
            if (print) std::printf ("%s 0x%016llxull,", config % 6 == 0 ? "\n        " : "", (unsigned long long) d);
            same += d == kBefore[ri][config];
            now += d == inForce (ri, config);
            if (d != kBefore[ri][config]) differ += (differ.empty() ? "" : "; ") + voiceName (config % kVoices) + (config >= kVoices ? ", ROOM on" : "");
        }
        if (! print) std::printf ("  report  KI-01 at %d Hz: against kBefore (kept), %d of %d identical; the renders that differ: %s\n", (int) kRates[ri], same, kConfigs, differ.empty() ? "none" : differ.c_str());
        if (print) std::printf (" },\n");
        const std::string at = " at " + std::to_string ((int) kRates[ri]) + " Hz";
        check (audible == kConfigs, "KI-01" + at + ": every render is audible (above -40 dB RMS): " + std::to_string (audible) + " of " + std::to_string (kConfigs));
        check (now == kConfigs, "KI-01" + at + ": " + std::to_string (now) + " of " + std::to_string (kConfigs) + " renders (ROOM off and on) identical to the engine before KORUPT, or to their A58 re-baseline (nineteen)");
    }
    if (print) std::printf ("};\n");
}


// ---------------------------------------------------------------------------------------------------------------------
// KR: KORUPT in the engine. The radio as KI-01 renders it (a stand-in: no broadcast is recorded in this repository).
static Buf broadcast (double fs, double seconds)
{
    Buf x ((size_t) (fs * seconds));
    TestSource b;
    b.prepare (fs * 0.73);
    for (auto& v : x) v = 1.6f * b.next();
    return x;
}
static Buf sine (double fs, double seconds, float hz, float amplitude)
{
    Buf x ((size_t) (fs * seconds));
    for (size_t i = 0; i < x.size(); ++i) x[i] = amplitude * (float) std::sin (2.0 * M_PI * hz * (double) i / fs);
    return x;
}
static Controls played (Mode mode)
{
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.mode = mode;
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse; legacy (c, Controls::kPlayedDissolve);
    return c;
}
/** `in` as the radio (both channels; LOCAL silent) through a prepared engine, `block` samples at a time; before each
    block, `at` may change the controls (given the block's first sample) and look at the engine. */
static std::pair<Buf, Buf> play (Engine& e, const Buf& in, Controls c, int block, const std::function<void (size_t, Controls&, const Engine&)>& at = {})
{
    Buf l (in.size()), r (in.size()), silent ((size_t) block, 0.0f);
    for (size_t i = 0; i < in.size(); i += (size_t) block)
    {
        if (at) at (i, c, e);
        const int m = (int) std::min<size_t> ((size_t) block, in.size() - i);
        e.process (in.data() + i, in.data() + i, silent.data(), l.data() + i, r.data() + i, m, c);
    }
    return { l, r };
}
static double rmsDb (const Buf& x, size_t from, size_t to)
{
    double e = 0;
    for (size_t i = from; i < to; ++i) e += (double) x[i] * x[i];
    return 10.0 * std::log10 (e / (double) std::max<size_t> (1, to - from) + 1e-30);
}
static korupt::Channel reference (double fs, bool original)
{
    korupt::Channel ch;
    ch.prepare ((float) fs);
    ch.reset();
    ch.corrections = original ? korupt::Corrections {} : korupt::Corrections::all();
    return ch;
}

/** KR-01: turned on, then off, KORUPT no longer runs once its fade has ended. */
static void offStopsRunning()
{
    std::printf ("KR-01 KORUPT turned off no longer runs once faded\n");
    for (double fs : kRates)
    {
        Engine e; e.prepare (fs);
        const size_t off = (size_t) (0.4 * fs);
        size_t stopped = 0;
        bool ranWhileOn = true;
        play (e, sine (fs, 0.6, 220.0f, 0.25f), played (Mode::Dry), 1, [&] (size_t i, Controls& c, const Engine& en) {
            if (i > 0 && i < off) ranWhileOn = ranWhileOn && en.koruptRunning();
            if (i >= off && stopped == 0 && ! en.koruptRunning()) stopped = i;
            c.korupt = i < off ? 1 : 0;
        });
        const long limit = std::lround (0.02 * fs) + Engine::kControlInterval;
        const long took = stopped > 0 ? (long) (stopped - off) : -1;
        check (ranWhileOn && took >= 0 && took <= limit, "KR-01 at " + std::to_string ((int) fs) + " Hz: ran while on; stopped " + std::to_string (took) + " samples after the off (limit " + std::to_string (limit) + ")");
    }
}

/** KR-02: in DRY, settled, the output is LEVEL's gain on a reference channel fed the same mono excitation, through
    the ceiling, `latency()` samples later. */
static void placeIsTheExcitation()
{
    std::printf ("KR-02 KORUPT takes the excitation, and DRY is its output\n");
    for (double fs : kRates)
        for (bool original : { false, true })
        {
            const Buf in = broadcast (fs, 2.0);
            Engine e; e.prepare (fs);
            Controls c = played (Mode::Dry);
            c.korupt = 1; c.koruptOriginal = original;
            c.kp[kKoruptRate] = 0.6f; c.kc[kKoruptOscProgram] = 2; c.kc[kKoruptSubProgram] = 1;
            const auto y = play (e, in, c, 256);
            korupt::Channel ch = reference (fs, original);
            ch.params.rate = 0.6f; ch.params.oscillatorProgram = 2; ch.params.subharmonicProgram = 1;
            const float gain = original ? kKoruptOriginalTrim : 1.0f, level = 2.0f * paramDefaults[kLevel] * paramDefaults[kLevel];
            const int late = e.latency();
            double worst = 0, energy = 0;
            for (size_t i = 0; i + (size_t) late < in.size(); ++i)
            {
                const float k = gain * ch.process (0.5f * (in[i] + in[i])).mixed;
                const float want = Engine::kCeiling * std::tanh (level * k / Engine::kCeiling);
                worst = std::max (worst, (double) std::max (std::abs (y.first[i + (size_t) late] - want), std::abs (y.second[i + (size_t) late] - want)));
                energy += (double) want * want;
            }
            check (worst <= 1e-6 && energy > 1.0, "KR-02 at " + std::to_string ((int) fs) + " Hz, " + (original ? "as written" : "corrected") + ": largest difference " + std::to_string (worst) + " (limit 1e-6), the reference audible");
        }
}

/** KR-03: KORUPT silenced (its three mixes at 0) turned on and off under a sine in DRY: to silence and back, never a
    step larger than 1.1 x the sine's own largest step. */
static void togglesFade()
{
    std::printf ("KR-03 on and off fade over 20 ms\n");
    for (double fs : kRates)
    {
        const Buf in = sine (fs, 1.0, 220.0f, 0.25f);
        const size_t on = (size_t) (0.3 * fs), off = (size_t) (0.6 * fs);
        Controls c = played (Mode::Dry);
        c.kp[kKoruptSquare] = c.kp[kKoruptOscillator] = c.kp[kKoruptSubharmonic] = 0.0f;
        Engine plain; plain.prepare (fs);
        const auto ref = play (plain, in, c, 64);
        Engine e; e.prepare (fs);
        const auto y = play (e, in, c, 64, [&] (size_t i, Controls& cc, const Engine&) { cc.korupt = i >= on && i < off ? 1 : 0; });
        auto largestStep = [] (const Buf& x) { double s = 0; for (size_t i = 1; i < x.size(); ++i) s = std::max (s, (double) std::abs (x[i] - x[i - 1])); return s; };
        const double own = largestStep (ref.first), step = std::max (largestStep (y.first), largestStep (y.second));
        const size_t settled = on + (size_t) (0.02 * fs) + 64 + (size_t) e.latency();
        double during = 0;
        for (size_t i = settled; i < off; ++i) during = std::max (during, (double) std::abs (y.first[i]));
        const double after = rmsDb (y.first, in.size() - (size_t) (0.2 * fs), in.size()), before = rmsDb (ref.first, in.size() - (size_t) (0.2 * fs), in.size());
        check (step <= 1.1 * own && during == 0.0 && std::abs (after - before) < 0.01,
               "KR-03 at " + std::to_string ((int) fs) + " Hz: largest step " + std::to_string (step / own) + " x the sine's (limit 1.1); silent while on (peak " + std::to_string (during) + "); back after off");
    }
}

/** KR-04: on, off and on again: from the second on, the output is that of an engine turning KORUPT on for the first time. */
static void reOnStartsEmpty()
{
    std::printf ("KR-04 turned on again, KORUPT starts empty\n");
    for (double fs : kRates)
        for (bool original : { false, true })
        {
            const Buf in = broadcast (fs, 3.0);
            const size_t t1 = (size_t) fs, t2 = (size_t) (2.0 * fs);
            Controls c = played (Mode::Dry);
            c.koruptOriginal = original;
            auto run = [&] (std::function<int (size_t)> on) { Engine e; e.prepare (fs); return play (e, in, c, 256, [&] (size_t i, Controls& cc, const Engine&) { cc.korupt = on (i); }); };
            const auto again = run ([&] (size_t i) { return i < t1 || i >= t2 ? 1 : 0; });
            const auto first = run ([&] (size_t i) { return i >= t2 ? 1 : 0; });
            const auto always = run ([&] (size_t) { return 1; });      // control: KORUPT that kept its state is told apart
            bool same = true, told = false;
            for (size_t i = t2; i < in.size(); ++i)
            {
                same = same && again.first[i] == first.first[i] && again.second[i] == first.second[i];
                told = told || always.first[i] != first.first[i];
            }
            check (same && told, "KR-04 at " + std::to_string ((int) fs) + " Hz, " + (original ? "as written" : "corrected") + ": bit-identical to a first turn-on" + (told ? "" : " (control FAILED: a kept state not told apart)"));
        }
}

/** KR-05 (the engine's part): PANIC with KORUPT on, sources held, gives exact silence at once, with the original turned
    back to the corrected version as requestPanic() does. Control: the original kept through PANIC sounds (F3). */
static void panicSilences()
{
    std::printf ("KR-05 PANIC with KORUPT on\n");
    for (double fs : kRates)
        for (bool original : { false, true })
            for (bool keepOriginal : { false, true })
            {
                if (keepOriginal && ! original) continue;
                const Buf in = broadcast (fs, 1.0), held ((size_t) (0.5 * fs), 0.0f);
                Engine e; e.prepare (fs);
                Controls c = played (Mode::Engine);
                c.korupt = 1; c.koruptOriginal = original; legacy (c, Controls::kPlayedDissolve, 1);
                play (e, in, c, 256);
                e.panic();
                c.koruptOriginal = keepOriginal;
                const auto y = play (e, held, c, 256);
                double peak = 0;
                for (size_t i = 0; i < held.size(); ++i) peak = std::max (peak, (double) std::max (std::abs (y.first[i]), std::abs (y.second[i])));
                const std::string at = std::to_string ((int) fs) + " Hz, " + (original ? "as written" : "corrected");
                if (! keepOriginal) check (peak == 0.0, "KR-05 at " + at + ": exact silence from the first sample after PANIC (peak " + std::to_string (peak) + ")");
                else check (peak > 1e-3, "KR-05 control at " + at + ": the original kept through PANIC sounds on silence (peak " + std::to_string (peak) + ")");
            }
}

/** KR-10: no allocation in processing with KORUPT on, turned on and off, in either version. Buffers and controls are
    made before the hook is armed: only the engine's process() and panic() run under it. */
static void allocatesNothing()
{
    std::printf ("KR-10 no allocation with KORUPT\n");
    watched = pthread_self();
    int total = 0;
    for (double fs : kRates)
    {
        const Buf in = broadcast (fs, 2.0);
        Buf l (in.size()), r (in.size()), silent (256, 0.0f);
        Engine e; e.prepare (fs);
        Controls c = played (Mode::Engine);
        legacy (c, Controls::kPlayedDissolve, 1);
        allocs = 0;
        malloc_logger = countAllocs;
        for (int pass = 0; pass < 2; ++pass)
        {
            for (size_t i = 0; i + 256 <= in.size(); i += 256)
            {
                const int quarter = (int) (4.0 * (double) i / fs);
                c.korupt = quarter % 2 == 0 ? 1 : 0;
                c.koruptOriginal = quarter >= 4;
                c.kp[kKoruptRate] = (float) (i % 7) / 7.0f;
                e.process (in.data() + i, in.data() + i, silent.data(), l.data() + i, r.data() + i, 256, c);
            }
            e.panic();
        }
        malloc_logger = nullptr;
        total += allocs.load();
    }
    allocs = 0;
    malloc_logger = countAllocs;
    { std::vector<float> probe (4096, 1.f); total += probe[7] == 2.f; }      // an allocation the hook must see
    malloc_logger = nullptr;
    check (allocs.load() > 0, "control: the hook counts an allocation on this thread");
    check (total == 0, "KR-10 no allocation in the engine's processing with KORUPT on, off, in both versions, at three rates: " + std::to_string (total));
}

/** KR-11: figures only. The level reaching KORUPT (the mono excitation) and leaving it, for the radio as KI-01 renders it
    and for LOCAL, set against the pilot's opening level (a sine opens tracking fully at -40 dBFS). A reference channel
    stands for the engine's: KR-02 holds them equal. */
static void levelsReport()
{
    std::printf ("KR-11 the level that reaches KORUPT and leaves it (figures, no limit)\n");
    const double fs = 48000.0, seconds = 20.0;
    Buf local ((size_t) (fs * seconds));
    { TestSource t; t.prepare (fs); for (auto& v : local) v = t.next(); }
    const std::pair<const char*, Buf> sources[] = { { "radio (KI-01's stand-in)", broadcast (fs, seconds) }, { "LOCAL", local } };
    for (const auto& [name, x] : sources)
        for (bool original : { false, true })
        {
            korupt::Channel ch = reference (fs, original);
            Buf out (x.size());
            double peak = 0, open = 0, tracking = 0;
            for (size_t i = 0; i < x.size(); ++i)
            {
                const auto r = ch.process (x[i]);
                out[i] = (original ? kKoruptOriginalTrim : 1.0f) * r.mixed;
                peak = std::max (peak, (double) std::abs (x[i]));
                open += r.tracking >= 0.99f;
                tracking += r.tracking;
            }
            std::printf ("  %-26s %-10s in: RMS %6.1f dBFS, peak %6.1f dBFS; tracking: mean %.2f, fully open %4.1f %% of the time; out: RMS %6.1f dBFS\n",
                         name, original ? "as written" : "corrected", rmsDb (x, 0, x.size()), 20.0 * std::log10 (peak + 1e-30),
                         tracking / (double) x.size(), 100.0 * open / (double) x.size(), rmsDb (out, 0, out.size()));
        }
    // and what the instrument then plays: the radio stand-in in the default patch, default controls, ROOM off
    const Buf radio = broadcast (fs, seconds);
    for (Mode mode : { Mode::Engine, Mode::Dry })
        for (int on : { 0, 1 })
        {
            Engine e; e.prepare (fs);
            Controls c = played (mode);
            c.korupt = on;
            const auto y = play (e, radio, c, 256);
            double peak = 0;
            for (size_t i = 0; i < y.first.size(); ++i) peak = std::max (peak, (double) std::max (std::abs (y.first[i]), std::abs (y.second[i])));
            std::printf ("  the instrument, %-6s KORUPT %-3s: out RMS %6.1f dBFS (left), peak %6.1f dBFS (the ceiling is %.1f)\n", mode == Mode::Engine ? "ENGINE" : "DRY",
                         on ? "on" : "off", rmsDb (y.first, 0, y.first.size()), 20.0 * std::log10 (peak + 1e-30), 20.0 * std::log10 (Engine::kCeiling));
        }
}

int main (int argc, char** argv)
{
    if (argc > 3 && std::string (argv[1]) == "--dump") return dump (argv[2], argv[3]) == 0 ? 0 : 1;
    const bool print = argc > 1 && std::string (argv[1]) == "--print-digests";
    std::printf ("KORUPT in the instrument, docs/p1/KORUPT.md section 8\n");
    offIsTheEngineBefore (print);
    if (print) return 0;
    offStopsRunning();
    placeIsTheExcitation();
    togglesFade();
    reOnStartsEmpty();
    panicSilences();
    allocatesNothing();
    levelsReport();
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

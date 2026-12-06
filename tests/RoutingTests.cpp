// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// P2's routing (docs/p2/ROUTING.md). ctest: wildband_routing_tests.
// RT-01's oracle (section 11, A5): digests of every output sample, rendered by this test from the engine as it was before
// the routing changed it (7e5afd9), and committed with it. They cover what LI-01's digests do not: LOOP capturing and
// playing, a swap to LOCAL and back mid-render, and control cables other than the default patch's, with the microphone's
// features moving. LI-01 (wildband_loop_integration_tests) covers every model, DISSOLVE place, mode, ROOM and KORUPT.
#include "../src/Engine.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace wildband;
using Buf = std::vector<float>;

static int checks = 0, failures = 0;
static void check (bool ok, const std::string& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.c_str()); }

static const double kRates[] = { 44100.0, 48000.0, 96000.0 };
constexpr int kRatesN = 3, kBlock = 256;

static uint64_t fnv (uint64_t h, const float* x, size_t n)
{
    for (size_t i = 0; i < n; ++i) { uint32_t b; std::memcpy (&b, &x[i], 4); for (int k = 0; k < 4; ++k) { h ^= (b >> (8 * k)) & 0xffu; h *= 0x100000001b3ull; } }
    return h;
}
static uint64_t digest (const Buf& l, const Buf& r) { return fnv (fnv (0xcbf29ce484222325ull, l.data(), l.size()), r.data(), r.size()); }

// ---- the oracle's configurations
enum Oracle : int
{
    kLoopPlain, kLoopRoom, kLoopKorupt, kLoopBoth, kLoopDry,      // LOOP captured at 0.5 to 2 s, then played, marked, moved, stopped and played again
    kSwap, kSwapBoth,                                              // the audio cable to LOCAL at 2 s, back to RADIO at 4 s
    kNoControl, kOtherControl, kDefaultMic,                        // no control cable; other control cables and depths; the default patch with the microphone moving
    kOracles
};
static const char* const oracleNames[kOracles] = { "LOOP", "LOOP, ROOM on", "LOOP, KORUPT on", "LOOP, ROOM and KORUPT on", "LOOP, DRY",
    "a swap to LOCAL and back", "a swap to LOCAL and back, ROOM and KORUPT on", "no control cable", "other control cables", "the default patch, the microphone moving" };

static Graph swapped()
{
    Graph g = Graph::defaultPatch();
    g.disconnect (kRadioAudioOut, kResAudioIn);
    g.connect (kLocalAudioOut, kResAudioIn);
    return g;
}
static Graph noControl()
{
    Graph g;
    g.connect (kRadioAudioOut, kResAudioIn);
    return g;
}
static Graph otherControl()
{
    Graph g;
    g.connect (kRadioAudioOut, kResAudioIn);
    g.connect (kRadioLevelOut, kResPitchIn, 0.6f);
    g.connect (kRoomBrightnessOut, kResFeedbackIn, -0.5f);
    g.connect (kRadioActivityOut, kResExciteIn, 0.8f);
    g.connect (kRoomActivityOut, kSpaceTimeIn);
    g.connect (kRoomLevelOut, kSpaceCutoffIn, -1.0f);
    g.connect (kRadioLevelOut, kSpaceReverbIn, 0.4f);
    return g;
}

/** 6 s in blocks of 256, every knob moved every 0.1 to 0.5 s by a seeded script, as LI-01's render. */
static void render (double fs, int config, Buf& outL, Buf& outR, bool events = true)
{
    const bool loop = events && config <= kLoopDry, swap = events && (config == kSwap || config == kSwapBoth);
    const bool room = config == kLoopRoom || config == kLoopBoth || config == kSwapBoth || config == kOtherControl;
    const bool korupt = config == kLoopKorupt || config == kLoopBoth || config == kSwapBoth;
    const bool mic = config == kOtherControl || config == kDefaultMic;
    const size_t n = (size_t) (fs * 6.0);
    Buf radio (n), local (n);
    outL.assign (n, 0.0f); outR.assign (n, 0.0f);
    TestSource broadcast, test;
    broadcast.prepare (fs * 0.73); test.prepare (fs);
    for (size_t i = 0; i < n; ++i) { radio[i] = 1.6f * broadcast.next(); local[i] = test.next(); }
    Engine e;
    e.prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.dissolve = Controls::kPlayedDissolve;
    c.mode = config == kLoopDry ? Mode::Dry : Mode::Engine;
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
    c.space = room ? 1 : 0;
    c.korupt = korupt ? 1 : 0;
    c.plan = RoutingPlan::fromGraph (config == kNoControl ? noControl() : config == kOtherControl ? otherControl() : Graph::defaultPatch());
    std::mt19937 g (11000u + (unsigned) config), k (13000u + (unsigned) config), m (17000u + (unsigned) config);
    auto u = [&] { return (float) (g() % 1000) / 999.0f; };
    auto press = [&] (LoopAction a) { ++c.la[(size_t) a]; };
    size_t nextMove = 0;
    for (size_t s = 0; s < n;)
    {
        const double t = (double) s / fs, next = (double) (s + kBlock) / fs;
        auto crosses = [&] (double at) { return t <= at && at < next; };
        if (s >= nextMove)
        {
            c.p[g() % kNumParams] = u();
            c.p[kLevel] = std::max (0.35f, c.p[kLevel]);
            c.detune = g() % 3 == 0 ? u() : 0.0f;
            if (room) c.sp[g() % kNumSpaceParams] = u();
            if (korupt) c.kp[k() % kNumKoruptParams] = (float) (k() % 1000) / 999.0f;
            if (loop && t > 2.0) c.lp[g() % kNumLoopParams] = u();
            nextMove = s + (size_t) (fs * (0.1 + 0.4 * u()));
        }
        if (mic)      // a seeded walk of the microphone's three features, as EnvBus::read gives them
        {
            auto walk = [&] (float& v) { v = clamp01 (v + 0.08f * ((float) (m() % 1000) / 999.0f - 0.5f)); };
            walk (c.room.level); walk (c.room.activity); walk (c.room.brightness);
        }
        if (loop)
        {
            if (crosses (0.5) || crosses (2.0)) press (kLoopCapture);
            if (crosses (3.0)) press (kLoopMark);
            if (crosses (3.5)) press (kLoopNext);
            if (crosses (4.5) || crosses (5.0)) press (kLoopPlay);
        }
        if (swap && crosses (2.0)) c.plan = RoutingPlan::fromGraph (swapped());
        if (swap && crosses (4.0)) c.plan = RoutingPlan::fromGraph (Graph::defaultPatch());
        const int block = (int) std::min<size_t> (kBlock, n - s);
        e.process (radio.data() + s, radio.data() + s, local.data() + s, outL.data() + s, outR.data() + s, block, c);
        s += (size_t) block;
    }
}

// Rendered from the engine at 7e5afd9 by `wildband_routing_tests --print-digests`, before the routing's first edit to it
#include "RoutingOracleDigests.inc"

/** RT-01: the oracle's renders, sample for sample, as the engine before the routing gave them. */
static void oracle (bool print)
{
    std::printf ("RT-01 the oracle (ROUTING.md section 11, A5): %d configurations at 44.1, 48 and 96 kHz\n", kOracles);
    uint64_t got[kRatesN][kOracles] = {};
    for (int ri = 0; ri < kRatesN; ++ri)
        for (int config = 0; config < kOracles; ++config)
        {
            Buf l, r;
            render (kRates[ri], config, l, r);
            got[ri][config] = digest (l, r);
        }
    if (print)
    {
        std::printf ("static const uint64_t kOracle[%d][%d] = {\n", kRatesN, kOracles);
        for (int ri = 0; ri < kRatesN; ++ri)
        {
            std::printf ("    { ");
            for (int config = 0; config < kOracles; ++config) std::printf ("0x%016llxull, ", (unsigned long long) got[ri][config]);
            std::printf ("},\n");
        }
        std::printf ("};\n");
        return;
    }
    for (int config = 0; config < kOracles; ++config)
    {
        int same = 0;
        for (int ri = 0; ri < kRatesN; ++ri) same += got[ri][config] == kOracle[ri][config];
        check (same == kRatesN, std::string ("RT-01 ") + oracleNames[config] + ": every sample as before the routing (" + std::to_string (same) + " of 3 rates)");
    }
    // the controls: LOOP's presses and the swap are in the renders (without them, other samples); the renders differ
    int heard = 0;
    for (const int config : { (int) kLoopPlain, (int) kLoopBoth, (int) kLoopDry, (int) kSwap, (int) kSwapBoth })
    {
        Buf l, r;
        render (48000.0, config, l, r, false);
        heard += digest (l, r) != kOracle[1][config];
    }
    check (heard == 5 && kOracle[1][kLoopPlain] != kOracle[1][kLoopRoom], "RT-01 control: without LOOP's presses or the swap, those renders differ (" + std::to_string (heard) + " of 5)");
}

int main (int argc, char** argv)
{
    const bool print = argc > 1 && std::string (argv[1]) == "--print-digests";
    std::printf ("P2's routing, docs/p2/ROUTING.md\n");
    oracle (print);
    if (print) return 0;
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

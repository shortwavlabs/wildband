// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// P2's routing (docs/p2/ROUTING.md). ctest: wildband_routing_tests.
// RT-01's oracle (section 11, A5): digests of every output sample, rendered by this test from the engine as it was before
// the routing changed it (7e5afd9), and committed with it. They cover what LI-01's digests do not: LOOP capturing and
// playing, a swap to LOCAL and back mid-render, and control cables other than the default patch's, with the microphone's
// features moving. Two more were rendered at 9a0dbf2 (its ten others still the same samples), before the modules' ports:
// DISSOLVE's places, the mode, KORUPT and ROOM switched mid-render; and tuner static with retunes and PANIC. LI-01 (wildband_loop_integration_tests) covers every model, DISSOLVE place, mode, ROOM and KORUPT.
#define WILDBAND_ENGINE_PROBE 1      // the engine's test probe (A16): reads, never changes a sample
#include "../src/Engine.h"
#include "../src/ReceiverControl.h"
#include "DemoPatches.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#include <pthread.h>
#include <unistd.h>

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
    kMoves, kHiss,                                                 // (9a0dbf2) DISSOLVE's places, the mode, KORUPT and ROOM switched mid-render; tuner static, with PANIC
    kOracles
};
static const char* const oracleNames[kOracles] = { "LOOP", "LOOP, ROOM on", "LOOP, KORUPT on", "LOOP, ROOM and KORUPT on", "LOOP, DRY",
    "a swap to LOCAL and back", "a swap to LOCAL and back, ROOM and KORUPT on", "no control cable", "other control cables", "the default patch, the microphone moving",
    "DISSOLVE's places, the mode, KORUPT and ROOM switched", "tuner static, retunes and PANIC" };

static Graph swapped()
{
    Graph g = legacyDefault();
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

/** A plan of before Stage 2, by migration (A51, section 16.2): its cables, DISSOLVE's place and ROOM's switch */
static RoutingPlan migrated (const Graph& cables, int dissolve, int space) { return RoutingPlan::fromGraph (migrate ({ .cables = cables, .dissolve = dissolve, .space = space }).graph); }
/** A demo patch as an older build played it with DISSOLVE at `dissolve` and ROOM's switch at `space`, by migration */
static PatchState asPlayed (Legacy L, int dissolve, int space) { L.dissolve = dissolve; L.space = space; return migrate (L); }

/** A56's sensitivity report (--sensitivity) only: the swap's instants moved, ROOM's and KORUPT's switches forced (-1: the configuration's) */
static double swapShift = 0.0;
static int forceRoom = -1, forceKorupt = -1;
static int keepHeard = -1;      // A56's --kept only: the first free mixer channel (0 to 3); it and the ones after it, muted, hear kKept throughout
static bool logRunning = false;      // A56's --kept: each change of Engine::running for kKept's nodes, with its time
static bool keptRefused = false;
static const int kKept[] = { kRingsAudioOut, kDissolveAudioOut, kDissolveBAudioOut, kReferenceAudioOut, kVoiceWetAudioOut, kKoruptMixedOut, kFilterAudioOut, kDelayAudioOut, kReverbAudioOut };
/** 6 s in blocks of 256, every knob moved every 0.1 to 0.5 s by a seeded script, as LI-01's render. */
static std::function<void (const Engine&)> rowProbe;      // A57: rt01-10's probe points, sample by sample (--rt0110-probe)
static std::vector<float> replayRings;      // A57's experiment (a): RINGS IN as A51's engine read it (left, right per sample), after RD10's gate
static bool ringsAtTheMove = false;         // A57's experiment (b): RINGS OUT also into muted channel 4 wherever DISSOLVE is not INSTEAD
static std::vector<float> replayRoom;       // A57's experiment (r): FILTER IN as A51's engine read it, likewise
static std::vector<float> replayKorupt;     // A57's experiment (k): KORUPT IN as A51's engine read it, likewise (rt01-6)
static bool earlyRestarts = false;          // A57's experiment (c): the two moves that start RINGS again (1.3 and 4.8 s) one block earlier
static void render (double fs, int config, Buf& outL, Buf& outR, bool events = true)
{
    const bool loop = events && config <= kLoopDry, swap = events && (config == kSwap || config == kSwapBoth);
    const bool room = forceRoom >= 0 ? forceRoom == 1 : config == kLoopRoom || config == kLoopBoth || config == kSwapBoth || config == kOtherControl;
    const bool korupt = forceKorupt >= 0 ? forceKorupt == 1 : config == kLoopKorupt || config == kLoopBoth || config == kSwapBoth;
    const bool mic = config == kOtherControl || config == kDefaultMic;
    const bool moves = config == kMoves, hiss = config == kHiss;
    const size_t n = (size_t) (fs * 6.0);
    Buf radio (n), local (n);
    outL.assign (n, 0.0f); outR.assign (n, 0.0f);
    TestSource broadcast, test;
    broadcast.prepare (fs * 0.73); test.prepare (fs);
    for (size_t i = 0; i < n; ++i) { radio[i] = 1.6f * broadcast.next(); local[i] = test.next(); }
    Engine e;
    e.prepare (fs);
    if (rowProbe) e.eachSample = rowProbe;
    size_t at = 0;      // samples done: the replay's position
    if (! replayRings.empty() || ! replayRoom.empty() || ! replayKorupt.empty())
    {
        e.eachSample = [&at] (const Engine& en) { ++at; if (rowProbe) rowProbe (en); };
        e.replace = [&at] (int input, float& l, float& r) {
            if (input == kRingsAudioIn && 2 * at + 1 < replayRings.size()) { l = replayRings[2 * at]; r = replayRings[2 * at + 1]; }
            if (input == kFilterAudioIn && 2 * at + 1 < replayRoom.size()) { l = replayRoom[2 * at]; r = replayRoom[2 * at + 1]; }
            if (input == kKoruptAudioIn && 2 * at + 1 < replayKorupt.size()) { l = replayKorupt[2 * at]; r = replayKorupt[2 * at + 1]; }
        };
    }
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.mode = config == kLoopDry ? Mode::Dry : Mode::Engine;
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
    c.korupt = korupt || moves || hiss ? 1 : 0;
    // "WILDBAND" and its switches, by migration (A51, section 16.2)
    Legacy L { .cables = config == kNoControl ? noControl() : config == kOtherControl ? otherControl() : legacyDefault(), .dissolve = Controls::kPlayedDissolve, .space = room || moves ? 1 : 0 };
    auto play = [&c] (const Legacy& from)
    {
        PatchState p = migrate (from);
        if (keepHeard >= 0)      // kKept's outputs, kMaxFanIn to a channel, from keepHeard on; each cable checked
            for (int k = 0; k < (int) std::size (kKept); ++k)
            {
                const int ch = keepHeard + k / kMaxFanIn;
                if (ch >= kNumChannels || p.graph.connect (kKept[k], kMixerIn1 + ch) != ConnectError::None) keptRefused = true;
                else c.mx[(size_t) (kMixMute1 + ch)] = 1.0f;
            }
        if (ringsAtTheMove && from.dissolve != 1)
        {
            if (p.graph.connect (kRingsAudioOut, kMixerIn4) != ConnectError::None) keptRefused = true;
            else c.mx[(size_t) kMixMute4] = 1.0f;
        }
        apply (p, c);
    };
    play (L);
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
        if (moves && events)      // every DISSOLVE place in turn (alone: the resonator rests, then returns), with the mode, KORUPT and ROOM
        {
            static const double at[] = { 0.6, 1.3, 2.0, 2.7, 3.4, 4.1, 4.8, 5.4 };
            static const int place[] = { 1, 2, 3, 4, 0, 1, 4, 2 };
            for (int k = 0; k < 8; ++k)
                if (crosses (at[k] + swapShift - (earlyRestarts && (k == 1 || k == 6) ? (double) kBlock / fs : 0.0)))      // A56's --moved: each move 1.5 blocks later
                {
                    L.dissolve = place[k];
                    if (k == 2) c.korupt = 0;
                    if (k == 3) L.space = 0;
                    if (k == 4) c.mode = Mode::Reference;
                    if (k == 5) { c.korupt = 1; c.mode = Mode::Engine; }
                    if (k == 6) L.space = 1;
                    if (k == 7) c.mode = Mode::Dry;
                    play (L);
                }
        }
        if (hiss && events)       // the receiver fetching, retuned, arriving; PANIC; fetching again
        {
            c.p[kStatic] = std::max (0.6f, c.p[kStatic]);
            if (crosses (1.0) || crosses (4.2)) { c.gap = 1.0f; ++c.request; }
            if (crosses (2.0)) ++c.request;
            if (crosses (3.0)) c.gap = 0.5f;
            if (crosses (3.5)) c.gap = 0.0f;
            if (crosses (4.0)) e.panic();
        }
        if (swap && crosses (2.0 + swapShift)) { L.cables = swapped(); apply (migrate (L), c); }
        if (swap && crosses (4.0 + swapShift)) { L.cables = legacyDefault(); apply (migrate (L), c); }
        const int block = (int) std::min<size_t> (kBlock, n - s);
        e.process (radio.data() + s, radio.data() + s, local.data() + s, outL.data() + s, outR.data() + s, block, c);
        s += (size_t) block;
        if (logRunning)
        {
            static const int nodes[] = { kNodeRings, kNodeDissolve, kNodeDissolveB, kNodeReference, kNodeVoiceWet, kNodeKorupt, kNodeFilter, kNodeDelay, kNodeReverb };
            static const char* names[] = { "RINGS", "DISSOLVE A", "DISSOLVE B", "REFERENCE", "VOICE WET", "KORUPT", "FILTER", "DELAY", "REVERB" };
            static bool was[std::size (nodes)];
            for (size_t k = 0; k < std::size (nodes); ++k)
                if (const bool now = e.running (nodes[k]); s == (size_t) block || now != was[k])
                {
                    if (s > (size_t) block || ! now) std::printf ("    %.3f s  %-10s %s\n", (double) s / fs, names[k], now ? "runs" : "stopped");
                    was[k] = now;
                }
        }
    }
}

// Rendered from the engine at 7e5afd9 by `wildband_routing_tests --print-digests`, before the routing's first edit to it
#include "RoutingOracleDigests.inc"
// A57: six rows re-baselined, in a table of their own (the oracle above kept)
#include "RoutingOracleA57.inc"
// A60: the two swap rows restated to the engine the owner auditioned, in a table of their own (the oracle above kept)
#include "RoutingOracleA60.inc"
/** The digest a row is judged against: its A57 re-baseline for the six rows, its A60 restatement for the two swap rows, the
    oracle's for the others */
static uint64_t inForce (int ri, int config)
{
    for (int k = 0; k < 6; ++k) if (kRebaselinedA57[k] == config) return kOracleA57[ri][k];
    for (int k = 0; k < 2; ++k) if (kRestatedA60[k] == config) return kOracleA60[ri][k];
    return kOracle[ri][config];
}
static bool rebaselined (int config) { return std::find (std::begin (kRebaselinedA57), std::end (kRebaselinedA57), config) != std::end (kRebaselinedA57); }
static bool restated (int config) { return config == kRestatedA60[0] || config == kRestatedA60[1]; }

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
        int same = 0, now = 0;
        for (int ri = 0; ri < kRatesN; ++ri) { same += got[ri][config] == kOracle[ri][config]; now += got[ri][config] == inForce (ri, config); }
        if (! rebaselined (config) && ! restated (config))
        {
            check (same == kRatesN, std::string ("RT-01 ") + oracleNames[config] + ": every sample as before the routing (" + std::to_string (same) + " of 3 rates)");
            continue;
        }
        std::printf ("  report  RT-01 %s: against the oracle (kept), every sample as before the routing at %d of 3 rates\n", oracleNames[config], same);
        check (now == kRatesN, std::string ("RT-01 ") + oracleNames[config]
                                   + (restated (config) ? ": every sample as the engine auditioned in p2-routing-4 (A60, R3: the owner passed the transition by ear; rendered at 12a10f6; not sample-equal to the oracle) ("
                                                        : ": every sample as at its re-baseline (A57, R3: rendered at 7cb0b8f, D7 rounding-level against the oracle's samples) (")
                                   + std::to_string (now) + " of 3 rates)");
    }
    // the controls: LOOP's presses and the swap are in the renders (without them, other samples); the renders differ from
    // the digest each row is judged against
    int heard = 0;
    for (const int config : { (int) kLoopPlain, (int) kLoopBoth, (int) kLoopDry, (int) kSwap, (int) kSwapBoth, (int) kMoves, (int) kHiss })
    {
        Buf l, r;
        render (48000.0, config, l, r, false);
        heard += digest (l, r) != inForce (1, config);
    }
    check (heard == 7 && inForce (1, kLoopPlain) != inForce (1, kLoopRoom), "RT-01 control: without LOOP's presses, the swap, the switches or the static, those renders differ (" + std::to_string (heard) + " of 7)");
}

/** A51: RT-01's renders kept sample for sample, before Stage 2 changes the engine, so that D7 can measure what changes
    (EXPLICIT-PATCHING.md §6). Each is checked against the oracle's digest first: the files are the oracle's samples.
    One file per configuration and rate, stereo interleaved, 32-bit float, little-endian (rt01-CONFIG-RATE.f32). */
static std::string fixtures();
static int dumpOracle (const std::string& dir, const std::string& patches = fixtures(), bool trimMixed = false)
{
    static_assert (std::endian::native == std::endian::little);
    int bad = 0;
    // --dump-q5 (section 16.9): only the demo patches that folder has, as dp-N. --dump-trimmed (A56): DP-3, 4, 7 and 8 with
    // A31's trim put back on KORUPT's MIXED on the test's side (the probe's `shape`), to compare with A51's samples
    const bool q5 = patches != fixtures() || trimMixed;
    for (int ri = 0; ri < kRatesN && ! q5; ++ri)
        for (int config = 0; config < kOracles; ++config)
        {
            Buf l, r;
            render (kRates[ri], config, l, r);
            const bool same = digest (l, r) == kOracle[ri][config];
            std::vector<float> lr (2 * l.size());
            for (size_t i = 0; i < l.size(); ++i) { lr[2 * i] = l[i]; lr[2 * i + 1] = r[i]; }
            const std::string path = dir + "/rt01-" + std::to_string (config) + "-" + std::to_string ((int) kRates[ri]) + ".f32";
            std::ofstream f (path, std::ios::binary);
            f.write (reinterpret_cast<const char*> (lr.data()), (std::streamsize) (lr.size() * sizeof (float)));
            const bool written = (bool) f;
            bad += ! same || ! written;
            std::printf ("%s  %s, %s at %d Hz: digest %s the oracle's, %zu frames\n", same && written ? "ok  " : "FAIL", path.c_str(),
                         oracleNames[config], (int) kRates[ri], same ? "equals" : "DIFFERS FROM", l.size());
        }
    // Not in the oracle: DISSOLVE's four places held (the default patch, the knobs at their defaults), and the 14 demo patches
    // as saved (LOOP capturing at 0.5 s, playing from 1.5 s), 4 s each. No digest to check them against: each is rendered
    // twice and the two must be the same, sample for sample.
    auto extra = [&] (const std::string& name, double fs, const std::function<void (Controls&)>& set)
    {
        const size_t n = (size_t) (fs * 4.0);
        Buf radio (n), local (n), l[2], r[2];
        TestSource broadcast, test;
        broadcast.prepare (fs * 0.73); test.prepare (fs);
        for (size_t i = 0; i < n; ++i) { radio[i] = 1.6f * broadcast.next(); local[i] = test.next(); }
        for (int t = 0; t < 2; ++t)
        {
            Engine e;
            e.prepare (fs);
            if (trimMixed) e.shape = [] (int output, float& l, float& r) { if (output == kKoruptMixedOut) { l *= kKoruptOutTrim; r *= kKoruptOutTrim; } };
            Controls c;
            for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
            c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
            set (c);
            l[t].assign (n, 0.0f); r[t].assign (n, 0.0f);
            for (size_t i = 0; i < n; i += kBlock)
            {
                if (i == (size_t) (0.5 * fs) / kBlock * kBlock || i == (size_t) (1.5 * fs) / kBlock * kBlock) ++c.la[kLoopCapture];
                const int block = (int) std::min<size_t> (kBlock, n - i);
                e.process (&radio[i], &radio[i], &local[i], &l[t][i], &r[t][i], block, c);
            }
        }
        const bool same = digest (l[0], r[0]) == digest (l[1], r[1]);
        std::vector<float> lr (2 * n);
        for (size_t i = 0; i < n; ++i) { lr[2 * i] = l[0][i]; lr[2 * i + 1] = r[0][i]; }
        const std::string path = dir + "/" + name + "-" + std::to_string ((int) fs) + ".f32";
        std::ofstream f (path, std::ios::binary);
        f.write (reinterpret_cast<const char*> (lr.data()), (std::streamsize) (lr.size() * sizeof (float)));
        const bool written = (bool) f;
        bad += ! same || ! written;
        std::printf ("%s  %s: rendered twice, %s, digest %016llx, %zu frames\n", same && written ? "ok  " : "FAIL", path.c_str(),
                     same ? "the same" : "DIFFERENT", (unsigned long long) digest (l[0], r[0]), n);
    };
    for (const double fs : kRates)
    {
        for (int place = 1; place <= 4 && ! q5; ++place)
            extra ("dissolve-" + std::to_string (place), fs, [&] (Controls& c) { apply (legacyInstrument (place), c); });
        for (int k = 1; k <= kNumDemoPatches; ++k)
        {
            if (q5 && ! std::ifstream (patches + "/DP-" + std::to_string (k) + ".patch")) continue;
            if (trimMixed && k != 3 && k != 4 && k != 7 && k != 8) continue;
            const auto d = loadDemoPatch (patches, k);
            bad += ! d.ok;
            extra ("dp-" + std::to_string (k), fs, [&] (Controls& c) { apply (d.state, c); c.mx = d.mx; c.korupt = d.korupt; });
        }
    }
    return bad == 0 ? 0 : 1;
}

// ---- RT-06: the graph's rules (section 4, A1), from WILDBAND's requirements, over the real registry
struct Cable { int from, to; };
/** No loop but through LOOP's input, found by another method than Graph::check's search: processors with nothing coming
    in are taken away until none can be; a loop is what is left. */
static bool acyclic (const std::vector<Cable>& cables)
{
    bool gone[kNumNodes] = {};
    for (int round = 0; round < kNumNodes; ++round)
        for (int n = 0; n < kNumNodes; ++n)
        {
            if (gone[n]) continue;
            bool fed = false;
            for (const auto& c : cables)
                fed = fed || (ports[c.to].type == PortType::Audio && c.to != kLoopAudioIn && ports[c.to].node == n && ! gone[ports[c.from].node]);
            if (! fed) gone[n] = true;
        }
    for (const bool g : gone) if (! g) return false;
    return true;
}
/** A patch of these cables alone (Stage 2, A51). A cable refused fails a check, so that no test runs on less than it says */
static Graph wired (std::initializer_list<Cable> list)
{
    Graph g;
    for (const auto& k : list)
        if (const auto e = g.connect (k.from, k.to); e != ConnectError::None)
            check (false, std::string ("a test's cable refused: ") + ports[k.from].id + " -> " + ports[k.to].id + " (" + describe (e) + ")");
    return g;
}
/** RT-36 (A51): the radio through the resonator, DISSOLVE B, VOICE WET and VOICE BLEND's WET into LOOP; LOOP into channel 2.
    `closed`: LOOP's output back into the resonator, the loop closed through LOOP IN */
static Graph rt36Loop (bool closed)
{
    Graph g = wired ({ { kRadioAudioOut, kRingsAudioIn }, { kRingsAudioOut, kDissolveBAudioIn }, { kDissolveBAudioOut, kVoiceWetEngineIn },
                       { kVoiceWetAudioOut, kVoiceBlendWetIn }, { kResAudioOut, kLoopAudioIn }, { kLoopAudioOut, kMixerIn2 }, { kMixerMixOut, kMasterAudioIn } });
    if (closed && g.connect (kLoopAudioOut, kRingsAudioIn) != ConnectError::None) check (false, "RT-36's loop refused");
    return g;
}
static std::vector<Cable> cablesOf (const Graph& g)
{
    std::vector<Cable> v;
    for (int i = 0; i < g.size(); ++i) v.push_back ({ g[i].from, g[i].to });
    return v;
}
/** Section 4's verdict for one more cable, in Graph::check's order of reasons */
static ConnectError expected (const Graph& g, int from, int to)
{
    if (from < 0 || from >= kNumPorts || to < 0 || to >= kNumPorts) return ConnectError::UnknownPort;
    const auto &a = ports[from], &b = ports[to];
    const bool aOut = a.direction == PortDirection::Output, bOut = b.direction == PortDirection::Output;
    if (aOut && bOut) return ConnectError::OutputToOutput;
    if (! aOut && ! bOut) return ConnectError::InputToInput;
    if (! aOut) return ConnectError::Reversed;
    if (b.type == PortType::Gate ? a.type != PortType::CV : a.type != b.type) return ConnectError::TypeMismatch;      // GD-1 (A74): a gate takes a CV output
    if (a.node == b.node) return ConnectError::SelfConnection;
    auto cables = cablesOf (g);
    int into = 0;
    for (const auto& c : cables) { if (c.from == from && c.to == to) return ConnectError::Duplicate; into += c.to == to; }
    if (into >= (b.type == PortType::Trigger || b.type == PortType::Gate ? 1 : 4)) return ConnectError::FanIn;      // RD7: four audio cables; four control (D2, A66); one trigger; one gate (GD-3)
    if (g.size() >= 64) return ConnectError::Full;
    cables.push_back ({ from, to });
    if (! acyclic (cables)) return ConnectError::Cycle;                                            // RD8: only LOOP's input closes a loop
    return ConnectError::None;
}
static bool sameGraph (const Graph& x, const Graph& y)
{
    if (x.size() != y.size()) return false;
    for (int i = 0; i < x.size(); ++i) if (x[i].from != y[i].from || x[i].to != y[i].to || x[i].depth != y[i].depth) return false;
    return true;
}
/** A valid graph is one every cable of which the rest would accept, with no loop, within the limits */
static bool validGraph (const Graph& g)
{
    if (g.size() > Graph::kMaxConnections || ! acyclic (cablesOf (g))) return false;
    for (int i = 0; i < g.size(); ++i)
    {
        Graph rest = g;
        rest.disconnect (g[i].from, g[i].to);
        if (rest.check (g[i].from, g[i].to) != ConnectError::None) return false;
    }
    return true;
}
static Graph randomGraph (std::mt19937& rng, int tries)
{
    Graph g;
    for (int k = 0; k < tries; ++k)
    {
        const int from = (int) (rng() % kFirstInput), to = kFirstInput + (int) (rng() % kNumInputs);
        g.connect (from, to, (float) ((int) (rng() % 201) - 100) / 100.0f);
    }
    return g;
}

static void graphRules()
{
    std::printf ("RT-06 the graph's rules (section 4, A1), over the registry's %d ports\n", kNumPorts);
    std::mt19937 rng (606);
    // every verdict, for every pair of ports (and a port either side of the registry), on graphs of every size
    long long pairs = 0, wrong = 0, seen[16] = {}, loopsAllowed = 0;
    std::vector<Graph> bases { Graph(), wildbandPatch().graph };
    for (int k = 0; k < 300; ++k) bases.push_back (randomGraph (rng, 1 + k % 120));
    for (const auto& g : bases)
        for (int from = -1; from <= kNumPorts; ++from)
            for (int to = -1; to <= kNumPorts; ++to)
            {
                const auto got = g.check (from, to), want = expected (g, from, to);
                ++pairs; wrong += got != want; ++seen[(int) got];
                if (got != want && wrong < 6) std::printf ("    %s -> %s: check %d, section 4 %d\n", from >= 0 && from < kNumPorts ? ports[from].id : "?", to >= 0 && to < kNumPorts ? ports[to].id : "?", (int) got, (int) want);
                if (got == ConnectError::None && to == kLoopAudioIn) { auto c = cablesOf (g); c.push_back ({ from, to }); Graph h; for (auto& x : c) if (x.to != kLoopAudioIn) h.connect (x.from, x.to); loopsAllowed += h.reaches (ports[to].node, ports[from].node); }
            }
    check (wrong == 0, "RT-06 every verdict as section 4 gives it: " + std::to_string (pairs) + " pairs on " + std::to_string (bases.size()) + " graphs, " + std::to_string (wrong) + " wrong");
    const ConnectError each[] = { ConnectError::None, ConnectError::UnknownPort, ConnectError::OutputToOutput, ConnectError::InputToInput, ConnectError::Reversed,
                                  ConnectError::TypeMismatch, ConnectError::SelfConnection, ConnectError::Duplicate, ConnectError::FanIn, ConnectError::Cycle };
    int reasons = 0;
    for (const auto e : each) reasons += seen[(int) e] > 0;
    check (reasons == 10 && loopsAllowed > 0, "RT-06 control: each of the 10 reachable verdicts was met (" + std::to_string (reasons) + "), and loops through LOOP's input were accepted (" + std::to_string (loopsAllowed) + ")");

    // random edits: every verdict as section 4 gives it, the graph always valid, and saved, loaded, equal
    long long edits = 0, wrongEdits = 0, invalid = 0, unequal = 0;
    for (int seq = 0; seq < 400; ++seq)
    {
        Graph g;
        for (int k = 0; k < 160; ++k)
        {
            const int kind = (int) (rng() % 10), from = (int) (rng() % (kNumPorts + 2)) - 1, to = (int) (rng() % (kNumPorts + 2)) - 1;
            if (kind < 7) { const auto want = expected (g, from, to); wrongEdits += g.connect (from, to, (float) ((int) (rng() % 201) - 100) / 100.0f) != want; }
            else if (kind < 9 && g.size() > 0) { const auto c = g[(int) (rng() % (unsigned) g.size())]; g.disconnect (c.from, c.to); }
            else if (g.size() > 0) { const auto c = g[(int) (rng() % (unsigned) g.size())]; g.setDepth (c.from, c.to, (float) ((int) (rng() % 201) - 100) / 100.0f); }
            ++edits;
            invalid += ! validGraph (g);
        }
        unequal += ! sameGraph (loadPatch (savePatch (g), savePatch (g, true)), g);
    }
    check (wrongEdits == 0 && invalid == 0, "RT-06 " + std::to_string (edits) + " random edits: every verdict as section 4 gives it (" + std::to_string (wrongEdits) + " wrong), the graph always valid (" + std::to_string (invalid) + " not)");
    check (unequal == 0, "RT-06 after each of 400 edit sequences: saved, loaded, equal (" + std::to_string (unequal) + " not)");

    // A1: the same cables in any order give the same patch
    int refused = 0, differ = 0;
    for (int k = 0; k < 300; ++k)
    {
        const Graph g = randomGraph (rng, 30 + k % 90);
        std::vector<int> at ((size_t) g.size());
        for (int i = 0; i < g.size(); ++i) at[(size_t) i] = i;
        std::shuffle (at.begin(), at.end(), rng);
        Graph h;
        for (const int i : at) refused += h.connect (g[i].from, g[i].to, g[i].depth) != ConnectError::None;
        bool same = h.size() == g.size();
        for (int i = 0; same && i < g.size(); ++i) same = h.contains (g[i].from, g[i].to) && h.depthOf (g[i].from, g[i].to) == g[i].depth;      // each cable's own depth: an input may take several (D2, A66)
        differ += ! same;
    }
    check (refused == 0 && differ == 0, "RT-06 the same cables in another order: every one accepted (" + std::to_string (refused) + " refused), the same patch (" + std::to_string (differ) + " differ)");

    // the most cables a patch can hold: 12 audio inputs and 15 control inputs of four each (D2, A66): 108, beyond the 64
    Graph full;
    for (int pass = 0; pass < 3; ++pass)
        for (int from = 0; from < kFirstInput; ++from)
            for (int to = kFirstInput; to < kNumPorts; ++to) full.connect (from, to);
    const auto plan = RoutingPlan::fromGraph (full);
    int planned = 0;
    for (int i = 0; i < kNumInputs; ++i) for (const auto s : plan.source[i]) planned += s >= 0;
    check (full.size() <= Graph::kMaxConnections && full.size() >= 60 && planned == full.size() && validGraph (full) && plan.valid(),
           "RT-06 a patch filled as far as the rules let it: " + std::to_string (full.size()) + " cables (at most 64), every one in the plan (" + std::to_string (planned) + ")");
}

// ---- A1's plan: LOOP's input read late where LOOP reaches it. (Its normals and places, suspended where they would close a
// loop, are withdrawn with them: section 16.2, RT-23 (b); every such loop is now refused, RT-36)
/** Whether the plan reads LOOP's input's cable from `output` a sample late */
static bool lateFrom (const RoutingPlan& p, int output)
{
    const int i = kLoopAudioIn - kFirstInput;
    for (int k = 0; k < kMaxFanIn && p.source[i][k] >= 0; ++k) if (p.source[i][k] == output) return p.late[k];
    return false;
}
/** A loop among the plan's edges, LOOP's input's apart, if `extra` (from, to) were one more */
static bool loopWith (const RoutingPlan& p, int extraFrom, int extraTo)
{
    std::vector<std::pair<int, int>> e;
    p.forEachEdge ([&] (int from, int to, bool) { if (to != kStepLoop) e.push_back ({ from, to }); });
    if (extraFrom >= 0) e.push_back ({ extraFrom, extraTo });
    bool gone[kNumSteps] = {};
    for (int round = 0; round < kNumSteps; ++round)
        for (int s = 0; s < kNumSteps; ++s)
        {
            bool fed = false;
            for (const auto& x : e) fed = fed || (x.second == s && ! gone[x.first]);
            if (! fed) gone[s] = true;
        }
    for (const bool g : gone) if (! g) return true;
    return false;
}

static void planRules()
{
    std::printf ("A1 the plan: LOOP's input\n");
    const auto def = RoutingPlan::fromGraph (wildbandPatch().graph);
    bool early = false;
    for (const bool l : def.late) early = early || l;
    check (! early && def.valid(), "A1 \"WILDBAND\": nothing late");      // (nothing suspended, the steps in the voice's order: withdrawn with the voice)

    const auto dp9 = RoutingPlan::fromGraph (loadDemoPatch (fixtures(), 9).state.graph);
    const auto dp1 = RoutingPlan::fromGraph (loadDemoPatch (fixtures(), 1).state.graph);
    check (lateFrom (dp9, kReverbAudioOut) && ! lateFrom (dp1, kRadioAudioOut),
           "A1 LOOP's input: DP-9's reverb read a sample late; DP-1's radio not");      // (the voice's excitation: withdrawn with VOICE IN)

    // random patches: an order of the steps every edge but LOOP's late ones keeps; each late edge one LOOP reaches; no
    // loop left but through LOOP's input
    std::mt19937 rng (6061);
    int bad = 0, lateWrong = 0, lates = 0;
    for (int k = 0; k < 3000; ++k)
    {
        const Graph g = randomGraph (rng, 1 + k % 80);
        const auto p = RoutingPlan::fromGraph (g);
        int at[kNumSteps];
        for (int i = 0; i < kNumSteps; ++i) at[p.order[i]] = i;
        bool ok = p.valid() && ! loopWith (p, -1, -1);
        p.forEachEdge ([&] (int from, int to, bool late)
        {
            if (! late) { ok = ok && at[from] < at[to]; return; }
            ++lates;
            // a late edge's source is one LOOP reaches: the edge, read now, would close a loop through LOOP
            std::vector<int> todo { kStepLoop };
            bool seenFrom = false; Mask seen = maskBit (kStepLoop);
            while (! todo.empty())
            {
                const int s = todo.back(); todo.pop_back();
                seenFrom = seenFrom || s == from;
                p.forEachEdge ([&] (int f, int t, bool l) { if (f == s && ! l && ! inMask (seen, t)) { seen |= maskBit (t); todo.push_back (t); } });
            }
            lateWrong += to != kStepLoop || ! seenFrom;
        });
        bad += ! ok;
    }
    check (bad == 0, "A1 3000 random patches: every plan valid, in an order its edges keep, with no loop but through LOOP's input (" + std::to_string (bad) + " not)");
    check (lateWrong == 0 && lates > 0, "A1 every late edge is into LOOP, from a source LOOP reaches (" + std::to_string (lates) + " edges, " + std::to_string (lateWrong) + " not)");
}

// ---- A1 at the engine: a plan is checked where it is adopted, and one that is not valid leaves the engine on the plan it had
static void renderPlan (const RoutingPlan& plan, Buf& outL, Buf& outR, const RoutingPlan* had = nullptr)      // had: the plan of the first block
{
    const double fs = 48000.0;
    const size_t n = (size_t) fs;
    Buf radio (n), local (n);
    outL.assign (n, 0.0f); outR.assign (n, 0.0f);
    TestSource broadcast, test;
    broadcast.prepare (fs * 0.73); test.prepare (fs);
    for (size_t i = 0; i < n; ++i) { radio[i] = 1.6f * broadcast.next(); local[i] = test.next(); }
    Engine e;
    e.prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    for (size_t s = 0; s < n; s += kBlock)
    {
        c.plan = s == 0 && had != nullptr ? *had : plan;
        e.process (radio.data() + s, radio.data() + s, local.data() + s, outL.data() + s, outR.data() + s, (int) std::min<size_t> (kBlock, n - s), c);
    }
}

static void adoption()
{
    std::printf ("A1 at the engine: the plan checked where it is adopted\n");
    Buf l0, r0, l1, r1, l2, r2;
    const auto had = RoutingPlan::fromGraph (legacyInstrument().graph);
    renderPlan (had, l0, r0);
    auto local = RoutingPlan::fromGraph (migrate ({ .cables = swapped() }).graph);      // LOCAL into the resonator: valid, and heard
    renderPlan (local, l1, r1);
    auto broken = local;
    broken.order[1] = broken.order[0];                                    // the same patch, with a step twice and one never
    renderPlan (broken, l2, r2, &had);      // the plan it had: before Stage 2, an engine started with it (A51, section 16.2)
    check (digest (l1, r1) != digest (l0, r0), "A1 a valid plan is heard: LOCAL into the resonator changes the output");
    check (! broken.valid() && digest (l2, r2) == digest (l0, r0), "A1 a plan that is not valid is refused: the engine stays on the plan it had");
}

// ---- RT-02 to RT-05: the modules' ports. Each module driven through a cable is compared with the same module driven by its
// normal (or, for ROOM's three, with ROOM's section driven directly) with the same signal: exact, sample for sample. The
// renders run one sample at a time and read the outputs after each. No control cable (noControl), so that the radio
// reaches nothing but by audio.
struct Setup
{
    Graph g = noControl();
    Buf radio, local;
    int korupt = 0, dissolve = 0, space = 0, loopVoice = 1, koruptVoice = 1;      // as before Stage 2: played by migration (A51, section 16.2)
    PatchState meant (const Graph& cables) const { return migrate ({ .cables = cables, .dissolve = dissolve, .space = space, .koruptVoice = koruptVoice, .loopVoice = loopVoice }); }
    bool presses = false;      // LOOP: CAPTURE at 1/12 of the render, again at 1/2 (then it plays)
    std::function<void (size_t, Controls&)> at;      // before each sample
    std::function<void (size_t, const Engine&)> after;      // after each sample
};
static std::vector<Buf> probe (const Setup& s, std::initializer_list<int> outs)
{
    const size_t n = s.radio.size();
    Engine e;
    e.prepare (48000.0);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.korupt = s.korupt;
    apply (s.meant (s.g), c);
    std::vector<Buf> got (2 * outs.size(), Buf (n));
    for (size_t i = 0; i < n; ++i)
    {
        if (s.presses && (i == n / 12 || i == n / 2)) ++c.la[kLoopCapture];
        if (s.at) s.at (i, c);
        float l, r;
        e.process (&s.radio[i], &s.radio[i], &s.local[i], &l, &r, 1, c);
        if (s.after) s.after (i, e);
        size_t k = 0;
        for (const int o : outs) { got[k][i] = e.output (o, 0); got[k + 1][i] = e.output (o, 1); k += 2; }
    }
    return got;
}
static bool same (const Buf& a, const Buf& b) { return a == b; }
static bool sounds (const Buf& a) { float m = 0; for (const float x : a) m = std::max (m, std::abs (x)); return m > 1.0e-3f; }

static void portsCarry()
{
    std::printf ("RT-02 to RT-05 the modules' ports: each through a cable, as through its normal\n");
    const size_t n = 28800;      // 0.6 s at 48 kHz
    Buf s (n), r2 (n), zero (n, 0.0f);
    TestSource a, b;
    a.prepare (48000.0); b.prepare (48000.0 * 0.73);
    for (size_t i = 0; i < n; ++i) { s[i] = a.next(); r2[i] = 1.6f * b.next(); }
    auto cable = [] (Graph g, std::initializer_list<Cable> list) { for (const auto& k : list) g.connect (k.from, k.to); return g; };

    // RADIO and LOCAL carry their inputs (no detune, no static)
    {
        Setup x; x.radio = s; x.local = r2;
        const auto o = probe (x, { kRadioAudioOut, kLocalAudioOut, kRoomAudioOut });
        check (same (o[0], s) && same (o[1], s) && same (o[2], r2) && same (o[3], r2) && ! sounds (o[4]) && ! sounds (o[5]) && sounds (o[0]),
               "RT-02 radio.audio_out and local.audio_out carry their inputs; room.audio_out is silent (MIC off by default; no shell hands the engine a stream yet, A18)");
    }
    // A: each module hears its normal, carrying s. B: the same module hears s through a cable from LOCAL, the radio
    // elsewhere, every other module on.
    Setup all; all.radio = r2; all.local = s; all.korupt = 1; all.dissolve = 2; all.space = 1; all.presses = true;
    struct Module { const char* name; int in; std::vector<int> outs; Setup a; };
    Setup loopA; loopA.radio = s; loopA.local = zero; loopA.presses = true; loopA.korupt = 1; loopA.dissolve = 2; loopA.space = 1;
    Setup koruptA; koruptA.radio = s; koruptA.local = zero; koruptA.korupt = 1;
    Setup dissolveA; dissolveA.radio = s; dissolveA.local = zero; dissolveA.dissolve = 2;
    Setup ringsA; ringsA.radio = s; ringsA.local = zero; ringsA.dissolve = 3;
    const Module modules[] = {
        { "LOOP", kLoopAudioIn, { kLoopAudioOut }, loopA },
        { "KORUPT", kKoruptAudioIn, { kKoruptMixedOut, kKoruptSquareOut, kKoruptOscillatorOut, kKoruptSubharmonicOut }, koruptA },
        { "DISSOLVE", kDissolveAudioIn, { kDissolveAudioOut }, dissolveA },
        { "RINGS", kRingsAudioIn, { kRingsOddOut, kRingsEvenOut, kRingsAudioOut }, ringsA } };
    Setup fan = all;
    for (const auto& m : modules) fan.g = cable (fan.g, { { kLocalAudioOut, m.in } });
    for (const auto& m : modules)
    {
        Setup one = all, fanSetup = fan;
        one.g = cable (one.g, { { kLocalAudioOut, m.in } });
        if (m.in == kDissolveAudioIn)      // RT-03's setup restated (A56): in the fan-out, no cable heard DISSOLVE (RT-33). A muted channel hears it, in both
            for (auto* x : { &one, &fanSetup })
            {
                x->g = cable (x->g, { { kDissolveAudioOut, kMixerIn3 } });
                x->at = [] (size_t, Controls& c) { c.mx[kMixMute3] = 1.0f; };
            }
        const auto list = [&] (const Setup& x) { std::vector<Buf> v; for (const int o : m.outs) { const auto got = probe (x, { o }); v.push_back (got[0]); v.push_back (got[1]); } return v; };
        const auto viaNormal = list (m.a), viaCable = list (one), viaFan = list (fanSetup);
        bool equal = true, fanned = true, heard = false;
        for (size_t k = 0; k < viaNormal.size(); ++k)
        {
            equal = equal && same (viaNormal[k], viaCable[k]);
            fanned = fanned && same (viaCable[k], viaFan[k]);
            heard = heard || sounds (viaCable[k]);
        }
        check (equal && heard, std::string ("RT-02 ") + m.name + ": through a cable from LOCAL, every output the same samples as through its normal (" + std::to_string (m.outs.size()) + " outputs)");
        check (fanned, std::string ("RT-03 ") + m.name + ": LOCAL into four inputs at once, the same samples as with that cable alone");
    }

    // ROOM's three, each through a cable from LOCAL at once, against ROOM's section driven directly (RD15: one clock)
    {
        Setup x = all;
        x.g = cable (x.g, { { kLocalAudioOut, kFilterAudioIn }, { kLocalAudioOut, kDelayAudioIn }, { kLocalAudioOut, kReverbAudioIn } });
        // RT-02's setup restated (A56): no cable heard FILTER's or DELAY's output, so by RT-33 they did not run. Muted channels hear all three
        x.g = cable (x.g, { { kFilterAudioOut, kMixerIn2 }, { kDelayAudioOut, kMixerIn3 }, { kReverbAudioOut, kMixerIn4 } });
        x.at = [] (size_t, Controls& c) { c.mx[kMixMute2] = 1.0f; c.mx[kMixMute3] = 1.0f; c.mx[kMixMute4] = 1.0f; };
        const auto o = probe (x, { kFilterAudioOut, kDelayAudioOut, kReverbAudioOut });
        Controls c;
        bool ok = true;
        for (int which = 0; which < 3; ++which)
        {
            RoomSection room;
            room.prepare (48000.0);
            room.clear();                  // as the engine's reset() leaves it
            float sp[kNumSpaceParams];
            for (int i = 0; i < kNumSpaceParams; ++i) sp[i] = c.sp[(size_t) i];
            room.set (sp); room.snap();
            Buf l (n), r (n);
            for (size_t i = 0; i < n; ++i)
            {
                l[i] = s[i]; r[i] = s[i];
                room.begin();
                if (which == 0) room.filter (l[i], r[i]); else if (which == 1) room.delay (l[i], r[i]); else room.reverb (l[i], r[i]);
                room.end();
            }
            ok = ok && same (o[2 * (size_t) which], l) && same (o[2 * (size_t) which + 1], r) && sounds (l);
        }
        check (ok, "RT-02 ROOM's FILTER, DELAY and REVERB: each through a cable, the samples of ROOM's section driven directly");
    }

    // the voice and the mixer: the voice's output is the mix with nothing else in it; LOCAL into channel 2 is added to it
    {
        Setup x = all;
        const auto o = probe (x, { kResAudioOut, kMixerMixOut });
        Setup y = all;
        y.g = cable (y.g, { { kLocalAudioOut, kMixerIn2 } });
        const auto p = probe (y, { kResAudioOut, kMixerMixOut });
        Engine late;
        late.prepare (48000.0);
        const size_t d = alignedChannels (RoutingPlan::fromGraph (y.meant (y.g).graph))[1] ? (size_t) late.latency() : 0;      // RD9 (A23): LOCAL never passed through Rings
        Buf sum (n);
        for (size_t i = 0; i < n; ++i) sum[i] = p[0][i] + (i >= d ? s[i - d] : 0.0f);
        check (d > 0 && same (o[0], o[2]) && same (o[1], o[3]) && sounds (o[0]) && same (p[2], sum),
               "RT-02 resonator.audio_out is the mix with nothing else in it; LOCAL into mixer.in_2 is added to it, `late` samples later (RD9)");
    }

    // RT-04: two cables into one input, summed exactly; a fifth refused
    {
        Buf sum (n);
        for (size_t i = 0; i < n; ++i) sum[i] = s[i] + r2[i];
        Setup a = koruptA; a.radio = sum;
        Setup b = koruptA; b.radio = s; b.local = r2;
        b.g = cable (b.g, { { kRadioAudioOut, kKoruptAudioIn }, { kLocalAudioOut, kKoruptAudioIn } });
        const auto viaNormal = probe (a, { kKoruptMixedOut }), viaTwo = probe (b, { kKoruptMixedOut });
        Graph g;
        ConnectError fifth = ConnectError::None;
        for (const int from : { (int) kRadioAudioOut, (int) kLocalAudioOut, (int) kRoomAudioOut, (int) kKoruptSquareOut }) g.connect (from, kMixerIn2);
        fifth = g.connect (kRingsOddOut, kMixerIn2);
        check (same (viaNormal[0], viaTwo[0]) && sounds (viaTwo[0]) && fifth == ConnectError::FanIn, "RT-04 RADIO and LOCAL into KORUPT: it hears their exact sum; a fifth cable into one input is refused (FanIn)");
    }

    // RT-05: LOCAL into LOOP's input replaces its normal there (RT-02's LOOP) and nowhere else: LOOP left empty, the output
    // is the instrument's, every sample
    {
        Setup x = all; x.presses = false;
        Setup y = x;
        y.g = cable (y.g, { { kLocalAudioOut, kLoopAudioIn } });
        const auto o = probe (x, { kMixerMixOut }), p = probe (y, { kMixerMixOut });
        check (same (o[0], p[0]) && same (o[1], p[1]) && sounds (o[0]), "RT-05 LOCAL into loop.audio_in: with LOOP empty, the voice is as with no cable, every sample (the excitation still everywhere else)");
    }
}

// ---- A9: a module runs while its place is in the voice or a cable hears it; the voice's arithmetic follows the place
static void running()
{
    std::printf ("A9 a module runs while in the voice or heard by a cable; it stops, and forgets, when neither\n");
    const size_t n = 24000;      // 0.5 s at 48 kHz
    Buf s (n), r2 (n);
    TestSource a, b;
    a.prepare (48000.0); b.prepare (48000.0 * 0.73);
    for (size_t i = 0; i < n; ++i) { s[i] = a.next(); r2[i] = 1.6f * b.next(); }
    auto cable = [] (Graph g, std::initializer_list<Cable> list) { for (const auto& k : list) g.connect (k.from, k.to); return g; };

    // each module out of the voice, heard only through a cable into mixer.in_2: it runs, it sounds, and the voice is as with
    // no cable. KORUPT out of the voice is on with its IN VOICE off: off, it is a bypass whose DSP never runs (A42, S1; RT-18)
    struct Case { const char* name; const char* state; int out; std::function<bool (const Engine&)> runs; };
    const Case cases[] = {
        { "KORUPT", " on, out of the voice", kKoruptSquareOut, [] (const Engine& e) { return e.koruptRunning(); } },
        { "ROOM", " off", kReverbAudioOut, [] (const Engine& e) { return e.roomRunning(); } },
        { "DISSOLVE", " off", kDissolveAudioOut, [] (const Engine& e) { return e.dissolveRunningNow(); } } };
    auto outOfVoice = [] (Setup x, const Case& k) { if (k.out == kKoruptSquareOut) { x.korupt = 1; x.koruptVoice = 0; } return x; };
    Setup off; off.radio = r2; off.local = s;
    const auto voice = probe (off, { kResAudioOut });
    for (const auto& k : cases)
    {
        Setup x = outOfVoice (off, k);
        x.g = cable (x.g, { { k.out, kMixerIn2 } });
        bool ran = true;
        x.after = [&] (size_t i, const Engine& e) { if (i > 100) ran = ran && k.runs (e); };
        const auto o = probe (x, { k.out, kResAudioOut });
        check (ran && sounds (o[0]) && same (o[2], voice[0]) && same (o[3], voice[1]),
               std::string ("A9 ") + k.name + k.state + ", heard through a cable into the mixer: it runs and sounds, and the voice is as with no cable, every sample");
    }

    // the resonator resting while DISSOLVE stands in for it runs again when a cable hears it
    {
        Setup x = off; x.dissolve = 1;
        bool rested = false, back = true;
        x.after = [&] (size_t i, const Engine& e) { if (i > n / 4 && i < n / 2) rested = rested || ! e.resonatorRunning(); if (i > n / 2 + 1000) back = back && e.resonatorRunning(); };     // after RD10's 5 ms fade adopts the plan
        x.at = [&] (size_t i, Controls& c) { if (i == n / 2) apply (x.meant (cable (noControl(), { { kRingsAudioOut, kMixerIn2 } })), c); };
        const auto o = probe (x, { kRingsAudioOut });
        bool late = false;
        for (size_t i = n / 2 + 2000; i < n; ++i) late = late || std::abs (o[0][i]) > 1.0e-4f;
        check (rested && back && late, "A9 the resonator, resting while DISSOLVE is alone, runs and sounds again once a cable into the mixer hears it");
    }

    // pulled: each stops, and starts again from its reset (KORUPT and ROOM) or having forgotten (DISSOLVE)
    for (const auto& k : cases)
    {
        Setup x = outOfVoice (off, k);
        x.g = cable (x.g, { { k.out, kMixerIn2 } });
        bool stopped = false, again = true;
        x.at = [&] (size_t i, Controls& c) { if (i == n / 3) apply (x.meant (noControl()), c); if (i == 2 * n / 3) apply (x.meant (x.g), c); };
        x.after = [&] (size_t i, const Engine& e) { if (i > n / 3 + 2000 && i < 2 * n / 3) stopped = stopped || ! k.runs (e); if (i > 2 * n / 3 + 2000) again = again && k.runs (e); };
        probe (x, { k.out });
        check (stopped && again, std::string ("A9 ") + k.name + ": its cable pulled, it stops; plugged again, it runs again");
    }
    // ... and starts as if new: after the second plugging, KORUPT's output is that of KORUPT plugged then for the first time
    {
        Setup x = off; x.korupt = 1; x.koruptVoice = 0;
        const Graph heard = cable (x.g, { { kKoruptSquareOut, kMixerIn2 } });
        Setup y = x;
        x.at = [&] (size_t i, Controls& c) { if (i == 0) apply (x.meant (heard), c); if (i == n / 3) apply (x.meant (noControl()), c); if (i == 2 * n / 3) apply (x.meant (heard), c); };
        y.at = [&] (size_t i, Controls& c) { if (i == 2 * n / 3) apply (y.meant (heard), c); };
        const auto o = probe (x, { kKoruptSquareOut }), p = probe (y, { kKoruptSquareOut });
        Buf tailO (o[0].begin() + (long) (2 * n / 3), o[0].end()), tailP (p[0].begin() + (long) (2 * n / 3), p[0].end());
        check (same (tailO, tailP) && sounds (tailP), "A9 KORUPT plugged again starts from its reset: the same samples as plugged then for the first time");
    }

    // LOOP's IN VOICE off: the voice is as with LOOP empty; its output still plays
    {
        Setup x = off; x.presses = true; x.loopVoice = 0;
        Setup y = off;
        const auto o = probe (x, { kLoopAudioOut, kResAudioOut }), p = probe (y, { kResAudioOut });
        check (sounds (o[0]) && same (o[2], p[0]) && same (o[3], p[1]), "A9 LOOP's IN VOICE off: LOOP plays at its output, and the voice is as with LOOP empty, every sample");
    }
}

// ---- RT-13's pilot (A4): the full voice, every module running, timed offline at 96 kHz / 32. Not RP-16 (a device sweep
// at the candidate): it measures what the routing's framework adds, run before and after each change to it.
static void cost()
{
    std::printf ("RT-13 pilot: the full voice at 96 kHz / 32 (KORUPT on, ROOM on, LOOP playing at its knobs at 1, DISSOLVE half and half), best of 3\n");
    const double fs = 96000.0, period = 32.0 / fs * 1.0e6;
    for (int model = 0; model < 4; ++model)      // A72 (RT-45h): a fourth row, model 0 with a 128-cable patch, the graph's limit
    {
        const bool most = model == 3;
        if (most) std::printf ("RT-45h the same, model 0, \"WILDBAND\" with every free CV input slot cabled from the CV outputs (depth 0.37), up to the graph's limit\n");
        double bestMean = 1.0e30, bestWorst = 1.0e30;
        for (int run = 0; run < 3; ++run)
        {
            const size_t n = (size_t) (fs * 12.0);
            Buf radio (n), outL (n), outR (n);
            TestSource broadcast;
            broadcast.prepare (fs * 0.73);
            for (auto& x : radio) x = 1.6f * broadcast.next();
            Engine e;
            e.prepare (fs);
            Controls c;
            for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
            c.model = most ? 0 : model; c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo;
            c.strikeResponse = Controls::kPlayedStrikeResponse; c.korupt = 1;
            PatchState played = legacyInstrument (Controls::kPlayedDissolve, 1);      // "WILDBAND", ROOM on (A51)
            for (int in = kFirstInput; most && in < kNumPorts; ++in)
                for (int out = 0; ports[in].type == PortType::CV && out < kFirstInput && played.graph.size() < Graph::kMaxConnections; ++out)
                    if (ports[out].type == PortType::CV) played.graph.connect (out, in, 0.37f);
            if (most && run == 0) std::printf ("  (%d cables)\n", played.graph.size());
            apply (played, c);
            double total = 0.0, worst = 0.0;
            int blocks = 0;
            for (size_t s = 0; s + 32 <= n; s += 32)
            {
                const double t = (double) s / fs;
                if (t <= 0.0 && s == 0) ++c.la[kLoopCapture];
                if (s == (size_t) (2.0 * fs) / 32 * 32) { ++c.la[kLoopCapture]; for (auto& v : c.lp) v = 1.0f; }      // 2 s captured, then played at its knobs at 1
                const auto a = std::chrono::steady_clock::now();
                e.process (radio.data() + s, radio.data() + s, radio.data() + s, outL.data() + s, outR.data() + s, 32, c);
                const double us = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - a).count();
                if (t >= 2.5) { total += us; worst = std::max (worst, us); ++blocks; }
            }
            bestMean = std::min (bestMean, total / blocks);
            bestWorst = std::min (bestWorst, worst);
        }
        std::printf ("  %s %d: mean %.2f us per block (%.1f %% of the %.0f us period), worst %.1f us (%.1f %%)\n", most ? "every CV slot cabled, model" : "model", most ? 0 : model, bestMean, 100.0 * bestMean / period, period, bestWorst, 100.0 * bestWorst / period);
    }
}

// ---- KORUPT's control outputs (RT-02): LOCK, TRACKING and GLITCH every sample, as its DSP gives them; the control
// inputs read them at the control rate. A control cable from one wakes KORUPT as an audio cable does (A9)
static void controlOuts()
{
    std::printf ("RT-02 KORUPT's control outputs\n");
    const size_t n = 24000;
    Buf s (n), zero (n);
    TestSource a;
    a.prepare (48000.0);
    for (auto& x : s) x = a.next();
    Setup x; x.radio = zero; x.local = s; x.korupt = 1;
    x.g.connect (kLocalAudioOut, kKoruptAudioIn);
    const auto o = probe (x, { kKoruptLockOut, kKoruptTrackingOut, kKoruptGlitchOut });
    korupt::Channel ch;
    ch.prepare (48000.0f);
    ch.reset();
    ch.corrections = korupt::Corrections::all();
    ch.params.level = clamp01 (koruptParamDefaults[kKoruptLevel]); ch.params.squareMix = clamp01 (koruptParamDefaults[kKoruptSquare]);
    ch.params.oscillatorMix = clamp01 (koruptParamDefaults[kKoruptOscillator]); ch.params.subharmonicMix = clamp01 (koruptParamDefaults[kKoruptSubharmonic]);
    ch.params.rate = clamp01 (koruptParamDefaults[kKoruptRate]);
    Buf lock (n), tracking (n), glitch (n);
    for (size_t i = 0; i < n; ++i) { const auto r = ch.process (s[i]); lock[i] = r.lock; tracking[i] = r.tracking; glitch[i] = r.glitch; }
    check (same (o[0], lock) && same (o[1], lock) && same (o[2], tracking) && same (o[3], tracking) && same (o[4], glitch) && same (o[5], glitch) && sounds (tracking) && sounds (glitch),
           "RT-02 korupt.lock_out, tracking_out and glitch_out: every sample KORUPT's LOCK, TRACKING and GLITCH, as its DSP driven directly with the same signal");

    Setup off; off.radio = s; off.local = zero;      // KORUPT off
    const auto voice = probe (off, { kResAudioOut });
    Setup y = off; y.korupt = 1; y.koruptVoice = 0;      // on, out of the voice (A42, S1): off, TRACKING is 0
    y.g.connect (kKoruptTrackingOut, kResPitchIn);
    bool ran = true;
    y.after = [&] (size_t i, const Engine& e) { if (i > 100) ran = ran && e.koruptRunning(); };
    const auto p = probe (y, { kResAudioOut, kKoruptTrackingOut });
    check (ran && sounds (p[2]) && ! same (p[0], voice[0]), "A9 KORUPT on, out of the voice, heard through a control cable into the resonator's PITCH: it runs, TRACKING moves, and the voice follows it");
}

// ---- MIC's audio, the engine's part (ROUTING.md A18): room.audio_out carries the stream the shell hands the engine, only
// while MIC is on, sanitized as the engine's inputs are (non-finite 0, clamped to 4; A58: not RD12's audio limit), fading over 5 ms; off by default; PANIC turns it off until its control is
// seen off and on again; nothing is normalled from it; none handed in (the plug-ins), none out.
// ---- KORUPT's patch outputs trimmed (A31, the owner's decision of 2026-12-07): mixed_out, square_out, oscillator_out and
// subharmonic_out leave through a cable 18 dB lower than KORUPT makes them; its place in the voice (VINTAGE included) is
// untouched. Each output exactly the trim times the untrimmed render's (the probe's koruptOutTrim at 1), the voice and every
// other output the same to the bit, at the defaults and in VINTAGE, KORUPT in the voice and out of it
static std::string decimals (double x, int d);
static void koruptTrim()
{
    std::printf ("KORUPT's patch outputs, trimmed (A31)\n");
    check (std::abs (20.0 * std::log10 ((double) kKoruptOutTrim) + 18.0) < 1.0e-4, "A31 the trim on KORUPT's patch outputs is -18 dB (" + decimals (20.0 * std::log10 ((double) kKoruptOutTrim), 4) + ")");
    const double fs = 48000.0;
    const size_t n = 96000;
    Buf radio (n), zero (n, 0.0f), l (n), r (n);
    TestSource a;
    a.prepare (fs * 0.73);
    for (size_t i = 0; i < n; ++i) radio[i] = 1.6f * a.next();
    Graph g = noControl();
    g.connect (kKoruptMixedOut, kMixerIn2); g.connect (kKoruptSquareOut, kMixerIn3); g.connect (kKoruptSubharmonicOut, kMixerIn4); g.connect (kKoruptOscillatorOut, kMixerIn4);
    const int ko[] = { kKoruptMixedOut, kKoruptSquareOut, kKoruptOscillatorOut, kKoruptSubharmonicOut };
    for (const int korupt : { 1, 0 })      // `korupt` 0: out of the voice by its IN VOICE, KORUPT on (A42, S1: off is a bypass)
        for (const bool vintage : { false, true })
        {
            std::vector<std::array<float, 2 * kFirstCvOut>> y[2];
            for (int t = 0; t < 2; ++t)
            {
                Engine e;
                e.prepare (fs);
                if (t == 1) e.koruptOutTrim = 1.0f;
                Controls c;
                for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
                c.korupt = 1; c.koruptOriginal = vintage; apply (migrate ({ .cables = g, .koruptVoice = korupt }), c);
                y[t].resize (n);
                size_t s = 0;
                e.eachSample = [&] (const Engine& en) { for (int o = 0; o < kFirstCvOut; ++o) for (int sd = 0; sd < 2; ++sd) y[t][s][(size_t) (2 * o + sd)] = en.output (o, sd); ++s; };
                for (size_t i = 0; i < n; i += 64) e.process (&radio[i], &radio[i], &zero[i], &l[i], &r[i], 64, c);
            }
            int wrong = 0, mixedWrong = 0, other = 0;
            float loud = 0, mixedLoud = 0;
            for (size_t i = 0; i < n; ++i)
                for (int o = 0; o < kFirstCvOut; ++o)
                {
                    const bool isKorupt = std::find (std::begin (ko), std::end (ko), o) != std::end (ko);
                    if (o == kMixerMixOut) continue;      // the mix hears the trimmed outputs: it differs by design
                    for (int sd = 0; sd < 2; ++sd)
                    {
                        const float trimmed = y[0][i][(size_t) (2 * o + sd)], raw = y[1][i][(size_t) (2 * o + sd)];
                        if (o == kKoruptMixedOut) { mixedWrong += trimmed != raw; mixedLoud = std::max (mixedLoud, std::abs (raw)); }      // Q5: no trim (A56)
                        else if (isKorupt) { wrong += trimmed != kKoruptOutTrim * raw; loud = std::max (loud, std::abs (raw)); }
                        else other += trimmed != raw;
                    }
                }
            const std::string what = std::string ("KORUPT ") + (korupt ? "in the voice" : "out of it") + (vintage ? ", VINTAGE" : "");
            // A31's four lines revised narrowly to Q5's output contract (R3, the owner's, A56): SQUARE, OSC and SUB keep the
            // trim; MIXED takes none. The lines as they were, and their failing output at 9538d7d: A54-failing-lines.txt
            check (wrong == 0 && loud > 0.1f && mixedWrong == 0 && mixedLoud > 0.1f,
                   "A31 " + what + ": SQUARE, OSC and SUB exactly the trim times the untrimmed ones (" + std::to_string (wrong) + " samples not; largest untrimmed " + decimals (loud, 3)
                       + "); MIXED untrimmed, the same samples in both (Q5; " + std::to_string (mixedWrong) + " samples not; largest " + decimals (mixedLoud, 3) + ")");
            check (other == 0, "A31 " + what + ": the voice and every other output the same to the bit (" + std::to_string (other) + " samples not)");
        }
}
static void micAudio()
{
    std::printf ("MIC's audio, the engine's part (A18)\n");
    const double fs = 48000.0;
    const size_t n = 24000;
    Buf micL (n), micR (n), zero (n, 0.0f), l (n), r (n);
    for (size_t i = 0; i < n; ++i) { micL[i] = 0.3f * std::sin (0.05f * (float) i); micR[i] = -0.2f * std::sin (0.031f * (float) i); }
    micL[8000] = std::numeric_limits<float>::quiet_NaN(); micL[8001] = 9.0f;      // sanitized as an input: 0, then 4
    Graph g = noControl();
    g.connect (kRoomAudioOut, kMixerIn2);
    auto run = [&] (const float* ml, const float* mr, const std::function<void (size_t, Controls&, Engine&)>& at, Buf& out) {
        Engine e;
        e.prepare (fs);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        apply (migrate ({ .cables = g }), c);
        size_t s = 0;
        e.eachSample = [&] (const Engine& en) { out[s++] = en.output (kRoomAudioOut, 1); };
        for (size_t i = 0; i < n; i += 64)
        {
            at (i, c, e);
            e.process (&zero[i], &zero[i], &zero[i], ml ? ml + i : nullptr, mr ? mr + i : nullptr, &l[i], &r[i], 64, c);
        }
    };
    Buf out (n), outL (n);
    // off by default: nothing, though a stream is handed in
    run (micL.data(), micR.data(), [] (size_t, Controls&, Engine&) {}, out);
    check (std::all_of (out.begin(), out.end(), [] (float x) { return std::fpclassify (x) == FP_ZERO; }), "MIC off by default: room.audio_out silent with a stream handed in");
    // on at 0.1 s: the right side, after a 5 ms fade, exactly the stream; the left, sanitized
    Buf sideL (n);
    {
        Engine e;
        e.prepare (fs);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        apply (migrate ({ .cables = g }), c);
        size_t s = 0;
        e.eachSample = [&] (const Engine& en) { out[s] = en.output (kRoomAudioOut, 1); sideL[s] = en.output (kRoomAudioOut, 0); ++s; };
        for (size_t i = 0; i < n; i += 64) { c.mic = i >= 4800 ? 1 : 0; e.process (&zero[i], &zero[i], &zero[i], micL.data() + i, micR.data() + i, &l[i], &r[i], 64, c); }
    }
    bool exact = true, ramp = true;
    for (size_t i = 4800 + 16 + 240 + 16; i < n; ++i) exact = exact && out[i] == micR[i];
    for (size_t i = 4801; i < 4800 + 16 + 240 + 16; ++i) ramp = ramp && std::abs (out[i]) <= std::abs (micR[i]) + 1.0e-7f;
    check (exact && ramp && std::fpclassify (sideL[8000]) == FP_ZERO && sideL[8001] == 4.0f,
           "MIC on: room.audio_out the stream exactly after its 5 ms fade, sanitized as an input (non-finite 0, clamped to 4)");
    // none handed in (the plug-ins): silent even when on
    run (nullptr, nullptr, [] (size_t, Controls& c, Engine&) { c.mic = 1; }, out);
    check (std::all_of (out.begin(), out.end(), [] (float x) { return std::fpclassify (x) == FP_ZERO; }), "MIC on with no stream handed in (the plug-ins): silent");
    // PANIC: off at once, and kept off while the control stays on; back only after it is seen off, then on
    size_t panicAt = 9600, offAt = 14400, onAt = 19200;
    run (micL.data(), micR.data(), [&] (size_t i, Controls& c, Engine& e) { c.mic = i < offAt || i >= onAt ? 1 : 0; if (i == panicAt) e.panic(); }, out);
    bool held = true, back = false;
    for (size_t i = panicAt; i < onAt; ++i) held = held && std::fpclassify (out[i]) == FP_ZERO;
    for (size_t i = onAt + 1000; i < n; ++i) back = back || out[i] != 0.0f;
    check (held && back, "MIC and PANIC: silent from PANIC on while MIC stays on; back only after its control is seen off and on again");
    // nothing normalled from it: with MIC on and no cable from room.audio_out, the default patch is unchanged
    Buf ref (n), refR (n), y (n), yR (n);
    {
        Engine a, b;
        a.prepare (fs); b.prepare (fs);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        Controls d = c;
        d.mic = 1;
        TestSource src; src.prepare (fs);
        Buf radio (n);
        for (auto& x : radio) x = src.next();
        for (size_t i = 0; i < n; i += 64)
        {
            a.process (&radio[i], &radio[i], &zero[i], &ref[i], &refR[i], 64, c);
            b.process (&radio[i], &radio[i], &zero[i], micL.data() + i, micR.data() + i, &y[i], &yR[i], 64, d);
        }
    }
    check (ref == y && refR == yR, "MIC on, no cable from room.audio_out: the default patch's output exactly as without MIC");
}

// ---- RT-07: feedback. No loop but through LOOP's input, read one sample late (RD8); a place in the voice that would
// close one is suspended (A1). Restores of a suspended place are RT-10's (step 7); here, its edits.
static void feedback()
{
    std::printf ("RT-07 feedback: loops refused but through LOOP's input, which runs the same at any block and never builds up\n");
    // every two- and three-module loop, each output into each input: refused as it closes; through LOOP's input, accepted
    std::vector<int> outs[kNumNodes], ins[kNumNodes];
    for (int p = 0; p < kNumPorts; ++p)
        if (ports[p].type == PortType::Audio && p != kLoopAudioIn)
            (ports[p].direction == PortDirection::Output ? outs : ins)[ports[p].node].push_back (p);
    std::vector<int> mods;
    for (int m = 0; m < kNumNodes; ++m) if (! outs[m].empty() && ! ins[m].empty()) mods.push_back (m);
    long long loops = 0, wrong = 0, throughWrong = 0;
    // `cycle` modules in order; each cable from one into the next, the last into the first
    auto loopsOf = [&] (const std::vector<int>& cycle) {
        const size_t k = cycle.size();
        std::vector<size_t> pick (2 * k, 0);
        for (;;)
        {
            Graph g, h;
            bool open = true;
            for (size_t e = 0; e + 1 < k; ++e)
            {
                const int from = outs[cycle[e]][pick[2 * e]], to = ins[cycle[e + 1]][pick[2 * e + 1]];
                open = open && g.connect (from, to) == ConnectError::None && h.connect (from, to) == ConnectError::None;
            }
            const int last = outs[cycle[k - 1]][pick[2 * k - 2]], first = ins[cycle[0]][pick[2 * k - 1]];
            ++loops;
            wrong += ! open || g.connect (last, first) != ConnectError::Cycle;
            throughWrong += h.connect (last, kLoopAudioIn) != ConnectError::None || h.connect (kLoopAudioOut, first) != ConnectError::None;
            size_t d = 0;
            for (; d < 2 * k; ++d)
            {
                const auto& set = d % 2 == 0 ? outs[cycle[d / 2]] : ins[cycle[(d / 2 + 1) % k]];
                if (++pick[d] < set.size()) break;
                pick[d] = 0;
            }
            if (d == 2 * k) return;
        }
    };
    for (const int a : mods) for (const int b : mods) if (a != b) loopsOf ({ a, b });
    for (const int a : mods) for (const int b : mods) for (const int c : mods) if (a != b && b != c && a != c) loopsOf ({ a, b, c });
    check (wrong == 0 && loops > 0, "RT-07 every two- and three-module loop refused as it closes, every pair of ports (" + std::to_string (loops) + " loops, " + std::to_string (wrong) + " not)");
    check (throughWrong == 0, "RT-07 the same loops through LOOP's input accepted (" + std::to_string (throughWrong) + " not)");

    // DP-9 with LOOP in the voice: LOOP records the resonator through ROOM's delay and reverb, and plays into the voice
    // before it. Every module on, the radio fixture, LOOP capturing and playing in turn
    const double fs = 48000.0;
    auto dp9 = [] { Graph g = noControl(); g.connect (kRingsAudioOut, kDelayAudioIn); g.connect (kReverbAudioOut, kLoopAudioIn); g.connect (kLoopAudioOut, kMixerIn2); return g; };
    auto render = [&] (size_t n, size_t block, size_t every, Buf* loopOut, Buf& radio, int loopVoice) {
        TestSource a, b;
        a.prepare (fs * 0.73); b.prepare (fs);
        radio.assign (n, 0.0f);
        Buf local (n);
        for (size_t i = 0; i < n; ++i) { radio[i] = 1.6f * a.next(); local[i] = b.next(); }
        Engine e;
        e.prepare (fs);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        c.korupt = 1; 
        apply (migrate ({ .cables = dp9(), .dissolve = 2, .space = 1, .loopVoice = loopVoice }), c);
        std::array<Buf, 2> y { Buf (n), Buf (n) };
        for (size_t i = 0; i < n; i += block)
        {
            if (i % every == 0 && i > 0) ++c.la[kLoopCapture];      // capture, then play, in turn
            e.process (&radio[i], &radio[i], &local[i], &y[0][i], &y[1][i], (int) block, c);
            if (loopOut) (*loopOut)[i] = e.output (kLoopAudioOut, 0);
        }
        return y;
    };
    {
        Buf radio;
        const auto ref = render (6 * 8192, 32, 8192, nullptr, radio, 1);
        bool same = true, sounds = false;
        for (const float x : ref[0]) sounds = sounds || std::abs (x) > 1.0e-3f;
        for (size_t block = 64; block <= 4096; block *= 2) { const auto y = render (6 * 8192, block, 8192, nullptr, radio, 1); same = same && y == ref; }
        check (same && sounds, "RT-07 DP-9, LOOP in the voice: at 32 to 4096-sample blocks, the same samples");
    }
    {
        // A17: LOOP's output at most +1 dB above the input's peak. Provisional, for DP-9's fixture only, and not a feedback
        // safety criterion; the same render without the feedback path (LOOP out of the voice) reported beside it
        Buf radio, loopOut (30 * 48000), loopOff (30 * 48000);
        render (30 * 48000, 1, 72000, &loopOut, radio, 1);       // 30 s, capture and play every 1.5 s
        render (30 * 48000, 1, 72000, &loopOff, radio, 0);
        float in = 0, out = 0, off = 0, early = 0, late = 0;
        bool finite = true;
        for (const float x : radio) in = std::max (in, std::abs (x));
        for (size_t i = 0; i < loopOut.size(); ++i)
        {
            finite = finite && std::isfinite (loopOut[i]);
            out = std::max (out, std::abs (loopOut[i])); off = std::max (off, std::abs (loopOff[i]));
            (i < loopOut.size() / 2 ? early : late) = std::max (i < loopOut.size() / 2 ? early : late, std::abs (loopOut[i]));
        }
        std::printf ("  report  RT-07 DP-9, LOOP in the voice, 30 s of capture and play: LOOP's output peak %.4f against the input's %.4f (%+.2f dB); "
                     "its first 15 s %.4f, its last %.4f; without the feedback path (LOOP out of the voice) %.4f\n",
                     (double) out, (double) in, 20.0 * std::log10 ((double) out / (double) in), (double) early, (double) late, (double) off);
        check (finite && out > 1.0e-3f && 20.0 * std::log10 ((double) out / (double) in) <= 1.0,
               "RT-07 DP-9, LOOP in the voice, 30 s of capture and play: LOOP's output at most +1 dB above the input's peak (A17, provisional), and nothing non-finite");
    }

    // (a place suspended while a cable would close a loop through it: withdrawn with the places, section 16.2, RT-07)
}

// ---- RT-07 as amended (ROUTING.md A30, replacing A17's statistic, which A20 found fails by chance on a bounded series):
// bounded regeneration, not accumulation. DP-9, LOOP capturing and playing in turn every 1.5 s (a cycle: a capture and a
// play, 3 s), against the same patch without the feedback path (LOOP out of the voice). 120 cycles driven by the radio
// fixture, then 40 with the sources silent (the free decay). Per cycle, the playback at loop.audio_out with the path over
// without it, as peak and as RMS, in dB. Sustained accumulation, over cycles 21 to 120 (the first 20 settle): the
// least-squares trend projected over those 99 cycles at most +1 dB, and cycles 101 to 120's mean at most +1 dB above cycles
// 21 to 40's, for the peak and for the RMS. The loop's wires never reach 4 (RD12's CV limit, and its audio limit before
// A58's 12: boundedness never rests on the emergency clamp); nothing non-finite. Reported, for what bounds the loop: its
// free decay (dB a cycle with the path: below 0, the loop's gain at its own level is below unity; near 0, it sustains itself, held by a level-limiting element), its
// settled level against the excitation, and the wires' peaks. Excitation: the fixture at 0.16 (low, -20 dB), 1.6 (DP-9's,
// nominal) and 4 (high, +8 dB: the excitation at about full scale), KORUPT on and off.
// room -1: the default. gain and ramp: RT-07's positive controls only, on what loop.audio_in reads (the probe's override), never in
// the instrument: a fixed gain in both renders, and a rise in dB a cycle in the render with the path. topology 0: DP-9's loop,
// through the voice; 1: through cables alone, LOOP into ROOM's delay and the delay into LOOP, LOOP out of the voice; 2 (RT-36,
// A51): through the resonator, DISSOLVE B and VOICE BLEND into LOOP, and LOOP back into the resonator (rt36Loop)
struct Rt07Config { std::string name; double rate = 0.73; float level = 1.6f; bool korupt = true; float room = -1.0f, gain = 1.0f, ramp = 0.0f; int topology = 0; };
struct Rt07Result { double growth[2] = {}, blocks[2] = {}, decay = 0, settled = 0; float wire = 0; bool finite = true; };      // [0] the peak, [1] the RMS
static const float kRt07Levels[] = { 0.16f, 1.6f, 4.0f };
static double lsSlope (const std::vector<double>& y, size_t from, size_t to)      // least squares, over [from, to)
{
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    const double m = (double) (to - from);
    for (size_t q = from; q < to; ++q) { sx += (double) q; sy += y[q]; sxx += (double) q * q; sxy += (double) q * y[q]; }
    return (m * sxy - sx * sy) / (m * sxx - sx * sx);
}
static double mean (const std::vector<double>& y, size_t from, size_t to) { double s = 0; for (size_t q = from; q < to; ++q) s += y[q]; return s / (double) (to - from); }
static std::string decimals (double x, int d) { char b[32]; std::snprintf (b, sizeof b, "%.*f", d, x); return b; }
static double rt07Worst (const Rt07Result& r) { return std::max ({ r.growth[0], r.growth[1], r.blocks[0], r.blocks[1] }); }
static bool flagged (const Rt07Result& r) { return rt07Worst (r) > 1.0 || ! r.finite || r.wire >= 4.0f; }
static Rt07Result regeneration (const Rt07Config& k, bool judge = true)
{
    const double fs = 48000.0;
    const size_t every = 72000, driven = 120, cycles = driven + 40, n = (2 * cycles + 1) * every, quiet = (2 * driven + 1) * every;
    Buf radio (n, 0.0f), local (n, 0.0f);
    TestSource a, b;
    a.prepare (fs * k.rate); b.prepare (fs);
    for (size_t i = 0; i < quiet; ++i) { radio[i] = k.level * a.next(); local[i] = b.next(); }
    Graph g = noControl();
    if (k.topology == 0) { g.connect (kRingsAudioOut, kDelayAudioIn); g.connect (kReverbAudioOut, kLoopAudioIn); g.connect (kLoopAudioOut, kMixerIn2); }
    else if (k.topology == 1) { g.connect (kRadioAudioOut, kDelayAudioIn); g.connect (kDelayAudioOut, kLoopAudioIn); g.connect (kLoopAudioOut, kMixerIn2); }
    else if (k.topology == 3) { g.connect (kLoopAudioOut, kKoruptAudioIn); g.connect (kRadioAudioOut, kLoopAudioIn); g.connect (kLoopAudioOut, kMixerIn2); }      // H7 (A47), without the path
    else g = rt36Loop (false);
    Graph gWith = g;
    if (k.topology == 1) gWith.connect (kLoopAudioOut, kDelayAudioIn);
    if (k.topology == 2) gWith = rt36Loop (true);
    if (k.topology == 3) gWith.connect (kKoruptMixedOut, kLoopAudioIn);      // H7's path: KORUPT's MIXED back into LOOP IN
    const int wires[] = { k.topology == 3 ? kKoruptMixedOut : kRingsAudioOut, k.topology == 2 ? kDissolveBAudioOut : k.topology == 3 ? kKoruptMixedOut : kDelayAudioOut,
                          k.topology == 2 ? kResAudioOut : k.topology == 3 ? kKoruptMixedOut : kReverbAudioOut, kLoopAudioOut };
    std::vector<float> peak[2];
    std::vector<double> energy[2];
    float wires4[4] = {};
    Rt07Result res;
    for (const int voice : { 1, 0 })
    {
        Engine e;
        e.prepare (fs);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        c.korupt = k.korupt ? 1 : 0;
        if (k.topology == 2) { c.plan = RoutingPlan::fromGraph (voice == 1 ? gWith : g); c.dissolveB = 1; }      // RT-36 (A51): its own cables, DISSOLVE B on, in the loop
        else if (k.topology == 3) apply (migrate ({ .cables = voice == 1 ? gWith : g, .dissolve = 2, .space = 1, .koruptVoice = 0, .loopVoice = 0 }), c);      // H7: KORUPT and LOOP out of the voice
        else apply (migrate ({ .cables = k.topology == 1 && voice == 1 ? gWith : g, .dissolve = 2, .space = 1, .loopVoice = k.topology == 0 ? voice : 0 }), c);
        if (k.room >= 0) { c.sp[kRepeats] = k.room; c.sp[kDecay] = k.room; }
        peak[voice].assign (cycles, 0.0f);
        energy[voice].assign (cycles, 0.0);
        size_t s = 0;
        if (k.gain != 1.0f || k.ramp != 0.0f)
            e.replace = [&k, &s, voice] (int in, float& l, float& r) {
                if (in != kLoopAudioIn) return;
                const float q = s < every ? 0.0f : (float) ((s - every) / (2 * every));
                const float g = k.gain * (voice == 1 && k.ramp != 0.0f ? std::pow (10.0f, k.ramp * q / 20.0f) : 1.0f);
                l *= g; r *= g;
            };
        e.eachSample = [&] (const Engine& en) {
            if (s >= every)
            {
                const size_t q = (s - every) / (2 * every);
                for (int sd = 0; sd < 2; ++sd) { const float x = en.output (kLoopAudioOut, sd); peak[voice][q] = std::max (peak[voice][q], std::abs (x)); energy[voice][q] += (double) x * x; }
            }
            if (voice == 1)
                for (int wi = 0; wi < 4; ++wi)
                    for (int sd = 0; sd < 2; ++sd) { const float x = en.output (wires[wi], sd); res.finite = res.finite && std::isfinite (x); wires4[wi] = std::max (wires4[wi], std::abs (x)); }
            ++s;
        };
        Buf l (64), r (64);
        for (size_t i = 0; i < n; i += 64)
        {
            if (i % every == 0 && i > 0) ++c.la[kLoopCapture];      // capture, then play, in turn
            e.process (&radio[i], &radio[i], &local[i], l.data(), r.data(), 64, c);
        }
    }
    std::vector<double> db[2] = { std::vector<double> (driven), std::vector<double> (driven) }, level (cycles);
    for (size_t q = 0; q < driven; ++q)
    {
        db[0][q] = peak[0][q] > 0 && peak[1][q] > 0 ? 20.0 * std::log10 ((double) peak[1][q] / peak[0][q]) : -1.0e9;
        db[1][q] = energy[0][q] > 0 && energy[1][q] > 0 ? 10.0 * std::log10 (energy[1][q] / energy[0][q]) : -1.0e9;
    }
    for (size_t q = 0; q < cycles; ++q) level[q] = energy[1][q] > 0 ? 10.0 * std::log10 (energy[1][q] / (4.0 * (double) every)) : -200.0;      // dBFS, both sides
    for (int m = 0; m < 2; ++m) { res.growth[m] = lsSlope (db[m], 20, driven) * 99.0; res.blocks[m] = mean (db[m], 100, driven) - mean (db[m], 20, 40); }
    size_t last = driven;
    while (last < cycles && level[last] > -150.0) ++last;
    res.decay = last - driven >= 3 ? lsSlope (level, driven, last) : level[driven] - level[driven - 1];      // over the silent cycles above -150 dBFS
    res.settled = mean (level, 20, driven);
    res.wire = std::max ({ wires4[0], wires4[1], wires4[2], wires4[3] });
    std::printf ("  report  RT-07 %s: with the path over without it, cycles 21 to 120: trend peak %+.3f, RMS %+.3f dB; cycles 101 to 120 over 21 to 40, peak %+.3f, RMS %+.3f dB\n",
                 k.name.c_str(), res.growth[0], res.growth[1], res.blocks[0], res.blocks[1]);
    std::printf ("  report  RT-07 %s: settled %.1f dBFS RMS (cycles 21 to 120, with the path); free decay %+.3f dB a cycle (%zu silent cycles above -150 dBFS); wires' peaks: %s %.3f, "
                 "%s %.3f, %s %.3f, %s %.3f\n", k.name.c_str(), res.settled, res.decay, last - driven, ports[wires[0]].id, (double) wires4[0], ports[wires[1]].id, (double) wires4[1],
                 ports[wires[2]].id, (double) wires4[2], ports[wires[3]].id, (double) wires4[3]);
    if (judge)
    {
        check (rt07Worst (res) <= 1.0, "RT-07 " + k.name + ": no sustained accumulation (trend peak " + decimals (res.growth[0], 2) + ", RMS " + decimals (res.growth[1], 2) + " dB; blocks peak "
                                       + decimals (res.blocks[0], 2) + ", RMS " + decimals (res.blocks[1], 2) + " dB; at most +1)");
        check (res.finite && res.wire < 4.0f, "RT-07 " + k.name + ": nothing non-finite, the loop's wires below 4 (largest " + decimals (res.wire, 3) + ")");
    }
    return res;
}
// A30's other development configurations, the fixture at 0.73 fs: the low and high excitations with KORUPT on and off, and
// ROOM's REPEATS and DECAY at 1 at the nominal one (DP-9's nominal pair runs in ctest); the contrast, the loop through cables
// alone (no Rings, no voice) at the nominal excitation, ROOM at its defaults and at 1. Then two positive controls, each
// calibrated on the development set and registered (A30). 1, the statistic: DP-9 at the low excitation, KORUPT off, with
// what loop.audio_in reads rising 0.03 dB a cycle in the render with the path (+2.97 dB over cycles 21 to 120); RT-07's
// statistic must exceed +1 dB. 2, a runaway: the loop through cables alone at 0.0016 with x 40 at loop.audio_in (its gain
// round the loop above unity); RT-07's criteria must flag it (the statistic, the clamp or a non-finite sample)
static void rt07Development()
{
    std::printf ("RT-07 (A30): the other development configurations (the fixture at 0.73 fs), the contrast and the positive controls\n");
    for (const float level : { kRt07Levels[0], kRt07Levels[2] })
        for (const bool korupt : { true, false })
            regeneration ({ "the fixture at " + decimals (level, 2) + ", KORUPT " + (korupt ? "on" : "off"), 0.73, level, korupt });
    for (const bool korupt : { true, false }) regeneration ({ std::string ("the fixture at 1.6, REPEATS and DECAY at 1, KORUPT ") + (korupt ? "on" : "off"), 0.73, 1.6f, korupt, 1.0f });
    for (const float room : { -1.0f, 1.0f })
        regeneration ({ std::string ("the loop through cables alone, the fixture at 1.6") + (room > 0 ? ", REPEATS and DECAY at 1" : ""), 0.73, 1.6f, false, room, 1.0f, 0.0f, 1 });
    const auto a = regeneration ({ "positive control 1: DP-9 at 0.16, KORUPT off, loop.audio_in rising 0.03 dB a cycle with the path", 0.73, kRt07Levels[0], false, -1.0f, 1.0f, 0.03f }, false);
    check (rt07Worst (a) > 1.0, "RT-07's positive control 1: a rise of 0.03 dB a cycle in the loop is seen by the statistic (largest " + decimals (rt07Worst (a), 2) + " dB, above +1)");
    const auto b = regeneration ({ "positive control 2: the loop through cables alone at 0.0016, x 40 at loop.audio_in", 0.73, 0.0016f, false, -1.0f, 40.0f, 0.0f, 1 }, false);
    check (flagged (b), "RT-07's positive control 2: a runaway loop is flagged (largest statistic " + decimals (rt07Worst (b), 2) + " dB, wires " + decimals (b.wire, 3) + ", finite " + (b.finite ? "yes" : "no") + ")");
}
// PANIC mid-cycle in DP-9 (A17): exact silence at the master and on the loop's wires within 25 ms, LOOP stopped with its
// loop kept, and nothing back without its gesture (the instrument's holds silence the sources).
static void regenerationPanic()
{
    const double fs = 48000.0;
    const size_t every = 72000, at = (7 * every + every / 2) / 64 * 64, n = at + 2 * (size_t) fs;      // on a block's start
    Buf radio (n, 0.0f), local (n, 0.0f), l (n), r (n);
    TestSource a;
    a.prepare (fs * 0.73);
    for (size_t i = 0; i < at; ++i) radio[i] = 1.6f * a.next();
    Graph g = noControl();
    g.connect (kRingsAudioOut, kDelayAudioIn); g.connect (kReverbAudioOut, kLoopAudioIn); g.connect (kLoopAudioOut, kMixerIn2);
    Engine e;
    e.prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.korupt = 1; 
    apply (migrate ({ .cables = g, .dissolve = 2, .space = 1 }), c);
    bool quiet = true, played = false;
    size_t s = 0;
    e.eachSample = [&] (const Engine& en) {
        if (s < at) played = played || std::abs (en.output (kLoopAudioOut, 0)) > 1.0e-3f;
        if (s >= at + (size_t) std::lround (0.025 * fs))
            for (const int w : { kRingsAudioOut, kDelayAudioOut, kReverbAudioOut, kLoopAudioOut, kMixerMixOut })
                for (int sd = 0; sd < 2; ++sd) quiet = quiet && std::fpclassify (en.output (w, sd)) == FP_ZERO;
        ++s;
    };
    for (size_t i = 0; i < n; i += 64)
    {
        if (i % every == 0 && i > 0 && i < at) ++c.la[kLoopCapture];
        if (i == at) e.panic();
        e.process (&radio[i], &radio[i], &local[i], &l[i], &r[i], 64, c);
    }
    for (size_t i = at + (size_t) std::lround (0.025 * fs); i < n; ++i) quiet = quiet && std::fpclassify (l[i]) == FP_ZERO && std::fpclassify (r[i]) == FP_ZERO;
    const bool kept = e.looper().state() == loop::State::stopped && e.looper().capturedFrames() > 0;
    check (played && quiet && kept, "RT-07 DP-9, PANIC mid-play: exact silence at the master and on the loop's wires from 25 ms on, for 2 s; LOOP stopped, its loop kept");
}

// ---- RT-08: plugging, pulling and moving a cable at each audio input, while audio runs, everything on. "The steady
// signal" is the render with the plan before, and the one with the plan after, over the same 100 ms from the change (for
// LOOP's input, over LOOP's playback of what it captured across the change):
// the radio fixture is not stationary, so a window elsewhere in time would not be the same signal. Every render has
// the same plan while LOOP captures, so that all play the same loop.
// Not met as written (ROUTING.md A12): the bounds are measured and reported, as --cost is, until the owner decides.
// Asserted: nothing non-finite; the control, that each input has a change that alters the output; and, as a regression
// guard, the sine's steps, which meet the bound.
static void repatching()
{
    std::printf ("RT-08 live repatching at each audio input (A12: the bounds reported, not yet met)\n");
    const double fs = 48000.0;
    const size_t n = 120000, at = 72000, span = 4800, block = 64;    // 2.5 s, the change at 1.5 s (after LOOP's second press), judged over 100 ms
    // LOOP's input is heard only in what LOOP records: for it, LOOP captures again across the change, and the measure is
    // its playback of that capture, 0.5 s, at the same instants in every render
    const size_t again = 60032, played = 84032;     // block-aligned: 1.25 s and 1.75 s
    size_t from0 = at, len = span;                  // what is measured
    Buf sine (n), fixture (n), local (n);
    TestSource a, b;
    a.prepare (fs * 0.73); b.prepare (fs);
    for (size_t i = 0; i < n; ++i) { sine[i] = 0.5f * std::sin (2.0f * kPi * 1000.0f * (float) i / (float) fs); fixture[i] = 1.6f * a.next(); local[i] = b.next(); }

    const Graph common = noControl();
    auto render = [&] (const Buf& radio, const Graph& from, const Graph& to, bool recapture) {
        Engine e;
        e.prepare (fs);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        c.korupt = 1; 
        std::array<Buf, 2> y { Buf (n), Buf (n) };
        for (size_t i = 0; i < n; i += block)
        {
            apply (migrate ({ .cables = i <= 48000 ? common : i < at ? from : to, .dissolve = 2, .space = 1 }), c);
            if (i == 8000 || i == 48000 || (recapture && (i == again || i == played))) ++c.la[kLoopCapture];
            e.process (&radio[i], &radio[i], &local[i], &y[0][i], &y[1][i], (int) block, c);
        }
        return y;
    };
    size_t where = 0;      // the last measure's place, in samples after the change
    auto step = [&] (const Buf& y) { float m = 0; for (size_t i = from0; i < from0 + len; ++i) if (std::abs (y[i] - y[i - 1]) > m) { m = std::abs (y[i] - y[i - 1]); where = i - from0; } return m; };
    auto envelope = [&] (const Buf& y) {     // the largest 10 ms RMS starting in the span
        const size_t w = 480;
        float m = 0;
        for (size_t i = from0; i + w <= from0 + len; i += 48)
        {
            double s = 0;
            for (size_t k = i; k < i + w; ++k) s += (double) y[k] * y[k];
            if (std::sqrt (s / (double) w) > m) { m = (float) std::sqrt (s / (double) w); where = i - from0; }
        }
        return m;
    };
    auto finite = [] (const Buf& y) { for (const float x : y) if (! std::isfinite (x)) return false; return true; };

    const int inputs[] = { kResAudioIn, kLoopAudioIn, kKoruptAudioIn, kDissolveAudioIn, kRingsAudioIn, kFilterAudioIn, kDelayAudioIn, kReverbAudioIn,
                           kMixerIn1, kMixerIn2, kMixerIn3, kMixerIn4 };
    for (const Buf* radio : { &sine, &fixture })
    {
        const std::string what = radio == &sine ? "a 1 kHz sine" : "the radio fixture";
        int changes = 0, clicks = 0, jumps = 0, broken = 0;
        double worstStep = 0, worstDb = -1.0e9;
        std::string worstStepAt, worstDbAt, vacuous;
        for (const int in : inputs)
        {
            Graph g0 = noControl();
            g0.disconnect (kRadioAudioOut, in);                 // nothing into `in`
            Graph g1 = g0, g2 = g0;
            g1.connect (kRadioAudioOut, in);
            g2.connect (kLocalAudioOut, in);
            const bool loop = in == kLoopAudioIn;
            from0 = loop ? played : at; len = loop ? 24000 : span;
            const auto s0 = render (*radio, g0, g0, loop), s1 = render (*radio, g1, g1, loop), s2 = render (*radio, g2, g2, loop);
            struct Change { const char* name; const std::array<Buf, 2> *before, *after; Graph from, to; };
            bool heard = false;
            for (const auto& k : { Change { "plugged", &s0, &s1, g0, g1 }, Change { "pulled", &s1, &s0, g1, g0 }, Change { "moved", &s1, &s2, g1, g2 } })
            {
                const auto y = render (*radio, k.from, k.to, loop);
                ++changes;
                for (int side = 0; side < 2; ++side)
                {
                    heard = heard || ! std::equal (y[side].begin() + (long) at, y[side].end(), (*k.before)[side].begin() + (long) at);
                    const float st = step (y[side]);
                    const size_t stAt = where;
                    const float steady = std::max (step ((*k.before)[side]), step ((*k.after)[side]));
                    const float en = envelope (y[side]);
                    const size_t enAt = where;
                    const float level = std::max (envelope ((*k.before)[side]), envelope ((*k.after)[side]));
                    const double ratio = steady > 0 ? (double) st / (double) steady : (st > 0 ? 1.0e9 : 0.0);
                    const double db = level > 0 && en > 0 ? 20.0 * std::log10 ((double) en / (double) level) : (en > 0 ? 1.0e9 : -1.0e9);
                    const std::string here = std::string (ports[in].id) + " " + k.name + (side ? " (R)" : " (L)");
                    if (ratio > worstStep) { worstStep = ratio; worstStepAt = here + " at " + std::to_string (stAt / 48) + " ms"; }
                    if (db > worstDb) { worstDb = db; worstDbAt = here + " at " + std::to_string (enAt / 48) + " ms"; }
                    clicks += ratio > 1.1; jumps += db > 0.5; broken += ! finite (y[side]);
                }
            }
            if (! heard) vacuous += std::string (vacuous.empty() ? "" : ", ") + ports[in].id;
        }
        std::printf ("  report  RT-08 with %s: worst step %.2f x the steady signal's (%s), worst envelope %+.2f dB (%s); "
                     "%d of %d changes' sides above 1.1 x, %d above +0.5 dB\n",
                     what.c_str(), worstStep, worstStepAt.c_str(), worstDb, worstDbAt.c_str(), clicks, 2 * changes, jumps);
        if (radio == &sine)      // a regression guard, not RT-08 met (A12): the sine's steps meet the bound, and an instant switch does not (1.68 x)
            check (clicks == 0, "RT-08 guard with a 1 kHz sine: no change's step above 1.1 x the steady signal's (" + std::to_string (clicks) + " sides)");
        check (broken == 0, "RT-08 with " + what + ": " + std::to_string (changes) + " changes at 12 audio inputs, nothing non-finite");
        check (vacuous.empty(), "RT-08 control with " + what + ": at each input a change alters the output" + (vacuous.empty() ? "" : " (not: " + vacuous + ")"));
    }
}

// ---- RT-08 as amended (ROUTING.md A16; A29: the second change, the paths through the modules, the gain, accumulation).
//  a) Switching, with deterministic sines, inside windows set by each mechanism (RD10: 15 ms; A2's crossfade at
//     resonator.audio_in: 150 ms), the same for a transition and its references. At the input as its module reads it, and
//     at the mix for mixer.in_1 to in_4 (paths with no memory): the largest sample-to-sample step at most 1.1 x the largest
//     of the renders with each plan of the change held, the intermediate one included (A29); negative control, before and
//     after spliced at the before render's largest sample. At the mix through the modules (every other input, LOOP's
//     included), against the replay (A29): the same render with no change at all, the input reading what it read in the
//     transition (the probe's override), which is the modules' own response to what they heard, their tails meeting the
//     new input included. The transition's largest step at most 1.1 x the replay's. The replay must equal the transition
//     to the sample before the handover, or the case has no reference and fails. Negative control: the replay with the
//     input switched at once (the before render's input, then the after render's, from the before's largest sample in the
//     window). A case whose control is not above 1.1 x is vacuous, and listed.
//  b) Gain, at the mix, over the second from the handover: the transition's 10 ms envelope (hop 1 ms) never more than
//     +0.5 dB above the replay's at the same time, for every change at every input but mixer.in_1; superposition is not
//     used (A29), the replay being exact whatever the module. mixer.in_1 has no replay (its normal, the voice, is not
//     aligned, and a cable is, so no plan held reproduces what came before the handover): reported only, as every input
//     is, against the larger of the plans' renders (A16). Negative controls (A36, replacing A29's): at the measurement
//     point, the mix 1 dB higher from the handover in the transition only, for the plug at every input with a replay,
//     which RT-08b must flag whatever the sources' shares of the mix; and end to end, through a module, ROOM's delay
//     output 1 dB higher from the handover with the delay alone in the mix (cabled into channel 2, channel 1 muted; LOCAL
//     moved to the radio at its input, so the channel keeps its class), predicted at +1.00 dB, which RT-08b must flag and
//     measure within 0.05 dB of the prediction. A control not met invalidates that set's RT-08b verdict (A36).
//  c) Accumulation and protection: accumulation().
// The second change (A29) comes at its sample, 3 ms after the first (in its fade-out: the plan waited for is replaced and
// never adopted) or 7.5 ms after (in its fade-in, after its adoption), the host's block split there.
// ctest runs the development sets; --rt08-dev the development signals at other rates and blocks; --qualify adds A38's
// held-out set, run once, at the candidate's revision; --spent the held-out sets already run (A34), as development evidence.
struct Rt08Set
{
    std::string name;
    double fs = 48000.0;
    size_t block = 64, offset = 0;      // the change `offset` samples after the control tick at or before 1.5 s, handed over at the next block's start
    double second = 0;                  // a second change this long after the first, in seconds (0: none)
    std::function<float (double)> radio, local;      // of time in seconds
};
static size_t handover (const Rt08Set& s)
{
    const size_t at = (size_t) (1.5 * s.fs) / Engine::kControlInterval * Engine::kControlInterval + s.offset;
    return (at + s.block - 1) / s.block * s.block;
}
static size_t secondChange (const Rt08Set& s, size_t h) { return s.second > 0 ? h + (size_t) std::lround (s.second * s.fs) : 0; }
static std::function<float (double)> sine (double hz, double amp) { return [=] (double t) { return (float) (amp * std::sin (2.0 * 3.141592653589793 * hz * t)); }; }
static float maxStep (const Buf& y, size_t from, size_t w)
{
    float m = 0;
    for (size_t i = from; i < from + w && i < y.size(); ++i) m = std::max (m, std::abs (y[i] - y[i - 1]));
    return m;
}
static float splicedStep (const Buf& before, const Buf& after, size_t from, size_t w)      // an instant switch at before's largest sample
{
    size_t k = from;
    for (size_t i = from; i < from + w; ++i) if (std::abs (before[i]) > std::abs (before[k])) k = i;
    float m = 0;
    for (size_t i = from; i < from + w; ++i) m = std::max (m, std::abs ((i < k ? before[i] : after[i]) - (i - 1 < k ? before[i - 1] : after[i - 1])));
    return m;
}
static float maxEnvelope (const Buf& y, size_t from, size_t len, double fs)      // the largest 10 ms RMS, hop 1 ms
{
    const size_t w = (size_t) std::lround (0.010 * fs), hop = (size_t) std::lround (0.001 * fs);
    float m = 0;
    for (size_t i = from; i + w <= from + len && i + w <= y.size(); i += hop)
    {
        double s = 0;
        for (size_t k = i; k < i + w; ++k) s += (double) y[k] * y[k];
        m = std::max (m, (float) std::sqrt (s / (double) w));
    }
    return m;
}
// the largest excess in dB of y's 10 ms RMS over ref's at the same time, hop 1 ms; where both are below -100 dBFS, none
static double envelopeExcess (const Buf& y, const Buf& ref, size_t from, size_t len, double fs)
{
    const size_t w = (size_t) std::lround (0.010 * fs), hop = (size_t) std::lround (0.001 * fs);
    double worst = -1.0e9;
    for (size_t i = from; i + w <= from + len && i + w <= y.size(); i += hop)
    {
        double a = 0, b = 0;
        for (size_t k = i; k < i + w; ++k) { a += (double) y[k] * y[k]; b += (double) ref[k] * ref[k]; }
        a = std::sqrt (a / (double) w); b = std::sqrt (b / (double) w);
        if (a < 1.0e-5 && b < 1.0e-5) continue;
        worst = std::max (worst, b < 1.0e-5 ? 1.0e9 : 20.0 * std::log10 (std::max (a, 1.0e-12) / b));
    }
    return worst;
}
struct Rt08Trace { std::array<Buf, 2> in, mix, out; };
// The plan `from` until the handover h, `to` from there, `then` from h2, where the host's block is split (as a host splits
// its block at a change it renders sample-accurately). With `replay`: no change at all, the plan `from` throughout, and
// `input` reading the replay's samples whatever its plan says (the probe's override, A29). `bump`: an output raised 1 dB from
// the handover (RT-08b's negative controls; the probe's output hook; kMixerMixOut: the mix, RT-08b's measurement point)
static Rt08Trace rt08Render (const Rt08Set& s, bool korupt, int input, const Graph& from, const Graph& to, const Graph* then,
                             size_t n, size_t h, size_t h2, const Buf& radio, const Buf& local, const std::array<Buf, 2>* replay = nullptr, int bump = -1,
                             bool mute1 = false, bool asExplicit = false)      // asExplicit: `from`, `to` and `then` are explicit patches, played as they are (A56)
{
    Engine e;
    e.prepare (s.fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.korupt = korupt ? 1 : 0;
    apply (migrate ({ .cables = noControl(), .dissolve = 2, .space = 1 }), c);      // the switches; the plans below by migration with them (A51)
    if (mute1) c.mx[kMixMute1] = 1.0f;      // channel 1, the voice, adds an exact zero (A36's end-to-end control)
    Rt08Trace t;
    for (auto* b : { &t.in, &t.mix, &t.out }) for (auto& x : *b) x.assign (n, 0.0f);
    size_t k = 0;
    e.eachSample = [&] (const Engine& en) { for (int sd = 0; sd < 2; ++sd) { t.in[(size_t) sd][k] = en.heard (input, sd); t.mix[(size_t) sd][k] = en.output (kMixerMixOut, sd); } ++k; };
    if (replay != nullptr) e.replace = [&] (int in, float& l, float& r) { if (in == input) { l = (*replay)[0][k]; r = (*replay)[1][k]; } };
    if (bump >= 0) e.shape = [&] (int o, float& l, float& r) { if (o == bump && k >= h) { l *= 1.12201845f; r *= 1.12201845f; } };
    const auto planOf = [asExplicit] (const Graph& g) { return asExplicit ? RoutingPlan::fromGraph (g) : migrated (g, 2, 1); };
    const RoutingPlan pCommon = migrated (noControl(), 2, 1), pFrom = planOf (from), pTo = planOf (to), pThen = planOf (then ? *then : to);
    const size_t warm = (size_t) s.fs, press1 = (size_t) (s.fs / 6.0);
    for (size_t i = 0; i < n;)
    {
        size_t end = std::min (n, (i / s.block + 1) * s.block);
        if (then != nullptr && replay == nullptr && i < h2) end = std::min (end, h2);
        c.plan = i < warm ? pCommon : (replay != nullptr || i < h) ? pFrom : (then != nullptr && i >= h2) ? pThen : pTo;
        for (const size_t p : { press1, warm }) if (p >= i && p < end) ++c.la[kLoopCapture];      // LOOP captures, then plays, with every render's same plan
        e.process (&radio[i], &radio[i], &local[i], &t.out[0][i], &t.out[1][i], (int) (end - i), c);
        i = end;
    }
    return t;
}
static void switching (const Rt08Set& s)
{
    const double fs = s.fs;
    const size_t h = handover (s), h2 = secondChange (s, h);
    const size_t span = (size_t) fs, n = std::max (h, h2) + span + 64;
    Buf radio (n), local (n);
    for (size_t i = 0; i < n; ++i) { radio[i] = s.radio ((double) i / fs); local[i] = s.local ((double) i / fs); }
    // RT-08's graphs restated in explicit terms (A56, section 16.9): the base is the explicit patch the harness migrated (its
    // older form's cables replaced normals, so a plug changed more than what one input read). Each input with no cable (g0),
    // RADIO's (g1) or LOCAL's (g2). With Stage 2's inputs, as section 16.1's RT-08 row registers
    const Graph base = migrate ({ .cables = noControl(), .dissolve = 2, .space = 1 }).graph;
    const int inputs[] = { kResAudioIn, kLoopAudioIn, kKoruptAudioIn, kDissolveAudioIn, kRingsAudioIn, kFilterAudioIn, kDelayAudioIn, kReverbAudioIn,
                           kMixerIn1, kMixerIn2, kMixerIn3, kMixerIn4, kDissolveBAudioIn, kReferenceAudioIn, kVoiceWetEngineIn, kVoiceWetReferenceIn, kVoiceBlendWetIn };
    for (const bool korupt : { true, false })
    {
        int cases = 0, fails = 0, vacuous = 0, broken = 0, unreferenced = 0, envelopes = 0, envFails = 0, replays = 0, same = 0, atMix = 0, atMixSeen = 0;
        double worst = 0, worstEnv = -1.0e9, worstPlug = -1.0e9, atMixLeast = 1.0e9, atMixMost = -1.0e9;
        std::string worstAt, worstEnvAt, worstPlugAt, failed, empty, differ, atMixMissed, unreplayed;
        for (const int in : inputs)
        {
            Graph g0 = base;
            for (int f; (f = g0.cableInto (in)) >= 0;) g0.disconnect (f, in);      // nothing into `in` (A56)
            if (! korupt && in == kKoruptAudioIn) g0.connect (kKoruptMixedOut, kMixerIn4);      // heard, though out of the voice
            Graph g1 = g0, g2 = g0;
            g1.connect (kRadioAudioOut, in);
            g2.connect (kLocalAudioOut, in);
            const bool memoryless = in >= kMixerIn1 && in <= kMixerIn4;
            // A29's reason, restated in explicit terms (A56): a replay renders g1, whose cable from RADIO waits for the resonator
            // (RT-38). Where the base has a cable into `in` that does not (it comes from RINGS, VOICE WET or VOICE BLEND, which
            // align), its line holds what that cable carried, and the warm-up's change of plan plays it out in the replay, not in
            // "plugged" (from g0): no replay of "plugged" can be exact there
            const auto alignedIn = [in] (const Graph& g) { const auto a = alignedInputs (RoutingPlan::fromGraph (g));
                                                           for (int q = 0; q < kNumAligned; ++q) if (kAligned[q] == in) return (int) a[(size_t) q];
                                                           return -1; };
            const bool plugReplays = base.cableInto (in) < 0 || alignedIn (base) == alignedIn (g1);
            const size_t w = (size_t) std::lround ((in == kResAudioIn ? 0.150 : 0.015) * fs), len = (h2 > 0 ? h2 - h : 0) + w;
            auto go = [&] (const Graph& a, const Graph& b, const Graph* c, const std::array<Buf, 2>* replay = nullptr) { return rt08Render (s, korupt, in, a, b, c, n, h, h2, radio, local, replay, -1, false, true); };
            const auto s0 = go (g0, g0, nullptr), s1 = go (g1, g1, nullptr), s2 = go (g2, g2, nullptr);
            const bool two = h2 > 0;
            struct Change { const char* name; const Graph *from, *to, *then; const Rt08Trace *before, *mid, *after; };
            const Change changes[] = { { "plugged", &g0, &g1, two ? &g2 : nullptr, &s0, &s1, two ? &s2 : &s1 },
                                       { "pulled", &g1, &g0, two ? &g2 : nullptr, &s1, &s0, two ? &s2 : &s0 },
                                       { "moved", &g1, &g2, two ? &g0 : nullptr, &s1, &s2, two ? &s0 : &s2 } };
            for (const auto& k : changes)
            {
                const auto y = go (*k.from, *k.to, k.then);
                for (int sd = 0; sd < 2; ++sd) for (const float x : y.out[(size_t) sd]) broken += ! std::isfinite (x);
                const std::string change = std::string (ports[in].id) + " " + k.name;
                const bool replayed = in != kMixerIn1      // channel 1's normal (the voice) is not aligned and a cable is: no replay can be exact (A29)
                                      && (k.from != &g0 || plugReplays);      // the same, for "plugged" into an input whose base cable is not (A56)
                if (! replayed && in != kMixerIn1) unreplayed += (unreplayed.empty() ? "" : ", ") + change;
                const auto replay = replayed ? go (g1, g1, nullptr, &y.in) : Rt08Trace {};      // g1: `in` has a cable, so it is read
                bool exact = true;
                if (replayed) for (int sd = 0; sd < 2; ++sd) for (size_t i = 0; i < h; ++i) exact = exact && replay.mix[(size_t) sd][i] == y.mix[(size_t) sd][i];
                if (! exact) { ++unreferenced; failed += (failed.empty() ? "" : "; ") + change + ": its replay differs before the handover"; }
                else if (replayed)      // the same throughout: the change touched nothing but what the input reads
                {
                    ++replays;
                    if (replay.mix == y.mix) ++same;
                    else differ += (differ.empty() ? "" : "; ") + change;
                }
                Rt08Trace instant;
                if (! memoryless && exact && replayed)
                {
                    size_t cut = h;
                    for (size_t i = h; i < h + len; ++i) if (std::abs (k.before->in[0][i]) > std::abs (k.before->in[0][cut])) cut = i;
                    std::array<Buf, 2> spliced = k.before->in;
                    for (int sd = 0; sd < 2; ++sd)
                        std::copy (k.after->in[(size_t) sd].begin() + (std::ptrdiff_t) cut, k.after->in[(size_t) sd].end(), spliced[(size_t) sd].begin() + (std::ptrdiff_t) cut);
                    instant = go (g1, g1, nullptr, &spliced);
                }
                for (int point = 0; point < 2; ++point)      // 0: at the input; 1: at the mix
                    for (int sd = 0; sd < 2; ++sd)
                    {
                        const std::string here = change + (point == 0 ? " at the input" : " at the mix") + (sd ? " (R)" : " (L)");
                        auto at = [&] (const Rt08Trace& t) -> const Buf& { return (point == 0 ? t.in : t.mix)[(size_t) sd]; };
                        float ref, control;
                        if (point == 0 || memoryless)      // A16, the intermediate plan's render among the references (A29)
                        {
                            ref = std::max ({ maxStep (at (*k.before), h, len), maxStep (at (*k.mid), h, len), maxStep (at (*k.after), h, len) });
                            control = splicedStep (at (*k.before), at (*k.after), h, len);
                        }
                        else      // A29: through the modules, against their own response to what they heard
                        {
                            if (! exact || ! replayed) continue;      // no reference through the modules (A56)
                            ref = maxStep (replay.mix[(size_t) sd], h, len);
                            control = maxStep (instant.mix[(size_t) sd], h, len);
                        }
                        if (ref <= 0.0f || control <= 1.1f * ref) { ++vacuous; empty += (empty.empty() ? "" : "; ") + here; continue; }
                        const double ratio = (double) maxStep (at (y), h, len) / (double) ref;
                        ++cases;
                        if (ratio > worst) { worst = ratio; worstAt = here; }
                        if (ratio > 1.1) { ++fails; failed += (failed.empty() ? "" : "; ") + here + " " + decimals (ratio, 3) + " x"; }
                    }
                if (! exact) continue;
                if (replayed && k.from == &g0)      // RT-08b's control at its measurement point (A36): the plug, the mix 1 dB higher from the handover
                {
                    const auto f = rt08Render (s, korupt, in, *k.from, *k.to, k.then, n, h, h2, radio, local, nullptr, kMixerMixOut, false, true);
                    double db = -1.0e9;
                    for (int sd = 0; sd < 2; ++sd) db = std::max (db, envelopeExcess (f.mix[(size_t) sd], replay.mix[(size_t) sd], h, span, fs));
                    const bool seen = f.in == y.in && db > 0.5;      // the input read as without it, so the replay is still its reference
                    ++atMix; atMixSeen += seen;
                    atMixLeast = std::min (atMixLeast, db); atMixMost = std::max (atMixMost, db);
                    if (! seen) atMixMissed += (atMixMissed.empty() ? "" : "; ") + change + " " + decimals (db, 2) + " dB" + (f.in == y.in ? "" : " (its input changed)");
                }
                for (int sd = 0; sd < 2; ++sd)      // b) the envelope at the mix against the replay's; and, reported, against the plans' renders
                {
                    const float level = std::max ({ maxEnvelope (k.before->mix[(size_t) sd], h, span, fs), maxEnvelope (k.mid->mix[(size_t) sd], h, span, fs),
                                                    maxEnvelope (k.after->mix[(size_t) sd], h, span, fs) }),
                                en = maxEnvelope (y.mix[(size_t) sd], h, span, fs);
                    const double rel = level > 0 && en > 0 ? 20.0 * std::log10 ((double) en / level) : -1.0e9;
                    if (rel > worstPlug) { worstPlug = rel; worstPlugAt = change + (sd ? " (R)" : " (L)"); }
                    if (! replayed) continue;
                    const double db = envelopeExcess (y.mix[(size_t) sd], replay.mix[(size_t) sd], h, span, fs);
                    ++envelopes;
                    if (db > worstEnv) { worstEnv = db; worstEnvAt = change + (sd ? " (R)" : " (L)"); }
                    envFails += db > 0.5;
                }
            }
        }
        const std::string what = s.name + ", KORUPT " + (korupt ? "on" : "off");
        const bool atMixMet = atMix > 0 && atMixSeen == atMix;
        check (atMixMet, "RT-08b's control at its measurement point (A36), " + what + ": the mix 1 dB higher from the handover, at the plug into each of "
                         + std::to_string (atMix) + " inputs, flagged in every one (" + std::to_string (atMixSeen) + "; measured " + decimals (atMixLeast, 2) + " to "
                         + decimals (atMixMost, 2) + " dB above the replay)" + (atMixMissed.empty() ? "" : "; not: " + atMixMissed));
        bool moduleMet = false;
        {   // RT-08b's end-to-end control (A36): ROOM's delay alone in the mix (channel 2; channel 1 muted), LOCAL moved to the
            // radio at its input (the channel's class kept), its output 1 dB higher from the handover in the transition only.
            // The replay, made from what the input read, does not hold it: predicted +1.00 dB at the mix.
            Graph g0 = noControl();
            g0.disconnect (kRadioAudioOut, kDelayAudioIn);
            g0.connect (kDelayAudioOut, kMixerIn2);
            Graph g1 = g0;
            g0.connect (kLocalAudioOut, kDelayAudioIn);
            g1.connect (kRadioAudioOut, kDelayAudioIn);
            const auto y = rt08Render (s, korupt, kDelayAudioIn, g0, g1, nullptr, n, h, h2, radio, local, nullptr, kDelayAudioOut, true);
            const auto replay = rt08Render (s, korupt, kDelayAudioIn, g1, g1, nullptr, n, h, h2, radio, local, &y.in, -1, true);
            double db = -1.0e9;
            for (int sd = 0; sd < 2; ++sd) db = std::max (db, envelopeExcess (y.mix[(size_t) sd], replay.mix[(size_t) sd], h, span, fs));
            moduleMet = db > 0.5 && std::abs (db - 20.0 * std::log10 (1.12201845)) <= 0.05;
            check (moduleMet, "RT-08b's end-to-end control (A36), " + what + ": ROOM's delay alone in the mix, its output 1 dB higher from the handover, in the transition only, "
                              "flagged and measured as predicted (" + decimals (db, 3) + " dB above the replay; predicted 1.000, within 0.05)");
        }
        std::printf ("  report  RT-08a %s: worst step %.3f x (%s); %d vacuous (no instant switch above 1.1 x there): %s\n", what.c_str(), worst, worstAt.c_str(), vacuous, empty.empty() ? "none" : empty.c_str());
        check (fails == 0 && unreferenced == 0 && cases > 0, "RT-08a switching, " + what + ": " + std::to_string (cases) + " measures (inputs and the mixer's paths against the plans' renders, "
                                                             "the modules' paths against the replay; not at the mix where no replay can be exact: " + (unreplayed.empty() ? std::string ("none") : unreplayed)
                                                             + "), " + std::to_string (fails) + " above 1.1 x" + (failed.empty() ? "" : " (" + failed + ")"));
        check (broken == 0, "RT-08 " + what + ": nothing non-finite");
        std::printf ("  report  RT-08 %s: %d of %d replays equal the transition at the mix throughout (the change touched nothing but what its input reads); the others: %s\n",
                     what.c_str(), same, replays, differ.empty() ? "none" : differ.c_str());
        std::printf ("  report  RT-08b %s: the envelope at the mix over the larger of the plans' renders, at most %+.2f dB (%s)\n", what.c_str(), worstPlug, worstPlugAt.c_str());
        const bool controlsMet = atMixMet && moduleMet;      // A36: a control not met, and the verdict has no working control
        check (controlsMet && envFails == 0 && unreferenced == 0 && envelopes > 0, "RT-08b gain, " + what + ": " + std::to_string (envelopes) + " envelopes at the mix over 1 s within +0.5 dB of the replay's (every input but mixer.in_1, and " + (unreplayed.empty() ? std::string ("no other") : unreplayed) + ", reported) (worst "
                                                                    + decimals (worstEnv, 3) + " dB, " + worstEnvAt + ")" + (controlsMet ? "" : "; INVALID: a control was not met (A36)"));
    }
}

// ---- RT-08c as amended (A29, A37, A41): accumulation and protection, at the mix (before LEVEL and the ceiling, which would
// hide it). The 36 changes (each audio input plugged, pulled, moved), one every 250 ms, cycled 256 times (A41; A37's 64,
// A29's 20); every fifth abandoned 3 ms into its fade (the plan before it comes back), at its sample, the block split there.
// Each cycle's peak and RMS at the mix, in dB from the first cycle's. Sustained accumulation, for both (A37): the
// least-squares trend projected over the 255 cycles from the first to the last at most +0.5 dB, and the mean of the last 128
// cycles at most +0.5 dB above the first 128's. Each half spans two periods or more of any cycle-to-cycle variation with a
// period up to 64 cycles: a slower one is not told from growth here, and fails. (A41: over 64 cycles, 5 of 101 development
// frequencies failed without growth, four by the trend's scatter and one by a swing of about 43 cycles; over 256, none.)
// A29's statistics over the first 20 cycles (the trend; the last five over the first five) are reported, not judged.
// Positive control: KORUPT on, each change leaving every channel's LEVEL higher, compounding to +1.9 dB over the 255 cycles
// (A29's total); both statistics, peak and RMS, must exceed +0.5 dB, or the set's verdicts are invalid (A37). The master
// never above the ceiling; nothing non-finite. Then PANIC 3 ms into a fade, at its sample: exact silence at the master within 25 ms, and
// nothing back without its gesture (the instrument's holds silence RADIO and LOCAL, so the sources here go silent with it).
static void accumulation (const Rt08Set& s, const PatchState* base = nullptr, std::vector<RoutingPlan> plans = {})      // A47: `base`'s own changes, `plans` (RT-08c in one H1 set)
{
    const double fs = s.fs;
    const int inputs[] = { kResAudioIn, kLoopAudioIn, kKoruptAudioIn, kDissolveAudioIn, kRingsAudioIn, kFilterAudioIn, kDelayAudioIn, kReverbAudioIn,
                           kMixerIn1, kMixerIn2, kMixerIn3, kMixerIn4 };
    for (const int in : inputs)
    {
        if (base != nullptr) break;
        Graph g0 = noControl();
        g0.disconnect (kRadioAudioOut, in);
        Graph g1 = g0, g2 = g0;
        g1.connect (kRadioAudioOut, in);
        g2.connect (kLocalAudioOut, in);
        for (const Graph* g : { &g1, &g0, &g2 }) plans.push_back (migrated (*g, 2, 1));
    }
    constexpr size_t kCycles = 256;      // A41 (A37: 64)
    const size_t every = (size_t) std::lround (0.25 * fs), cycle = plans.size() * every, start = (size_t) (1.5 * fs), n = start + kCycles * cycle;
    const size_t late = (size_t) std::lround (0.003 * fs), press1 = (size_t) (fs / 6.0), warm = (size_t) fs;
    Buf radio (s.block), local (s.block), l (s.block), r (s.block);      // one block at a time (A41's length: 9216 changes)
    const RoutingPlan common = base != nullptr ? RoutingPlan::fromGraph (base->graph) : migrated (noControl(), 2, 1);
    struct Run { std::vector<double> peak, rms; bool inside = true; };
    auto run = [&] (bool korupt, bool grow) {
        Engine e;
        e.prepare (fs);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        c.korupt = korupt ? 1 : 0;
        apply (base != nullptr ? *base : migrate ({ .cables = noControl(), .dissolve = 2, .space = 1 }), c);
        std::vector<float> pk (kCycles, 0.0f);
        std::vector<double> en (kCycles, 0.0);
        size_t k = 0;
        bool inside = true;
        e.eachSample = [&] (const Engine& x) {
            if (k >= start) { const size_t q = (k - start) / cycle; for (int sd = 0; sd < 2; ++sd) { const float v = x.output (kMixerMixOut, sd); pk[q] = std::max (pk[q], std::abs (v)); en[q] += (double) v * v; } }
            ++k;
        };
        for (size_t i = 0; i < n;)
        {
            size_t end = std::min (n, (i / s.block + 1) * s.block);
            if (i < start) end = std::min (end, start);
            else { const size_t base = i - (i - start) % every; if (base + late > i) end = std::min (end, base + late); end = std::min (end, base + every); }
            if (i < warm) c.plan = common;
            else if (i < start) c.plan = plans.back();
            else
            {
                const size_t j = (i - start) / every, into = (i - start) % every;
                c.plan = (j % 5 == 4 && into >= late) ? plans[(j + plans.size() - 1) % plans.size()] : plans[j % plans.size()];
            }
            if (grow)      // A37: each change leaves the LEVELs higher, from -1.9 dB to unity at the last cycle's start
            {
                const double j = i < start ? 0.0 : (double) ((i - start) / every), all = (double) ((kCycles - 1) * plans.size());
                for (int ch = 0; ch < kNumChannels; ++ch) c.mx[(size_t) (kMixLevel1 + ch)] = 0.75f * (float) std::pow (10.0, (-1.9 + 1.9 * std::min (1.0, j / all)) / 40.0);      // gain (x / 0.75)^2
            }
            for (const size_t p : { press1, warm }) if (p >= i && p < end) ++c.la[kLoopCapture];
            for (size_t j = i; j < end; ++j) { radio[j - i] = s.radio ((double) j / fs); local[j - i] = s.local ((double) j / fs); }
            e.process (radio.data(), radio.data(), local.data(), l.data(), r.data(), (int) (end - i), c);
            for (size_t j = 0; j < end - i; ++j) inside = inside && std::isfinite (l[j]) && std::isfinite (r[j]) && std::abs (l[j]) <= Engine::kCeiling && std::abs (r[j]) <= Engine::kCeiling;
            i = end;
        }
        Run out;
        out.inside = inside;
        for (size_t q = 0; q < kCycles; ++q) { out.peak.push_back (20.0 * std::log10 ((double) pk[q] / pk[0])); out.rms.push_back (10.0 * std::log10 (en[q] / en[0])); }
        return out;
    };
    auto stats = [] (const Run& x) { const size_t m = x.peak.size(), half = m / 2;      // A37: the trend over the observation, and its halves
                                     return std::array<double, 4> { lsSlope (x.peak, 0, m) * (double) (m - 1), lsSlope (x.rms, 0, m) * (double) (m - 1),
                                                                    mean (x.peak, half, m) - mean (x.peak, 0, half), mean (x.rms, half, m) - mean (x.rms, 0, half) }; };
    auto said = [] (const std::array<double, 4>& a) { return "trend over the " + std::to_string (kCycles) + " cycles peak " + decimals (a[0], 2) + ", RMS " + decimals (a[1], 2) + " dB; the last "
                                                             + std::to_string (kCycles / 2) + " over the first " + std::to_string (kCycles / 2) + ", peak "
                                                             + decimals (a[2], 2) + ", RMS " + decimals (a[3], 2) + " dB"; };
    auto a29 = [] (const Run& x) { return "trend over the first 20 cycles peak " + decimals (lsSlope (x.peak, 0, 20) * 19.0, 2) + ", RMS " + decimals (lsSlope (x.rms, 0, 20) * 19.0, 2)
                                          + " dB; their last five over their first five, peak " + decimals (mean (x.peak, 15, 20) - mean (x.peak, 0, 5), 2) + ", RMS "
                                          + decimals (mean (x.rms, 15, 20) - mean (x.rms, 0, 5), 2) + " dB"; };
    bool controlSeen = false;
    {
        const auto a = stats (run (true, true));
        controlSeen = *std::min_element (a.begin(), a.end()) > 0.5;
        check (controlSeen, "RT-08c " + s.name + ": the positive control, KORUPT on, each change leaving every channel's LEVEL higher (+1.9 dB over the " + std::to_string (kCycles - 1) + " cycles), is seen by both statistics, peak and RMS ("
                            + said (a) + "; each above +0.5)");
    }
    for (const bool korupt : { true, false })
    {
        const Run x = run (korupt, false);
        const auto a = stats (x);
        const std::string what = s.name + ", KORUPT " + (korupt ? "on" : "off");
        std::string pt, rt;
        for (size_t q = 0; q < kCycles; ++q) { pt += (q ? " " : "") + decimals (x.peak[q], 2); rt += (q ? " " : "") + decimals (x.rms[q], 2); }
        std::printf ("  report  RT-08c %s: each cycle at the mix, dB from the first's: peak %s; RMS %s\n", what.c_str(), pt.c_str(), rt.c_str());
        std::printf ("  report  RT-08c %s: A29's statistics, not judged (A37): %s\n", what.c_str(), a29 (x).c_str());
        if (base != nullptr)      // A57, reported: cycles in which the mix stays silent throughout (below -100 dB of the first), and A41's statistics without them
        {
            std::vector<double> qs, pk, rm;
            for (size_t q = 0; q < kCycles; ++q) if (x.peak[q] >= -100.0) { qs.push_back ((double) q); pk.push_back (x.peak[q]); rm.push_back (x.rms[q]); }
            const auto trend = [&qs] (const std::vector<double>& y) {
                double mq = 0, my = 0, sqq = 0, sqy = 0;
                for (size_t i = 0; i < y.size(); ++i) { mq += qs[i]; my += y[i]; }
                mq /= (double) y.size(); my /= (double) y.size();
                for (size_t i = 0; i < y.size(); ++i) { sqq += (qs[i] - mq) * (qs[i] - mq); sqy += (qs[i] - mq) * (y[i] - my); }
                return sqy / sqq * (double) (kCycles - 1); };
            const auto halves = [&qs] (const std::vector<double>& y) {
                double a = 0, b = 0; int na = 0, nb = 0;
                for (size_t i = 0; i < y.size(); ++i) if (qs[i] < (double) (kCycles / 2)) { a += y[i]; ++na; } else { b += y[i]; ++nb; }
                return b / nb - a / na; };
            std::string where;
            for (size_t q = 0; q < kCycles && where.size() < 60; ++q) if (x.peak[q] < -100.0) where += (where.empty() ? "" : " ") + std::to_string (q);
            std::printf ("  report  RT-08c %s: %zu of %zu cycles with the mix silent throughout (cycles %s ...); without them, trend peak %.2f, RMS %.2f dB; the last half over the first, peak %.2f, RMS %.2f dB\n",
                         what.c_str(), kCycles - qs.size(), kCycles, where.c_str(), trend (pk), trend (rm), halves (pk), halves (rm));
        }
        const double most = *std::max_element (a.begin(), a.end());
        check (controlSeen && most <= 0.5, "RT-08c " + what + ": " + std::to_string (kCycles * plans.size()) + " changes, no sustained accumulation at the mix (" + said (a) + "; at most +0.5)"
                                           + (controlSeen ? "" : "; INVALID: its positive control was not seen (A37)"));
        check (x.inside, "RT-08c " + what + ": the master never above the ceiling, nothing non-finite");
    }
    if (base == nullptr)      // PANIC 3 ms into a moved cable's fade, at its sample, everything on (A47's H5 has its own)
    {
        Graph g1 = noControl(), g2 = noControl();
        g1.connect (kRadioAudioOut, kMixerIn2); g2.connect (kLocalAudioOut, kMixerIn2);
        const RoutingPlan p1 = migrated (g1, 2, 1), p2 = migrated (g2, 2, 1);
        const size_t h = (start + s.block - 1) / s.block * s.block, p = h + late, m2 = p + (size_t) fs;
        Buf src (m2, 0.0f), loc (m2, 0.0f), l (m2), r (m2);
        for (size_t i = 0; i < p; ++i) { src[i] = s.radio ((double) i / fs); loc[i] = s.local ((double) i / fs); }
        Engine e;
        e.prepare (fs);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        c.korupt = 1;
        apply (migrate ({ .cables = noControl(), .dissolve = 2, .space = 1 }), c);
        for (size_t i = 0; i < m2;)
        {
            size_t end = std::min (m2, (i / s.block + 1) * s.block);
            if (i < p) end = std::min (end, p);
            c.plan = i < warm ? common : i < h ? p1 : p2;
            for (const size_t q : { press1, warm }) if (q >= i && q < end) ++c.la[kLoopCapture];
            if (i == p) e.panic();
            e.process (&src[i], &src[i], &loc[i], &l[i], &r[i], (int) (end - i), c);
            i = end;
        }
        bool silent = true, sounded = false;
        for (size_t i = 0; i < p; ++i) sounded = sounded || std::abs (l[i]) > 1.0e-3f;
        for (size_t i = p + (size_t) std::lround (0.025 * fs); i < m2; ++i) silent = silent && std::fpclassify (l[i]) == FP_ZERO && std::fpclassify (r[i]) == FP_ZERO;
        check (sounded && silent, "RT-08c " + s.name + ": PANIC 3 ms into a fade, at its sample, exact silence at the master from 25 ms on, for 1 s");
    }
}

// ---- RT-09 (RD9): the reported latency is `late` for every demo patch, at every rate, and the mixer aligns its channels
// to it: a channel whose sources never passed through Rings is delayed by `late`, one that did is not. One source through
// two channels, one through Rings and one not: the direct one exactly the source `late` samples later, the Rings one
// exactly rings.audio_out, undelayed (Rings itself answers `late` samples late: RP-04).
static std::string fixtures() { return WILDBAND_FIXTURES "/patches"; }
static void latency()
{
    std::printf ("RT-09 latency and the mixer's alignment (RD9)\n");
    {
        bool all = true;
        std::string seen;
        for (const double fs : kRates)
        {
            int late = -1;
            for (int n = 1; n <= kNumDemoPatches; ++n)
            {
                const auto d = loadDemoPatch (fixtures(), n);
                Engine e;
                e.prepare (fs);
                Controls c;
                for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
                apply (d.state, c); c.mx = d.mx; c.korupt = d.korupt;
                Buf z (256, 0.0f), l (256), r (256);
                e.process (z.data(), z.data(), z.data(), l.data(), r.data(), 256, c);
                if (late < 0) late = e.latency();
                all = all && d.ok && e.latency() == late && late > 0;
            }
            seen += (seen.empty() ? "" : ", ") + std::to_string (late);
        }
        check (all, "RT-09 the " + std::to_string (kNumDemoPatches) + " demo patches load and each reports `late`, by the rate alone (" + seen + " samples at 44.1, 48 and 96 kHz)");
    }
    for (const double fs : kRates)
    {
        const size_t n = (size_t) (0.5 * fs);
        Buf src (n, 0.0f), zero (n, 0.0f), l (n), r (n);
        TestSource s;
        s.prepare (fs);
        for (auto& x : src) x = s.next();
        Graph g = noControl();
        g.connect (kLocalAudioOut, kRingsAudioIn); g.connect (kRingsAudioOut, kMixerIn2);
        g.connect (kLocalAudioOut, kMixerIn3);
        Engine e;
        e.prepare (fs);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        apply (migrate ({ .cables = g }), c);
        c.mx[kMixMute1] = 1.0f;
        const size_t late = (size_t) e.latency();
        std::array<Buf, 2> ring { Buf (n), Buf (n) }, mix { Buf (n), Buf (n) };
        size_t k = 0;
        e.eachSample = [&] (const Engine& en) { for (int sd = 0; sd < 2; ++sd) { ring[(size_t) sd][k] = en.output (kRingsAudioOut, sd); mix[(size_t) sd][k] = en.output (kMixerMixOut, sd); } ++k; };
        for (size_t i = 0; i < n; i += 64) e.process (&zero[i], &zero[i], &src[i], &l[i], &r[i], (int) std::min<size_t> (64, n - i), c);
        bool aligned = true, heard = false;
        for (int sd = 0; sd < 2; ++sd)
            for (size_t i = 0; i < n; ++i)
            {
                const float direct = i >= late ? src[i - late] : 0.0f;
                aligned = aligned && mix[(size_t) sd][i] == ring[(size_t) sd][i] + direct;
                heard = heard || std::abs (ring[(size_t) sd][i]) > 1.0e-3f;
            }
        check (aligned && heard, "RT-09 " + std::to_string ((int) fs) + " Hz: LOCAL through Rings into channel 2 and straight into channel 3: the mix is rings.audio_out as it is plus LOCAL exactly "
                                 + std::to_string (late) + " samples later, to the sample");
    }
    // the rule per channel: delayed when none of its sources passed through Rings (DP-4's sub, DP-3, DP-8's three), not when
    // one did (DP-4's resonator, DP-5, DP-9, DP-10's voice); A3: reset and PANIC clear the lines
    {
        const struct { int n; bool want[kNumChannels]; } cases[] = { { 3, { false, true, false, false } }, { 4, { false, false, true, false } }, { 5, { false, false, false, false } },
                                                                    { 8, { false, true, true, true } }, { 9, { false, false, false, false } }, { 10, { false, false, false, false } } };
        int wrong = 0;
        std::string which;
        for (const auto& k : cases)
        {
            const auto d = loadDemoPatch (fixtures(), k.n);
            const auto a = alignedChannels (RoutingPlan::fromGraph (d.state.graph));
            for (int ch = 0; ch < kNumChannels; ++ch) if (a[(size_t) ch] != k.want[ch]) { ++wrong; which += " " + d.name + "/" + std::to_string (ch + 1); }
        }
        check (wrong == 0, "RT-09 the channels delayed, by demo patch: DP-3's 2, DP-4's 3, DP-8's 2 to 4; none in DP-5, DP-9 and DP-10 (" + std::to_string (wrong) + " wrong" + which + ")");
    }
}

// ---- RT-09 through a pulled cable (A26's first kind): when a channel's last cable is pulled, its alignment line plays out
// what it holds, so the channel stays exactly its input `late` samples later, at each rate, at 64-sample and odd blocks.
// Plugged again in the same class at any moment around the pull's adoption: the same. Plugged again from after Rings (the
// other class) while the line drains: no step larger than the input's own plus the 5 ms crossover's (|dy| <= max |dx| +
// 2 gateStep max |x|, as y = (1 - w) x[n] + w x[n - late]). PANIC at any moment of the drain, the shells' holds silencing
// the sources: exact silence from there on. Plugged into a channel with nothing in it (A35), never used or its line drained:
// heard at its own class's delay from its first sample, there being nothing to cross from (the radio, exactly `late` samples
// later; rings.audio_out, exactly at once). Development signals (1 kHz and 700 Hz radio, 330 Hz LOCAL), not RT-08's sets
static void draining()
{
    std::printf ("RT-09 the mixer's alignment through a pulled cable (A26, first kind)\n");
    for (const double fs : kRates)
    {
        const size_t n = (size_t) (0.2 * fs), pull = (size_t) (0.1 * fs) / 8 * 8, fade = (size_t) std::ceil (0.005 * fs);
        Buf radioL (n), radioR (n), local (n), zero (n, 0.0f);
        for (size_t i = 0; i < n; ++i)
        {
            const double t = (double) i / fs;
            radioL[i] = (float) (0.5 * std::sin (2.0 * 3.141592653589793 * 1000.0 * t)); radioR[i] = (float) (0.3 * std::sin (2.0 * 3.141592653589793 * 700.0 * t));
            local[i] = (float) (0.4 * std::sin (2.0 * 3.141592653589793 * 330.0 * t));
        }
        Graph base = noControl();
        base.connect (kLocalAudioOut, kRingsAudioIn);      // in every plan, so that only mixer.in_3 changes
        Graph plugged = base, other = base;
        plugged.connect (kRadioAudioOut, kMixerIn3); other.connect (kRingsAudioOut, kMixerIn3);
        auto played = [] (const Graph& g) { return RoutingPlan::fromGraph (migrate ({ .cables = g }).graph); };      // as before Stage 2: by migration (A51, section 16.2)
        const RoutingPlan pIn = played (plugged), pOut = played (base), pOther = played (other);
        std::array<Buf, 2> x, y;
        int late = 0;
        auto run = [&] (size_t block, const RoutingPlan& after, size_t again, size_t panicAt, bool fresh = false)      // fresh: nothing in mixer.in_3 before `again`
        {
            Engine e;
            e.prepare (fs);
            late = e.latency();
            Controls c;
            for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
            c.mx[kMixMute1] = 1.0f;      // channel 1, the voice, adds an exact zero: the mix is channel 3
            for (auto* b : { &x, &y }) for (auto& v : *b) v.assign (n, 0.0f);
            size_t k = 0;
            e.eachSample = [&] (const Engine& en) { for (int sd = 0; sd < 2; ++sd) { x[(size_t) sd][k] = en.heard (kMixerIn3, sd); y[(size_t) sd][k] = en.output (kMixerMixOut, sd); } ++k; };
            Buf l (n), r (n);
            for (size_t i = 0; i < n; i += block)
            {
                c.plan = i < pull && ! fresh ? pIn : i < again ? pOut : after;
                if (i == panicAt) e.panic();
                const bool held = i >= panicAt;
                e.process (held ? &zero[i] : &radioL[i], held ? &zero[i] : &radioR[i], held ? &zero[i] : &local[i], &l[i], &r[i], (int) std::min (block, n - i), c);
            }
        };
        auto delayed = [&] { bool ok = true; for (int sd = 0; sd < 2; ++sd) for (size_t i = 0; i < n; ++i) ok = ok && y[(size_t) sd][i] == (i >= (size_t) late ? x[(size_t) sd][i - (size_t) late] : 0.0f); return ok; };
        const auto rate = std::to_string ((int) fs) + " Hz";
        // pulled: the tail in the line when the pull was adopted, then the channel exactly delayed throughout
        {
            bool exact = true;
            float tail = 1.0f;
            for (const size_t block : { (size_t) 64, (size_t) 37 })
            {
                run (block, pOut, n, n);
                exact = exact && delayed();
                size_t last = pull;
                for (size_t i = pull; i < n; ++i) if (x[0][i] != 0.0f) last = i;
                float m = 0;
                for (size_t i = last + 1 - (size_t) late; i <= last; ++i) m = std::max (m, std::abs (x[0][i]));
                tail = std::min (tail, m);
            }
            check (exact && tail > 1.0e-3f, "RT-09 " + rate + ": channel 3's last cable pulled: its line plays out (largest of its last "
                                            + std::to_string (late) + " samples heard " + std::to_string (tail) + "), the channel exactly its input "
                                            + std::to_string (late) + " samples later, at blocks of 64 and 37");
        }
        // pulled, then the radio plugged in again at every 8th sample from 32 before the fade's end to 64 after the line drained
        {
            int wrong = 0, runs = 0;
            for (size_t again = (pull + fade - 32) / 8 * 8; again <= pull + fade + 16 + (size_t) late + 64; again += 8, ++runs) { run (8, pIn, again, n); wrong += ! delayed(); }
            check (wrong == 0, "RT-09 " + rate + ": pulled, then plugged in again from the radio, at " + std::to_string (runs) + " moments around the drain: exactly delayed in every one ("
                               + std::to_string (wrong) + " not)");
        }
        // pulled, then rings.audio_out plugged in while the line drains: the crossover is continuous
        {
            int wrong = 0, runs = 0, heard = 0;
            const float gateStep = (float) (1.0 / (0.005 * fs));
            for (size_t again = (pull + fade - 32) / 8 * 8; again <= pull + fade + 16 + (size_t) late + 64; again += 8, ++runs)
            {
                run (8, pOther, again, n);
                for (int sd = 0; sd < 2; ++sd)
                {
                    float dx = 0, dy = 0, px = 0;
                    for (size_t i = 1; i < n; ++i)
                    {
                        dx = std::max (dx, std::abs (x[(size_t) sd][i] - x[(size_t) sd][i - 1])); dy = std::max (dy, std::abs (y[(size_t) sd][i] - y[(size_t) sd][i - 1]));
                        px = std::max (px, std::abs (x[(size_t) sd][i]));
                    }
                    wrong += dy > dx + 2.0f * gateStep * px + 1.0e-6f;
                    heard += sd == 0 && sounds (Buf (y[0].begin() + (std::ptrdiff_t) (again + 4 * fade), y[0].end()));
                }
            }
            check (wrong == 0 && heard == runs, "RT-09 " + rate + ": pulled, then rings.audio_out plugged in while the line drains (" + std::to_string (runs)
                                                + " moments): no step beyond the input's own and the crossover's (" + std::to_string (wrong) + " sides beyond), the resonator heard after");
        }
        // A35: into a channel with nothing in it. The radio into channel 3 never used: exactly delayed throughout, at blocks
        // of 8 (every 8th sample from the pull's moment to 64 after), 37 and 64. rings.audio_out into channel 3 after its line
        // drained (every 8th sample from 8 to 64 after): the radio exactly delayed before, rings.audio_out exactly at once after
        {
            int wrong = 0, runs = 0;
            for (size_t again = pull; again <= pull + 64; again += 8, ++runs) { run (8, pIn, again, n, true); wrong += ! delayed(); }
            for (const size_t block : { (size_t) 37, (size_t) 64 }) { run (block, pIn, pull, n, true); wrong += ! delayed(); ++runs; }
            check (wrong == 0, "RT-09 " + rate + ": the radio plugged into channel 3 never used, at " + std::to_string (runs) + " moments and blocks: exactly delayed from its first sample in every one ("
                               + std::to_string (wrong) + " not)");
        }
        {
            int wrong = 0, runs = 0;
            for (size_t again = pull + fade + 16 + (size_t) late + 8; again <= pull + fade + 16 + (size_t) late + 64; again += 8, ++runs)
            {
                run (8, pOther, again, n);
                bool ok = true;
                for (int sd = 0; sd < 2; ++sd)
                    for (size_t i = 0; i < n; ++i)
                        ok = ok && y[(size_t) sd][i] == (i >= again ? x[(size_t) sd][i] : i >= (size_t) late ? x[(size_t) sd][i - (size_t) late] : 0.0f);
                wrong += ! ok;
            }
            check (wrong == 0, "RT-09 " + rate + ": rings.audio_out plugged into channel 3 after its line drained, at " + std::to_string (runs)
                               + " moments: the radio exactly delayed before, rings.audio_out exactly at once after, in every one (" + std::to_string (wrong) + " not)");
        }
        // PANIC at every 8th sample of the drain: exact silence from there on
        {
            int loud = 0, runs = 0;
            for (size_t at = (pull + fade - 16) / 8 * 8; at <= pull + fade + 16 + (size_t) late + 16; at += 8, ++runs)
            {
                run (8, pOut, n, at);
                for (int sd = 0; sd < 2; ++sd) for (size_t i = at; i < n; ++i) loud += std::fpclassify (y[(size_t) sd][i]) != FP_ZERO;
            }
            check (loud == 0, "RT-09 " + rate + ": PANIC at " + std::to_string (runs) + " moments of the drain, the sources held: exact silence at the mix from there on ("
                              + std::to_string (loud) + " samples not)");
        }
    }
}

// ---- RT-12 at the engine (IR8, IR5): each demo patch with ROOM and KORUPT on, LOOP capturing then playing, the radio and
// LOCAL playing; PANIC mid-play. From 25 ms on, exact silence at the master and at every audio output for 1 s, the
// shells' holds silencing the sources (RECEIVE off, LOCAL held, as PanicCheck checks in the shells); LOOP stopped, its loop
// kept; the plan and the mixer are the shells' and untouched (IR5). CC 120 and the editor's button are the shells'
// (PanicCheck, RT-12 in the plug-in).
static void panicPatches()
{
    std::printf ("RT-12 PANIC in every demo patch, at the engine\n");
    const double fs = 48000.0;
    const size_t at = (size_t) (2.0 * fs) / 64 * 64, n = at + (size_t) (1.0 * fs);
    Buf radio (n, 0.0f), local (n, 0.0f), l (n), r (n);
    TestSource a, b;
    a.prepare (fs * 0.73); b.prepare (fs);
    for (size_t i = 0; i < at; ++i) { radio[i] = a.next(); local[i] = 0.5f * b.next(); }
    int quiet = 0, kept = 0, played = 0;
    std::string which;
    for (int k = 1; k <= kNumDemoPatches; ++k)
    {
        const auto d = loadDemoPatch (fixtures(), k);
        Engine e;
        e.prepare (fs);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        apply (asPlayed (d.legacy, 0, 1), c); c.mx = d.mx;
        c.korupt = 1;
        bool silent = true, sounded = false;
        size_t s = 0;
        e.eachSample = [&] (const Engine& en) {
            if (s >= at + (size_t) std::lround (0.025 * fs))
                for (int p = 0; p < kFirstInput; ++p)
                    if (ports[p].type == PortType::Audio) for (int sd = 0; sd < 2; ++sd) silent = silent && std::fpclassify (en.output (p, sd)) == FP_ZERO;
            ++s;
        };
        for (size_t i = 0; i < n; i += 64)
        {
            if (i == (size_t) (0.5 * fs) / 64 * 64 || i == (size_t) (1.5 * fs) / 64 * 64) ++c.la[kLoopCapture];      // capture 1 s, then play
            if (i == at) e.panic();
            e.process (&radio[i], &radio[i], &local[i], &l[i], &r[i], 64, c);
            if (i < at) for (size_t j = i; j < i + 64; ++j) sounded = sounded || std::abs (l[j]) > 1.0e-3f || std::abs (r[j]) > 1.0e-3f;
        }
        for (size_t i = at + (size_t) std::lround (0.025 * fs); i < n; ++i) silent = silent && std::fpclassify (l[i]) == FP_ZERO && std::fpclassify (r[i]) == FP_ZERO;
        const bool stopped = e.looper().state() == loop::State::stopped && e.looper().capturedFrames() > 0;
        quiet += silent; kept += stopped; played += sounded;
        if (! silent || ! stopped || ! sounded) which += " " + d.name;
    }
    check (quiet == kNumDemoPatches && kept == kNumDemoPatches && played == kNumDemoPatches, "RT-12 the " + std::to_string (kNumDemoPatches) + " demo patches, ROOM and KORUPT on, LOOP playing: sound before; from 25 ms after PANIC, exact silence at the master and every audio output for 1 s; LOOP stopped, its loop kept ("
                                                       + std::to_string (quiet) + ", " + std::to_string (kept) + ", " + std::to_string (played) + " of " + std::to_string (kNumDemoPatches) + which + ")");
}

// ---- RT-14: two instances in one process, different patches and loops, rendered interleaved block by block: each
// instance's output exactly that instance alone.
static void twoInstances()
{
    std::printf ("RT-14 two instances\n");
    const double fs = 48000.0;
    const size_t n = (size_t) (4.0 * fs);
    Buf radio (n), local (n);
    TestSource a, b;
    a.prepare (fs * 0.73); b.prepare (fs);
    for (size_t i = 0; i < n; ++i) { radio[i] = a.next(); local[i] = 0.5f * b.next(); }
    struct Inst { Engine e; Controls c; Buf l, r; size_t every = 0; };
    auto make = [&] (int dp, size_t every, bool on) {
        auto x = std::make_unique<Inst>();
        const auto d = loadDemoPatch (fixtures(), dp);
        x->e.prepare (fs);
        for (int i = 0; i < kNumParams; ++i) x->c.p[i] = paramDefaults[i];
        apply (asPlayed (d.legacy, 0, on ? 1 : 0), x->c); x->c.mx = d.mx;
        x->c.korupt = on ? 1 : 0;
        x->l.assign (n, 0.0f); x->r.assign (n, 0.0f); x->every = every;
        return x;
    };
    auto step = [&] (Inst& x, size_t i) { if (i > 0 && i % x.every == 0) ++x.c.la[kLoopCapture]; x.e.process (&radio[i], &radio[i], &local[i], &x.l[i], &x.r[i], 64, x.c); };
    auto one = make (1, 48000, false), two = make (9, 72000, true);
    for (size_t i = 0; i < n; i += 64) step (*one, i);
    for (size_t i = 0; i < n; i += 64) step (*two, i);
    auto p = make (1, 48000, false), q = make (9, 72000, true);
    for (size_t i = 0; i < n; i += 64) { step (*p, i); step (*q, i); }
    check (p->l == one->l && p->r == one->r && q->l == two->l && q->r == two->r && sounds (one->l) && sounds (two->l) && one->l != two->l,
           "RT-14 DP-1 (LOOP every 1 s) and DP-9 (KORUPT and ROOM on, LOOP every 1.5 s), interleaved in one process: each exactly as alone");
}

// ---- The mixer (MX, section 5). Channel 2 hears a cable; channel 1 is muted, so the mix is channel 2 alone, exactly (a
// muted channel adds an exact zero). Controls given at the first block are where the engine starts (no glide).
struct MixRender { std::array<Buf, 2> in, mix; float meter[kNumChannels] = {}; };
static MixRender mixRender (int source, const std::array<float, kNumMixerParams>& mx, size_t n, const Buf& radioL, const Buf& radioR, const Buf& local)
{
    Engine e;
    e.prepare (48000.0);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.mx = mx;
    Graph g = noControl();
    if (source >= 0) g.connect (source, kMixerIn2);
    apply (migrate ({ .cables = g }), c);
    MixRender r;
    for (auto* b : { &r.in, &r.mix }) for (auto& x : *b) x.assign (n, 0.0f);
    size_t k = 0;
    e.eachSample = [&] (const Engine& en) { for (int sd = 0; sd < 2; ++sd) { r.in[(size_t) sd][k] = en.heard (kMixerIn2, sd); r.mix[(size_t) sd][k] = en.output (kMixerMixOut, sd); } ++k; };
    Buf l (n), rr (n);
    for (size_t i = 0; i < n; i += 64) e.process (&radioL[i], &radioR[i], &local[i], &l[i], &rr[i], (int) std::min<size_t> (64, n - i), c);
    for (int ch = 0; ch < kNumChannels; ++ch) r.meter[ch] = e.meterChannel[(size_t) ch].load();
    if (alignedChannels (c.plan)[1]) for (auto& b : r.in) { b.insert (b.begin(), (size_t) e.latency(), 0.0f); b.resize (n); }      // RD9: channel 2 heard `late` later
    return r;
}
static void mixer()
{
    std::printf ("The mixer (MX, section 5)\n");
    const size_t n = 9600;
    Buf radioL (n), radioR (n), local (n), zero (n, 0.0f);
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / 48000.0;
        radioL[i] = (float) (0.5 * std::sin (2.0 * 3.141592653589793 * 1000.0 * t)); radioR[i] = (float) (0.3 * std::sin (2.0 * 3.141592653589793 * 700.0 * t));
        local[i] = (float) (0.4 * std::sin (2.0 * 3.141592653589793 * 330.0 * t));
    }
    // MX-01: at the defaults a channel passes its input bit for bit; an empty channel adds nothing (RT-01 the rest)
    {
        bool exact = true, heard = false;
        for (const int ch : { 0, 1, 2, 3 })
        {
            Engine e;
            e.prepare (48000.0);
            Controls c;
            for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
            Graph g = noControl();
            g.connect (kRadioAudioOut, kMixerIn1 + ch);
            apply (migrate ({ .cables = g }), c);
            if (ch > 0) c.mx[kMixMute1] = 1.0f;      // channel 1, the voice, muted: it adds an exact zero
            std::array<Buf, 2> x { Buf (n), Buf (n) }, y { Buf (n), Buf (n) };
            size_t k = 0;
            e.eachSample = [&] (const Engine& en) { for (int sd = 0; sd < 2; ++sd) { x[(size_t) sd][k] = en.heard (kMixerIn1 + ch, sd); y[(size_t) sd][k] = en.output (kMixerMixOut, sd); } ++k; };
            Buf l (n), r (n);
            for (size_t i = 0; i < n; i += 64) e.process (&radioL[i], &radioR[i], &zero[i], &l[i], &r[i], 64, c);
            const size_t d = alignedChannels (c.plan)[(size_t) ch] ? (size_t) e.latency() : 0;      // RD9: the radio never passed through Rings
            exact = exact && d > 0;
            for (int sd = 0; sd < 2; ++sd)
                for (size_t i = 0; i < n; ++i)
                {
                    exact = exact && y[(size_t) sd][i] == (i >= d ? x[(size_t) sd][i - d] : 0.0f);
                    heard = heard || std::abs (x[(size_t) sd][i]) > 0.1f;
                }
        }
        check (exact && heard, "MX-01 each channel at LEVEL 0.75 and PAN 0.5 passes its input bit for bit (the others muted or empty), `late` samples later: RD9 aligns it");
    }
    // MX-02: LEVEL's and PAN's laws, stereo (the radio) and mono (LOCAL), at 0, 0.25, 0.5, 0.75 and 1, within 0.01 dB; a
    // gain of 0 gives exact zeros
    {
        double worst = 0;
        int wrongZero = 0, measured = 0;
        for (const int source : { (int) kRadioAudioOut, (int) kLocalAudioOut })
            for (const float x : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
                for (const float p : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
                {
                    auto mx = mixerDefaults();
                    mx[kMixMute1] = 1.0f; mx[kMixLevel2] = x; mx[kMixPan2] = p;
                    const auto r = mixRender (source, mx, 4800, radioL, radioR, local);
                    const double g = (x / 0.75) * (x / 0.75), want[2] = { g * std::min (1.0, 2.0 * (1.0 - p)), g * std::min (1.0, 2.0 * p) };
                    for (int sd = 0; sd < 2; ++sd)
                        for (size_t i = 64; i < 4800; ++i)
                        {
                            const float in = r.in[(size_t) sd][i], out = r.mix[(size_t) sd][i];
                            if (want[sd] == 0.0) { wrongZero += out != 0.0f; continue; }
                            if (std::abs (in) < 1.0e-3f) continue;
                            worst = std::max (worst, std::abs (20.0 * std::log10 (std::abs ((double) out / in)) - 20.0 * std::log10 (want[sd])));
                            ++measured;
                        }
                }
        check (worst <= 0.01 && wrongZero == 0 && measured > 0, "MX-02 LEVEL (x / 0.75)^2 and PAN's balance, stereo and mono, 0 to 1: worst " + std::to_string (worst).substr (0, 7)
                                                                + " dB from section 5 (" + std::to_string (measured) + " samples), " + std::to_string (wrongZero) + " not exactly 0 where the gain is");
    }
    // MX-04: a known peak reads within 0.1 dB (0.5 from the radio's 1 kHz, every 48th sample at 48 kHz; at LEVEL 1, x 16/9),
    // and PANIC clears the meters at once
    {
        bool known = true;
        for (const float x : { 0.75f, 1.0f })
        {
            auto mx = mixerDefaults();
            mx[kMixMute1] = 1.0f; mx[kMixLevel2] = x;
            const auto r = mixRender (kRadioAudioOut, mx, 4800, radioL, radioL, local);
            const double want = 0.5 * (x / 0.75) * (x / 0.75);
            known = known && std::abs (20.0 * std::log10 (r.meter[1] / want)) <= 0.1 && r.meter[0] == 0.0f && r.meter[2] == 0.0f;
        }
        Engine e;
        e.prepare (48000.0);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        Graph g = noControl();
        g.connect (kRadioAudioOut, kMixerIn2);
        apply (migrate ({ .cables = g }), c);
        Buf l (n), r (n);
        for (size_t i = 0; i < 4800; i += 64) e.process (&radioL[i], &radioL[i], &local[i], &l[i], &r[i], 64, c);
        const bool before = e.meterChannel[1].load() > 0.4f;
        e.panic();
        bool cleared = true;
        for (auto& m : e.meterChannel) cleared = cleared && m.load() == 0.0f;
        check (known && before && cleared, "MX-04 a known peak reads within 0.1 dB at LEVEL 0.75 and 1; PANIC clears every meter at once");
    }
}
// ---- MX-03 (A16): MUTE, LEVEL (0 to 1 and back) and PAN (0 to 1 and back) on each channel, moved at once, measured at
// the mix as RT-08a measures a switch: the largest step in the window (MUTE 15 ms, LEVEL and PAN 75 ms) at most 1.1 x the
// larger of the before and after renders', with the instant switch as the negative control. Channel 1 hears RADIO by a
// cable, the others LOCAL, so every channel is a sine of 100 Hz and up. A second change (A29) moves it back, at its sample.
static void mixing (const Rt08Set& s)
{
    const double fs = s.fs;
    const size_t h = handover (s), h2 = secondChange (s, h), n = std::max (h, h2) + (size_t) (0.5 * fs);
    Buf radio (n), local (n);
    for (size_t i = 0; i < n; ++i) { radio[i] = s.radio ((double) i / fs); local[i] = s.local ((double) i / fs); }
    Graph g = noControl();
    g.connect (kRadioAudioOut, kMixerIn1);
    for (int in = kMixerIn2; in <= kMixerIn4; ++in) g.connect (kLocalAudioOut, in);
    const RoutingPlan plan = RoutingPlan::fromGraph (migrate ({ .cables = g }).graph);      // as before Stage 2: by migration (A51, section 16.2)
    // the mix with `p` at `a` before h, at `b` from h (and at `a` again from h2 with a second change)
    auto render = [&] (int p, float a, float b) {
        Engine e;
        e.prepare (fs);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        c.plan = plan;
        std::array<Buf, 2> mix { Buf (n), Buf (n) };
        size_t k = 0;
        e.eachSample = [&] (const Engine& en) { for (int sd = 0; sd < 2; ++sd) mix[(size_t) sd][k] = en.output (kMixerMixOut, sd); ++k; };
        Buf l (s.block), r (s.block);
        for (size_t i = 0; i < n;)
        {
            size_t end = std::min (n, (i / s.block + 1) * s.block);
            if (h2 > 0 && i < h2) end = std::min (end, h2);
            c.mx[(size_t) p] = i < h ? a : (h2 > 0 && i >= h2) ? a : b;
            e.process (&radio[i], &radio[i], &local[i], l.data(), r.data(), (int) (end - i), c);
            i = end;
        }
        return mix;
    };
    int cases = 0, fails = 0, vacuous = 0;
    float worst = 0;
    std::string where;
    for (int ch = 0; ch < kNumChannels; ++ch)
        for (const int kind : { 0, 1, 2 })      // MUTE, LEVEL, PAN
            for (const bool back : { false, true })
            {
                const int p = (kind == 0 ? kMixMute1 : kind == 1 ? kMixLevel1 : kMixPan1) + ch;
                const float a = back ? 1.0f : 0.0f, b = back ? 0.0f : 1.0f;
                const size_t w = (size_t) std::lround ((kind == 0 ? 0.015 : 0.075) * fs) + (h2 > 0 ? h2 - h : 0);
                const auto x = render (p, a, b), before = render (p, a, a), after = render (p, b, b);
                for (int sd = 0; sd < 2; ++sd)
                {
                    const float ref = std::max (maxStep (before[(size_t) sd], h, w), maxStep (after[(size_t) sd], h, w)), step = maxStep (x[(size_t) sd], h, w);
                    if (ref <= 0.0f) continue;      // silent on this side either way (PAN at an end, LEVEL 0 to 0)
                    ++cases;
                    if (splicedStep (before[(size_t) sd], after[(size_t) sd], h, w) <= 1.1f * ref) ++vacuous;
                    const float ratio = step / ref;
                    if (ratio > worst) { worst = ratio; where = std::string (mixerParamNames[p]) + (back ? " back" : "") + (sd == 0 ? " (L)" : " (R)"); }
                    fails += ratio > 1.1f;
                }
            }
    check (fails == 0 && cases > 0, "MX-03 " + s.name + ": MUTE, LEVEL and PAN moved at once on each channel, " + std::to_string (cases) + " measures, " + std::to_string (fails)
                                    + " above 1.1 x (worst " + std::to_string (worst).substr (0, 5) + " x, " + where + "); " + std::to_string (vacuous) + " vacuous by the negative control");
}

// ---- RT-16 (section 8): gain staging, measured, not changed. Each audio output at its jack, cabled into channel 2 so that
// its module runs (A9), with the radio fixture (1.6 x the test source at 0.73 fs, as RT-07 and RT-08), LOCAL (the test
// source) into the resonator in the radio's place, and silence; at the defaults, and with every knob of that output's
// module at 1 (the voice's, KORUPT's, LOOP's, ROOM's; the mixer's four LEVELs for the mixer) and channel 2's LEVEL at 1.
// LOOP captures at 0.25 s and plays from 1 s. RMS, peak and DC over 1 to 4 s, 48 kHz. A report, not a check.
static void gainReport (const std::string& file)
{
    const double fs = 48000.0;
    const size_t n = (size_t) (4.0 * fs), from = (size_t) fs;
    Buf radio (n), local (n), zero (n, 0.0f);
    TestSource a, b;
    a.prepare (fs * 0.73); b.prepare (fs);
    for (size_t i = 0; i < n; ++i) { radio[i] = 1.6f * a.next(); local[i] = b.next(); }
    auto db = [] (double x) { char s[16]; std::snprintf (s, sizeof (s), "%.1f", x > 1.0e-9 ? 20.0 * std::log10 (x) : -180.0); return std::string (s); };
    auto num = [] (double x) { char s[16]; std::snprintf (s, sizeof (s), "%+.4f", x); return std::string (s); };
    std::string out = "| output | source | settings | RMS dBFS L / R | peak dBFS L / R | DC L / R |\n|---|---|---|---|---|---|\n";
    for (int p = 0; p < kFirstInput; ++p)
    {
        if (ports[p].type != PortType::Audio) continue;
        const int node = ports[p].node;
        for (int src = 0; src < 3; ++src)
            for (int loud = 0; loud < 2; ++loud)
            {
                Graph g = legacyDefault();      // by migration below (A51)
                if (src == 1) { g.disconnect (kRadioAudioOut, kResAudioIn); g.connect (kLocalAudioOut, kResAudioIn); }
                if (node != kNodeMixer && node != kNodeVoice) g.connect (p, kMixerIn2);
                Engine e;
                e.prepare (fs);
                Controls c;
                for (int i = 0; i < kNumParams; ++i) c.p[i] = loud && (node == kNodeVoice || node == kNodeRings) ? 1.0f : paramDefaults[i];
                if (loud && node == kNodeKorupt) for (auto& k : c.kp) k = 1.0f;
                if (loud && node == kNodeLoop) for (auto& k : c.lp) k = 1.0f;
                if (loud && (node == kNodeFilter || node == kNodeDelay || node == kNodeReverb)) for (auto& k : c.sp) k = 1.0f;
                if (loud) { c.mx[kMixLevel2] = 1.0f; if (node == kNodeMixer) for (int ch = 0; ch < kNumChannels; ++ch) c.mx[(size_t) (kMixLevel1 + ch)] = 1.0f; }
                apply (migrate ({ .cables = g }), c);
                double sum[2] = {}, sq[2] = {};
                float peak[2] = {};
                size_t s = 0;
                bool finite = true;
                e.eachSample = [&] (const Engine& en) {
                    if (s >= from)
                        for (int sd = 0; sd < 2; ++sd)
                        {
                            const float x = en.output (p, sd);
                            finite = finite && std::isfinite (x);
                            sum[sd] += x; sq[sd] += (double) x * x; peak[sd] = std::max (peak[sd], std::abs (x));
                        }
                    ++s;
                };
                Buf l (n), r (n);
                const Buf& in = src == 0 ? radio : zero;
                for (size_t i = 0; i < n; i += 64)
                {
                    if (node == kNodeLoop && (i == (size_t) (0.25 * fs) / 64 * 64 || i == from / 64 * 64)) ++c.la[kLoopCapture];
                    e.process (&in[i], &in[i], src == 1 ? &local[i] : &zero[i], &l[i], &r[i], 64, c);
                }
                const double m = (double) (n - from);
                out += std::string ("| `") + ports[p].id + "` | " + (src == 0 ? "radio fixture" : src == 1 ? "LOCAL" : "silence") + " | " + (loud ? "knobs at 1" : "defaults") + " | "
                     + (finite ? db (std::sqrt (sq[0] / m)) + " / " + db (std::sqrt (sq[1] / m)) + " | " + db (peak[0]) + " / " + db (peak[1]) + " | " + num (sum[0] / m) + " / " + num (sum[1] / m)
                               : std::string ("non-finite | | ")) + " |\n";
            }
    }
    std::FILE* f = std::fopen (file.c_str(), "w");
    if (f == nullptr) { std::printf ("cannot write %s\n", file.c_str()); return; }
    std::fputs (out.c_str(), f);
    std::fclose (f);
    std::printf ("RT-16 the gain report written to %s\n", file.c_str());
}

// ---- RT-13's "no allocation (the existing counter)": malloc_logger, as RingsTests.cpp's RP-07 and LoopIntegrationTests.cpp's
// LQ-04 use it, on a thread that has never run the engine. The demo patches in turn (their plans, mixers and IN VOICE,
// as the shells hand them over), every module running, the models switched, the mixer moved, LOOP capturing and playing,
// PANIC. "No lock" is by construction: the engine's headers take none, and the plan comes through Mailbox's atomics.
using MallocLogger = void (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
extern "C" MallocLogger* malloc_logger;
static std::atomic<int> allocs { 0 };
static pthread_t watched;
static void countAllocs (uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) { if ((type & 2) != 0 && pthread_equal (pthread_self(), watched)) ++allocs; }

static void routedAllocation()
{
    std::printf ("RT-13 no allocation through the demo patches\n");
    std::vector<DemoPatch> dps;
    std::vector<PatchState> states;
    for (int n = 1; n <= kNumDemoPatches; ++n) { dps.push_back (loadDemoPatch (fixtures(), n)); states.push_back (asPlayed (dps.back().legacy, Controls::kPlayedDissolve, 1)); }
    constexpr int blocks = 3000, m = 64;
    int total = 0, played = 0;
    float loudest = 0.0f;
    std::string each;
    for (const double fs : kRates)
    {
        auto e = std::make_unique<Engine>();
        e->prepare (fs);
        Buf radio ((size_t) (blocks * m)), l (m), r (m);
        TestSource a;
        a.prepare (fs * 0.73);
        for (auto& x : radio) x = 1.6f * a.next();
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        c.korupt = 1;
        for (auto& v : c.lp) v = 1.0f;
        int during = -1;
        std::thread t ([&] {
            watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
            for (int b = 0; b < blocks; ++b)
            {
                const auto k = (size_t) ((b / 150) % kNumDemoPatches);
                apply (states[k], c); c.mx = dps[k].mx;      // DISSOLVE half and half, ROOM on (A51: by migration)
                c.mx[(size_t) (b % kNumMixerParams)] = (float) (b % 17) / 16.0f;
                c.model = (b / 40) % 3;
                if (b % 150 == 2 || b % 150 == 80) ++c.la[kLoopCapture];      // captured, then played
                if (b % 500 == 499) e->panic();
                const float* x = radio.data() + (size_t) b * m;
                e->process (x, x, x, l.data(), r.data(), m, c);
                played += e->looper().state() == loop::State::playing;
                for (int i = 0; i < m; ++i) loudest = std::max (loudest, std::abs (l[(size_t) i]));
            }
            malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        total += during;
        each += (each.empty() ? "" : ", ") + std::to_string (during);
    }
    {
        int during = -1;
        std::thread t ([&] { watched = pthread_self(); allocs = 0; malloc_logger = countAllocs; { void* volatile q = std::malloc (64); std::free (q); } malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (during == 1, "RT-13 control: the counter sees an allocation on a fresh thread");
    }
    check (total == 0 && played > 0 && loudest > 0.01f, "RT-13 no allocation in process() or panic(), on a thread that never ran the engine: the " + std::to_string (kNumDemoPatches) + " demo patches in turn, every module running, "
                       "the models switched, the mixer moved, LOOP capturing and playing (" + std::to_string (played) + " blocks), PANIC; 3000 blocks of 64 at 44.1, 48 and 96 kHz ("
                       + each + "; the output's peak " + std::to_string (loudest) + ")");
}

// ---- A42 (docs/p2/ROUTING.md, section 12): the owner's audition of 4c68d34. Each case renders one sample at a time and
// reads the outputs and the inputs' probe after each. The radio stereo (left != right), LOCAL the test source at 0.73 fs.
struct Rig
{
    Graph g = noControl();
    Buf radioL, radioR, local;
    Buf micL, micR;                                              // MIC's stream (A18), handed in when not empty (its control is the test's)
    std::function<void (Controls&)> set;                         // once, before the first sample
    std::function<void (size_t, Controls&, Engine&)> at;         // before each sample
    bool presses = false;                                        // LOOP: CAPTURE at 1/12 of the render, again at 1/2 (then it plays)
    std::vector<int> outs, ins, nodes;                           // nodes: whether each ran, every sample (Stage 2, A51)
    bool legacy = false;                                         // a test older than Stage 2 (A42, A45, A48): `g` and `was` as an older build read them,
    Legacy was;                                                  // played by migration (A51, section 16.2); `was.cables` unused, the cables are `g`
    PatchState meant (const Graph& cables) const { Legacy L = was; L.cables = cables; return migrate (L); }
};
struct Took { Buf l, r; std::vector<Buf> o, in; std::vector<std::vector<char>> ran; bool koruptRan = false; int late = 0; };
static Took take (const Rig& s, double fs = 48000.0)
{
    const size_t n = s.radioL.size();
    Engine e;
    e.prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    if (s.legacy) apply (s.meant (s.g), c); else c.plan = RoutingPlan::fromGraph (s.g);
    if (s.set) s.set (c);
    Took t;
    t.l.resize (n); t.r.resize (n); t.o.assign (2 * s.outs.size(), Buf (n)); t.in.assign (2 * s.ins.size(), Buf (n));
    t.ran.assign (s.nodes.size(), std::vector<char> (n, 0));
    const bool mic = ! s.micL.empty();
    for (size_t i = 0; i < n; ++i)
    {
        if (s.presses && (i == n / 12 || i == n / 2)) ++c.la[kLoopCapture];
        if (s.at) s.at (i, c, e);
        e.process (&s.radioL[i], &s.radioR[i], &s.local[i], mic ? &s.micL[i] : nullptr, mic ? &s.micR[i] : nullptr, &t.l[i], &t.r[i], 1, c);
        t.koruptRan = t.koruptRan || e.koruptRunning();
        for (size_t k = 0; k < s.outs.size(); ++k) { t.o[2 * k][i] = e.output (s.outs[k], 0); t.o[2 * k + 1][i] = e.output (s.outs[k], 1); }
        for (size_t k = 0; k < s.ins.size(); ++k) { t.in[2 * k][i] = e.heard (s.ins[k], 0); t.in[2 * k + 1][i] = e.heard (s.ins[k], 1); }
        for (size_t k = 0; k < s.nodes.size(); ++k) t.ran[k][i] = e.running (s.nodes[k]) ? 1 : 0;
    }
    t.late = e.latency();
    return t;
}
static Graph withCables (Graph g, std::initializer_list<Cable> list) { for (const auto& k : list) g.connect (k.from, k.to); return g; }
struct Signals { size_t n = 0; Buf rl, rr, loc, zero, rlCut, rrCut, ml, mr; };
static Signals signals3 (size_t n)
{
    Signals s;
    s.n = n; s.rl.resize (n); s.rr.resize (n); s.loc.resize (n); s.zero.assign (n, 0.0f); s.rlCut.resize (n); s.rrCut.resize (n); s.ml.resize (n); s.mr.resize (n);
    TestSource a, b;
    a.prepare (48000.0); b.prepare (48000.0 * 0.73);
    for (size_t i = 0; i < n; ++i)
    {
        const float x = a.next();
        s.rl[i] = x; s.rr[i] = 0.7f * x + 0.3f * std::sin (0.01f * (float) i); s.loc[i] = 0.4f * b.next();
        s.rlCut[i] = i < n / 2 ? s.rl[i] : 0.0f; s.rrCut[i] = i < n / 2 ? s.rr[i] : 0.0f;
        s.ml[i] = 0.3f * std::sin (0.05f * (float) i); s.mr[i] = -0.2f * std::sin (0.031f * (float) i);      // MIC's stream, as RT-20's
    }
    return s;
}
static bool zeros (const Buf& x, size_t from = 0) { for (size_t i = from; i < x.size(); ++i) if (std::fpclassify (x[i]) != FP_ZERO) return false; return true; }
static size_t differ (const Buf& a, const Buf& b, size_t from = 0) { size_t k = 0; for (size_t i = from; i < a.size(); ++i) k += a[i] != b[i]; return k; }
static Buf tail (const Buf& x, size_t from) { return Buf (x.begin() + (std::ptrdiff_t) from, x.end()); }
/** A switch at `at`: the largest step and 10 ms RMS in the 40 ms after it, against the larger of the 100 ms before it and
    the 100 ms from 60 ms after it (RT-08's bounds: 1.1 x, +0.5 dB) */
static bool switchClean (const Buf& y, size_t at, double fs, std::string& why)
{
    const size_t w = (size_t) (0.1 * fs), d = (size_t) (0.04 * fs), a = at + (size_t) (0.06 * fs);
    const float step = maxStep (y, at, d), steady = std::max (maxStep (y, at - w, w), maxStep (y, a, w));
    const float env = maxEnvelope (y, at, d, fs), envSteady = std::max (maxEnvelope (y, at - w, w, fs), maxEnvelope (y, a, w, fs));
    bool finite = true;
    for (const float x : y) finite = finite && std::isfinite (x);
    char b[160];
    std::snprintf (b, sizeof b, "step %.4f against %.4f (%.2f x), envelope %+.2f dB", step, steady, steady > 0 ? step / steady : 0.0, 20.0 * std::log10 ((env + 1e-12) / (envSteady + 1e-12)));
    why = b;
    return finite && step <= 1.1f * steady + 1.0e-7f && env <= envSteady * std::pow (10.0f, 0.5f / 20.0f) + 1.0e-7f;
}

static void koruptBypass()
{
    std::printf ("RT-18 KORUPT: its switch a bypass, IN VOICE its place in the voice, a cable never turning it on (A42, S1)\n");
    const auto sg = signals3 (48000);
    const size_t n = sg.n;
    for (const bool vintage : { false, true })
    {
        Rig s; s.legacy = true;
        s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.zero;
        s.g = withCables (noControl(), { { kRadioAudioOut, kKoruptAudioIn }, { kKoruptMixedOut, kMixerIn2 } });
        s.set = [vintage] (Controls& c) { c.korupt = 0; c.koruptOriginal = vintage; c.mx[kMixMute1] = 1.0f; };
        s.outs = { kRadioAudioOut, kKoruptMixedOut, kKoruptSquareOut, kKoruptOscillatorOut, kKoruptSubharmonicOut, kKoruptLockOut, kKoruptTrackingOut, kKoruptGlitchOut };
        const auto t = take (s);
        bool silent = true;
        for (size_t k = 4; k < t.o.size(); ++k) silent = silent && zeros (t.o[k]);
        const std::string v = std::string (", VINTAGE ") + (vintage ? "on" : "off");
        check (same (t.o[2], t.o[0]) && same (t.o[3], t.o[1]) && ! same (t.o[0], t.o[1]) && sounds (t.o[2]),
               "RT-18a KORUPT off, the radio (left != right) cabled into it: MIXED is its input on both sides, sample for sample" + v
               + " (" + std::to_string (differ (t.o[2], t.o[0])) + " and " + std::to_string (differ (t.o[3], t.o[1])) + " samples differ)");
        check (silent && ! t.koruptRan, "RT-18a  and SQUARE, OSC, SUB, LOCK, TRACKING and GLITCH exact zeros, KORUPT's DSP never running" + v);
    }
    {      // the owner's first case: LOOP OUT into KORUPT IN, KORUPT off and in the voice (LOOP out of it)
        Rig s; s.legacy = true;
        s.radioL = sg.rlCut; s.radioR = sg.rrCut; s.local = sg.zero; s.presses = true;
        s.g = withCables (noControl(), { { kLoopAudioOut, kKoruptAudioIn } });
        s.was.loopVoice = 0;
        s.set = [] (Controls& c) { c.korupt = 0; };
        s.outs = { kLoopAudioOut }; s.ins = { kRingsAudioIn };
        const auto t = take (s);
        check (sounds (tail (t.o[0], n / 2)) && same (t.in[0], t.o[0]) && same (t.in[1], t.o[1]),
               "RT-18b the owner's first case: LOOP OUT into KORUPT IN, KORUPT off and in the voice: the resonator's input is LOOP's output, sample for sample ("
               + std::to_string (differ (t.in[0], t.o[0])) + " samples differ)");
    }
    {      // the owner's second case: MIXED into IN 1, KORUPT off
        Rig s; s.legacy = true;
        s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.zero;
        s.g = withCables (noControl(), { { kKoruptMixedOut, kMixerIn1 } });
        s.set = [] (Controls& c) { c.korupt = 0; };
        s.outs = { kKoruptMixedOut }; s.ins = { kKoruptAudioIn, kMixerIn1 };
        const auto t = take (s);
        check (sounds (t.o[0]) && same (t.o[0], t.in[0]) && same (t.o[1], t.in[1]) && same (t.in[2], t.o[0]) && same (t.in[3], t.o[1]) && ! t.koruptRan,
               "RT-18c the owner's second case: MIXED into IN 1, KORUPT off: channel 1 hears KORUPT's input, unprocessed (" + std::to_string (differ (t.o[0], t.in[0])) + " samples differ)");
    }
    // RT-18e (IN VOICE): withdrawn (A51, section 16.2)
    {      // switched on and off, in the voice and by cable
        const double fs = 48000.0;
        const size_t m = (size_t) (1.2 * fs), on = (size_t) (0.4 * fs), off = (size_t) (0.8 * fs);
        Buf sine1k (m);
        for (size_t i = 0; i < m; ++i) sine1k[i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 1000.0 * (double) i / fs);
        for (const bool byCable : { false, true })
        {
            Rig s; s.legacy = true;
            s.radioL = sine1k; s.radioR = sine1k; s.local = Buf (m, 0.0f);
            if (byCable) s.g = withCables (noControl(), { { kRadioAudioOut, kKoruptAudioIn }, { kKoruptMixedOut, kMixerIn2 } });
            if (byCable) s.was.koruptVoice = 0;
            s.set = [byCable] (Controls& c) { c.korupt = 0; if (byCable) c.mx[kMixMute1] = 1.0f; };
            s.at = [=] (size_t i, Controls& c, Engine&) { if (i == on) c.korupt = 1; if (i == off) c.korupt = 0; };
            const auto t = take (s);
            std::string a, b;
            const bool ok = switchClean (t.l, on, fs, a) && switchClean (t.l, off, fs, b);
            check (ok, std::string ("RT-18f KORUPT switched on and off ") + (byCable ? "by cable (out of the voice)" : "in the voice") + ", 1 kHz at 0.5: RT-08's bounds (on: " + a + "; off: " + b + ")");
        }
    }
    {      // PANIC in a bypass patch
        const double fs = 48000.0;
        const size_t at = (size_t) (0.5 * fs), m = at + (size_t) (0.5 * fs), quiet = at + (size_t) std::lround (0.025 * fs);
        Rig s; s.legacy = true;
        s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.zero;
        s.radioL.resize (m); s.radioR.resize (m); s.local.resize (m, 0.0f);
        for (size_t i = at; i < m; ++i) s.radioL[i] = s.radioR[i] = 0.0f;
        s.g = withCables (noControl(), { { kRadioAudioOut, kKoruptAudioIn }, { kKoruptMixedOut, kMixerIn2 } });
        s.set = [] (Controls& c) { c.korupt = 0; };
        s.at = [=] (size_t i, Controls&, Engine& e) { if (i == at) e.panic(); };
        std::vector<int> audio;
        for (int p = 0; p < kFirstCvOut; ++p) audio.push_back (p);
        s.outs = audio;
        const auto t = take (s);
        bool silent = zeros (t.l, quiet) && zeros (t.r, quiet);
        for (const auto& o : t.o) silent = silent && zeros (o, quiet);
        check (sounds (Buf (t.l.begin(), t.l.begin() + (std::ptrdiff_t) at)) && silent, "RT-18g PANIC in a bypass patch (the radio through KORUPT, off, into channel 2): sound before; exact silence at the master and every audio output from 25 ms after it");
    }
}

static void resonatorAlone()
{
    std::printf ("RT-19 the resonator alone, and the names of the voice and the resonator (A42, S2)\n");
    const auto sg = signals3 (36000);
    Rig base; base.legacy = true;
    base.radioL = sg.rl; base.radioR = sg.rr; base.local = sg.loc;
    base.g = withCables (noControl(), { { kLocalAudioOut, kRingsAudioIn }, { kRingsAudioOut, kMixerIn2 } });
    base.outs = { kRingsOddOut, kRingsEvenOut, kRingsAudioOut }; base.ins = { kRingsAudioIn };
    const auto r0 = take (base);
    check (same (r0.in[0], sg.loc) && same (r0.in[1], sg.loc) && sounds (r0.o[4]), "RT-19a RESONATOR IN from LOCAL: it hears LOCAL exactly, and sounds");
    struct V { const char* name; std::function<void (Controls&)> f; bool presses; int dissolve = 0, space = 0; };      // DISSOLVE's place and ROOM: by migration (A51)
    const V vs[] = { { "KORUPT on", [] (Controls& c) { c.korupt = 1; }, false }, { "LOOP capturing in the voice", [] (Controls&) {}, true },
                     { "DISSOLVE instead", {}, false, 1 }, { "DISSOLVE before", {}, false, 2 }, { "DISSOLVE after", {}, false, 3 }, { "DISSOLVE half and half", {}, false, 4 },
                     { "ROOM on", {}, false, 0, 1 } };
    int ok = 0;
    std::string which;
    for (const auto& v : vs)
    {
        Rig x = base;
        x.set = v.f; x.presses = v.presses; x.was.dissolve = v.dissolve; x.was.space = v.space;
        const auto o = take (x);
        bool equal = true;
        for (size_t k = 0; k < o.o.size(); ++k) equal = equal && same (o.o[k], r0.o[k]);
        ok += equal;
        if (! equal) which += std::string (" ") + v.name;
    }
    check (ok == (int) std::size (vs), "RT-19a  ODD, EVEN and OUT the same samples with KORUPT on, LOOP capturing in the voice, DISSOLVE in each place, ROOM on (" + std::to_string (ok) + " of " + std::to_string (std::size (vs)) + which + ")");
    static const char* const at4c68d34[] = { "radio.audio_out", "local.audio_out", "room.audio_out", "resonator.audio_out", "loop.audio_out", "korupt.mixed_out", "korupt.square_out",
        "korupt.oscillator_out", "korupt.subharmonic_out", "dissolve.audio_out", "rings.odd_out", "rings.even_out", "rings.audio_out", "space.filter_out", "space.delay_out", "space.reverb_out",
        "mixer.mix_out", "radio.level_out", "radio.activity_out", "room.level_out", "room.activity_out", "room.brightness_out", "korupt.lock_out", "korupt.tracking_out", "korupt.glitch_out",
        "resonator.audio_in", "resonator.pitch_cv_in", "resonator.shape_cv_in", "resonator.damp_cv_in", "resonator.excite_cv_in", "resonator.drift_cv_in", "resonator.feedback_cv_in",
        "space.cutoff_cv_in", "space.resonance_cv_in", "space.time_cv_in", "space.repeats_cv_in", "space.age_cv_in", "space.delay_cv_in", "space.size_cv_in", "space.decay_cv_in",
        "space.reverb_cv_in", "loop.audio_in", "korupt.audio_in", "dissolve.audio_in", "rings.audio_in", "space.filter_in", "space.delay_in", "space.reverb_in", "mixer.in_1", "mixer.in_2",
        "mixer.in_3", "mixer.in_4" };
    static const char* const appended[] = { "master.audio_in" };      // since 4c68d34, at the end (A45: RT-19b's assertion changed, section 13.3)
    // Q9 (A50): "every ID kept and never renamed; indices are internal" (section 16.2): each ID once, wherever it now is
    auto kept = [] (const char* id) { int n = 0; for (int i = 0; i < kNumPorts; ++i) n += std::string (ports[i].id) == id; return n == 1; };
    bool ids = true;
    for (const char* id : at4c68d34) ids = ids && kept (id);
    for (const char* id : appended) ids = ids && kept (id);
    check (ids, "RT-19b every port ID of 4c68d34, and master.audio_in since, kept once and never renamed (Q9: indices are internal)");
    check (std::string (moduleNames[kModResonator]) == "VOICE" && std::string (moduleNames[kModRings]) == "RESONATOR"
               && std::string (ports[kResAudioIn].label) == "IN" && std::string (ports[kResAudioOut].label) == "OUT"
               && std::string (ports[kRingsAudioIn].label) == "IN" && std::string (ports[kRingsOddOut].label) == "ODD" && std::string (ports[kRingsEvenOut].label) == "EVEN" && std::string (ports[kRingsAudioOut].label) == "OUT",
           std::string ("RT-19b the patch field names VOICE IN, VOICE OUT, and RESONATOR's IN, ODD, EVEN and OUT (now ") + moduleNames[kModResonator] + ", " + moduleNames[kModRings] + ")");
}

// RT-20 (normals) and RT-21 (LOOP's IN VOICE): withdrawn (A51, section 16.2). Their requirements: RT-28, RT-33, RT-34, RT-40, RT-41, RT-08

static void mixerStaging()
{
    std::printf ("RT-22 the mixer's staging: the same source the same in each channel, the voice by normal and by cable (A42, S5)\n");
    const auto sg = signals3 (36000);
    auto rig = [&] (Graph g) { Rig s; s.legacy = true; s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc; s.g = g; return s; };
    Took first;
    int equal = 0;
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        Rig s = rig (withCables (noControl(), { { kLocalAudioOut, kMixerIn1 + ch } }));
        if (ch > 0) s.set = [] (Controls& c) { c.mx[kMixMute1] = 1.0f; };
        const auto t = take (s);
        if (ch == 0) first = t;
        equal += sounds (t.l) && same (t.l, first.l) && same (t.r, first.r);
    }
    check (equal == kNumChannels, "RT-22a LOCAL into each of the four inputs alone, at the same LEVEL, PAN and MUTE: the same samples (" + std::to_string (equal) + " of 4)");
    // RT-22b (\"by normal\"): withdrawn (A51, section 16.2)
    {
        const double fs = 48000.0;
        const size_t m = (size_t) (1.2 * fs), to = (size_t) (0.4 * fs), from = (size_t) (0.8 * fs);
        Buf sine1k (m);
        for (size_t i = 0; i < m; ++i) sine1k[i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 1000.0 * (double) i / fs);
        Rig s; s.legacy = true;
        s.radioL = sine1k; s.radioR = sine1k; s.local = Buf (m, 0.0f);
        const Graph cable = withCables (noControl(), { { kResAudioOut, kMixerIn1 } });
        s.at = [&] (size_t i, Controls& c, Engine&) { if (i == to) apply (s.meant (cable), c); if (i == from) apply (s.meant (noControl()), c); };
        const auto t = take (s);
        std::string a, b;
        const bool ok = switchClean (t.l, to, fs, a) && switchClean (t.l, from, fs, b);
        float dip = 1.0e9f;
        const float steady = maxEnvelope (t.l, to - (size_t) (0.1 * fs), (size_t) (0.1 * fs), fs);
        const size_t w = (size_t) (0.010 * fs);
        for (size_t i = to; i + w < to + (size_t) (0.04 * fs); i += 48) { double q = 0; for (size_t k = i; k < i + w; ++k) q += (double) t.l[k] * t.l[k]; dip = std::min (dip, (float) std::sqrt (q / (double) w)); }
        check (ok, "RT-22c the voice swapped from its normal to a cable into IN 1 and back, live: RT-08's bounds (" + a + "; " + b + "); RD10's dip, the smallest 10 ms RMS against the steady: "
               + decimals (20.0 * std::log10 ((dip + 1e-12) / (steady + 1e-12)), 1) + " dB (reported)");
    }
    {   // RT-22d, reported: each audio output alone into IN 1 (its cable replaces the voice there), with the radio fixture and LOCAL
        // at the defaults, against the voice by its normal. RT-22a and b show the four inputs and the normal at unity, so each
        // difference is the source's own level; where it is known why, it is said
        const auto rms = [] (const Took& t) { double q = 0; for (size_t i = 0; i < t.l.size(); ++i) q += (double) t.l[i] * t.l[i] + (double) t.r[i] * t.r[i]; return std::sqrt (q / (2.0 * (double) t.l.size() + 1e-12)); };
        const auto byNormal = take (rig (noControl()));      // the voice into IN 1, by migration (A51)
        const double voice = rms (byNormal);
        std::printf ("  report  RT-22d the voice by its normal into IN 1: %.1f dBFS RMS (the reference). Each output alone into IN 1, against it:\n", 20.0 * std::log10 (voice + 1e-12));
        for (int out = 0; out < kFirstInput; ++out)
        {
            if (ports[out].type != PortType::Audio || ports[out].module == kModMixer || out == kResAudioOut) continue;
            Rig s = rig (withCables (noControl(), { { out, kMixerIn1 } }));
            const bool korupt = ports[out].module == kModKorupt;
            if (korupt) { s.was.koruptVoice = 0; s.set = [] (Controls& c) { c.korupt = 1; }; }      // on, out of the voice, as the demo patches
            if (out == kLoopAudioOut) s.presses = true;                                     // LOOP captures, then plays
            const double level = rms (take (s));
            const char* why = korupt ? "KORUPT on, out of the voice: its patch outputs' trim, -18 dB (A31, provisional), and its processing"
                            : ports[out].module == kModRings ? "the resonator's own output x 0.5, its wet alone; the voice mixes the wet at MIX with the dry excitation, at its own gains (F17)"
                            : out == kLocalAudioOut ? "LOCAL at its own level (F17)"
                            : ports[out].module == kModRadio ? "the radio as received; the voice is the resonator's response to it, mixed with it"
                            : ports[out].module == kModRoom ? "MIC (room.*): no shell turns it on here"
                            : "the module at its defaults, on what its normal brings";
            if (level < 1.0e-7) std::printf ("  report  RT-22d   %-24s silent: %s\n", ports[out].id, why);
            else std::printf ("  report  RT-22d   %-24s %+6.1f dB: %s\n", ports[out].id, 20.0 * std::log10 (level / (voice + 1e-12)), why);
        }
    }
}

static void mixOut()
{
    std::printf ("RT-23 MIX OUT: the mixer's sum before the master (A42, S6)\n");
    const auto sg = signals3 (36000);
    for (const float level : { paramDefaults[kLevel], 0.62f })
    {
        Rig s; s.legacy = true;
        s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc;
        s.g = withCables (noControl(), { { kLocalAudioOut, kMixerIn2 } });
        s.set = [level] (Controls& c) { c.p[kLevel] = level; c.mx[kMixMute1] = 1.0f; };
        s.outs = { kMixerMixOut };
        const auto t = take (s);
        size_t aligned = 0, off = 0;
        for (size_t i = (size_t) t.late; i < sg.n; ++i) aligned += t.o[0][i] == sg.loc[i - (size_t) t.late] && t.o[1][i] == sg.loc[i - (size_t) t.late];
        const float g = 2.0f * level * level;
        for (size_t i = 4800; i < sg.n; ++i) off += std::abs (t.l[i] - Engine::kCeiling * std::tanh (g * t.o[0][i] / Engine::kCeiling)) > 1.0e-6f;
        check (aligned == sg.n - (size_t) t.late && off == 0, "RT-23a LOCAL into channel 2 alone, LEVEL " + decimals (level, 2) + ": MIX OUT is LOCAL `late` samples late, exactly; the master the ceiling of 2 LEVEL^2 MIX OUT ("
               + std::to_string (sg.n - (size_t) t.late - aligned) + " and " + std::to_string (off) + " samples differ)");
    }
    const Graph d = noControl();
    bool refused = true;
    for (int in = kMixerIn1; in <= kMixerIn4; ++in) refused = refused && d.check (kMixerMixOut, in) != ConnectError::None;      // the mixer's own (SelfConnection)
    const Graph toLoop = withCables (d, { { kMixerMixOut, kLoopAudioIn } }), toKorupt = withCables (d, { { kMixerMixOut, kKoruptAudioIn } });
    const auto loopPlan = RoutingPlan::fromGraph (migrate ({ .cables = toLoop }).graph);      // by migration (A51); into KORUPT, its place suspended: withdrawn (section 16.2, RT-36)
    (void) toKorupt;
    check (refused && toLoop.size() == 2 && loopPlan.late[0],
           std::string ("RT-23b MIX OUT refused into the mixer's own inputs; into LOOP's input accepted, read a sample late (")
               + (refused ? "refused" : "accepted") + ", " + std::to_string (toLoop.size()) + (loopPlan.late[0] ? " late)" : " not late)"));
    {
        const double fs = 48000.0;
        const size_t n = (size_t) (2.5 * fs), at = (size_t) (2.0 * fs), quiet = at + (size_t) std::lround (0.025 * fs);
        Rig s; s.legacy = true;
        s.radioL.assign (n, 0.0f); s.radioR.assign (n, 0.0f); s.local.assign (n, 0.0f);
        for (size_t i = 0; i < at; ++i) { s.radioL[i] = sg.rl[i % sg.n]; s.radioR[i] = sg.rr[i % sg.n]; }
        s.g = withCables (d, { { kMixerMixOut, kLoopAudioIn }, { kLoopAudioOut, kMixerIn2 } });
        s.presses = true;
        s.at = [=] (size_t i, Controls&, Engine& e) { if (i == at) e.panic(); };
        std::vector<int> audio;
        for (int p = 0; p < kFirstCvOut; ++p) audio.push_back (p);
        s.outs = audio;
        const auto t = take (s);
        bool silent = zeros (t.l, quiet) && zeros (t.r, quiet);
        for (const auto& o : t.o) silent = silent && zeros (o, quiet);
        check (sounds (t.l) && silent, "RT-23c PANIC with MIX OUT into LOOP and LOOP into channel 2, LOOP playing: exact silence at the master and every audio output from 25 ms after it");
    }
}

/** Reported, not judged (A42, development): LOOP OUT into KORUPT IN and KORUPT's MIXED back into LOOP IN, with the radio into
    LOOP IN as well. A cable straight from LOOP OUT to LOOP IN is refused; through KORUPT it is accepted, and bypassed (S1) it is
    now a unity wire, where on it is KORUPT's processing 18 dB down (A31). Each second's peak, LOOP capturing at 1 s and
    playing from 6 s. RT-07's held-out fixtures do not include this path. */
static void loopThroughBypass()
{
    std::printf ("A42 LOOP through KORUPT back into itself, bypassed and on (development, reported)\n");
    const double fs = 48000.0;
    const size_t n = (size_t) (12 * fs);
    const auto sg = signals3 (n);
    const Graph g = withCables (noControl(), { { kLoopAudioOut, kKoruptAudioIn }, { kKoruptMixedOut, kLoopAudioIn }, { kRadioAudioOut, kLoopAudioIn }, { kLoopAudioOut, kMixerIn2 } });
    Took first;
    for (const int on : { 0, 1 })
    {
        Rig s; s.legacy = true;
        s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc; s.g = g; s.presses = true; s.outs = { kLoopAudioOut };
        s.was.koruptVoice = 0;
        s.set = [on] (Controls& c) { c.korupt = on; c.mx[kMixMute1] = 1.0f; };
        const auto t = take (s);
        std::string loop, master;
        bool finite = true;
        for (size_t sec = 0; sec < 12; ++sec)
        {
            float pl = 0, pm = 0;
            for (size_t i = sec * (size_t) fs; i < (sec + 1) * (size_t) fs; ++i)
            {
                finite = finite && std::isfinite (t.o[0][i]) && std::isfinite (t.l[i]);
                pl = std::max ({ pl, std::abs (t.o[0][i]), std::abs (t.o[1][i]) });
                pm = std::max ({ pm, std::abs (t.l[i]), std::abs (t.r[i]) });
            }
            loop += (sec ? " " : "") + decimals (pl, 3);
            master += (sec ? " " : "") + decimals (pm, 3);
        }
        std::printf ("  report  KORUPT %s: %s; LOOP's output, each second's peak: %s; the master's: %s\n", on ? "on (processed, -18 dB)" : "bypassed (a unity wire)",
                     finite ? "finite" : "NOT FINITE", loop.c_str(), master.c_str());
        if (on == 0) first = t;
        else std::printf ("  report  bypassed and on, LOOP's output and the master: %s (LOOP's output is silent while it captures, and LOOP does not hear its input while it plays)\n",
                          same (t.o[0], first.o[0]) && same (t.o[1], first.o[1]) && same (t.l, first.l) && same (t.r, first.r) ? "the same samples" : "different samples");
    }
}

// ---- RT-24 (docs/p2/ROUTING.md, section 13, A45): MASTER IN, normalled to MIX OUT. Looked up by its ID, so that these
// tests compile, and fail, before the port exists (-1: every cable into it refused, and no array indexed by it)
/** The master as the ceiling of 2 LEVEL^2 times what it should hear: how many samples differ (by more than `tol`; 0, at all) */
static size_t offMaster (const Took& t, const Buf& l, const Buf& r, float level, size_t from = 0, float tol = 0.0f)
{
    const float g = 2.0f * level * level;
    const auto off = [tol] (float got, float want) { return tol == 0.0f ? got != want : ! (std::abs (got - want) <= tol); };
    size_t n = 0;
    for (size_t i = from; i < t.l.size(); ++i)
        n += off (t.l[i], Engine::kCeiling * std::tanh (g * l[i] / Engine::kCeiling)) || off (t.r[i], Engine::kCeiling * std::tanh (g * r[i] / Engine::kCeiling));
    return n;
}

static void masterIn()
{
    std::printf ("RT-24 MASTER IN, normalled to MIX OUT (A45, S7)\n");
    const int kMaster = findPort ("master.audio_in");
    if (kMaster < 0) std::printf ("  (master.audio_in is not a port of this build)\n");
    const bool port = kMaster >= 0;
    const auto sg = signals3 (36000);
    const float level = paramDefaults[kLevel];
    auto rig = [&] (Graph g) { Rig s; s.legacy = true; s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc; s.g = g; s.outs = { kMixerMixOut, kResAudioOut }; return s; };
    const Graph insert = withCables (noControl(), { { kMixerMixOut, kFilterAudioIn }, { kReverbAudioOut, kMaster } });
    for (const float lv : { level, 0.62f })      // RT-24a (the default patch as RT-01's oracle: RT-01, in the same suite)
    {
        Rig s = rig (noControl());
        s.set = [lv] (Controls& c) { c.p[kLevel] = lv; };
        const auto byNormal = take (s);
        s.g = withCables (noControl(), { { kMixerMixOut, kMaster } });
        const auto byCable = take (s);
        const size_t a = offMaster (byNormal, byNormal.o[0], byNormal.o[1], lv), b = offMaster (byCable, byCable.o[0], byCable.o[1], lv);
        check (port && s.g.size() == 2 && a == 0 && b == 0 && sounds (byNormal.l) && same (byNormal.l, byCable.l) && same (byNormal.r, byCable.r),
               "RT-24a LEVEL " + decimals (lv, 2) + ": the master is the ceiling of 2 LEVEL^2 MIX OUT by MASTER IN's normal (" + std::to_string (a) + " samples differ) and with MIX OUT cabled into it ("
                   + std::to_string (b) + "), the same samples");
    }
    const auto byNormal = take (rig (noControl()));
    {   // RT-24b. Its clause "MIX OUT unchanged" restated by A57 (section 16.10): MIX OUT, heard elsewhere, unchanged (D3: an
        // otherwise unused mixer does not run)
        Rig s = rig (withCables (noControl(), { { kLocalAudioOut, kMaster } }));
        s.outs = { kMixerMixOut, kLocalAudioOut };
        const auto t = take (s);
        const size_t off = offMaster (t, t.o[2], t.o[3], level);
        check (port && sounds (t.o[2]) && off == 0,
               "RT-24b LOCAL alone into MASTER IN: the master is the ceiling of 2 LEVEL^2 LOCAL from its first sample (" + std::to_string (off) + " samples differ)");
        {   // "WILDBAND" as cables with LOOP out of the voice (in it, MIX OUT into LOOP IN closes a loop through LOOP, and the
            // voice's inputs after LOOP stop waiting: RT-38's rule, A51), MIX OUT also into LOOP IN, CAPTURE pressed at the second
            // sample (a press in the first block is not one, LP-04); at 0.25 s MASTER IN's cable moves from MIX OUT to LOCAL, and
            // only LOOP hears the mixer. Against the same patch without the LOOP IN cable, heard by MASTER IN
            const PatchState alone = migrate ({ .cables = noControl(), .loopVoice = 0 });
            PatchState both = alone, moved;
            const bool wired = both.graph.connect (kMixerMixOut, kLoopAudioIn) == ConnectError::None;
            moved = both;
            const bool movedOk = moved.graph.disconnect (kMixerMixOut, kMaster) == ConnectError::None && moved.graph.connect (kLocalAudioOut, kMaster) == ConnectError::None;
            Rig h;
            h.radioL = sg.rl; h.radioR = sg.rr; h.local = sg.loc; h.g = both.graph; h.outs = { kMixerMixOut, kLocalAudioOut }; h.nodes = { kNodeLoop, kNodeMixer };
            const size_t at = (size_t) (0.25 * 48000.0), half = sg.n / 2;
            h.set = [&both] (Controls& c) { apply (both, c); };
            h.at = [&moved] (size_t i, Controls& c, Engine&) { if (i == 1) ++c.la[kLoopCapture]; if (i == at) apply (moved, c); };
            const auto v = take (h);
            Rig k = h;
            k.g = alone.graph; k.set = [&alone] (Controls& c) { apply (alone, c); }; k.at = nullptr;
            const auto ref = take (k);
            size_t loopFrom = sg.n, mixerOff = 0;
            for (size_t i = 0; i < sg.n; ++i) { if (v.ran[0][i] && loopFrom == sg.n) loopFrom = i; mixerOff += ! v.ran[1][i]; }
            bool loopThroughout = loopFrom < at;
            for (size_t i = loopFrom; i < sg.n; ++i) loopThroughout = loopThroughout && v.ran[0][i];
            const size_t tailOff = offMaster (v, v.o[2], v.o[3], level, half);
            check (port && wired && movedOk && loopThroughout && mixerOff == 0 && tailOff == 0 && sounds (ref.o[0]) && same (v.o[0], ref.o[0]) && same (v.o[1], ref.o[1]),
                   "RT-24b (A57) MIX OUT, heard elsewhere, unchanged (\"WILDBAND\", LOOP out of the voice): MIX OUT also into LOOP IN, LOOP capturing from sample " + std::to_string (loopFrom)
                       + ", MASTER IN moved from MIX OUT to LOCAL at 0.25 s: the mixer runs every sample (" + std::to_string (mixerOff) + " without), MIX OUT the same samples as heard by MASTER IN alone ("
                       + std::to_string (differ (v.o[0], ref.o[0]) + differ (v.o[1], ref.o[1])) + " differ), the master the ceiling of 2 LEVEL^2 LOCAL from 0.375 s ("
                       + std::to_string (tailOff) + " samples differ)");
        }
        s.g = withCables (noControl(), { { kLocalAudioOut, kMaster }, { kMixerMixOut, kMaster } });
        const auto u = take (s);
        Buf l (sg.n), r (sg.n);
        for (size_t i = 0; i < sg.n; ++i) { l[i] = u.o[2][i] + u.o[0][i]; r[i] = u.o[3][i] + u.o[1][i]; }
        const size_t sum = offMaster (u, l, r, level);
        check (port && s.g.size() == 3 && sum == 0, "RT-24b LOCAL and MIX OUT both into MASTER IN: the master is the ceiling of 2 LEVEL^2 their sum (" + std::to_string (sum) + " samples differ)");
    }
    // RT-24c (MASTER IN's normal disconnected): restated by RT-29, no cable into MASTER IN is silence (A51, section 16.2)
    {   // RT-24d
        Rig s = rig (insert);
        s.outs = { kMixerMixOut, kReverbAudioOut, kResAudioOut };
        s.ins = { kFilterAudioIn };
        const auto off = take (s);
        const auto plan = RoutingPlan::fromGraph (s.meant (insert).graph);      // DELAY IN's and REVERB IN's normals, as cables by migration (A51, section 16.2)
        const bool normals = plan.has (kDelayAudioIn, kFilterAudioOut) && plan.has (kReverbAudioIn, kDelayAudioOut);
        const size_t a = offMaster (off, off.o[2], off.o[3], level);
        check (port && insert.size() == 3 && a == 0 && sounds (off.o[2]) && differ (off.o[2], off.o[0]) > 0 && same (off.in[0], off.o[0]) && same (off.in[1], off.o[1]) && normals,
               "RT-24d the insert, MIX OUT into FILTER IN and REVERB OUT into MASTER IN, ROOM off: the master is the ceiling of 2 LEVEL^2 REVERB OUT (" + std::to_string (a)
                   + " samples differ); REVERB OUT not MIX OUT; FILTER IN hears MIX OUT; DELAY IN's and REVERB IN's normals in the plan, as cables");
        s.was.space = 1;
        const auto on = take (s);
        const size_t b = offMaster (on, on.o[2], on.o[3], level), voice = differ (on.o[4], off.o[4]) + differ (on.o[5], off.o[5]);
        check (port && insert.size() == 3 && b == 0 && sounds (on.o[2]) && voice == 0,      // (ROOM's place suspended: withdrawn with the places, A51)
               "RT-24d the insert, ROOM on: accepted; the master is the ceiling of 2 LEVEL^2 REVERB OUT (" + std::to_string (b)
                   + " samples differ); VOICE OUT the voice without ROOM, as with ROOM off (" + std::to_string (voice) + " samples differ)");
        Rig d = rig (withCables (noControl(), { { kMixerMixOut, kDelayAudioIn }, { kDelayAudioOut, kMaster } }));
        d.outs = { kMixerMixOut, kDelayAudioOut };
        const auto u = take (d);
        const size_t c = offMaster (u, u.o[2], u.o[3], level);
        check (port && d.g.size() == 3 && c == 0 && sounds (u.o[2]), "RT-24d one processor alone, MIX OUT into DELAY IN and DELAY OUT into MASTER IN: the master is the ceiling of 2 LEVEL^2 DELAY OUT ("
               + std::to_string (c) + " samples differ)");
    }
    {   // RT-24e
        const Graph d = noControl();
        int audio = 0, accepted = 0, cvs = 0, refused = 0;
        for (int out = 0; out < kFirstInput; ++out)
        {
            const auto e = d.check (out, kMaster);
            if (ports[out].type == PortType::Audio) { ++audio; accepted += e == ConnectError::None; }
            else { ++cvs; refused += e == ConnectError::TypeMismatch; }
        }
        bool mix = true;
        for (int in = kMixerIn1; in <= kMixerIn4; ++in) mix = mix && d.check (kMixerMixOut, in) != ConnectError::None;
        check (port && accepted == audio && refused == cvs && mix, "RT-24e into MASTER IN, in the default patch: " + std::to_string (accepted) + " of " + std::to_string (audio) + " audio outputs accepted, "
               + std::to_string (refused) + " of " + std::to_string (cvs) + " control outputs refused (audio and control do not mix); MIX OUT still refused into the mixer's own inputs");
    }
    {   // RT-24f, at the master, as RT-22c: the normal swapped live for a cable and back, and the same instantly by the probe (the control)
        const double fs = 48000.0;
        const size_t m = (size_t) (1.2 * fs), to = (size_t) (0.4 * fs), from = (size_t) (0.8 * fs);
        Buf sine1k (m), sineLocal (m);
        for (size_t i = 0; i < m; ++i)
        {
            sine1k[i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 1000.0 * (double) i / fs);
            sineLocal[i] = 0.25f * (float) std::sin (2.0 * 3.141592653589793 * 440.0 * (double) i / fs);
        }
        const Graph normal = noControl(), local = withCables (noControl(), { { kLocalAudioOut, kMaster } });
        const struct { const char* name; Graph g; int source; } swaps[] = { { "the insert (REVERB OUT)", insert, kReverbAudioOut }, { "LOCAL", local, kLocalAudioOut } };
        const size_t d = (size_t) (0.04 * fs);
        // A57 (section 16.10): the processors, and every audio input, recorded in the phase-0 render
        // The processors (LOOP apart: it runs by its own state, capturing or sounding), recorded with LOOP last by Engine::running
        const std::vector<int> procs24f { kNodeKorupt, kNodeDissolve, kNodeDissolveB, kNodeRings, kNodeReference, kNodeVoiceWet, kNodeVoice, kNodeFilter, kNodeDelay, kNodeReverb, kNodeMixer, kNodeLoop };
        static const char* const procNames[] = { "KORUPT", "DISSOLVE A", "DISSOLVE B", "RINGS", "REFERENCE", "VOICE WET", "VOICE BLEND", "FILTER", "DELAY", "REVERB", "the mixer" };
        const size_t kLoopAt = procs24f.size() - 1;
        /** Which processors a plan hears (D3): MASTER, and LOOP while it runs, and back from them through every cable; a control
            input of VOICE's where the resonator, either DISSOLVE, REFERENCE or VOICE is heard (as the engine's `hearing`). Not
            Engine::running, which reports a bypassed processor's DSP: it does not run, while its output carries its input (RT-35) */
        const auto planHears = [] (const Graph& g, bool loopRuns) {
            std::array<bool, kNumNodes> h {};
            h[kNodeMaster] = true; h[kNodeLoop] = loopRuns;
            for (bool more = true; more;)
            {
                more = false;
                for (int c = 0; c < g.size(); ++c)
                {
                    const int to = ports[g[c].to].node, from = ports[g[c].from].node;
                    const bool there = to == kNodeVoice && ports[g[c].to].type == PortType::CV
                        ? h[kNodeVoice] || h[kNodeRings] || h[kNodeDissolve] || h[kNodeDissolveB] || h[kNodeReference] : h[to];
                    if (there && ! h[from]) { h[from] = true; more = true; }
                }
            }
            return h;
        };
        std::vector<int> audioIns;
        for (int in = kFirstInput; in < kFirstInput + kNumInputs; ++in) if (ports[in].type == PortType::Audio) audioIns.push_back (in);
        const auto sanitized = [] (float x) { return Engine::cable (x, true); };      // RD12, as the engine reads an audio cable
        const auto phased = [fs, m] (int k, Buf& radio, Buf& loc) {      // the 8 input phases: both sines start 2 pi k / 8 later in their cycle
            radio.assign (m, 0.0f); loc.assign (m, 0.0f);
            const double ph = 2.0 * 3.141592653589793 * (double) k / 8.0;
            for (size_t i = 0; i < m; ++i)
            {
                radio[i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 1000.0 * (double) i / fs + ph);
                loc[i] = 0.25f * (float) std::sin (2.0 * 3.141592653589793 * 440.0 * (double) i / fs + ph);
            }
        };
        /** The input guard's measure: the largest step in the 40 ms from `first` (the input counted as zero before it, since a
            node that does not run reads nothing), over its steady (100 ms from 60 ms after) */
        const auto guardStep = [d, fs] (const Buf& x, size_t first) {
            float step = std::abs (x[first]);
            for (size_t i = first + 1; i < first + d; ++i) step = std::max (step, std::abs (x[i] - x[i - 1]));
            return step / std::max (1.0e-9f, maxStep (x, first + (size_t) (0.06 * fs), (size_t) (0.1 * fs)));
        };
        const auto envelopeOver = [fs] (const Buf& y, size_t at) {      // RT-08's envelope: the 40 ms after against the larger steady, in dB
            const size_t w = (size_t) (0.1 * fs), dd = (size_t) (0.04 * fs);
            const float env = maxEnvelope (y, at, dd, fs), steady = std::max (maxEnvelope (y, at - w, w, fs), maxEnvelope (y, at + (size_t) (0.06 * fs), w, fs));
            return 20.0 * std::log10 ((env + 1e-12) / (steady + 1e-12));
        };
        for (const auto& w : swaps)
        {
            Took took[2];
            size_t kTo = to, kFrom = from;      // the control's instants: MIX OUT's largest sample in the 40 ms after each change (as
                                                // RT-08a's splice: 0.4 s and 0.8 s are whole periods of both sines, so a switch there measures nothing)
            for (const int instant : { 0, 1 })
            {
                Rig s; s.legacy = true;
                s.radioL = sine1k; s.radioR = sine1k; s.local = sineLocal; s.g = normal; s.outs = { kMixerMixOut, kKoruptMixedOut, kDissolveAudioOut };
                if (instant == 0) { s.nodes = procs24f; s.ins = audioIns; }      // A57: which processors run, and what their inputs hear
                size_t now = 0;
                s.at = [&, instant] (size_t i, Controls& c, Engine& e)
                {
                    now = i;
                    if (i == 0 && instant == 1)      // after RD10's gate, MASTER IN reads the new source at once, ungated
                        e.replace = [&e, &now, &w, kMaster, &kTo, &kFrom] (int in, float& l, float& r)
                        { if (in != kMaster) return; const int p = now >= kTo && now < kFrom ? w.source : kMixerMixOut; l = e.output (p, 0); r = e.output (p, 1); };
                    if (i == to) apply (migrate ({ .cables = w.g }), c);
                    if (i == from) apply (migrate ({ .cables = normal }), c);
                };
                took[instant] = take (s);
                if (instant == 0)      // MIX OUT is the same in every run: a cable into MASTER IN changes nothing before it
                    for (size_t i = 0; i < d; ++i)
                    {
                        if (std::abs (took[0].o[0][to + i]) > std::abs (took[0].o[0][kTo])) kTo = to + i;
                        if (std::abs (took[0].o[0][from + i]) > std::abs (took[0].o[0][kFrom])) kFrom = from + i;
                    }
            }
            const auto& t = took[0];
            float dip = 1.0e9f;
            const float steady = maxEnvelope (t.l, to - (size_t) (0.1 * fs), (size_t) (0.1 * fs), fs);
            const size_t win = (size_t) (0.010 * fs);
            for (size_t i = to; i + win < to + (size_t) (0.04 * fs); i += 48) { double q = 0; for (size_t k = i; k < i + win; ++k) q += (double) t.l[k] * t.l[k]; dip = std::min (dip, (float) std::sqrt (q / (double) win)); }
            std::printf ("  report  RT-24f %s: RD10's dip, the smallest 10 ms RMS after the swap against the steady: %.1f dB\n", w.name, 20.0 * std::log10 ((dip + 1e-12) / (steady + 1e-12)));
            // RT-24f restated (A57, section 16.10): which processors run throughout, start again, or start for the first time
            for (const size_t change : { to, from })
            {
                const bool back = change == from;
                // The plans in force: "WILDBAND" until the swap, the swap's patch until the swap back, then "WILDBAND" again. LOOP
                // does not run here (checked: Engine::running)
                const Graph afterG = migrate ({ .cables = back ? normal : w.g }).graph, leftG = back ? w.g : normal;
                bool loopRan = false;
                for (size_t i = 0; i < m; ++i) loopRan = loopRan || t.ran[kLoopAt][i];
                const auto hBefore = planHears (migrate ({ .cables = leftG }).graph, false), hAfter = planHears (afterG, false), hFirst = planHears (migrate ({ .cables = normal }).graph, false);
                size_t adopt = change;      // the plan's adoption: the first sample at which a processor's Engine::running changes
                for (bool moved = false; adopt < change + d && ! moved; ++adopt)
                    for (size_t k = 0; k < procs24f.size(); ++k) moved = moved || t.ran[k][adopt] != t.ran[k][change - 1];
                --adopt;
                std::vector<int> again;
                std::string sets[3], dsp;      // throughout, active again, first start; and Engine::running after the change
                for (size_t k = 0; k + 1 < procs24f.size(); ++k)
                {
                    const int node = procs24f[k];
                    const bool before = hBefore[node], after = hAfter[node], ever = before || (back && hFirst[node]);
                    const int which = before && after ? 0 : ! before && after && ever ? 1 : ! before && after ? 2 : -1;
                    if (which >= 0) sets[which] += std::string (sets[which].empty() ? "" : ", ") + procNames[k];
                    if (which == 1) again.push_back (node);
                    if (t.ran[k][change + d - 1]) dsp += std::string (dsp.empty() ? "" : ", ") + procNames[k];
                }
                const std::string what = std::string ("RT-24f (A57) MASTER IN's normal swapped live for ") + w.name + (back ? ", the swap back" : ", the swap")
                    + " (running throughout: " + (sets[0].empty() ? "none" : sets[0]) + "; active again: " + (sets[1].empty() ? "none" : sets[1]) + "; first start: "
                    + (sets[2].empty() ? "none" : sets[2]) + ")";
                std::printf ("  report  RT-24f (A57) %s, %s: adopted %.2f ms after it; Engine::running 40 ms after it: %s; LOOP %s\n", w.name, back ? "the swap back" : "the swap",
                             1000.0 * (double) (adopt - change) / fs, dsp.empty() ? "none" : dsp.c_str(), loopRan ? "RAN" : "never ran");
                if (again.empty() && ! loopRan)
                {   // RT-08's bounds, unchanged, at phase 0
                    std::string why;
                    const bool ok = switchClean (t.l, change, fs, why);
                    check (port && ok, what + ": no processor active again, RT-08's bounds (" + why + ")");
                    continue;
                }
                // Downstream of a processor active again: with LOOP not running, every processor that runs is heard by MASTER (D3),
                // so the master is. The equivalent cold start, the input guard and the two negative controls, at 8 phases
                std::vector<int> guarded;      // inputs of a processor active again whose cables all come from processors running throughout, or silent ones
                for (const int in : audioIns)
                {
                    const int node = ports[in].node;
                    if (std::find (again.begin(), again.end(), node) == again.end()) continue;
                    int cables = 0, fromThroughout = 0;
                    bool fit = true;
                    for (int c = 0; c < afterG.size(); ++c)
                    {
                        if (afterG[c].to != in) continue;
                        ++cables;
                        const int src = ports[afterG[c].from].node;
                        const bool processor = std::find (procs24f.begin(), procs24f.end(), src) != procs24f.end();
                        // a source (RADIO, LOCAL, MIC) runs throughout; LOOP, not running, is silent; a processor, heard before and after
                        const bool throughout = src == kNodeLoop ? false : ! processor || (hBefore[src] && hAfter[src]);
                        const bool silent = src == kNodeLoop && ! loopRan;
                        fromThroughout += throughout;
                        fit = fit && (throughout || silent);
                    }
                    if (cables > 0 && fit && fromThroughout > 0) guarded.push_back (in);
                }
                float worstStep = 0, worstGuard = 0;
                double worstEnv = -1.0e9;
                bool finite = true, ceilingKept = true, stepsOk = true;
                int n1Need = 0, n1Hit = 0, n2Need = 0, n2Hit = 0, worstPhase = 0;
                size_t sameFromAdoption = 0;      // reported: the master's samples that differ from the cold start's, from the adoption on
                std::string guardNames, phases;
                for (const int in : guarded) guardNames += std::string (guardNames.empty() ? "" : ", ") + ports[in].id;
                for (int k = 0; k < 8; ++k)
                {
                    Buf radio, loc;
                    phased (k, radio, loc);
                    // mode 0: the swap; 1: (n1) MASTER IN switched instantly by the probe; 2: the equivalent cold start; 3: (n2) the first guarded input read ungated
                    size_t kTo = to, kFrom = from;
                    auto run = [&] (int mode) {
                        Rig r; r.legacy = true;
                        r.radioL = radio; r.radioR = radio; r.local = loc; r.g = mode == 2 ? leftG : normal; r.outs = { kMixerMixOut, kLocalAudioOut };
                        r.nodes = procs24f; if (mode == 0 || mode == 3) r.ins = audioIns;
                        size_t now = 0;
                        r.at = [&, mode] (size_t i, Controls& c, Engine& e) {
                            now = i;
                            if (i == 0 && mode == 1)
                                e.replace = [&e, &now, &kTo, &kFrom, &w, kMaster] (int in, float& l, float& r) {
                                    if (in != kMaster) return; const int p = now >= kTo && now < kFrom ? w.source : kMixerMixOut; l = e.output (p, 0); r = e.output (p, 1); };
                            if (i == 0 && mode == 3 && ! guarded.empty())
                                e.replace = [&e, &now, &afterG, change, d, g = guarded[0], &sanitized] (int in, float& l, float& r) {
                                    if (in != g || now < change || now >= change + d) return;
                                    l = r = 0.0f;
                                    for (int c = 0; c < afterG.size(); ++c) if (afterG[c].to == g) { l += sanitized (e.output (afterG[c].from, 0)); r += sanitized (e.output (afterG[c].from, 1)); }
                                };
                            if (mode != 2 && i == to) apply (migrate ({ .cables = w.g }), c);
                            if (i == change && (mode == 2 || back)) apply (migrate ({ .cables = back ? normal : w.g }), c);
                        };
                        return take (r, fs);
                    };
                    const auto u = run (0), cold = run (2);
                    for (size_t i = 0; i < d; ++i)
                    {   // the control's instants, as A56's: MIX OUT's largest sample in the 40 ms after each change
                        if (std::abs (u.o[0][to + i]) > std::abs (u.o[0][kTo])) kTo = to + i;
                        if (std::abs (u.o[0][from + i]) > std::abs (u.o[0][kFrom])) kFrom = from + i;
                    }
                    const auto n1 = run (1), n2 = run (3);
                    const float coldStep = maxStep (cold.l, change, d), step = maxStep (u.l, change, d) / std::max (1.0e-9f, coldStep);
                    sameFromAdoption += differ (tail (u.l, adopt), tail (cold.l, adopt)) + differ (tail (u.r, adopt), tail (cold.r, adopt));
                    const double env = envelopeOver (u.l, change);
                    for (size_t i = 0; i < m; ++i)
                    {
                        finite = finite && std::isfinite (u.l[i]) && std::isfinite (u.r[i]);
                        ceilingKept = ceilingKept && std::abs (u.l[i]) <= Engine::kCeiling && std::abs (u.r[i]) <= Engine::kCeiling;
                    }
                    float guard = 0;      // from the adoption: an input whose node does not run keeps its last read, which is not heard
                    for (const int in : guarded)
                    {
                        const auto idx = (size_t) (std::find (audioIns.begin(), audioIns.end(), in) - audioIns.begin());
                        guard = std::max ({ guard, guardStep (u.in[2 * idx], adopt), guardStep (u.in[2 * idx + 1], adopt) });
                    }
                    if (step > worstStep) { worstStep = step; worstPhase = k; }
                    worstGuard = std::max (worstGuard, guard);
                    worstEnv = std::max (worstEnv, env);
                    stepsOk = stepsOk && step <= 1.1f && env <= 0.5 && guard <= 1.1f;
                    // (n1): the instant switch's own jump at the master, against the cold start's step
                    const size_t kc = back ? kFrom : kTo;
                    const float jump = std::abs (n1.l[kc] - n1.l[kc - 1]), n1Step = maxStep (n1.l, change, d);
                    const bool need1 = jump > 1.1f * coldStep, hit1 = n1Step > 1.1f * coldStep;
                    n1Need += need1; n1Hit += need1 && hit1;
                    // (n2): the first guarded input, ungated: its source's value at the node's first running sample over its steady step
                    float effect = 0, flagged = 0;
                    if (! guarded.empty())
                    {
                        const auto idx = (size_t) (std::find (audioIns.begin(), audioIns.end(), guarded[0]) - audioIns.begin());
                        const size_t first = adopt;
                        const float st = std::max (1.0e-9f, maxStep (u.in[2 * idx], first + (size_t) (0.06 * fs), (size_t) (0.1 * fs)));
                        effect = std::abs (n2.in[2 * idx][first]) / st;
                        flagged = std::max (guardStep (n2.in[2 * idx], first), guardStep (n2.in[2 * idx + 1], first));
                    }
                    const bool need2 = effect > 1.1f, hit2 = flagged > 1.1f;
                    n2Need += need2; n2Hit += need2 && hit2;
                    char b[200];
                    std::snprintf (b, sizeof b, "%s%d: %.2f x, %+.2f dB, guard %.2f x, n1 jump %.2f x %s, n2 %.2f x %s", k == 0 ? "" : "; ", k, step, env, guard,
                                   jump / std::max (1.0e-9f, coldStep), need1 ? (hit1 ? "hit" : "MISSED") : "-", effect, need2 ? (hit2 ? "hit" : "MISSED") : "-");
                    phases += b;
                }
                std::printf ("  report  RT-24f (A57) %s, %s, by phase (step against the cold start's, envelope, the guard; the controls' effect sizes): %s\n",
                             w.name, back ? "the swap back" : "the swap", phases.c_str());
                std::printf ("  report  RT-24f (A57) %s, %s: from the adoption on, %zu of the master's samples differ from the equivalent cold start's, over the 8 phases\n",
                             w.name, back ? "the swap back" : "the swap", sameFromAdoption);
                const bool controls = n1Need > 0 && n1Hit == n1Need && n2Need > 0 && n2Hit == n2Need;
                check (port && stepsOk && finite && ceilingKept && ! guarded.empty() && controls,
                       what + ": at 8 phases, the master's step at most " + decimals (worstStep, 2) + " x the equivalent cold start's (phase " + std::to_string (worstPhase)
                       + "; at most 1.1 x), its envelope at most " + decimals (worstEnv, 2) + " dB (at most +0.5), " + (finite && ceilingKept ? "finite and within the ceiling" : "NOT finite or above the ceiling")
                       + "; the input guard (" + (guardNames.empty() ? "no input" : guardNames) + ") at most " + decimals (worstGuard, 2) + " x its steady (at most 1.1 x); controls: (n1) "
                       + std::to_string (n1Hit) + " of " + std::to_string (n1Need) + " phases detected where required, (n2) " + std::to_string (n2Hit) + " of " + std::to_string (n2Need));
            }
            const size_t span = (size_t) (0.1 * fs);
            {   // reported (A56's matrix): where the swap back's largest step falls, and whether MIX OUT itself starts again there
                size_t at = from;
                for (size_t i = from; i < from + d; ++i) if (std::abs (t.l[i] - t.l[i - 1]) > std::abs (t.l[at] - t.l[at - 1])) at = i;
                const float before = maxEnvelope (t.o[0], from - span, span, fs), after = maxEnvelope (t.o[0], from + (size_t) (0.06 * fs), span, fs);
                size_t mixAt = from;
                for (size_t i = from; i < from + d; ++i) if (std::abs (t.o[0][i] - t.o[0][i - 1]) > std::abs (t.o[0][mixAt] - t.o[0][mixAt - 1])) mixAt = i;
                Rig cold; cold.legacy = true;      // the control: a fresh engine on the normal patch, MIX OUT from its first sample
                cold.radioL = sine1k; cold.radioR = sine1k; cold.local = sineLocal; cold.g = normal; cold.outs = { kMixerMixOut };
                const auto c0 = take (cold);
                size_t coldAt = 1;
                for (size_t i = 1; i < d; ++i) if (std::abs (c0.o[0][i] - c0.o[0][i - 1]) > std::abs (c0.o[0][coldAt] - c0.o[0][coldAt - 1])) coldAt = i;
                std::printf ("  report  RT-24f MIX OUT's own largest step after the swap back from %s: %.2f ms after it, %.2f x its steady; from a cold start (a fresh "
                             "engine, the normal patch): %.2f ms after its first sample, %.2f x the same steady\n", w.name, 1000.0 * (double) (mixAt - from) / fs,
                             std::abs (t.o[0][mixAt] - t.o[0][mixAt - 1]) / std::max (1.0e-9f, maxStep (t.o[0], from + (size_t) (0.06 * fs), span)),
                             1000.0 * (double) coldAt / fs, std::abs (c0.o[0][coldAt] - c0.o[0][coldAt - 1]) / std::max (1.0e-9f, maxStep (t.o[0], from + (size_t) (0.06 * fs), span)));
                std::printf ("  report  RT-24f swap back from %s: the master's largest step %.2f ms after it (the fade is 5 ms); MIX OUT's own step there %.2f x its steady; "
                             "MIX OUT's level in the 100 ms before %.1f dB against after\n", w.name, 1000.0 * (double) (at - from) / fs,
                             maxStep (t.o[0], from, d) / std::max (1.0e-9f, maxStep (t.o[0], from + (size_t) (0.06 * fs), span)),
                             20.0 * std::log10 ((before + 1e-12) / (after + 1e-12)));
            }
            {   // RT-24f (development, A56; section 16.9): the processors heard again after the swap back start from their inputs faded in
                const size_t after = (size_t) (0.06 * fs);
                const float kor = maxStep (t.o[2], from, d) / std::max (1.0e-9f, maxStep (t.o[2], from + after, span));
                const float dis = maxStep (t.o[4], from, d) / std::max (1.0e-9f, maxStep (t.o[4], from + after, span));
                check (port && kor <= 1.1f && dis <= 1.1f, std::string ("RT-24f (development, A56) MASTER IN's normal swapped live for ") + w.name
                       + " and back: KORUPT's MIXED and DISSOLVE's output (bypassed), heard again, step " + decimals (kor, 2) + " x and " + decimals (dis, 2)
                       + " x their steady in the 40 ms after the swap back (at most 1.1 x: their inputs fade in)");
            }
            const auto& u = took[1];
            const float atTo = maxStep (u.l, to, d) / std::max (1.0e-9f, std::max (maxStep (u.l, to - span, span), maxStep (u.l, to + (size_t) (0.06 * fs), span)));
            const float atFrom = maxStep (u.l, from, d) / std::max (1.0e-9f, std::max (maxStep (u.l, from - span, span), maxStep (u.l, from + (size_t) (0.06 * fs), span)));
            std::printf ("  report  RT-24f control, the same swaps made instantly by the probe: steps %.2f x and %.2f x the steady%s\n", atTo, atFrom,
                         atTo > 1.1f && atFrom > 1.1f ? "" : " (not above 1.1 x at both: that measure is vacuous here)");
        }
    }
    {   // RT-24g
        Rig s = rig (withCables (noControl(), { { kRadioAudioOut, kMaster }, { kLocalAudioOut, kMaster }, { kMixerMixOut, kMaster }, { kKoruptSquareOut, kMaster } }));
        s.set = [] (Controls& c) { c.p[kLevel] = 1.0f; c.korupt = 1; };
        const auto t = take (s);
        float peak = 0.0f;
        bool finite = true;
        for (size_t i = 0; i < sg.n; ++i) { finite = finite && std::isfinite (t.l[i]) && std::isfinite (t.r[i]); peak = std::max ({ peak, std::abs (t.l[i]), std::abs (t.r[i]) }); }
        check (port && s.g.size() == 5 && finite && peak <= Engine::kCeiling && sounds (t.l), "RT-24g the radio, LOCAL, MIX OUT and KORUPT's SQUARE (on) all into MASTER IN, LEVEL at its top: the largest sample "
               + decimals (peak, 4) + " against the ceiling " + decimals (Engine::kCeiling, 2) + (finite ? ", all finite" : ", NOT FINITE"));
    }
    {   // RT-24h, as RT-23c
        const double fs = 48000.0;
        const size_t n = (size_t) (2.5 * fs), at = (size_t) (2.0 * fs), quiet = at + (size_t) std::lround (0.025 * fs), change = at - (size_t) (0.002 * fs);
        std::vector<int> audio;
        for (int p = 0; p < kFirstCvOut; ++p) audio.push_back (p);
        for (const int mid : { 0, 1 })
        {
            Rig s; s.legacy = true;
            s.radioL.assign (n, 0.0f); s.radioR.assign (n, 0.0f); s.local.assign (n, 0.0f);
            for (size_t i = 0; i < at; ++i) { s.radioL[i] = sg.rl[i % sg.n]; s.radioR[i] = sg.rr[i % sg.n]; }
            s.g = mid ? noControl() : insert;
            s.set = [] (Controls& c) { c.sp[kRepeats] = 1.0f; };
            s.at = [&, mid] (size_t i, Controls& c, Engine& e) { if (mid && i == change) apply (s.meant (insert), c); if (i == at) e.panic(); };
            s.outs = audio;
            const auto t = take (s);
            bool silent = zeros (t.l, quiet) && zeros (t.r, quiet);
            for (const auto& o : t.o) silent = silent && zeros (o, quiet);
            check (port && sounds (t.l) && silent, std::string ("RT-24h PANIC ") + (mid ? "2 ms after MASTER IN's normal is swapped for the insert, in its fade, " : "with the insert, ")
                   + "DELAY's REPEATS at its top: exact silence at the master and every audio output from 25 ms after it");
        }
    }
    {   // RT-24i (F19): the master hears MIX OUT whatever order the plan runs in
        Rig f = rig (withCables (noControl(), { { kRadioAudioOut, kMixerIn2 }, { kMixerMixOut, kFilterAudioIn } }));
        f.was.normalsOff = maskBit (kMixerIn1 - kFirstInput);
        const auto t = take (f);
        const size_t off = offMaster (t, t.o[0], t.o[1], level);
        check (off == 0 && sounds (t.o[0]), "RT-24i MIX OUT into ROOM's FILTER IN, channel 1's normal disconnected, the radio into IN 2: the master is the ceiling of 2 LEVEL^2 MIX OUT ("
               + std::to_string (off) + " samples differ; against VOICE OUT, " + std::to_string (offMaster (t, t.o[2], t.o[3], level)) + ")");
    }
    {
        const auto t = take (rig (withCables (noControl(), { { kLocalAudioOut, kMixerIn1 }, { kMixerMixOut, kKoruptAudioIn } })));
        const size_t off = offMaster (t, t.o[0], t.o[1], level);
        check (off == 0 && sounds (t.o[0]), "RT-24i LOCAL into IN 1, MIX OUT into KORUPT's input: the master is the ceiling of 2 LEVEL^2 MIX OUT ("
               + std::to_string (off) + " samples differ; against VOICE OUT, " + std::to_string (offMaster (t, t.o[2], t.o[3], level)) + ")");
    }
}

static void audition3()
{
    koruptBypass();
    resonatorAlone();      // (normals, RT-20, and LOOP's IN VOICE, RT-21: withdrawn, A51)
    mixerStaging();
    mixOut();
    loopThroughBypass();
}

// RT-25 (A48, section 15.2): no step depends on anything but the plan's declared edges. The audit's order experiment
// (docs/p2/evidence/routing-audit-order.cpp; ARCHITECTURE-AUDIT.md section 2.5) under its development conditions: its
// 23 cases, its signals, 48 kHz, 64-sample blocks, 1.6 s, order seed 12345. None of A47's held-out values.
struct OrderCase { std::string name; Graph g; int space = 0, korupt = 0, koruptVoice = 1, loopVoice = 1, dissolve = 0; Mask off = 0; std::array<float, kNumMixerParams> mx = mixerDefaults(); bool loop = false; };      // before Stage 2: by migration (A51)

static std::vector<int8_t> randomPlanOrder (const RoutingPlan& p, std::mt19937& rng)
{
    std::array<std::array<bool, kNumSteps>, kNumSteps> next {};
    p.forEachEdge ([&] (int from, int to, bool late) { if (! late && from >= 0 && to >= 0) next[(size_t) from][(size_t) to] = true; });
    int waiting[kNumSteps] = {};
    for (int s = 0; s < kNumSteps; ++s) for (int t = 0; t < kNumSteps; ++t) waiting[t] += next[(size_t) s][(size_t) t] ? 1 : 0;
    std::vector<int8_t> order;
    std::array<bool, kNumSteps> done {};
    for (int k = 0; k < kNumSteps; ++k)
    {
        std::vector<int> ready;
        for (int s = 0; s < kNumSteps; ++s) if (! done[(size_t) s] && waiting[s] == 0) ready.push_back (s);
        if (ready.empty()) return {};
        const int s = ready[(size_t) std::uniform_int_distribution<int> (0, (int) ready.size() - 1) (rng)];
        order.push_back ((int8_t) s); done[(size_t) s] = true;
        for (int t = 0; t < kNumSteps; ++t) if (next[(size_t) s][(size_t) t]) --waiting[t];
    }
    return order;
}

/** One render of a patch (`set` sets its controls, after the graph's plan), every audio output and the master, sample
    by sample: in the plan's own order, or in `order` */
static std::vector<float> orderRender (const Graph& g, const std::function<void (Controls&)>& set, bool loop, const int8_t* order, double fs, int n)
{
    auto e = std::make_unique<Engine>(); e->prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.room = { 0.4f, 0.3f, 0.5f };
    c.plan = RoutingPlan::fromGraph (g);
    if (set) set (c);
    if (order != nullptr) std::copy (order, order + kNumSteps, c.plan.order);
    std::vector<float> out;
    std::vector<float> rl (64), rr (64), loc (64), ol (64), orr (64);
    size_t t = 0;
    e->eachSample = [&out] (const Engine& en) { for (int o = 0; o < kFirstCvOut; ++o) { out.push_back (en.output (o, 0)); out.push_back (en.output (o, 1)); } };
    for (int at = 0; at < n; at += 64)
    {
        if (loop && at >= (int) (0.2 * fs) && c.la[kLoopCapture] == 0) c.la[kLoopCapture] = 1;
        if (loop && at >= (int) (0.9 * fs) && c.la[kLoopPlay] == 0) c.la[kLoopPlay] = 1;
        for (int i = 0; i < 64; ++i, ++t)
        {
            const double x = (double) t / fs;
            rl[(size_t) i] = (float) (0.3 * std::sin (2 * M_PI * 223.0 * x) + 0.15 * std::sin (2 * M_PI * 1331.0 * x));
            rr[(size_t) i] = (float) (0.3 * std::sin (2 * M_PI * 227.0 * x));
            loc[(size_t) i] = (float) (0.3 * std::sin (2 * M_PI * 331.0 * x));
        }
        e->process (rl.data(), rr.data(), loc.data(), ol.data(), orr.data(), 64, c);
        for (int i = 0; i < 64; ++i) { out.push_back (ol[(size_t) i]); out.push_back (orr[(size_t) i]); }
    }
    return out;
}

/** RT-25's judgement of one patch: 12 random orders, each consistent with every declared edge (seed 12345), give every audio
    output and the master the same, sample for sample, as the plan's own order */
static void ordersHold (const std::string& name, const Graph& g, const std::function<void (Controls&)>& set, bool loop, int trials = 12, uint32_t seed = 12345u)      // A47's H6: its own count and seed
{
    const double fs = 48000.0;
    const int n = (int) (1.6 * fs);
    const auto base = orderRender (g, set, loop, nullptr, fs, n);
    std::mt19937 rng (seed);
    const auto plan = RoutingPlan::fromGraph (g);
    int tried = 0, differ = 0; std::string first;
    for (int trial = 0; trial < trials; ++trial)
    {
        const auto order = randomPlanOrder (plan, rng);
        if (order.empty()) { first = " (no order)"; break; }
        ++tried;
        const auto r = orderRender (g, set, loop, order.data(), fs, n);
        if (r != base && differ++ == 0)
        {
            size_t at = 0; while (at < r.size() && at < base.size() && r[at] == base[at]) ++at;
            first = ": first difference at value " + std::to_string (at) + ", order";
            for (auto s : order) first += " " + std::to_string ((int) s);
        }
    }
    check (tried == trials && differ == 0, name + ": " + std::to_string (differ) + " of " + std::to_string (tried) + " orders differ" + first);
}

static void orderIndependence()
{
    std::printf ("RT-25 no step depends on anything but the plan's declared edges (A48): the audit's 23 cases, 12 random orders each\n");
    std::vector<OrderCase> cases;
    auto add = [&] (std::string name, Graph g, auto&& set) { OrderCase k; k.name = std::move (name); k.g = g; set (k); cases.push_back (k); };
    auto none = [] (OrderCase&) {};
    add ("default", legacyDefault(), none);
    add ("default, ROOM on, KORUPT on, DISSOLVE half", legacyDefault(), [] (OrderCase& k) { k.space = 1; k.korupt = 1; k.dissolve = 4; });
    add ("default, DISSOLVE instead", legacyDefault(), [] (OrderCase& k) { k.dissolve = 1; });
    add ("default, LOOP capturing then playing", legacyDefault(), [] (OrderCase& k) { k.loop = true; });
    {
        Graph g = legacyDefault(); g.disconnect (kRadioAudioOut, kResAudioIn); g.connect (kLocalAudioOut, kResAudioIn);
        add ("LOCAL alone into VOICE IN (the radio cabled nowhere)", g, none);
        Graph h = g; h.connect (kRadioAudioOut, kMixerIn2);
        add ("LOCAL into VOICE IN, the radio into IN 2", h, none);
    }
    {
        Graph g = legacyDefault(); g.connect (kRadioAudioOut, kMixerIn2); g.connect (kMixerMixOut, kFilterAudioIn);
        add ("F19 (a): IN 1 off, radio into IN 2, MIX OUT into FILTER IN", g, [] (OrderCase& k) { k.off = maskBit (kMixerIn1 - kFirstInput); });
        Graph h = legacyDefault(); h.connect (kLocalAudioOut, kMixerIn1); h.connect (kMixerMixOut, kKoruptAudioIn);
        add ("F19 (b): LOCAL into IN 1, MIX OUT into KORUPT IN", h, [] (OrderCase& k) { k.korupt = 1; });
        Graph m = legacyDefault(); m.connect (kMixerMixOut, kFilterAudioIn); m.connect (kReverbAudioOut, kMasterAudioIn);
        add ("MASTER IN insert, ROOM on", m, [] (OrderCase& k) { k.space = 1; });
    }
    for (int n = 1; n <= kNumDemoPatches; ++n)
    {
        const auto d = loadDemoPatch (fixtures(), n);
        check (d.ok, "DP-" + std::to_string (n) + " loads");
        add (d.name, d.legacy.cables, [&d] (OrderCase& k) { k.mx = d.mx; k.loopVoice = d.legacy.loopVoice; k.korupt = d.korupt; k.koruptVoice = d.legacy.koruptVoice; k.off = d.legacy.normalsOff; k.loop = true; });
    }
    for (const auto& k : cases)
    {
        const auto st = migrate ({ .cables = k.g, .normalsOff = k.off, .dissolve = k.dissolve, .space = k.space, .koruptVoice = k.koruptVoice, .loopVoice = k.loopVoice });
        ordersHold (k.name, st.graph, [&k, &st] (Controls& c) { apply (st, c); c.korupt = k.korupt; c.mx = k.mx; }, k.loop);
    }
}

// RT-26 (A48, section 15.2): the routing's sets of inputs, steps and nodes are 64-bit. No input is at index 32 or more
// yet (Stage 2's ports bring one); the bits are checked here, where a 32-bit shift would lose them.
static void wideMasks()
{
    std::printf ("RT-26 the routing fields at 64 bits (A48)\n");
    check (std::numeric_limits<Mask>::digits >= 64, "a mask holds at least 64 bits (128 since A72: RT-45)");
    check (maskBit (0) == 1u && maskBit (31) == 0x80000000ull && maskBit (32) == 0x100000000ull && maskBit (63) == 0x8000000000000000ull,
           "bits 0, 31, 32 and 63, each where it belongs");
    check (inMask (maskBit (32), 32) && ! inMask (maskBit (32), 0) && ! inMask (maskBit (31), 32) && inMask (maskBit (63), 63)
           && ! inMask (maskBit (63), 31) && inMask (maskBit (31) | maskBit (32), 31) && inMask (maskBit (31) | maskBit (32), 32),
           "membership at bits 31, 32 and 63, none aliased");
    check (kNumInputs <= 128 && kNumSteps <= 64 && kNumNodes <= 64 && kNumPorts <= 32767, "inputs, steps and nodes fit a mask; ports a 16-bit index (A72; an int8_t before)");
}

// CV-01 to CV-05 (the owner's D1 to D4, A66; docs/p2/MODULATION-DESIGN-REVIEW.md, sections 1 and 2): each CV output
// declares its polarity, every one so far unipolar; a control input takes four cables, each with its own depth; it hears
// the sum of depth times source, clamped to -1 .. +1, smoothed once at the control rate; STRIKE hears that sum. One cable
// is today's, bit for bit: RT-01's kOtherControl digests (six control cables at mixed depths) show it
static void multiSource()
{
    std::printf ("CV-01 to CV-05 several cables into a control input (A66)\n");
    bool unipolar = true;      // by type, not by place: the trigger outputs follow the CV outputs (A67)
    auto bipolarById = [] (const char* id) { for (const char* b : { "sh.hold_out", "drift.a_out", "drift.b_out", "drift.c_out" }) if (std::strcmp (id, b) == 0) return true; return false; };
    for (int i = 0; i < kFirstInput; ++i) if (ports[i].type == PortType::CV) unipolar = unipolar && ports[i].bipolar == bipolarById (ports[i].id);
    check (unipolar, "CV-01 every CV output declares its polarity: the sample-and-hold's HOLD OUT (C4.1) and DRIFT's A, B and C (C3.4, A68) bipolar, every other unipolar (0 .. 1), its values as before (D1)");

    Graph g;
    const int four[4] = { kRadioLevelOut, kRadioActivityOut, kRoomLevelOut, kRoomBrightnessOut };
    const float depths[4] = { 0.5f, -0.25f, 1.0f, 0.75f };
    bool made = true;
    for (int k = 0; k < 4; ++k) made = made && g.connect (four[k], kSpaceCutoffIn, depths[k]) == ConnectError::None;
    const auto fifth = g.connect (kRoomActivityOut, kSpaceCutoffIn);
    bool kept = true;
    for (int k = 0; k < 4; ++k) kept = kept && g.depthOf (four[k], kSpaceCutoffIn) == depths[k];
    const auto plan = RoutingPlan::fromGraph (g);
    bool planned = plan.valid();
    for (int k = 0; k < 4; ++k) planned = planned && plan.source[kSpaceCutoffIn - kFirstInput][k] == four[k] && plan.depthOf (kSpaceCutoffIn, k) == depths[k];
    check (made && fifth == ConnectError::FanIn && kept && planned, "CV-02 a control input takes four cables, each keeping its own depth, in the plan too; a fifth is refused (that input is full; D2)");
    check (loadPatch (savePatch (g, true)) == g, "CV-03 the four, saved and loaded by their ports' IDs: the same cables and depths, bit for bit");

    // the engine, the microphone's followers set by the test: what ROOM's CUTOFF hears after 0.5 s (25 time constants)
    auto heard = [] (const Graph& cables, float level, float bright, float activity = 0.0f, int input = kSpaceCutoffIn)
    {
        Engine e;
        e.prepare (48000.0);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        PatchState s;
        s.graph = cables;
        apply (s, c);
        c.room.level = level; c.room.brightness = bright; c.room.activity = activity;
        float zero[64] = {}, l[64], r[64];
        for (int b = 0; b < 375; ++b) e.process (zero, zero, zero, l, r, 64, c);
        return e.modOf (input);
    };
    auto two = [] (float a, float b) { Graph h; h.connect (kRoomLevelOut, kSpaceCutoffIn, a); h.connect (kRoomBrightnessOut, kSpaceCutoffIn, b); return h; };
    const float sum = heard (two (0.5f, -1.0f), 0.3f, 0.4f), high = heard (two (1.0f, 1.0f), 0.9f, 0.8f), low = heard (two (-1.0f, -1.0f), 0.9f, 0.8f);
    check (std::abs (sum - (0.5f * 0.3f - 0.4f)) < 1.0e-5f && std::abs (high - 1.0f) < 1.0e-5f && std::abs (low + 1.0f) < 1.0e-5f,
           "CV-04 two cables into ROOM's CUTOFF: it hears depth x source summed (" + decimals (sum, 4) + ", 0.5 x 0.3 - 0.4 expected), and the sum clamped: "
           + decimals (high, 4) + " for 0.9 + 0.8 at +1, " + decimals (low, 4) + " at -1 (D4)");

    // STRIKE (D3): hits on the clamped sum. Two cables each bringing 0.25 (below the detector's 0.35) after 0.2 s at 0
    auto hits = [] (int cables)
    {
        Engine e;
        e.prepare (48000.0);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        c.p[kCouple] = 1.0f;
        c.strum = 1;
        Graph h;
        h.connect (kRoomLevelOut, kResExciteIn);
        if (cables == 2) h.connect (kRoomActivityOut, kResExciteIn);
        PatchState s;
        s.graph = h;
        apply (s, c);
        float zero[64] = {}, l[64], r[64];
        for (int b = 0; b < 150; ++b) e.process (zero, zero, zero, l, r, 64, c);
        const int before = e.resonator().hits;
        c.room.level = c.room.activity = 0.25f;
        for (int b = 0; b < 150; ++b) e.process (zero, zero, zero, l, r, 64, c);
        return e.resonator().hits - before;
    };
    const int one = hits (1), both = hits (2);
    check (one == 0 && both == 1, "CV-05 STRIKE with two cables of 0.25 each: one hit, on their sum (0.5); with one of them alone, none (D3; " + std::to_string (one) + " and " + std::to_string (both) + ")");
}

// TG-01 (D9, D12, A67; MODULATION-DESIGN-REVIEW.md, sections 4 and 5): the first trigger ports. RADIO's and MIC's HITS
// gain trigger outputs; the sample-and-hold has SIGNAL IN (CV, four cables), TRIGGER IN (one trigger cable), HOLD OUT (a
// bipolar CV) and its own trigger output. By their IDs, so this compiles, and fails, before they exist
static void triggerPorts()
{
    std::printf ("TG-01 the first trigger ports: HITS's trigger outputs and the sample-and-hold (D9, A67)\n");
    const int rh = findPort ("radio.hits_trig_out"), mh = findPort ("room.hits_trig_out"), st = findPort ("sh.trig_out"),
              ho = findPort ("sh.hold_out"), si = findPort ("sh.signal_in"), ti = findPort ("sh.trigger_in");
    auto is = [] (int p, PortDirection d, PortType t, int most) { return p >= 0 && ports[p].direction == d && ports[p].type == t && ports[p].maxConnections == most; };
    const bool declared = is (rh, PortDirection::Output, PortType::Trigger, PortSpec::kUnlimited) && is (mh, PortDirection::Output, PortType::Trigger, PortSpec::kUnlimited)
                          && is (st, PortDirection::Output, PortType::Trigger, PortSpec::kUnlimited) && is (ho, PortDirection::Output, PortType::CV, PortSpec::kUnlimited)
                          && is (si, PortDirection::Input, PortType::CV, kMaxFanIn) && is (ti, PortDirection::Input, PortType::Trigger, 1);
    check (declared && ports[ho].bipolar, "TG-01 HITS's two trigger outputs and the sample-and-hold's: trigger outputs; HOLD OUT a bipolar CV output; SIGNAL IN a CV input of four cables; TRIGGER IN a trigger input of one (D12)");
    if (! declared) return;
    Graph g;
    const bool made = g.connect (rh, ti) == ConnectError::None;
    const bool one = g.connect (mh, ti) == ConnectError::FanIn;
    const bool strict = g.connect (kRadioActivityOut, ti) == ConnectError::TypeMismatch && g.connect (rh, kResExciteIn) == ConnectError::TypeMismatch
                        && g.connect (rh, kMixerIn1) == ConnectError::TypeMismatch && g.connect (kRadioAudioOut, ti) == ConnectError::TypeMismatch;
    Graph d;
    const bool noDepth = d.connect (mh, ti, 0.5f) == ConnectError::None && d.depthOf (mh, ti) == 1.0f && d.setDepth (mh, ti, 0.5f) == ConnectError::NoDepth && d.depthOf (mh, ti) == 1.0f;
    const bool own = g.connect (st, ti) == ConnectError::SelfConnection && g.connect (ho, si) == ConnectError::SelfConnection;
    check (made && one && strict && noDepth && own, "TG-01 a trigger cable: one per input, no depth (a depth given is ignored, as an audio cable's; setting one refused); across types refused, both ways (D9: audio, CV and trigger kept apart); none from the sample-and-hold into itself");
    const bool signal = g.connect (kRoomLevelOut, si, 0.5f) == ConnectError::None && g.connect (kRadioLevelOut, si, -0.25f) == ConnectError::None
                        && g.connect (ho, kSpaceCutoffIn, -0.5f) == ConnectError::None;
    check (signal && loadPatch (savePatch (g, true)) == g && RoutingPlan::fromGraph (g).valid(), "TG-01 the sample-and-hold patched (two signals, a trigger, HOLD OUT into ROOM's CUTOFF): saved and loaded by ID, the same patch; its plan valid");
}

// TG-03 (C5.3, C5.4, D11, A67): what a trigger input does with what arrives. It acts once per rising edge; a level held
// high, or a fall, does nothing; an event sooner than its minimum interval after the last one accepted is dropped, never
// queued. The sample-and-hold's interval is 10 ms. (Its HITS sources cannot fire faster than 80 ms, so the interval is
// shown here, on the input itself)
static void triggerInput()
{
    std::printf ("TG-03 a trigger input: once per rising edge, and a minimum interval (A67)\n");
    const float step = (float) Engine::kControlInterval / 48000.0f;
    TriggerInput t { 0.010f };
    auto run = [&] (float x, int n) { int k = 0; for (int i = 0; i < n; ++i) k += t.process (x, step) ? 1 : 0; return k; };
    check (run (0.0f, 5) == 0 && run (1.0f, 1) == 1, "TG-03 a rise: acted on at once");
    check (run (0.0f, 1) == 0 && run (1.0f, 1) == 0, "TG-03 a second rise 0.67 ms later: dropped (the interval, 10 ms)");
    check (run (1.0f, 40) == 0, "TG-03 and not queued: held high past the interval, it does nothing");
    check (run (1.0f, 100) == 0 && run (0.0f, 10) == 0, "TG-03 held high, then a fall: nothing");
    check (run (1.0f, 1) == 1, "TG-03 the next rise, the interval past: acted on");
    TriggerInput u { 0.010f };
    int every = 0;
    for (int i = 0; i < 3000; ++i) every += u.process ((i & 1) == 0 ? 1.0f : 0.0f, step) ? 1 : 0;      // a rise every other interval, 1 s
    check (every >= 90 && every <= 101, "TG-03 a rise every 0.67 ms for 1 s: one acted on each 10 ms, at most (" + std::to_string (every) + ")");
}

// TG-02 (C4.2 to C4.6, C5.2, D8, A67): the sample-and-hold, in the engine. MIC's HITS through its trigger output into
// TRIGGER IN; MIC's LEVEL at 0.5 into SIGNAL IN; HOLD OUT at -0.5 into ROOM's CUTOFF
static void sampleAndHold()
{
    std::printf ("TG-02 the sample-and-hold (A67)\n");
    struct Rig
    {
        Engine e;
        Controls c;
        float zero[64] = {}, l[64], r[64];
        explicit Rig (const Graph& g)
        {
            e.prepare (48000.0);
            for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
            PatchState s;
            s.graph = g;
            apply (s, c);
        }
        void run (float seconds, float level, float activity)
        {
            c.room.level = level; c.room.activity = activity;
            for (int b = 0; b < (int) (seconds * 48000.0f / 64.0f); ++b) e.process (zero, zero, zero, l, r, 64, c);
        }
    };
    Graph g;
    g.connect (kRoomHitsTrigOut, kShTriggerIn);
    g.connect (kRoomLevelOut, kShSignalIn, 0.5f);
    g.connect (kShHoldOut, kSpaceCutoffIn, -0.5f);
    Rig a (g);
    a.run (0.3f, 0.6f, 0.0f);
    const float before = a.e.holdOf();
    a.run (0.2f, 0.6f, 0.5f);
    const float first = a.e.holdOf();
    const int fired1 = a.e.trigCount (kShTrigOut), hits1 = a.e.trigCount (kRoomHitsTrigOut);
    a.run (0.3f, 0.8f, 0.5f);
    const float held = a.e.holdOf();
    const float cutoff = a.e.modOf (kSpaceCutoffIn);
    check (before == 0.0f && first == 0.5f * 0.6f && held == first && fired1 == 1 && hits1 == 1 && a.e.trigCount (kShTrigOut) == 1,
           "TG-02 HOLD OUT is 0 before any trigger (C4.3); MIC's HITS rises: one trigger out of MIC, one sample of 0.5 x 0.6, and one event out of the S&H; LEVEL then moves and HOLD OUT keeps "
           + decimals (held, 4) + " (C4.2)");
    check (std::abs (cutoff + 0.5f * 0.3f) < 1.0e-5f, "TG-02 HOLD OUT, a bipolar CV, into ROOM's CUTOFF at -0.5: it hears " + decimals (cutoff, 4) + " (-0.15)");
    a.run (0.2f, 0.8f, 0.0f);
    a.run (0.2f, 0.8f, 0.5f);
    check (a.e.holdOf() == 0.5f * 0.8f && a.e.trigCount (kShTrigOut) == 2, "TG-02 HITS down and up again: a second sample, " + decimals (a.e.holdOf(), 4) + " (0.4)");
    const float kept = a.e.holdOf();
    const int events = a.e.trigCount (kShTrigOut);
    a.e.panic();
    a.run (0.2f, 0.3f, 0.5f);      // HITS still high, LEVEL moved: a level held high is no edge (C5.3), even across PANIC
    const float afterPanic = a.e.holdOf();
    a.e.reset();
    a.run (0.05f, 0.3f, 0.5f);
    const float afterReset = a.e.holdOf();
    const bool none = a.e.trigCount (kShTrigOut) == events;
    a.run (0.2f, 0.3f, 0.0f);
    a.run (0.2f, 0.3f, 0.5f);
    const float resampled = a.e.holdOf();
    a.e.clearHold();
    check (kept == 0.5f * 0.8f && afterPanic == kept && afterReset == kept && none, "TG-02 PANIC keeps the held value (C4.4, PR-1), and so does a host's reset: HITS held high through both, LEVEL moved, no event and "
           + decimals (afterReset, 4) + " still");
    check (resampled == 0.5f * 0.3f && a.e.holdOf() == 0.0f, "TG-02 after them, HITS down and up: sampled again (PR-6: the sample-and-hold's trigger is not held); a restore clears it to 0 (C4.3, C4.6: not saved)");
    Graph u;
    u.connect (kRoomHitsTrigOut, kShTriggerIn);
    Rig b (u);
    b.run (0.3f, 0.9f, 0.0f);
    b.run (0.2f, 0.9f, 0.5f);
    check (b.e.holdOf() == 0.0f && b.e.trigCount (kShTrigOut) == 1, "TG-02 SIGNAL IN unplugged: a trigger samples 0, no hidden source (C4.5); the event still goes out");
    Graph v;
    v.connect (kRoomLevelOut, kShSignalIn);
    Rig n (v);
    n.run (0.3f, 0.9f, 0.0f);
    n.run (0.3f, 0.9f, 0.5f);
    check (n.e.holdOf() == 0.0f && n.e.trigCount (kShTrigOut) == 0 && n.e.trigCount (kRoomHitsTrigOut) == 1,
           "TG-02 TRIGGER IN unplugged: never samples; MIC's HITS trigger still fires, a trigger output fans out to whatever hears it");
    Rig q (g);
    float burst[64];
    for (int i = 0; i < 64; ++i) burst[i] = 0.5f * std::sin (0.3f * (float) i);
    for (int k = 0; k < 375; ++k) q.e.process (q.zero, q.zero, q.zero, q.l, q.r, 64, q.c);
    const int quiet = q.e.trigCount (kRadioHitsTrigOut);
    for (int k = 0; k < 60; ++k) q.e.process (burst, burst, q.zero, q.l, q.r, 64, q.c);
    check (quiet == 0 && q.e.trigCount (kRadioHitsTrigOut) >= 1, "TG-02 RADIO's HITS trigger: none from a silent radio, one at least when it bursts in, as STRIKE's detector hears it (C5.2; "
           + std::to_string (q.e.trigCount (kRadioHitsTrigOut)) + ")");
    {   // C5.2: "The static never fires one: HITS is broadcast-only". A silent station, a gap, STATIC full: the tuner's
        // static, 2 s (full for 4 s by the static's own rule)
        Rig z (g);
        z.c.p[kStatic] = 1.0f;
        z.c.gap = 1.0f;
        float hits = 0.0f;
        for (int k = 0; k < 1500; ++k) { z.e.process (z.zero, z.zero, z.zero, z.l, z.r, 64, z.c); hits = std::max (hits, z.e.output (kRadioActivityOut, 0)); }
        check (z.e.trigCount (kRadioHitsTrigOut) == 0, "TG-02 the tuner's static, 2 s at STATIC 1 into a silent radio: no RADIO HITS trigger (C5.2: HITS is broadcast-only); "
               + std::to_string (z.e.trigCount (kRadioHitsTrigOut)) + " fired, the HITS CV output's peak " + decimals (hits, 3));
        // the owner (A67's review, 2): RADIO's AUDIO, LEVEL and HITS CV keep hearing the static, as every accepted patch has
        // them (the default's HITS into STRIKE): only the trigger output is broadcast-only. A pin, not a new behaviour
        check (hits >= 0.35f, "TG-02 the same static: the HITS CV output still rises with it (legacy, kept; " + decimals (hits, 3) + ", STRIKE's detector fires at 0.35)");
    }
    {   // and with no static the trigger's follower is the CV's, bit for bit, at every control interval: a broadcast that
        // bursts in and out, TUNE's ring modulator on
        Rig w (g);
        w.c.p[kTune] = 0.8f;
        float burst2[64];
        for (int i = 0; i < 64; ++i) burst2[i] = 0.4f * std::sin (0.21f * (float) i) + 0.1f * std::sin (1.7f * (float) i);
        int differ = 0;
        float peak = 0.0f;
        for (int k = 0; k < 750; ++k)      // a burst of 40 blocks (53 ms) every 200 (267 ms): the slow follower (0.3 s) falls between them
        {
            const bool on = k % 200 >= 160;
            w.e.process (on ? burst2 : w.zero, on ? burst2 : w.zero, w.zero, w.l, w.r, 64, w.c);
            differ += std::bit_cast<uint32_t> (w.e.output (kRadioActivityOut, 0)) != std::bit_cast<uint32_t> (w.e.broadcastOf());
            peak = std::max (peak, w.e.broadcastOf());
        }
        check (differ == 0 && peak >= 0.35f && w.e.trigCount (kRadioHitsTrigOut) >= 3,
               "TG-02 no static: the HITS trigger's broadcast follower equals the HITS CV, bit for bit, after each of 750 blocks (" + std::to_string (differ) + " differ; peak "
               + decimals (peak, 3) + ", " + std::to_string (w.e.trigCount (kRadioHitsTrigOut)) + " triggers from 3 bursts)");
    }
    {   // a negative value held into STRIKE, one cable (the presence term takes the raw source: never negative before A67)
        Graph s;
        s.connect (kRoomHitsTrigOut, kShTriggerIn);
        s.connect (kRoomLevelOut, kShSignalIn, -1.0f);
        s.connect (kShHoldOut, kResExciteIn);
        Rig k (s);
        k.c.p[kCouple] = 1.0f;
        k.run (0.3f, 0.6f, 0.0f);
        k.run (0.5f, 0.6f, 0.5f);
        check (k.e.holdOf() == -0.6f && k.e.resonator().hits == 0 && k.e.strikeBackoff() == 0.0f,
               "TG-02 -0.6 held into STRIKE on one cable: no pluck, no steady back-off (a negative source is no presence); " + std::to_string (k.e.resonator().hits) + " hits, back-off "
               + decimals (k.e.strikeBackoff(), 4));
    }
}

// DQ-08 to DQ-12 (C2.8, C3, D5, D6, D10; A68): DRIFT A and B in the engine. Blocks of 16 samples: one control interval each
static void drifts()
{
    std::printf ("DQ-08 to DQ-12 DRIFT A and B in the engine (A68), DQ-15 to DQ-17 their range (A69)\n");
    // ---- DQ-08 the registry, and the cables C3.7 asks for
    {
        struct Want { int port; const char* id; PortType type; bool out, bipolar; };
        const Want want[] = { { kDriftAOut, "drift.a_out", PortType::CV, true, true }, { kDriftBOut, "drift.b_out", PortType::CV, true, true }, { kDriftCOut, "drift.c_out", PortType::CV, true, true },
                              { kDriftATrigOut, "drift.a_trig_out", PortType::Trigger, true, false }, { kDriftBTrigOut, "drift.b_trig_out", PortType::Trigger, true, false },
                              { kDriftAIn, "drift_a.in", PortType::CV, false, false }, { kDriftASpeedIn, "drift_a.speed_in", PortType::CV, false, false },
                              { kDriftARangeIn, "drift_a.range_in", PortType::CV, false, false }, { kDriftAOffsetIn, "drift_a.offset_in", PortType::CV, false, false },
                              { kDriftAMixIn, "drift_a.mix_in", PortType::CV, false, false }, { kDriftBIn, "drift_b.in", PortType::CV, false, false },
                              { kDriftBSpeedIn, "drift_b.speed_in", PortType::CV, false, false }, { kDriftBRangeIn, "drift_b.range_in", PortType::CV, false, false },
                              { kDriftBOffsetIn, "drift_b.offset_in", PortType::CV, false, false }, { kDriftBMixIn, "drift_b.mix_in", PortType::CV, false, false } };
        bool registry = true;
        for (const auto& w : want)
        {
            const auto& p = ports[w.port];
            registry = registry && findPort (w.id) == w.port && p.type == w.type && (p.direction == PortDirection::Output) == w.out && p.bipolar == w.bipolar
                       && p.maxConnections == (w.out ? PortSpec::kUnlimited : kMaxFanIn);
        }
        check (registry && kNumInputs <= 128 && kNumPorts <= 32767, "DQ-08 DRIFT's 15 ports: A, B and C (CV, bipolar), A's and B's events (trigger), each generator's IN, SPEED, RANGE, OFFSET and MIX "
               "(CV, four cables each); " + std::to_string (kNumInputs) + " inputs of 64, " + std::to_string (kNumPorts) + " ports of 127");
        Graph g;
        const ConnectError e[] = { g.connect (kDriftAOut, kDriftASpeedIn), g.connect (kDriftAOut, kDriftBSpeedIn), g.connect (kDriftBOut, kDriftASpeedIn, -0.5f),
                                   g.connect (kDriftCOut, kDriftAOffsetIn), g.connect (kDriftCOut, kDriftBOffsetIn), g.connect (kDriftAOut, kDriftAIn), g.connect (kDriftBOut, kDriftBMixIn),
                                   g.connect (kDriftATrigOut, kShTriggerIn), g.connect (kDriftAOut, kShSignalIn), g.connect (kShHoldOut, kDriftBRangeIn), g.connect (kDriftAOut, kResExciteIn),
                                   g.connect (kDriftBOut, kSpaceCutoffIn), g.connect (kRoomLevelOut, kDriftARangeIn) };
        bool all = true;
        for (auto r : e) all = all && r == ConnectError::None;
        Graph h;
        check (all && h.connect (kDriftATrigOut, kDriftASpeedIn) == ConnectError::TypeMismatch && h.connect (kDriftAOut, kShTriggerIn) == ConnectError::TypeMismatch,
               "DQ-08 C3.7's cables accepted: A into its own SPEED and IN, A into B's, B into A's, C into both, and DRIFT to and from the S&H, STRIKE, ROOM and MIC; an event into a CV input, "
               "or a CV into TRIGGER IN, refused");
    }
    struct Rig
    {
        Engine e;
        Controls c;
        double fs;
        float zero[16] = {}, l[16], r[16];
        explicit Rig (const Graph& g, double rate = 48000.0) : fs (rate)
        {
            e.prepare (fs);
            for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
            PatchState s;
            s.graph = g;
            apply (s, c);
        }
        void step() { e.process (zero, zero, zero, l, r, 16, c); }
        float out (int port) const { return e.output (port, 0); }
    };
    auto knobsOf = [] (const Controls& c, int g) { drift::Controls k; const auto* d = &c.dp[(size_t) (4 * g)]; k.speed = d[0]; k.range = d[1]; k.offset = d[2]; k.mix = d[3]; return k; };
    auto same = [] (float a, float b) { return std::bit_cast<uint32_t> (a) == std::bit_cast<uint32_t> (b); };
    // ---- DQ-09 unmodulated, A and B are the generator (DQ-01's port) at the control rate, from their seeds, and C is D5's
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        Rig w ({}, fs);
        w.c.dp = driftDefaults();
        w.c.dp[kDriftASpeed] = 0.9f; w.c.dp[kDriftARange] = 0.8f; w.c.dp[kDriftAOffset] = 0.45f; w.c.dp[kDriftAMix] = 0.7f;      // MIX with nothing in IN: inert, as the original's
        w.c.dp[kDriftBSpeed] = 0.7f;
        drift::Generator a (drift::kSeedA), b (drift::kSeedB);
        const float rate = (float) (fs / 16.0);
        int differ = 0, events[2] = {}, intervals = (int) (120.0 * fs / 16.0);
        for (int k = 0; k < intervals; ++k)
        {
            w.step();
            a.process (knobsOf (w.c, 0), 0.0f, false, rate); b.process (knobsOf (w.c, 1), 0.0f, false, rate);
            events[0] += a.event; events[1] += b.event;
            differ += ! same (w.out (kDriftAOut), a.out) || ! same (w.out (kDriftBOut), b.out) || ! same (w.out (kDriftCOut), drift::normalizedSum (a.out, b.out));
        }
        check (differ == 0 && w.e.trigCount (kDriftATrigOut) == events[0] && w.e.trigCount (kDriftBTrigOut) == events[1] && events[0] > 100 && events[1] > 50,
               "DQ-09 at " + std::to_string ((int) fs) + " Hz, 120 s, nothing patched into DRIFT: A and B are the generator from seeds A and B, stepped once a control interval (" + decimals (rate, 2)
               + " Hz), C is (A + B) / sqrt 2 clamped, bit for bit at each interval (" + std::to_string (differ) + " differ); " + std::to_string (events[0]) + " and " + std::to_string (events[1])
               + " events out, one at each new segment (D10)");
    }
    // ---- DQ-10 isolation (C3.1): B's knobs moving and cables into all of B's inputs leave A exactly as it was
    {
        Graph busy;
        busy.connect (kRoomLevelOut, kDriftBIn); busy.connect (kRoomActivityOut, kDriftBSpeedIn); busy.connect (kRoomBrightnessOut, kDriftBRangeIn, -1.0f);
        busy.connect (kRoomLevelOut, kDriftBOffsetIn, 0.5f); busy.connect (kRoomActivityOut, kDriftBMixIn);
        Rig quiet ({}), loud (busy);
        int differ = 0;
        float bMoved = 0.0f;
        for (int k = 0; k < 30000; ++k)
        {
            const float t = (float) k / 3000.0f;
            loud.c.dp[kDriftBSpeed] = 0.5f + 0.5f * std::sin (t); loud.c.dp[kDriftBRange] = 0.5f + 0.5f * std::sin (1.3f * t); loud.c.dp[kDriftBMix] = std::sin (0.7f * t);
            loud.c.room.level = 0.5f + 0.5f * std::sin (2.1f * t); loud.c.room.activity = 0.5f + 0.5f * std::sin (3.3f * t); loud.c.room.brightness = 0.5f;
            quiet.step(); loud.step();
            differ += ! same (quiet.out (kDriftAOut), loud.out (kDriftAOut));
            bMoved = std::max (bMoved, std::abs (quiet.out (kDriftBOut) - loud.out (kDriftBOut)));
        }
        check (differ == 0 && bMoved > 0.1f && quiet.e.trigCount (kDriftATrigOut) == loud.e.trigCount (kDriftATrigOut),
               "DQ-10 B's knobs moving and MIC's three into B's five inputs, 10 s: A bit for bit as without them, and its events the same; B moved by up to " + decimals (bMoved, 3));
    }
    // ---- DQ-11 the order of evaluation (C2.8, C3.7): each generator reads DRIFT's outputs of the interval before, through
    // C2.3's smoother and C2.4's COUPLE; IN as the S&H's SIGNAL IN reads (the sum, clamped, unsmoothed)
    {
        Graph x;
        x.connect (kDriftAOut, kDriftBSpeedIn); x.connect (kDriftBOut, kDriftASpeedIn, -0.5f); x.connect (kDriftAOut, kDriftARangeIn, 0.5f);
        x.connect (kDriftCOut, kDriftAOffsetIn); x.connect (kDriftCOut, kDriftBOffsetIn, -1.0f); x.connect (kDriftBOut, kDriftAIn); x.connect (kDriftAOut, kDriftAIn, 0.75f);
        x.connect (kDriftAOut, kDriftBMixIn, 0.6f); x.connect (kDriftCOut, kDriftBMixIn, 0.6f);      // two cables: their sum, clamped (D2, D4)
        Rig w (x);
        w.c.p[kCouple] = 0.8f;
        w.c.dp[kDriftAMix] = 0.5f; w.c.dp[kDriftASpeed] = 0.6f; w.c.dp[kDriftBSpeed] = 0.4f; w.c.dp[kDriftBMix] = -0.2f;
        drift::Generator a (drift::kSeedA), b (drift::kSeedB);
        const float aMod = onePoleCoeff (0.02, 48000.0 / 16.0), couple = w.c.p[kCouple], rate = 3000.0f;
        float pa = 0, pb = 0, pc = 0, mAs = 0, mAr = 0, mAo = 0, mBs = 0, mBo = 0, mBm = 0;
        int differ = 0, first = -1, wide = 0;
        for (int k = 0; k < 60000; ++k)
        {
            w.step();
            wide += std::abs (pa) > 1.0f || std::abs (pb) > 1.0f;
            auto one = [] (float v) { return std::min (1.0f, std::max (-1.0f, v)); };      // one cable's depth x source, clamped too (C2.2; A and B reach 2, A69)
            mAs += aMod * (one (-0.5f * pb) - mAs); mAr += aMod * (one (0.5f * pa) - mAr); mAo += aMod * (one (1.0f * pc) - mAo);
            mBs += aMod * (one (1.0f * pa) - mBs); mBo += aMod * (one (-1.0f * pc) - mBo);
            float bSum = 0.0f;      // the engine's sum, in the graph's order (D4)
            bSum += 0.6f * pa;
            bSum += 0.6f * pc;
            const float bMix = std::min (1.0f, std::max (-1.0f, bSum));
            mBm += aMod * (1.0f * bMix - mBm);
            drift::Controls ka = knobsOf (w.c, 0), kb = knobsOf (w.c, 1);
            ka.speed = std::clamp (ka.speed + couple * mAs, 0.0f, 1.0f); ka.range = std::clamp (ka.range + couple * mAr, 0.0f, 1.0f); ka.offset = std::clamp (ka.offset + couple * mAo, 0.0f, 1.0f);
            kb.speed = std::clamp (kb.speed + couple * mBs, 0.0f, 1.0f); kb.offset = std::clamp (kb.offset + couple * mBo, 0.0f, 1.0f); kb.mix = std::clamp (kb.mix + couple * mBm, -1.0f, 1.0f);
            float aIn = 0.0f;
            aIn += 1.0f * pb;
            aIn += 0.75f * pa;
            a.process (ka, std::min (1.0f, std::max (-1.0f, aIn)), true, rate);
            b.process (kb, 0.0f, false, rate);
            pa = a.out; pb = b.out; pc = drift::normalizedSum (a.out, b.out);
            const bool d = ! same (w.out (kDriftAOut), pa) || ! same (w.out (kDriftBOut), pb) || ! same (w.out (kDriftCOut), pc);
            differ += d;
            if (d && first < 0) first = k;
        }
        check (differ == 0 && wide > 0, "DQ-11 A and B modulating each other, themselves and through C (nine cables, two into one input), COUPLE 0.8, 20 s: the engine equals a model that reads the interval "
               "before through a 20 ms smoother and COUPLE, each cable's or sum's value clamped (C2.2), and IN unsmoothed, bit for bit (" + std::to_string (differ) + " differ"
               + (first >= 0 ? ", the first at interval " + std::to_string (first) : std::string()) + "); A or B past 1 in " + std::to_string (wide) + " intervals (A69)");
        // the delay itself: B takes A whole through IN (MIX 1, RANGE 1, OFFSET centred), so B is A one interval late, exactly
        Graph y;
        y.connect (kDriftAOut, kDriftBIn);
        Rig v (y);
        v.c.dp[kDriftBMix] = 1.0f; v.c.dp[kDriftBRange] = 1.0f; v.c.dp[kDriftBOffset] = 0.5f; v.c.dp[kDriftASpeed] = 1.0f;
        float before = 0.0f;
        int late = 0, n = 0;
        for (int k = 0; k < 9000; ++k) { v.step(); late += same (v.out (kDriftBOut), before); ++n; before = v.out (kDriftAOut); }
        check (late == n, "DQ-11 A into B's IN, B's MIX 1 and RANGE 1: B is A one control interval (16 samples) late, exactly, at each of " + std::to_string (n) + " intervals (C2.8)");
    }
    // ---- DQ-12 PANIC, a host's reset, NEW, CLEAR and WILDBAND keep DRIFT moving; a restore restarts it from its seeds (C3.8, C3.9,
    // D6). And the S&H's value (A67's review, 3): sampled from A at A's events, then kept through each, once their cables are gone
    {
        Graph withSh;
        withSh.connect (kDriftATrigOut, kShTriggerIn); withSh.connect (kDriftAOut, kShSignalIn);
        Rig ref (withSh), w (withSh);
        ref.c.dp[kDriftASpeed] = w.c.dp[kDriftASpeed] = 0.95f;
        int differ = 0, k = 0;
        auto run = [&] (int n) { for (int i = 0; i < n; ++i, ++k) { ref.step(); w.step(); differ += ! same (ref.out (kDriftAOut), w.out (kDriftAOut)) || ! same (ref.out (kDriftBOut), w.out (kDriftBOut)); } };
        run (6000);
        const int sampled = w.e.trigCount (kShTrigOut);
        w.e.panic();
        run (3000);
        w.e.reset();
        run (3000);
        w.c.plan = RoutingPlan::fromGraph (playedOf (factoryPatch (Factory::New)).graph);      // NEW: the S&H's cables gone
        run (100);
        const float held = w.e.holdOf();
        const int events = w.e.trigCount (kShTrigOut);
        bool kept = true;
        for (Factory f : { Factory::Clear, Factory::Wildband, Factory::New })
        {
            w.c.plan = RoutingPlan::fromGraph (playedOf (factoryPatch (f)).graph);
            run (1);
            kept = kept && w.e.holdOf() == held;
            run (2999);
            kept = kept && w.e.holdOf() == held;
        }
        w.e.panic();
        run (100);
        kept = kept && w.e.holdOf() == held && w.e.trigCount (kShTrigOut) == events;
        check (differ == 0 && sampled > 10, "DQ-12 PANIC, a host's reset, then NEW, CLEAR, WILDBAND and NEW again: A and B go on bit for bit as an engine without them, at each of "
               + std::to_string (k) + " intervals (C3.9, D6)");
        check (held != 0.0f && kept, "A67's review, 3: the S&H's value, sampled from A at " + std::to_string (sampled) + " of A's events, is kept through NEW, CLEAR, WILDBAND, NEW and PANIC ("
               + decimals (held, 4) + " each time; no event once its cables are gone)");
        {   // modulated: A, B, C and HOLD into DRIFT's own inputs, COUPLE 0.8. PANIC and a reset keep what DRIFT's inputs hear,
            // and the DRIFT and HOLD values they read next, so the trajectory is the one without them
            Graph x;
            x.connect (kDriftAOut, kDriftBSpeedIn); x.connect (kDriftBOut, kDriftASpeedIn, -0.5f); x.connect (kDriftCOut, kDriftAOffsetIn);
            x.connect (kDriftATrigOut, kShTriggerIn); x.connect (kDriftBOut, kShSignalIn); x.connect (kShHoldOut, kDriftBRangeIn); x.connect (kDriftAOut, kDriftBIn);
            Rig r2 (x), w2 (x);
            r2.c.p[kCouple] = w2.c.p[kCouple] = 0.8f;
            r2.c.dp[kDriftBMix] = w2.c.dp[kDriftBMix] = 0.4f;
            r2.c.dp[kDriftASpeed] = w2.c.dp[kDriftASpeed] = 0.9f;      // A's segments often, so HOLD samples before PANIC
            int d2 = 0;
            auto run2 = [&] (int n) { for (int i = 0; i < n; ++i) { r2.step(); w2.step(); d2 += ! same (r2.out (kDriftAOut), w2.out (kDriftAOut)) || ! same (r2.out (kDriftBOut), w2.out (kDriftBOut)); } };
            run2 (3000);
            w2.e.panic();
            run2 (3000);
            w2.e.reset();
            run2 (3000);
            check (d2 == 0 && w2.e.holdOf() != 0.0f && w2.e.trigCount (kShTrigOut) > 5, "DQ-12 modulated (A, B, C and HOLD into DRIFT's inputs, COUPLE 0.8): through PANIC and a reset, A and B bit for bit as without them, 9000 intervals ("
                   + std::to_string (d2) + " differ, " + std::to_string (w2.e.trigCount (kShTrigOut)) + " samples held): what DRIFT's inputs hear, and the DRIFT and HOLD values they read, are kept (C3.9)");
        }
        w.e.restartDrift (0.25f, drift::kSeedA);
        drift::Generator a (0.25f), b (drift::kSeedA);
        int restored = 0;
        for (int i = 0; i < 3000; ++i)
        {
            w.step();
            a.process (knobsOf (w.c, 0), 0.0f, false, 3000.0f); b.process (knobsOf (w.c, 1), 0.0f, false, 3000.0f);
            restored += same (w.out (kDriftAOut), a.out) && same (w.out (kDriftBOut), b.out);
        }
        check (restored == 3000, "DQ-12 a restore restarts each generator from the seed it gives (C3.8): A from 0.25 and B from A's seed, then as fresh generators from those seeds, bit for bit, 1 s");
    }
    // ---- DQ-15 to DQ-17, the original's range (the owner, A68's review; A69): A and B reach the original's +-10 V (+-2), C is
    // D5's from them before any destination's clamp, and every input that hears them clamps what its cables bring to
    // -1 .. +1, one cable as several (C2.2): nothing past 1 reaches a destination
    {
        auto wide = [] (Controls& c) { c.dp[kDriftASpeed] = 0.9f; c.dp[kDriftARange] = 1.0f; c.dp[kDriftAOffset] = 0.85f; c.dp[kDriftBSpeed] = 0.7f; c.dp[kDriftBRange] = 1.0f; c.dp[kDriftBOffset] = 0.15f; };
        Rig w ({});
        wide (w.c);
        drift::Generator a (drift::kSeedA), b (drift::kSeedB);
        int differ = 0, aBeyond = 0, bBeyond = 0, cOwn = 0, n = (int) (120.0 * 48000.0 / 16.0);
        for (int k = 0; k < n; ++k)
        {
            w.step();
            a.process (knobsOf (w.c, 0), 0.0f, false, 3000.0f); b.process (knobsOf (w.c, 1), 0.0f, false, 3000.0f);
            differ += ! same (w.out (kDriftAOut), a.out) || ! same (w.out (kDriftBOut), b.out) || ! same (w.out (kDriftCOut), drift::normalizedSum (a.out, b.out));
            aBeyond += w.out (kDriftAOut) > 1.0f; bBeyond += w.out (kDriftBOut) < -1.0f;
            cOwn += ! same (w.out (kDriftCOut), drift::normalizedSum (std::clamp (a.out, -1.0f, 1.0f), std::clamp (b.out, -1.0f, 1.0f)));
        }
        check (differ == 0 && aBeyond > 0 && bBeyond > 0 && cOwn > 0,
               "DQ-15 A at OFFSET 0.85 and B at 0.15, RANGE 1, 120 s: A and B are the generator, C (A + B) / sqrt 2 clamped, bit for bit (" + std::to_string (differ) + " differ); A past +1 in "
               + std::to_string (aBeyond) + " intervals, B past -1 in " + std::to_string (bBeyond) + "; C differs from one made of A and B clipped first in " + std::to_string (cOwn));
        for (const float depth : { 1.0f, 0.5f, -0.5f, -1.0f })
        {
            Graph one, two;
            one.connect (kDriftAOut, kResPitchIn, depth);
            two.connect (kDriftAOut, kResPitchIn, depth); two.connect (kShHoldOut, kResPitchIn);      // HOLD OUT, never sampled: 0
            Rig x (one), y (two);
            wide (x.c); wide (y.c);
            int unlike = 0, over = 0, pinned = 0;
            float most = 0.0f, mostA = 0.0f;
            for (int k = 0; k < n; ++k)
            {
                x.step(); y.step();
                const float m = x.e.modOf (kResPitchIn);
                unlike += ! same (m, y.e.modOf (kResPitchIn));
                over += std::abs (m) > 1.0f;
                pinned += std::abs (m) >= 0.999f;      // at the input's clamp: flattened
                most = std::max (most, std::abs (m)); mostA = std::max (mostA, std::abs (x.out (kDriftAOut)));
            }
            const bool reach = std::abs (depth) < 1.0f ? most > std::abs (depth) : most > 0.9f;      // at depth 0.5, past what A clipped to 1 could bring
            const bool flat = std::abs (depth) < 1.0f ? pinned == 0 : pinned > 0;      // A's +-2 at half depth fits the input whole (MODULATION-AUDITION row B, A70)
            check (unlike == 0 && over == 0 && reach && flat && mostA > 1.0f,
                   "DQ-16 one cable from A at depth " + decimals (depth, 1) + " into PITCH (no clamp of its own), 120 s: what the input hears equals the same cable beside a second reading 0, "
                   "the clamped sum (C2.2), at each interval (" + std::to_string (unlike) + " differ); past 1 in " + std::to_string (over) + "; at its clamp in " + std::to_string (pinned) + "; it reaches " + decimals (most, 3)
                   + " while |A| reaches " + decimals (mostA, 3));
        }
        // correlated (D5): B takes A whole through IN (MIX 1, RANGE 1, OFFSET centred). Where A is within 1, B is A one interval
        // late; where A passed 1, B is held at 1 there: IN hears its cables' sum clamped to -1 .. +1 (C3.3), where the original's
        // Signal B takes up to 1.4 (7 V). C is then at its clamp
        {
            Graph y;
            y.connect (kDriftAOut, kDriftBIn);
            Rig v (y);
            wide (v.c);
            v.c.dp[kDriftBMix] = 1.0f; v.c.dp[kDriftBRange] = 1.0f; v.c.dp[kDriftBOffset] = 0.5f;
            float before = 0.0f;
            int within = 0, held = 0, past = 0, cAt = 0;
            for (int k = 0; k < n; ++k)
            {
                v.step();
                const float b = v.out (kDriftBOut);
                if (std::abs (before) <= 1.0f) within += same (b, before);
                else { ++past; held += same (b, before > 0.0f ? 1.0f : -1.0f); cAt += std::abs (v.out (kDriftCOut)) == 1.0f && (before > 0.0f) == (b > 0.0f); }
                before = v.out (kDriftAOut);
            }
            check (past > 0 && within + held == n && cAt == past,
                   "DQ-15 correlated, A (OFFSET 0.85, RANGE 1) into B's IN, B's MIX 1 and RANGE 1, 120 s: B is A one interval late wherever |A| was within 1, and held at 1 by IN's clamp (C3.3; the original's "
                   "takes 1.4) in the " + std::to_string (past) + " intervals where A had passed it (" + std::to_string (n - within - held) + " otherwise); C at its clamp in " + std::to_string (cAt) + " of them");
        }
        Graph strike;
        strike.connect (kDriftAOut, kResExciteIn, 0.5f);
        Rig s (strike);
        wide (s.c);
        s.c.dp[kDriftAOffset] = 0.95f;      // A near 2 much of the time
        float lo = 1.0f, hi = 0.0f, mostA = 0.0f;
        for (int k = 0; k < n; ++k)
        {
            if (k % 300 == 0) s.c.strikeResponse = (k / 300) % 2 == 0 ? 1 : 2;      // Fast and Organic in turn, 0.1 s each
            s.step();
            lo = std::min (lo, s.e.strikeBackoff()); hi = std::max (hi, s.e.strikeBackoff()); mostA = std::max (mostA, s.out (kDriftAOut));
        }
        check (lo >= 0.0f && hi <= 1.0f && mostA > 1.5f,
               "DQ-17 STRIKE fed by A at depth 0.5 (OFFSET 0.95), Fast and Organic in turn every 0.1 s, 120 s: its back-off stays within 0 .. 1 (" + decimals (lo, 3) + " to " + decimals (hi, 3) + ") while A reaches "
               + decimals (mostA, 3));
        // A pluck's velocity (strum 2) is COUPLE x what the input hears at the hit's peak (its first 4 ms): at most COUPLE, as
        // from any source within 1, however far past 1 A has risen (C2.2). For A to pass 1 within 4 ms of rising through
        // 0.35, it is stepped: its IN, at MIX 1 and RANGE 1, is ROOM's ACTIVITY and LEVEL less its BRIGHTNESS (held at 1),
        // the first two stepped together between 0 and 1 every 0.5 s, so A steps between -0.1 and 1.9 (OFFSET 0.95)
        Graph pluck;
        pluck.connect (kRoomActivityOut, kDriftAIn, 1.0f);
        pluck.connect (kRoomLevelOut, kDriftAIn, 1.0f);
        pluck.connect (kRoomBrightnessOut, kDriftAIn, -1.0f);
        pluck.connect (kDriftAOut, kResExciteIn, 1.0f);
        Rig v (pluck);
        v.c.dp[kDriftARange] = 1.0f; v.c.dp[kDriftAOffset] = 0.95f; v.c.dp[kDriftAMix] = 1.0f;
        v.c.p[kCouple] = 0.5f;
        v.c.strum = 2;
        v.c.room.brightness = 1.0f;
        int plucks = 0, at = v.e.pluckCount(), atCouple = 0;
        float most = 0.0f, peakA = 0.0f;
        for (int k = 0; k < 20 * 3000; ++k)
        {
            v.c.room.activity = v.c.room.level = (k / 1500) % 2 == 1 ? 1.0f : 0.0f;
            v.step();
            peakA = std::max (peakA, v.out (kDriftAOut));
            if (v.e.pluckCount() != at) { at = v.e.pluckCount(); ++plucks; most = std::max (most, v.e.pluckVelocity()); atCouple += v.e.pluckVelocity() == 0.5f; }
        }
        check (plucks >= 15 && peakA > 1.8f && most <= 0.5f && atCouple == plucks,
               "DQ-17 STRIKE plucks (strum 2) from A at depth 1, COUPLE 0.5, A stepped from -0.1 to " + decimals (peakA, 3) + " every second, 20 s: " + std::to_string (plucks) + " plucks, the hardest "
               + decimals (most, 3) + " (at most COUPLE, 0.5: the input hears at most 1), " + std::to_string (atCouple) + " of them at it");
    }
}

// LOOP's engine rig (LT, PT): a LOOP of LOCAL's 440 Hz, heard at MASTER IN, played as the plain loop (SIZE 0: the gene is the splice, N1)
struct LoopRig
{
    Engine e;
    Controls c;
    float zero[16] = {}, in[16], l[16], r[16];
    long at = 0;
    bool silent = true;
    std::function<float (long)> wave;      // LOCAL's sample, by its index, in order (A74); unset, the 0.25 sine
    explicit LoopRig (Graph g = Graph {})
    {
        g.connect (kLocalAudioOut, kLoopAudioIn);
        g.connect (kLoopAudioOut, kMasterAudioIn);
        e.prepare (48000.0);
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        c.lp[kLoopSize] = 0.0f;
        c.lp[kLoopSpeed] = 0.75f;      // M1: forward at 1, so the splice's 1 s is the gene's
        PatchState s;
        s.graph = g;
        apply (s, c);
        step();      // the first block takes LOOP's action counts as they stand (LP-04): a press counts from here on
    }
    void step (const float* radio = nullptr)
    {
        for (int i = 0; i < 16; ++i, ++at) in[i] = wave ? wave (at) : 0.25f * std::sin (2.0f * 3.14159265f * 440.0f * (float) (at % 48000) / 48000.0f);
        e.process (radio != nullptr ? radio : zero, radio != nullptr ? radio : zero, in, l, r, 16, c);
        for (int i = 0; i < 16; ++i) silent = silent && l[i] == 0.0f && r[i] == 0.0f;
    }
    void run (float seconds) { for (int k = 0; k < (int) (seconds * 3000.0f); ++k) step(); }
    void capture (float seconds) { ++c.la[kLoopCapture]; run (seconds); ++c.la[kLoopCapture]; run (0.05f); }      // then it plays (N2)
    void play() { ++c.la[kLoopPlay]; step(); }
    void push (int edges) { for (int k = 0; k < edges; ++k) { e.slicePush = 1.0f; run (0.03f); e.slicePush = 0.0f; run (0.03f); } }      // 60 ms apart
    bool until (int port) { const int n = e.trigCount (port); for (int k = 0; k < 30000 && e.trigCount (port) == n; ++k) step(); return e.trigCount (port) != n; }      // at most 10 s
    loop::State state() const { return e.looper().state(); }
    int starts() const { return e.loopStarts.load(); }
};

// LT-01, LT-06 to LT-08, PT-01 to PT-04 and PT-08 (MODULATION-DESIGN-REVIEW.md, sections 7.3 and 7.4; D9 (b), D11,
// D14 (B), D15, PR-2 to PR-4; A69): LOOP's slice trigger in the engine. LOOP's own part (LT-02 to LT-06, LT-09) is
// LoopTests.cpp's; LT-07 is the suites' (LI-01 and the loop suites as before). PR-2's rearming gesture is a PLAY that
// restarts LOOP (the one PR-4 counts): a PLAY on an empty LOOP, or one that stops it, does not rearm. The input reads
// every trigger output of its own interval (LOOP's own END> an end of the interval before: A72, step 7). The probe counts the events that pass its gate (the
// hold and the 20 ms), whatever LOOP then does with them. By the port's ID, so this compiles, and fails, before it exists
static void sliceTrigger()
{
    std::printf ("LT and PT: LOOP's slice trigger, loop.play_in (D14 (B), PR-2 to PR-4; A69)\n");
    const int pi = findPort ("loop.play_in");
    const bool declared = pi >= kFirstInput && ports[pi].direction == PortDirection::Input && ports[pi].type == PortType::Trigger && ports[pi].maxConnections == 1
                          && ports[pi].module == ports[kLoopAudioIn].module;
    check (declared, "LT-01 loop.play_in is LOOP's trigger input, of one cable (C7.1, D15)");
    if (! declared) return;
    bool each = true;
    for (int o = kFirstTrigOut; o < kFirstInput; ++o)      // every trigger output (LOOP's END> since A72, step 7)
    {
        Graph h;
        each = each && h.connect (o, pi) == ConnectError::None && loadPatch (savePatch (h, true)) == h && RoutingPlan::fromGraph (h).valid();
    }
    Graph x;
    const bool refused = x.connect (kRadioActivityOut, pi) == ConnectError::TypeMismatch && x.connect (kDriftAOut, pi) == ConnectError::TypeMismatch
                         && x.connect (kShHoldOut, pi) == ConnectError::TypeMismatch && x.connect (kRadioAudioOut, pi) == ConnectError::TypeMismatch
                         && x.connect (kLoopAudioOut, pi) == ConnectError::TypeMismatch;
    const bool one = x.connect (kDriftATrigOut, pi) == ConnectError::None && x.connect (kRoomHitsTrigOut, pi) == ConnectError::FanIn;
    check (each && refused && one, "LT-01 every trigger output connects to it (RADIO's and MIC's HITS, the sample-and-hold's TRIG, DRIFT's A> and B>: D9 (b)), saved and loaded by ID, "
                                   "its plan valid; a CV or audio output refused; one cable");

    using Rig = LoopRig;
    using loop::State;

    // ---- LT-08: from each source D9 (b) allows, an event plays the splice once from its start and LOOP stops (D14 (B)); no
    // PLAY is counted (PR-4)
    {
        auto oneShot = [] (Rig& r, auto fire)      // LOOP playing; one event; still sounding 0.5 s on; STOPPED 1.2 s on
        {
            r.capture (1.0f);
            r.run (0.3f);
            const int taken = r.e.slicePassed, starts = r.starts();
            const bool playing = r.state() == State::playing;
            fire();
            const bool took = r.e.slicePassed == taken + 1;
            r.run (0.5f);
            const bool sounding = r.state() == State::playing;
            r.run (0.7f);
            return playing && took && sounding && r.state() == State::stopped && r.starts() == starts;
        };
        Graph m;
        m.connect (kRoomHitsTrigOut, pi);
        Rig mic (m);
        const bool fromMic = oneShot (mic, [&] { mic.c.room.activity = 0.5f; mic.run (0.02f); mic.c.room.activity = 0.0f; });
        Graph rh;
        rh.connect (kRadioHitsTrigOut, pi);
        Rig radio (rh);
        float burst[16];
        const bool fromRadio = oneShot (radio, [&] { for (int k = 0; k < 240; ++k) { for (int i = 0; i < 16; ++i) burst[i] = 0.5f * std::sin (0.3f * (float) (16 * k + i)); radio.step (burst); if (radio.e.trigCount (kRadioHitsTrigOut) > 0) break; } });
        Graph d;
        d.connect (kDriftATrigOut, pi);
        Rig drift (d);
        drift.c.dp[kDriftASpeed] = 0.0f;      // no event until asked
        const bool fromDrift = oneShot (drift, [&] { drift.c.dp[kDriftASpeed] = 1.0f; drift.until (kDriftATrigOut); drift.c.dp[kDriftASpeed] = 0.0f; });
        check (fromMic && fromRadio && fromDrift, "LT-08 MIC's HITS, RADIO's HITS and DRIFT A's events each play the splice once from its start: one event taken, LOOP still sounding 0.5 s on, "
                                                  "STOPPED at 1.2 s (the splice, 1 s, and N3's fade); no PLAY counted (PR-4)");
    }

    // ---- LT-06 in the engine: edges every 0.67 ms into the input for 1 s: at most one taken every 20 ms (D11), and no step
    // in the output beyond the loop's own
    {
        Graph m;
        m.connect (kRoomHitsTrigOut, pi);
        Rig b (m), q (m);
        b.capture (1.0f); q.capture (1.0f);
        float own = 0.0f, burst = 0.0f, lastL = 0.0f, lastQ = 0.0f;
        int taken = b.e.slicePassed, gap = 1000, since = 1000;
        for (int k = 0; k < 3000; ++k)
        {
            b.e.slicePush = k % 2 == 0 ? 1.0f : 0.0f;
            b.step(); q.step();
            ++since;
            if (b.e.slicePassed != taken) { taken = b.e.slicePassed; gap = std::min (gap, since); since = 0; }
            for (int i = 0; i < 16; ++i) { burst = std::max (burst, std::abs (b.l[i] - lastL)); lastL = b.l[i]; own = std::max (own, std::abs (q.l[i] - lastQ)); lastQ = q.l[i]; }
        }
        check (b.e.slicePassed >= 45 && b.e.slicePassed <= 50 && gap >= 60 && burst <= own * 1.01f,
               "LT-06 1500 rising edges in 1 s: " + std::to_string (b.e.slicePassed) + " taken, never two within 20 ms (" + std::to_string (gap) + " intervals at least, 60 are 20 ms); "
               "the output's largest step " + decimals (burst, 4) + ", the loop's own " + decimals (own, 4));
    }

    // ---- PT-01 to PT-03 (PR-2): after PANIC, DRIFT A's events (DRIFT runs through PANIC) leave LOOP STOPPED and silent for
    // 10 s; the user's PLAY restarts it and rearms; what arrived while held never acts
    {
        Graph d;
        d.connect (kDriftATrigOut, pi);
        Rig p (d);
        p.c.dp[kDriftASpeed] = 1.0f;
        p.capture (1.0f);
        p.e.panic();
        const int events = p.e.trigCount (kDriftATrigOut), heard = p.e.sliceHeard, taken = p.e.slicePassed;
        p.silent = true;
        p.run (10.0f);
        check (p.e.trigCount (kDriftATrigOut) - events >= 20 && p.e.sliceHeard - heard >= 20 && p.e.slicePassed == taken && p.state() == State::stopped && p.silent,
               "PT-01 after PANIC, " + std::to_string (p.e.trigCount (kDriftATrigOut) - events) + " events of DRIFT A over 10 s reach loop.play_in: none taken, LOOP STOPPED, every sample 0.0");
        const int starts = p.starts();
        p.c.dp[kDriftASpeed] = 0.0f;
        p.run (0.5f);
        p.play();
        const bool restarted = p.state() == State::playing && p.starts() == starts + 1;
        p.run (2.5f);
        const bool queued = p.e.slicePassed != taken || p.state() != State::playing;      // a one-shot would have stopped it within 1.2 s
        p.c.dp[kDriftASpeed] = 1.0f;
        p.until (kDriftATrigOut);
        check (restarted && p.e.slicePassed == taken + 1, "PT-02 the user's PLAY restarts LOOP (IR8, counted) and rearms it: DRIFT A's next event is taken");
        check (! queued, "PT-03 none of the events while held acted after the rearming PLAY: 2.5 s, nothing taken, LOOP looping");
    }

    // ---- PT-03, a level held high through the rearming PLAY is not an event; PT-04 (PR-3): nothing else rearms
    {
        Graph m;
        m.connect (kRoomHitsTrigOut, pi);
        Rig h (m);
        h.capture (1.0f);
        h.e.panic();
        h.e.slicePush = 1.0f;
        h.run (0.1f);
        h.play();
        h.run (0.5f);
        const bool level = h.e.slicePassed == 0 && h.state() == State::playing;
        h.e.slicePush = 0.0f;
        h.run (0.03f);
        h.e.slicePush = 1.0f;
        h.run (0.03f);
        check (level && h.e.slicePassed == 1, "PT-03 a level held high while held, and through the rearming PLAY, passes nothing; its next rise passes");

        Rig k (m);
        k.capture (1.0f);
        const int before = k.starts();
        ++k.c.la[kLoopPlay];      // a PLAY made before PANIC, in its block: PANIC outranks it (the next block takes it as the baseline)
        k.e.panic();
        auto held = [&] (const char* what, auto act) { act(); k.push (3); const bool ok = k.e.slicePassed == 0; if (! ok) std::printf ("  (passed after %s)\n", what); return ok; };
        bool still = held ("a PLAY made before PANIC", [&] { k.step(); }) && k.starts() == before && k.state() == State::stopped;
        still = held ("a cable moved", [&] { Graph g2; g2.connect (kDriftBTrigOut, pi); g2.connect (kRoomLevelOut, kSpaceCutoffIn, 0.5f); g2.connect (kLocalAudioOut, kLoopAudioIn); g2.connect (kLoopAudioOut, kMasterAudioIn);
                                             PatchState s; s.graph = g2; apply (s, k.c); k.run (0.1f); }) && still;
        still = held ("a cable put back", [&] { Graph g3 = m; g3.connect (kLocalAudioOut, kLoopAudioIn); g3.connect (kLoopAudioOut, kMasterAudioIn); PatchState s; s.graph = g3; apply (s, k.c); k.run (0.1f); }) && still;
        still = held ("host automation", [&] { k.c.lp[kLoopSpeed] = 0.7f; k.c.p[kCouple] = 0.3f; k.c.dp[kDriftAMix] = 0.5f; k.run (0.1f); }) && still;
        still = held ("a host's reset", [&] { k.e.prepare (48000.0); k.run (0.1f); }) && still;
        const bool kept = k.e.looper().capturedFrames() > 0;
        still = held ("a restore", [&] { k.e.clearLoop(); k.e.clearHold(); k.run (0.1f); }) && still;
        still = held ("PLAY on an empty LOOP", [&] { k.play(); k.run (0.1f); }) && still;
        check (still && kept && k.starts() == before,
               "PT-04 after PANIC, each of these leaves the trigger held (three events after each, none passed): a PLAY made before PANIC in its block, a cable moved and put back, host automation, a host's reset (LOOP kept), "
               "a restore (LOOP emptied), PLAY on the empty LOOP (a new capture rearms since A70: PT-09)");
    }

    // ---- PT-09 (PR-2 as the owner widened it, A70): a deliberate new capture, completed by the user's CAPTURE and leaving a loop
    // playing, rearms the trigger. Starting it does not; events while it records are ignored and never act later; one ended
    // otherwise (CLEAR, PANIC, a retune: LD7, which automation can make) or a layer's end does not; PANIC outranks a CAPTURE
    // in its block, and holds again after a rearm. No PLAY is counted (PR-4's restart is the user's PLAY alone)
    {
        Graph m;
        m.connect (kRoomHitsTrigOut, pi);
        Rig a (m);
        a.capture (1.0f);
        a.e.panic();
        a.run (0.1f);
        const int starts = a.starts();
        ++a.c.la[kLoopCapture];      // a new capture starts
        a.run (0.2f);
        a.push (3);
        const bool startHeld = a.state() == State::capturing && a.e.slicePassed == 0;
        ++a.c.la[kLoopCapture];      // the user's CAPTURE completes it: LOOP plays it (N2)
        a.step();
        const bool plays = a.state() == State::playing && a.e.looper().capturedFrames() > 0;
        a.run (1.5f);
        const bool none = a.e.slicePassed == 0 && a.state() == State::playing;      // nothing queued: a one-shot would have stopped it
        a.push (1);
        const bool rearmed = a.e.slicePassed == 1 && a.starts() == starts;
        check (startHeld && plays && none && rearmed,
               "PT-09 after PANIC: a new capture started holds (three events while it records, none passed); the user's CAPTURE completing it leaves LOOP PLAYING, nothing queued for 1.5 s, "
               "then the next event is taken; no PLAY counted");
        a.e.panic();
        a.push (3);
        check (a.e.slicePassed == 1 && a.state() == State::stopped, "PT-09 PANIC after a capture rearmed it: held again (three events, none passed), LOOP STOPPED");

        auto after = [&] (const char* what, auto act)      // a loop, PANIC, a new capture started, then `act`; three events
        {
            Rig r (m);
            r.capture (1.0f);
            r.e.panic();
            r.run (0.1f);
            ++r.c.la[kLoopCapture];
            r.run (0.3f);
            act (r);
            r.run (0.1f);
            r.push (3);
            const bool ok = r.e.slicePassed == 0 && r.starts() == 0;
            if (! ok) std::printf ("  (passed after %s: LOOP %d)\n", what, (int) r.state());
            return ok;
        };
        bool held = after ("CLEAR", [] (Rig& r) { ++r.c.la[kLoopClear]; r.step(); });
        held = after ("PANIC", [] (Rig& r) { r.e.panic(); }) && held;
        held = after ("CAPTURE in PANIC's block", [] (Rig& r) { ++r.c.la[kLoopCapture]; r.e.panic(); r.step(); }) && held;
        held = after ("a retune (LD7: it plays)", [] (Rig& r) { ++r.c.request; r.step(); }) && held;
        Rig y (m);
        y.capture (1.0f);
        y.e.panic();
        y.run (0.1f);
        y.c.loopOverdub = 1;
        ++y.c.la[kLoopCapture];      // a layer over the kept loop: it plays while it records
        y.run (0.3f);
        const bool layering = y.state() == State::overdubbing;
        ++y.c.la[kLoopCapture];
        y.run (0.1f);
        y.push (3);
        const bool layered = layering && y.state() == State::playing && y.e.slicePassed == 0;
        y.play();      // PLAY that stops LOOP
        y.push (3);
        const bool stopped = y.state() == State::stopped && y.e.slicePassed == 0;
        y.play();
        y.run (0.1f);
        y.push (1);
        check (held && layered && stopped && y.e.slicePassed == 1 && y.starts() == 1,
               "PT-09 these leave it held: a capture after PANIC ended by CLEAR (EMPTY), by PANIC (kept, STOPPED), by a CAPTURE in PANIC's block (PANIC outranks it), by a retune (LD7: it plays); "
               "a layer completed after PANIC (OVERDUB on: it plays), then PLAY that stops LOOP; then PLAY that restarts it rearms");
    }

    // ---- PT-08: PANIC during a capture or a layer keeps what was written (IR8); no event acts until PLAY
    {
        Graph m;
        m.connect (kRoomHitsTrigOut, pi);
        Rig c (m);
        ++c.c.la[kLoopCapture];
        c.run (0.5f);
        c.e.panic();
        const size_t frames = c.e.looper().capturedFrames();
        c.silent = true;
        c.push (3);
        const bool capture = frames > 0 && c.e.looper().capturedFrames() == frames && c.state() == State::stopped && c.e.slicePassed == 0 && c.silent;
        Rig o (m);
        o.capture (1.0f);
        o.c.loopOverdub = 1;
        ++o.c.la[kLoopCapture];
        o.run (0.3f);
        const bool layering = o.state() == State::overdubbing;
        o.e.panic();
        o.silent = true;
        o.push (3);
        const bool layer = layering && o.state() == State::stopped && o.e.slicePassed == 0 && o.silent;
        c.play(); o.play();
        c.push (1); o.push (1);
        check (capture && layer && c.e.slicePassed == 1 && o.e.slicePassed == 1,
               "PT-08 PANIC during a capture (" + std::to_string (frames) + " frames kept) and during a layer: STOPPED, silent, three events taken by neither; after PLAY, the next is taken");
    }
}

// PT-06, the sample-and-hold's form (PR-4, D21, A67; DRIFT's form comes with DRIFT): STRIKE fed by the S&H. PANIC holds
// STRIKE's plucks: the S&H's value, kept through PANIC, rises again into STRIKE as its input recovers, and new samples
// rise into it, and neither plucks. Not queued: the user's restart of a source (here, Controls::strikeHeld, which the
// instrument clears for it) plucks nothing by itself; the next rise plucks
static void strikeHeldByPanic()
{
    std::printf ("PT-06 STRIKE fed by the sample-and-hold, held by PANIC until a source is restarted (D21, A67)\n");
    Graph g;
    g.connect (kRoomHitsTrigOut, kShTriggerIn);
    g.connect (kRoomLevelOut, kShSignalIn);
    g.connect (kShHoldOut, kResExciteIn);
    Engine e;
    e.prepare (48000.0);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.p[kCouple] = 1.0f;
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;      // as the instrument plays
    PatchState s;
    s.graph = g;
    apply (s, c);
    float zero[64] = {}, l[64], r[64];
    auto run = [&] (float seconds, float level, float activity)
    {
        c.room.level = level; c.room.activity = activity;
        for (int b = 0; b < (int) (seconds * 48000.0f / 64.0f); ++b) e.process (zero, zero, zero, l, r, 64, c);
    };
    auto sample = [&] (float level) { run (0.15f, level, 0.0f); run (0.15f, level, 0.5f); };      // HITS down and up: the S&H takes `level`
    sample (0.1f);
    sample (0.8f);
    const int before = e.resonator().hits;
    e.panic();
    c.strikeHeld = true;         // as the instrument's PANIC sets it
    run (0.5f, 0.8f, 0.5f);      // the value kept, 0.8, back into STRIKE from 0
    sample (0.1f);
    sample (0.8f);               // and a new rise
    const int held = e.resonator().hits;
    c.strikeHeld = false;        // as the instrument clears it when the user restarts a source
    run (0.3f, 0.8f, 0.5f);
    const int restarted = e.resonator().hits;
    sample (0.1f);
    sample (0.8f);
    check (before == 1 && held == before && restarted == held && e.resonator().hits == held + 1,
           "PT-06 (the S&H) a rise into STRIKE plucks (" + std::to_string (before) + "); after PANIC, the value kept and a new rise pluck nothing (" + std::to_string (held - before)
               + "); a source restarted plucks nothing by itself (" + std::to_string (restarted - held) + "), and the next rise plucks (" + std::to_string (e.resonator().hits - restarted) + ")");
}

// RT-27 (A48, section 15.2): the trigger type, and its detector, STRIKE's: a rise through 0.35 after the signal has been
// below 0.2, at least 80 ms after the previous one, at the control rate. No trigger port exists yet.
static void triggerType()
{
    std::printf ("RT-27 the trigger type (A48)\n");
    check (PortType::Trigger != PortType::Audio && PortType::Trigger != PortType::CV, "a third port type");
    const float step = (float) Engine::kControlInterval / 48000.0f;      // one control interval at 48 kHz
    TriggerDetector d;
    auto run = [&] (float x, int n) { int k = 0; for (int i = 0; i < n; ++i) k += d.process (x, step) ? 1 : 0; return k; };
    check (run (0.0f, 10) == 0 && run (0.34f, 10) == 0, "nothing below 0.35");
    check (run (0.35f, 1) == 1, "a rise through 0.35: a trigger, the first at once");
    check (run (0.9f, 600) == 0, "held high for 200 ms: still the one trigger");
    check (run (0.25f, 300) == 0 && run (0.5f, 1) == 0, "down to 0.25 and up again: not re-armed above 0.2");
    check (run (0.1f, 1) == 0 && run (0.5f, 1) == 1, "below 0.2, then up: the next trigger");
    {
        TriggerDetector h;
        std::vector<int> at;
        for (int i = 0; i < 6000; ++i) if (h.process ((i & 1) == 0 ? 0.5f : 0.1f, step)) at.push_back (i);      // up and down every interval, 2 s
        bool spaced = at.size() >= 20;
        for (size_t k = 1; k < at.size(); ++k) spaced = spaced && (float) (at[k] - at[k - 1]) * step >= 0.08f - 1.0e-6f && (float) (at[k] - at[k - 1]) * step <= 0.08f + 3.0f * step;
        check (spaced, "rising every interval: one trigger each 80 ms, as soon as the hold-off ends (" + std::to_string (at.size()) + " in 2 s)");
    }
    {
        TriggerDetector g;
        check (! g.process (0.5f, step, false) && g.process (0.5f, step, true), "a rise not allowed passes unheard, and leaves it armed (STRIKE's COUPLE)");
        check (! g.process (0.1f, step) && ! g.process (0.5f, step), "within 80 ms of a trigger: nothing");
        g.reset();
        check (g.process (0.5f, step), "reset: armed, no hold-off");
    }
}

static void stage1()      // A48 (section 15.2)
{
    orderIndependence();
    wideMasks();
    triggerType();
}

// ---- Stage 2 (section 16, A51): every connection a cable. Written before the engine (the RED tests, section 16.4), in
// what the engine is to offer: the explicit patch (PatchState, migrate, legacyInstrument, newPatch, wildbandPatch, apply),
// DISSOLVE B, REFERENCE, VOICE WET and VOICE BLEND's WET, each processor's own switch, and Engine::running
struct Proc { const char* name; int node, in, out; };
static const Proc kProcs[] = {
    { "LOOP", kNodeLoop, kLoopAudioIn, kLoopAudioOut }, { "KORUPT", kNodeKorupt, kKoruptAudioIn, kKoruptMixedOut },
    { "DISSOLVE A", kNodeDissolve, kDissolveAudioIn, kDissolveAudioOut }, { "DISSOLVE B", kNodeDissolveB, kDissolveBAudioIn, kDissolveBAudioOut },
    { "RESONATOR", kNodeRings, kRingsAudioIn, kRingsAudioOut }, { "REFERENCE", kNodeReference, kReferenceAudioIn, kReferenceAudioOut },
    { "FILTER", kNodeFilter, kFilterAudioIn, kFilterAudioOut }, { "DELAY", kNodeDelay, kDelayAudioIn, kDelayAudioOut },
    { "REVERB", kNodeReverb, kReverbAudioIn, kReverbAudioOut }, { "VOICE WET", kNodeVoiceWet, kVoiceWetEngineIn, kVoiceWetAudioOut },
    { "VOICE BLEND", kNodeVoice, kResAudioIn, kResAudioOut } };
/** Every switch on: nothing bypassed. (A switch never makes a module run where no cable hears it) */
static void allOn (Controls& c) { c.korupt = 1; c.dissolveA = 1; c.dissolveB = 1; c.reference = 1; c.spaceOn = { 1, 1, 1 }; }
static std::string atRate (double fs) { return " at " + decimals (fs / 1000.0, 1) + " kHz"; }
static bool ranAny (const std::vector<char>& r, size_t from = 0) { for (size_t i = from; i < r.size(); ++i) if (r[i] != 0) return true; return false; }
static std::vector<int> audioOutputs() { std::vector<int> v; for (int p = 0; p < kFirstCvOut; ++p) v.push_back (p); return v; }
static bool isSource (int output) { return output == kRadioAudioOut || output == kLocalAudioOut || output == kRoomAudioOut || output == kLoopAudioOut; }
/** RT-33's second patch: P's own (LOCAL into it, its output into channel 2), and every other processor in one chain from
    the radio into channel 3 */
static Graph withOthers (const Proc& p)
{
    Graph g = wired ({ { kLocalAudioOut, p.in }, { p.out, kMixerIn2 }, { kMixerMixOut, kMasterAudioIn } });
    int from = kRadioAudioOut;
    for (const auto& q : kProcs)
        if (&q != &p)
        {
            if (g.connect (from, q.in) != ConnectError::None) check (false, std::string ("RT-33's chain refused at ") + q.name);
            from = q.out;
        }
    if (g.connect (from, kMixerIn3) != ConnectError::None) check (false, "RT-33's chain refused at channel 3");
    return g;
}

static void noHiddenPaths()
{
    std::printf ("RT-28 no hidden paths: an input with no cable hears exact zeros, every source sounding; a cable pulled leaves its others, then zeros (A51)\n");
    for (const double fs : kRates)
    {
        const size_t n = (size_t) fs;
        const auto sg = signals3 (n);
        {      // every processor heard through its output alone; every source sounding: the radio, LOCAL, MIC, LOOP capturing LOCAL and playing
            Rig s;
            s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc; s.micL = sg.ml; s.micR = sg.mr; s.presses = true;
            s.g = wired ({ { kLocalAudioOut, kLoopAudioIn },
                           { kLoopAudioOut, kMixerIn1 }, { kKoruptMixedOut, kMixerIn1 }, { kDissolveAudioOut, kMixerIn1 }, { kRingsAudioOut, kMixerIn1 },
                           { kFilterAudioOut, kMixerIn2 }, { kDelayAudioOut, kMixerIn2 }, { kReverbAudioOut, kMixerIn2 }, { kDissolveBAudioOut, kMixerIn2 },
                           { kReferenceAudioOut, kMixerIn3 }, { kVoiceWetAudioOut, kMixerIn3 }, { kResAudioOut, kMixerIn3 }, { kMixerMixOut, kMasterAudioIn } });
            s.set = [] (Controls& c) { allOn (c); c.mic = 1; };
            for (int in = kFirstInput; in < kNumPorts; ++in)
                if (ports[in].type == PortType::Audio && in != kLoopAudioIn && (in < kMixerIn1 || in > kMasterAudioIn)) s.ins.push_back (in);
            for (const auto& p : kProcs) s.nodes.push_back (p.node);
            s.outs = { kRadioAudioOut, kLocalAudioOut, kRoomAudioOut, kLoopAudioOut };
            const auto t = take (s, fs);
            std::string loud, idle;
            for (size_t k = 0; k < s.ins.size(); ++k) if (! zeros (t.in[2 * k]) || ! zeros (t.in[2 * k + 1])) loud += std::string (" ") + ports[s.ins[k]].id;
            for (size_t k = 0; k < s.nodes.size(); ++k) if (t.ran[k][n - 1] == 0) idle += std::string (" ") + kProcs[k].name;
            bool sources = true;
            for (size_t k = 0; k < s.outs.size(); ++k) sources = sources && sounds (tail (t.o[2 * k], n / 2));
            check (loud.empty() && idle.empty() && sources, "RT-28 every source sounding (the radio, LOCAL, MIC, LOOP playing), every processor heard by its output alone: each of its "
                   + std::to_string (s.ins.size()) + " uncabled audio inputs hears exact zeros, every processor running" + atRate (fs)
                   + (loud.empty() ? "" : "; heard:" + loud) + (idle.empty() ? "" : "; not running:" + idle) + (sources ? "" : "; a source silent"));
        }
        {      // KORUPT IN hears the radio and LOCAL; the radio pulled at 0.3 s, LOCAL at 0.6 s
            const size_t a = (size_t) (0.3 * fs), b = (size_t) (0.6 * fs), settle = (size_t) (0.012 * fs);      // RD10: 5 ms out, 5 ms in, on control ticks
            const Graph both = wired ({ { kRadioAudioOut, kKoruptAudioIn }, { kLocalAudioOut, kKoruptAudioIn }, { kKoruptMixedOut, kMixerIn1 }, { kMixerMixOut, kMasterAudioIn } });
            Graph one = both; one.disconnect (kRadioAudioOut, kKoruptAudioIn);
            Graph none = one; none.disconnect (kLocalAudioOut, kKoruptAudioIn);
            Rig s;
            s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc; s.g = both;
            s.set = [] (Controls& c) { c.korupt = 1; };
            s.at = [&] (size_t i, Controls& c, Engine&) { if (i == a) c.plan = RoutingPlan::fromGraph (one); if (i == b) c.plan = RoutingPlan::fromGraph (none); };
            s.outs = { kLocalAudioOut }; s.ins = { kKoruptAudioIn };
            const auto t = take (s, fs);
            bool only = true;
            for (size_t i = a + settle; i < b; ++i) only = only && t.in[0][i] == t.o[0][i] && t.in[1][i] == t.o[1][i];
            check (only && sounds (Buf (t.o[0].begin() + (std::ptrdiff_t) a, t.o[0].begin() + (std::ptrdiff_t) b)) && differ (Buf (t.in[0].begin(), t.in[0].begin() + (std::ptrdiff_t) a), Buf (t.o[0].begin(), t.o[0].begin() + (std::ptrdiff_t) a)) > 0
                   && zeros (t.in[0], b + settle) && zeros (t.in[1], b + settle),
                   "RT-28 KORUPT IN hearing the radio and LOCAL: the radio pulled, from 12 ms it hears LOCAL's output exactly; LOCAL pulled, exact zeros" + atRate (fs));
        }
    }
}

static void clearAll()
{
    std::printf ("RT-29 Clear all cables: exact silence at the master and every processor's output; the sources' outputs carry their signals (A51)\n");
    for (const double fs : kRates)
    {
        const size_t n = (size_t) (2.6 * fs), cap = (size_t) (0.05 * fs), play = (size_t) (0.3 * fs), clear = (size_t) (0.5 * fs), from = (size_t) (0.55 * fs);
        const auto sg = signals3 (n);
        Rig s;
        s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc; s.micL = sg.ml; s.micR = sg.mr;
        s.g = wired ({ { kLocalAudioOut, kLoopAudioIn }, { kLoopAudioOut, kMixerIn1 }, { kMixerMixOut, kMasterAudioIn } });
        s.set = [] (Controls& c) { allOn (c); c.mic = 1; };
        s.at = [=] (size_t i, Controls& c, Engine&) { if (i == cap || i == play) ++c.la[kLoopCapture]; if (i == clear) c.plan = RoutingPlan::fromGraph (Graph {}); };
        s.outs = audioOutputs();
        for (const auto& p : kProcs) if (p.node != kNodeLoop) s.nodes.push_back (p.node);
        const auto t = take (s, fs);
        std::string loud, quiet, busy;
        for (size_t k = 0; k < s.outs.size(); ++k)
        {
            const bool silent = zeros (t.o[2 * k], from) && zeros (t.o[2 * k + 1], from);
            if (isSource (s.outs[k]) ? ! sounds (tail (t.o[2 * k], from)) : ! silent) (isSource (s.outs[k]) ? quiet : loud) += std::string (" ") + ports[s.outs[k]].id;
        }
        for (size_t k = 0; k < s.nodes.size(); ++k) if (ranAny (t.ran[k], from)) busy += std::string (" ") + std::to_string (s.nodes[k]);
        const bool before = sounds (Buf (t.l.begin() + (std::ptrdiff_t) play, t.l.begin() + (std::ptrdiff_t) clear));
        check (before && zeros (t.l, from) && zeros (t.r, from) && loud.empty() && quiet.empty() && busy.empty(),
               "RT-29 LOOP playing into the master, then Clear: from 50 ms on, for 2 s, the master and every non-source output exact zeros, no processor running; "
               "the radio, LOCAL, MIC and LOOP still carrying their signals" + atRate (fs) + (before ? "" : "; no sound before")
               + (loud.empty() ? "" : "; not silent:" + loud) + (quiet.empty() ? "" : "; a source silent:" + quiet) + (busy.empty() ? "" : "; running (nodes):" + busy));
    }
}

static void newPatchSounds()
{
    std::printf ("RT-31 the New patch (provisional, LOCAL-based, EXPLICIT-PATCHING.md section 9.2) sounds (A51)\n");
    const auto s = newPatch();
    const Cable six[] = { { kLocalAudioOut, kRingsAudioIn }, { kRingsAudioOut, kVoiceWetEngineIn }, { kVoiceWetAudioOut, kVoiceBlendWetIn },
                          { kLocalAudioOut, kResAudioIn }, { kResAudioOut, kMixerIn1 }, { kMixerMixOut, kMasterAudioIn } };
    bool exact = s.graph.size() == 6;
    for (const auto& k : six) exact = exact && s.graph.contains (k.from, k.to);
    check (exact, "RT-31 its cables are section 9.2's six, exactly (" + std::to_string (s.graph.size()) + ")");
    const double fs = 48000.0;
    const size_t n = (size_t) (2.0 * fs), w = (size_t) (0.1 * fs);
    Rig r;
    r.radioL.assign (n, 0.0f); r.radioR.assign (n, 0.0f); r.local.resize (n);      // RECEIVE unauthorized: the radio silent; MIC off
    TestSource test;
    test.prepare (fs);
    for (auto& x : r.local) x = test.next();
    r.g = s.graph;
    r.set = [s] (Controls& c) { apply (s, c); };
    const auto t = take (r, fs);
    bool loud = true, finite = true;
    float peak = 0.0f;
    double quietest = 1.0e9;
    for (size_t at = w; at + w <= n; at += w)
    {
        double e = 0.0;
        for (size_t i = at; i < at + w; ++i) e += (double) t.l[i] * t.l[i] + (double) t.r[i] * t.r[i];
        const double rms = std::sqrt (e / (2.0 * (double) w));
        quietest = std::min (quietest, rms);
        loud = loud && rms > 1.0e-3;
    }
    for (size_t i = 0; i < n; ++i) { finite = finite && std::isfinite (t.l[i]) && std::isfinite (t.r[i]); peak = std::max ({ peak, std::abs (t.l[i]), std::abs (t.r[i]) }); }
    check (loud && finite && peak <= Engine::kCeiling, "RT-31 LOCAL playing, the radio silent, MIC off: every 100 ms from 100 ms to 2 s above -60 dBFS RMS (quietest "
           + decimals (20.0 * std::log10 (quietest + 1.0e-30), 1) + " dBFS), finite, never above the ceiling (peak " + decimals (peak, 3) + ")");
}

static void independentModules()
{
    std::printf ("RT-33 independent module routing: a module's output depends only on its own inputs, controls and state; it runs only where a cable hears it (A51)\n");
    const double fs = 48000.0;
    const size_t n = (size_t) (1.5 * fs);
    const auto sg = signals3 (n);
    for (const auto& p : kProcs)
    {
        auto render = [&] (const Graph& g, bool presses) {
            Rig s;
            s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc; s.g = g; s.presses = presses;
            s.set = [] (Controls& c) { allOn (c); c.mx[kMixMute3] = 1.0f; c.mx[kMixMute4] = 1.0f; };
            s.outs = { p.out };
            for (const auto& q : kProcs) s.nodes.push_back (q.node);
            return take (s, fs);
        };
        const auto alone = render (wired ({ { kLocalAudioOut, p.in }, { p.out, kMixerIn2 }, { kMixerMixOut, kMasterAudioIn } }), p.node == kNodeLoop);
        const auto others = render (withOthers (p), true);
        std::string idle;
        bool ran = false;
        for (size_t k = 0; k < std::size (kProcs); ++k)
        {
            if (kProcs[k].node == p.node) ran = ranAny (alone.ran[k]);
            else if (ranAny (alone.ran[k])) idle += std::string (" ") + kProcs[k].name;
        }
        check (ran && idle.empty(), std::string ("RT-33 ") + p.name + " cabled alone: it runs; every uncabled module never does" + (idle.empty() ? "" : " (ran:" + idle + ")"));
        check (sounds (alone.o[0]) && same (alone.o[0], others.o[0]) && same (alone.o[1], others.o[1]) && same (alone.l, others.l) && same (alone.r, others.r),
               std::string ("RT-33 ") + p.name + " on LOCAL: its output and the master the same, sample for sample, with every other module chained from the radio into a muted channel ("
               + std::to_string (differ (alone.o[0], others.o[0]) + differ (alone.l, others.l)) + " samples differ)");
    }
}

static void fanInOut()
{
    std::printf ("RT-34 multiple inputs and fan-out (RD7): up to four cables summed, a fifth refused; one output into four inputs (A51)\n");
    const double fs = 48000.0;
    const size_t n = (size_t) fs, from = (size_t) (0.6 * fs);
    const auto sg = signals3 (n);
    const int src[4] = { kRadioAudioOut, kLocalAudioOut, kRoomAudioOut, kLoopAudioOut };
    for (int k = 2; k <= 4; ++k)
    {
        Graph g = wired ({ { kRadioAudioOut, kLoopAudioIn }, { kKoruptMixedOut, kMixerIn1 }, { kMixerMixOut, kMasterAudioIn } });
        bool taken = true;
        for (int j = 0; j < k; ++j) taken = taken && g.connect (src[j], kKoruptAudioIn) == ConnectError::None;
        Rig s;
        s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc; s.micL = sg.ml; s.micR = sg.mr; s.presses = true; s.g = g;
        s.set = [] (Controls& c) { allOn (c); c.mic = 1; };
        s.outs.assign (src, src + 4); s.ins = { kKoruptAudioIn };
        const auto t = take (s, fs);
        bool sum = true, each = true;
        for (size_t i = 0; i < n; ++i)
            for (int sd = 0; sd < 2; ++sd)
            {
                float x = t.o[(size_t) sd][i];
                for (int j = 1; j < k; ++j) x += t.o[(size_t) (2 * j + sd)][i];
                sum = sum && t.in[(size_t) sd][i] == x;
            }
        for (int j = 0; j < k; ++j) each = each && sounds (tail (t.o[(size_t) (2 * j)], from));
        check (taken && sum && each, "RT-34 " + std::to_string (k) + " cables into KORUPT IN (the radio, LOCAL, MIC, LOOP's playback): it hears their sum, exactly, every sample");
        if (k == 4) check (g.connect (kDissolveAudioOut, kKoruptAudioIn) == ConnectError::FanIn, "RT-34 a fifth refused (FanIn)");
    }
    Rig s;
    s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc;
    s.g = wired ({ { kRadioAudioOut, kKoruptAudioIn }, { kRadioAudioOut, kDissolveAudioIn }, { kRadioAudioOut, kReferenceAudioIn }, { kRadioAudioOut, kFilterAudioIn },
                   { kKoruptMixedOut, kMixerIn1 }, { kDissolveAudioOut, kMixerIn1 }, { kReferenceAudioOut, kMixerIn2 }, { kFilterAudioOut, kMixerIn2 }, { kMixerMixOut, kMasterAudioIn } });
    s.set = allOn;
    s.outs = { kRadioAudioOut }; s.ins = { kKoruptAudioIn, kDissolveAudioIn, kReferenceAudioIn, kFilterAudioIn };
    const auto t = take (s, fs);
    bool same4 = sounds (t.o[0]);
    for (size_t k = 0; k < 4; ++k) same4 = same4 && same (t.in[2 * k], t.o[0]) && same (t.in[2 * k + 1], t.o[1]);
    check (same4, "RT-34 the radio into KORUPT, DISSOLVE A, REFERENCE and FILTER: each hears the radio's output, sample for sample");
}

struct Switched { const char* name; int node, in, out; void (*set) (Controls&, int); };
static const Switched kSwitched[] = {
    { "KORUPT", kNodeKorupt, kKoruptAudioIn, kKoruptMixedOut, [] (Controls& c, int on) { c.korupt = on; } },
    { "DISSOLVE A", kNodeDissolve, kDissolveAudioIn, kDissolveAudioOut, [] (Controls& c, int on) { c.dissolveA = on; } },
    { "DISSOLVE B", kNodeDissolveB, kDissolveBAudioIn, kDissolveBAudioOut, [] (Controls& c, int on) { c.dissolveB = on; } },
    { "FILTER", kNodeFilter, kFilterAudioIn, kFilterAudioOut, [] (Controls& c, int on) { c.spaceOn[0] = on; } },
    { "DELAY", kNodeDelay, kDelayAudioIn, kDelayAudioOut, [] (Controls& c, int on) { c.spaceOn[1] = on; } },
    { "REVERB", kNodeReverb, kReverbAudioIn, kReverbAudioOut, [] (Controls& c, int on) { c.spaceOn[2] = on; } },
    { "REFERENCE", kNodeReference, kReferenceAudioIn, kReferenceAudioOut, [] (Controls& c, int on) { c.reference = on; } } };

static void bypasses()
{
    std::printf ("RT-35 bypass and switching (D3, D5): bypassed, the main output is the input in stereo, the generated outputs nothing, the DSP not running (A51)\n");
    for (const double fs : kRates)
    {
        const size_t n = (size_t) (0.5 * fs);
        const auto sg = signals3 (n);
        for (const auto& m : kSwitched)
        {
            Rig s;
            s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc;
            s.g = wired ({ { kRadioAudioOut, m.in }, { m.out, kMixerIn1 }, { kMixerMixOut, kMasterAudioIn } });
            s.set = [&m] (Controls& c) { allOn (c); m.set (c, 0); };
            s.outs = { m.out }; s.ins = { m.in }; s.nodes = { m.node };
            if (m.node == kNodeKorupt) for (const int o : { kKoruptSquareOut, kKoruptOscillatorOut, kKoruptSubharmonicOut, kKoruptLockOut, kKoruptTrackingOut, kKoruptGlitchOut }) s.outs.push_back (o);
            const auto t = take (s, fs);
            bool generated = true;
            for (size_t k = 2; k < t.o.size(); ++k) generated = generated && zeros (t.o[k]);
            check (same (t.o[0], t.in[0]) && same (t.o[1], t.in[1]) && ! same (t.in[0], t.in[1]) && sounds (t.o[0]) && generated && ! ranAny (t.ran[0]),
                   std::string ("RT-35 ") + m.name + " bypassed, the radio (left != right) into it: its output is its input on both sides, sample for sample, its DSP never running"
                   + (m.node == kNodeKorupt ? "; SQUARE, OSC, SUB, LOCK, TRACKING and GLITCH exact zeros" : "") + atRate (fs)
                   + " (" + std::to_string (differ (t.o[0], t.in[0]) + differ (t.o[1], t.in[1])) + " samples differ)");
        }
    }
    const double fs = 48000.0;
    const size_t n = (size_t) (2.0 * fs), on = (size_t) (0.5 * fs), off = (size_t) (1.5 * fs);
    Buf sine1k (n);
    for (size_t i = 0; i < n; ++i) sine1k[i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 1000.0 * (double) i / fs);
    for (const auto& m : kSwitched)
    {
        Rig s;
        s.radioL = sine1k; s.radioR = sine1k; s.local = Buf (n, 0.0f);
        s.g = wired ({ { kRadioAudioOut, m.in }, { m.out, kMixerIn1 }, { kMixerMixOut, kMasterAudioIn } });
        s.set = [&m] (Controls& c) { allOn (c); m.set (c, 0); };
        s.at = [&m, on, off] (size_t i, Controls& c, Engine&) { if (i == on) m.set (c, 1); if (i == off) m.set (c, 0); };
        const auto t = take (s, fs);
        std::string a, b;
        const bool ok = switchClean (t.l, on, fs, a) && switchClean (t.l, off, fs, b);
        check (ok, std::string ("RT-35 ") + m.name + " switched on and off, 1 kHz at 0.5: RT-08's bounds (on: " + a + "; off: " + b + ")");
    }
}

static void loopsRefused()
{
    std::printf ("RT-36 feedback over the new graph: every two- and three-module loop refused, but through LOOP IN (A51)\n");
    struct M { int node, in, out; };
    std::vector<M> mods;
    for (int node = 0; node < kNumNodes; ++node)
    {
        int in = -1, out = -1;
        for (int p = 0; p < kNumPorts; ++p)
            if (ports[p].node == node && ports[p].type == PortType::Audio)
            {
                if (ports[p].direction == PortDirection::Input) { if (in < 0) in = p; }
                else if (out < 0) out = p;
            }
        if (in >= 0 && out >= 0) mods.push_back ({ node, in, out });
    }
    bool covers = true;
    for (const int need : { (int) kNodeDissolveB, (int) kNodeReference, (int) kNodeVoiceWet, (int) kNodeVoice })
        covers = covers && std::any_of (mods.begin(), mods.end(), [need] (const M& m) { return m.node == need; });
    int pairs = 0, triples = 0, wrong = 0;
    std::string first;
    auto judge = [&] (bool ok, ConnectError e, bool viaLoop, const std::string& what) {
        if (ok && e == (viaLoop ? ConnectError::None : ConnectError::Cycle)) return;
        if (wrong++ == 0) first = "; first: " + what;
    };
    for (const auto& a : mods)
        for (const auto& b : mods)
        {
            if (b.node == a.node) continue;
            Graph g;
            const bool ok = g.connect (a.out, b.in) == ConnectError::None;
            const bool via = a.in == kLoopAudioIn || b.in == kLoopAudioIn;
            ++pairs;
            judge (ok, g.check (b.out, a.in), via, std::string (ports[a.out].id) + " -> " + ports[b.in].id + " -> back");
            for (const auto& c : mods)
            {
                if (c.node == a.node || c.node == b.node) continue;
                Graph h = g;
                const bool ok3 = ok && h.connect (b.out, c.in) == ConnectError::None;
                ++triples;
                judge (ok3, h.check (c.out, a.in), via || c.in == kLoopAudioIn, std::string (ports[a.out].id) + " -> " + ports[b.in].id + " -> " + ports[c.in].id + " -> back");
            }
        }
    check (covers && pairs > 0 && wrong == 0, "RT-36 over " + std::to_string (mods.size()) + " modules, DISSOLVE B, REFERENCE, VOICE WET and VOICE BLEND among them: "
           + std::to_string (pairs) + " two-module and " + std::to_string (triples) + " three-module loops, each refused unless through LOOP IN (" + std::to_string (wrong) + " not" + first + ")");
}

static void loopThroughDissolveB()
{
    std::printf ("RT-36 a LOOP loop through DISSOLVE B and VOICE BLEND: block independence from 32 to 4096 samples, then RT-07's development criteria (A51)\n");
    const double fs = 48000.0;
    const size_t every = 73728, n = 8 * every;      // presses every 1.536 s, at multiples of 4096 samples
    Buf radio (n, 0.0f), local (n, 0.0f);
    TestSource a;
    a.prepare (fs * 0.73);
    for (size_t i = 0; i < n / 2; ++i) radio[i] = 1.6f * a.next();
    auto render = [&] (size_t block) {
        Engine e;
        e.prepare (fs);
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        c.plan = RoutingPlan::fromGraph (rt36Loop (true));
        c.dissolveB = 1;
        Buf out (4 * n);
        size_t s = 0;
        e.eachSample = [&] (const Engine& en) { out[4 * s] = en.output (kLoopAudioOut, 0); out[4 * s + 1] = en.output (kLoopAudioOut, 1); ++s; };
        Buf l (block), r (block);
        for (size_t i = 0; i < n; i += block)
        {
            if (i % every == 0 && i > 0) ++c.la[kLoopCapture];
            const size_t m = std::min (block, n - i);
            const size_t at = s;
            e.process (&radio[i], &radio[i], &local[i], l.data(), r.data(), (int) m, c);
            for (size_t j = 0; j < m; ++j) { out[4 * (at + j) + 2] = l[j]; out[4 * (at + j) + 3] = r[j]; }
        }
        return out;
    };
    const auto small = render (32), large = render (4096);
    check (small == large && sounds (small), "RT-36 the loop's playback and the master the same, sample for sample, in blocks of 32 and of 4096 ("
           + std::to_string (differ (small, large)) + " values differ)");
    regeneration ({ "RT-36: a LOOP loop through DISSOLVE B and VOICE BLEND, the fixture at 1.6", 0.73, 1.6f, false, -1.0f, 1.0f, 0.0f, 2 });
}

static void twoDissolves()
{
    std::printf ("RT-37 DISSOLVE A and B: independent state, and the panel's macro mappings (A51)\n");
    const double fs = 48000.0;
    const size_t n = (size_t) (2.0 * fs), at = (size_t) (0.5 * fs);
    const auto sg = signals3 (n);
    auto render = [&] (bool withA, bool withB, std::function<void (size_t, Controls&, Engine&)> when, std::function<void (Controls&)> set, bool strike = false) {
        Rig s;
        s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc;
        s.g = wired ({ { kMixerMixOut, kMasterAudioIn } });
        if (withA) { s.g.connect (kRadioAudioOut, kDissolveAudioIn); s.g.connect (kDissolveAudioOut, kMixerIn1); }
        if (withB) { s.g.connect (kLocalAudioOut, kDissolveBAudioIn); s.g.connect (kDissolveBAudioOut, kMixerIn2); }
        if (strike) s.g.connect (kRadioActivityOut, kResExciteIn);
        s.set = [set] (Controls& c) { c.dissolveA = 1; c.dissolveB = 1; if (set) set (c); };
        s.at = std::move (when);
        s.outs = { kDissolveAudioOut, kDissolveBAudioOut };
        return take (s, fs);
    };
    const auto both = render (true, true, nullptr, nullptr), aAlone = render (true, false, nullptr, nullptr), bAlone = render (false, true, nullptr, nullptr);
    check (sounds (aAlone.o[0]) && same (both.o[0], aAlone.o[0]) && same (both.o[1], aAlone.o[1]), "RT-37 A on the radio: its output the same, sample for sample, with B on LOCAL or uncabled");
    check (sounds (bAlone.o[2]) && same (both.o[2], bAlone.o[2]) && same (both.o[3], bAlone.o[3]), "RT-37 B on LOCAL: its output the same, sample for sample, with A on the radio or uncabled");
    const auto bOff = render (true, true, [at] (size_t i, Controls& c, Engine&) { if (i == at) c.dissolveB = 0; }, nullptr);
    const auto aOff = render (true, true, [at] (size_t i, Controls& c, Engine&) { if (i == at) c.dissolveA = 0; }, nullptr);
    check (same (bOff.o[0], aAlone.o[0]) && same (bOff.o[1], aAlone.o[1]), "RT-37 B bypassed at 0.5 s, its state cleared: A's samples unchanged");
    check (same (aOff.o[2], bAlone.o[2]) && same (aOff.o[3], bAlone.o[3]), "RT-37 A bypassed at 0.5 s, its state cleared: B's samples unchanged");
    const auto bStrike = render (false, true, nullptr, nullptr, true), aStrike = render (true, false, nullptr, nullptr, true);
    check (same (bStrike.o[2], bAlone.o[2]) && same (bStrike.o[3], bAlone.o[3]) && ! same (aStrike.o[0], aAlone.o[0]),
           "RT-37 B's drive is 1: a STRIKE cable (the radio's HITS) changes A's samples, whose drive follows the excitation, and not B's");
    const auto bFlat = render (false, true, nullptr, [] (Controls& c) { c.staging = 0; }), aFlat = render (true, false, nullptr, [] (Controls& c) { c.staging = 0; });
    check (! same (bFlat.o[2], bAlone.o[2]) && same (aFlat.o[0], aAlone.o[0]) && same (aFlat.o[1], aAlone.o[1]), "RT-37 B's knee follows the staging setting, A's does not");
}

static void alignment()
{
    std::printf ("RT-38 alignment (RD9, extended): RINGS, VOICE WET and VOICE BLEND align; their inputs and the mixer's wait the resonator's latency once (A51)\n");
    for (const double fs : kRates)
    {
        const size_t n = (size_t) (0.25 * fs), i0 = 1000;
        Buf impulse (n, 0.0f), zero (n, 0.0f);
        impulse[i0] = 1.0f;
        int late = 0;
        Buf heard;      // the last render's larger side, for the report (A56's matrix) and the main response's arrival (A57)
        auto first = [&] (const Graph& g, const std::function<void (Controls&)>& set, int excess = 0) {
            Rig s;
            s.radioL = zero; s.radioR = zero; s.local = impulse; s.g = g; s.set = set;
            if (excess > 0)      // the negative controls (A57): channel 2's input read `excess` samples later by the probe
                s.at = [excess] (size_t i, Controls&, Engine& e) {
                    if (i != 0) return;
                    auto line = std::make_shared<std::vector<std::pair<float, float>>> ((size_t) excess + 1, std::pair<float, float> { 0.0f, 0.0f });
                    auto at = std::make_shared<size_t> (0);
                    e.replace = [line, at] (int in, float& l, float& r) {
                        if (in != kMixerIn2) return;
                        auto& d = *line;
                        d[*at] = { l, r };
                        *at = (*at + 1) % d.size();
                        l = d[*at].first; r = d[*at].second;      // the oldest: `excess` samples ago
                    };
                };
            const auto t = take (s, fs);
            late = t.late;
            heard.assign (n, 0.0f);
            for (size_t i = 0; i < n; ++i) heard[i] = std::max (std::abs (t.l[i]), std::abs (t.r[i]));
            for (size_t i = 0; i < n; ++i) if (t.l[i] != 0.0f || t.r[i] != 0.0f) return (long) i - (long) i0;
            return -1L;
        };
        // The main response (A57, section 16.10): its arrival, the first sample within 20 dB of the peak, and the peak
        auto arrival = [&] { float peak = 0; for (const float x : heard) peak = std::max (peak, x);
                             for (size_t i = 0; i < n; ++i) if (heard[i] >= 0.1f * peak && peak > 0) return (long) i - (long) i0; return -1L; };
        auto peakAt = [&] { size_t top = 0; for (size_t i = 0; i < n; ++i) if (heard[i] > heard[top]) top = i; return (long) top - (long) i0; };
        const Cable master { kMixerMixOut, kMasterAudioIn };
        const Graph throughRings = wired ({ { kLocalAudioOut, kRingsAudioIn }, { kRingsAudioOut, kMixerIn2 }, master });
        const long rings = first (throughRings, nullptr);
        const long arrives = arrival(), top = peakAt();
        check (late > 0 && arrives == late && top < 2 * late, "RT-38 (A57) an impulse from LOCAL through the resonator into channel 2: the main response (the first sample within 20 dB "
               "of the peak) arrives " + std::to_string (arrives) + " samples later, exactly the latency (" + std::to_string (late) + "), and the peak at " + std::to_string (top)
               + ", before twice it" + atRate (fs));
        if (rings >= 0)
        {   // reported apart (A56's matrix; A57): pre-ringing, the first mathematically nonzero sample, is not the main response's arrival
            float peak = 0;
            for (const float x : heard) peak = std::max (peak, x);
            long within = -1;
            for (size_t i = 0; i < n && within < 0; ++i) if (heard[i] >= 1.0e-3f * peak) within = (long) i - (long) i0;
            std::printf ("  report  RT-38 through the resonator%s, pre-ringing: the first nonzero sample %ld samples later, %.1f dB under the peak; the first within 60 dB "
                         "of it %ld samples later; the main response %ld, the peak %ld (late %d)\n", atRate (fs).c_str(), rings,
                         20.0 * std::log10 ((heard[i0 + (size_t) rings] + 1e-30) / (peak + 1e-30)), within, arrives, top, late);
        }
        for (const int excess : { 1, late })
        {   // the negative controls (A57): a genuine excess delay, by one sample and by the latency (a double wait)
            first (throughRings, nullptr, excess);
            const long a = arrival(), p = peakAt();
            const bool passes = late > 0 && a == late && p < 2 * late;
            check (! passes && a == arrives + excess, "RT-38 (A57) negative control, channel 2 read " + std::to_string (excess) + " sample" + (excess == 1 ? "" : "s")
                   + " later by the probe: the main response arrives " + std::to_string (a) + " samples later (" + std::to_string (arrives) + " + " + std::to_string (excess)
                   + "), the peak at " + std::to_string (p) + ": " + (passes ? "NOT detected" : "detected") + atRate (fs));
        }
        struct Case { const char* name; Graph g; std::function<void (Controls&)> set; };
        const Case cases[] = {
            { "through DISSOLVE A at half (m 0.5) into VOICE WET's ENGINE (DISSOLVE instead)",
              wired ({ { kLocalAudioOut, kDissolveAudioIn }, { kDissolveAudioOut, kVoiceWetEngineIn }, { kVoiceWetAudioOut, kMixerIn2 }, master }), [] (Controls& c) { c.dissolveA = 1; c.wetA = 0.5f; } },
            { "through REFERENCE alone into VOICE WET's REFERENCE, MODE at REFERENCE",
              wired ({ { kLocalAudioOut, kReferenceAudioIn }, { kReferenceAudioOut, kVoiceWetReferenceIn }, { kVoiceWetAudioOut, kMixerIn2 }, master }), [] (Controls& c) { c.mode = Mode::Reference; } },
            { "into VOICE WET's ENGINE, no resonator", wired ({ { kLocalAudioOut, kVoiceWetEngineIn }, { kVoiceWetAudioOut, kMixerIn2 }, master }), nullptr },
            { "into VOICE WET, then VOICE BLEND's WET", wired ({ { kLocalAudioOut, kVoiceWetEngineIn }, { kVoiceWetAudioOut, kVoiceBlendWetIn }, { kResAudioOut, kMixerIn2 }, master }), nullptr },
            { "into VOICE BLEND's DRY", wired ({ { kLocalAudioOut, kResAudioIn }, { kResAudioOut, kMixerIn2 }, master }), nullptr },
            { "straight into channel 2", wired ({ { kLocalAudioOut, kMixerIn2 }, master }), nullptr } };
        for (const auto& k : cases)
        {
            const long d = first (k.g, k.set);
            check (d == late, std::string ("RT-38 an impulse from LOCAL ") + k.name + ": first heard " + std::to_string (d) + " samples later, exactly the latency ("
                   + std::to_string (late) + ")" + atRate (fs));
        }
    }
}

/** RD12 at 12 (A58, the owner's R3 decision; section 16.10): an audio cable's read is limited to +-12, a CV or trigger
    cable's to +-4, and a non-finite sample reads 0 at any limit */
static void rd12Limit()
{
    std::printf ("RD12: a cable's read (A58)\n");
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    check (Engine::kAudioCableLimit == 12.0f && Engine::cableLimit == 12.0f, "RD12 (A58): the limit on an audio cable's read is 12, in the product and by default in the probe");
    check (Engine::cable (9.0f, true) == 9.0f && Engine::cable (-11.5f, true) == -11.5f && Engine::cable (20.0f, true) == 12.0f && Engine::cable (-20.0f, true) == -12.0f,
           "RD12 (A58): an audio cable reads 9 and -11.5 as they are, 20 and -20 as 12 and -12");
    check (Engine::cable (9.0f, false) == 4.0f && Engine::cable (-9.0f, false) == -4.0f && Engine::cable (3.5f, false) == 3.5f,
           "RD12 (A58): a CV or trigger cable keeps the limit of 4");
    check (Engine::cable (nan, true) == 0.0f && Engine::cable (inf, true) == 0.0f && Engine::cable (-inf, true) == 0.0f && Engine::cable (nan, false) == 0.0f && Engine::cable (inf, false) == 0.0f,
           "RD12 (A58): a non-finite sample reads 0, audio or control");
}

/** A57 (section 16.10), development: a processor that LOOP's start makes heard, without a plan change. RT-24f's input guard
    at RINGS IN from LOOP's adoption, at 8 input phases, with RT-24f's control (n2); reported, RINGS' own output from its
    start against the same patch where RINGS runs throughout (the condition before Stage 2) */
static void loopStart()
{
    std::printf ("RT-24f (development, A57) LOOP's start: a processor heard again through LOOP alone\n");
    const double fs = 48000.0;
    const size_t m = (size_t) (1.0 * fs), cut = (size_t) (0.2 * fs), press = (size_t) (0.4 * fs), d = (size_t) (0.04 * fs);
    Graph g;      // RINGS heard by a muted channel until 0.2 s, then by nothing until LOOP captures it
    const bool wired = g.connect (kRadioAudioOut, kRingsAudioIn) == ConnectError::None && g.connect (kRingsAudioOut, kLoopAudioIn) == ConnectError::None
                    && g.connect (kRingsAudioOut, kMixerIn3) == ConnectError::None && g.connect (kLocalAudioOut, kMasterAudioIn) == ConnectError::None
                    && g.connect (kMixerMixOut, kMasterAudioIn) == ConnectError::None;
    Graph unheard = g;
    const bool cutOk = unheard.disconnect (kRingsAudioOut, kMixerIn3) == ConnectError::None;
    const auto guardStep = [d, fs] (const Buf& x, size_t first) {      // RT-24f's: from `first`, the input counted as zero before it
        float step = std::abs (x[first]);
        for (size_t i = first + 1; i < first + d; ++i) step = std::max (step, std::abs (x[i] - x[i - 1]));
        return step / std::max (1.0e-9f, maxStep (x, first + (size_t) (0.06 * fs), (size_t) (0.1 * fs)));
    };
    const auto sanitized = [] (float x) { return Engine::cable (x, true); };      // RD12, as the engine reads an audio cable
    float worst = 0, worstRings = 0, worstThroughout = 0;
    int need = 0, hit = 0;
    bool restarted = true;
    std::string phases;
    for (int k = 0; k < 8; ++k)
    {
        const double ph = 2.0 * 3.141592653589793 * (double) k / 8.0;
        Buf radio (m), loc (m);
        for (size_t i = 0; i < m; ++i)
        {
            radio[i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 1000.0 * (double) i / fs + ph);
            loc[i] = 0.25f * (float) std::sin (2.0 * 3.141592653589793 * 440.0 * (double) i / fs + ph);
        }
        auto run = [&] (bool cutAt, bool ungated) {      // cutAt: the muted cable removed at 0.2 s; ungated: (n2), RINGS IN read past RD10's gate
            Rig r;
            r.radioL = radio; r.radioR = radio; r.local = loc; r.g = g; r.outs = { kRingsAudioOut }; r.ins = { kRingsAudioIn }; r.nodes = { kNodeLoop, kNodeRings };
            r.set = [] (Controls& c) { c.mx[(size_t) (kMixMute1 + 2)] = 1.0f; };
            size_t now = 0;
            r.at = [&, cutAt, ungated] (size_t i, Controls& c, Engine& e) {
                now = i;
                if (i == 0 && ungated)
                    e.replace = [&e, &now, press, d, &sanitized] (int in, float& l, float& rr) {
                        if (in != kRingsAudioIn || now < press || now >= press + d) return;
                        l = sanitized (e.output (kRadioAudioOut, 0)); rr = sanitized (e.output (kRadioAudioOut, 1)); };
                if (i == cut && cutAt) c.plan = RoutingPlan::fromGraph (unheard);
                if (i == press) ++c.la[kLoopCapture];
            };
            return take (r, fs);
        };
        const auto t = run (true, false), throughout = run (false, false), n2 = run (true, true);
        size_t adopt = press;
        while (adopt < press + d && ! t.ran[0][adopt]) ++adopt;      // LOOP's start
        bool stopped = true;
        for (size_t i = cut + d; i < press; ++i) stopped = stopped && ! t.ran[1][i];
        restarted = restarted && stopped && adopt < press + d && t.ran[1][adopt];
        const float guard = std::max (guardStep (t.in[0], adopt), guardStep (t.in[1], adopt));
        const float st = std::max (1.0e-9f, maxStep (t.in[0], adopt + (size_t) (0.06 * fs), (size_t) (0.1 * fs)));
        const float effect = std::abs (n2.in[0][adopt]) / st, flagged = std::max (guardStep (n2.in[0], adopt), guardStep (n2.in[1], adopt));
        need += effect > 1.1f; hit += effect > 1.1f && flagged > 1.1f;
        const float rings = guardStep (t.o[0], adopt), ringsThroughout = maxStep (throughout.o[0], adopt, d) / std::max (1.0e-9f, maxStep (throughout.o[0], adopt + (size_t) (0.06 * fs), (size_t) (0.1 * fs)));
        worst = std::max (worst, guard); worstRings = std::max (worstRings, rings); worstThroughout = std::max (worstThroughout, ringsThroughout);
        char b[160];
        std::snprintf (b, sizeof b, "%s%d: guard %.2f x, n2 %.2f x %s, RINGS' output %.2f x (throughout %.2f x)", k == 0 ? "" : "; ", k, guard, effect,
                       effect > 1.1f ? (flagged > 1.1f ? "hit" : "MISSED") : "-", rings, ringsThroughout);
        phases += b;
    }
    std::printf ("  report  LOOP's start, by phase (RINGS IN's step from LOOP's adoption against its steady; (n2)'s effect size; RINGS' output step from its start, and "
                 "where it runs throughout): %s\n", phases.c_str());
    check (wired && cutOk && restarted && worst <= 1.1f && need > 0 && hit == need,
           "RT-24f (development, A57) LOOP's start: RINGS, stopped at 0.2 s, heard again through LOOP alone at CAPTURE (" + std::string (restarted ? "checked" : "NOT checked")
               + " by Engine::running): RINGS IN steps at most " + decimals (worst, 2) + " x its steady from LOOP's adoption, at 8 phases (at most 1.1 x: RT-24f's input guard); (n2) "
               + std::to_string (hit) + " of " + std::to_string (need) + " phases detected where required; RINGS' output at most " + decimals (worstRings, 2) + " x its steady (reported; "
               + decimals (worstThroughout, 2) + " x where it runs throughout)");
}

static void index32()
{
    std::printf ("RT-26 its end-to-end proof, due with Stage 2 (A48): an input at index 32 (A51)\n");
    check (kVoiceBlendWetIn - kFirstInput == 32, "VOICE BLEND's WET is the input at index 32 (the S&H's two after it since A67: " + std::to_string (kNumInputs) + " inputs)");
    Graph g;
    const bool accepted = g.connect (kLocalAudioOut, kVoiceBlendWetIn) == ConnectError::None;
    g.connect (kResAudioOut, kMixerIn1);
    g.connect (kMixerMixOut, kMasterAudioIn);
    const auto plan = RoutingPlan::fromGraph (g);
    const auto sg = signals3 (48000);
    Rig s;
    s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc; s.g = g;
    s.outs = { kLocalAudioOut }; s.ins = { kVoiceBlendWetIn };
    const auto t = take (s);
    check (accepted && plan.valid() && plan.source[32][0] == kLocalAudioOut && plan.source[32][1] == -1 && sounds (t.in[0]) && same (t.in[0], t.o[0]) && same (t.in[1], t.o[1]) && sounds (t.l),
           "RT-26 LOCAL into it: accepted, in the plan, heard exactly as LOCAL's output, and at the master");
}

/** The patches RT-39 and RT-40 run over: Clear, New, "WILDBAND" and its switches, the demo patches migrated */
struct Stage2Case { std::string name; PatchState s; int korupt = 0; std::array<float, kNumMixerParams> mx = mixerDefaults(); bool loop = false; };
static std::vector<Stage2Case> stage2Cases()
{
    std::vector<Stage2Case> v;
    v.push_back ({ "Clear", PatchState {} });
    v.push_back ({ "New", newPatch() });
    v.push_back ({ "WILDBAND", wildbandPatch() });
    v.push_back ({ "WILDBAND, KORUPT on, ROOM on", legacyInstrument (Controls::kPlayedDissolve, 1), 1 });
    v.push_back ({ "WILDBAND, LOOP capturing then playing", wildbandPatch(), 0, mixerDefaults(), true });
    const char* const places[] = { "DISSOLVE nowhere", "DISSOLVE instead", "DISSOLVE before", "DISSOLVE after" };
    for (int p = 0; p < 4; ++p) v.push_back ({ std::string ("WILDBAND, ") + places[p], legacyInstrument (p, 0) });
    for (int n = 1; n <= kNumDemoPatches; ++n)
    {
        const auto d = loadDemoPatch (fixtures(), n);
        check (d.ok, d.name + " loads");
        v.push_back ({ d.name + ", migrated", migrate (d.legacy), d.korupt, d.mx, true });
    }
    return v;
}

static void ordersStage2()
{
    std::printf ("RT-39 order independence over the new graph (RT-25): 12 orders each, consistent with every declared edge (A51)\n");
    auto cases = stage2Cases();
    for (const auto& p : kProcs) { Stage2Case k { std::string ("RT-33's ") + p.name + " with every other module" }; k.s.graph = withOthers (p); cases.push_back (k); }
    {
        Stage2Case k { "RT-34's four cables into KORUPT IN" };
        k.s.graph = wired ({ { kRadioAudioOut, kLoopAudioIn }, { kRadioAudioOut, kKoruptAudioIn }, { kLocalAudioOut, kKoruptAudioIn }, { kRoomAudioOut, kKoruptAudioIn },
                             { kLoopAudioOut, kKoruptAudioIn }, { kKoruptMixedOut, kMixerIn1 }, { kMixerMixOut, kMasterAudioIn } });
        k.korupt = 1; k.loop = true;
        cases.push_back (k);
        Stage2Case a { "RT-37's two DISSOLVEs" };
        a.s.graph = wired ({ { kRadioAudioOut, kDissolveAudioIn }, { kDissolveAudioOut, kMixerIn1 }, { kLocalAudioOut, kDissolveBAudioIn }, { kDissolveBAudioOut, kMixerIn2 }, { kMixerMixOut, kMasterAudioIn } });
        a.s.dissolveA = 1; a.s.dissolveB = 1;
        cases.push_back (a);
        Stage2Case w { "RT-26's input at index 32" };
        w.s.graph = wired ({ { kLocalAudioOut, kVoiceBlendWetIn }, { kResAudioOut, kMixerIn1 }, { kMixerMixOut, kMasterAudioIn } });
        cases.push_back (w);
        Stage2Case f { "RT-36's LOOP loop through DISSOLVE B and VOICE BLEND" };
        f.s.graph = rt36Loop (true); f.s.dissolveB = 1; f.loop = true;
        cases.push_back (f);
    }
    for (const auto& k : cases)
        ordersHold ("RT-39 " + k.name, k.s.graph, [&k] (Controls& c) { apply (k.s, c); c.korupt = k.korupt; c.mx = k.mx; }, k.loop);
}

static void panicStage2()
{
    std::printf ("RT-40 PANIC over the new graph (RT-12's criteria): exact silence at the master and every audio output from 25 ms (A51)\n");
    const double fs = 48000.0;
    // PANIC at 1 s; LOOP captures from 0.5 s, plays from 0.8 s: after DISSOLVE B's first grain at its defaults (0.40 s), which
    // RT-36's loop records (at 0.1 and 0.3 s, as first written, LOOP held silence: corrected in the setup, A51)
    const size_t at = (size_t) (1.0 * fs), n = at + (size_t) (0.5 * fs), quiet = at + (size_t) std::lround (0.025 * fs);
    auto cases = stage2Cases();
    { Stage2Case f { "RT-36's LOOP loop" }; f.s.graph = rt36Loop (true); f.s.dissolveB = 1; f.loop = true; cases.push_back (f); }
    const size_t plain = cases.size();
    cases.push_back ({ "WILDBAND, KORUPT switched off 5 ms before (mid-bypass)", wildbandPatch(), 1 });
    cases.push_back ({ "WILDBAND, the New patch's cables 2 ms before (mid-change)", wildbandPatch() });
    const auto sg = signals3 (n);
    for (size_t q = 0; q < cases.size(); ++q)
    {
        const auto& k = cases[q];
        Rig s;
        s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc;
        for (size_t i = at; i < n; ++i) s.radioL[i] = s.radioR[i] = s.local[i] = 0.0f;
        s.g = k.s.graph;
        s.set = [&k] (Controls& c) { apply (k.s, c); c.korupt = k.korupt; c.mx = k.mx; };
        const int mid = q < plain ? 0 : (int) (q - plain) + 1;
        s.at = [&k, mid, at, fs] (size_t i, Controls& c, Engine& e) {
            if (k.loop && (i == (size_t) (0.5 * fs) || i == (size_t) (0.8 * fs))) ++c.la[kLoopCapture];
            if (mid == 1 && i == at - (size_t) (0.005 * fs)) c.korupt = 0;
            if (mid == 2 && i == at - (size_t) (0.002 * fs)) c.plan = RoutingPlan::fromGraph (newPatch().graph);
            if (i == at) e.panic();
        };
        s.outs = audioOutputs();
        const auto t = take (s, fs);
        std::string loud;
        for (size_t o = 0; o < s.outs.size(); ++o) if (! zeros (t.o[2 * o], quiet) || ! zeros (t.o[2 * o + 1], quiet)) loud += std::string (" ") + ports[s.outs[o]].id;
        const bool before = k.name == "Clear" || sounds (Buf (t.l.begin(), t.l.begin() + (std::ptrdiff_t) at));
        check (before && zeros (t.l, quiet) && zeros (t.r, quiet) && loud.empty(), "RT-40 " + k.name + ": " + (k.name == "Clear" ? "" : "sound before; ")
               + "exact silence at the master and every audio output from 25 ms after PANIC" + (loud.empty() ? "" : " (not:" + loud + ")"));
    }
}

// ---- RT-41 (section 16.1; EXPLICIT-PATCHING.md, sections 5 and 9.3), the engine's part: what the shells hold (an older form,
// migrated where it plays, or an explicit patch), the new attribute's text, the older form a patch writes beside it, and
// which of the two a state restores. Old to new is migrate's, against A51's samples with D7 (RT-32's judgement); the shells'
// round trips and the sealed builds are tools/StateCheck.cpp's and tools/PluginCheck.cpp's.
static void migrationBothWays()
{
    std::printf ("RT-41 migration both ways: new to new exactly; the older form beside it the patch's own or silent; an older build's edit wins (A51)\n");
    auto cases = stage2Cases();
    {
        Stage2Case odd { "every value off its grid" };
        odd.s = newPatch();
        odd.s.graph.connect (kRadioLevelOut, kResDampIn, 0.123456789f);
        odd.s.graph.connect (kRoomActivityOut, kResPitchIn, -0.33333334f);
        odd.s.dissolveA = 1; odd.s.dissolveB = 0; odd.s.reference = 0;
        odd.s.wetA = 0.37f; odd.s.wetB = 1.0f / 3.0f; odd.s.voiceLevel = 1.39f; odd.s.spaceOn = { 1, 0, 1 };
        cases.push_back (odd);
    }
    // new to new: each written as an explicit patch and read back, beside the older form it writes
    std::string wrong;
    for (const auto& k : cases)
    {
        const HeldPatch h { {}, k.s, true };
        const std::string text = saveExplicit (k.s, olderOf (h));
        const HeldPatch back = restorePatch (&text, olderOf (h));
        if (! back.isExplicit || ! samePatch (playedOf (back), k.s)) wrong += " " + k.name;
    }
    check (wrong.empty(), "RT-41 new to new: " + std::to_string (cases.size()) + " patches (Clear, New, \"WILDBAND\" and its switches, the demo patches migrated, "
           "one off every grid) written and read back: the same cables in the same order, depths and settings bit for bit" + (wrong.empty() ? "" : " (not:" + wrong + ")"));

    // the older form an explicit patch writes: no cable, every old normal disconnected, the four settings off; to this build
    // and to an older one alike, nothing reaches the master
    const Legacy silent = silentLegacy();
    Mask everyNormal = 0;
    for (int in = kFirstInput; in < kNumPorts; ++in) if (hadNormal (in)) everyNormal |= maskBit (in - kFirstInput);
    check (olderOf (HeldPatch { {}, newPatch(), true }) == silent && silent.cables.size() == 0 && silent.normalsOff == everyNormal
               && silent.dissolve == 0 && silent.space == 0 && silent.koruptVoice == 0 && silent.loopVoice == 0,
           "RT-41 an explicit patch's older form: no cable, every input that had a normal disconnected (`off|`), DISSOLVE nowhere, ROOM, KORUPT's and LOOP's IN VOICE off");
    for (const double fs : kRates)
    {
        const size_t n = (size_t) (2.0 * fs);
        const auto sg = signals3 (n);
        Rig s;
        s.radioL = sg.rl; s.radioR = sg.rr; s.local = sg.loc; s.micL = sg.ml; s.micR = sg.mr;
        s.g = migrate (silent).graph;
        s.set = [] (Controls& c) { apply (migrate (silentLegacy()), c); c.korupt = 1; c.mic = 1; };
        s.presses = true;
        const auto t = take (s, fs);
        check (zeros (t.l) && zeros (t.r) && s.g.cablesInto (kMasterAudioIn) == 0,
               "RT-41 the silent form migrated: no cable into MASTER IN, and the master exact zeros for 2 s, the radio, LOCAL and MIC sounding, KORUPT on, LOOP pressed" + atRate (fs));
    }
    // an older form's own patches write themselves: "WILDBAND" and the demo patches as their fixtures say
    {
        std::vector<Legacy> olds { Legacy { legacyDefault(), 0, Controls::kPlayedDissolve } };
        for (int k = 1; k <= kNumDemoPatches; ++k) olds.push_back (loadDemoPatch (fixtures(), k).legacy);
        int own = 0, kept = 0;
        for (const auto& L : olds)
        {
            const HeldPatch h { L };
            own += olderOf (h) == L;
            const std::string text = saveExplicit (playedOf (h), olderOf (h));
            const HeldPatch back = restorePatch (&text, L);
            kept += ! back.isExplicit && back.legacy == L;
        }
        check (own == (int) olds.size() && kept == (int) olds.size(),
               "RT-41 \"WILDBAND\" and the 14 demo patches, held in their older form: written as themselves, and restored in it, the patch bay's to edit ("
               + std::to_string (own) + ", " + std::to_string (kept) + " of " + std::to_string (olds.size()) + ")");
    }
    // which a state restores: the explicit patch, unless an older build changed the older form beside it
    {
        const HeldPatch h { {}, newPatch(), true };
        const std::string text = saveExplicit (newPatch(), olderOf (h));
        Legacy resaved = olderOf (h);
        resaved.normalsOff = 0;                                     // a build before A42 re-saves without the `off|` entries it never read
        const HeldPatch a = restorePatch (&text, resaved);
        Legacy edited = olderOf (h);
        edited.cables.connect (kRadioAudioOut, kResAudioIn);        // a cable made in an older build
        const HeldPatch b = restorePatch (&text, edited);
        Legacy switched = olderOf (h);
        switched.dissolve = 2;                                       // DISSOLVE's place moved there
        const HeldPatch c = restorePatch (&text, switched);
        const HeldPatch d = restorePatch (nullptr, olderOf (h));    // an older plug-in re-saved, dropping the new attribute
        const std::string garbled = text.substr (0, text.size() / 2) + "#;=|";
        const HeldPatch e = restorePatch (&garbled, olderOf (h));
        check (a.isExplicit && samePatch (playedOf (a), newPatch()), "RT-41 an older build that only re-saved (its `off|` entries dropped): the explicit patch restores");
        check (! b.isExplicit && b.legacy == edited && ! c.isExplicit && c.legacy == switched,
               "RT-41 an older build's edit (a cable; DISSOLVE's place): the older form restores, as that build left it, its edit not lost");
        check (! d.isExplicit && d.legacy == olderOf (h) && ! e.isExplicit && e.legacy == olderOf (h),
               "RT-41 no new attribute, or one that does not read: the older form restores, nothing guessed");
    }
}

// ---- RT-42 (section 16.5, A52): which of the two representations a state restores, at the engine's restorePatch. A state
// with no `patch` attribute is the shells' case (tools/StateCheck.cpp), where the attribute is read
static void precedence()
{
    std::printf ("RT-42 the two representations' precedence: unchanged keeps the explicit patch, an edit wins, order and notation are no edit (A52)\n");
    const Legacy wildband { legacyDefault(), 0, Controls::kPlayedDissolve };
    const Legacy dp8 = loadDemoPatch (fixtures(), 8).legacy;
    PatchState full;
    full.graph = fullGraph (false);
    const std::pair<std::string, HeldPatch> held[] = { { "\"WILDBAND\"", HeldPatch { wildband } }, { "DP-8", HeldPatch { dp8 } },
                                                       { "Clear", { {}, PatchState {}, true } }, { "New", { {}, newPatch(), true } }, { "64 cables", { {}, full, true } } };
    auto textOf = [] (const HeldPatch& h) { return saveExplicit (playedOf (h), olderOf (h)); };
    auto isDefault = [] (const HeldPatch& r) { return ! r.isExplicit && r.legacy.cables == legacyDefault(); };
    check (full.graph.size() == Graph::kMaxConnections, "RT-42 the largest explicit patch the graph takes: " + std::to_string (full.graph.size()) + " cables");

    // (a) the older form unchanged: the explicit patch, exactly, and in the form it was held
    std::string wrong;
    for (const auto& [name, h] : held)
    {
        const std::string text = textOf (h);
        const HeldPatch back = restorePatch (&text, olderOf (h));
        if (! (back == h) || ! samePatch (playedOf (back), playedOf (h))) wrong += " " + name;
    }
    check (wrong.empty(), "RT-42a the older form unchanged: \"WILDBAND\", DP-8, Clear, New and 64 cables restore exactly, each held as it was" + (wrong.empty() ? "" : " (not:" + wrong + ")"));

    // (b) a meaningful edit to the older form wins, as edited: a cable removed, moved or added, a depth, each of the four switches
    {
        std::vector<std::pair<std::string, Legacy>> edits;
        auto edit = [&edits] (const std::string& what, Legacy L, const std::function<void (Legacy&)>& f) { f (L); edits.push_back ({ what, L }); };
        edit ("\"WILDBAND\": a cable removed", wildband, [] (Legacy& L) { L.cables.disconnect (kRoomBrightnessOut, kResShapeIn); });
        edit ("\"WILDBAND\": a cable moved", wildband, [] (Legacy& L) { L.cables.disconnect (kRadioLevelOut, kResDriftIn); L.cables.connect (kRadioLevelOut, kSpaceCutoffIn); });
        edit ("\"WILDBAND\": a depth", wildband, [] (Legacy& L) { L.cables.setDepth (kRadioLevelOut, kResDampIn, -0.4f); });
        edit ("\"WILDBAND\": DISSOLVE's place", wildband, [] (Legacy& L) { L.dissolve = 2; });
        edit ("\"WILDBAND\": ROOM", wildband, [] (Legacy& L) { L.space = 1; });
        edit ("\"WILDBAND\": KORUPT's IN VOICE", wildband, [] (Legacy& L) { L.koruptVoice = 0; });
        edit ("\"WILDBAND\": LOOP's IN VOICE", wildband, [] (Legacy& L) { L.loopVoice = 0; });
        const std::string wildbandText = textOf (HeldPatch { wildband });
        std::string lost;
        for (const auto& [what, L] : edits)
            if (const HeldPatch r = restorePatch (&wildbandText, L); r.isExplicit || ! (r.legacy == L)) lost += " " + what + ";";
        const Legacy silent = silentLegacy();
        const std::string newText = textOf ({ {}, newPatch(), true });
        edit ("New: a cable added", silent, [] (Legacy& L) { L.cables.connect (kRadioAudioOut, kResAudioIn); });
        edit ("New: ROOM", silent, [] (Legacy& L) { L.space = 1; });
        edit ("New: KORUPT's IN VOICE", silent, [] (Legacy& L) { L.koruptVoice = 1; });
        edit ("New: LOOP's IN VOICE", silent, [] (Legacy& L) { L.loopVoice = 1; });
        for (size_t k = 7; k < edits.size(); ++k)
            if (const HeldPatch r = restorePatch (&newText, edits[k].second); r.isExplicit || ! (r.legacy == edits[k].second)) lost += " " + edits[k].first + ";";
        check (lost.empty(), "RT-42b an edit to the older form wins, restored as edited: on \"WILDBAND\" a cable removed or moved, a depth, each of the four switches; on New a cable added, ROOM and both IN VOICE"
               + (lost.empty() ? std::string() : " (not:" + lost + ")"));
    }

    // (c) differences of order or notation alone keep the explicit patch exactly
    {
        auto reversed = [] (Legacy L) { Graph g; for (int i = L.cables.size() - 1; i >= 0; --i) g.connect (L.cables[i].from, L.cables[i].to, L.cables[i].depth); L.cables = g; return L; };
        std::string moved;
        for (const auto& [name, L] : { std::pair<std::string, Legacy> { "\"WILDBAND\"", wildband }, { "DP-8", dp8 } })
        {
            const std::string text = textOf (HeldPatch { L });
            const Legacy r = reversed (L);
            if (r.cables == L.cables || ! samePatch (playedOf (restorePatch (&text, r)), migrate (L))) moved += " " + name;
        }
        check (moved.empty(), "RT-42c the older form's cables in reverse order, as another build may write them: \"WILDBAND\" and DP-8 play exactly the patch saved"
               + (moved.empty() ? std::string() : " (not:" + moved + ")"));

        Legacy depthed = wildband;
        depthed.cables.setDepth (kRadioLevelOut, kResDampIn, -0.4f);
        depthed.normalsOff = maskBit (kFilterAudioIn - kFirstInput);
        const std::string text = textOf (HeldPatch { depthed });
        std::string older = saveLegacy (depthed.cables, depthed.normalsOff, true);
        for (const auto& [from, to] : { std::pair<std::string, std::string> { "|-0.4000", "|-4e-1" }, { "|1.0000", "|1" } })
            for (size_t at = older.find (from); at != std::string::npos; at = older.find (from, at + to.size())) older.replace (at, from.size(), to);
        Legacy renoted = depthed;
        renoted.cables = loadPatch (older);
        renoted.normalsOff = legacyNormalsOff (older);
        Legacy dropped = depthed;
        dropped.normalsOff = 0;      // a build before A42 re-saved it without the `off|` entry it never read
        check (older.find ("-4e-1") != std::string::npos && samePatch (playedOf (restorePatch (&text, renoted)), migrate (depthed))
                   && samePatch (playedOf (restorePatch (&text, dropped)), migrate (depthed)),
               "RT-42c the older form's depths in another notation (-4e-1, 1), or its `off|` entry dropped: the patch saved, exactly (" + older.substr (0, 60) + "...)");
    }

    // (d) empty, malformed and unsupported: the same result every time, and never the default instrument where the older form is not "WILDBAND"
    {
        const Legacy silent = silentLegacy();
        const std::string good = textOf ({ {}, newPatch(), true });
        const size_t reverb = good.find ("reverb="), beside = good.find ("beside=");
        std::vector<std::pair<std::string, std::string>> texts { { "empty", "" },
            { "a setting missing", good.substr (0, reverb) + good.substr (good.find (';', reverb) + 1) },
            { "`beside` not hexadecimal", good.substr (0, good.size() - 1) + "z" }, { "`beside` short", good.substr (0, good.size() - 1) },
            { "`beside` absent", good.substr (0, beside) }, { "an entry broken", "local.audio_out|rings.audio_in|;" + good },
            { "unknown ports", "nowhere.audio_out|mixer.in_2|1;local.audio_out|nowhere.in|1;" + good }, { "nonsense", "#;=|;;|=;\xff" } };
        Legacy garbage = silent;
        garbage.cables = loadPatch ("zz|yy;;|;radio.audio_out|nowhere;off|nowhere");
        garbage.normalsOff = legacyNormalsOff ("zz|yy;;|;radio.audio_out|nowhere;off|nowhere");
        std::string unstable, fallback;
        for (const auto& [name, t] : texts)
            for (const auto& [olderName, older] : { std::pair<std::string, Legacy> { "", silent }, { " (the older form garbage too)", garbage } })
            {
                const HeldPatch r1 = restorePatch (&t, older), r2 = restorePatch (&t, older);
                if (! (r1 == r2) || r1.state.dropped != r2.state.dropped) unstable += " " + name + olderName + ";";
                if (isDefault (r1)) fallback += " " + name + olderName + ";";
            }
        const HeldPatch u = restorePatch (&texts[6].second, silent);
        check (unstable.empty() && fallback.empty() && u.isExplicit && u.state.dropped == 2 && u.state.graph == newPatch().graph,
               "RT-42d " + std::to_string (texts.size()) + " malformed or unsupported `explicitPatch` texts, each beside New's older form and beside a garbage one: the same result twice, never the default instrument; unknown ports dropped and counted (2)"
                   + (unstable.empty() ? std::string() : " (unstable:" + unstable + ")") + (fallback.empty() ? std::string() : " (the default:" + fallback + ")"));
    }

    // (e) Clear restores Clear, with its older form and with its `off|` entries dropped. Without one: the shells'
    {
        const HeldPatch clear { {}, PatchState {}, true };
        const std::string text = textOf (clear);
        Legacy dropped = olderOf (clear);
        dropped.normalsOff = 0;
        const HeldPatch a = restorePatch (&text, olderOf (clear)), b = restorePatch (&text, dropped);
        check (a.isExplicit && samePatch (a.state, PatchState {}) && b.isExplicit && samePatch (b.state, PatchState {}) && a.state.graph.size() == 0 && b.state.graph.size() == 0,
               "RT-42e Clear restores Clear, no cable: with its older form, and with that form's `off|` entries dropped");
    }
}

/** A59 (section 16.12), as built: the panel's MIX is VOICE's dry/wet (VOICE BLEND's), not the resonator's, and REFERENCE is
    heard through VOICE WET by MODE alone. Pinned, so that a change to either is a decision and not an accident */
static bool lagged (const Buf& y, const Buf& x, size_t from, int& lag)      // y[i] == x[i - lag], exactly, at one lag of 0 to 256
{
    for (lag = 0; lag <= 256; ++lag)
    {
        bool same = true;
        for (size_t i = from; i < y.size() && same; ++i) same = y[i] == x[i - (size_t) lag];
        if (same) return true;
    }
    return false;
}
static void voiceMix()
{
    std::printf ("RT-43 MIX is VOICE's dry/wet; RT-44 REFERENCE is heard by MODE, or by a cable of its own (A59)\n");
    const double fs = 48000.0;
    const size_t n = (size_t) (1.5 * fs), from = (size_t) (0.5 * fs);
    const auto sg = signals3 (n);
    auto run = [&] (const PatchState& s, float mix, Mode mode, int reference)
    {
        Rig r;
        r.radioL = sg.rl; r.radioR = sg.rr; r.local = sg.loc;
        r.g = s.graph;
        r.set = [=] (Controls& c) { apply (s, c); c.p[kMix] = mix; c.mode = mode; c.reference = reference; };
        r.outs = { kResAudioOut }; r.ins = { kResAudioIn, kVoiceBlendWetIn }; r.nodes = { kNodeVoice };
        return take (r, fs);
    };
    auto same = [] (const Took& a, const Took& b) { return a.l == b.l && a.r == b.r; };
    auto heard = [&] (const Took& t) { return sounds (tail (t.l, from)); };
    auto cabled = [] (std::initializer_list<Cable> list) { PatchState s = newPatch(); s.graph = wired (list); return s; };

    const std::pair<const char*, PatchState> through[] = { { "WILDBAND", wildbandPatch() }, { "the New patch", newPatch() } };
    for (const auto& [name, s] : through)
    {
        const auto dry = run (s, 0.0f, Mode::Engine, 1), half = run (s, 0.5f, Mode::Engine, 1), wet = run (s, 1.0f, Mode::Engine, 1);
        int dl = 0, dr = 0, wl = 0, wr = 0;
        check (lagged (dry.o[0], dry.in[0], from, dl) && lagged (dry.o[1], dry.in[1], from, dr) && heard (dry),
               std::string ("RT-43 ") + name + ", MIX 0: VOICE OUT is what VOICE's IN hears, sample for sample (" + std::to_string (dl) + " samples late, its alignment), and it sounds");
        check (lagged (wet.o[0], wet.in[2], from, wl) && lagged (wet.o[1], wet.in[3], from, wr) && heard (wet),
               std::string ("RT-43 ") + name + ", MIX 1: VOICE OUT is what VOICE's WET input hears, sample for sample (" + std::to_string (wl) + " samples late), and it sounds");
        check (! same (dry, half) && ! same (half, wet) && ! same (dry, wet), std::string ("RT-43 ") + name + ": the master differs between MIX 0, 0.5 and 1");
    }

    // As built, a limitation on record and not a requirement: where no cable passes through VOICE, MIX has nothing to act on
    PatchState last;
    uint64_t beside = 0;
    const bool read = readExplicit ("mixer.mix_out|master.audio_in|1;voice_wet.audio_out|rings.audio_in|1;dissolve_b.audio_out|voice_wet.engine_in|1;space.delay_out|mixer.in_2|1;"
                                    "space.reverb_out|mixer.in_3|1;space.filter_out|mixer.in_1|1;radio.audio_out|space.reverb_in|1;"
                                    "dissolveA=0;dissolveB=1;reference=0;wetA=1;wetB=1;voiceLevel=1;filter=0;delay=0;reverb=0;beside=72320f8ab4dbad6a", last, beside);
    const std::pair<const char*, PatchState> around[] = {
        { "RADIO -> RESONATOR -> MIXER 1 -> MASTER", cabled ({ { kRadioAudioOut, kRingsAudioIn }, { kRingsAudioOut, kMixerIn1 }, { kMixerMixOut, kMasterAudioIn } }) },
        { "the patch the audition's standalone last saved (RADIO -> REVERB -> MIXER 3; nothing at VOICE)", last } };
    for (const auto& [name, s] : around)
    {
        const auto a = run (s, 0.0f, Mode::Engine, s.reference), b = run (s, 1.0f, Mode::Engine, s.reference);
        check (read && same (a, b) && heard (a) && ! ranAny (a.ran[0]) && ! ranAny (b.ran[0]),
               std::string ("RT-43 as built, ") + name + ": the master is the same sample for sample at MIX 0 and 1, and VOICE does not run (MIX is VOICE's, not the resonator's)");
    }

    const auto wb = wildbandPatch();
    const auto engOn = run (wb, 1.0f, Mode::Engine, 1), engOff = run (wb, 1.0f, Mode::Engine, 0), refOn = run (wb, 1.0f, Mode::Reference, 1), refOff = run (wb, 1.0f, Mode::Reference, 0);
    check (same (engOn, engOff), "RT-44 WILDBAND, MODE ENGINE: REFERENCE's switch changes nothing at the master (it reaches VOICE WET's REF, which only MODE REFERENCE passes)");
    check (heard (refOn) && ! same (refOn, refOff) && ! same (refOn, engOn), "RT-44 WILDBAND, MODE REFERENCE at MIX 1: REFERENCE is heard (it sounds, and differs from its bypass and from MODE ENGINE)");
    int lag = 0;
    check (lagged (refOff.o[0], refOff.in[0], from, lag) && heard (refOff), "RT-44 WILDBAND, MODE REFERENCE at MIX 1, REFERENCE bypassed: it passes its input (VOICE OUT is KORUPT MIXED, sample for sample)");

    const auto alone = cabled ({ { kRadioAudioOut, kReferenceAudioIn }, { kReferenceAudioOut, kMixerIn1 }, { kMixerMixOut, kMasterAudioIn } });
    const auto aloneOn = run (alone, 0.7f, Mode::Engine, 1), aloneOff = run (alone, 0.7f, Mode::Engine, 0), aloneDry = run (alone, 0.0f, Mode::Dry, 1);
    check (heard (aloneOn) && heard (aloneOff) && ! same (aloneOn, aloneOff) && same (aloneOn, aloneDry),
           "RT-44 RADIO -> REFERENCE -> MIXER 1 -> MASTER: heard, the same whatever MODE and MIX are; bypassed, it passes the radio");
    const auto viaWet = cabled ({ { kRadioAudioOut, kReferenceAudioIn }, { kReferenceAudioOut, kVoiceWetReferenceIn }, { kVoiceWetAudioOut, kVoiceBlendWetIn },
                                  { kResAudioOut, kMixerIn1 }, { kMixerMixOut, kMasterAudioIn } });
    const auto wetEng = run (viaWet, 1.0f, Mode::Engine, 1), wetDry = run (viaWet, 1.0f, Mode::Dry, 1), wetRef = run (viaWet, 1.0f, Mode::Reference, 1);
    check (zeros (wetEng.l, from) && zeros (wetEng.r, from) && zeros (wetDry.l, from) && zeros (wetDry.r, from) && heard (wetRef),
           "RT-44 REFERENCE into VOICE WET's REF and nothing else: exact silence in MODE ENGINE and DRY (as built: nothing at ENGINE or at VOICE's IN), heard in MODE REFERENCE");
}

static void stage2()      // A51 (section 16)
{
    index32();
    noHiddenPaths();
    clearAll();
    newPatchSounds();
    independentModules();
    fanInOut();
    bypasses();
    loopsRefused();
    loopThroughDissolveB();
    twoDissolves();
    alignment();
    ordersStage2();
    panicStage2();
    migrationBothWays();
    precedence();
}


namespace li01      // LI-01's references, for the clamp report's own check of its copy of LI-01's render
{
constexpr int kConfigs = 4 * (kNumModels * kNumDissolves + 2);
#include "LoopIntegrationDigests.inc"
}
/** A56's matrix, report only (`--resume`): RT-24f's swap to LOCAL and back, each sounding audio output's largest step in
    the 40 ms after the swap back against its steady (the 100 ms from 60 ms after), and the same from a cold start (a fresh
    engine on the normal patch, from its first sample) */
static void resumeReport()
{
    const double fs = 48000.0;
    const size_t m = (size_t) (1.2 * fs), to = (size_t) (0.4 * fs), from = (size_t) (0.8 * fs), d = (size_t) (0.04 * fs), span = (size_t) (0.1 * fs), after = (size_t) (0.06 * fs);
    Buf sine1k (m), sineLocal (m);
    for (size_t i = 0; i < m; ++i)
    {
        sine1k[i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 1000.0 * (double) i / fs);
        sineLocal[i] = 0.25f * (float) std::sin (2.0 * 3.141592653589793 * 440.0 * (double) i / fs);
    }
    const Graph normal = noControl(), local = withCables (noControl(), { { kLocalAudioOut, kMasterAudioIn } });
    Rig s; s.legacy = true;
    s.radioL = sine1k; s.radioR = sine1k; s.local = sineLocal; s.g = normal;
    for (int p = 0; p < kFirstCvOut; ++p) s.outs.push_back (p);
    Rig cold = s;
    s.at = [&] (size_t i, Controls& c, Engine&) { if (i == to) apply (migrate ({ .cables = local }), c); if (i == from) apply (migrate ({ .cables = normal }), c); };
    const auto t = take (s, fs), c0 = take (cold, fs);
    const auto largest = [] (const Buf& y, size_t at, size_t len) { size_t k = at; for (size_t i = at; i < at + len; ++i) if (std::abs (y[i] - y[i - 1]) > std::abs (y[k] - y[k - 1])) k = i; return k; };
    for (size_t k = 0; k < s.outs.size(); ++k)
    {
        const Buf& y = t.o[2 * k];
        const Buf& z = c0.o[2 * k];
        const float steady = maxStep (y, from + after, span), coldSteady = maxStep (z, after, span);
        if (steady < 1.0e-7f) continue;
        const size_t a = largest (y, from, d), b = largest (z, 1, d);
        std::printf ("  report  RT-24f resume, %s: after the swap back %.2f x its steady at %.2f ms (silent before: %s); cold start %.2f x at %.2f ms\n",
                     ports[s.outs[k]].id, std::abs (y[a] - y[a - 1]) / steady, 1000.0 * (double) (a - from) / fs, zeros (Buf (y.begin() + (std::ptrdiff_t) (from - span), y.begin() + (std::ptrdiff_t) from)) ? "yes" : "no",
                     std::abs (z[b] - z[b - 1]) / std::max (1.0e-9f, coldSteady), 1000.0 * (double) b / fs);
    }
}

/** A56's matrix, report only (`--clamps`): RD12's clamp in LI-01's renders. LI-01's render (LoopIntegrationTests.cpp, no
    PANIC), copied, every configuration, twice: as it plays, the probe counting each cable's reads beyond the clamp (|x| > 4)
    and its peak; and unclamped, the probe adding back to each read what the clamp took off its cables (after RD10's gate,
    which is 1 in a patch that does not change). Each digest against LI-01's reference, and the clamp's effect: the
    difference between the two renders. The copy checks itself: its clamped digest equals LI-01's reference wherever LI-01
    reports that render identical. */
/** LI-01's render `config` at `fs` (6 s, the knobs moving: LoopIntegrationTests' render, which A56's report reproduces: its
    digest is li01::kPlain's at RD12's limit 4). `setup` is called once the engine is prepared, with the patch's graph */
struct Li01 { std::string name; Graph graph; };
static Li01 li01Render (double fs, int config, Buf& l, Buf& r, const std::function<void (Engine&, const Graph&)>& setup = {})
{
    constexpr int kVoices = kNumModels * kNumDissolves + 2;
    const char* const places[] = { "off", "instead", "before", "after", "half and half" };
    const int ki = config % (2 * kVoices), voice = ki % kVoices;
    const bool korupt = config >= 2 * kVoices, room = ki >= kVoices;
    const int model = voice < kNumModels * kNumDissolves ? voice / kNumDissolves : 0;
    const int place = voice < kNumModels * kNumDissolves ? voice % kNumDissolves : Controls::kPlayedDissolve;
    const Mode mode = voice == kVoices - 2 ? Mode::Dry : voice == kVoices - 1 ? Mode::Reference : Mode::Engine;
    const size_t n = (size_t) (fs * 6.0);
    Buf radio (n), local (n);
    TestSource broadcast, test;
    broadcast.prepare (fs * 0.73); test.prepare (fs);
    for (size_t i = 0; i < n; ++i) { radio[i] = 1.6f * broadcast.next(); local[i] = test.next(); }
    const PatchState patch = legacyInstrument (place, room ? 1 : 0);
    l.assign (n, 0.0f); r.assign (n, 0.0f);
    Engine e;
    e.prepare (fs);
    if (setup) setup (e, patch.graph);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.model = model; apply (patch, c); c.mode = mode;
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
        const int block = (int) std::min<size_t> (kBlock, n - s);
        e.process (radio.data() + s, radio.data() + s, local.data() + s, l.data() + s, r.data() + s, block, c);
        s += (size_t) block;
    }
    return { (voice == kVoices - 2 ? std::string ("DRY") : voice == kVoices - 1 ? std::string ("REFERENCE")
              : std::string (modelNames[model]) + ", DISSOLVE " + places[place]) + (room ? ", ROOM on" : "") + (korupt ? ", KORUPT on" : ""), patch.graph };
}
static void clampReport (const std::string& dir)
{
    for (int ri = 0; ri < kRatesN; ++ri)
        for (int config = 0; config < li01::kConfigs; ++config)
        {
            const double fs = kRates[ri];
            Buf l[2], r[2];
            std::vector<long> over;
            std::vector<float> peak;
            Li01 it;
            for (const int unclamped : { 0, 1 })
                it = li01Render (fs, config, l[unclamped], r[unclamped], [&, unclamped] (Engine& e, const Graph& graph)
                {
                    over.resize ((size_t) graph.size(), 0); peak.resize ((size_t) graph.size(), 0.0f);
                    e.replace = [&e, &graph, &over, &peak, unclamped] (int in, float& outL, float& outR)
                    {
                        for (int q = 0; q < graph.size(); ++q)
                            if (graph[q].to == in && ports[graph[q].from].type == PortType::Audio)
                            {
                                const float x0 = e.output (graph[q].from, 0), x1 = e.output (graph[q].from, 1);
                                if (unclamped == 1) { outL += x0 - std::min (4.0f, std::max (-4.0f, x0)); outR += x1 - std::min (4.0f, std::max (-4.0f, x1)); continue; }
                                const float x = std::max (std::abs (x0), std::abs (x1));
                                peak[(size_t) q] = std::max (peak[(size_t) q], x);
                                over[(size_t) q] += x > 4.0f;
                            }
                    };
                });
            const Graph& graph = it.graph;
            const size_t n = l[0].size();
            std::string clamped;
            for (int q = 0; q < graph.size(); ++q)
                if (over[(size_t) q] > 0)
                    clamped += std::string (clamped.empty() ? "" : "; ") + ports[graph[q].from].id + " into " + ports[graph[q].to].id + ": "
                               + std::to_string (over[(size_t) q]) + " reads, peak " + decimals (peak[(size_t) q], 2);
            double sig = 0, dif = 0;
            float difPeak = 0;
            for (size_t i = 0; i < n; ++i)
            {
                sig += (double) l[0][i] * l[0][i] + (double) r[0][i] * r[0][i];
                const float dl = l[0][i] - l[1][i], dr = r[0][i] - r[1][i];
                dif += (double) dl * dl + (double) dr * dr;
                difPeak = std::max (difPeak, std::max (std::abs (dl), std::abs (dr)));
            }
            const uint64_t ref = li01::kPlain[ri][config];
            const std::string& name = it.name;
            std::printf ("  report  LI-01's render%s, %s: clamped %s, unclamped %s LI-01's reference; the clamp's effect %s; beyond RD12's clamp: %s\n",
                         atRate (fs).c_str(), name.c_str(), digest (l[0], r[0]) == ref ? "equals" : "differs from", digest (l[1], r[1]) == ref ? "equals" : "differs from",
                         dif == 0.0 ? std::string ("none (the same samples)").c_str()
                                    : ("RMS " + decimals (10.0 * std::log10 (dif / (sig + 1e-30)), 1) + " dB re the render, peak " + decimals (20.0 * std::log10 (difPeak + 1e-30), 1) + " dBFS").c_str(),
                         clamped.empty() ? "none" : clamped.c_str());
            if (! dir.empty() && fs == 48000.0 && dif > 0.0)      // the listening pack (section 16.9): the same render clamped (as built) and unclamped
                for (const int u : { 0, 1 })
                {
                    std::vector<float> lr (2 * n);
                    for (size_t i = 0; i < n; ++i) { lr[2 * i] = l[u][i]; lr[2 * i + 1] = r[u][i]; }
                    std::ofstream f (dir + "/li01-" + std::to_string (config) + (u == 0 ? "-clamped" : "-unclamped") + "-48000.f32", std::ios::binary);
                    f.write (reinterpret_cast<const char*> (lr.data()), (std::streamsize) (lr.size() * sizeof (float)));
                    std::printf ("  wrote li01-%d-%s-48000.f32 (%s)\n", config, u == 0 ? "clamped" : "unclamped", name.c_str());
                }
        }
}

// ---- RD12's census (A57; ROUTING.md section 16.10; report only). The corpus rendered with the probe's limit on an audio
// cable's read (the product keeps 4). For each render: the master's peak, finite or not, the time it took, and from
// `Engine::census` each audio input's largest cable value, its reads beyond the limit and its largest summed read.
// "renders": RT-01's 12 configurations, DISSOLVE's four places, the 14 demo patches and LI-01's 68 configurations, at
// 48 kHz. "feedback": RT-07's DP-9 and A30's development configurations, H7's topology on A30's development fixture
// (0.73 fs, its three levels; KORUPT bypassed and on), A30's two positive controls, and PANIC (DP-9's, RT-12's and RT-40's).
static std::string rd12Limit (float m) { return std::isfinite (m) ? decimals (m, 0) : std::string ("none"); }
static void rd12Census (const std::string& what, float m, const std::function<void (Buf&, Buf&)>& run, bool masterChecked = true)
{
    Engine::censusPeak.fill (0.0f); Engine::censusSum.fill (0.0f); Engine::censusOver.fill (0); Engine::censusBad.fill (0); Engine::censusFan.fill (0);
    Engine::census = true;
    Buf l, r;
    const auto t0 = std::chrono::steady_clock::now();
    run (l, r);
    const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    Engine::census = false;
    float master = 0.0f;
    bool finite = true;
    for (size_t i = 0; i < l.size(); ++i) { finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]); master = std::max ({ master, std::abs (l[i]), std::abs (r[i]) }); }
    int top = 0, topSum = 0;
    uint64_t over = 0, bad = 0;
    std::string beyond;
    for (int i = 0; i < kNumInputs; ++i)
    {
        if (Engine::censusPeak[(size_t) i] > Engine::censusPeak[(size_t) top]) top = i;
        if (Engine::censusSum[(size_t) i] > Engine::censusSum[(size_t) topSum]) topSum = i;
        over += Engine::censusOver[(size_t) i]; bad += Engine::censusBad[(size_t) i];
        if (Engine::censusOver[(size_t) i] > 0)
            beyond += std::string (beyond.empty() ? "" : ", ") + ports[kFirstInput + i].id + " " + std::to_string (Engine::censusOver[(size_t) i])
                      + " (peak " + decimals (Engine::censusPeak[(size_t) i], 2) + ")";
    }
    std::string fan;      // A57: the inputs that read more than one cable at once, and their summed read's peak
    for (int i = 0; i < kNumInputs; ++i)
        if (Engine::censusFan[(size_t) i] > 1)
            fan += std::string (fan.empty() ? "" : ", ") + ports[kFirstInput + i].id + " " + std::to_string (Engine::censusFan[(size_t) i]) + " cables (sum "
                   + decimals (Engine::censusSum[(size_t) i], 3) + ")";
    std::printf ("  rd12  limit %s | %s | master %s%s | largest read %.3f at %s, largest sum %.3f at %s | reads beyond %llu%s%s | non-finite reads %llu | %.2f s | fan-in: %s\n",
                 rd12Limit (m).c_str(), what.c_str(), masterChecked ? decimals (master, 4).c_str() : "-", masterChecked ? (finite && master <= 0.89f ? ", finite, at most the ceiling" : ", NOT FINITE OR ABOVE THE CEILING") : "",
                 (double) Engine::censusPeak[(size_t) top], ports[kFirstInput + top].id, (double) Engine::censusSum[(size_t) topSum], ports[kFirstInput + topSum].id,
                 (unsigned long long) over, beyond.empty() ? "" : ": ", beyond.c_str(), (unsigned long long) bad, took, fan.empty() ? "none" : fan.c_str());
}
static int rd12Report (float m, const std::string& part)
{
    Engine::cableLimit = m;
    std::printf ("RD12's census at limit %s (%s; the probe's build; CV and trigger reads at 4)\n", rd12Limit (m).c_str(), part.c_str());
    if (part == "renders" || part == "all")
    {
        for (int config = 0; config < kOracles; ++config)
            rd12Census (std::string ("RT-01 ") + oracleNames[config], m, [&] (Buf& l, Buf& r) { render (48000.0, config, l, r); });
        auto held = [&] (const std::string& name, const std::function<void (Controls&)>& set)      // dumpOracle's `extra`, once
        {
            rd12Census (name, m, [&] (Buf& l, Buf& r)
            {
                const double fs = 48000.0;
                const size_t n = (size_t) (fs * 4.0);
                Buf radio (n), local (n);
                TestSource broadcast, test;
                broadcast.prepare (fs * 0.73); test.prepare (fs);
                for (size_t i = 0; i < n; ++i) { radio[i] = 1.6f * broadcast.next(); local[i] = test.next(); }
                Engine e;
                e.prepare (fs);
                Controls c;
                for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
                c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
                set (c);
                l.assign (n, 0.0f); r.assign (n, 0.0f);
                for (size_t i = 0; i < n; i += kBlock)
                {
                    if (i == (size_t) (0.5 * fs) / kBlock * kBlock || i == (size_t) (1.5 * fs) / kBlock * kBlock) ++c.la[kLoopCapture];
                    e.process (&radio[i], &radio[i], &local[i], &l[i], &r[i], (int) std::min<size_t> (kBlock, n - i), c);
                }
            });
        };
        for (int place = 1; place <= 4; ++place) held ("dissolve-" + std::to_string (place), [&] (Controls& c) { apply (legacyInstrument (place), c); });
        for (int k = 1; k <= kNumDemoPatches; ++k)
        {
            const auto d = loadDemoPatch (fixtures(), k);
            if (! d.ok) { std::printf ("  rd12  DP-%d NOT LOADED\n", k); return 1; }
            held ("DP-" + std::to_string (k), [&] (Controls& c) { apply (d.state, c); c.mx = d.mx; c.korupt = d.korupt; });
        }
        for (int config = 0; config < li01::kConfigs; ++config)
        {
            std::string name;
            rd12Census ("LI-01 " + std::to_string (config), m, [&] (Buf& l, Buf& r) { name = li01Render (48000.0, config, l, r).name; });
            std::printf ("  rd12  (LI-01 %d is %s)\n", config, name.c_str());
        }
    }
    if (part == "feedback" || part == "all")
    {
        const int before = failures;
        auto loopRun = [&] (const Rt07Config& k, bool legitimate)
        {
            Rt07Result res;
            rd12Census ("RT-07 " + k.name, m, [&] (Buf&, Buf&) { res = regeneration (k, false); }, false);
            const bool atLimit = res.wire >= m, out = rt07Worst (res) > 1.0 || ! res.finite || atLimit;
            const std::string verdict = legitimate ? std::string (out ? "OUTSIDE RT-07's criteria" : "within RT-07's criteria")
                                        : out ? std::string ("flagged by") + (rt07Worst (res) > 1.0 ? " the statistic" : "") + (! res.finite ? " a non-finite sample" : "") + (atLimit ? " the limit" : "")
                                              : std::string ("NOT FLAGGED");
            std::printf ("  rd12  limit %s | RT-07 %s | statistic %.3f dB, finite %s, the loop's wires' peak %.3f%s | %s\n", rd12Limit (m).c_str(), k.name.c_str(), rt07Worst (res),
                         res.finite ? "yes" : "NO", (double) res.wire, atLimit ? " (at the limit)" : "", verdict.c_str());
        };
        for (const bool korupt : { true, false }) loopRun ({ std::string ("DP-9, the fixture at 1.6, KORUPT ") + (korupt ? "on" : "off"), 0.73, 1.6f, korupt }, true);
        for (const float level : { kRt07Levels[0], kRt07Levels[2] })
            for (const bool korupt : { true, false })
                loopRun ({ "DP-9, the fixture at " + decimals (level, 2) + ", KORUPT " + (korupt ? "on" : "off"), 0.73, level, korupt }, true);
        for (const bool korupt : { true, false }) loopRun ({ std::string ("DP-9, the fixture at 1.6, REPEATS and DECAY at 1, KORUPT ") + (korupt ? "on" : "off"), 0.73, 1.6f, korupt, 1.0f }, true);
        for (const float room : { -1.0f, 1.0f })
            loopRun ({ std::string ("the loop through cables alone, the fixture at 1.6") + (room > 0 ? ", REPEATS and DECAY at 1" : ""), 0.73, 1.6f, false, room, 1.0f, 0.0f, 1 }, true);
        for (const float level : kRt07Levels)
            for (const bool korupt : { false, true })
                loopRun ({ "H7's topology (development), the fixture at " + decimals (level, 2) + ", KORUPT " + (korupt ? "on" : "bypassed"), 0.73, level, korupt, -1.0f, 1.0f, 0.0f, 3 }, true);
        loopRun ({ "positive control 1: DP-9 at 0.16, KORUPT off, loop.audio_in rising 0.03 dB a cycle with the path", 0.73, kRt07Levels[0], false, -1.0f, 1.0f, 0.03f }, false);
        loopRun ({ "positive control 2: the loop through cables alone at 0.0016, x 40 at loop.audio_in", 0.73, 0.0016f, false, -1.0f, 40.0f, 0.0f, 1 }, false);
        regenerationPanic();
        panicPatches();
        panicStage2();
        std::printf ("  rd12  limit %s | PANIC (DP-9's, RT-12's, RT-40's): %d failed\n", rd12Limit (m).c_str(), failures - before);
    }
    return 0;
}

/** A56's D7 grouping (report only): is the state after RT-01's swap sensitive to the transition itself? The swap rendered
    at its instants and one block (256 samples) later, 48 kHz, in this engine alone; after the swap back, per 0.5 s, the
    correlation of the two renders and their RMS. ROOM and KORUPT off and on */
static void sensitivityReport()
{
    const double fs = 48000.0;
    for (const int room : { 0, 1 })
        for (const int korupt : { 0, 1 })
        {
            forceRoom = room; forceKorupt = korupt;
            Buf l[2], r[2];
            swapShift = 0.0; render (fs, kSwapBoth, l[0], r[0]);
            swapShift = 1.5 * kBlock / fs; render (fs, kSwapBoth, l[1], r[1]);      // 1.5: inside the next block, whatever the rounding
            swapShift = 0.0;
            std::string row;
            for (double at = 4.5; at + 0.5 <= 6.0; at += 0.5)
            {
                double xy = 0, xx = 0, yy = 0;
                for (size_t i = (size_t) (at * fs); i < (size_t) ((at + 0.5) * fs); ++i)
                {
                    const double x = (double) l[0][i] + r[0][i], y = (double) l[1][i] + r[1][i];
                    xy += x * y; xx += x * x; yy += y * y;
                }
                row += " " + decimals (at, 1) + " s: corr " + decimals (xy / std::sqrt (xx * yy + 1e-300), 3) + ", RMS " + decimals (10.0 * std::log10 (yy / (xx + 1e-300)), 2) + " dB;";
            }
            std::printf ("  report  RT-01's swap and back, ROOM %s, KORUPT %s: the swap one block later against at its instants, after the swap back:%s\n",
                         room ? "on" : "off", korupt ? "on" : "off", row.c_str());
        }
    forceRoom = forceKorupt = -1;
}

/** D4 (section 16.9; report only, no engine change): LEVEL waits `late` samples with the voice. What would change if it did
    not: "WILDBAND" at each rate, LEVEL automated (steps at 1 and 2 s, a ramp from 2.5 to 3.5 s). The gain the master
    applied is read sample by sample from a second render whose MASTER IN reads a constant 0.05 (the probe), the same
    automation; the master's input from the first. Without the wait, the master would be the ceiling of that gain `late`
    samples earlier times the same input. Reported: the difference's peak, and its RMS against the master's */
static void d4Report()
{
    for (int ri = 0; ri < kRatesN; ++ri)
    {
        const double fs = kRates[ri];
        const size_t n = (size_t) (fs * 4.0);
        Buf radio (n), local (n), y[2] = { Buf (n), Buf (n) }, yr (n), x (n);
        TestSource broadcast, test;
        broadcast.prepare (fs * 0.73); test.prepare (fs);
        for (size_t i = 0; i < n; ++i) { radio[i] = 1.6f * broadcast.next(); local[i] = test.next(); }
        size_t late = 0;
        for (const int dc : { 0, 1 })
        {
            Engine e;
            e.prepare (fs);
            late = (size_t) e.latency();
            Controls c;
            for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
            c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
            apply (legacyInstrument (Controls::kPlayedDissolve), c);
            size_t k = 0;
            if (dc == 1) e.replace = [] (int in, float& l, float& r) { if (in == kMasterAudioIn) l = r = 0.05f; };
            else e.eachSample = [&] (const Engine& en) { x[k] = en.heard (kMasterAudioIn, 0); };
            for (size_t s = 0; s < n; s += kBlock)
            {
                const double t = (double) s / fs;
                c.p[kLevel] = t < 1.0 ? 0.5f : t < 2.0 ? 0.9f : t < 2.5 ? 0.3f : t < 3.5 ? (float) (0.3 + 0.6 * (t - 2.5)) : 0.9f;
                const int block = (int) std::min<size_t> (kBlock, n - s);
                for (int j = 0; j < block; ++j, ++k)      // one sample at a time, so that the probe's index is the sample's
                    e.process (&radio[s + (size_t) j], &radio[s + (size_t) j], &local[s + (size_t) j], &y[dc][s + (size_t) j], &yr[s + (size_t) j], 1, c);
            }
        }
        constexpr float kC = 0.89f;
        double sig = 0, dif = 0, peak = 0, dif0 = 0, peak0 = 0;
        for (size_t i = (size_t) (0.5 * fs); i + late < n; ++i)
        {
            const double g = kC * std::atanh (std::min (0.999999, (double) y[1][i + late] / kC)) / 0.05;      // the gain applied `late` samples later
            const double alt = kC * std::tanh (g * x[i] / kC);
            sig += (double) y[0][i] * y[0][i]; dif += (alt - y[0][i]) * (alt - y[0][i]); peak = std::max (peak, std::abs (alt - y[0][i]));
            // the control: the same reconstruction with no shift must give the master back (its own error)
            const double g0 = kC * std::atanh (std::min (0.999999, (double) y[1][i] / kC)) / 0.05, same = kC * std::tanh (g0 * x[i] / kC);
            dif0 += (same - y[0][i]) * (same - y[0][i]); peak0 = std::max (peak0, std::abs (same - y[0][i]));
        }
        std::printf ("  report  D4 LEVEL not waiting at %d Hz (late %zu samples): the master's difference peak %.1f dBFS, RMS %.1f dB re the master's; "
                     "control, the reconstruction unshifted: peak %.1f dBFS, RMS %.1f dB\n",
                     (int) fs, late, 20.0 * std::log10 (peak + 1e-30), 10.0 * std::log10 (dif / (sig + 1e-30) + 1e-30),
                     20.0 * std::log10 (peak0 + 1e-30), 10.0 * std::log10 (dif0 / (sig + 1e-30) + 1e-30));
    }
}

/** A57 (ROUTING.md section 16.10): rt01-10 at 48 kHz, eleven points per sample, written as rows of 32-bit floats: VOICE IN,
    DISSOLVE A's input and output, RINGS IN and OUT, VOICE OUT, KORUPT's MIXED (left each), RINGS and DISSOLVE A running,
    the master (left), RINGS IN (right), ROOM's FILTER IN, FILTER, DELAY and REVERB OUT (left), FILTER IN (right), and KORUPT IN (left, right). rt01-6 (CONFIG 6) likewise. The probe reads; the render's digest is printed to show that no sample changed */
static int rt0110Probe (const std::string& file, int config = kMoves)
{
    constexpr int K = 18;
    std::vector<float> rows;
    rowProbe = [&rows] (const Engine& en) {
        const float x[K] = { en.heard (kResAudioIn, 0), en.heard (kDissolveAudioIn, 0), en.output (kDissolveAudioOut, 0), en.heard (kRingsAudioIn, 0),
                             en.output (kRingsAudioOut, 0), en.output (kResAudioOut, 0), en.output (kKoruptMixedOut, 0),
                             en.running (kNodeRings) ? 1.0f : 0.0f, en.running (kNodeDissolve) ? 1.0f : 0.0f, 0.0f, en.heard (kRingsAudioIn, 1),
                             en.heard (kFilterAudioIn, 0), en.output (kFilterAudioOut, 0), en.output (kDelayAudioOut, 0), en.output (kReverbAudioOut, 0), en.heard (kFilterAudioIn, 1),
                             en.heard (kKoruptAudioIn, 0), en.heard (kKoruptAudioIn, 1) };
        rows.insert (rows.end(), x, x + K);
    };
    Buf l, r;
    render (48000.0, config, l, r);
    rowProbe = nullptr;
    const size_t n = rows.size() / K;
    for (size_t i = 0; i < n && i < l.size(); ++i) rows[i * K + 9] = l[i];
    std::ofstream f (file, std::ios::binary);
    f.write (reinterpret_cast<const char*> (rows.data()), (std::streamsize) (rows.size() * sizeof (float)));
    std::printf ("rt01-%d at 48 kHz, probed: %zu samples of %d points; the render's digest %016llx (the oracle's %016llx)\n", config, n, K,
                 (unsigned long long) digest (l, r), (unsigned long long) kOracle[1][config]);
    return f ? 0 : 1;
}

/** A57 (ROUTING.md section 16.10): rt01-10's controlled experiments, 48 kHz, this engine. (a) RINGS IN replaced by A51's
    engine's (its probe file, OLD); (b) RINGS kept heard by a muted cable wherever DISSOLVE is not INSTEAD, so that it starts
    again at the move's block as A51's engine did (it does not: RD10 adopts the plan after its 5 ms fade, whatever hears it);
    (c) the two moves that start RINGS again one block earlier, so that the plan is adopted where A51's engine started it;
    (ac) the control: RINGS' output should then be A51's; (r) FILTER IN replaced by A51's engine's too; (k) KORUPT IN (rt01-6,
    CONFIG 6). Each writes
    the probe's points (probe-WHICH.f32) and the render (rt01-10-48000.f32) into DIR */
static int rt0110Experiment (const std::string& oldProbe, const std::string& dir, const std::string& which, int config = kMoves)
{
    constexpr int K = 18;
    if (which.find_first_of ("ark") != std::string::npos)
    {
        std::vector<float> all;
        std::ifstream g (oldProbe, std::ios::binary | std::ios::ate);
        const size_t bytes = (size_t) g.tellg(); g.seekg (0);
        all.resize (bytes / sizeof (float));
        g.read (reinterpret_cast<char*> (all.data()), (std::streamsize) bytes);
        replayRings.clear();
        const bool a = which.find ('a') != std::string::npos, room = which.find ('r') != std::string::npos, k = which.find ('k') != std::string::npos;
        for (size_t i = 0; i + K <= all.size(); i += K)
        {
            if (a) { replayRings.push_back (all[i + 3]); replayRings.push_back (all[i + 10]); }
            if (room) { replayRoom.push_back (all[i + 11]); replayRoom.push_back (all[i + 15]); }
            if (k) { replayKorupt.push_back (all[i + 16]); replayKorupt.push_back (all[i + 17]); }
        }
        std::printf ("replayed from %s: RINGS IN %zu samples, FILTER IN %zu samples, KORUPT IN %zu samples\n", oldProbe.c_str(), replayRings.size() / 2, replayRoom.size() / 2, replayKorupt.size() / 2);
    }
    ringsAtTheMove = which.find ('b') != std::string::npos;
    earlyRestarts = which.find ('c') != std::string::npos;
    std::vector<float> rows;
    rowProbe = [&rows] (const Engine& en) {
        const float x[K] = { en.heard (kResAudioIn, 0), en.heard (kDissolveAudioIn, 0), en.output (kDissolveAudioOut, 0), en.heard (kRingsAudioIn, 0),
                             en.output (kRingsAudioOut, 0), en.output (kResAudioOut, 0), en.output (kKoruptMixedOut, 0),
                             en.running (kNodeRings) ? 1.0f : 0.0f, en.running (kNodeDissolve) ? 1.0f : 0.0f, 0.0f, en.heard (kRingsAudioIn, 1),
                             en.heard (kFilterAudioIn, 0), en.output (kFilterAudioOut, 0), en.output (kDelayAudioOut, 0), en.output (kReverbAudioOut, 0), en.heard (kFilterAudioIn, 1),
                             en.heard (kKoruptAudioIn, 0), en.heard (kKoruptAudioIn, 1) };
        rows.insert (rows.end(), x, x + K);
    };
    keptRefused = false;
    Buf l, r;
    render (48000.0, config, l, r);
    rowProbe = nullptr; replayRings.clear(); replayRoom.clear(); replayKorupt.clear(); ringsAtTheMove = earlyRestarts = false;
    const size_t n = rows.size() / K;
    for (size_t i = 0; i < n && i < l.size(); ++i) rows[i * K + 9] = l[i];
    std::ofstream p (dir + "/probe-" + which + ".f32", std::ios::binary);
    p.write (reinterpret_cast<const char*> (rows.data()), (std::streamsize) (rows.size() * sizeof (float)));
    std::vector<float> lr (2 * l.size());
    for (size_t i = 0; i < l.size(); ++i) { lr[2 * i] = l[i]; lr[2 * i + 1] = r[i]; }
    std::ofstream o (dir + "/rt01-10-48000.f32", std::ios::binary);
    o.write (reinterpret_cast<const char*> (lr.data()), (std::streamsize) (lr.size() * sizeof (float)));
    std::printf ("rt01-%d at 48 kHz, experiment (%s): %zu samples; every cable accepted: %s; digest %016llx\n", config, which.c_str(), n, keptRefused ? "NO" : "yes", (unsigned long long) digest (l, r));
    return p && o && ! keptRefused ? 0 : 1;
}

// ---- A47 (section 14), re-registered by A57 (section 16.10's addendum; DISPOSITIONS.md section 5): one table of rows and
// one judge. The development rows only, until section 14.2's values are entered, in their own commit, before a candidate
// is sealed (section 14.4). Every number section 14.2 names is a field of the table, so entering them changes no code.
struct Tone { double hz, amp; };
struct A47Row
{
    std::string name;
    double fs = 48000.0;
    size_t block = 64, offset = 0;      // a change `offset` samples after the control tick at or before 1.5 s, at the next block's start
    double second = 0;                  // the reverse this long after a plan change, the block split there; 0: 0.5 s later, a change of its own
    double switchBack = 0;              // H2: the switch reversed this long after it, likewise
    std::vector<Tone> radio, local;
    bool korupt = true;                 // KORUPT's switch, wherever KORUPT is not what changes
    bool loopPlays = true;              // LOOP captures from 1/6 s and plays from 1 s; false: never pressed (the calibration, as RT-24f's and RT-18f's tests)
    double at1 = 1.5, at2 = 2.0;        // the change, and its reverse when it is a change of its own (the calibration: RT-24f's and RT-18f's 0.4 s and 0.8 s)
};
struct A47Table
{
    std::string name;
    std::vector<A47Row> rows;
    double panic[2] = {}, panicSwitch[2] = {};      // H5: PANIC this long after a plan change (in RD10's fade-out; apart, in its fade-in), and after the switch
    uint32_t seed = 0; int orders = 0;              // H6
    std::vector<double> h7Rates; std::vector<float> h7Levels;      // H7: the radio fixture's rates (of fs) and levels
    int rt08cRow = -1;                              // RT-08c: the row whose channel-1 cable is removed and restored, repeated
};
static A47Table a47Development()      // section 16.10's addendum: every shape of section 14.2, with values of their own
{
    const std::vector<Tone> one { { 1000.0, 0.5 } }, two { { 300.0, 0.25 }, { 2100.0, 0.25 } }, local { { 330.0, 0.4 } };
    A47Table t;
    t.name = "development";
    t.rows = {
        { "13-sample blocks, the change 13 samples after a control tick, 44.1 kHz, the radio 1 kHz at 0.5, KORUPT on", 44100.0, 13, 13, 0.0, 0.0, one, local, true },
        { "61-sample blocks, the change 997 samples after one, 48 kHz, the radio 300 Hz and 2.1 kHz at 0.25 each, KORUPT off", 48000.0, 61, 997, 0.0, 0.0, two, local, false },
        { "601-sample blocks, the reverse 1.5 ms after (RD10's fade-out), the switch's 9 ms after (mid-fade), 96 kHz, 1 kHz, KORUPT off", 96000.0, 601, 0, 0.0015, 0.009, one, local, false },
        { "1499-sample blocks, the reverse 7 ms after (its fade-in), the switch's 30 ms after (faded), 44.1 kHz, 300 Hz and 2.1 kHz, KORUPT on", 44100.0, 1499, 0, 0.007, 0.030, two, local, true } };
    t.panic[0] = 0.0025; t.panic[1] = 0.008; t.panicSwitch[0] = 0.0025; t.panicSwitch[1] = 0.013;
    t.seed = 12345u; t.orders = 16;
    t.h7Rates = { 0.73 }; t.h7Levels = { kRt07Levels[0], kRt07Levels[1], kRt07Levels[2] };
    t.rt08cRow = 1;
    return t;
}
static A47Table a47HeldOut() { A47Table t; t.name = "held out (section 14.2)"; return t; }      // not entered: section 14.4

/** A change's sample: `offset` after the control tick at or before `seconds`, at the next block's start (as `handover`) */
static size_t a47At (const A47Row& w, double seconds)
{
    const size_t at = (size_t) (seconds * w.fs) / Engine::kControlInterval * Engine::kControlInterval + w.offset;
    return (at + w.block - 1) / w.block * w.block;
}
/** What a plan hears (D3), as the engine's `hearing`: MASTER, and LOOP while it runs, and back through every cable */
static std::array<bool, kNumNodes> a47Hears (const RoutingPlan& p, bool loopRuns)
{
    std::array<bool, kNumNodes> h {};
    h[kNodeMaster] = true; h[kNodeLoop] = loopRuns;
    for (bool more = true; more;)
    {
        more = false;
        for (int i = 0; i < kNumInputs; ++i)
        {
            const int in = kFirstInput + i, to = ports[in].node;
            const bool there = to == kNodeVoice && ports[in].type == PortType::CV ? h[kNodeVoice] || h[kNodeRings] || h[kNodeDissolve] || h[kNodeDissolveB] || h[kNodeReference] : h[to];
            if (! there) continue;
            for (int k = 0; k < kMaxFanIn && p.source[i][k] >= 0; ++k) if (! h[ports[p.source[i][k]].node]) { h[ports[p.source[i][k]].node] = true; more = true; }
        }
    }
    return h;
}
static bool samePlan (const RoutingPlan& a, const RoutingPlan& b) { return std::memcmp (a.source, b.source, sizeof a.source) == 0; }
/** The audio inputs whose cables differ between two plans */
static std::vector<int> a47Changed (const RoutingPlan& a, const RoutingPlan& b)
{
    std::vector<int> v;
    for (int i = 0; i < kNumInputs; ++i)
        if (ports[kFirstInput + i].type == PortType::Audio && std::memcmp (a.source[i], b.source[i], sizeof a.source[i]) != 0) v.push_back (kFirstInput + i);
    return v;
}
static bool hasCable (const Graph& g, int from, int to) { for (int k = 0; k < g.size(); ++k) if (g[k].from == from && g[k].to == to) return true; return false; }
static std::string a47Cables (const Graph& a, const Graph& b)      // b's cables that a lacks, then a's that b lacks
{
    std::string s;
    for (int k = 0; k < b.size(); ++k) if (! hasCable (a, b[k].from, b[k].to)) s += std::string (s.empty() ? "" : ", ") + "+" + ports[b[k].from].id + " > " + ports[b[k].to].id;
    for (int k = 0; k < a.size(); ++k) if (! hasCable (b, a[k].from, a[k].to)) s += std::string (s.empty() ? "" : ", ") + "-" + ports[a[k].from].id + " > " + ports[a[k].to].id;
    return s.empty() ? "none" : s;
}
static float a47Tones (const std::vector<Tone>& v, double t, int phase)
{
    double x = 0;
    for (const auto& q : v) x += q.amp * std::sin (2.0 * 3.141592653589793 * q.hz * t + 2.0 * 3.141592653589793 * (double) phase / 8.0);
    return (float) x;
}
struct A47Take { Buf l, r; std::vector<Buf> o, in; std::vector<uint8_t> plan; std::vector<char> loop; };
/** One render, in the row's blocks, split at each of `cuts` (as a host splits its block at a change it renders
    sample-accurately). `act` at each block's start. The engine's adopted plan each sample, as an index into `known`
    (255: another), and whether LOOP runs. LOOP captures from 1/6 s and plays from 1 s. The sources silent from `mute`.
    `hook`: the probe's `replace`, with the sample's index */
using A47Hook = std::function<void (size_t, int, float&, float&, const Engine&)>;
static A47Take a47Render (const A47Row& w, int phase, size_t n, std::vector<size_t> cuts, const std::function<void (size_t, Controls&, Engine&)>& act,
                          const std::vector<int>& outs, const std::vector<int>& ins, const std::vector<RoutingPlan>& known, size_t mute = SIZE_MAX, const A47Hook& hook = {})
{
    const double fs = w.fs;
    auto e = std::make_unique<Engine>();
    e->prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    A47Take t;
    t.l.assign (n, 0.0f); t.r.assign (n, 0.0f); t.o.assign (2 * outs.size(), Buf (n)); t.in.assign (2 * ins.size(), Buf (n)); t.plan.assign (n, 255); t.loop.assign (n, 0);
    Buf radio (n), local (n);
    for (size_t i = 0; i < n; ++i)
    {
        const double s = (double) i / fs;
        radio[i] = i < mute ? a47Tones (w.radio, s, phase) : 0.0f;
        local[i] = i < mute ? a47Tones (w.local, s, phase) : 0.0f;
    }
    size_t k = 0;
    e->eachSample = [&] (const Engine& en) {
        for (size_t j = 0; j < outs.size(); ++j) { t.o[2 * j][k] = en.output (outs[j], 0); t.o[2 * j + 1][k] = en.output (outs[j], 1); }
        for (size_t j = 0; j < ins.size(); ++j) { t.in[2 * j][k] = en.heard (ins[j], 0); t.in[2 * j + 1][k] = en.heard (ins[j], 1); }
        for (size_t q = 0; q < known.size(); ++q) if (samePlan (en.adoptedPlan(), known[q])) { t.plan[k] = (uint8_t) q; break; }
        t.loop[k] = en.looper().capturing() || en.looper().sounding();
        ++k;
    };
    if (hook) e->replace = [&hook, &k, &en = *e] (int in, float& l, float& r) { hook (k, in, l, r, en); };
    const size_t press1 = (size_t) (fs / 6.0), play = (size_t) fs;
    for (size_t i = 0; i < n;)
    {
        size_t end = std::min (n, (i / w.block + 1) * w.block);
        for (const size_t s : cuts) if (s > i && s < end) end = s;
        act (i, c, *e);
        for (const size_t p : { press1, play }) if (w.loopPlays && p >= i && p < end) ++c.la[kLoopCapture];
        e->process (&radio[i], &radio[i], &local[i], &t.l[i], &t.r[i], (int) (end - i), c);
        i = end;
    }
    return t;
}
/** A plan change of H1, H3 or H4: `from` until the change, `to` after it, and back */
struct A47Change { std::string group, name; PatchState from, to; int korupt = -1; };      // korupt: -1, the row's
static std::vector<A47Change> a47Changes()
{
    std::vector<A47Change> v;
    const int nine[] = { kLoopAudioIn, kKoruptAudioIn, kDissolveAudioIn, kRingsAudioIn, kFilterAudioIn, kDelayAudioIn, kReverbAudioIn, kMixerIn1, kMasterAudioIn };
    for (const int in : nine)      // H1: each cable of "WILDBAND" (by migration) into the nine inputs that had normals, removed; ROOM on for its three
    {
        const bool room = in == kFilterAudioIn || in == kDelayAudioIn || in == kReverbAudioIn;
        const PatchState p = legacyInstrument (Controls::kPlayedDissolve, room ? 1 : 0);
        int cables = 0;
        for (int k = 0; k < p.graph.size(); ++k)
        {
            if (p.graph[k].to != in) continue;
            ++cables;
            PatchState q = p;
            q.graph.disconnect (p.graph[k].from, in);
            v.push_back ({ "H1", std::string (ports[p.graph[k].from].id) + " > " + ports[in].id + " removed" + (room ? ", ROOM on" : ""), p, q });
        }
        if (cables == 0) v.push_back ({ "H1", std::string ("no cable into ") + ports[in].id + " in \"WILDBAND\"", p, p });
    }
    Legacy L { legacyDefault(), 0, Controls::kPlayedDissolve };
    for (const bool kor : { true, false })      // H3: the return that replaced IN VOICE, removed: the place-off patch
    {
        Legacy off = L;
        (kor ? off.koruptVoice : off.loopVoice) = 0;
        v.push_back ({ "H3", kor ? "KORUPT's return removed (its place off)" : "LOOP's return removed (its place off), LOOP playing", migrate (L), migrate (off) });
    }
    const struct { const char* name; std::vector<Cable> cables; int space, korupt; } inserts[] = {      // H4: swapped against MIX OUT > MASTER IN
        { "(i) MIX OUT into FILTER IN, REVERB OUT into MASTER IN, ROOM off", { { kMixerMixOut, kFilterAudioIn }, { kReverbAudioOut, kMasterAudioIn } }, 0, -1 },
        { "(ii) the same, ROOM on", { { kMixerMixOut, kFilterAudioIn }, { kReverbAudioOut, kMasterAudioIn } }, 1, -1 },
        { "(iii) MIX OUT into DELAY IN, DELAY OUT into MASTER IN", { { kMixerMixOut, kDelayAudioIn }, { kDelayAudioOut, kMasterAudioIn } }, 0, -1 },
        { "(iv) LOCAL into MASTER IN", { { kLocalAudioOut, kMasterAudioIn } }, 0, -1 },
        { "(v) MIX OUT into KORUPT IN (on), MIXED into MASTER IN", { { kMixerMixOut, kKoruptAudioIn }, { kKoruptMixedOut, kMasterAudioIn } }, 0, 1 },
        { "(vi) MIX OUT into DISSOLVE IN, DISSOLVE OUT into MASTER IN", { { kMixerMixOut, kDissolveAudioIn }, { kDissolveAudioOut, kMasterAudioIn } }, 0, -1 } };
    for (const auto& x : inserts)
    {
        Legacy a = L, b = L;
        a.space = b.space = x.space;
        for (const auto& k : x.cables) b.cables.connect (k.from, k.to);
        v.push_back ({ "H4", std::string ("insert ") + x.name, migrate (a), migrate (b), x.korupt });
    }
    return v;
}
static std::string a47Ms (size_t a, size_t b, double fs) { return decimals (1000.0 * ((double) a - (double) b) / fs, 2) + " ms"; }
static float a47Cable (float x) { return std::isfinite (x) ? std::min (Engine::cableLimit, std::max (-Engine::cableLimit, x)) : 0.0f; }      // an audio cable's read, as the engine's (RD12)
/** What an input reads from a plan's cables, ungated, from the outputs as they are now: `read`'s sum, in its order */
static void a47Sum (const RoutingPlan& p, int in, const Engine& e, float& l, float& r)
{
    l = r = 0.0f;
    const auto* s = p.source[in - kFirstInput];
    for (int k = 0; k < kMaxFanIn && s[k] >= 0; ++k) { l += a47Cable (e.output (s[k], 0)); r += a47Cable (e.output (s[k], 1)); }
}
/** RT-08's measure (`switchClean`'s), for a change at `first` whose last part is at `last` (a pair; `last == first` for one
    change): the largest step and 10 ms RMS in the 40 ms from `first`, against the larger of the 100 ms before `first`
    and the 100 ms from 60 ms after `last` (section 16.10's addendum) */
struct A47Measure { float step, steady, env, envSteady; bool ok() const { return step <= 1.1f * steady + 1.0e-7f && env <= envSteady * std::pow (10.0f, 0.5f / 20.0f) + 1.0e-7f; } };
static A47Measure a47Measure (const Buf& y, size_t first, size_t last, double fs)
{
    const size_t w = (size_t) (0.1 * fs), d = (size_t) (0.04 * fs), a = last + (size_t) (0.06 * fs);
    return { maxStep (y, first, d), std::max (maxStep (y, first - w, w), maxStep (y, a, w)),
             maxEnvelope (y, first, d, fs), std::max (maxEnvelope (y, first - w, w, fs), maxEnvelope (y, a, w, fs)) };
}
static std::string said (const A47Measure& m) { return "step " + decimals (m.step / std::max (1.0e-9f, m.steady), 2) + " x, envelope " + decimals (20.0 * std::log10 ((m.env + 1e-12) / (m.envSteady + 1e-12)), 2) + " dB"; }
/** RT-24f's input guard: the largest step in the 40 ms from `first`, the input counted as zero before it (a node that does
    not run reads nothing), over its steady step (the 100 ms from 60 ms after) */
static float a47Guard (const Buf& x, size_t first, double fs)
{
    const size_t d = (size_t) (0.04 * fs);
    float step = std::abs (x[first]);
    for (size_t i = first + 1; i < first + d; ++i) step = std::max (step, std::abs (x[i] - x[i - 1]));
    return step / std::max (1.0e-9f, maxStep (x, first + (size_t) (0.06 * fs), (size_t) (0.1 * fs)));
}
static bool a47Finite (const A47Take& t) { for (size_t i = 0; i < t.l.size(); ++i) if (! std::isfinite (t.l[i]) || ! std::isfinite (t.r[i]) || std::abs (t.l[i]) > Engine::kCeiling || std::abs (t.r[i]) > Engine::kCeiling) return false; return true; }
static size_t a47Loudest (const Buf& y, size_t from, size_t to) { size_t k = from; for (size_t i = from; i < to; ++i) if (std::abs (y[i]) > std::abs (y[k])) k = i; return k; }
/** Reported: where in the 40 ms from `first` the largest step and the loudest 10 ms (the measure's) fall */
static std::string a47Where (const Buf& y, size_t first, double fs)
{
    const size_t d = (size_t) (0.04 * fs), w = (size_t) std::lround (0.010 * fs), hop = (size_t) std::lround (0.001 * fs);
    size_t ks = first, ke = first;
    float ms = -1.0f;
    double me = -1.0;
    for (size_t i = first; i < first + d; ++i) if (std::abs (y[i] - y[i - 1]) > ms) { ms = std::abs (y[i] - y[i - 1]); ks = i; }
    for (size_t i = first; i + w <= first + d; i += hop) { double s = 0; for (size_t k = i; k < i + w; ++k) s += (double) y[k] * y[k]; if (s > me) { me = s; ke = i; } }
    return "its largest step at " + a47Ms (ks, first, fs) + ", its loudest 10 ms from " + a47Ms (ke, first, fs);
}

struct A47Tally { int controls = 0, met = 0, identities = 0, identitiesMet = 0; std::string notMet; };
/** H1, H3 and H4's judge (section 16.10's addendum): one change and its reverse, or a pair, classified by what the engine
    adopts; RT-08's bounds with the instant step's control where no processor becomes active again, the restated RT-24f
    where one does; the identity at every changed input; MASTER IN without a cable silent; H4's master as RT-24(d) */
static void a47PlanChange (const A47Row& w, const std::string& tag, const A47Change& ch, A47Tally& tally)
{
    const double fs = w.fs;
    const RoutingPlan P = RoutingPlan::fromGraph (ch.from.graph), Q = RoutingPlan::fromGraph (ch.to.graph);
    const auto changed = a47Changed (P, Q);
    const std::string what = "A47 " + ch.group + " " + tag + ", " + ch.name;
    if (changed.empty()) { check (false, what + ": nothing to change (" + a47Cables (ch.from.graph, ch.to.graph) + ")"); return; }
    const bool pair = w.second > 0;
    const size_t h1 = a47At (w, w.at1), h2 = pair ? h1 + (size_t) std::lround (w.second * fs) : a47At (w, w.at2), n = h2 + (size_t) (0.25 * fs);
    const size_t d = (size_t) (0.04 * fs), settle = (size_t) (0.01 * fs);
    const int kor = ch.korupt >= 0 ? ch.korupt : w.korupt ? 1 : 0;
    const auto act = [&] (bool cold) { return [&, cold] (size_t i, Controls& c, Engine&) {      // cold: the plan in between from the start (RT-24f)
        if (i == 0) apply (cold ? ch.to : ch.from, c);
        if (i == h1 && ! cold) apply (ch.to, c);
        if (i == h2) apply (ch.from, c);
        c.korupt = kor; }; };
    std::vector<int> ins = changed;
    if (std::find (ins.begin(), ins.end(), kMasterAudioIn) == ins.end()) ins.push_back (kMasterAudioIn);
    const auto idx = [&ins] (int in) { return (size_t) (std::find (ins.begin(), ins.end(), in) - ins.begin()); };
    // The identity (section 16.10): once a plan is adopted and its fade is done, each changed input reads exactly that plan's
    // cables (exact zeros where it has none: read from the record, since `read` is not called for an input without a cable).
    // Its control, only for H1's and H3's inputs with more than one cable (the addendum): while the change is in use, the
    // same sum as if the removed cables still contributed (both plans' cables) must differ. [0]: the change's plan in use;
    // [1]: "WILDBAND"'s again
    Graph both = ch.from.graph;
    for (int k = 0; k < ch.to.graph.size(); ++k) if (! hasCable (both, ch.to.graph[k].from, ch.to.graph[k].to)) both.connect (ch.to.graph[k].from, ch.to.graph[k].to);
    const RoutingPlan U = RoutingPlan::fromGraph (both);
    const auto multi = [&] (int in) { return (ch.group == "H1" || ch.group == "H3") && U.source[in - kFirstInput][1] >= 0; };
    size_t checked[2] = {}, off[2] = {}, controlChecked = 0, controlOff = 0, since = 0;
    int cur = -2;
    const A47Hook identity = [&] (size_t k, int in, float& l, float& r, const Engine& e) {
        const int now = samePlan (e.adoptedPlan(), Q) ? 0 : samePlan (e.adoptedPlan(), P) ? 1 : -1;
        if (now != cur) { cur = now; since = k; }
        if (std::find (changed.begin(), changed.end(), in) == changed.end() || k < h1 || now < 0) return;
        const size_t req = k >= h2 ? h2 : h1;
        if (k < std::max (since + settle, req + 2 * settle)) return;
        float el, er;
        a47Sum (now == 0 ? Q : P, in, e, el, er);
        ++checked[now]; off[now] += el != l || er != r;
        if (now == 0 && multi (in)) { float cl, cr; a47Sum (U, in, e, cl, cr); ++controlChecked; controlOff += cl != l || cr != r; }
    };
    const auto u0 = a47Render (w, 0, n, { h1, h2 }, act (false), {}, ins, { P, Q }, SIZE_MAX, identity);
    size_t q1 = SIZE_MAX, p2 = SIZE_MAX;      // Q's adoption; "WILDBAND"'s again after it
    for (size_t i = h1; i < n && p2 == SIZE_MAX; ++i) { if (q1 == SIZE_MAX && u0.plan[i] == 1) q1 = i; if (q1 != SIZE_MAX && u0.plan[i] == 0) p2 = i; }
    {
        int now0 = -2;
        size_t since0 = 0;
        for (size_t i = h1; i < n; ++i)      // the changed inputs without a cable in the plan in use: exact zeros, from the record
        {
            const int now = u0.plan[i] == 1 ? 0 : u0.plan[i] == 0 ? 1 : -1;
            if (now != now0) { now0 = now; since0 = i; }
            if (now < 0 || i < std::max (since0 + settle, (i >= h2 ? h2 : h1) + 2 * settle)) continue;
            for (const int in : changed)
                if ((now == 0 ? Q : P).source[in - kFirstInput][0] < 0) { ++checked[now]; off[now] += u0.in[2 * idx (in)][i] != 0.0f || u0.in[2 * idx (in) + 1][i] != 0.0f; }
        }
        std::string ids;
        bool anyMulti = false;
        for (const int in : changed) { ids += std::string (ids.empty() ? "" : ", ") + ports[in].id; anyMulti = anyMulti || multi (in); }
        const bool needControl = anyMulti && checked[0] > 0, met = ! needControl || controlOff > 0;
        if (needControl) { ++tally.identities; tally.identitiesMet += met; }
        const std::string inUse = checked[0] > 0 ? "exactly its cables in " + std::to_string (checked[0] - off[0]) + " of " + std::to_string (checked[0]) + " reads"
                                : pair && q1 == SIZE_MAX ? "not applicable: the plan in between never adopted"
                                : pair ? "not applicable: adopted, never settled before the reverse" : "NO reads checked";
        const std::string control = ! anyMulti ? "one cable per input: no control (RT-20(d)'s exact zeros)"
                                  : ! needControl ? "its control not applicable (nothing read with the change in use)"
                                  : "its control (as if the removed cables still contributed) differs in " + std::to_string (controlOff) + " of " + std::to_string (controlChecked)
                                        + (met ? "" : ": NOT MET, the identity's verdict invalid");
        check (off[0] == 0 && off[1] == 0 && checked[1] > 0 && (pair || checked[0] > 0) && met,
               what + ": the identity at " + ids + " (" + a47Cables (ch.from.graph, ch.to.graph) + "): with the change in use, " + inUse + "; restored, exactly \"WILDBAND\"'s in "
               + std::to_string (checked[1] - off[1]) + " of " + std::to_string (checked[1]) + "; " + control);
    }
    if (! pair && q1 != SIZE_MAX)
    {
        const size_t a = std::max (q1 + settle, h1 + 2 * settle);
        if (Q.source[kMasterAudioIn - kFirstInput][0] < 0)      // RT-24(c), RT-29: MASTER IN without a cable, exact silence
            check (zeros (Buf (u0.l.begin() + (std::ptrdiff_t) a, u0.l.begin() + (std::ptrdiff_t) h2)) && zeros (Buf (u0.r.begin() + (std::ptrdiff_t) a, u0.r.begin() + (std::ptrdiff_t) h2)),
                   what + ": MASTER IN without a cable, exact silence at the master once the change is adopted and faded");
        if (ch.group == "H4")      // RT-24(d): the master the ceiling of 2 LEVEL^2 the insert's output, exactly
        {
            const float g = 2.0f * paramDefaults[kLevel] * paramDefaults[kLevel];
            size_t bad = 0;
            for (size_t i = a; i < h2; ++i)
                bad += u0.l[i] != Engine::kCeiling * std::tanh (g * u0.in[2 * idx (kMasterAudioIn)][i] / Engine::kCeiling) || u0.r[i] != Engine::kCeiling * std::tanh (g * u0.in[2 * idx (kMasterAudioIn) + 1][i] / Engine::kCeiling);
            check (bad == 0, what + ": RT-24(d), the master the ceiling of 2 LEVEL^2 what MASTER IN reads, exactly, once adopted (" + std::to_string (bad) + " samples differ)");
        }
    }
    // The changes judged: one and its reverse 0.5 s later, or the pair as one (from the first; the plan the engine adopted in between decides)
    struct Judged { const char* part; size_t first, last; const RoutingPlan* between; const RoutingPlan* final; };
    std::vector<Judged> judged;
    if (! pair) judged = { { "the change", h1, h1, &P, &Q }, { "its reverse", h2, h2, &Q, &P } };
    else judged = { { q1 != SIZE_MAX ? "the pair (the plan in between adopted)" : "the pair (the plan in between never adopted)", h1, h2, q1 != SIZE_MAX ? &Q : &P, &P } };
    // The instant step's control (section 14.3; RT-24(f)'s setup): the changed inputs switched instantly by the probe, at the
    // master's largest sample in the 40 ms after each change (for a pair, the first's before the second)
    const size_t kc1 = a47Loudest (u0.l, h1, pair ? h2 : h1 + d), kc2 = a47Loudest (u0.l, h2, pair ? std::max (h2 + 1, h1 + d) : h2 + d);
    std::vector<char> replaced (n, 0);      // reported: where the probe's switch changed what an input read
    const A47Hook instant = [&] (size_t k, int in, float& l, float& r, const Engine& e) {
        if (std::find (changed.begin(), changed.end(), in) == changed.end() || k < h1) return;
        const float ol = l, orr = r;
        a47Sum (k < kc1 || k >= kc2 ? P : Q, in, e, l, r);
        if (l != ol || r != orr) replaced[k] = 1; };
    const auto inst0 = a47Render (w, 0, n, { h1, h2 }, act (false), {}, ins, { P, Q }, SIZE_MAX, instant);
    const std::vector<char> replaced0 = replaced;
    const auto at = [&] (size_t i) { return i == SIZE_MAX ? std::string ("never") : a47Ms (i, h1, fs); };
    if (pair)
        std::printf ("  report  %s, the pair's instants from the first change: the second at %s; the plan in between adopted at %s; \"WILDBAND\"'s again at %s\n",
                     what.c_str(), at (h2).c_str(), at (q1).c_str(), at (p2).c_str());
    for (const auto& j : judged)
    {
        const bool loop = u0.loop[j.first] != 0;
        const auto hP = a47Hears (P, loop), hB = a47Hears (*j.between, loop), hF = a47Hears (*j.final, loop);
        std::vector<int> again;
        std::string againNames;
        for (int node = 0; node < kNumNodes; ++node)
            if (node != kNodeLoop && node != kNodeMaster && node != kNodeRadio && node != kNodeLocal && node != kNodeMic && hF[(size_t) node] && ! hB[(size_t) node] && hP[(size_t) node]) again.push_back (node);
        for (const int node : again) for (int p = 0; p < kNumPorts; ++p) if (ports[p].node == node) { const std::string id = ports[p].id; againNames += (againNames.empty() ? "" : ", ") + id.substr (0, id.find ('.')); break; }
        const std::string here = what + ", " + j.part;
        if (again.empty())
        {   // RT-08's bounds, at the master, both sides, with the instant step's control
            const A47Measure ml = a47Measure (u0.l, j.first, j.last, fs), mr = a47Measure (u0.r, j.first, j.last, fs);
            const A47Measure cl = a47Measure (inst0.l, j.first, j.last, fs), cr = a47Measure (inst0.r, j.first, j.last, fs);
            const bool met = cl.step > 1.1f * cl.steady || cr.step > 1.1f * cr.steady;
            ++tally.controls; tally.met += met;
            if (! met) tally.notMet += (tally.notMet.empty() ? "" : "; ") + tag + " " + ch.group + " " + ch.name + ", " + j.part;
            const bool bounds = ml.ok() && mr.ok();
            check (a47Finite (u0) && bounds && met, here + ": no processor active again, RT-08's bounds at the master " + (bounds ? "met" : "NOT met") + " (L " + said (ml) + "; R " + said (mr)
                                                    + "); the instant step's control " + (met ? "met (" : "NOT MET, the set's verdict invalid (") + said (cl) + ")");
            // Reported (L40): did the control land, and did it reach the master in the window?
            size_t reads = 0, diff = SIZE_MAX;
            float jumpAt = 0, most = 0;
            for (size_t i = j.first; i < j.first + d; ++i)
            {
                reads += replaced0[i] != 0;
                const float dl = std::max (std::abs (inst0.l[i] - u0.l[i]), std::abs (inst0.r[i] - u0.r[i]));
                if (dl > 0 && diff == SIZE_MAX) diff = i;
                most = std::max (most, dl);
            }
            for (const int in : changed)
                for (int sd = 0; sd < 2; ++sd)
                {
                    const A47Measure mi = a47Measure (inst0.in[2 * idx (in) + (size_t) sd], j.first, j.last, fs);
                    jumpAt = std::max (jumpAt, mi.step / std::max (1.0e-9f, mi.steady));
                }
            std::printf ("  report  %s: the control landed in %zu reads of the 40 ms; the switched inputs' largest step %.2f x their steady; the master %s%s\n", here.c_str(), reads, jumpAt,
                         diff == SIZE_MAX ? "the same as the measured render throughout the 40 ms (no path within the window)"
                                          : ("first differs from the measured render " + a47Ms (diff, j.first, fs) + " after the change, by at most " + decimals (most, 4)
                                             + " (the steady's largest step " + decimals (std::max (cl.steady, cr.steady), 4) + ")").c_str(),
                         pair ? ("; measured, L " + a47Where (u0.l, j.first, fs) + "; R " + a47Where (u0.r, j.first, fs)).c_str() : "");
            continue;
        }
        // The restated RT-24f, at 8 input phases: the step against the equivalent cold start's, the envelope, the input guard,
        // and its two controls, (n1) the change made instantly, (n2) the first guarded input read ungated from the adoption
        size_t adopt = SIZE_MAX;
        for (size_t i = j.last; i < n && adopt == SIZE_MAX; ++i) if (u0.plan[i] == 0) adopt = i;
        std::vector<int> guarded;
        for (int in = kFirstInput; in < kFirstInput + kNumInputs; ++in)
        {
            if (ports[in].type != PortType::Audio || std::find (again.begin(), again.end(), ports[in].node) == again.end()) continue;
            int cables = 0, throughout = 0;
            bool fit = true;
            for (int k = 0; k < kMaxFanIn && j.final->source[in - kFirstInput][k] >= 0; ++k)
            {
                ++cables;
                const int src = ports[j.final->source[in - kFirstInput][k]].node;
                const bool steady = src == kNodeRadio || src == kNodeLocal || src == kNodeMic || (src == kNodeLoop ? loop : hB[(size_t) src] && hF[(size_t) src]);
                throughout += steady; fit = fit && steady;
            }
            if (cables > 0 && fit && throughout > 0) guarded.push_back (in);
        }
        std::string guardNames;
        for (const int in : guarded) guardNames += std::string (guardNames.empty() ? "" : ", ") + ports[in].id;
        std::vector<int> gins = guarded;
        float worstStep = 0, worstGuard = 0;
        double worstEnv = -1.0e9, worstColdEnv = -1.0e9, sideEnv[2] = { -1.0e9, -1.0e9 };
        float sideStep[2] = {};
        bool finite = true;
        int n1Need = 0, n1Hit = 0, n2Need = 0, n2Hit = 0;
        std::string where0;
        for (int k = 0; k < 8 && adopt != SIZE_MAX; ++k)
        {
            const auto u = a47Render (w, k, n, { h1, h2 }, act (false), {}, gins, { P, Q });
            const auto cold = a47Render (w, k, n, { h1, h2 }, act (true), {}, {}, { P, Q });
            const auto n1 = a47Render (w, k, n, { h1, h2 }, act (false), {}, ins, { P, Q }, SIZE_MAX, instant);
            if (k == 0) where0 = "measured, L " + a47Where (u.l, j.first, fs) + "; R " + a47Where (u.r, j.first, fs) + "; the cold start, L " + a47Where (cold.l, j.first, fs) + "; R " + a47Where (cold.r, j.first, fs);
            const int g = guarded.empty() ? -1 : guarded[0];
            const auto n2 = a47Render (w, k, n, { h1, h2 }, act (false), {}, gins, { P, Q }, SIZE_MAX, A47Hook ([&] (size_t at, int in, float& l, float& r, const Engine& e) {
                if (in == g && at >= adopt && at < adopt + d) a47Sum (*j.final, in, e, l, r); }));
            finite = finite && a47Finite (u);
            for (const Buf* side : { &u.l, &u.r })
            {
                const Buf& coldSide = side == &u.l ? cold.l : cold.r;
                const float coldStep = maxStep (coldSide, j.first, d);
                worstStep = std::max (worstStep, maxStep (*side, j.first, d) / std::max (1.0e-9f, coldStep));
                const A47Measure m = a47Measure (*side, j.first, j.last, fs), mc = a47Measure (coldSide, j.first, j.last, fs);
                worstEnv = std::max (worstEnv, 20.0 * std::log10 ((m.env + 1e-12) / (m.envSteady + 1e-12)));
                const size_t sdx = side == &u.l ? 0 : 1;      // reported apart: RT-24f's and RT-18f's own tests judge the left side only
                sideEnv[sdx] = std::max (sideEnv[sdx], 20.0 * std::log10 ((m.env + 1e-12) / (m.envSteady + 1e-12)));
                sideStep[sdx] = std::max (sideStep[sdx], maxStep (*side, j.first, d) / std::max (1.0e-9f, coldStep));
                worstColdEnv = std::max (worstColdEnv, 20.0 * std::log10 ((mc.env + 1e-12) / (mc.envSteady + 1e-12)));
                const Buf& n1Side = side == &u.l ? n1.l : n1.r;
                const size_t sd = side == &u.l ? 0 : 1;
                float jump = 0;      // the instant switch's own jump (section 16.10's n1): at the switched inputs, where the probe switches them
                for (const size_t kc : { kc1, kc2, adopt })
                    if (kc != SIZE_MAX && kc >= j.first && kc < j.first + d)
                        for (const int in : changed) jump = std::max (jump, std::abs (n1.in[2 * idx (in) + sd][kc] - n1.in[2 * idx (in) + sd][kc - 1]));
                const bool need = jump > 1.1f * coldStep;
                n1Need += need; n1Hit += need && maxStep (n1Side, j.first, d) > 1.1f * coldStep;
            }
            for (size_t q = 0; q < gins.size(); ++q) worstGuard = std::max ({ worstGuard, a47Guard (u.in[2 * q], adopt, fs), a47Guard (u.in[2 * q + 1], adopt, fs) });
            if (g >= 0)
            {
                const float st = std::max (1.0e-9f, maxStep (u.in[0], adopt + (size_t) (0.06 * fs), (size_t) (0.1 * fs)));
                const bool need = std::abs (n2.in[0][adopt]) / st > 1.1f;
                n2Need += need; n2Hit += need && std::max (a47Guard (n2.in[0], adopt, fs), a47Guard (n2.in[1], adopt, fs)) > 1.1f;
            }
        }
        const bool controls = n1Need > 0 && n1Hit == n1Need && n2Need > 0 && n2Hit == n2Need;
        check (adopt != SIZE_MAX && finite && worstStep <= 1.1f && worstEnv <= 0.5 && ! guarded.empty() && worstGuard <= 1.1f && controls,
               here + ": active again: " + againNames + "; the restated RT-24f at 8 phases: the master's step at most " + decimals (worstStep, 2) + " x the equivalent cold start's (1.1), its envelope at most "
               + decimals (worstEnv, 2) + " dB (+0.5), " + (finite ? "finite and within the ceiling" : "NOT finite or above the ceiling") + "; the input guard (" + (guardNames.empty() ? "no input" : guardNames)
               + ") at most " + decimals (worstGuard, 2) + " x (1.1); adopted " + (adopt == SIZE_MAX ? "never" : a47Ms (adopt, j.last, fs) + " after") + "; controls: (n1) " + std::to_string (n1Hit) + " of "
               + std::to_string (n1Need) + ", (n2) " + std::to_string (n2Hit) + " of " + std::to_string (n2Need) + (controls ? "" : ": NOT MET, the set's verdict invalid"));
        std::printf ("  report  %s: by side, the step against the cold start's L %.2f x, R %.2f x; the envelope L %.2f dB, R %.2f dB\n", here.c_str(), sideStep[0], sideStep[1], sideEnv[0], sideEnv[1]);
        std::printf ("  report  %s: the cold start's own envelope at most %.2f dB over its steady; (n1) counted per phase and side where the switched inputs' own jump exceeds 1.1 x the cold start's step; %s\n",
                     here.c_str(), worstColdEnv, where0.c_str());
    }
}
/** H2 (section 14.1, restated: DISPOSITIONS.md section 5): KORUPT's switch, no plan change. RT-18(f)'s measure at the
    master (no instant control: section 14.3), on and off, a pair judged as one; once faded off, RT-18(a)'s identity */
static void a47Switch (const A47Row& w, const std::string& tag, std::vector<std::pair<std::string, PatchState>> setups = {})      // setups: H2's three unless given (the calibration)
{
    const double fs = w.fs;
    Legacy L { legacyDefault(), 0, Controls::kPlayedDissolve };
    Legacy two = L, three = L;
    two.cables.connect (kLocalAudioOut, kKoruptAudioIn);
    three.cables.connect (kLocalAudioOut, kKoruptAudioIn); three.cables.connect (kKoruptMixedOut, kMixerIn2); three.koruptVoice = 0;
    if (setups.empty()) setups = { { "(i) in the voice's chain", migrate (L) }, { "(ii) LOCAL cabled into KORUPT IN, in the voice", migrate (two) },
                                   { "(iii) the same, MIXED cabled into IN 2, in no chain", migrate (three) } };
    const bool pair = w.switchBack > 0;
    const size_t h1 = a47At (w, w.at1), h2 = pair ? h1 + (size_t) std::lround (w.switchBack * fs) : a47At (w, w.at2), n = h2 + (size_t) (0.25 * fs), faded = (size_t) (0.025 * fs);
    const std::vector<int> outs { kKoruptMixedOut, kKoruptSquareOut, kKoruptOscillatorOut, kKoruptSubharmonicOut, kKoruptLockOut, kKoruptTrackingOut, kKoruptGlitchOut };
    for (const auto& x : setups)
        for (const int first : { 1, 0 })      // switched on first, then off first
        {
            const RoutingPlan P = RoutingPlan::fromGraph (x.second.graph);
            const auto t = a47Render (w, 0, n, { h1, h2 }, [&] (size_t i, Controls& c, Engine&) {
                if (i == 0) apply (x.second, c);
                c.korupt = i < h1 ? 1 - first : i < h2 ? first : 1 - first; }, outs, { kKoruptAudioIn }, { P });
            const std::string what = "A47 H2 " + tag + ", KORUPT's switch " + x.first + (first ? ", on" : ", off");
            std::vector<std::pair<std::string, std::pair<size_t, size_t>>> judged;
            if (pair) judged.push_back ({ first ? " and back off (a pair)" : " and back on (a pair)", { h1, h2 } });
            else { judged.push_back ({ "", { h1, h1 } }); judged.push_back ({ first ? ", then off" : ", then on", { h2, h2 } }); }
            for (const auto& j : judged)
            {
                const A47Measure ml = a47Measure (t.l, j.second.first, j.second.second, fs), mr = a47Measure (t.r, j.second.first, j.second.second, fs);
                check (a47Finite (t) && ml.ok() && mr.ok(), what + j.first + ": RT-18(f)'s measure at the master (L " + said (ml) + "; R " + said (mr) + "); no plan change, so no instant control (section 14.3)");
                if (pair)
                    std::printf ("  report  %s%s: the switch back at %s, faded at 20 ms; L %s; R %s\n",
                                 what.c_str(), j.first.c_str(), a47Ms (h2, h1, fs).c_str(), a47Where (t.l, h1, fs).c_str(), a47Where (t.r, h1, fs).c_str());
            }
            // RT-18(a), once faded off: MIXED its input exactly; SQUARE, OSC, SUB and the control outputs 0
            const size_t from = (first ? h2 : h1) + faded, to = first ? n : h2;
            if (from >= to) continue;
            size_t mixed = 0, others = 0;
            for (size_t i = from; i < to; ++i)
            {
                mixed += t.o[0][i] != t.in[0][i] || t.o[1][i] != t.in[1][i];
                for (size_t q = 2; q < t.o.size(); ++q) others += t.o[q][i] != 0.0f;
            }
            check (mixed == 0 && others == 0 && sounds (Buf (t.in[0].begin() + (std::ptrdiff_t) from, t.in[0].begin() + (std::ptrdiff_t) to)),
                   what + ": once faded off, RT-18(a): MIXED its input exactly (" + std::to_string (mixed) + " samples differ), SQUARE, OSC, SUB and the control outputs 0 (" + std::to_string (others) + " not)");
        }
}
/** H5: PANIC during H1's channel-1 cable removed, H2 (i), H3's LOOP return removed and H4 (i) swapped in, at the table's two
    instants (in RD10's fade-out; apart, in its fade-in; for the switch, its own). RT-12: exact silence at the master and every
    audio output from 25 ms after (the sources silent from PANIC, as the instrument's holds); the patch unchanged: the plan
    requested is the one the engine has adopted; nothing comes back without its gesture */
static void a47Panic (const A47Row& w, const std::string& tag, const A47Table& tb)
{
    const double fs = w.fs;
    const auto changes = a47Changes();
    const A47Change* picked[3] = {};
    for (const auto& ch : changes)
    {
        if (ch.group == "H1" && ch.name.find ("> mixer.in_1") != std::string::npos) picked[0] = &ch;
        if (ch.group == "H3" && ch.name.find ("LOOP") == 0) picked[1] = &ch;
        if (ch.group == "H4" && ch.name.find ("(i) ") != std::string::npos) picked[2] = &ch;
    }
    const size_t h = a47At (w, 1.5);
    const auto judge = [&] (const std::string& what, size_t at, const std::function<void (size_t, Controls&, Engine&)>& act, const RoutingPlan& want) {
        const size_t n = at + (size_t) (0.3 * fs), quiet = at + (size_t) std::lround (0.025 * fs);
        const auto t = a47Render (w, 0, n, { h, at }, [&] (size_t i, Controls& c, Engine& e) { act (i, c, e); if (i == at) e.panic(); }, audioOutputs(), {}, { want }, at);
        std::string loud;
        for (size_t o = 0; o < audioOutputs().size(); ++o) if (! zeros (t.o[2 * o], quiet) || ! zeros (t.o[2 * o + 1], quiet)) loud += std::string (" ") + ports[audioOutputs()[o]].id;
        const bool before = sounds (Buf (t.l.begin(), t.l.begin() + (std::ptrdiff_t) at)), kept = t.plan[n - 1] == 0;
        check (before && zeros (t.l, quiet) && zeros (t.r, quiet) && loud.empty() && kept, what + ": PANIC " + a47Ms (at, h, fs) + " after it: sound before; exact silence at the master and every audio output from 25 ms after"
               + (loud.empty() ? "" : " (not:" + loud + ")") + "; the plan requested is the one adopted" + (kept ? "" : ": NOT"));
    };
    for (const auto* ch : picked)
    {
        if (ch == nullptr) { check (false, "A47 H5 " + tag + ": a change of section 14.1's H5 is missing from the table"); continue; }
        const int kor = ch->korupt >= 0 ? ch->korupt : w.korupt ? 1 : 0;
        for (const double p : tb.panic)
            judge ("A47 H5 " + tag + ", " + ch->group + " " + ch->name, h + (size_t) std::lround (p * fs),
                   [&] (size_t i, Controls& c, Engine&) { if (i == 0) apply (ch->from, c); if (i == h) apply (ch->to, c); c.korupt = kor; }, RoutingPlan::fromGraph (ch->to.graph));
    }
    const PatchState s = wildbandPatch();
    for (const double p : tb.panicSwitch)
        judge ("A47 H5 " + tag + ", H2 (i) KORUPT switched on in the voice", h + (size_t) std::lround (p * fs),
               [&] (size_t i, Controls& c, Engine&) { if (i == 0) apply (s, c); c.korupt = i < h ? 0 : 1; }, RoutingPlan::fromGraph (s.graph));
}
/** H6's patches: H1 to H4's after their changes; MIX OUT into five inputs; LOCAL into the resonator, the radio cabled nowhere */
static std::vector<std::pair<std::string, PatchState>> a47OrderPatches()
{
    std::vector<std::pair<std::string, PatchState>> v;
    for (const auto& ch : a47Changes()) v.push_back ({ ch.group + " " + ch.name, ch.to });
    Legacy L { legacyDefault(), 0, Controls::kPlayedDissolve };
    for (const int in : { kLoopAudioIn, kKoruptAudioIn, kDissolveAudioIn, kRingsAudioIn, kFilterAudioIn })
    {
        Legacy x = L;
        x.cables.connect (kMixerMixOut, in);
        v.push_back ({ std::string ("MIX OUT into ") + ports[in].id, migrate (x) });
    }
    Legacy x = L;
    x.cables = swapped();
    v.push_back ({ "LOCAL into the resonator's audio input, the radio cabled nowhere", migrate (x) });
    return v;
}
static void a47 (const A47Table& tb)
{
    std::printf ("A47 (section 14), re-registered (A57, section 16.10): the %s rows\n", tb.name.c_str());
    const auto changes = a47Changes();
    A47Tally tally;
    for (size_t r = 0; r < tb.rows.size(); ++r)
    {
        const auto& w = tb.rows[r];
        const std::string tag = "row " + std::to_string (r + 1);
        std::printf ("  report  A47 %s: %s\n", tag.c_str(), w.name.c_str());
        for (const auto& ch : changes) a47PlanChange (w, tag, ch, tally);
        a47Switch (w, tag);
        a47Panic (w, tag, tb);
    }
    check (tally.controls > 0 && tally.met == tally.controls, "A47 the instant step's control (section 14.3), where no processor becomes active again: met in " + std::to_string (tally.met) + " of "
           + std::to_string (tally.controls) + " changes" + (tally.notMet.empty() ? "" : "; not met (each set's verdict invalid): " + tally.notMet));
    check (tally.identities > 0 && tally.identitiesMet == tally.identities, "A47 the multi-cable identity's control (section 16.10): shown in " + std::to_string (tally.identitiesMet) + " of "
           + std::to_string (tally.identities) + " identities read with an input of more than one cable while the change was in use");
    for (const auto& [name, s] : a47OrderPatches())      // H6: exact identity under other orders, every audio output and the master
    {
        bool radioNowhere = true;
        for (int k = 0; k < s.graph.size(); ++k) radioNowhere = radioNowhere && s.graph[k].from != kRadioAudioOut;
        for (const int kor : { 1, 0 })
            ordersHold ("A47 H6 " + name + (s.dropped > 0 ? " (" + std::to_string (s.dropped) + " cables the migration could not keep)" : "")
                            + (name.rfind ("LOCAL", 0) == 0 ? (radioNowhere ? "" : " (the radio still cabled)") : "") + ", KORUPT " + (kor ? "on" : "off"),
                        s.graph, [&s, kor] (Controls& c) { apply (s, c); c.korupt = kor; }, true, tb.orders, tb.seed);
    }
    for (const double rate : tb.h7Rates)      // H7: RT-07 as A30 registered it, on H7's topology
    {
        for (const float level : tb.h7Levels)
            for (const bool korupt : { false, true })
                regeneration ({ "A47 H7 the fixture at " + decimals (rate, 2) + " fs, " + decimals (level, 2) + ", KORUPT " + (korupt ? "on" : "off"), rate, level, korupt, -1.0f, 1.0f, 0.0f, 3 });
        const auto a = regeneration ({ "A47 H7 positive control 1, the fixture at " + decimals (rate, 2) + " fs, " + decimals (tb.h7Levels.front(), 2) + ", KORUPT off, loop.audio_in rising 0.03 dB a cycle with the path",
                                       rate, tb.h7Levels.front(), false, -1.0f, 1.0f, 0.03f, 3 }, false);
        check (rt07Worst (a) > 1.0, "A47 H7 RT-07's positive control 1 on H7's topology at " + decimals (rate, 2) + " fs: a rise of 0.03 dB a cycle in the loop is seen by the statistic (largest "
               + decimals (rt07Worst (a), 2) + " dB, above +1)");
    }
    if (tb.rt08cRow >= 0 && (size_t) tb.rt08cRow < tb.rows.size())      // RT-08c in one H1 set: channel 1's cable removed and restored, repeated
    {
        const auto& w = tb.rows[(size_t) tb.rt08cRow];
        const auto* ch = &changes.front();
        for (const auto& x : changes) if (x.group == "H1" && x.name.find ("> mixer.in_1") != std::string::npos) ch = &x;
        const auto rad = w.radio, loc = w.local;
        const Rt08Set s { "A47 row " + std::to_string (tb.rt08cRow + 1) + ", H1's " + ch->name + " and restored, repeated", w.fs, w.block, w.offset, 0.0,
                          [rad] (double t) { return a47Tones (rad, t, 0); }, [loc] (double t) { return a47Tones (loc, t, 0); } };
        accumulation (s, &ch->from, { RoutingPlan::fromGraph (ch->to.graph), RoutingPlan::fromGraph (ch->from.graph) });
    }
}

/** A report, not a test (A59, section 16.12): KORUPT's four audio outputs' levels, measured in memory. Nothing is
    written. RADIO -> KORUPT, its outputs to the mixer's four channels; the last 2 s of 3 s at 48 kHz, left channel. */
static void koruptLevels()
{
    const double fs = 48000.0;
    const size_t n = (size_t) (3.0 * fs), from = (size_t) (1.0 * fs);
    const auto sg = signals3 (n);
    auto sine = [&] (float hz, float peak) { Buf x (n); for (size_t i = 0; i < n; ++i) x[i] = peak * (float) std::sin (2.0 * 3.141592653589793 * hz * (double) i / fs); return x; };
    auto db = [] (double x) { return x > 1.0e-9 ? 20.0 * std::log10 (x) : -180.0; };
    auto rms = [&] (const Buf& x) { double e = 0; for (size_t i = from; i < x.size(); ++i) e += (double) x[i] * x[i]; return std::sqrt (e / (double) (x.size() - from)); };
    auto peak = [&] (const Buf& x) { double m = 0; for (size_t i = from; i < x.size(); ++i) m = std::max (m, (double) std::abs (x[i])); return m; };
    struct In { const char* name; Buf x; };
    const In ins[] = { { "sine 110 Hz, -12 dBFS peak", sine (110.0f, 0.25f) }, { "sine 220 Hz, -6 dBFS peak", sine (220.0f, 0.5f) }, { "sine 440 Hz, -20 dBFS peak", sine (440.0f, 0.1f) },
                       { "sine 110 Hz, 0 dBFS peak", sine (110.0f, 1.0f) }, { "the tests' programme", sg.rl } };
    struct Set { const char* name; std::array<float, kNumKoruptParams> kp; bool vintage; };
    const Set sets[] = { { "defaults (LEVEL 0.8, SQUARE OSC SUB 0.7)", koruptDefaults(), false }, { "defaults, VINTAGE", koruptDefaults(), true },
                         { "LEVEL 1, SQUARE OSC SUB 1", { 1.0f, 1.0f, 1.0f, 1.0f, 0.35f }, false }, { "SQUARE alone (LEVEL 0.8, SQUARE 1)", { 0.8f, 1.0f, 0.0f, 0.0f, 0.35f }, false },
                         { "OSC alone (LEVEL 0.8, OSC 1)", { 0.8f, 0.0f, 1.0f, 0.0f, 0.35f }, false }, { "SUB alone (LEVEL 0.8, SUB 1)", { 0.8f, 0.0f, 0.0f, 1.0f, 0.35f }, false } };
    std::printf ("KORUPT's outputs (A59): RMS and peak in dBFS; MIXED has no trim (Q5), SQUARE, OSC and SUB carry %.1f dB (A31)\n", db (kKoruptOutTrim));
    std::printf ("%-28s %-42s %7s | %7s %7s | %7s %7s | %7s %7s | %7s %7s | %s\n", "input", "KORUPT", "in rms", "MIX rms", "peak", "SQ rms", "peak", "OSC rms", "peak", "SUB rms", "peak", "MIXED over the loudest voice, rms");
    double least = 1.0e9, most = -1.0e9, top = 0.0;
    for (const auto& in : ins)
        for (const auto& set : sets)
        {
            Rig r;
            r.radioL = in.x; r.radioR = in.x; r.local = sg.zero;
            r.g = wired ({ { kRadioAudioOut, kKoruptAudioIn }, { kKoruptMixedOut, kMixerIn1 }, { kKoruptSquareOut, kMixerIn2 }, { kKoruptOscillatorOut, kMixerIn3 }, { kKoruptSubharmonicOut, kMixerIn4 }, { kMixerMixOut, kMasterAudioIn } });
            r.set = [&] (Controls& c) { c.korupt = 1; c.kp = set.kp; c.koruptOriginal = set.vintage; };
            r.outs = { kKoruptMixedOut, kKoruptSquareOut, kKoruptOscillatorOut, kKoruptSubharmonicOut };
            const auto t = take (r, fs);
            double v[4], pk[4];
            for (int k = 0; k < 4; ++k) { v[k] = rms (t.o[(size_t) (2 * k)]); pk[k] = peak (t.o[(size_t) (2 * k)]); }
            const double loudest = std::max ({ v[1], v[2], v[3] }), over = db (v[0]) - db (loudest);
            if (loudest > 1.0e-6) { least = std::min (least, over); most = std::max (most, over); }
            top = std::max (top, pk[0]);
            std::printf ("%-28s %-42s %7.1f | %7.1f %7.1f | %7.1f %7.1f | %7.1f %7.1f | %7.1f %7.1f | %+.1f dB%s\n", in.name, set.name, db (rms (in.x)), db (v[0]), db (pk[0]), db (v[1]), db (pk[1]), db (v[2]), db (pk[2]), db (v[3]), db (pk[3]),
                         over, t.koruptRan ? "" : "  (KORUPT did not run)");
        }
    std::printf ("MIXED is %.1f to %.1f dB above the loudest single voice output. Its largest peak here: %.1f dBFS (a cable's limit, RD12, is %.1f dBFS)\n", least, most, db (top), db (12.0));
}

// RT-45 (A72; OD-19 and the owner's architecture requirements): the routing's capacity, a set of 128 inputs, 16-bit port
// indices and 128 cables, with no change of behaviour. No input of the registry is at index 64 or more yet, nor a port
// past 127, so the bits and indices past them are checked synthetically here; the registry's own inputs are iterated, so
// these checks extend themselves as inputs are appended. Behaviour preserved: RT-01's renders and the demo patches
static void capacity()
{
    std::printf ("RT-45 the routing's capacity: 128 inputs, 16-bit port indices, 128 cables (A72, OD-19)\n");
    // (a) a set of inputs across the bit and word boundaries
    static const int kAt[] = { 0, 1, 31, 32, 63, 64, 65, 95, 96, 126, 127 };
    bool bits = std::numeric_limits<Mask>::digits >= 128 && kNumInputs <= std::numeric_limits<Mask>::digits;
    for (const int i : kAt)
        for (const int j : kAt) bits = bits && inMask (maskBit (i), j) == (i == j);
    const Mask pair = maskBit (63) | maskBit (64);
    bits = bits && inMask (pair, 63) && inMask (pair, 64) && ! inMask (pair, 62) && ! inMask (pair, 65) && (pair >> 63) == 3;
    check (bits, "RT-45a a set of inputs holds 128: bits 0 to 127 each alone, none aliased across 31/32, 63/64 and 95/96");
    bool each = true;
    Mask all = 0;
    int normals = 0;
    for (int in = kFirstInput; in < kNumPorts; ++in)
        if (hadNormal (in))
        {
            ++normals;
            each = each && legacyNormalsOff (saveLegacy ({}, maskBit (in - kFirstInput))) == maskBit (in - kFirstInput);
            all |= maskBit (in - kFirstInput);
        }
    check (each && normals > 0 && legacyNormalsOff (saveLegacy ({}, all)) == all,
           "RT-45a every input of the registry with a normal (" + std::to_string (normals) + "): its off| saved and read back alone, and all together");

    // (b) port indices past 127, in a cable and in a plan (synthetic: the registry has fewer ports)
    using Index = std::remove_cvref_t<decltype (Connection {}.from)>;
    using Source = std::remove_cvref_t<decltype (RoutingPlan {}.source[0][0])>;
    Connection big;
    big.from = (Index) 200; big.to = (Index) 300;
    RoutingPlan wide;
    wide.source[0][0] = (Source) 200;
    wide.source[kNumInputs - 1][kMaxFanIn - 1] = (Source) 1000;
    check (std::numeric_limits<Index>::max() >= 32767 && std::numeric_limits<Source>::max() >= 32767 && kNumPorts <= std::numeric_limits<Index>::max()
           && big.from == 200 && big.to == 300 && wide.source[0][0] == 200 && wide.source[kNumInputs - 1][kMaxFanIn - 1] == 1000,
           "RT-45b a port index past 127 kept whole in a cable and in a plan (200, 300, 1000; synthetic, the registry has " + std::to_string (kNumPorts) + ")");

    // (c) the most cables a patch takes: 128, the 129th refused as Full; its plan valid
    const Graph f = fullGraph (false);
    Graph over = f;
    ConnectError past = ConnectError::None;
    for (int in = kFirstInput; in < kNumPorts && past == ConnectError::None; ++in)
        for (int out = 0; out < kFirstInput; ++out)
            if (Graph one; one.check (out, in) == ConnectError::None && f.check (out, in) != ConnectError::FanIn && f.check (out, in) != ConnectError::Duplicate
                && f.check (out, in) != ConnectError::Cycle) { past = over.connect (out, in); break; }
    const RoutingPlan pf = RoutingPlan::fromGraph (f);
    check (Graph::kMaxConnections == 128 && f.size() == 128 && past == ConnectError::Full && over.size() == 128 && pf.valid(),
           "RT-45c the most cables a patch takes, 128 (" + std::to_string (f.size()) + " made), each valid; another refused as Full; the plan valid");

    // (d) independent depths and fan-in: every cable of the full patch in its input's plan, with its own depth, in order
    bool found = true;
    int fanned = 0;
    for (int i = 0; i < f.size(); ++i)
    {
        const Connection& c = f[i];
        bool here = false;
        for (int k = 0; k < kMaxFanIn; ++k)
            here = here || (pf.source[c.to - kFirstInput][k] == c.from && pf.depth[c.to - kFirstInput][k] == (ports[c.to].type == PortType::CV ? c.depth : 1.0f));
        found = found && here;
    }
    for (int in = kFirstInput; in < kNumPorts; ++in) fanned += f.cablesInto (in) == ports[in].maxConnections;
    std::set<float> depths;
    for (int i = 0; i < f.size(); ++i) if (ports[f[i].to].type == PortType::CV) depths.insert (f[i].depth);
    check (found && fanned > 0 && depths.size() > 16, "RT-45d at 128 cables each in its input's plan with its own depth (" + std::to_string (depths.size())
                                                      + " depths on CV inputs, " + std::to_string (fanned) + " inputs at their fan-in)");

    // (e) the state at 128 cables: saved, loaded, the same; the older form likewise; sizes
    const std::string text = savePatch (f, true);
    const Graph back = loadPatch (text);
    const Graph grid = fullGraph (true);
    check (back.size() == 128 && loadPatch (savePatch (grid, true)) == grid && loadPatch (saveLegacy (grid, 0, true)) == grid,
           "RT-45e 128 cables saved and loaded, the same cables in the same order (" + std::to_string (text.size()) + " characters); the older form's text likewise");
    std::printf ("  (sizes: a cable %zu bytes, a patch %zu, a plan %zu, an engine %zu)\n", sizeof (Connection), sizeof (Graph), sizeof (RoutingPlan), sizeof (Engine));
    check (sizeof (Connection) == 8 && sizeof (Graph) <= 8 * 128 + 8 && sizeof (RoutingPlan) <= (size_t) (kNumInputs * kMaxFanIn * 6 + kMaxFanIn + kNumSteps + 8),
           "RT-45e a cable stays 8 bytes; a patch and a plan no larger than their contents");

    // (f) rollback (depths on the older form's 4-decimal grid): the saved text lists the cables in the order they were made, so a build of 64 cables, which keeps the
    // first it can make and refuses past its capacity (PU-08), keeps the first 64 made. Modelled here; the sealed older
    // build itself: the plug-in check
    Graph first;
    for (int i = 0; i < 64; ++i) first.connect (grid[i].from, grid[i].to, grid[i].depth);
    const std::string gridText = savePatch (grid, true);
    std::string head;
    for (size_t at = 0, n = 0; at < gridText.size() && n < 64; ++n) { const size_t end = std::min (gridText.find (';', at), gridText.size()); head += (n ? ";" : "") + gridText.substr (at, end - at); at = end + 1; }
    check (loadPatch (head) == first, "RT-45f the saved text's first 64 entries are the first 64 cables made, in order (what a 64-cable build keeps)");

    // (g) publication at 128 cables allocates nothing: a patch published on one thread, read, played and planned on
    // another (Instrument's path: read, playedOf, fromGraph), the engine playing it, 2 s at 48 kHz, finite and bounded
    Mailbox<HeldPatch> box;
    HeldPatch full;
    full.isExplicit = true;
    full.state.graph = f;
    HeldPatch plain;
    plain.isExplicit = true;
    plain.state.graph = loadDemoPatch (fixtures(), 8).state.graph;
    box.publish (plain);
    auto e = std::make_unique<Engine>();
    e->prepare (48000.0);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    std::atomic<bool> stop { false };
    int during = -1, published = 0;
    float peak = 0.0f;
    bool finite = true;
    std::thread writer ([&] { while (! stop.load()) { box.publish ((published++ % 2) == 0 ? full : plain); std::this_thread::sleep_for (std::chrono::microseconds (300)); } });
    std::thread reader ([&] {
        Buf in (64), l (64), r (64);
        TestSource a;
        a.prepare (48000.0 * 0.73);
        watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
        for (int b = 0; b < 1500; ++b)
        {
            const HeldPatch& now = box.read();
            c.plan = RoutingPlan::fromGraph (playedOf (now).graph);
            for (auto& x : in) x = a.next();
            e->process (in.data(), in.data(), in.data(), l.data(), r.data(), 64, c);
            for (const float y : l) { finite = finite && std::isfinite (y); peak = std::max (peak, std::abs (y)); }
        }
        malloc_logger = nullptr; during = allocs.load(); });
    reader.join();
    stop = true;
    writer.join();
    check (during == 0 && published > 10 && finite && peak <= Engine::kCeiling,
           "RT-45g a 128-cable patch published and read " + std::to_string (published) + " times while the engine plays it: no allocation on the reading thread, finite, the peak "
           + std::to_string (peak) + " under the ceiling");
}

// LT-10 to LT-12, LT-14 to LT-16, PT-11 and PT-12 (A72; OD-9, OD-10, the owner's 2026-12-11): LOOP's NEXT and MARK trigger inputs in the engine.
// Each takes a rising edge, 20 ms apart (D11); dropped while CAPTURING or OVERDUBBING; not held by PANIC (they start no
// sound); read after the user's actions and before the slice trigger, so a NEXT and a slice event in one interval play the
// new splice. LOOP's own part is LoopTests.cpp's (LT-11 to LT-15). The probe's pushes stand for a cable's edge. By the
// ports' IDs, so this compiles, and fails, before they exist
// GT-01 to GT-08 (docs/p2/CONTROL-COVERAGE-AUDIT.md, section 11; OD-13, GD-1 to GD-4; A74): the mixer's MUTE gates. The
// reference is the switch itself: an engine whose MUTE a model of GD-2 presses, its model fed the gate's own level interval by
// interval, must give the same samples as the engine whose gate input has the cable
static void muteGates()
{
    std::printf ("GT: the mixer's MUTE gates (OD-13, GD-1 to GD-4; A74)\n");
    int gate[4];
    bool declared = true;
    for (int i = 0; i < 4; ++i)
    {
        gate[i] = findPort (("mixer.mute_" + std::to_string (i + 1) + "_in").c_str());
        declared = declared && gate[i] >= kFirstInput && ports[gate[i]].type == PortType::Gate && ports[gate[i]].maxConnections == 1 && ports[gate[i]].module == kModMixer;
    }
    // ---- GT-01: typing
    bool cv = declared, refused = declared, depths = declared;
    for (int i = 0; declared && i < 4; ++i)
        for (int o = 0; o < kFirstInput; ++o)
        {
            Graph g;
            const auto e = g.connect (o, gate[i], -0.75f);
            if (ports[o].type != PortType::CV) { refused = refused && e == ConnectError::TypeMismatch; continue; }
            const auto plan = RoutingPlan::fromGraph (g);
            cv = cv && e == ConnectError::None && g.connect (o == kDriftAOut ? kDriftBOut : kDriftAOut, gate[i]) == ConnectError::FanIn && plan.valid() && plan.sourceOf (gate[i]) == o && plan.depthOf (gate[i]) == -0.75f;
            depths = depths && g.depthOf (o, gate[i]) == -0.75f && loadPatch (savePatch (g, true)) == g && g.setDepth (o, gate[i], 0.5f) == ConnectError::None && g.depthOf (o, gate[i]) == 0.5f;
        }
    check (declared && cv && refused && depths, "GT-01 mixer.mute_1_in to _4_in are gates: every CV output connects, one cable each, its depth set, saved and loaded, the plan valid; audio and trigger outputs refused");
    if (! cv) return;

    // Two engines in step: `a` with the cable, `b` with the model on its switch. LOCAL into all four channels
    struct Pair
    {
        Engine a, b;
        Controls ca, cb;
        int in = 0, ch = 0, port = 0;
        float depth = 1.0f;
        bool high = false;
        long at = 0, differ = 0, changes = 0, naive = 0, mutedFor = 0;
        float last = 0.0f;
        Graph base() const { Graph g; for (const int m : { kMixerIn1, kMixerIn2, kMixerIn3, kMixerIn4 }) g.connect (kLocalAudioOut, m); g.connect (kMixerMixOut, kMasterAudioIn); g.connect (kDriftAOut, kResPitchIn); return g; }
        void plug (bool cable) { PatchState s; s.graph = base(); if (cable) s.graph.connect (port, in, depth); apply (s, ca); }
        Pair (int gateIn, int channel, int source, float d) : in (gateIn), ch (channel), port (source), depth (d)
        {
            for (auto* e : { &a, &b }) e->prepare (48000.0);
            for (auto* c : { &ca, &cb }) { for (int i = 0; i < kNumParams; ++i) c->p[i] = paramDefaults[i]; c->p[kCouple] = 0.0f; for (int i = 0; i < kNumChannels; ++i) c->mx[(size_t) (kMixPan1 + i)] = (float) i / 3.0f; }
            PatchState s; s.graph = base(); apply (s, cb);
            plug (true);
        }
        void step (bool manual = false, bool cabled = true)
        {
            float x[16], zero[16] = {}, l[16], r[16], l2[16], r2[16];
            for (int i = 0; i < 16; ++i, ++at) x[i] = 0.25f * std::sin (2.0f * 3.14159265f * 440.0f * (float) (at % 48000) / 48000.0f);
            cb.room = ca.room;
            ca.mx[(size_t) (kMixMute1 + ch)] = manual ? 1.0f : 0.0f;
            a.process (zero, zero, x, l, r, 16, ca);
            const float level = cabled ? depth * a.output (port, 0) : 0.0f;
            const bool now = high ? level >= 0.4f : level >= 0.5f;      // GD-2
            changes += now != high; high = now;
            naive += (level >= 0.5f) != (last >= 0.5f); last = level;
            mutedFor += high || manual;
            cb.mx[(size_t) (kMixMute1 + ch)] = high || manual ? 1.0f : 0.0f;      // GD-4
            b.process (zero, zero, x, l2, r2, 16, cb);
            for (int i = 0; i < 16; ++i) differ += l[i] != l2[i] || r[i] != r2[i];
        }
    };
    auto settle = [] (Pair& p) { for (int k = 0; k < 300; ++k) p.step(); };      // 0.1 s

    // ---- GT-02, GT-03: each gate its own channel, at COUPLE 0 (a gate, as a trigger, is not scaled); on, held, off; and with the switch
    bool same = true, acted = true, kept = true;
    for (int i = 0; i < 4; ++i)
    {
        Pair p (gate[i], i, kRoomLevelOut, 1.0f);
        settle (p);
        const long quiet = p.mutedFor;
        p.ca.room.level = 1.0f; for (int k = 0; k < 600; ++k) p.step();
        p.ca.room.level = 0.0f; for (int k = 0; k < 600; ++k) p.step();
        acted = acted && quiet == 0 && p.mutedFor == 600 && p.changes == 2;
        for (int k = 0; k < 1200; ++k) { p.ca.room.level = (k / 300) % 2 == 1 ? 1.0f : 0.0f; p.step ((k / 600) % 2 == 1); }      // the four cases of switch and gate
        same = same && p.differ == 0;
        kept = kept && p.ca.mx[(size_t) (kMixMute1 + i)] == 1.0f && p.ca.mx[(size_t) (kMixLevel1 + i)] == Controls {}.mx[(size_t) (kMixLevel1 + i)];
    }
    check (same && acted, "GT-02 each gate mutes its own channel for as long as it is high, at COUPLE 0, through MUTE's own 5 ms: every sample as with the switch at the same intervals");
    check (same && kept, "GT-03 switch and gate by OR, in their four cases: every sample as the switch's; the controls given are not written");

    // ---- GT-04: the hysteresis: a ramp up and down with noise of +-0.045, then a level wandering about 0.45
    {
        Pair p (gate[0], 0, kRoomLevelOut, 1.0f);
        std::mt19937 rng (74);
        std::uniform_real_distribution<float> noise (-0.045f, 0.045f);
        for (int k = 0; k < 6000; ++k) { p.ca.room.level = 1.0f - std::abs (1.0f - (float) k / 3000.0f) + noise (rng); p.step(); }
        const long ramp = p.changes, chatter = p.naive;
        for (int k = 0; k < 6000; ++k) { p.ca.room.level = 0.45f + noise (rng); p.step(); }
        check (p.differ == 0 && ramp == 2 && p.changes == 2 && chatter > 20, "GT-04 a noisy ramp up and down changes it once each way (" + std::to_string (ramp) + "; one threshold at 0.5 would change " + std::to_string (chatter)
               + " times); 2 s wandering between 0.405 and 0.495: no change; every sample as the model's");
    }
    // ---- GT-05: depth and polarity (G3): a unipolar source at -1 or at +0.49 never mutes; DRIFT A, bipolar, at either sign
    {
        bool never = true;
        for (const float d : { -1.0f, 0.49f })
        {
            Pair p (gate[1], 1, kRoomLevelOut, d);
            p.ca.room.level = 1.0f;
            for (int k = 0; k < 3000; ++k) p.step();
            never = never && p.mutedFor == 0 && p.differ == 0;
        }
        long changes[2] = {}, differ = 0;
        for (const float d : { 1.0f, -1.0f })
        {
            Pair p (gate[2], 2, kDriftAOut, d);
            for (auto* c : { &p.ca, &p.cb }) c->dp[kDriftASpeed] = c->dp[kDriftARange] = 1.0f;
            for (int k = 0; k < 30000; ++k) p.step();      // 10 s
            changes[d < 0.0f] = p.changes; differ += p.differ;
        }
        check (never && differ == 0 && changes[0] > 2 && changes[1] > 2, "GT-05 a 0 to 1 source at DEPTH -100 % or +49 % never mutes; DRIFT A at +100 % and -100 % as the model, 10 s each (" + std::to_string (changes[0]) + " and " + std::to_string (changes[1]) + " changes)");
    }
    // ---- GT-06: PANIC holds nothing and a gate starts nothing; unplugged while high, it lets go through the same 5 ms
    {
        Pair p (gate[3], 3, kRoomLevelOut, 1.0f);
        settle (p);
        p.ca.room.level = 1.0f; for (int k = 0; k < 300; ++k) p.step();
        p.a.panic(); p.b.panic();
        for (int k = 0; k < 300; ++k) p.step();
        p.ca.room.level = 0.0f; for (int k = 0; k < 300; ++k) p.step();
        p.ca.room.level = 1.0f; for (int k = 0; k < 300; ++k) p.step();
        const long before = p.differ, muted = p.mutedFor;
        p.plug (false);
        for (int k = 0; k < 300; ++k) p.step (false, false);
        check (before == 0 && p.differ == 0 && p.mutedFor == muted && muted >= 899, "GT-06 PANIC with the gate high, then low, then high: every sample as with the switch; unplugged while high, it lets go as the switch does");
    }
    // ---- GT-07: an older patch, or one whose gates have no cable: MUTE is the switch's alone
    {
        Pair p (gate[0], 0, kRoomLevelOut, 1.0f);
        p.plug (false);
        p.ca.room.level = 1.0f;
        for (int k = 0; k < 2000; ++k) p.step ((k / 500) % 2 == 1, false);
        check (p.differ == 0 && p.mutedFor == 1000, "GT-07 no cable: the switch alone, whatever the source does");
    }
    // ---- GT-08: all four cabled at once, PANIC among them, on a thread that never ran the engine (RT-13's counter); `b` has the four switches pressed
    {
        auto a = std::make_unique<Engine>(), b = std::make_unique<Engine>();
        Controls ca, cb;
        for (auto* c : { &ca, &cb }) for (int i = 0; i < kNumParams; ++i) c->p[i] = paramDefaults[i];
        PatchState s;
        for (const int m : { kMixerIn1, kMixerIn2, kMixerIn3, kMixerIn4 }) s.graph.connect (kLocalAudioOut, m);
        s.graph.connect (kMixerMixOut, kMasterAudioIn);
        s.graph.connect (kRoomLevelOut, kResPitchIn);
        apply (s, cb);
        for (const int g : gate) s.graph.connect (kRoomLevelOut, g);
        apply (s, ca);
        a->prepare (48000.0); b->prepare (48000.0);
        int during = -1;
        long differ = 0;
        float loudest = 0.0f;
        std::thread t ([&] {
            watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
            float x[16], zero[16] = {}, l[16], r[16], l2[16], r2[16];
            for (int k = 0; k < 6000; ++k)
            {
                for (int i = 0; i < 16; ++i) x[i] = 0.25f * std::sin (2.0f * 3.14159265f * 440.0f * (float) (k * 16 + i) / 48000.0f);
                const float level = (k / 300) % 2 == 1 ? 1.0f : 0.0f;
                ca.room.level = cb.room.level = level;
                for (int ch = 0; ch < kNumChannels; ++ch) cb.mx[(size_t) (kMixMute1 + ch)] = level;
                if (k % 1000 == 450) { a->panic(); b->panic(); }      // alternately with the four high and low
                a->process (zero, zero, x, l, r, 16, ca);
                b->process (zero, zero, x, l2, r2, 16, cb);
                for (int i = 0; i < 16; ++i) { differ += l[i] != l2[i] || r[i] != r2[i]; loudest = std::max (loudest, std::abs (l[i])); }
            }
            malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (during == 0 && differ == 0 && loudest > 0.01f, "GT-08 the four cabled at once, 6 PANICs: every sample as with the four switches; no allocation in process() or panic() (" + std::to_string (during) + ")");
    }
}

// RADIO's NEXT and PREV trigger inputs (A74; docs/p2/MODULATION-DESIGN-REVIEW.md, section 6, C6.1, C6.2, C6.5; TG-04, TG-08,
// TG-09, TG-12, PT-07). The engine's half: it counts the events and does nothing else, so every sample equals an engine's
// without the cables. Then the budget of the requests, on a clock made up here. The selection and the requests themselves are
// the shells': StateCheck.cpp, and PanicCheck.cpp against the local server
static void radioNav()
{
    std::printf ("TG RADIO's NEXT and PREV inputs: counted in the engine; the requests' budget (A74; C6)\n");
    const int ni = findPort ("radio.next_in"), pi = findPort ("radio.prev_in");
    bool declared = true, each = true, refused = true;
    for (const int in : { ni, pi })
    {
        declared = declared && in >= kFirstInput && ports[in].type == PortType::Trigger && ports[in].maxConnections == 1 && ports[in].module == kModRadio;
        for (int o = 0; declared && o < kFirstInput; ++o)
        {
            Graph h;
            const auto e = h.connect (o, in);
            if (ports[o].type == PortType::Trigger) each = each && e == ConnectError::None && loadPatch (savePatch (h, true)) == h && RoutingPlan::fromGraph (h).valid();
            else refused = refused && e == ConnectError::TypeMismatch;
        }
    }
    check (declared && each && refused, "TG-04 radio.next_in and radio.prev_in: trigger inputs of RADIO, one cable each, from every trigger output, RADIO's own HITS among them (C5.6); saved and loaded; audio and CV refused");
    if (! declared) return;

    // `e` with the cables, `plain` without: LOCAL and the radio into the mixer, MIC's HITS the events
    struct Rig
    {
        Engine e, plain;
        Controls c, d;
        long at = 0, differ = 0;
        float peak = 0.0f;
        explicit Rig (std::initializer_list<std::pair<int, int>> cables)
        {
            PatchState s;
            s.graph.connect (kLocalAudioOut, kMixerIn1); s.graph.connect (kRadioAudioOut, kMixerIn2); s.graph.connect (kMixerMixOut, kMasterAudioIn);
            for (auto* x : { &e, &plain }) x->prepare (48000.0);
            for (auto* x : { &c, &d }) for (int i = 0; i < kNumParams; ++i) x->p[i] = paramDefaults[i];
            apply (s, d);
            for (const auto& [from, to] : cables) s.graph.connect (from, to);
            apply (s, c);
        }
        /** 16 samples at a time; `activity` of the time in seconds is MIC's, `broadcast` the radio's gain */
        void run (float seconds, const std::function<float (float)>& activity, float broadcast = 0.0f)
        {
            const long until = at + (long) (seconds * 48000.0f);
            float x[16], b[16], l[16], r[16], l2[16], r2[16];
            while (at < until)
            {
                c.room.activity = d.room.activity = activity ((float) at / 48000.0f);
                for (int i = 0; i < 16; ++i, ++at) { x[i] = 0.2f * std::sin (0.05f * (float) (at % 48000)); b[i] = broadcast * 0.5f * std::sin (0.3f * (float) (at % 48000)); }
                e.process (b, b, x, l, r, 16, c);
                plain.process (b, b, x, l2, r2, 16, d);
                for (int i = 0; i < 16; ++i) { differ += l[i] != l2[i] || r[i] != r2[i]; peak = std::max (peak, std::abs (l[i])); }
            }
        }
        int next() const { return e.radioSteps[1].load(); }
        int prev() const { return e.radioSteps[0].load(); }
    };
    auto low = [] (float) { return 0.0f; };
    auto high = [] (float) { return 0.6f; };
    auto every = [] (float period) { return [period] (float t) { return std::fmod (t, period) < 0.5f * period ? 0.6f : 0.0f; }; };
    {
        Rig n ({ { kRoomHitsTrigOut, ni } }), p ({ { kRoomHitsTrigOut, pi } }), b ({ { kRoomHitsTrigOut, ni }, { kRoomHitsTrigOut, pi } });
        bool once = true;
        for (auto* x : { &n, &p, &b })
        {
            x->run (0.3f, low);
            once = once && x->next() == 0 && x->prev() == 0;
            x->run (1.0f, high);
            x->run (0.5f, low);
            once = once && x->next() == (x != &p) && x->prev() == (x != &n) && x->differ == 0;
        }
        check (once, "TG-04 one rise of MIC's HITS, held 1 s: one step in its own direction, or one in each from the two; a level and a fall, nothing; every sample as without the cables");
    }
    {   // C6.5: 150 ms. HITS fires every 100 ms (80 ms at least apart): every other event is too soon, dropped, never queued
        Rig n ({ { kRoomHitsTrigOut, ni } });
        n.run (0.3f, low);
        const int before = n.e.trigCount (kRoomHitsTrigOut);
        n.run (10.0f, every (0.1f));
        const int fired = n.e.trigCount (kRoomHitsTrigOut) - before, counted = n.next();
        n.run (1.0f, low);
        check (fired >= 98 && fired <= 101 && std::abs (2 * counted - fired) <= 1 && n.next() == counted && n.differ == 0 && n.peak > 0.01f,
               "TG-08 an event every 100 ms for 10 s: " + std::to_string (counted) + " of " + std::to_string (fired) + " accepted, 150 ms apart at least; none queued; every sample as without the cable");
    }
    {   // PT-07: not held by PANIC (PR-6), and nothing in the engine restarts
        Rig n ({ { kRoomHitsTrigOut, ni } });
        n.run (1.0f, every (0.4f));
        const int before = n.next(), starts = n.e.loopStarts.load();
        n.e.panic(); n.plain.panic();
        n.run (2.0f, every (0.4f));
        check (before >= 2 && n.next() - before == 5 && n.e.loopStarts.load() == starts && n.differ == 0, "PT-07 PANIC holds neither: the 5 events of the next 2 s are counted; every sample as without the cable, no PLAY counted");
    }
    {   // TG-12: RADIO's own HITS into its NEXT. Bursts of a broadcast: one step each; the tuner's static alone: none (C5.2)
        Rig n ({ { kRadioHitsTrigOut, ni } });
        for (int k = 0; k < 8; ++k) { n.run (0.4f, low, 0.0f); n.run (0.4f, low, 1.0f); }
        const int counted = n.next(), fired = n.e.trigCount (kRadioHitsTrigOut);
        Rig z ({ { kRadioHitsTrigOut, ni } });
        z.c.p[kStatic] = z.d.p[kStatic] = 1.0f;
        z.c.gap = z.d.gap = 1.0f;
        z.run (2.0f, low);
        check (counted == fired && counted >= 8 && n.differ == 0 && z.next() == 0 && z.differ == 0, "TG-12 RADIO's HITS into its own NEXT: 8 bursts of a broadcast, " + std::to_string (counted) + " steps; 2 s of the tuner's static alone, none");
    }
    {   // TG-12: the sample-and-hold's event, one each time it samples, into NEXT. MIC's HITS samples
        Rig n ({ { kRoomHitsTrigOut, kShTriggerIn }, { kShTrigOut, ni } });
        n.run (0.3f, low);
        n.run (4.0f, every (0.4f));
        const int sampled = n.e.trigCount (kShTrigOut);
        check (sampled == 10 && n.next() == sampled && n.prev() == 0 && n.differ == 0, "TG-12 the sample-and-hold's event into NEXT: " + std::to_string (n.next()) + " steps from " + std::to_string (sampled) + " samples taken; every sample as without the cables");
    }
    {   // TG-12, TG-09: DRIFT A's and B's events, SPEED full, PANIC every second, on a thread that never ran the engine (RT-13's counter)
        auto n = std::make_unique<Rig> (std::initializer_list<std::pair<int, int>> { { kDriftATrigOut, ni }, { kDriftBTrigOut, pi } });
        for (auto* x : { &n->c, &n->d }) x->dp[kDriftASpeed] = x->dp[kDriftBSpeed] = 1.0f;
        int during = -1;
        std::thread t ([&] {
            watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
            for (int k = 0; k < 20; ++k) { n->run (1.0f, low); n->e.panic(); n->plain.panic(); }
            malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        const int a = n->e.trigCount (kDriftATrigOut), b = n->e.trigCount (kDriftBTrigOut);
        check (during == 0 && n->next() > 20 && n->prev() > 20 && n->next() <= a && n->prev() <= b && n->differ == 0,
               "TG-12 DRIFT A's events into NEXT and B's into PREV, 20 s at full SPEED: " + std::to_string (n->next()) + " of " + std::to_string (a) + " and " + std::to_string (n->prev()) + " of " + std::to_string (b)
               + " accepted; TG-09 no allocation in process() or panic() (" + std::to_string (during) + ")");
    }
    // ---- the budget (C6.5, D13), as the shells use it: looked at 30 times a second, a request when the selection is not what plays
    {
        struct Shell
        {
            RequestBudget b;
            std::vector<double> asked;
            double now = 1000.0;
            int selected = 0, playing = 0;
            void tick (bool user = false) { now += 1.0 / 30.0; if (selected != playing && (user || b.allows (now))) { playing = selected; b.spend (now); asked.push_back (now); } }
            double nearest() const { double d = 1.0e9; for (size_t i = 1; i < asked.size(); ++i) d = std::min (d, asked[i] - asked[i - 1]); return d; }
            int most() const { int m = 0; for (size_t i = 0; i < asked.size(); ++i) { int k = 0; for (size_t j = i; j < asked.size() && asked[j] < asked[i] + 60.0; ++j) ++k; m = std::max (m, k); } return m; }
        } s;
        const double start = s.now;
        while (s.now < start + 300.0) { s.selected = (int) ((s.now - start) / 0.15); s.tick(); }      // five minutes, an event every 150 ms
        const int count = (int) s.asked.size(), last = s.selected;
        while (s.now < start + 365.0) s.tick();
        check (s.nearest() >= 1.0 && s.most() == 20 && count == 100 && s.playing == last && s.selected == last,
               "TG-08 the budget: a step every 150 ms for 5 minutes asks " + std::to_string (count) + " times, " + decimals ((float) s.nearest(), 2) + " s apart at least, " + std::to_string (s.most())
               + " at most in any 60 s; it ends on the station counted to, once the budget allows it");
        // the user's requests never wait and are counted: 20 in 10 s, then a trigger's waits until the first of them is 60 s old
        Shell u;
        for (int k = 0; k < 20; ++k) { ++u.selected; u.tick (true); for (int i = 0; i < 14; ++i) u.tick(); }
        const bool atOnce = u.asked.size() == 20 && u.nearest() < 0.6;
        ++u.selected;
        while (u.asked.size() < 21 && u.now < u.asked[0] + 100.0) u.tick();
        check (atOnce && u.asked.size() == 21 && u.asked[20] >= u.asked[0] + 60.0 && u.asked[20] < u.asked[0] + 60.1, "TG-08 the user's own 20 requests in 10 s go out at once; a trigger's after them waits until the first is 60 s old");
    }
}

// CM-01, CM-03, CM-05 to CM-10 in the engine (docs/p1/LOOP.md, section 13; A74): CLEAR MARKERS' control and trigger input.
// LOOP's own part (the places, the fades, the grains) is LoopTests.cpp's
static void clearMarkers()
{
    std::printf ("CM: LOOP's CLEAR MARKERS, the control and the trigger input (A74)\n");
    const int ui = findPort ("loop.clear_markers_in"), pi = findPort ("loop.play_in");
    const bool declared = ui >= kFirstInput && ports[ui].type == PortType::Trigger && ports[ui].maxConnections == 1 && ports[ui].module == kModLoop;
    bool each = declared, refused = declared;
    for (int o = 0; declared && o < kFirstInput; ++o)
    {
        Graph h;
        const auto err = h.connect (o, ui);
        if (ports[o].type == PortType::Trigger) each = each && err == ConnectError::None && loadPatch (savePatch (h, true)) == h && RoutingPlan::fromGraph (h).valid();
        else refused = refused && err == ConnectError::TypeMismatch;
    }
    check (each && refused && std::string (loopActionIds[kLoopClearMarkers]) == "loop.clear_markers" && std::string (loopActionIds[kLoopClear]) == "loop.clear",
           "CM-10 loop.clear_markers_in is LOOP's trigger input, of one cable, from every trigger output, saved and loaded by its ID; CV and audio refused; the action is loop.clear_markers, CLEAR LOOP's ID loop.clear as before");
    if (! declared) return;
    using loop::State;
    auto edge = [] (LoopRig& r, float& push) { push = 1.0f; r.step(); push = 0.0f; r.step(); };
    auto count = [] (const LoopRig& r) { return r.e.looper().splices().count(); };
    auto samples = [] (const LoopRig& r) { std::vector<float> v; const auto& lp = r.e.looper(); for (size_t i = 0; i < lp.capturedFrames(); ++i) { float a, b; lp.reel().read (i, a, b); v.push_back (a); v.push_back (b); } return v; };
    auto three = [&] (LoopRig& r) { r.capture (1.0f); for (const float s : { 0.3f, 0.15f }) { r.run (s); ++r.c.la[kLoopMark]; r.run (0.05f); } return count (r) == 3; };

    // ---- the control and the input, PLAYING and STOPPED: one splice, the whole recording, its samples, the state kept
    int good = 0;
    for (const bool input : { false, true })
        for (const bool stopped : { false, true })
        {
            LoopRig r;
            const bool made = three (r);
            const auto was = samples (r);
            if (stopped) { r.play(); r.run (0.05f); r.silent = true; }
            if (input) edge (r, r.e.unmarkPush); else { ++r.c.la[kLoopClearMarkers]; r.step(); }
            r.run (0.5f);
            const auto* s = r.e.looper().splices().at (0);
            const bool ok = made && count (r) == 1 && s->start == 0 && s->end == r.e.looper().capturedFrames() && samples (r) == was && was.size() > 90000
                            && r.state() == (stopped ? State::stopped : State::playing) && (! stopped || r.silent) && r.e.loopSplices.load() == 1 && r.e.loopSplice.load() == 1;
            good += ok;
        }
    check (good == 4, "CM-01, CM-03 the control and the input, PLAYING and STOPPED: one splice, every sample kept, the state as it was (STOPPED: every sample 0.0 for 0.5 s), the panel's count 1 of 1 (" + std::to_string (good) + " of 4)");

    // ---- D11: edges 20 ms apart at least. A user's MARK between two edges 10 ms apart stays; an edge 30 ms on removes it
    {
        LoopRig r;
        three (r);
        edge (r, r.e.unmarkPush); r.run (0.004f);
        const bool first = count (r) == 1 || r.e.looper().busy();
        ++r.c.la[kLoopMark]; r.step(); r.run (0.005f);
        edge (r, r.e.unmarkPush); r.run (0.02f);
        const int kept = count (r);
        edge (r, r.e.unmarkPush); r.run (0.02f);
        check (first && kept == 2 && count (r) == 1, "CM-10 edges 10 ms apart clear once (a MARK between them stays: " + std::to_string (kept) + " splices), an edge 30 ms on clears again (" + std::to_string (count (r)) + ")");
    }
    // ---- CM-05: CAPTURING and OVERDUBBING drop the event and the press; EMPTY, nothing
    {
        LoopRig o, c, em;
        three (o);
        o.c.loopOverdub = 1; ++o.c.la[kLoopCapture]; o.run (0.1f);
        edge (o, o.e.unmarkPush); o.run (0.03f); ++o.c.la[kLoopClearMarkers]; o.run (0.03f);
        const bool layers = o.state() == State::overdubbing && count (o) == 3;
        ++o.c.la[kLoopCapture]; o.run (0.1f);      // the layer ends: nothing was waiting
        three (c);
        ++c.c.la[kLoopCapture]; c.run (0.1f);
        const size_t f0 = c.e.looper().capturedFrames();
        edge (c, c.e.unmarkPush); ++c.c.la[kLoopClearMarkers]; c.run (0.1f);
        em.silent = true;
        edge (em, em.e.unmarkPush); ++em.c.la[kLoopClearMarkers]; em.run (0.2f);
        check (layers && count (o) == 3 && o.state() == State::playing && c.state() == State::capturing && c.e.looper().capturedFrames() > f0 && em.state() == State::empty && em.silent,
               "CM-05 OVERDUBBING and CAPTURING drop the press and the event, then and afterwards; EMPTY: nothing, silent");
    }
    // ---- CM-06: after PANIC both clear the markers; LOOP stays STOPPED and silent; the slice trigger and STRIKE stay held
    {
        bool ok = true;
        for (const bool input : { false, true })
        {
            LoopRig r;
            three (r);
            r.e.panic();
            r.silent = true;
            r.step();      // PANIC's first block takes every action's count as it stands (LP-04): a press counts from the next
            if (input) edge (r, r.e.unmarkPush); else { ++r.c.la[kLoopClearMarkers]; r.step(); }
            r.run (0.1f);
            const int passed = r.e.slicePassed, starts = r.starts();
            r.push (2);
            r.run (0.5f);
            ok = ok && count (r) == 1 && r.state() == State::stopped && r.silent && r.e.slicePassed == passed && r.starts() == starts;
        }
        check (ok, "CM-06 after PANIC the control and the input clear the markers; LOOP stays STOPPED, slice events still held, no restart counted (so STRIKE's hold stays, PR-4), every sample 0.0");
    }
    // ---- CM-07, CM-08: the order within one interval: CLEAR MARKERS, MARK, NEXT, the slice
    {
        LoopRig u, m;
        three (u); three (m);
        ++u.c.la[kLoopClearMarkers]; ++u.c.la[kLoopMark]; ++u.c.la[kLoopNext]; u.step(); u.run (0.05f);
        m.e.unmarkPush = m.e.markPush = m.e.nextPush = 1.0f; m.step(); m.e.unmarkPush = m.e.markPush = m.e.nextPush = 0.0f; m.run (0.05f);
        const auto& a = u.e.looper().splices(); const auto& b = m.e.looper().splices();
        Graph g;
        g.connect (kRoomHitsTrigOut, ui); g.connect (kRoomHitsTrigOut, pi);
        LoopRig s (g);
        three (s);
        s.c.room.activity = 0.5f; s.step(); s.c.room.activity = 0.0f;
        s.run (0.9f);
        const bool sounds = s.state() == State::playing && count (s) == 1;      // longer than any of the three
        s.run (0.3f);
        check (a.count() == 2 && a.current() == 1 && b.count() == 2 && b.current() == 1 && sounds && s.state() == State::stopped,
               "CM-07, CM-08 in one interval, the user's and the inputs': CLEAR MARKERS, then MARK at the playhead, then NEXT (splice " + std::to_string (a.current() + 1) + " of " + std::to_string (a.count()) + "; "
               + std::to_string (b.current() + 1) + " of " + std::to_string (b.count()) + "); one hit into CLEAR MARKERS and PLAY: the whole recording once, then STOPPED");
    }
    // ---- CM-09: CLEAR LOOP as before
    {
        LoopRig r;
        three (r);
        ++r.c.la[kLoopClear]; r.step(); r.run (0.05f);
        check (r.state() == State::empty && count (r) == 0 && r.e.looper().capturedFrames() == 0, "CM-09 CLEAR LOOP empties LOOP: no recording, no splice");
    }
}

static void loopTriggers()
{
    std::printf ("LT-10 to LT-16, PT-11 and PT-12: LOOP's NEXT and MARK trigger inputs (A72)\n");
    const int ni = findPort ("loop.next_in"), mi = findPort ("loop.mark_in"), pi = findPort ("loop.play_in");
    auto loopTrigger = [] (int p) { return p >= kFirstInput && ports[p].direction == PortDirection::Input && ports[p].type == PortType::Trigger && ports[p].maxConnections == 1 && ports[p].module == kModLoop; };
    const bool declared = loopTrigger (ni) && loopTrigger (mi);
    check (declared, "LT-10 loop.next_in and loop.mark_in are LOOP's trigger inputs, of one cable each");
    if (! declared) return;
    bool each = true, refused = true, one = true;
    for (const int in : { ni, mi })
    {
        for (int o = kFirstTrigOut; o < kFirstInput; ++o)      // every trigger output (LOOP's END> since A72, step 7)
        {
            Graph h;
            each = each && h.connect (o, in) == ConnectError::None && loadPatch (savePatch (h, true)) == h && RoutingPlan::fromGraph (h).valid();
        }
        Graph x;
        refused = refused && x.connect (kRadioActivityOut, in) == ConnectError::TypeMismatch && x.connect (kDriftAOut, in) == ConnectError::TypeMismatch
                  && x.connect (kShHoldOut, in) == ConnectError::TypeMismatch && x.connect (kRadioAudioOut, in) == ConnectError::TypeMismatch;
        one = one && x.connect (kDriftATrigOut, in) == ConnectError::None && x.connect (kRoomHitsTrigOut, in) == ConnectError::FanIn;
    }
    Graph all;
    all.connect (kRoomHitsTrigOut, ni); all.connect (kRoomHitsTrigOut, mi); all.connect (kRoomHitsTrigOut, pi);
    check (each && refused && one && all.size() == 3 && loadPatch (savePatch (all, true)) == all,
           "LT-16 every trigger output connects to each (D9 (b)), saved and loaded by ID, its plan valid; a CV or audio output refused; one cable each; one output into NEXT, MARK and PLAY at once");

    using loop::State;
    auto edge = [] (LoopRig& r, float& push) { push = 1.0f; r.step(); push = 0.0f; r.step(); };      // one rising edge, then low
    auto twoSplices = [] (LoopRig& r) { r.capture (1.0f); r.run (0.45f); ++r.c.la[kLoopMark]; r.run (0.05f); return r.e.looper().splices().count() == 2; };      // the user's MARK, mid-loop
    auto splice = [] (const LoopRig& r) { return r.e.looper().splices().current(); };

    // ---- LT-11: from STOPPED, NEXT moves to the next splice, silent; EMPTY, nothing; edges 10 ms apart move once, 30 ms twice
    {
        LoopRig s;
        const bool made = twoSplices (s);
        s.play(); s.run (0.05f);
        const int was = splice (s);
        s.silent = true;
        edge (s, s.e.nextPush);
        s.run (1.0f);
        const bool moves = made && s.state() == State::stopped && splice (s) == (was + 1) % 2 && s.silent;
        LoopRig em;
        em.silent = true;
        edge (em, em.e.nextPush); edge (em, em.e.markPush);
        em.run (0.2f);
        LoopRig t;
        twoSplices (t); t.play(); t.run (0.05f);
        const int t0 = splice (t);
        edge (t, t.e.nextPush); t.run (0.008f); edge (t, t.e.nextPush);
        const bool once = splice (t) == (t0 + 1) % 2;
        t.run (0.02f); edge (t, t.e.nextPush);
        check (moves && em.state() == State::empty && em.silent && once && splice (t) == t0,
               "LT-11 from STOPPED a NEXT event moves to the next splice and LOOP stays STOPPED, every sample 0.0 for 1 s; EMPTY: NEXT and MARK change nothing; two edges 10 ms apart move once, a third 30 ms on moves again (20 ms, D11)");
    }

    // ---- LT-12: CAPTURING and OVERDUBBING drop NEXT and MARK events
    {
        LoopRig c;
        twoSplices (c);
        ++c.c.la[kLoopCapture]; c.run (0.1f);      // a new loop's capture
        const size_t f0 = c.e.looper().capturedFrames();
        edge (c, c.e.nextPush); edge (c, c.e.markPush); c.run (0.1f);
        LoopRig o;
        twoSplices (o);
        o.c.loopOverdub = 1; ++o.c.la[kLoopCapture]; o.run (0.1f);      // a layer
        const int cur = splice (o);
        edge (o, o.e.nextPush); edge (o, o.e.markPush); o.run (0.1f);
        check (c.state() == State::capturing && c.e.looper().splices().count() == 1 && c.e.looper().capturedFrames() > f0
               && o.state() == State::overdubbing && splice (o) == cur && o.e.looper().splices().count() == 2,
               "LT-12 CAPTURING and OVERDUBBING drop NEXT and MARK events: the capture goes on, one splice; the layer goes on, its splice and the two splices kept");
    }

    // ---- LT-14 (OD-9): one event into NEXT and PLAY (MIC's HITS, both cables): the new splice, from its start, as a one-shot.
    // PLAYING and STOPPED, the plain loop (where NEXT waits for N3's fade) and the grains
    {
        Graph m;
        m.connect (kRoomHitsTrigOut, ni); m.connect (kRoomHitsTrigOut, pi);
        int good = 0, tried = 0;
        for (const bool fromStopped : { false, true })
            for (const float size : { 0.0f, 0.5f })
            {
                LoopRig r (m);
                r.c.lp[kLoopSize] = size;
                const bool made = twoSplices (r);
                if (fromStopped) { r.play(); r.run (0.05f); }
                const int cur = splice (r), taken = r.e.slicePassed;
                r.c.room.activity = 0.5f; r.step(); r.c.room.activity = 0.0f;      // one MIC hit: an event at NEXT and PLAY in one interval
                r.run (0.05f);
                const bool moved = made && splice (r) == (cur + 1) % 2 && r.e.slicePassed == taken + 1 && r.state() == State::playing;
                r.run (2.0f);      // the splice is under 1 s
                ++tried;
                if (moved && r.state() == State::stopped && splice (r) == (cur + 1) % 2) ++good;
                else std::printf ("  (%s, SIZE %.1f: moved %d, LOOP %d)\n", fromStopped ? "STOPPED" : "PLAYING", (double) size, (int) moved, (int) r.state());
            }
        check (good == tried, "LT-14 one event into NEXT and PLAY: the next splice from its start, one gene, then STOPPED: " + std::to_string (good) + " of " + std::to_string (tried)
                              + " (PLAYING and STOPPED; the plain loop, where NEXT waits for N3's fade, and the grains)");
    }

    // ---- PT-12: PANIC holds neither: after it, MARK and NEXT events act and LOOP stays STOPPED and silent
    {
        LoopRig p;
        twoSplices (p);
        p.run (0.2f);
        p.e.panic();
        p.silent = true;
        const int cur = splice (p);
        edge (p, p.e.markPush); p.run (0.5f);
        const bool marked = p.e.looper().splices().count() == 3;
        edge (p, p.e.nextPush); p.run (1.0f);
        check (marked && splice (p) == (cur + 1) % 3 && p.state() == State::stopped && p.silent,
               "PT-12 after PANIC a MARK event adds a marker and a NEXT event moves to the next splice; LOOP STOPPED, every sample 0.0 for 1.5 s");
    }

    // ---- LT-15 (OD-10): a MARK event marks the playhead. LOOP's MARK as it stands keeps the shortened splice current and
    // its playhead restarts there, so MARK events alone cut ever nearer its start: no spacing is kept beyond a frame (the
    // reference's addMarker likewise), reported, not changed. One output into MARK and NEXT cuts and moves on: 40 such
    // events 25 ms apart fill the 16 splices and no more. The plain loop and the grains; finite, under the ceiling, playing
    {
        LoopRig k;
        k.capture (1.0f); k.run (0.25f);
        const double head = k.e.looper().playhead();
        edge (k, k.e.markPush); k.run (0.05f);
        const auto* second = k.e.looper().splices().at (1);
        const bool marked = k.e.looper().splices().count() == 2 && second != nullptr && std::abs ((double) second->start - head) < 0.01 * 48000.0;
        int alone[2] = {}, paired[2] = {};
        size_t shortest[2] = { SIZE_MAX, SIZE_MAX };
        bool bounded = true;
        for (const int grains : { 0, 1 })
            for (const bool withNext : { false, true })
            {
                LoopRig f;
                f.c.lp[kLoopSize] = grains ? 0.5f : 0.0f;
                f.capture (1.0f);
                for (int n = 0; n < 40; ++n)
                {
                    f.e.markPush = 1.0f; if (withNext) f.e.nextPush = 1.0f;
                    f.step();
                    f.e.markPush = f.e.nextPush = 0.0f;
                    f.run (0.025f);
                    for (const float y : f.l) bounded = bounded && std::isfinite (y) && std::abs (y) <= Engine::kCeiling;
                }
                const auto& sp = f.e.looper().splices();
                (withNext ? paired : alone)[grains] = sp.count();
                if (! withNext) for (int i = 0; i < sp.count(); ++i) shortest[grains] = std::min (shortest[grains], sp.at (i)->end - sp.at (i)->start);
                bounded = bounded && f.state() == State::playing;
            }
        std::printf ("  (40 MARK events 25 ms apart: %d splices in the plain loop, the shortest %zu frames; %d in the grains, the shortest %zu; with NEXT: %d and %d)\n",
                     alone[0], shortest[0], alone[1], shortest[1], paired[0], paired[1]);
        check (marked && paired[0] == loop::Splices::kMax && paired[1] == loop::Splices::kMax && alone[0] <= loop::Splices::kMax && alone[1] <= loop::Splices::kMax
               && shortest[0] >= 1 && shortest[1] >= 1 && bounded,
               "LT-15 a MARK event marks the playhead (within 10 ms); 40 events 25 ms apart into MARK and NEXT: 16 splices, no more (the plain loop and the grains); "
               "into MARK alone at most 16, each at least a frame (no wider spacing: reported); LOOP plays on, finite and under the ceiling");
    }

    // ---- PT-11 (the owner, 2026-12-11): PANIC during the fade of a slice event waiting to act cancels it; a NEXT waiting for
    // its fade still acts (LOOP's panic: a gesture whose fade it cuts short acts) and nothing sounds
    {
        LoopRig q;
        q.capture (1.0f); q.run (0.3f);
        const int taken = q.e.slicePassed, starts = q.starts();
        q.e.slicePush = 1.0f; q.step(); q.e.slicePush = 0.0f;
        const bool waiting = q.e.slicePassed == taken + 1 && q.e.looper().busy();
        q.step();
        q.e.panic();
        q.silent = true;
        q.run (2.0f);
        LoopRig n;
        twoSplices (n);
        n.run (0.1f);
        const int cur = splice (n);
        edge (n, n.e.nextPush);
        const bool pending = n.e.looper().busy();
        n.e.panic();
        n.silent = true;
        n.run (1.0f);
        LoopRig b;      // a NEXT and a slice event in one interval, both waiting for the fade; PANIC in it
        twoSplices (b);
        b.run (0.1f);
        const int bc = splice (b), bt = b.e.slicePassed, bs = b.starts();
        b.e.nextPush = b.e.slicePush = 1.0f; b.step(); b.e.nextPush = b.e.slicePush = 0.0f;
        const bool both = b.e.looper().busy() && b.e.slicePassed == bt + 1;
        b.step();
        b.e.panic();
        b.silent = true;
        b.run (2.0f);
        const bool bothCancelled = both && b.silent && b.state() == State::stopped && b.starts() == bs && splice (b) == (bc + 1) % 2;
        check (bothCancelled, "PT-11 a NEXT and a slice event in one interval, PANIC in their fade: the splice moves, the slice never plays (every sample 0.0 for 2 s, STOPPED, no PLAY counted)");
        check (waiting && q.silent && q.state() == State::stopped && q.starts() == starts && pending && n.silent && n.state() == State::stopped && splice (n) == (cur + 1) % 2,
               "PT-11 PANIC in the fade of a slice event waiting to act: it never acts (every sample 0.0 for 2 s, STOPPED, no PLAY counted); a NEXT event waiting for its fade: "
               "the splice moves, every sample 0.0 for 1 s, STOPPED");
    }
}

// ---- MD-01 to MD-06 (A72, step 3; OD-1, OD-5; CONTROL-COVERAGE-AUDIT.md, section 3.2): KORUPT's five knobs and its two
// programs as CV destinations. The source is ROOM's LEVEL OUT, which is its control exactly (clamp01 (c.room.level)), so
// every expected value is the law's, computed here. The engine is read through the probe (koruptTargets, koruptPrograms)
static void koruptCv()
{
    std::printf ("MD KORUPT's CV inputs: five continuous (L0), two stepped (A72, step 3; OD-1, OD-5)\n");
    const int ins[] = { kKoruptLevelCvIn, kKoruptSquareCvIn, kKoruptOscillatorCvIn, kKoruptSubharmonicCvIn, kKoruptRateCvIn, kKoruptOscProgramCvIn, kKoruptSubProgramCvIn };
    const char* const ids[] = { "korupt.level_cv_in", "korupt.square_cv_in", "korupt.oscillator_cv_in", "korupt.subharmonic_cv_in", "korupt.rate_cv_in",
                                "korupt.osc_program_cv_in", "korupt.sub_program_cv_in" };
    {
        bool declared = true;
        for (int i = 0; i < 7; ++i)
        {
            const auto& p = ports[ins[i]];
            declared = declared && std::string (p.id) == ids[i] && p.direction == PortDirection::Input && p.type == PortType::CV && p.module == kModKorupt
                       && p.node == kNodeKorupt && p.maxConnections == kMaxFanIn && findPort (ids[i]) == ins[i];
        }
        check (declared, "MD-01 KORUPT's seven CV inputs declared, appended: LEVEL, SQUARE, OSC, SUB, RATE, OSC PROGRAM, SUB PROGRAM (CV, four cables each, KORUPT's node; found by their IDs)");
        Graph g;      // from another module: made, saved and read back by name. From KORUPT's own outputs: refused, as within any
        bool made = true, own = true;      // module but DRIFT (SelfConnection; DRIFT's inputs have nodes of their own, C3.7)
        for (int i = 0; i < 7; ++i)
        {
            made = made && g.connect (i % 2 ? kDriftBOut : kRadioLevelOut, ins[i], 0.5f) == ConnectError::None;
            own = own && g.check (kKoruptLockOut + i % 3, ins[i]) == ConnectError::SelfConnection;
        }
        const auto text = savePatch (g, true);
        made = made && loadPatch (text).size() == 7 && text.find ("korupt.sub_program_cv_in") != std::string::npos;
        check (made && own, "MD-01 a cable from RADIO LEVEL or DRIFT B into each: made, saved and read back by name; from KORUPT's own LOCK, TRACKING or GLITCH: refused as within one module (the rule unchanged)");
    }
    const double fs = 48000.0;
    const size_t half = (size_t) (fs / 2);
    const Buf silence (half, 0.0f);
    struct Run { Engine e; Controls c; Buf l, r; PatchState s; };
    auto rig = [&] (const std::vector<std::pair<int, float>>& cables, float couple, float level)
    {
        auto r = std::make_unique<Run>();
        r->e.prepare (fs);
        for (int i = 0; i < kNumParams; ++i) r->c.p[i] = paramDefaults[i];
        r->c.p[kCouple] = couple;
        r->c.korupt = 1;
        r->c.kp = { 0.8f, 0.3f, 0.55f, 0.1f, 0.35f };
        r->c.kc[kKoruptOscProgram] = 2; r->c.kc[kKoruptSubProgram] = 5;
        r->c.room.level = level;
        r->s = legacyInstrument (Controls::kPlayedDissolve, 1);
        for (const auto& [in, depth] : cables) r->s.graph.connect (kRoomLevelOut, in, depth);
        apply (r->s, r->c);
        r->l.assign (half, 0.0f); r->r.assign (half, 0.0f);
        return r;
    };
    auto play = [&] (Run& r) { r.e.process (silence.data(), silence.data(), silence.data(), r.l.data(), r.r.data(), (int) half, r.c); };
    // MD-02: no cable into them, the targets are the knobs and the programs the choices, exactly (a cable elsewhere: DRIFT into ROOM)
    {
        auto r = rig ({}, 0.7f, 0.9f);
        r->s.graph.connect (kDriftAOut, kSpaceCutoffIn, 0.8f);
        apply (r->s, r->c);
        play (*r);
        bool exact = true;
        for (int i = 0; i < kNumKoruptParams; ++i) exact = exact && r->e.koruptTargets()[i] == r->c.kp[(size_t) i];
        exact = exact && r->e.koruptPrograms()[0] == 2 && r->e.koruptPrograms()[1] == 5;
        check (exact, "MD-02 no cable into KORUPT's inputs: its five targets are its knobs and its programs its choices, bit for bit (a cable elsewhere, COUPLE 0.7)");
    }
    // MD-03: L0, knob + COUPLE x depth x source, in the knob's units, clamped to 0..1; each input moves its control and only it
    {
        int moved = 0, cases = 0;
        for (const float couple : { 0.5f, 1.0f, 0.0f })
            for (const float depth : { 0.6f, -0.45f })
                for (int i = 0; i < kNumKoruptParams; ++i)
                {
                    auto r = rig ({ { ins[i], depth } }, couple, 0.5f);
                    play (*r);
                    bool ok = true;
                    for (int j = 0; j < kNumKoruptParams; ++j)
                    {
                        const float want = j == i ? std::clamp (r->c.kp[(size_t) j] + couple * depth * 0.5f, 0.0f, 1.0f) : r->c.kp[(size_t) j];
                        ok = ok && std::abs (r->e.koruptTargets()[j] - want) < 1.0e-4f;
                    }
                    moved += ok; ++cases;
                }
        check (moved == cases, "MD-03 each continuous input is its knob plus COUPLE x depth x source (COUPLE 0.5, 1 and 0; depths 0.6 and -0.45; the source 0.5), and moves nothing else: "
                                   + std::to_string (moved) + " of " + std::to_string (cases));
    }
    // MD-04: a full-scale cable at COUPLE 1 reaches each end of the range and never passes it; depth 0.5 at COUPLE 1 is the
    // original's span (knob + V / 10: 5 V moves 0.5)
    {
        bool ends = true, span = true;
        for (int i = 0; i < kNumKoruptParams; ++i)
        {
            auto up = rig ({ { ins[i], 1.0f } }, 1.0f, 1.0f), down = rig ({ { ins[i], -1.0f } }, 1.0f, 1.0f), half5 = rig ({ { ins[i], 0.5f } }, 1.0f, 1.0f);
            play (*up); play (*down); play (*half5);
            ends = ends && up->e.koruptTargets()[i] == 1.0f && down->e.koruptTargets()[i] == 0.0f;
            span = span && std::abs (half5->e.koruptTargets()[i] - std::min (1.0f, half5->c.kp[(size_t) i] + 0.5f)) < 1.0e-4f;
        }
        check (ends, "MD-04 a full-scale cable (depth 1 and -1, the source 1, COUPLE 1) takes each of the five to 1 and to 0, exactly, and no further");
        check (span, "MD-04 depth 0.5 at COUPLE 1 and the source 1 moves each knob by 0.5: the original's knob + V / 10 at 5 V");
    }
    // MD-05: the two programs, stepped: round (choice + COUPLE x s x 7), a quarter step of hysteresis, within 0..7
    {
        auto r = rig ({ { kKoruptOscProgramCvIn, 1.0f }, { kKoruptSubProgramCvIn, -1.0f } }, 1.0f, 0.0f);
        std::vector<std::string> seen;
        bool ok = true;
        // OSC from 2, SUB from 5: the source s moves both by 7 s, OSC up and SUB down
        const std::pair<float, std::pair<int, int>> steps[] = {
            { 0.0f, { 2, 5 } },                  // the choices
            { 0.6f / 7.0f, { 2, 5 } },           // 0.6 of a step: held (a quarter past the half, 0.75, is needed)
            { 0.8f / 7.0f, { 3, 4 } },           // 0.8: past 0.75, the nearest step
            { 0.4f / 7.0f, { 3, 4 } },           // back to 0.4: held (0.6 from the step)
            { 0.2f / 7.0f, { 2, 5 } },           // 0.2: 0.8 from the step, back
            { 3.3f / 7.0f, { 5, 2 } },           // a jump: the nearest step at once
            { 1.0f, { 7, 0 } },                  // full scale: clamped to the range, no further
        };
        for (const auto& [s, want] : steps)
        {
            r->c.room.level = s;
            play (*r);
            const int osc = r->e.koruptPrograms()[0], sub = r->e.koruptPrograms()[1];
            seen.push_back (std::to_string (osc) + "/" + std::to_string (sub));
            ok = ok && osc == want.first && sub == want.second;
        }
        std::string trail;
        for (const auto& t : seen) trail += (trail.empty() ? "" : ", ") + t;
        check (ok, "MD-05 OSC and SUB PROGRAM stepped, with a quarter step of hysteresis: 2/5, held at 0.6 of a step, 3/4 at 0.8, held back at 0.4, 2/5 at 0.2, 5/2 at 3.3, 7/0 at full scale (" + trail + ")");
        bool whole = true;      // full scale at COUPLE 1 from 0 reaches 7, and from 7 reaches 0: the whole range
        for (const int from : { 0, 7 })
        {
            auto w = rig ({ { kKoruptOscProgramCvIn, from == 0 ? 1.0f : -1.0f } }, 1.0f, 1.0f);
            w->c.kc[kKoruptOscProgram] = from;
            play (*w);
            whole = whole && w->e.koruptPrograms()[0] == 7 - from;
        }
        check (whole, "MD-05 a full-scale cable at COUPLE 1 moves a program over its whole range, 0 to 7 and 7 to 0");
    }
    // MD-06: PANIC. KORUPT on, every one of its inputs cabled from DRIFT A and B (which run through PANIC) at full depth, COUPLE 1:
    // after PANIC, on silence, exact silence (KR-05's rule: they shape what a source carries, and carry nothing)
    {
        std::vector<std::pair<int, float>> all;
        for (const int in : ins) all.push_back ({ in, 1.0f });
        auto r = rig (all, 1.0f, 0.0f);
        for (int k = 0; k < 7; ++k) r->s.graph.connect (k % 2 ? kDriftBOut : kDriftAOut, ins[k], k % 3 ? 1.0f : -1.0f);
        r->c.dp = { 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f };      // both fast and wide
        apply (r->s, r->c);
        TestSource src;
        src.prepare (fs * 0.73);
        Buf radio (half);
        for (auto& x : radio) x = 1.6f * src.next();
        r->e.process (radio.data(), radio.data(), radio.data(), r->l.data(), r->r.data(), (int) half, r->c);
        float before = 0.0f;
        for (size_t i = 0; i < half; ++i) before = std::max (before, std::abs (r->l[i]));
        r->e.panic();
        float peak = 0.0f;
        for (int k = 0; k < 6; ++k) { play (*r); for (size_t i = 0; i < half; ++i) peak = std::max ({ peak, std::abs (r->l[i]), std::abs (r->r[i]) }); }
        check (before > 1.0e-3f && peak == 0.0f, "MD-06 PANIC: KORUPT's seven inputs cabled from DRIFT A and B, which run through it, at full depth and COUPLE 1: 3 s on silence after PANIC, exact silence (peak "
                                                  + std::to_string (peak) + "; " + std::to_string (before) + " before)");
    }
    // MD-07: no allocation in process() or panic() with the seven cabled from DRIFT A and B, moving fast, on a thread that never
    // ran the engine (RT-13's counter); the knobs and choices moved too, PANIC every 500 blocks
    {
        auto e = std::make_unique<Engine>();
        e->prepare (fs);
        constexpr int blocks = 3000, m = 64;
        Buf radio ((size_t) (blocks * m)), l (m), r (m);
        TestSource a;
        a.prepare (fs * 0.73);
        for (auto& x : radio) x = 1.6f * a.next();
        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        c.p[kCouple] = 1.0f;
        c.korupt = 1;
        c.dp = { 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f };
        PatchState st = legacyInstrument (Controls::kPlayedDissolve, 1);
        for (int k = 0; k < 7; ++k) st.graph.connect (k % 2 ? kDriftBOut : kDriftAOut, ins[k], k % 3 ? 1.0f : -1.0f);
        apply (st, c);
        int during = -1, programs = 0;
        float loudest = 0.0f;
        std::thread t ([&] {
            watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
            int last = -1;
            for (int b = 0; b < blocks; ++b)
            {
                c.kp[(size_t) (b % kNumKoruptParams)] = (float) (b % 13) / 12.0f;
                c.kc[kKoruptOscProgram] = (b / 200) % 8;
                if (b % 500 == 499) e->panic();
                const float* x = radio.data() + (size_t) b * m;
                e->process (x, x, x, l.data(), r.data(), m, c);
                programs += e->koruptPrograms()[0] != last;
                last = e->koruptPrograms()[0];
                for (int i = 0; i < m; ++i) loudest = std::max (loudest, std::abs (l[(size_t) i]));
            }
            malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (during == 0 && programs > 8 && loudest > 0.01f, "MD-07 no allocation in process() or panic() with KORUPT's seven inputs cabled from DRIFT A and B, its knobs and choices moving, PANIC every 500 blocks ("
                                                               + std::to_string (during) + " allocations; " + std::to_string (programs) + " program changes; peak " + std::to_string (loudest) + ")");
    }
}

// ---- MD-08 to MD-15 (A72, step 4; OD-1, OD-6, OD-7; CONTROL-COVERAGE-AUDIT.md, section 3.2): LOOP's five knobs as CV
// destinations. The source is ROOM's LEVEL OUT (its control exactly); LOOP runs in LoopRig, read through the probe
static void loopCv()
{
    std::printf ("MD LOOP's CV inputs: LEVEL, SPEED (its stop band kept), SIZE (a hysteresis at N1's boundary), DENSITY, SCAN (A72, step 4)\n");
    const int ins[] = { kLoopLevelCvIn, kLoopSpeedCvIn, kLoopSizeCvIn, kLoopDensityCvIn, kLoopScanCvIn };
    const char* const ids[] = { "loop.level_cv_in", "loop.speed_cv_in", "loop.size_cv_in", "loop.density_cv_in", "loop.scan_cv_in" };
    {
        bool declared = true;
        Graph g;
        for (int i = 0; i < kNumLoopParams; ++i)
        {
            const auto& p = ports[ins[i]];
            declared = declared && std::string (p.id) == ids[i] && p.direction == PortDirection::Input && p.type == PortType::CV && p.module == kModLoop
                       && p.node == kNodeLoop && p.maxConnections == kMaxFanIn && findPort (ids[i]) == ins[i] && g.connect (kDriftAOut, ins[i], -0.3f) == ConnectError::None;
        }
        declared = declared && loadPatch (savePatch (g, true)).size() == kNumLoopParams;
        check (declared, "MD-08 LOOP's five CV inputs declared, appended: LEVEL, SPEED, SIZE, DENSITY, SCAN (CV, four cables each, LOOP's node; found by their IDs; cabled, saved and read back)");
    }
    const float knobs[kNumLoopParams] = { 0.7f, 0.75f, 0.3f, 0.45f, 0.2f };
    auto rig = [&] (const std::vector<std::pair<int, float>>& cables, float couple, float level)
    {
        Graph g;
        for (const auto& [in, depth] : cables) g.connect (kRoomLevelOut, in, depth);
        auto r = std::make_unique<LoopRig> (g);
        r->c.p[kCouple] = couple;
        r->c.room.level = level;
        for (int i = 0; i < kNumLoopParams; ++i) r->c.lp[(size_t) i] = knobs[i];
        r->capture (1.0f);
        r->run (0.3f);
        return r;
    };
    // MD-09: no cable into them, LOOP's targets are its knobs, bit for bit (a cable elsewhere)
    {
        Graph g;
        g.connect (kDriftAOut, kSpaceCutoffIn, 0.8f);
        LoopRig r (g);
        r.c.p[kCouple] = 0.7f;
        for (int i = 0; i < kNumLoopParams; ++i) r.c.lp[(size_t) i] = knobs[i];
        r.capture (1.0f);
        r.run (0.3f);
        bool exact = r.state() == loop::State::playing;
        for (int i = 0; i < kNumLoopParams; ++i) exact = exact && r.e.loopTargets()[i] == knobs[i];
        check (exact, "MD-09 no cable into LOOP's inputs: its five targets are its knobs, bit for bit, LOOP playing (a cable elsewhere, COUPLE 0.7)");
    }
    // MD-10: L0, knob + COUPLE x depth x source, in the knob's units, clamped to 0..1; each input moves its knob and only it
    {
        int moved = 0, cases = 0;
        for (const float couple : { 0.5f, 1.0f })
            for (const float depth : { 0.6f, -0.45f })
                for (int i = 0; i < kNumLoopParams; ++i)
                {
                    auto r = rig ({ { ins[i], depth } }, couple, 0.5f);
                    bool ok = true;
                    for (int j = 0; j < kNumLoopParams; ++j)
                        ok = ok && std::abs (r->e.loopTargets()[j] - (j == i ? std::clamp (knobs[j] + couple * depth * 0.5f, 0.0f, 1.0f) : knobs[j])) < 1.0e-4f;
                    moved += ok; ++cases;
                }
        check (moved == cases, "MD-10 each input is its knob plus COUPLE x depth x source (COUPLE 0.5 and 1; depths 0.6 and -0.45; the source 0.5), and moves nothing else: "
                                   + std::to_string (moved) + " of " + std::to_string (cases));
    }
    // MD-11: a full-scale cable at COUPLE 1 reaches each end exactly and no further
    {
        bool ends = true;
        for (int i = 0; i < kNumLoopParams; ++i)
        {
            auto up = rig ({ { ins[i], 1.0f } }, 1.0f, 1.0f), down = rig ({ { ins[i], -1.0f } }, 1.0f, 1.0f);
            ends = ends && up->e.loopTargets()[i] == 1.0f && down->e.loopTargets()[i] == 0.0f;
        }
        check (ends, "MD-11 a full-scale cable (depth 1 and -1, the source 1, COUPLE 1) takes each of the five to 1 and to 0, exactly, and no further");
    }
    // MD-12 (OD-7): SPEED's stop band is where the sum lands. The knob at 0.75 (forward at 1), a cable at depth -0.5, COUPLE 1:
    // the source 0.5 lands on 0.5 and 0.49 on 0.505, inside the band (|b| < 0.02): LOOP stopped there, as the knob would be;
    // 0.47 lands on 0.515, outside it: LOOP moves
    {
        std::string got;
        bool ok = true;
        for (const auto& [source, stopped] : { std::pair { 0.5f, true }, { 0.49f, true }, { 0.47f, false }, { 0.0f, false } })
        {
            auto r = rig ({ { kLoopSpeedCvIn, -0.5f } }, 1.0f, source);
            const float ratio = r->e.looper().ratio();
            ok = ok && (ratio == 0.0f) == stopped;
            got += (got.empty() ? "" : ", ") + std::to_string (ratio);
        }
        LoopRig knob;      // the control: the knob alone at 0.505 stops it too
        knob.c.lp = { 0.7f, 0.505f, 0.3f, 0.45f, 0.2f };
        knob.capture (1.0f);
        knob.run (0.3f);
        ok = ok && knob.e.looper().ratio() == 0.0f;
        check (ok, "MD-12 SPEED's stop band kept under a cable: summed to 0.5 and 0.505, LOOP stopped there; to 0.515 and 0.75, moving (ratios " + got + "); the knob alone at 0.505 stopped too");
    }
    // MD-13 (OD-6): SIZE's boundary. The knob at 0 and a cable at depth 1, COUPLE 1, so SIZE is the source. Moved by the cable,
    // the plain loop is left above 0.015 and entered below 0.005; at 0.012 and 0.008, it stays where it was. The knob alone
    // switches at 0.01, as ever
    {
        auto r = rig ({ { kLoopSizeCvIn, 1.0f } }, 1.0f, 0.0f);
        r->c.lp[kLoopSize] = 0.0f;
        std::string got;
        bool ok = true;
        for (const auto& [source, plain] : { std::pair { 0.0f, true }, { 0.012f, true }, { 0.016f, false }, { 0.008f, false }, { 0.012f, false }, { 0.004f, true }, { 0.008f, true } })
        {
            r->c.room.level = source;
            r->run (0.3f);
            const bool now = r->e.looper().plain();
            ok = ok && now == plain;
            got += std::string (got.empty() ? "" : ", ") + (now ? "plain" : "grains");
        }
        bool knobAlone = true;
        for (const auto& [size, plain] : { std::pair { 0.0098f, true }, { 0.0102f, false }, { 0.0098f, true } })
        {
            LoopRig k;
            k.c.lp[kLoopSize] = size;
            k.capture (1.0f);
            k.run (0.3f);
            knobAlone = knobAlone && k.e.looper().plain() == plain;
        }
        check (ok && knobAlone, "MD-13 SIZE under a cable: plain at 0 and 0.012, grains at 0.016, 0.008 and 0.012, plain at 0.004 and 0.008 (" + got + "); the knob alone: plain at 0.0098, grains at 0.0102 (N1's 0.01)");
    }
    // MD-13b: a cable into SIZE, then unplugged: once its input has glided back to 0 (1 s), the knob alone switches at
    // N1's 0.01 again, as if no cable had ever been plugged in
    {
        auto r = rig ({ { kLoopSizeCvIn, 1.0f } }, 1.0f, 0.3f);
        Graph g;
        g.connect (kLocalAudioOut, kLoopAudioIn);
        g.connect (kLoopAudioOut, kMasterAudioIn);
        PatchState s;
        s.graph = g;
        apply (s, r->c);
        r->run (1.0f);
        bool ok = true;
        std::string got;
        for (const auto& [size, plain] : { std::pair { 0.0098f, true }, { 0.0102f, false }, { 0.0098f, true } })
        {
            r->c.lp[kLoopSize] = size;
            r->run (0.3f);
            ok = ok && r->e.looper().plain() == plain;
            got += std::string (got.empty() ? "" : ", ") + (r->e.looper().plain() ? "plain" : "grains");
        }
        check (ok && r->e.loopTargets()[kLoopSize] == 0.0098f, "MD-13 a cable into SIZE unplugged: 1 s later the knob alone switches at 0.01 again (" + got + "), its target the knob exactly");
    }
    // MD-14: PANIC. LOOP's five cabled from DRIFT A and B, which run through PANIC, at full depth, COUPLE 1: after PANIC LOOP
    // is STOPPED and the master, which hears only LOOP, exact silence for 3 s
    {
        Graph g;
        for (int k = 0; k < kNumLoopParams; ++k) g.connect (k % 2 ? kDriftBOut : kDriftAOut, ins[k], k % 3 ? 1.0f : -1.0f);
        LoopRig r (g);
        r.c.p[kCouple] = 1.0f;
        r.c.dp = { 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f };
        r.capture (1.0f);
        r.run (1.0f);
        const bool heard = ! r.silent;
        r.e.panic();
        r.silent = true;
        r.run (3.0f);
        check (heard && r.silent && r.state() == loop::State::stopped, "MD-14 PANIC: LOOP's five inputs cabled from DRIFT A and B at full depth, COUPLE 1: after PANIC, LOOP STOPPED and 3 s of exact silence");
    }
    // MD-15: no allocation in process() or panic(), LOOP's five cabled from DRIFT A and B, captures and plays, PANIC every 500
    // blocks, on a thread that never ran the engine (RT-13's counter)
    {
        Graph g;
        for (int k = 0; k < kNumLoopParams; ++k) g.connect (k % 2 ? kDriftBOut : kDriftAOut, ins[k], k % 3 ? 1.0f : -1.0f);
        auto r = std::make_unique<LoopRig> (g);
        r->c.p[kCouple] = 1.0f;
        r->c.dp = { 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f };
        int during = -1, plays = 0;
        std::thread t ([&] {
            watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
            for (int b = 0; b < 12000; ++b)
            {
                if (b % 3000 == 10 || b % 3000 == 1500) ++r->c.la[kLoopCapture];      // a new loop, then it plays (N2)
                if (b % 3000 == 2600) r->e.panic();                                      // STOPPED, the loop kept
                if (b % 3000 == 2800) ++r->c.la[kLoopPlay];                               // PLAY restarts it
                r->step();
                plays += r->state() == loop::State::playing;
            }
            malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (during == 0 && plays > 1000, "MD-15 no allocation in process() or panic() with LOOP's five cabled from DRIFT A and B, captures, plays and PANIC (" + std::to_string (during)
                                               + " allocations; " + std::to_string (plays) + " blocks playing)");
    }
}

// ---- MD-16 to MD-24 (A72, step 5; OD-1 to OD-4, OD-8, OD-20; CONTROL-COVERAGE-AUDIT.md, section 3.2): TUNE, STATIC, MIX,
// COUPLE, DISSOLVE A's and B's WET, VOICE WET's LEVEL, the mixer's LEVEL and PAN, the master's LEVEL. The source is ROOM's
// LEVEL OUT (its control exactly); the targets are read through the probe, in the ports' order
static void mainCv()
{
    std::printf ("MD the rest of the continuous controls: TUNE (within its slot), STATIC, MIX, COUPLE, the wets, VOICE WET LEVEL, the mixer, the master's LEVEL (A72, step 5)\n");
    const int ins[16] = { kRadioTuneCvIn, kRadioStaticCvIn, kResMixCvIn, kResCoupleCvIn, kDissolveWetCvIn, kDissolveBWetCvIn, kVoiceWetLevelCvIn,
                          kMixerLevel1CvIn, kMixerLevel2CvIn, kMixerLevel3CvIn, kMixerLevel4CvIn, kMixerPan1CvIn, kMixerPan2CvIn, kMixerPan3CvIn, kMixerPan4CvIn, kMasterLevelCvIn };
    const char* const ids[16] = { "radio.tune_cv_in", "radio.static_cv_in", "resonator.mix_cv_in", "resonator.couple_cv_in", "dissolve.wet_cv_in", "dissolve_b.wet_cv_in",
                                  "voice_wet.level_cv_in", "mixer.level_1_cv_in", "mixer.level_2_cv_in", "mixer.level_3_cv_in", "mixer.level_4_cv_in", "mixer.pan_1_cv_in",
                                  "mixer.pan_2_cv_in", "mixer.pan_3_cv_in", "mixer.pan_4_cv_in", "master.level_cv_in" };
    const int nodes[16] = { kNodeRadio, kNodeRadio, kNodeVoice, kNodeVoice, kNodeDissolve, kNodeDissolveB, kNodeVoiceWet, kNodeMixer, kNodeMixer, kNodeMixer, kNodeMixer,
                            kNodeMixer, kNodeMixer, kNodeMixer, kNodeMixer, kNodeMaster };
    {
        bool declared = true;
        Graph g;
        for (int i = 0; i < 16; ++i)
        {
            const auto& p = ports[ins[i]];
            declared = declared && std::string (p.id) == ids[i] && p.direction == PortDirection::Input && p.type == PortType::CV && p.node == nodes[i]
                       && p.maxConnections == kMaxFanIn && findPort (ids[i]) == ins[i] && g.connect (i % 2 ? kDriftBOut : kDriftAOut, ins[i], 0.5f) == ConnectError::None;
        }
        declared = declared && loadPatch (savePatch (g, true)).size() == 16;
        check (declared, "MD-16 sixteen CV inputs declared, appended: TUNE, STATIC, MIX, COUPLE, DISSOLVE A's and B's WET, VOICE WET's LEVEL, the mixer's LEVEL 1 to 4 and PAN 1 to 4, the master's LEVEL (CV, four cables each, each its module's node; found by their IDs; cabled, saved and read back)");
    }
    constexpr double fs = 48000.0;
    constexpr int m = 256;
    // the knobs: TUNE off-centre in its slot (within 0.3, so the dial's own detune is 0); the rest away from their ends
    auto knobs = [] (Controls& c)
    {
        for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
        c.p[kStatic] = 0.4f; c.p[kMix] = 0.45f; c.p[kCouple] = 0.6f; c.p[kLevel] = 0.7f;
        c.tuneWithin = 0.3f; c.detune = 0.0f;
        c.wetA = 0.35f; c.wetB = 0.55f; c.voiceLevel = 1.5f;
        for (int i = 0; i < 2 * kNumChannels; ++i) c.mx[(size_t) i] = 0.2f + 0.07f * (float) i;
    };
    struct Rig { std::unique_ptr<Engine> e = std::make_unique<Engine>(); Controls c; Buf zero = Buf (m), l = Buf (m), r = Buf (m); void run (float seconds) { for (int k = 0; k < (int) (seconds * fs / m); ++k) e->process (zero.data(), zero.data(), zero.data(), l.data(), r.data(), m, c); } };
    auto rig = [&] (const std::vector<std::pair<int, float>>& cables, float source)
    {
        auto x = std::make_unique<Rig>();
        x->e->prepare (fs);
        knobs (x->c);
        x->c.room.level = source;
        PatchState s = legacyInstrument (Controls::kPlayedDissolve, 1);
        for (const auto& [in, depth] : cables) s.graph.connect (kRoomLevelOut, in, depth);
        apply (s, x->c);
        x->run (0.5f);
        return x;
    };
    // what each target is with no cable: the knob, in the probe's order
    auto plain = [&] (const Controls& c) -> std::array<float, 16>
    { return { 0.0f, c.p[kStatic], c.p[kMix], c.p[kCouple], c.wetA, c.wetB, c.voiceLevel, c.mx[0], c.mx[1], c.mx[2], c.mx[3], c.mx[4], c.mx[5], c.mx[6], c.mx[7], c.p[kLevel] }; };
    // MD-17: no cable into them, each target its knob, bit for bit (a cable elsewhere)
    {
        auto x = rig ({ { kSpaceCutoffIn, 0.8f } }, 0.7f);
        const auto got = x->e->mainTargets(), want = plain (x->c);
        int same = 0;
        for (int i = 0; i < 16; ++i) same += got[(size_t) i] == want[(size_t) i];
        check (same == 16, "MD-17 no cable into the sixteen: each target is its knob, bit for bit (a cable elsewhere, COUPLE 0.6): " + std::to_string (same) + " of 16");
    }
    // MD-18: L0 for STATIC, MIX, the wets and the mixer's eight: knob + COUPLE x depth x source, clamped to 0..1; VOICE WET's
    // LEVEL the same in its 0..4 (OD-8); each moves its own target and nothing else (COUPLE's own input apart: MD-19)
    {
        int moved = 0, cases = 0;
        for (const float depth : { 0.6f, -0.45f })
            for (int i = 1; i < 15; ++i)
            {
                if (i == 3) continue;
                auto x = rig ({ { ins[i], depth } }, 0.5f);
                auto want = plain (x->c);
                const float k = want[(size_t) i];
                want[(size_t) i] = std::clamp (k + 0.6f * depth * 0.5f, 0.0f, i == 6 ? 4.0f : 1.0f);
                const auto got = x->e->mainTargets();
                bool ok = true;
                for (int j = 0; j < 16; ++j) ok = ok && std::abs (got[(size_t) j] - want[(size_t) j]) < 1.0e-4f;
                moved += ok; ++cases;
            }
        check (moved == cases, "MD-18 STATIC, MIX, the wets, VOICE WET's LEVEL (its own units) and the mixer's LEVEL and PAN: each its knob plus COUPLE x depth x source (COUPLE 0.6; depths 0.6 and -0.45; the source 0.5), nothing else moved: "
                                   + std::to_string (moved) + " of " + std::to_string (cases));
    }
    // MD-19 (OD-3): COUPLE's input adds to the knob, not scaled by COUPLE; and the COUPLE it makes scales every other cable
    {
        auto a = rig ({ { kResCoupleCvIn, 0.5f } }, 0.5f);       // 0.6 + 0.25
        auto b = rig ({ { kResCoupleCvIn, -1.0f } }, 1.0f);      // 0.6 - 1, clamped to 0
        auto c = rig ({ { kResCoupleCvIn, 0.5f }, { kResMixCvIn, 1.0f } }, 0.5f);      // MIX: 0.45 + 0.85 x 0.5
        auto d = rig ({ { kResCoupleCvIn, 1.0f } }, 1.0f);       // 0.6 + 1, clamped to 1
        auto z = rig ({ { kResCoupleCvIn, 0.5f } }, 0.5f);       // the knob at 0: 0 + 0.25. COUPLE's knob at 0 no longer silences every cable
        z->c.p[kCouple] = 0.0f;                                  // when a cable is in COUPLE's own input (OD-3; RM-15's rule otherwise)
        z->run (0.5f);
        const float ga = a->e->mainTargets()[3], gb = b->e->mainTargets()[3], gc = c->e->mainTargets()[2], gd = d->e->mainTargets()[3], gz = z->e->mainTargets()[3];
        check (std::abs (ga - 0.85f) < 1.0e-4f && gb == 0.0f && std::abs (gc - (0.45f + 0.85f * 0.5f)) < 1.0e-4f && gd == 1.0f && std::abs (gz - 0.25f) < 1.0e-4f,
               "MD-19 COUPLE's input is the knob plus the input (0.6 + 0.25 = " + std::to_string (ga) + "; 0.6 - 1 clamped to " + std::to_string (gb) + "; 0.6 + 1 clamped to "
               + std::to_string (gd) + "; the knob at 0, + 0.25 = " + std::to_string (gz) + "), not x COUPLE; the COUPLE it makes scales MIX's cable (" + std::to_string (gc) + ")");
    }
    // MD-20 (OD-4): the master's LEVEL only attenuates: knob x clamp (1 + COUPLE x s, 0, 1). The knob 0.7 is its ceiling
    {
        std::string got;
        bool ok = true;
        for (const auto& [depth, source, want] : { std::tuple { 1.0f, 1.0f, 0.7f }, { 0.4f, 0.5f, 0.7f }, { -0.5f, 1.0f, 0.7f * 0.7f }, { -1.0f, 1.0f, 0.7f * 0.4f } })
        {
            auto x = rig ({ { kMasterLevelCvIn, depth } }, source);
            const float g = x->e->mainTargets()[15];
            ok = ok && std::abs (g - want) < 1.0e-4f && g <= 0.7f;
            got += (got.empty() ? "" : ", ") + std::to_string (g);
        }
        check (ok, "MD-20 the master's LEVEL attenuates only: the knob 0.7 under +1 and +0.2 stays 0.7, under -0.5 is 0.49, under -1 is 0.28, COUPLE 0.6 (" + got + "); never above the knob");
    }
    // MD-21: full scale reaches the clamp exactly and no further (the 0..1 ones at 1 and 0, VOICE WET's LEVEL at 4 and 0)
    {
        bool ends = true;
        for (int i = 1; i < 15; ++i)
        {
            if (i == 3) continue;
            auto up = rig ({ { ins[i], 1.0f } }, 1.0f), down = rig ({ { ins[i], -1.0f } }, 1.0f);
            // COUPLE 0.6 moves a knob by at most 0.6: these knobs are within 0.6 of each end but VOICE WET's LEVEL; COUPLE 1 for the ends
            up->c.p[kCouple] = 1.0f; down->c.p[kCouple] = 1.0f;
            if (i == 6) { up->c.voiceLevel = 3.5f; down->c.voiceLevel = 0.5f; }
            up->run (0.5f); down->run (0.5f);
            ends = ends && up->e->mainTargets()[(size_t) i] == (i == 6 ? 4.0f : 1.0f) && down->e->mainTargets()[(size_t) i] == 0.0f;
        }
        check (ends, "MD-21 a full-scale cable at COUPLE 1 takes STATIC, MIX, the wets, the mixer's eight to 1 and to 0, and VOICE WET's LEVEL to 4 and to 0, exactly, and no further");
    }
    // MD-22 (OD-2): TUNE's input moves the detune within the slot, half a slot at full scale, and never past its edge. TUNE
    // at 0.3 of its slot (the dial's detune 0): +0.4 x COUPLE 0.6 x 0.5 / 2 keeps it in the clean middle; full scale at
    // COUPLE 1 reaches the slot's edge (detune 1) and stays there
    {
        auto a = rig ({ { kRadioTuneCvIn, 0.4f } }, 0.5f);       // within 0.3 + 0.06 = 0.36: d 0.28, clean
        auto b = rig ({ { kRadioTuneCvIn, -1.0f } }, 1.0f);      // within 0.3 - 0.3 = 0: the edge, d 1
        auto c = rig ({ { kRadioTuneCvIn, -0.5f } }, 1.0f);      // within 0.3 - 0.15 = 0.15: d 0.7, (0.7 - 0.4) / 0.6 = 0.5
        b->c.p[kCouple] = 1.0f;      // and at COUPLE 1, the same edge: never past it
        b->run (0.5f);
        auto u = rig ({ { kRadioTuneCvIn, -0.5f } }, 1.0f);      // then unplugged: the dial's own detune, exactly, 1 s later
        u->c.detune = 0.25f;
        {
            PatchState s = legacyInstrument (Controls::kPlayedDissolve, 1);
            apply (s, u->c);
        }
        u->run (1.0f);
        const float ga = a->e->mainTargets()[0], gb = b->e->mainTargets()[0], gc = c->e->mainTargets()[0], gu = u->e->mainTargets()[0];
        check (ga == 0.0f && gb == 1.0f && std::abs (gc - 0.5f) < 1.0e-4f && gu == 0.25f,
               "MD-22 TUNE's input moves the detune within the slot: clean at 0.36 of it (" + std::to_string (ga) + "), 0.5 at 0.15 (" + std::to_string (gc)
               + "), the edge's full detune at full scale and no further (" + std::to_string (gb) + "); unplugged, the dial's own detune exactly (" + std::to_string (gu)
               + "); the station is the dial's (the engine asks for none)");
    }
    // MD-23: PANIC. All sixteen cabled from DRIFT A and B at full depth, COUPLE 1, the tuner fetching (its static heard):
    // after PANIC, 3 s of exact silence (STATIC's input does not lift PANIC's mute; LEVEL's input cannot raise the master)
    {
        auto x = std::make_unique<Rig>();
        x->e->prepare (fs);
        knobs (x->c);
        x->c.p[kCouple] = 1.0f;
        x->c.gap = 1.0f;
        x->c.dp = { 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f };
        PatchState s = legacyInstrument (Controls::kPlayedDissolve, 1);
        for (int k = 0; k < 16; ++k) s.graph.connect (k % 2 ? kDriftBOut : kDriftAOut, ins[k], k == 3 || k == 15 || k % 3 ? 1.0f : -1.0f);      // COUPLE and the master's LEVEL up: heard before PANIC
        apply (s, x->c);
        float before = 0.0f, peak = 0.0f;
        for (int k = 0; k < (int) (1.0 * fs / m); ++k) { x->e->process (x->zero.data(), x->zero.data(), x->zero.data(), x->l.data(), x->r.data(), m, x->c); for (int i = 0; i < m; ++i) before = std::max (before, std::abs (x->l[(size_t) i])); }
        x->e->panic();
        for (int k = 0; k < (int) (3.0 * fs / m); ++k) { x->e->process (x->zero.data(), x->zero.data(), x->zero.data(), x->l.data(), x->r.data(), m, x->c); for (int i = 0; i < m; ++i) peak = std::max ({ peak, std::abs (x->l[(size_t) i]), std::abs (x->r[(size_t) i]) }); }
        check (before > 1.0e-3f && peak == 0.0f, "MD-23 PANIC: the sixteen cabled from DRIFT A and B at full depth, COUPLE 1, the tuner's static heard: 3 s after PANIC, exact silence (peak "
                                                  + std::to_string (peak) + "; " + std::to_string (before) + " before)");
    }
    // MD-25 (D21; PT-06's form): COUPLE's knob at 0, so STRIKE's cable plucks nothing, until a cable into COUPLE opens it. The
    // S&H feeds both. PANIC holds STRIKE: COUPLE's input recovers from PANIC by itself and the S&H's value rises into STRIKE
    // again, and neither plucks; the user's restart plucks nothing by itself; the next rise plucks
    {
        auto strike = [&] (bool coupled, int& before, int& held, int& restarted, int& after)
        {
            Graph g;
            g.connect (kRoomHitsTrigOut, kShTriggerIn);
            g.connect (kRoomLevelOut, kShSignalIn);
            g.connect (kShHoldOut, kResExciteIn);
            if (coupled) g.connect (kShHoldOut, kResCoupleCvIn);
            Engine e;
            e.prepare (48000.0);
            Controls c;
            for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
            c.p[kCouple] = 0.0f;
            c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
            PatchState s;
            s.graph = g;
            apply (s, c);
            float zero[64] = {}, l[64], r[64];
            auto run = [&] (float seconds, float level, float activity)
            {
                c.room.level = level; c.room.activity = activity;
                for (int b = 0; b < (int) (seconds * 48000.0f / 64.0f); ++b) e.process (zero, zero, zero, l, r, 64, c);
            };
            auto sample = [&] (float level) { run (0.15f, level, 0.0f); run (0.15f, level, 0.5f); };
            sample (0.1f);
            sample (0.8f);
            before = e.resonator().hits;
            e.panic();
            c.strikeHeld = true;
            run (0.5f, 0.8f, 0.5f);
            sample (0.1f);
            sample (0.8f);
            held = e.resonator().hits;
            c.strikeHeld = false;
            run (0.3f, 0.8f, 0.5f);
            restarted = e.resonator().hits;
            sample (0.1f);
            sample (0.8f);
            after = e.resonator().hits;
        };
        int b0, h0, r0, a0, b1, h1, r1, a1;
        strike (false, b0, h0, r0, a0);
        strike (true, b1, h1, r1, a1);
        check (b0 == 0 && a0 == 0 && b1 == 1 && h1 == b1 && r1 == h1 && a1 == h1 + 1,
               "MD-25 COUPLE's knob at 0: STRIKE's cable plucks nothing (" + std::to_string (a0) + "); a cable into COUPLE opens it, a rise plucks (" + std::to_string (b1)
               + "); after PANIC, COUPLE back by itself and a new rise pluck nothing (" + std::to_string (h1 - b1) + "); a restart nothing by itself (" + std::to_string (r1 - h1)
               + "); the next rise plucks (" + std::to_string (a1 - r1) + ")");
    }
    // MD-24: no allocation in process() or panic() with the sixteen cabled from DRIFT A and B, knobs moving, PANIC every 500
    // blocks, on a thread that never ran the engine (RT-13's counter)
    {
        auto x = std::make_unique<Rig>();
        x->e->prepare (fs);
        knobs (x->c);
        x->c.p[kCouple] = 1.0f;
        x->c.dp = { 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f };
        PatchState s = legacyInstrument (Controls::kPlayedDissolve, 1);
        for (int k = 0; k < 16; ++k) s.graph.connect (k % 2 ? kDriftBOut : kDriftAOut, ins[k], k % 3 ? 1.0f : -1.0f);
        apply (s, x->c);
        TestSource a;
        a.prepare (fs * 0.73);
        Buf radio (m);
        int during = -1;
        float loudest = 0.0f;
        std::thread t ([&] {
            watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
            for (int b = 0; b < 3000; ++b)
            {
                for (auto& v : radio) v = 1.6f * a.next();
                x->c.p[kStatic] = (float) (b % 11) / 10.0f;
                x->c.mx[(size_t) (b % 8)] = (float) (b % 13) / 12.0f;
                x->c.gap = b % 700 < 100 ? 1.0f : 0.0f;
                if (b % 500 == 499) x->e->panic();
                x->e->process (radio.data(), radio.data(), radio.data(), x->l.data(), x->r.data(), m, x->c);
                for (int i = 0; i < m; ++i) loudest = std::max (loudest, std::abs (x->l[(size_t) i]));
            }
            malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (during == 0 && loudest > 0.01f, "MD-24 no allocation in process() or panic() with the sixteen cabled from DRIFT A and B, knobs moving, the tuner fetching, PANIC every 500 blocks ("
                                               + std::to_string (during) + " allocations; peak " + std::to_string (loudest) + ")");
    }
}

// ---- A72, step 6 (OD-11; D20, OD-23): STRIKE's trigger input, a pluck of one strength under STRIKE's PANIC hold, and ROOM's
// CLEAR IN, a press of CLEAR. MD-26 to MD-31
static void strikeClear()
{
    std::printf ("MD STRIKE's trigger input and ROOM's CLEAR IN (A72, step 6)\n");
    {
        const int ins[2] = { kResStrikeIn, kSpaceClearIn };
        const char* const ids[2] = { "resonator.strike_in", "space.clear_in" };
        const int nodes[2] = { kNodeVoice, kNodeDelay };
        bool declared = true;
        for (int i = 0; i < 2; ++i)
        {
            const auto& p = ports[ins[i]];
            Graph g;
            declared = declared && std::string (p.id) == ids[i] && p.direction == PortDirection::Input && p.type == PortType::Trigger && p.node == nodes[i]
                       && p.maxConnections == 1 && findPort (ids[i]) == ins[i]
                       && g.connect (kDriftAOut, ins[i]) != ConnectError::None && g.connect (kLocalAudioOut, ins[i]) != ConnectError::None
                       && g.connect (kRoomHitsTrigOut, ins[i]) == ConnectError::None && g.connect (kDriftATrigOut, ins[i]) != ConnectError::None
                       && loadPatch (savePatch (g, true)).size() == 1;
        }
        check (declared, "MD-26 two trigger inputs declared, appended: resonator.strike_in (STRIKE, the voice's node) and space.clear_in (CLEAR, DELAY's node); one cable each, "
                         "from a trigger output only (a CV or an audio output refused, a second cable refused); found by their IDs, saved and read back");
    }
    // STRIKE IN fed by the MIC's HITS trigger output: a rise of the activity through 0.35 after it was below 0.2 is one event
    struct Strike
    {
        Engine e;
        Controls c;
        float zero[64] = {}, l[64] = {}, r[64] = {};
        float peak = 0.0f;
        void run (float seconds) { for (int b = 0; b < (int) (seconds * 48000.0f / 64.0f); ++b) { e.process (zero, zero, zero, l, r, 64, c); for (int i = 0; i < 64; ++i) peak = std::max ({ peak, std::abs (l[i]), std::abs (r[i]) }); } }
        void rise() { c.room.activity = 0.0f; run (0.15f); c.room.activity = 0.5f; run (0.15f); }
        int plucks() const { return e.resonator().hits; }
    };
    auto strikeRig = [] (bool cabled, float couple)
    {
        auto x = std::make_unique<Strike>();
        x->e.prepare (48000.0);
        for (int i = 0; i < kNumParams; ++i) x->c.p[i] = paramDefaults[i];
        x->c.p[kCouple] = couple;
        x->c.strum = Controls::kPlayedStrum; x->c.stereo = Controls::kPlayedStereo; x->c.strikeResponse = Controls::kPlayedStrikeResponse;
        PatchState s;
        s.graph.connect (kRingsAudioOut, kMasterAudioIn);      // the resonator heard: a pluck is in the output
        if (cabled) s.graph.connect (kRoomHitsTrigOut, kResStrikeIn);
        apply (s, x->c);
        return x;
    };
    // MD-27: a pluck per rising edge, of one strength, whatever COUPLE (no trigger input is scaled by COUPLE); a level held high
    // plucks nothing more; no cable, nothing
    {
        const float couples[3] = { 0.0f, 0.4f, 1.0f };
        int counts[3] = {};
        float velocity[3] = {};
        for (int k = 0; k < 3; ++k)
        {
            auto x = strikeRig (true, couples[k]);
            x->rise(); x->rise(); x->rise();
            x->run (0.5f);
            counts[k] = x->plucks();
            velocity[k] = x->e.resonator().velocity;
        }
        auto none = strikeRig (false, 1.0f);
        none->rise(); none->rise();
        check (counts[0] == 3 && counts[1] == 3 && counts[2] == 3 && velocity[0] == Engine::kStrikeTriggerVelocity && velocity[1] == velocity[0] && velocity[2] == velocity[0]
               && none->plucks() == 0,
               "MD-27 STRIKE IN: three rises, three plucks at COUPLE 0, 0.4 and 1 (" + std::to_string (counts[0]) + ", " + std::to_string (counts[1]) + ", " + std::to_string (counts[2])
               + "), each of one strength (" + std::to_string (velocity[0]) + ", " + std::to_string (velocity[1]) + ", " + std::to_string (velocity[2]) + "; the constant "
               + std::to_string (Engine::kStrikeTriggerVelocity) + "); held high, nothing more; no cable, nothing (" + std::to_string (none->plucks()) + ")");
    }
    // MD-59 (A74, the owner: 0.4 "too soft"): plucks with nothing else sounding, in each model, their peaks averaged over 16
    // (the strings excite each with a random burst, 2 dB apart from one to the next). STRIKE IN's are 2 dB louder at least than
    // STRIKE CV's full-scale hits at COUPLE 0.4 (what they were), and no louder than those at COUPLE 1, strength 1: the
    // strongest the resonator was accepted with (RINGS-R8, L3 and RP-21). The CV's own strengths as before
    {
        struct Plucked { double dB = 0.0; float peak = 0.0f, velocity = 0.0f; };
        auto pluck = [&] (int model, bool trigger, float couple) {
            auto x = strikeRig (trigger, couple);
            x->c.model = model;
            if (! trigger)
            {
                PatchState s;
                s.graph.connect (kRingsAudioOut, kMasterAudioIn); s.graph.connect (kRoomActivityOut, kResExciteIn, 1.0f);
                apply (s, x->c);
            }
            Plucked p;
            for (int k = 0; k < 16; ++k)
            {
                x->c.room.activity = 0.0f; x->run (1.0f);
                x->peak = 0.0f;
                x->c.room.activity = 1.0f; x->run (0.3f);
                p.dB += 20.0 * std::log10 (std::max (x->peak, 1.0e-9f)) / 16.0; p.peak = std::max (p.peak, x->peak);
            }
            p.velocity = x->e.resonator().velocity;
            return p;
        };
        bool each = true;
        std::string said;
        for (int m = 0; m < 3; ++m)
        {
            const auto t = pluck (m, true, 0.4f), soft = pluck (m, false, 0.4f), hard = pluck (m, false, 1.0f);
            each = each && t.dB - soft.dB >= 2.0 && t.dB <= hard.dB && t.peak < Engine::kCeiling && soft.velocity == 0.4f && hard.velocity == 1.0f;
            said += (m == 0 ? "modal " : m == 1 ? "; sympathetic " : "; string ") + decimals (t.dB - soft.dB, 1) + " dB over it, " + decimals (hard.dB - t.dB, 1)
                    + " dB under COUPLE 1's, peak " + decimals (t.peak, 3);
        }
        check (each, "MD-59 STRIKE IN's plucks, strength " + decimals (Engine::kStrikeTriggerVelocity, 2) + ", against STRIKE CV's full-scale hits at COUPLE 0.4: " + said);
    }
    // MD-28: STRIKE's own 80 ms: an edge sooner after the last one acted on is dropped, never queued
    {
        auto x = strikeRig (false, 0.4f);
        auto pulse = [&] (float after) { x->e.strikePush = 1.0f; x->run (64.0f / 48000.0f); x->e.strikePush = 0.0f; x->run (after); };
        pulse (0.040f); pulse (0.120f); pulse (0.085f); pulse (0.5f);
        check (x->plucks() == 3, "MD-28 STRIKE IN, four edges, the second 41 ms after the first, the others 121 and 86 ms after the one before: the second dropped, 3 plucks ("
                                 + std::to_string (x->plucks()) + ")");
    }
    // MD-29 (D21, PR-6; PT-06's form): PANIC holds STRIKE IN as it holds STRIKE's cable: edges after it pluck nothing and the
    // output stays exactly silent; the user's restart plucks nothing by itself; the next edge plucks
    {
        auto x = strikeRig (true, 0.4f);
        x->rise();
        const int before = x->plucks();
        const float heard = x->peak;
        x->e.panic();
        x->c.strikeHeld = true;
        x->peak = 0.0f;
        x->rise(); x->rise(); x->rise();
        const int held = x->plucks();
        const float silent = x->peak;
        x->c.strikeHeld = false;
        x->c.room.activity = 0.0f;
        x->run (0.3f);
        const int restarted = x->plucks();
        x->peak = 0.0f;
        x->rise();
        const int after = x->plucks();
        check (before == 1 && heard > 1.0e-3f && held == before && silent == 0.0f && restarted == held && after == held + 1 && x->peak > 1.0e-3f,
               "MD-29 STRIKE IN and PANIC (D21), RINGS OUT into MASTER: a pluck before (" + std::to_string (before) + ", peak " + std::to_string (heard) + "); three edges after PANIC pluck nothing (" + std::to_string (held - before)
               + ") and the output is exactly silent (peak " + std::to_string (silent) + "); the restart nothing by itself (" + std::to_string (restarted - held)
               + "); the next edge plucks (" + std::to_string (after - restarted) + ", peak " + std::to_string (x->peak) + ")");
    }
    // MD-30: CLEAR IN is a press of CLEAR. LOCAL into DELAY, DELAY into MASTER: a tail rings; the button, and an edge pushed in
    // the same block, leave the same samples, exactly zero from 60 ms on; one from the MIC's HITS empties it too; none rings on
    {
        struct Room
        {
            Engine e;
            Controls c;
            float zero[64] = {}, local[64] = {}, l[64] = {}, r[64] = {};
            std::vector<float> out;
            uint32_t noise = 12345u;
            void run (float seconds, bool sound)
            {
                for (int b = 0; b < (int) (seconds * 48000.0f / 64.0f); ++b)
                {
                    for (auto& v : local) { noise = noise * 1664525u + 1013904223u; v = sound ? 0.5f * (float) (int32_t) noise / 2147483648.0f : 0.0f; }
                    e.process (zero, zero, local, l, r, 64, c);
                    out.insert (out.end(), l, l + 64);
                }
            }
        };
        auto roomRun = [] (int how)      // 0 nothing; 1 the button; 2 an edge pushed into CLEAR IN; 3 an edge from the MIC's HITS by a cable
        {
            auto x = std::make_unique<Room>();
            x->e.prepare (48000.0);
            for (int i = 0; i < kNumParams; ++i) x->c.p[i] = paramDefaults[i];
            PatchState s;
            s.graph.connect (kLocalAudioOut, kDelayAudioIn);
            s.graph.connect (kDelayAudioOut, kMasterAudioIn);
            if (how == 3) s.graph.connect (kRoomHitsTrigOut, kSpaceClearIn);
            s.spaceOn = { 0, 1, 0 };
            apply (s, x->c);
            x->run (0.5f, true);
            x->run (0.1f, false);
            const size_t at = x->out.size();
            if (how == 1) ++x->c.spaceClear;
            if (how == 2) x->e.clearPush = 1.0f;
            if (how == 3) x->c.room.activity = 0.5f;
            x->run (64.0f / 48000.0f, false);
            x->e.clearPush = 0.0f;
            x->run (1.0f, false);
            return std::make_pair (std::move (x->out), at);
        };
        const auto none = roomRun (0), button = roomRun (1), pushed = roomRun (2), cabled = roomRun (3);
        auto peakFrom = [] (const std::vector<float>& y, size_t from) { float p = 0.0f; for (size_t i = from; i < y.size(); ++i) p = std::max (p, std::abs (y[i])); return p; };
        const size_t later = none.second + (size_t) (0.06 * 48000.0);
        const float ringing = peakFrom (none.first, later), cleared = peakFrom (button.first, later), viaCable = peakFrom (cabled.first, later + (size_t) (0.02 * 48000.0));
        check (ringing > 1.0e-3f && button.first == pushed.first && cleared == 0.0f && viaCable == 0.0f,
               "MD-30 CLEAR IN: LOCAL into DELAY, a tail ringing without CLEAR (peak " + std::to_string (ringing) + " from 60 ms on); the button and an edge in the same block leave the same samples ("
               + std::string (button.first == pushed.first ? "identical" : "different") + "), exactly zero from 60 ms on (" + std::to_string (cleared) + "); an edge from the MIC's HITS likewise ("
               + std::to_string (viaCable) + ")");
    }
    // MD-31: no allocation in process() or panic() with both cabled from DRIFT's trigger outputs, edges pushed, PANIC every 500 blocks
    {
        auto x = std::make_unique<Strike>();
        x->e.prepare (48000.0);
        for (int i = 0; i < kNumParams; ++i) x->c.p[i] = paramDefaults[i];
        x->c.strum = Controls::kPlayedStrum;
        PatchState s = legacyInstrument (Controls::kPlayedDissolve, 1);
        s.graph.connect (kDriftATrigOut, kResStrikeIn);
        s.graph.connect (kDriftBTrigOut, kSpaceClearIn);
        x->c.dp = { 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f };
        apply (s, x->c);
        int during = -1;
        std::thread t ([&] {
            watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
            for (int b = 0; b < 3000; ++b)
            {
                x->e.strikePush = b % 7 == 0 ? 1.0f : 0.0f;
                x->e.clearPush = b % 11 == 0 ? 1.0f : 0.0f;
                if (b % 500 == 499) x->e.panic();
                x->e.process (x->zero, x->zero, x->zero, x->l, x->r, 64, x->c);
            }
            malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (during == 0 && x->plucks() > 0, "MD-31 no allocation in process() or panic() with STRIKE IN and CLEAR IN cabled from DRIFT's triggers, edges pushed, PANIC every 500 blocks ("
                                               + std::to_string (during) + " allocations; " + std::to_string (x->plucks()) + " plucks)");
    }
}

// ---- A72, step 6 (D20, OD-21): DRIFT A's and B's RESEED, two trigger inputs. A rise gives that generator the seed
// fract(seed + 0.61803398875) and restarts it from it, from the next control interval: as a restore does (C3.8), the
// output back to 0 and the trajectory a fresh generator's from the new seed. PANIC holds nothing here: a reseed starts no sound
static void reseed()
{
    std::printf ("MD DRIFT's RESEED inputs (A72, step 6)\n");
    auto bits = [] (float a, float b) { return std::bit_cast<uint32_t> (a) == std::bit_cast<uint32_t> (b); };
    {
        const int ins[2] = { kDriftAReseedIn, kDriftBReseedIn };
        const char* const ids[2] = { "drift_a.reseed_in", "drift_b.reseed_in" };
        const int nodes[2] = { kNodeDriftA, kNodeDriftB };
        bool declared = true;
        for (int i = 0; i < 2; ++i)
        {
            const auto& p = ports[ins[i]];
            Graph g;
            declared = declared && std::string (p.id) == ids[i] && p.direction == PortDirection::Input && p.type == PortType::Trigger && p.node == nodes[i]
                       && p.maxConnections == 1 && findPort (ids[i]) == ins[i] && g.connect (kDriftAOut, ins[i]) != ConnectError::None
                       && g.connect (kDriftATrigOut + i, ins[i]) == ConnectError::None && g.connect (kRoomHitsTrigOut, ins[i]) != ConnectError::None
                       && loadPatch (savePatch (g, true)).size() == 1;
        }
        check (declared && kNumInputs <= 128, "MD-34 two trigger inputs declared, appended: drift_a.reseed_in and drift_b.reseed_in (RESEED, on A's and B's input nodes); one cable each, "
                                              "from a trigger output only; a generator's own event output accepted (its outputs are on DRIFT's node); saved and read back ("
                                              + std::to_string (kNumInputs) + " inputs)");
    }
    struct Rig
    {
        Engine e;
        Controls c;
        float zero[16] = {}, l[16], r[16];
        explicit Rig (const Graph& g)
        {
            e.prepare (48000.0);
            for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
            c.dp = driftDefaults();
            c.dp[kDriftASpeed] = 0.9f; c.dp[kDriftBSpeed] = 0.8f;
            PatchState s;
            s.graph = g;
            apply (s, c);
        }
        void step() { e.process (zero, zero, zero, l, r, 16, c); }
        float out (int port) const { return e.output (port, 0); }
    };
    auto knobsOf = [] (const Controls& c, int g) { drift::Controls k; const auto* d = &c.dp[(size_t) (4 * g)]; k.speed = d[0]; k.range = d[1]; k.offset = d[2]; k.mix = d[3]; return k; };
    constexpr float rate = 48000.0f / 16.0f;
    // MD-35: one edge into A's RESEED at interval 3000: from the next interval A is a fresh generator from fract(seed A + 0.618...),
    // bit for bit; B exactly as without the edge; the seed the engine reports is the new one
    {
        Rig w ({}), quiet ({});
        drift::Generator a (drift::kSeedA);
        int differ = 0, bDiffer = 0;
        float jumpFrom = 0.0f, jumpTo = 1.0f;
        const float wantSeed = drift::reseeded (drift::kSeedA);
        for (int k = 0; k < 12000; ++k)
        {
            w.e.reseedPush[0] = k == 3000 ? 1.0f : 0.0f;
            w.step(); quiet.step();
            if (k == 2999) jumpFrom = w.out (kDriftAOut);
            if (k == 3000) a.restart (wantSeed);
            a.process (knobsOf (w.c, 0), 0.0f, false, rate);
            if (k == 3000) jumpTo = w.out (kDriftAOut);
            if (k >= 3000) differ += ! bits (w.out (kDriftAOut), a.out);
            bDiffer += ! bits (w.out (kDriftBOut), quiet.out (kDriftBOut));
        }
        check (differ == 0 && bDiffer == 0 && bits (w.e.driftSeed (0), wantSeed) && bits (w.e.driftSeed (1), drift::kSeedB) && ! bits (wantSeed, drift::kSeedA),
               "MD-35 an edge into A's RESEED: from that interval A is a fresh generator from seed " + decimals (wantSeed, 6) + " (fract(" + decimals (drift::kSeedA, 6) + " + 0.618...)), bit for bit over 9000 "
               "intervals (" + std::to_string (differ) + " differ); its output jumps from " + decimals (jumpFrom, 4) + " to " + decimals (jumpTo, 4) + " (a restart, C3.8); B untouched ("
               + std::to_string (bDiffer) + " differ); the engine reports the new seed");
    }
    // MD-36: edges 10 ms apart: the second dropped (20 ms apart at least); a level held high reseeds once; B's input reseeds B alone
    {
        Rig w ({});
        auto push = [&w] (int g, int intervals, float v) { for (int k = 0; k < intervals; ++k) { w.e.reseedPush[g] = v; w.step(); } };
        push (0, 1, 1.0f); push (0, 29, 0.0f); push (0, 1, 1.0f); push (0, 200, 0.0f);      // 30 intervals = 10 ms
        const float afterTwo = w.e.driftSeed (0);
        push (0, 3000, 1.0f); push (0, 1, 0.0f);
        const float afterHeld = w.e.driftSeed (0);
        push (1, 1, 1.0f); push (1, 10, 0.0f);
        const float one = drift::reseeded (drift::kSeedA), two = drift::reseeded (one);
        check (bits (afterTwo, one) && bits (afterHeld, two) && bits (w.e.driftSeed (0), two) && bits (w.e.driftSeed (1), drift::reseeded (drift::kSeedB)),
               "MD-36 two edges 10 ms apart reseed A once (" + decimals (afterTwo, 6) + "); a level held high for a second, once more (" + decimals (afterHeld, 6) + "); an edge into B's reseeds B alone");
    }
    // MD-37: the self-patch, A's event into A's RESEED: each event reseeds A one control interval later (never in the same
    // interval: no loop without a delay); 60 s stay finite, inside +-2, the seed new at every reseed, the events counted
    {
        Graph g;
        g.connect (kDriftATrigOut, kDriftAReseedIn);
        Rig w (g);
        int reseeds = 0, sameInterval = 0, bad = 0, repeated = 0;
        float seed = w.e.driftSeed (0), lo = 0.0f, hi = 0.0f;
        bool eventBefore = false;
        auto events = w.e.trigCount (kDriftATrigOut);
        for (int k = 0; k < (int) (60.0f * rate); ++k)
        {
            w.step();
            const float now = w.e.driftSeed (0), v = w.out (kDriftAOut);
            const bool event = w.e.trigCount (kDriftATrigOut) != events;
            events = w.e.trigCount (kDriftATrigOut);
            if (! bits (now, seed)) { ++reseeds; sameInterval += event; repeated += ! eventBefore; seed = now; }
            bad += ! std::isfinite (v) || std::abs (v) > 2.0f;
            lo = std::min (lo, v); hi = std::max (hi, v);
            eventBefore = event;
        }
        check (reseeds > 10 && sameInterval == 0 && repeated == 0 && bad == 0,
               "MD-37 A's event into its own RESEED, 60 s: " + std::to_string (reseeds) + " reseeds, each the interval after an event (" + std::to_string (repeated) + " otherwise), none in an event's "
               "own interval; the output finite and inside +-2 (" + decimals (lo, 3) + " .. " + decimals (hi, 3) + "). With every reseed a restart, A plays its first segment again and again");
    }
    // MD-38: PANIC neither reseeds nor holds RESEED: an edge after PANIC reseeds; no allocation with both cabled, edges pushed, PANIC
    {
        Graph g;
        g.connect (kDriftATrigOut, kDriftAReseedIn);
        g.connect (kDriftBTrigOut, kDriftBReseedIn);
        auto w = std::make_unique<Rig> (g);
        w->e.panic();
        const float held = w->e.driftSeed (0);
        w->e.reseedPush[0] = 1.0f; w->step(); w->e.reseedPush[0] = -1.0f;
        const bool reseeds = bits (held, drift::kSeedA) && bits (w->e.driftSeed (0), drift::reseeded (drift::kSeedA));
        int during = -1;
        std::thread t ([&] {
            watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
            for (int b = 0; b < 20000; ++b)
            {
                w->e.reseedPush[1] = b % 97 == 0 ? 1.0f : 0.0f;
                if (b % 3000 == 2999) w->e.panic();
                w->step();
            }
            malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (reseeds && during == 0, "MD-38 PANIC keeps the seed and holds no RESEED: an edge after it reseeds; no allocation in process() or panic() with both cabled, edges pushed, PANIC every 3000 blocks ("
                                       + std::to_string (during) + " allocations)");
    }
}

// ---- A72, step 7 (OD-17; LOOP.md, section 11.6): LOOP's ENV, a CV output, and END>, a trigger output: the original's CV
// OUTPUT (an envelope of its playback, 1 ms attack, 100 ms release, 0 to 8 V) and EOSG (a pulse at each gene's end). On a
// node of their own, as DRIFT's outputs are (C3.7), so they may reach LOOP's own inputs, as the original's reach its SHIFT,
// PLAY and CV inputs. END>: LOOP counts its ends (a voice's gene in the grains; the splice's period in the plain loop, or a
// one-shot's end there); an interval in which the count moved is an event in the next. ENV: LOOP's playback before LEVEL
static void loopOutputs()
{
    std::printf ("MD LOOP's ENV and END> outputs (A72, step 7)\n");
    auto bits = [] (float a, float b) { return std::bit_cast<uint32_t> (a) == std::bit_cast<uint32_t> (b); };
    {
        const auto& env = ports[kLoopEnvOut];
        const auto& end = ports[kLoopEndTrigOut];
        const bool declared = std::string (env.id) == "loop.env_out" && std::string (env.label) == "ENV" && env.module == kModLoop && env.node == kNodeLoopOut
                              && env.direction == PortDirection::Output && env.type == PortType::CV && ! env.bipolar && env.maxConnections == PortSpec::kUnlimited
                              && std::string (end.id) == "loop.end_trig_out" && std::string (end.label) == "END>" && end.module == kModLoop && end.node == kNodeLoopOut
                              && end.direction == PortDirection::Output && end.type == PortType::Trigger && end.maxConnections == PortSpec::kUnlimited
                              && findPort ("loop.env_out") == kLoopEnvOut && findPort ("loop.end_trig_out") == kLoopEndTrigOut;
        Graph g;
        const bool own = g.connect (kLoopEndTrigOut, kLoopNextIn) == ConnectError::None && g.connect (kLoopEndTrigOut, kLoopPlayIn) == ConnectError::None
                         && g.connect (kLoopEndTrigOut, kLoopMarkIn) == ConnectError::None && g.connect (kLoopEnvOut, kLoopSpeedCvIn, 0.5f) == ConnectError::None
                         && g.connect (kLoopEndTrigOut, kShTriggerIn) == ConnectError::None && g.connect (kLoopEnvOut, kShSignalIn) == ConnectError::None;
        Graph x;
        const bool refused = x.connect (kLoopEndTrigOut, kLoopSpeedCvIn) == ConnectError::TypeMismatch && x.connect (kLoopEnvOut, kLoopNextIn) == ConnectError::TypeMismatch
                             && x.connect (kLoopEnvOut, kLoopAudioIn) == ConnectError::TypeMismatch;
        check (declared && own && refused && loadPatch (savePatch (g, true)) == g && RoutingPlan::fromGraph (g).valid(),
               "MD-40 two outputs declared: loop.env_out (ENV, CV, unipolar) and loop.end_trig_out (END>, trigger), LOOP's, on a node of their own; into LOOP's own NEXT, "
               "PLAY, MARK and SPEED and into the S&H accepted; END> into a CV input, ENV into a trigger or an audio input refused; saved and read back by ID ("
               + std::to_string (kNumPorts) + " ports, " + std::to_string (kFirstInput) + " outputs)");
    }
    {   // the build before this one knows neither ID: what it reads of a patch that names one (here, an ID no build knows)
        Graph g;
        g.connect (kLoopEnvOut, kLoopSpeedCvIn, 0.5f);
        g.connect (kDriftATrigOut, kLoopNextIn);
        const std::string text = savePatch (g, true);
        std::string older = text;
        const size_t at = older.find ("loop.env_out");
        if (at != std::string::npos) older.replace (at, 12, "loop.xyz_out");
        const Graph h = loadPatch (older);
        check (at != std::string::npos && h.size() == 1 && h.contains (kDriftATrigOut, kLoopNextIn),
               "MD-41 a patch naming an output a build does not know: that cable dropped, the others kept (the rollback to the build before step 7)");
    }
    auto ends = [] (const LoopRig& r) { return r.e.looper().ends(); };
    auto fired = [] (const LoopRig& r) { return r.e.trigCount (kLoopEndTrigOut); };
    struct Seen { int events = 0, mismatched = 0; std::vector<long> at; };
    // `steps` intervals: END> in an interval exactly when LOOP's count of ends moved in the one before (from the second on)
    auto watch = [&] (LoopRig& r, int steps)
    {
        Seen s;
        bool before = false;
        for (int k = 0; k < steps; ++k)
        {
            const auto n = ends (r);
            const int t = fired (r);
            r.step();
            const bool f = fired (r) != t;
            if (k > 0) s.mismatched += f != before;
            if (f) { ++s.events; s.at.push_back (r.at - 16); }
            before = ends (r) != n;
        }
        return s;
    };
    auto lengthOf = [] (const LoopRig& r) { const auto* s = r.e.looper().splices().currentSplice(); return s != nullptr ? (long) (s->end - s->start) : 0L; };
    // MD-42: the plain loop (SIZE 0): an event at each wrap of the splice, forward and reverse; none in SPEED's stop band, STOPPED or EMPTY
    {
        LoopRig p;
        p.capture (1.0f);
        const long length = lengthOf (p), period = length - std::min (240L, length / 4);
        auto spaced = [period] (const Seen& w) { int bad = 0; for (size_t i = 1; i < w.at.size(); ++i) bad += std::abs (w.at[i] - w.at[i - 1] - period) > 16; return bad; };
        const Seen fwd = watch (p, 15000);
        p.c.lp[kLoopSpeed] = 0.25f; p.run (0.1f);
        const Seen rev = watch (p, 15000);
        p.c.lp[kLoopSpeed] = 0.5f; p.run (0.2f);
        const Seen band = watch (p, 6000);
        p.c.lp[kLoopSpeed] = 0.75f; p.run (0.5f); p.play(); p.run (0.1f);
        const Seen stopped = watch (p, 6000);
        LoopRig empty;
        const Seen none = watch (empty, 6000);
        check (length > 0 && fwd.events >= 4 && fwd.mismatched == 0 && spaced (fwd) == 0 && rev.events >= 4 && rev.mismatched == 0 && spaced (rev) == 0
               && std::abs (loop::variSpeedM1 (0.25f).ratio + 1.0f) < 1.0e-6f && loop::variSpeedM1 (0.5f).stopped && band.events == 0 && stopped.events == 0
               && p.state() == loop::State::stopped && none.events == 0,
               "MD-42 the plain loop: END> at each wrap of its " + std::to_string (period) + "-sample period, forward (" + std::to_string (fwd.events) + " in 5 s) and reverse ("
               + std::to_string (rev.events) + "), each within an interval of it, each in the interval after LOOP counted the end (" + std::to_string (fwd.mismatched + rev.mismatched)
               + " otherwise); none in SPEED's stop band, STOPPED or EMPTY (" + std::to_string (band.events + stopped.events + none.events) + ")");
    }
    // MD-43: one-shots (PLAY IN from STOPPED, D14 (B)): one event, at the one-shot's end: in the plain loop its period less N3's
    // fade (it stops before it wraps); in the grains (SIZE 0.5, DENSITY 0, one voice) its gene. The grains, playing: as MD-42
    {
        auto oneShot = [&] (LoopRig& r, long& after)
        {
            r.play(); r.run (0.1f);
            const int t0 = fired (r);
            const long from = r.at;
            r.e.slicePush = 1.0f; r.step(); r.e.slicePush = -1.0f;
            long at = -1;
            for (int k = 0; k < 9000 && at < 0; ++k) { const int t = fired (r); r.step(); if (fired (r) != t) at = r.at - 16; }
            r.run (2.0f);
            after = at < 0 ? -1 : at - from;
            return fired (r) - t0;
        };
        LoopRig p;
        p.capture (1.0f);
        const long length = lengthOf (p), period = length - std::min (240L, length / 4);
        long plainAfter = 0;
        const int plainEvents = oneShot (p, plainAfter);
        LoopRig g;
        g.c.lp[kLoopSize] = 0.5f; g.c.lp[kLoopDensity] = 0.0f;
        g.capture (1.0f); g.run (0.5f);
        const float gene = loop::geneSizeSamples (0.5f, (float) lengthOf (g));
        long grainAfter = 0;
        const int grainEvents = oneShot (g, grainAfter);
        g.c.lp[kLoopDensity] = 0.6f; g.play(); g.run (0.2f);
        const Seen playing = watch (g, 9000);
        check (plainEvents == 1 && std::abs (plainAfter - (period - 240)) <= 32 && p.state() == loop::State::stopped
               && grainEvents == 1 && std::abs ((float) grainAfter - gene) <= 32.0f && playing.events >= 9 && playing.mismatched == 0,
               "MD-43 a one-shot: one END>, " + std::to_string (plainAfter) + " samples after PLAY IN in the plain loop (its period less the 5 ms fade, "
               + std::to_string (period - 240) + "), " + std::to_string (grainAfter) + " in the grains (its gene, " + decimals (gene, 1) + "); the grains playing (DENSITY 0.6): "
               + std::to_string (playing.events) + " in 3 s, each in the interval after LOOP counted the end");
    }
    // MD-44: ENV follows LOOP's playback before LEVEL; its release is 100 ms (e^-1 over 4800 samples), its attack fast
    {
        LoopRig a, b;
        b.c.lp[kLoopLevel] = 0.25f;
        a.capture (1.0f); b.capture (1.0f);
        int differ = 0;
        bool quieter = true;
        float lo = 1.0f, hi = 0.0f;
        for (int k = 0; k < 6000; ++k)
        {
            a.step(); b.step();
            const float ea = a.e.output (kLoopEnvOut, 0);
            differ += ! bits (ea, b.e.output (kLoopEnvOut, 0));
            if (k >= 3000)
            {
                lo = std::min (lo, ea); hi = std::max (hi, ea);
                quieter = quieter && std::abs (b.e.output (kLoopAudioOut, 0)) <= 0.3f * std::abs (a.e.output (kLoopAudioOut, 0)) + 1.0e-9f;
            }
        }
        a.play(); a.run (0.1f);
        const float e0 = a.e.output (kLoopEnvOut, 0);
        a.run (0.1f);
        const float e1 = a.e.output (kLoopEnvOut, 0), ratio = e0 > 0.0f ? e1 / e0 : 0.0f;
        a.e.panic();
        bool zero = true;
        for (int k = 0; k < 300; ++k) { a.step(); zero = zero && a.e.output (kLoopEnvOut, 0) == 0.0f; }
        a.play();
        std::vector<float> rose;      // every 2 ms
        std::string rising;
        for (int k = 1; k <= 60; ++k) { a.step(); if (k % 6 == 0) { rose.push_back (a.e.output (kLoopEnvOut, 0)); rising += " " + decimals (rose.back(), 3); } }
        a.run (0.5f);
        float steady = 0.0f;
        for (int k = 0; k < 600; ++k) { a.step(); steady = std::max (steady, a.e.output (kLoopEnvOut, 0)); }
        check (differ == 0 && quieter && hi >= 0.2f && hi <= 0.2501f && lo > 0.0f && ratio > 0.366f && ratio < 0.3698f && zero && rose.size() == 10 && rose[2] >= 0.6f * steady && rose[9] >= 0.95f * steady && steady > 0.2f,
               "MD-44 ENV, LOOP's playback before LEVEL: the same bit for bit at LEVEL 1 and 0.25 over 2 s (" + std::to_string (differ) + " differ), OUT a quarter; playing a 0.25 sine, "
               + decimals (lo, 3) + " .. " + decimals (hi, 4) + "; STOPPED, it falls to " + decimals (ratio, 4) + " of itself in 100 ms (e^-1, the original's release); PANIC: 0 at once, "
               "and 0 while STOPPED; after PLAY, every 2 ms:" + rising + ", of a steady " + decimals (steady, 3) + " (at 6 ms 0.6 of it at least, at 20 ms 0.95)");
    }
    // MD-45: PANIC drops an end LOOP counted in the interval before it: no END> after PANIC until PLAY restarts LOOP; then again
    {
        LoopRig p;
        p.capture (1.0f);
        bool caught = false;
        for (int k = 0; k < 9000 && ! caught; ++k) { const auto n = ends (p); p.step(); caught = ends (p) != n; }
        const int t0 = fired (p);
        p.e.panic();
        const Seen held = watch (p, 6000);
        p.play();
        p.run (1.5f);
        check (caught && held.events == 0 && fired (p) - t0 >= 1,
               "MD-45 an end counted in the interval before PANIC: no END> after it (" + std::to_string (held.events) + " in 2 s), LOOP STOPPED; after the user's PLAY, END> again");
    }
    // MD-46: the self-patches. END> into NEXT IN, three splices: each END> moves to the next splice, one each. END> into PLAY IN
    // and ENV into SPEED (depth 0.5, COUPLE 1): 10 s finite, ENV inside 0 .. 1. No allocation with both, and PANIC every 3000 blocks
    {
        LoopRig r;      // a MARK in the plain loop restarts the splice it shortens (N3): the second, 0.15 s on, inside it
        r.capture (1.0f); r.run (0.25f); ++r.c.la[kLoopMark]; r.run (0.15f); ++r.c.la[kLoopMark]; r.run (0.05f);
        const bool three = r.e.looper().splices().count() == 3;
        {   // then the cable (marking with END> into NEXT IN moves the splices under the marks)
            Graph g;
            g.connect (kLocalAudioOut, kLoopAudioIn); g.connect (kLoopAudioOut, kMasterAudioIn); g.connect (kLoopEndTrigOut, kLoopNextIn);
            PatchState ps;
            ps.graph = g;
            apply (ps, r.c);
            r.run (0.01f);
        }
        int moves = 0, wrong = 0, was = r.e.looper().splices().current();
        const int e0 = fired (r);
        for (int k = 0; k < 15000; ++k)
        {
            r.step();
            const int now = r.e.looper().splices().current();
            if (now != was) { ++moves; wrong += now != (was + 1) % 3; was = now; }
        }
        const int events = fired (r) - e0;
        Graph h;
        h.connect (kLoopEndTrigOut, kLoopPlayIn);
        h.connect (kLoopEnvOut, kLoopSpeedCvIn, 0.5f);
        auto w = std::make_unique<LoopRig> (h);
        w->c.p[kCouple] = 1.0f;
        w->capture (1.0f);
        bool finite = true;
        float envMax = 0.0f;
        const int f0 = fired (*w);
        for (int k = 0; k < 30000; ++k)
        {
            w->step();
            for (int i = 0; i < 16; ++i) finite = finite && std::isfinite (w->l[i]) && std::isfinite (w->r[i]);
            const float e = w->e.output (kLoopEnvOut, 0);
            finite = finite && e >= 0.0f && e <= 1.0f;
            envMax = std::max (envMax, e);
        }
        const int played = fired (*w) - f0;
        int during = -1;
        std::thread t ([&] {
            watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
            for (int b = 0; b < 20000; ++b)
            {
                if (b % 3000 == 2999) { w->e.panic(); ++w->c.la[kLoopPlay]; }
                w->step();
            }
            malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (three && moves >= 9 && wrong == 0 && std::abs (moves - events) <= 1 && finite && played >= 2 && envMax > 0.0f && during == 0,
               "MD-46 END> into LOOP's own NEXT IN, " + std::to_string (r.e.looper().splices().count()) + " splices: " + std::to_string (moves) + " moves in 5 s, each to the next, one per END> (" + std::to_string (events)
               + "); END> into PLAY IN and ENV into SPEED: 10 s finite, ENV inside 0 .. 1 (at most " + decimals (envMax, 3) + "), " + std::to_string (played)
               + " ends; no allocation in process() or panic() (" + std::to_string (during) + ")");
    }
    // MD-47 (step 8): none while CAPTURING with N2, which silences the playback and so ends nothing (the ports' table says so)
    {
        LoopRig r;
        r.capture (1.0f);
        const bool played = r.until (kLoopEndTrigOut);
        ++r.c.la[kLoopCapture];      // a new capture, over the loop: N2 silences LOOP until it stops
        const int events = r.e.trigCount (kLoopEndTrigOut);
        const uint32_t ends = r.e.looper().ends();
        r.run (1.5f);
        const bool capturing = r.e.looper().state() == loop::State::capturing;
        const int during = r.e.trigCount (kLoopEndTrigOut) - events;
        const uint32_t counted = r.e.looper().ends() - ends;
        ++r.c.la[kLoopCapture];
        const bool again = r.until (kLoopEndTrigOut);
        check (played && capturing && during == 0 && counted == 0 && again,
               "MD-47 no END> while CAPTURING (N2): 1.5 s of a new capture over a playing loop, " + std::to_string (during) + " events and "
               + std::to_string (counted) + " ends counted; END> again once it plays");
    }
}

// ---- A72, step 8: the combined coverage regression (MD-48 to MD-52). Every module sounding at once: "WILDBAND" with
// KORUPT on, ROOM's three on, DISSOLVE half and half, LOOP captured and playing in its grains, the mixer's four channels
// fed and a broadcast heard. What is heard: every sample of the master's two sides and every output port's value at the
// end of each block, one digest. The laws are each step's (MD-01 to MD-46); this checks that each input still acts, all
// together, and that nothing of them stays behind when they are unplugged
// ---- A74: LOOP's ENV investigated (the owner, on p2-modulation-2: "I'm not sure ENV works"). Against the original's
// follower, written out here from vcv-tapestry 48517c8 (tapestry-dsp.h: the larger of |L| and |R|, 1 ms up and 100 ms down,
// 8 V at 1), in double precision, at every control interval of every scenario
struct OriginalEnv
{
    double env = 0.0, up = 1.0 - std::exp (-1.0 / (48000.0 * 0.001)), down = 1.0 - std::exp (-1.0 / (48000.0 * 0.1));
    void operator() (double l, double r) noexcept { const double p = std::max (std::abs (l), std::abs (r)); env += (p > env ? up : down) * (p - env); }
};
static void envelope()
{
    std::printf ("MD: LOOP's ENV, measured (A74)\n");
    // Bursts of a 440 Hz sine, half a second on and half off: the envelope is known
    const auto bursts = [] (float peak) { return [peak] (long n) { return n % 48000 < 24000 ? peak * std::sin (2.0f * 3.14159265f * 440.0f * (float) (n % 48000) / 48000.0f) : 0.0f; }; };
    struct Seen { float lo = 1.0f, hi = 0.0f; double mean = 0.0, worst = 0.0; };
    // A rig whose ENV is followed against the original's from its first sample; LEVEL stays 1, so OUT is the playback
    struct Followed
    {
        LoopRig r;
        OriginalEnv o;
        explicit Followed (Graph g = Graph {}) : r (g) { r.e.eachSample = [this] (const Engine& e) { o (e.output (kLoopAudioOut, 0), e.output (kLoopAudioOut, 1)); }; }
        Seen run (int steps)
        {
            Seen s;
            for (int k = 0; k < steps; ++k)
            {
                const double want = std::min (o.env, 1.0);      // as at the block's start: ENV is the sample before's
                r.step();
                const float e = r.e.output (kLoopEnvOut, 0);
                s.lo = std::min (s.lo, e); s.hi = std::max (s.hi, e); s.mean += e / (double) steps; s.worst = std::max (s.worst, std::abs (e - want));
            }
            return s;
        }
        void press (int action, float seconds) { ++r.c.la[(size_t) action]; run ((int) (seconds * 3000.0f)); }
    };
    const auto text = [] (const Seen& s) { return decimals (s.lo, 4) + " .. " + decimals (s.hi, 4) + ", mean " + decimals (s.mean, 4); };
    // MD-53: every mode and source level, against the original's follower
    {
        double worst = 0.0;
        std::string said;
        struct Mode { const char* name; float size, density, speed; };
        for (const Mode m : { Mode { "plain", 0.0f, 0.3f, 0.75f }, Mode { "grains at DENSITY 0.3", 0.5f, 0.3f, 0.75f }, Mode { "grains at DENSITY 0.8", 0.5f, 0.8f, 0.75f }, Mode { "reversed", 0.0f, 0.3f, 0.25f } })
            for (const float peak : { 1.0f, 0.5f, 0.25f, 0.1f })
            {
                Followed f;
                f.r.wave = bursts (peak);
                f.r.c.lp[kLoopSize] = m.size; f.r.c.lp[kLoopDensity] = m.density; f.r.c.lp[kLoopSpeed] = m.speed;
                f.press (kLoopCapture, 2.0f); f.press (kLoopCapture, 0.5f);
                const Seen s = f.run (12000);
                worst = std::max (worst, s.worst);
                said += "\n          " + std::string (m.name) + ", bursts peaking at " + decimals (peak, 2) + ": " + text (s);
            }
        check (worst <= 1.0e-5, "MD-53 ENV is the original's follower (1 ms up, 100 ms down, the larger channel), at every interval: apart by " + decimals (worst, 7) + " at most" + said);
    }
    // MD-54: LOOP unheard (OUT uncabled; into a channel at LEVEL 0; into a muted one), ENV is the same, bit for bit
    {
        const auto play = [&] (int how) {
            Graph g;
            g.connect (kLocalAudioOut, kLoopAudioIn);
            if (how == 0) g.connect (kLoopAudioOut, kMasterAudioIn);
            if (how >= 2) { g.connect (kLoopAudioOut, kMixerIn2); g.connect (kMixerMixOut, kMasterAudioIn); }
            LoopRig r;
            r.wave = bursts (0.5f);
            PatchState ps;
            ps.graph = g;
            apply (ps, r.c);
            if (how == 2) r.c.mx[kMixLevel2] = 0.0f;
            if (how == 3) r.c.mx[kMixMute2] = 1.0f;
            r.capture (1.0f);
            std::vector<float> v;
            for (int k = 0; k < 6000; ++k) { r.step(); v.push_back (r.e.output (kLoopEnvOut, 0)); }
            return v;
        };
        const auto heard = play (0);
        int differ = 0;
        for (int how = 1; how < 4; ++how) { const auto v = play (how); for (size_t k = 0; k < v.size(); ++k) differ += v[k] != heard[k]; }
        const float hi = *std::max_element (heard.begin(), heard.end());
        check (differ == 0 && hi > 0.4f, "MD-54 ENV with LOOP unheard (OUT uncabled, its channel at LEVEL 0, muted): the same bit for bit (" + std::to_string (differ) + " differ), to " + decimals (hi, 4));
    }
    // MD-55: the states. The first CAPTURE plays nothing (the original monitors its input there below S.O.S. full clockwise;
    // WILDBAND's LOOP has no monitor); OVERDUB plays on, the layers then louder. STOPPED and PANIC: MD-44
    {
        Followed f;
        f.r.wave = bursts (0.5f);
        ++f.r.c.la[kLoopCapture];
        const Seen first = f.run (3000);
        f.press (kLoopCapture, 1.0f);
        f.r.c.loopOverdub = 1;
        ++f.r.c.la[kLoopCapture];
        const Seen over = f.run (6000);
        const bool layering = f.r.state() == loop::State::overdubbing;
        f.press (kLoopCapture, 0.1f);
        const Seen after = f.run (6000);
        check (first.hi == 0.0f && layering && over.hi > 0.4f && after.hi > over.hi && std::max (over.worst, after.worst) <= 1.0e-5,
               "MD-55 ENV during the first CAPTURE " + decimals (first.hi, 4) + "; OVERDUB " + text (over) + "; the layers after it " + text (after) + " (the original's follower throughout)");
    }
    // MD-56: LOOP patched into itself, ENV at depth 1 and COUPLE 1: each target moves, and ENV stays the original's
    {
        bool each = true;
        std::string said;
        for (const int in : { kLoopSpeedCvIn, kLoopSizeCvIn, kLoopDensityCvIn, kLoopScanCvIn })
        {
            Graph g;
            g.connect (kLoopEnvOut, in, 1.0f);
            Followed f (g);
            f.r.wave = bursts (0.5f);
            f.r.c.p[kCouple] = 1.0f;
            if (in == kLoopDensityCvIn || in == kLoopScanCvIn) f.r.c.lp[kLoopSize] = 0.5f;
            f.press (kLoopCapture, 1.0f); f.press (kLoopCapture, 0.5f);
            float lo = 1.0f, hi = 0.0f;
            Seen s;
            for (int k = 0; k < 6000; ++k)
            {
                const Seen one = f.run (1);
                const float t = f.r.e.loopTargets()[in - kLoopLevelCvIn];
                s.lo = std::min (s.lo, one.lo); s.hi = std::max (s.hi, one.hi); s.worst = std::max (s.worst, one.worst); lo = std::min (lo, t); hi = std::max (hi, t);
            }
            each = each && s.worst <= 1.0e-5 && hi - lo >= 0.05f;
            said += std::string (said.empty() ? "" : "; ") + ports[in].id + " " + decimals (lo, 3) + " .. " + decimals (hi, 3) + " (ENV " + decimals (s.lo, 3) + " .. " + decimals (s.hi, 3) + ")";
        }
        check (each, "MD-56 ENV into LOOP's own: " + said);
    }
    // MD-57: the CV's law, into MIXER LEVEL 1: the knob plus COUPLE x DEPTH x ENV, smoothed as every CV input is, at every interval
    {
        int wrong = 0;
        for (const float depth : { 1.0f, 0.5f, -1.0f })
            for (const float couple : { 0.0f, 0.8f, 1.0f })
            {
                Graph g;
                g.connect (kLoopEnvOut, kMixerLevel1CvIn, depth);
                LoopRig r (g);
                r.wave = bursts (0.5f);
                r.c.p[kCouple] = couple; r.c.mx[kMixLevel1] = 0.5f;
                r.capture (1.0f); r.run (0.5f);
                double cv = r.e.modOf (kMixerLevel1CvIn);
                const double a = 1.0 - std::exp (-16.0 / (48000.0 * 0.02));      // each CV input's 20 ms, at the control rate
                for (int k = 0; k < 3000; ++k)
                {
                    r.step();
                    cv += a * (depth * r.e.output (kLoopEnvOut, 0) - cv);
                    wrong += std::abs (r.e.mainTargets()[7] - (0.5 + couple * cv)) > 1.0e-5;
                }
            }
        check (wrong == 0, "MD-57 ENV into MIXER LEVEL 1: the knob + COUPLE x (DEPTH x ENV, smoothed over 20 ms) at DEPTH 1, 0.5 and -1 and COUPLE 0, 0.8 and 1 (" + std::to_string (wrong) + " intervals wrong)");
    }
    // MD-58: ENV gating VOICE, in NEW's patch, as the guide gives it by hand: LOOP holds a second of KORUPT's MIXED and a
    // second of silence, muted; VOICE's channel at LEVEL 0, ENV into it. 100 ms windows: 30 dB apart at least, the loudest
    // within 12 dB of VOICE's own; LOOP STOPPED, silence (set before measuring)
    {
        const auto loudest = [] (const std::vector<float>& m) {
            double hi = -300.0, lo = 300.0;
            for (size_t i = 0; i + 4800 <= m.size(); i += 480)
            {
                double x = 0.0;
                for (size_t k = i; k < i + 4800; ++k) x += (double) m[k] * m[k];
                const double d = 10.0 * std::log10 (std::max (x / 4800.0, 1.0e-20));
                hi = std::max (hi, d); lo = std::min (lo, d);
            }
            return std::make_pair (lo, hi);
        };
        const auto play = [&] (bool gated, bool stop) {
            LoopRig r;
            TestSource local;
            local.prepare (48000.0);
            r.wave = [&] (long) { return local.next(); };
            PatchState ps = newPatch();
            ps.graph.connect (kLocalAudioOut, kKoruptAudioIn); ps.graph.connect (kKoruptMixedOut, kLoopAudioIn); ps.graph.connect (kLoopAudioOut, kMixerIn2);
            r.c.korupt = 1; r.c.mx[kMixMute2] = 1.0f; r.c.p[kCouple] = 0.8f;      // as the guide sets it
            if (gated) { r.c.mx[kMixLevel1] = 0.0f; ps.graph.connect (kLoopEnvOut, kMixerLevel1CvIn, 1.0f); }
            apply (ps, r.c);
            r.run (1.0f);
            const float level = r.c.kp[kKoruptLevel];
            ++r.c.la[kLoopCapture]; r.run (1.0f); r.c.kp[kKoruptLevel] = 0.0f; r.run (1.0f); ++r.c.la[kLoopCapture]; r.c.kp[kKoruptLevel] = level;      // the silence by KORUPT's LEVEL knob: nothing in the app turns LOCAL off
            r.run (2.0f);
            if (stop) { r.play(); r.run (1.0f); }
            std::vector<float> m;
            for (int k = 0; k < 12000; ++k) { r.step(); m.insert (m.end(), r.l, r.l + 16); }
            return loudest (m);
        };
        const auto [lo, hi] = play (true, false);
        const double normal = play (false, false).second, stopped = play (true, true).second;
        // A report, not a criterion: p2-modulation-2's guide, item 6: LOCAL's loop, ENV into VOICE TONE at +100 %, COUPLE 0.8
        std::vector<float> said[2];
        float envLo = 1.0f, envHi = 0.0f, cvHi = 0.0f;
        for (int with = 0; with < 2; ++with)
        {
            LoopRig r;
            TestSource local;
            local.prepare (48000.0);
            r.wave = [&] (long) { return local.next(); };
            PatchState ps = newPatch();
            ps.graph.connect (kLocalAudioOut, kLoopAudioIn); ps.graph.connect (kLoopAudioOut, kMixerIn2);
            if (with == 1) ps.graph.connect (kLoopEnvOut, kResDampIn, 1.0f);
            r.c.p[kCouple] = 0.8f;
            apply (ps, r.c);
            r.run (1.0f); r.capture (2.0f);
            for (int k = 0; k < 12000; ++k)
            {
                r.step();
                said[with].insert (said[with].end(), r.l, r.l + 16);
                const float e = r.e.output (kLoopEnvOut, 0);
                envLo = std::min (envLo, e); envHi = std::max (envHi, e);
                if (with == 1) cvHi = std::max (cvHi, r.e.modOf (kResDampIn));
            }
        }
        double all = 0.0, apart = 0.0;
        for (size_t i = 0; i < said[0].size(); ++i) { const double d = said[1][i] - said[0][i]; all += (double) said[0][i] * said[0][i]; apart += d * d; }
        std::printf ("  (the guide's item 6, ENV into VOICE TONE: ENV %.4f .. %.4f, TONE up by %.3f at most, the output changed %.1f dB below itself)\n",
                     envLo, envHi, 0.5 * 0.8 * cvHi, 10.0 * std::log10 (all / apart));
        check (hi - lo >= 30.0 && hi >= normal - 12.0 && stopped < -100.0,
               "MD-58 ENV gating VOICE by MIXER LEVEL 1, COUPLE 0.8: " + decimals (lo, 1) + " .. " + decimals (hi, 1) + " dB; VOICE itself to " + decimals (normal, 1) + " dB; LOOP STOPPED, " + decimals (stopped, 1) + " dB");
    }
}

static void coverage()
{
    std::printf ("MD-48 to MD-52 A72's combined modulation coverage (step 8)\n");
    // MD-48: TUNE's two paths agree with no signal: the engine's detune from dial().within, as TUNE's input computes it at
    // 0, is dial().offCentre, which it uses unplugged, bit for bit. So a cable that carries nothing does not move TUNE
    {
        int wrong = 0, tried = 0;
        for (const int stations : { 1, 2, 7, 8, 64 })
            for (int k = 0; k <= 4096; ++k, ++tried)
            {
                const Dial d = dial ((float) k / 4096.0f, stations);
                const float cabled = clamp01 ((std::abs (std::clamp (d.within + 0.0f, 0.0f, 1.0f) - 0.5f) * 2.0f - 0.4f) / 0.6f);
                uint32_t a, b;
                std::memcpy (&a, &cabled, 4); std::memcpy (&b, &d.offCentre, 4);
                wrong += a != b;
            }
        check (wrong == 0, "MD-48 TUNE's detune through its input at 0 equals the dial's own, bit for bit: " + std::to_string (tried)
                           + " positions at 1, 2, 7, 8 and 64 stations, " + std::to_string (wrong) + " differ");
    }
    constexpr double fs = 48000.0;
    constexpr int m = 32;
    constexpr int captured = (int) (1.0 * fs / m), shortRun = (int) (2.5 * fs / m);
    std::vector<float> radio ((size_t) (12.0 * fs));
    { TestSource b; b.prepare (fs * 0.73); for (auto& x : radio) x = 1.6f * b.next(); }
    // the knobs away from their ends, so +0.3 moves each (the master's LEVEL, which only attenuates, -0.3); TUNE as the
    // instrument sets it, near its slot's edge
    auto knobs = [] (Controls& c)
    {
        for (int i = 0; i < kNumParams; ++i) c.p[i] = 0.4f;
        c.p[kCouple] = 1.0f; c.p[kLevel] = 0.7f;
        c.p[kTune] = 2.85f / 8.0f;
        const Dial d = dial (c.p[kTune], 8);
        c.detune = d.offCentre; c.tuneWithin = d.within;
        c.model = 0; c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo;
        c.strikeResponse = Controls::kPlayedStrikeResponse; c.korupt = 1;
        for (auto& v : c.sp) v = 0.4f;
        for (auto& v : c.kp) v = 0.4f;
        c.lp = { 0.6f, 0.6f, 0.5f, 0.4f, 0.3f };      // LEVEL; SPEED forward; SIZE in the grains; DENSITY; SCAN
        for (int i = 0; i < 4; ++i) { c.mx[(size_t) i] = 0.6f; c.mx[(size_t) (4 + i)] = 0.4f; c.mx[(size_t) (8 + i)] = 0.0f; }
        for (auto& v : c.dp) v = 0.4f;
    };
    // WILDBAND's seven CV cables (RADIO's and ROOM's outputs into the resonator's six) are taken out, so that each
    // input's cable is its only one: a second takes D2's sum, by design not the single cable's bits
    auto patch = []
    {
        PatchState s = legacyInstrument (Controls::kPlayedDissolve, 1);
        for (int i = s.graph.size() - 1; i >= 0; --i)
            if (ports[s.graph[i].from].type == PortType::CV) s.graph.disconnect (s.graph[i].from, s.graph[i].to);
        s.spaceOn = { 1, 1, 1 };
        s.wetA = 0.4f; s.wetB = 0.5f; s.voiceLevel = 1.5f;
        s.graph.connect (kRingsAudioOut, kVoiceWetEngineIn);
        s.graph.connect (kLoopAudioOut, kMixerIn2);
        s.graph.connect (kKoruptMixedOut, kMixerIn3);
        s.graph.connect (kVoiceWetAudioOut, kMixerIn4);
        return s;
    };
    struct Rig
    {
        std::unique_ptr<Engine> e = std::make_unique<Engine>();
        Controls c;
        std::vector<float> l = std::vector<float> (m), r = std::vector<float> (m);
        uint64_t h = 0xcbf29ce484222325ull;
        int b = 0, refused = 0;
        void block (const float* radio)
        {
            if (b == 1 || b == captured) ++c.la[kLoopCapture];      // the first block takes the counts as they stand (LP-04)
            e->process (radio, radio, radio, l.data(), r.data(), m, c);
            h = fnv (fnv (h, l.data(), m), r.data(), m);
            float outs[2 * kFirstInput];
            for (int o = 0; o < kFirstInput; ++o) { outs[2 * o] = e->output (o, 0); outs[2 * o + 1] = e->output (o, 1); }
            h = fnv (h, outs, 2 * kFirstInput);
            ++b;
        }
    };
    auto make = [&] (const std::vector<std::tuple<int, int, float>>& cables, float gap = 0.0f)
    {
        auto x = std::make_unique<Rig>();
        x->e->prepare (fs);
        knobs (x->c);
        x->c.room.level = 0.3f;
        x->c.gap = gap;
        PatchState s = patch();
        for (const auto& [from, to, depth] : cables) x->refused += s.graph.connect (from, to, depth) != ConnectError::None;
        apply (s, x->c);
        return x;
    };
    int refused = 0;
    auto heard = [&] (const std::vector<std::tuple<int, int, float>>& cables, float gap)
    {
        auto x = make (cables, gap);
        while (x->b < shortRun) x->block (radio.data() + (size_t) x->b * m);
        refused += x->refused;
        return x->h;
    };
    // MD-49: each input changes the digest (the master's every sample and every output port's value at each block's end),
    // against the same patch without it; a cable at depth 0 changes nothing. A changed digest is not an audible change
    // established control by control (the owner's review, A73). Three
    // act only with what they act on, in both: COUPLE scales cables (one, DRIFT C into CUTOFF); DRIFT's MIX blends its
    // IN (RADIO's LEVEL in it), as the original's; STATIC is the receiver's static, heard while it fetches (the gap)
    {
        const int signals[] = { kShSignalIn, kDriftAIn, kDriftBIn };      // they carry a signal, not a control's value
        const uint64_t plain = heard ({}, 0.0f);
        int controls = 0, moved = 0, zeroMoved = 0, signalCount = 0;
        std::string still, zero;
        for (int in = kFirstInput; in < kNumPorts; ++in)
        {
            if (ports[in].direction != PortDirection::Input || ports[in].type != PortType::CV) continue;
            if (std::find (std::begin (signals), std::end (signals), in) != std::end (signals)) { ++signalCount; continue; }
            ++controls;
            std::vector<std::tuple<int, int, float>> with;
            if (in == kResCoupleCvIn) with.emplace_back (kDriftCOut, kSpaceCutoffIn, 0.2f);
            if (in == kDriftAMixIn) with.emplace_back (kRadioLevelOut, kDriftAIn, 1.0f);
            if (in == kDriftBMixIn) with.emplace_back (kRadioLevelOut, kDriftBIn, 1.0f);
            const float gap = in == kRadioStaticCvIn ? 1.0f : 0.0f;
            const uint64_t without = with.empty() && gap == 0.0f ? plain : heard (with, gap);
            // +0.3; -0.3 into the two at 1 (COUPLE's knob) or that only attenuate (the master's LEVEL)
            const float depth = in == kMasterLevelCvIn || in == kResCoupleCvIn ? -1.0f : 1.0f;
            auto plus = with, none = with;
            plus.emplace_back (kRoomLevelOut, in, depth);
            none.emplace_back (kRoomLevelOut, in, 0.0f);
            if (heard (plus, gap) != without) ++moved; else still += std::string (" ") + ports[in].id;
            if (heard (none, gap) != without) { ++zeroMoved; zero += std::string (" ") + ports[in].id; }
        }
        check (controls == 51 && signalCount == 3 && moved == controls && zeroMoved == 0 && refused == 0,
               "MD-49 every CV input that moves a control (" + std::to_string (controls) + " of the registry's CV inputs; the other "
               + std::to_string (signalCount) + " carry a signal) changes the digest of the master's samples and every output port's value, cabled alone at +0.3 (-0.3 into COUPLE and the master's LEVEL), COUPLE 1: "
               + std::to_string (moved) + " moved" + (still.empty() ? "" : "; not:" + still) + "; at depth 0, " + std::to_string (zeroMoved)
               + " moved" + (zero.empty() ? "" : ":" + zero) + "; " + std::to_string (refused) + " cables refused");
    }
    // MD-50 to MD-52: everything at once. Every CV and trigger input cabled, in turn from DRIFT, the S&H, ENV, the
    // environment, the HITS, DRIFT's and END>'s events (a source a cable cannot take, within one module, gives way to the
    // next); LOOP's PLAY and STRIKE both from DRIFT's A>, which goes on firing after PANIC, so that their holds are tested;
    // COUPLE 1. 6 s, PANIC, 3 s; then every cable unplugged
    {
        const int cv[] = { kDriftAOut, kDriftBOut, kDriftCOut, kShHoldOut, kLoopEnvOut, kRoomLevelOut, kRadioLevelOut, kKoruptLockOut };
        const int trig[] = { kRadioHitsTrigOut, kRoomHitsTrigOut, kShTrigOut, kDriftATrigOut, kDriftBTrigOut, kLoopEndTrigOut };
        std::vector<std::tuple<int, int, float>> all;
        int inputs = 0, nextCv = 0, nextTrig = 0;
        Graph g = patch().graph;
        for (int in = kFirstInput; in < kNumPorts; ++in)
        {
            const bool isCv = cableOf (ports[in].type) == PortType::CV, isTrig = ports[in].type == PortType::Trigger;      // the MUTE gates among the CV (A74)
            if (! isCv && ! isTrig) continue;
            ++inputs;
            if (in == kLoopPlayIn || in == kResStrikeIn)
            {
                if (g.connect (kDriftATrigOut, in) == ConnectError::None) all.emplace_back (kDriftATrigOut, in, 1.0f);
                continue;
            }
            for (int j = 0; j < 8; ++j)
            {
                const int from = isCv ? cv[nextCv % 8] : trig[nextTrig % 6];
                const float depth = isCv ? (nextCv % 3 == 0 ? -0.8f : 0.8f) : 1.0f;
                (isCv ? nextCv : nextTrig) += 1;
                if (g.connect (from, in, depth) == ConnectError::None) { all.emplace_back (from, in, depth); break; }
            }
        }
        const std::vector<float> none ((size_t) m);
        auto x = make (all);
        int cvUsed = 0, trigUsed = 0;      // each source cabled at least once
        for (const int o : cv) cvUsed += std::any_of (all.begin(), all.end(), [o] (const auto& a) { return std::get<0> (a) == o; });
        for (const int o : trig) trigUsed += std::any_of (all.begin(), all.end(), [o] (const auto& a) { return std::get<0> (a) == o; });
        const bool everyOne = (int) all.size() == inputs && inputs == 54 + 4 + 11 && cvUsed == 8 && trigUsed == 6;
        bool finite = true, ceiling = true, envZero = true;
        float before = 0.0f, after = 0.0f;
        int startsAtPanic = 0, plucksAtPanic = 0, heardAtPanic = 0, strikesAtPanic = 0, during = -1;
        std::thread t ([&] {
            watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
            for (; x->b < (int) (9.0 * fs / m); )
            {
                if (x->b == (int) (6.0 * fs / m))
                {
                    x->e->panic();
                    x->c.strikeHeld = true;      // as the instrument's PANIC sets it (MD-29)
                    startsAtPanic = x->e->loopStarts.load(); plucksAtPanic = x->e->pluckCount();
                    heardAtPanic = x->e->sliceHeard; strikesAtPanic = x->e->trigCount (kDriftATrigOut);
                    envZero = x->e->output (kLoopEnvOut, 0) == 0.0f;
                }
                const bool panicked = x->b >= (int) (6.0 * fs / m);
                x->block (panicked ? none.data() : radio.data() + (size_t) x->b * m);      // the shell's sources stop with PANIC (MD-23)
                ceiling = ceiling && x->e->mainTargets()[15] <= x->c.p[kLevel];
                for (int i = 0; i < m; ++i)
                {
                    finite = finite && std::isfinite (x->l[(size_t) i]) && std::isfinite (x->r[(size_t) i]);
                    (panicked ? after : before) = std::max (panicked ? after : before, std::max (std::abs (x->l[(size_t) i]), std::abs (x->r[(size_t) i])));
                }
                if (panicked) envZero = envZero && x->e->output (kLoopEnvOut, 0) == 0.0f;
            }
            malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (everyOne && finite && ceiling && before > 1.0e-3f && during == 0,
               "MD-50 every CV, gate and trigger input cabled at once (" + std::to_string (all.size()) + " of " + std::to_string (inputs)
               + "; from " + std::to_string (cvUsed) + " of 8 CV and " + std::to_string (trigUsed) + " of 6 trigger sources), COUPLE 1, 6 s: finite, heard (peak " + decimals (before, 3) + "), the master's LEVEL never above its knob; no allocation in process() or panic() ("
               + std::to_string (during) + ")");
        const int heard = x->e->sliceHeard - heardAtPanic, strikes = x->e->trigCount (kDriftATrigOut) - strikesAtPanic;
        check (after == 0.0f && envZero && heard > 0 && strikes > 0 && x->e->loopStarts.load() == startsAtPanic && x->e->pluckCount() == plucksAtPanic,
               "MD-51 PANIC with all of them cabled: 3 s of exact silence (peak " + decimals (after, 6) + "), ENV at 0; " + std::to_string (heard)
               + " events past PLAY's interval and " + std::to_string (strikes) + " A> events into it and STRIKE after it, and LOOP was not restarted (" + std::to_string (x->e->loopStarts.load() - startsAtPanic)
               + ") nor the resonator plucked (" + std::to_string (x->e->pluckCount() - plucksAtPanic) + ")");
        // MD-52: 3 s with every cable, then every cable unplugged: each target the engine exposes is its knob again, bit for
        // bit, once its input has glided out (20 ms, A66's; 0.5 s is 25 of them, past half a step of any knob)
        x = make (all);
        while (x->b < (int) (3.0 * fs / m)) x->block (radio.data() + (size_t) x->b * m);
        apply (patch(), x->c);
        for (int i = 0; i < (int) (0.5 * fs / m); ++i) x->block (radio.data() + (size_t) x->b * m);
        const auto& c = x->c;
        const auto main = x->e->mainTargets();
        const std::array<float, 16> knob { c.detune, c.p[kStatic], c.p[kMix], c.p[kCouple], c.wetA, c.wetB, c.voiceLevel, c.mx[0], c.mx[1], c.mx[2], c.mx[3],
                                           c.mx[4], c.mx[5], c.mx[6], c.mx[7], c.p[kLevel] };
        int same = 0;
        std::string off;
        auto compare = [&] (const char* what, int i, float got, float want)
        { if (std::memcmp (&got, &want, 4) == 0) ++same; else off += std::string (" ") + what + std::to_string (i) + "=" + decimals (got, 4) + "/" + decimals (want, 4); };
        for (int i = 0; i < 16; ++i) compare ("main", i, main[(size_t) i], knob[(size_t) i]);
        for (int i = 0; i < kNumKoruptParams; ++i) compare ("korupt", i, x->e->koruptTargets()[i], c.kp[(size_t) i]);
        for (int i = 0; i < kNumLoopParams; ++i) compare ("loop", i, x->e->loopTargets()[i], c.lp[(size_t) i]);
        if (x->e->koruptPrograms()[0] == c.kc[kKoruptOscProgram] && x->e->koruptPrograms()[1] == c.kc[kKoruptSubProgram]) ++same; else off += " programs";
        check (same == 27, "MD-52 every cable unplugged after 3 s: 0.5 s later, each exposed target its knob again, bit for bit (the sixteen of step 5, KORUPT's five and its programs, LOOP's five): "
                           + std::to_string (same) + " of 27" + (off.empty() ? "" : "; off:" + off)
                           + ". Not exhaustive: the 23 other control inputs' targets (the resonator's six, ROOM's nine, DRIFT A's and B's eight) are not exposed to it (A73)");
    }
}

int main (int argc, char** argv)
{
    if (argc > 4 && std::string (argv[1]) == "--rt0110-exp") return rt0110Experiment (argv[2], argv[3], argv[4], argc > 5 ? std::atoi (argv[5]) : (int) kMoves);      // A57: rt01-10's experiments (section 16.10)
    if (argc > 2 && std::string (argv[1]) == "--rt0110-probe") return rt0110Probe (argv[2], argc > 3 ? std::atoi (argv[3]) : (int) kMoves);      // A57: rt01-10's probes (section 16.10)
    const bool print = argc > 1 && std::string (argv[1]) == "--print-digests";
    if (argc > 1 && std::string (argv[1]) == "--cost") { cost(); return 0; }
    if (argc > 1 && std::string (argv[1]) == "--drift") { sampleAndHold(); drifts(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--strike-clear") { strikeClear(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A72: MD-26 to MD-31 alone
    if (argc > 1 && std::string (argv[1]) == "--reseed") { reseed(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A72: MD-34 to MD-38 alone
    if (argc > 1 && std::string (argv[1]) == "--coverage") { coverage(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A72: MD-48 to MD-52 alone
    if (argc > 1 && std::string (argv[1]) == "--env") { envelope(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A74: MD-53 on alone
    if (argc > 1 && std::string (argv[1]) == "--loop-outputs") { loopOutputs(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A72: MD-40 to MD-46 alone
    if (argc > 1 && std::string (argv[1]) == "--main-cv") { mainCv(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A72: MD-16 to MD-25 alone
    if (argc > 1 && std::string (argv[1]) == "--loop-cv") { loopCv(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A72: MD-08 to MD-15 alone
    if (argc > 1 && std::string (argv[1]) == "--korupt-cv") { koruptCv(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A72: MD-01 to MD-07 alone
    if (argc > 1 && std::string (argv[1]) == "--capacity") { capacity(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A72: RT-45 alone
    if (argc > 1 && std::string (argv[1]) == "--mute-gates") { muteGates(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A74
    if (argc > 1 && std::string (argv[1]) == "--radio-nav") { radioNav(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A74
    if (argc > 1 && std::string (argv[1]) == "--clear-markers") { clearMarkers(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A74
    if (argc > 1 && std::string (argv[1]) == "--loop-triggers") { loopTriggers(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A72: LOOP's NEXT and MARK inputs alone
    if (argc > 1 && std::string (argv[1]) == "--slice") { sliceTrigger(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // A69: LOOP's slice trigger alone      // A68: TG-02 and DQ-08 to DQ-12 alone
    if (argc > 2 && std::string (argv[1]) == "--rd12")      // A57, RD12's census at one limit (a number, or "none"); "renders", "feedback" or "all"
        return rd12Report (std::string (argv[2]) == "none" ? std::numeric_limits<float>::infinity() : std::stof (argv[2]), argc > 3 ? argv[3] : "all");
    if (argc > 1 && std::string (argv[1]) == "--clamps") { clampReport (argc > 2 ? argv[2] : ""); return 0; }      // A56's matrix: RD12's clamp in LI-01's renders (report only; with a folder, 48 kHz's pairs that differ)
    if (argc > 1 && std::string (argv[1]) == "--resume") { resumeReport(); return 0; }      // A56's matrix: RT-24f's swap back, output by output (report only)
    if (argc > 1 && std::string (argv[1]) == "--d4") { d4Report(); return 0; }      // A56: D4, LEVEL's wait measured, with its control (report only)
    if (argc > 2 && std::string (argv[1]) == "--dump-trimmed") return dumpOracle (argv[2], fixtures(), true);      // A56: cause A, A31's trim put back on the test's side
    // A56: rt01-10 at 48 kHz, --kept with kKept's processors heard throughout (muted channels), after the control (the
    // same render without them: when each stops and runs); --moved with each move 1.5 blocks later
    if (argc > 2 && (std::string (argv[1]) == "--kept" || std::string (argv[1]) == "--moved"))
    {
        const bool kept = std::string (argv[1]) == "--kept";
        Buf l, r;
        if (kept)
        {
            const RoutingPlan plain = RoutingPlan::fromGraph (wildbandPatch().graph);
            int used = 0;
            for (int ch = 0; ch < kNumChannels; ++ch) if (plain.source[kMixerIn1 + ch - kFirstInput][0] >= 0) used = ch + 1;
            if (used + ((int) std::size (kKept) + kMaxFanIn - 1) / kMaxFanIn > kNumChannels) { std::printf ("not enough free mixer channels\n"); return 1; }
            logRunning = true;
            std::printf ("rt01-10 at 48 kHz as played (the control): when each processor stops and runs (block ends)\n");
            render (48000.0, kMoves, l, r);
            keepHeard = used;
            std::printf ("the same, kKept's outputs cabled into channels %d to 4, muted:\n", used + 1);
        }
        swapShift = kept ? 0.0 : 1.5 * kBlock / 48000.0;
        render (48000.0, kMoves, l, r);
        if (keptRefused) { std::printf ("a kept cable was refused\n"); return 1; }
        std::vector<float> lr (2 * l.size());
        for (size_t i = 0; i < l.size(); ++i) { lr[2 * i] = l[i]; lr[2 * i + 1] = r[i]; }
        std::ofstream f (std::string (argv[2]) + "/rt01-10-48000.f32", std::ios::binary);
        f.write (reinterpret_cast<const char*> (lr.data()), (std::streamsize) (lr.size() * sizeof (float)));
        if (kept) std::printf ("rt01-10 at 48 kHz, kKept heard throughout: %zu frames, digest %016llx\n", l.size(), (unsigned long long) digest (l, r));
        else std::printf ("rt01-10 at 48 kHz, each move %.0f samples later: %zu frames, digest %016llx\n", 1.5 * kBlock, l.size(), (unsigned long long) digest (l, r));
        return f ? 0 : 1;
    }
    if (argc > 1 && std::string (argv[1]) == "--sensitivity") { sensitivityReport(); return 0; }      // A56's D7 grouping: the swap's state, transition-sensitive? (report only)
    if (argc > 3 && std::string (argv[1]) == "--dump-oracle")      // A57: at RD12's limit on audio cables (a number, or "none"; the probe's build)
        Engine::cableLimit = std::string (argv[3]) == "none" ? std::numeric_limits<float>::infinity() : std::stof (argv[3]);
    if (argc > 2 && std::string (argv[1]) == "--dump-oracle") return dumpOracle (argv[2]);      // A51: RT-01's renders as samples
    if (argc > 2 && std::string (argv[1]) == "--dump-q5") return dumpOracle (argv[2], WILDBAND_FIXTURES "/patches-q5");      // A56: Q5's compensated demo patches
    if (argc > 2 && std::string (argv[1]) == "--digests")      // A54: each .f32 file's digest, as --dump-oracle prints it (stereo interleaved, read only)
    {
        std::vector<std::filesystem::path> files;
        for (const auto& f : std::filesystem::directory_iterator (argv[2])) if (f.path().extension() == ".f32") files.push_back (f.path());
        std::sort (files.begin(), files.end());
        for (const auto& path : files)
        {
            std::ifstream f (path, std::ios::binary);
            std::vector<float> lr (std::filesystem::file_size (path) / sizeof (float));
            f.read (reinterpret_cast<char*> (lr.data()), (std::streamsize) (lr.size() * sizeof (float)));
            Buf l (lr.size() / 2), r (lr.size() / 2);
            for (size_t i = 0; i < l.size(); ++i) { l[i] = lr[2 * i]; r[i] = lr[2 * i + 1]; }
            std::printf ("%s %016llx %zu\n", path.filename().string().c_str(), (unsigned long long) digest (l, r), l.size());
        }
        return 0;
    }
    if (argc > 2 && std::string (argv[1]) == "--gain") { gainReport (argv[2]); return 0; }      // RT-16's report (section 8)
    const bool qualify = argc > 1 && std::string (argv[1]) == "--qualify";      // A38: the held-out sets not yet run, once, at the candidate's revision
    const bool spent = argc > 1 && std::string (argv[1]) == "--spent";      // A34: the held-out sets already run (RT-07's, A30; RT-08's second, A29), as development evidence
    const bool rt07Configs = argc > 1 && std::string (argv[1]) == "--rt07-configs";      // A30's other development configurations and its positive control
    const bool rt08Dev = argc > 1 && std::string (argv[1]) == "--rt08-dev";      // A29: the development signals at other rates and blocks
    std::printf ("P2's routing, docs/p2/ROUTING.md\n");
    if (argc > 1 && std::string (argv[1]) == "--a47-calibrate")      // A57, development: the harness on RT-24f's and RT-18f's own patches and signals
    {                                                                  // (their lines in the default run are the reference); with LOOP playing as the rows, and apart idle as theirs
        const Graph local = withCables (noControl(), { { kLocalAudioOut, kMasterAudioIn } });
        const A47Row rt24f { "calibration, RT-24f's: 1-sample blocks, 48 kHz, the radio 1 kHz at 0.5, LOCAL 440 Hz at 0.25, KORUPT off", 48000.0, 1, 0, 0.0, 0.0, { { 1000.0, 0.5 } }, { { 440.0, 0.25 } }, false };
        const A47Change swap { "H4", "calibration: noControl's MASTER IN swapped for LOCAL (RT-24f's)", migrate ({ .cables = noControl() }), migrate ({ .cables = local }) };
        A47Tally tally;
        const A47Row rt18f { "calibration, RT-18f's: 1-sample blocks, 48 kHz, the radio 1 kHz at 0.5, LOCAL silent", 48000.0, 1, 0, 0.0, 0.0, { { 1000.0, 0.5 } }, {}, false };
        for (const int k : { 0, 1, 2 })      // LOOP idle at their instants (0.4 s, 0.8 s); LOOP idle at the rows' (1.5 s, 2 s); LOOP playing at the rows'
        {
            A47Row a = rt24f, b = rt18f;
            a.loopPlays = b.loopPlays = k == 2;
            if (k == 0) a.at1 = b.at1 = 0.4, a.at2 = b.at2 = 0.8;
            const std::string tag = k == 0 ? "calibration, LOOP idle, at 0.4 s and 0.8 s" : k == 1 ? "calibration, LOOP idle, at 1.5 s and 2 s" : "calibration, LOOP playing, at 1.5 s and 2 s";
            a47PlanChange (a, tag, swap, tally);
            a47Switch (b, tag, { { "RT-18f's (in the voice, noControl)", migrate ({ .cables = noControl() }) } });
        }
        std::printf ("\n%d checks, %d failed (development calibration, not a verdict)\n", checks, failures);
        return 0;
    }
    if (argc > 1 && std::string (argv[1]) == "--a47")      // A47's harness (A57, section 16.10): its development rows; with --qualify, section 14.2's held-out rows, once (section 14.4)
    {
        const bool heldOut = argc > 2 && std::string (argv[2]) == "--qualify";
        const auto tb = heldOut ? a47HeldOut() : a47Development();
        if (tb.rows.empty()) check (false, "A47 " + tb.name + ": no rows entered, so nothing is judged and nothing qualified (section 14.4)");
        else a47 (tb);
        std::printf ("%d checks, %d failed\n", checks, failures);
        return failures == 0 ? 0 : 1;
    }
    if (argc > 1 && std::string (argv[1]) == "--a57-loop") { loopStart(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // LOOP's start (A57) alone
    if (argc > 1 && std::string (argv[1]) == "--a45") { masterIn(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // MASTER IN (A45) alone (development)
    if (argc > 1 && std::string (argv[1]) == "--a48") { stage1(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // Option 2's Stage 1 (A48) alone (development)
    if (argc > 1 && std::string (argv[1]) == "--a51") { stage2(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // Stage 2 (A51) alone (development)
    if (argc > 1 && std::string (argv[1]) == "--a56")      // step 2d's restated lines alone (development): A31, RT-02 and RT-03, RT-08's development set
    {
        koruptTrim();
        portsCarry();
        const Rt08Set dev { "development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks", 48000.0, 64, 0, 0.0, sine (1000.0, 0.5), sine (330.0, 0.4) };
        switching (dev);
        mixing (dev);
        for (const double second : { 0.003, 0.0075 })
        {
            Rt08Set d = dev;
            d.second = second;
            d.name += second < 0.005 ? ", a second change 3 ms in (the first's fade-out)" : ", a second change 7.5 ms in (the first's fade-in)";
            switching (d);
            mixing (d);
        }
        std::printf ("%d checks, %d failed\n", checks, failures);
        return failures == 0 ? 0 : 1;
    }
    if (argc > 1 && std::string (argv[1]) == "--a42") { audition3(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--korupt-levels") { koruptLevels(); return 0; }      // a report (A59): MIXED beside SQUARE, OSC and SUB
    if (argc > 1 && std::string (argv[1]) == "--a59") { voiceMix(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // MIX and REFERENCE as built (A59) alone
    if (argc > 1 && std::string (argv[1]) == "--a58") { rd12Limit(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // RD12 at 12      // the owner's audition of 4c68d34 alone (development)
    oracle (print);
    if (print) return 0;
    graphRules();
    planRules();
    multiSource();
    triggerPorts();
    triggerInput();
    sampleAndHold();
    drifts();
    sliceTrigger();
    loopTriggers();
    clearMarkers();
    muteGates();
    radioNav();      // A74
    capacity();
    koruptCv();
    loopCv();
    mainCv();
    strikeClear();
    reseed();
    loopOutputs();
    envelope();
    coverage();
    strikeHeldByPanic();
    adoption();
    portsCarry();
    rd12Limit();
    running();
    controlOuts();
    micAudio();
    koruptTrim();
    mixer();
    audition3();      // A42 (section 12)
    masterIn();       // A45 (section 13)
    loopStart();      // A57 (section 16.10): LOOP's start, development
    stage1();         // A48 (section 15)
    stage2();         // A51 (section 16)
    voiceMix();       // A59 (section 16.12)
    latency();
    draining();
    panicPatches();
    twoInstances();
    routedAllocation();
    feedback();
    std::printf ("RT-07 as amended (A30): sustained accumulation against the same patch without the feedback path; the free decay; the clamp\n");
    for (const bool korupt : { true, false }) regeneration ({ std::string ("DP-9, the fixture at 1.6, KORUPT ") + (korupt ? "on" : "off"), 0.73, 1.6f, korupt });
    regenerationPanic();
    if (rt07Configs || spent) rt07Development();
    if (spent)
    {
        std::printf ("RT-07, A30's held-out set, run once at 4c68d34 (A34): spent, development evidence only, not a qualification\n");
        for (const double rate : { 0.61, 0.25 })
            for (const float level : kRt07Levels)
                for (const bool korupt : { true, false })
                    regeneration ({ "held out: the fixture at " + decimals (rate, 2) + " fs, " + decimals (level, 2) + ", KORUPT " + (korupt ? "on" : "off"), rate, level, korupt });
    }
    repatching();
    std::printf ("RT-08 as amended (A16, A29): switching, gain, accumulation and protection\n");
    const Rt08Set dev { "development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks", 48000.0, 64, 0, 0.0, sine (1000.0, 0.5), sine (330.0, 0.4) };
    switching (dev);
    accumulation (dev);
    mixing (dev);
    for (const double second : { 0.003, 0.0075 })
    {
        Rt08Set d = dev;
        d.second = second;
        d.name += second < 0.005 ? ", a second change 3 ms in (the first's fade-out)" : ", a second change 7.5 ms in (the first's fade-in)";
        switching (d);
        mixing (d);
    }
    struct Timing { const char* name; size_t block, offset; double second; };
    if (rt08Dev)
    {
        std::printf ("RT-08, the development signals at other rates and blocks (A29)\n");
        const Timing timings[] = { { "37-sample blocks", 37, 0, 0.0 }, { "512-sample blocks, a second change 3 ms in", 512, 0, 0.003 },
                                   { "1024-sample blocks, a second change 7.5 ms in", 1024, 0, 0.0075 } };
        for (const double fs : { 44100.0, 96000.0 })
            for (const auto& tm : timings)
            {
                const Rt08Set d { std::string ("development signals, ") + (fs == 44100.0 ? "44.1" : "96") + " kHz, " + tm.name, fs, tm.block, tm.offset, tm.second, sine (1000.0, 0.5), sine (330.0, 0.4) };
                switching (d);
                mixing (d);
                if (tm.block == 37) accumulation (d);
            }
    }
    if (spent)
    {
        std::printf ("RT-08, A29's second held-out set, run once at 4c68d34 (A34): spent, development evidence only, not a qualification\n");
        const std::pair<const char*, std::function<float (double)>> radios[] = {
            { "199 Hz at 0.7", sine (199.0, 0.7) }, { "3.31 kHz at 0.2", sine (3310.0, 0.2) },
            { "587 Hz and 1.73 kHz at 0.35", [] (double t) { return sine (587.0, 0.35) (t) + sine (1730.0, 0.35) (t); } } };
        const Timing timings[] = { { "1-sample blocks, 11 samples after a control tick", 1, 11, 0.0 }, { "29-sample blocks, 3001 samples after a control tick", 29, 3001, 0.0 },
                                   { "256-sample blocks, a second change 3 ms in", 256, 0, 0.003 }, { "1024-sample blocks, a second change 7.5 ms in", 1024, 0, 0.0075 } };
        const double rates[] = { 44100.0, 48000.0, 96000.0 };
        int k = 0;
        for (const auto& rad : radios)
            for (const auto& tm : timings)
            {
                const double fs = rates[k % 3];
                const Rt08Set s { std::string ("spent (A34): ") + rad.first + ", LOCAL 277 Hz at 0.45, " + (fs == 44100.0 ? "44.1" : fs == 48000.0 ? "48" : "96") + " kHz, " + tm.name,
                                  fs, tm.block, tm.offset, tm.second, rad.second, sine (277.0, 0.45) };
                switching (s);
                mixing (s);
                if (k == 2 || k == 9) accumulation (s);
                ++k;
            }
    }
    if (qualify)
    {      // A38: registered before it runs, its signals, rates and timings in none of the earlier sets, development or held out
        std::printf ("RT-08, held out (A38): run once, at the candidate's revision\n");
        const std::pair<const char*, std::function<float (double)>> radios[] = {
            { "113 Hz at 0.75", sine (113.0, 0.75) }, { "4.73 kHz at 0.15", sine (4730.0, 0.15) },
            { "311 Hz and 2.09 kHz at 0.32", [] (double t) { return sine (311.0, 0.32) (t) + sine (2090.0, 0.32) (t); } } };
        const Timing timings[] = { { "1-sample blocks, 5 samples after a control tick", 1, 5, 0.0 }, { "43-sample blocks, 2003 samples after a control tick", 43, 2003, 0.0 },
                                   { "480-sample blocks, a second change 2 ms in", 480, 0, 0.002 }, { "2048-sample blocks, a second change 8.5 ms in", 2048, 0, 0.0085 } };
        const double rates[] = { 44100.0, 48000.0, 96000.0 };
        int k = 0;
        for (const auto& rad : radios)
            for (const auto& tm : timings)
            {
                const double fs = rates[k % 3];
                const Rt08Set s { std::string ("held out (A38): ") + rad.first + ", LOCAL 389 Hz at 0.5, " + (fs == 44100.0 ? "44.1" : fs == 48000.0 ? "48" : "96") + " kHz, " + tm.name,
                                  fs, tm.block, tm.offset, tm.second, rad.second, sine (389.0, 0.5) };
                switching (s);
                mixing (s);
                if (k == 2 || k == 9) accumulation (s);
                ++k;
            }
    }
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

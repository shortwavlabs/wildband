// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// P2's routing (docs/p2/ROUTING.md). ctest: wildband_routing_tests.
// RT-01's oracle (section 11, A5): digests of every output sample, rendered by this test from the engine as it was before
// the routing changed it (7e5afd9), and committed with it. They cover what LI-01's digests do not: LOOP capturing and
// playing, a swap to LOCAL and back mid-render, and control cables other than the default patch's, with the microphone's
// features moving. Two more were rendered at 9a0dbf2 (its ten others still the same samples), before the modules' ports:
// DISSOLVE's places, the mode, KORUPT and ROOM switched mid-render; and tuner static with retunes and PANIC. LI-01 (wildband_loop_integration_tests) covers every model, DISSOLVE place, mode, ROOM and KORUPT.
#include "../src/Engine.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <array>
#include <chrono>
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
    const bool moves = config == kMoves, hiss = config == kHiss;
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
    c.space = room || moves ? 1 : 0;
    c.korupt = korupt || moves || hiss ? 1 : 0;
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
        if (moves && events)      // every DISSOLVE place in turn (alone: the resonator rests, then returns), with the mode, KORUPT and ROOM
        {
            static const double at[] = { 0.6, 1.3, 2.0, 2.7, 3.4, 4.1, 4.8, 5.4 };
            static const int place[] = { 1, 2, 3, 4, 0, 1, 4, 2 };
            for (int k = 0; k < 8; ++k)
                if (crosses (at[k]))
                {
                    c.dissolve = place[k];
                    if (k == 2) c.korupt = 0;
                    if (k == 3) c.space = 0;
                    if (k == 4) c.mode = Mode::Reference;
                    if (k == 5) { c.korupt = 1; c.mode = Mode::Engine; }
                    if (k == 6) c.space = 1;
                    if (k == 7) c.mode = Mode::Dry;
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
    for (const int config : { (int) kLoopPlain, (int) kLoopBoth, (int) kLoopDry, (int) kSwap, (int) kSwapBoth, (int) kMoves, (int) kHiss })
    {
        Buf l, r;
        render (48000.0, config, l, r, false);
        heard += digest (l, r) != kOracle[1][config];
    }
    check (heard == 7 && kOracle[1][kLoopPlain] != kOracle[1][kLoopRoom], "RT-01 control: without LOOP's presses, the swap, the switches or the static, those renders differ (" + std::to_string (heard) + " of 7)");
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
    if (a.type != b.type) return ConnectError::TypeMismatch;
    if (a.node == b.node) return ConnectError::SelfConnection;
    auto cables = cablesOf (g);
    int into = 0;
    for (const auto& c : cables) { if (c.from == from && c.to == to) return ConnectError::Duplicate; into += c.to == to; }
    if (into >= (b.type == PortType::Audio ? 4 : 1)) return ConnectError::FanIn;                  // RD7: four audio cables, one control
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
    std::vector<Graph> bases { Graph(), Graph::defaultPatch() };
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
        for (int i = 0; same && i < g.size(); ++i) same = h.contains (g[i].from, g[i].to) && h.depthInto (g[i].to) == g.depthInto (g[i].to);
        differ += ! same;
    }
    check (refused == 0 && differ == 0, "RT-06 the same cables in another order: every one accepted (" + std::to_string (refused) + " refused), the same patch (" + std::to_string (differ) + " differ)");

    // the most cables a patch can hold: 12 audio inputs of four and 15 control inputs of one, 63, within the 64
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

// ---- A1's plan: normals and places resolved, suspended where they would close a loop; LOOP's input read late where LOOP reaches it
static Graph cabled (std::initializer_list<Cable> list, bool withDefault = true)
{
    Graph g = withDefault ? Graph::defaultPatch() : Graph();
    for (const auto& c : list) g.connect (c.from, c.to);
    return g;
}
static int suspended (const RoutingPlan& p)
{
    int n = 0;
    for (const bool b : p.normalOff) n += b;
    for (const bool b : p.placeOff) n += b;
    return n;
}
/** A loop among the plan's edges, LOOP's input's apart, if `extra` (from, to) were one more */
static bool loopWith (const RoutingPlan& p, int extraFrom, int extraTo)
{
    std::vector<std::pair<int, int>> e;
    p.forEachEdge ([&] (int from, int to, bool, int) { if (to != kStepLoop) e.push_back ({ from, to }); });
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
    std::printf ("A1 the plan: normals and places, suspended where they would close a loop, and LOOP's input\n");
    const auto def = RoutingPlan::fromGraph (Graph::defaultPatch());
    bool inOrder = true, early = false;
    for (int s = 0; s < kNumSteps; ++s) inOrder = inOrder && def.order[s] == s;
    for (const bool l : def.late) early = early || l;
    check (suspended (def) == 0 && ! early && inOrder && def.valid(), "A1 the default patch: nothing suspended, nothing late, the steps in the voice's order");

    const int ki = kKoruptAudioIn - kFirstInput, ri = kReverbAudioIn - kFirstInput;
    auto korupt = RoutingPlan::fromGraph (cabled ({ { kRingsAudioOut, kKoruptAudioIn } }));
    auto cut = RoutingPlan::fromGraph (cabled ({ { kKoruptMixedOut, kResAudioIn } }));
    auto rings = RoutingPlan::fromGraph (cabled ({ { kResAudioOut, kRingsAudioIn } }));
    auto room = RoutingPlan::fromGraph (cabled ({ { kReverbAudioOut, kFilterAudioIn } }));
    auto voice = RoutingPlan::fromGraph (cabled ({ { kResAudioOut, kKoruptAudioIn } }));
    check (korupt.placeOff[kPlaceKorupt] && suspended (korupt) == 1, "A1 rings.audio_out -> korupt.audio_in: KORUPT's place suspended, nothing else");
    check (cut.normalOff[ki] && suspended (cut) == 1, "A1 korupt.mixed_out -> resonator.audio_in: KORUPT's input hears nothing of its normal, nothing else suspended");
    check (rings.placeOff[kPlaceRings] && suspended (rings) == 1, "A1 resonator.audio_out -> rings.audio_in: the resonator's place suspended, nothing else");
    check (room.normalOff[ri] && suspended (room) == 1, "A1 space.reverb_out -> space.filter_in: the reverb's normal suspended, nothing else");
    check (voice.placeOff[kPlaceKorupt] && suspended (voice) == 1, "A1 section 4's example, the resonator patched into KORUPT: KORUPT's place suspended");

    const auto dp9 = RoutingPlan::fromGraph (cabled ({ { kRingsAudioOut, kDelayAudioIn }, { kReverbAudioOut, kLoopAudioIn }, { kLoopAudioOut, kMixerIn2 } }));
    const auto dp1 = RoutingPlan::fromGraph (cabled ({ { kRadioAudioOut, kLoopAudioIn }, { kLoopAudioOut, kMixerIn2 } }));
    const auto self = RoutingPlan::fromGraph (cabled ({ { kLoopAudioOut, kResAudioIn } }));
    check (dp9.late[0] && suspended (dp9) == 0 && dp1.late[0] == false && self.late[kMaxFanIn] && suspended (self) == 0,
           "A1 LOOP's input: DP-9's reverb read a sample late; DP-1's radio not; the voice's excitation late once LOOP feeds the voice's input");

    // random patches: an order of the steps every edge but LOOP's late ones keeps; each late edge one LOOP reaches; no
    // loop left but through LOOP's input; and each suspended normal or place one that would close a loop
    std::mt19937 rng (6061);
    int bad = 0, lateWrong = 0, needless = 0, sus = 0, lates = 0;
    for (int k = 0; k < 3000; ++k)
    {
        const Graph g = randomGraph (rng, 1 + k % 80);
        const auto p = RoutingPlan::fromGraph (g);
        int at[kNumSteps];
        for (int i = 0; i < kNumSteps; ++i) at[p.order[i]] = i;
        bool ok = p.valid() && ! loopWith (p, -1, -1);
        p.forEachEdge ([&] (int from, int to, bool late, int)
        {
            if (! late) { ok = ok && at[from] < at[to]; return; }
            ++lates;
            // a late edge's source is one LOOP reaches: the edge, read now, would close a loop through LOOP
            std::vector<int> todo { kStepLoop };
            bool seenFrom = false; uint32_t seen = 1u << kStepLoop;
            while (! todo.empty())
            {
                const int s = todo.back(); todo.pop_back();
                seenFrom = seenFrom || s == from;
                p.forEachEdge ([&] (int f, int t, bool l, int) { if (f == s && ! l && ((seen >> t) & 1u) == 0) { seen |= 1u << t; todo.push_back (t); } });
            }
            lateWrong += to != kStepLoop || ! seenFrom;
        });
        bad += ! ok;
        for (int i = 0; i < kNumInputs; ++i)
            if (p.normalOff[i]) { ++sus; needless += ! loopWith (p, normalOf (kFirstInput + i), stepOf (kFirstInput + i)); }
        for (int pl = 0; pl < kNumPlaces; ++pl)
            if (p.placeOff[pl])
            {
                ++sus;
                bool closes = false;
                for (const auto& e : placeEdges) closes = closes || (e.place == pl && loopWith (p, e.from, e.to));
                needless += ! closes;
            }
    }
    check (bad == 0, "A1 3000 random patches: every plan valid, in an order its edges keep, with no loop but through LOOP's input (" + std::to_string (bad) + " not)");
    check (lateWrong == 0 && lates > 0, "A1 every late edge is into LOOP, from a source LOOP reaches (" + std::to_string (lates) + " edges, " + std::to_string (lateWrong) + " not)");
    check (needless == 0 && sus > 0, "A1 every suspension needed: each suspended normal or place would close a loop (" + std::to_string (sus) + " suspensions, " + std::to_string (needless) + " needless)");
}

// ---- A1 at the engine: a plan is checked where it is adopted, and one that is not valid leaves the engine on the plan it had
static void renderPlan (const RoutingPlan& plan, Buf& outL, Buf& outR)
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
    c.plan = plan;
    for (size_t s = 0; s < n; s += kBlock)
        e.process (radio.data() + s, radio.data() + s, local.data() + s, outL.data() + s, outR.data() + s, (int) std::min<size_t> (kBlock, n - s), c);
}

static void adoption()
{
    std::printf ("A1 at the engine: the plan checked where it is adopted\n");
    Buf l0, r0, l1, r1, l2, r2;
    renderPlan (RoutingPlan::fromGraph (Graph::defaultPatch()), l0, r0);
    auto local = RoutingPlan::fromGraph (swapped());                      // LOCAL into the resonator: valid, and heard
    renderPlan (local, l1, r1);
    auto broken = local;
    broken.order[1] = broken.order[0];                                    // the same patch, with a step twice and one never
    renderPlan (broken, l2, r2);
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
    int korupt = 0, dissolve = 0, space = 0, loopVoice = 1;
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
    c.korupt = s.korupt; c.dissolve = s.dissolve; c.space = s.space; c.loopVoice = s.loopVoice;
    c.plan = RoutingPlan::fromGraph (s.g);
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
               "RT-02 radio.audio_out and local.audio_out carry their inputs; room.audio_out is silent (MIC's audio not yet built)");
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
        Setup one = all;
        one.g = cable (one.g, { { kLocalAudioOut, m.in } });
        const auto list = [&] (const Setup& x) { std::vector<Buf> v; for (const int o : m.outs) { const auto got = probe (x, { o }); v.push_back (got[0]); v.push_back (got[1]); } return v; };
        const auto viaNormal = list (m.a), viaCable = list (one), viaFan = list (fan);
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
        Buf sum (n);
        for (size_t i = 0; i < n; ++i) sum[i] = p[0][i] + s[i];
        check (same (o[0], o[2]) && same (o[1], o[3]) && sounds (o[0]) && same (p[2], sum), "RT-02 resonator.audio_out is the mix with nothing else in it; LOCAL into mixer.in_2 is added to it");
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

    // each module off, heard only through a cable into mixer.in_2: it runs, it sounds, and the voice is as with no cable
    struct Case { const char* name; int out; std::function<bool (const Engine&)> runs; };
    const Case cases[] = {
        { "KORUPT", kKoruptSquareOut, [] (const Engine& e) { return e.koruptRunning(); } },
        { "ROOM", kReverbAudioOut, [] (const Engine& e) { return e.roomRunning(); } },
        { "DISSOLVE", kDissolveAudioOut, [] (const Engine& e) { return e.dissolveRunningNow(); } } };
    Setup off; off.radio = r2; off.local = s;
    const auto voice = probe (off, { kResAudioOut });
    for (const auto& k : cases)
    {
        Setup x = off;
        x.g = cable (x.g, { { k.out, kMixerIn2 } });
        bool ran = true;
        x.after = [&] (size_t i, const Engine& e) { if (i > 100) ran = ran && k.runs (e); };
        const auto o = probe (x, { k.out, kResAudioOut });
        check (ran && sounds (o[0]) && same (o[2], voice[0]) && same (o[3], voice[1]),
               std::string ("A9 ") + k.name + " off, heard through a cable into the mixer: it runs and sounds, and the voice is as with no cable, every sample");
    }

    // the resonator resting while DISSOLVE stands in for it runs again when a cable hears it
    {
        Setup x = off; x.dissolve = 1;
        bool rested = false, back = true;
        x.after = [&] (size_t i, const Engine& e) { if (i > n / 4 && i < n / 2) rested = rested || ! e.resonatorRunning(); if (i > n / 2 + 1000) back = back && e.resonatorRunning(); };     // after RD10's 5 ms fade adopts the plan
        x.at = [&] (size_t i, Controls& c) { if (i == n / 2) c.plan = RoutingPlan::fromGraph (cable (noControl(), { { kRingsAudioOut, kMixerIn2 } })); };
        const auto o = probe (x, { kRingsAudioOut });
        bool late = false;
        for (size_t i = n / 2 + 2000; i < n; ++i) late = late || std::abs (o[0][i]) > 1.0e-4f;
        check (rested && back && late, "A9 the resonator, resting while DISSOLVE is alone, runs and sounds again once a cable into the mixer hears it");
    }

    // pulled: each stops, and starts again from its reset (KORUPT and ROOM) or having forgotten (DISSOLVE)
    for (const auto& k : cases)
    {
        Setup x = off;
        x.g = cable (x.g, { { k.out, kMixerIn2 } });
        bool stopped = false, again = true;
        x.at = [&] (size_t i, Controls& c) { if (i == n / 3) c.plan = RoutingPlan::fromGraph (noControl()); if (i == 2 * n / 3) c.plan = RoutingPlan::fromGraph (x.g); };
        x.after = [&] (size_t i, const Engine& e) { if (i > n / 3 + 2000 && i < 2 * n / 3) stopped = stopped || ! k.runs (e); if (i > 2 * n / 3 + 2000) again = again && k.runs (e); };
        probe (x, { k.out });
        check (stopped && again, std::string ("A9 ") + k.name + ": its cable pulled, it stops; plugged again, it runs again");
    }
    // ... and starts as if new: after the second plugging, KORUPT's output is that of KORUPT plugged then for the first time
    {
        Setup x = off;
        const Graph heard = cable (x.g, { { kKoruptSquareOut, kMixerIn2 } });
        Setup y = x;
        x.at = [&] (size_t i, Controls& c) { if (i == 0) c.plan = RoutingPlan::fromGraph (heard); if (i == n / 3) c.plan = RoutingPlan::fromGraph (noControl()); if (i == 2 * n / 3) c.plan = RoutingPlan::fromGraph (heard); };
        y.at = [&] (size_t i, Controls& c) { if (i == 2 * n / 3) c.plan = RoutingPlan::fromGraph (heard); };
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
    for (int model = 0; model < 3; ++model)
    {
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
            c.model = model; c.dissolve = Controls::kPlayedDissolve; c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo;
            c.strikeResponse = Controls::kPlayedStrikeResponse; c.space = 1; c.korupt = 1;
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
        std::printf ("  model %d: mean %.2f us per block (%.1f %% of the %.0f us period), worst %.1f us (%.1f %%)\n", model, bestMean, 100.0 * bestMean / period, period, bestWorst, 100.0 * bestWorst / period);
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
    Setup y = off;
    y.g.connect (kKoruptTrackingOut, kResPitchIn);
    bool ran = true;
    y.after = [&] (size_t i, const Engine& e) { if (i > 100) ran = ran && e.koruptRunning(); };
    const auto p = probe (y, { kResAudioOut, kKoruptTrackingOut });
    check (ran && sounds (p[2]) && ! same (p[0], voice[0]), "A9 KORUPT off, heard through a control cable into the resonator's PITCH: it runs, TRACKING moves, and the voice follows it");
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
        c.korupt = 1; c.dissolve = 2; c.space = 1; c.loopVoice = loopVoice;
        c.plan = RoutingPlan::fromGraph (dp9());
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
        // Not met as written (ROUTING.md A13): reported, with the same render without the feedback path (LOOP out of the
        // voice) beside it, until the owner decides. Asserted: nothing non-finite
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
        check (finite && out > 1.0e-3f, "RT-07 DP-9, LOOP in the voice, 30 s of capture and play: LOOP sounds, and nothing non-finite");
    }

    // a place suspended while the cable that would close a loop through it is there, and back after. Suspended and heard
    // by nothing, its module stops (A9), and it runs again with its place
    {
        const size_t n = 48000;
        Buf s (n), zero (n);
        TestSource src; src.prepare (fs);
        for (auto& x : s) x = src.next();
        struct Case { const char* name; int place; Cable cable; std::function<bool (const Engine&)> runs; };
        const Case cases[] = {
            { "KORUPT", kPlaceKorupt, { kRingsAudioOut, kKoruptAudioIn }, [] (const Engine& e) { return e.koruptRunning(); } },
            { "ROOM", kPlaceRoom, { kMixerMixOut, kFilterAudioIn }, [] (const Engine& e) { return e.roomRunning(); } },
            { "the resonator", kPlaceRings, { kReverbAudioOut, kRingsAudioIn }, [] (const Engine& e) { return e.resonatorRunning(); } } };
        for (const auto& k : cases)
        {
            Graph cabled = noControl();
            cabled.connect (k.cable.from, k.cable.to);
            const bool suspends = RoutingPlan::fromGraph (cabled).placeOff[k.place] && ! RoutingPlan::fromGraph (noControl()).placeOff[k.place];
            Setup x; x.radio = s; x.local = zero; x.korupt = 1; x.space = 1;
            x.at = [&] (size_t i, Controls& c) { if (i == n / 3) c.plan = RoutingPlan::fromGraph (cabled); if (i == 2 * n / 3) c.plan = RoutingPlan::fromGraph (noControl()); };
            bool before = true, during = true, after = true;
            x.after = [&] (size_t i, const Engine& e) {
                if (i > 4800 && i < n / 3) before = before && ! e.placeSuspended (k.place) && k.runs (e);
                if (i > n / 3 + 4800 && i < 2 * n / 3) during = during && e.placeSuspended (k.place) && ! k.runs (e);
                if (i > 2 * n / 3 + 4800) after = after && ! e.placeSuspended (k.place) && k.runs (e);
            };
            probe (x, { kResAudioOut });
            check (suspends && before && during && after, std::string ("RT-07 ") + k.name + "'s place: suspended while " + ports[k.cable.from].id + " is cabled into "
                   + ports[k.cable.to].id + ", and back after; suspended and heard by nothing, it stops, and runs again");
        }
    }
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
        c.korupt = 1; c.dissolve = 2; c.space = 1;
        std::array<Buf, 2> y { Buf (n), Buf (n) };
        for (size_t i = 0; i < n; i += block)
        {
            c.plan = RoutingPlan::fromGraph (i <= 48000 ? common : i < at ? from : to);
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

int main (int argc, char** argv)
{
    const bool print = argc > 1 && std::string (argv[1]) == "--print-digests";
    if (argc > 1 && std::string (argv[1]) == "--cost") { cost(); return 0; }
    std::printf ("P2's routing, docs/p2/ROUTING.md\n");
    oracle (print);
    if (print) return 0;
    graphRules();
    planRules();
    adoption();
    portsCarry();
    running();
    controlOuts();
    feedback();
    repatching();
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// ROOM (filter, delay, reverb): the gates of docs/p1/ROOM.md that need no JUCE. ctest: wildband_room_section_tests.
// (Not the microphone: that is `room.*` and the wildband_room helper.)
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

// ---- RQ-01: with ROOM off, the engine's output is the baseline's, sample for sample --------------------------------------
// The reference is a digest of every output sample, rendered by this same test from the engine of the integrated main
// (488987a) before ROOM's first edit, and committed with it. The renders: the instrument as played, every model with every
// DISSOLVE place, then DRY and REFERENCE, at four rates, 10 s each, the knobs moved by a seeded script.
static const double kDigestRates[] = { 44100.0, 48000.0, 96000.0, 192000.0 };
constexpr int kDigestConfigs = kNumModels * kNumDissolves + 2;

static uint64_t fnv (uint64_t h, const Buf& x)
{
    for (float v : x) { uint32_t b; std::memcpy (&b, &v, 4); for (int k = 0; k < 4; ++k) { h ^= (b >> (8 * k)) & 0xffu; h *= 0x100000001b3ull; } }
    return h;
}

static Controls played (int model, int place, Mode mode)
{
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.model = model; c.dissolve = place; c.mode = mode;
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
    return c;
}

/** The engine's output for one configuration, in blocks of 256, with every knob moved every 0.1 to 0.5 s. */
static std::pair<Buf, Buf> render (double fs, int config, double seconds, const std::function<void (Controls&, std::mt19937&)>& alsoMove = {})
{
    const int model = config < kNumModels * kNumDissolves ? config / kNumDissolves : 0;
    const int place = config < kNumModels * kNumDissolves ? config % kNumDissolves : Controls::kPlayedDissolve;
    const Mode mode = config == kDigestConfigs - 2 ? Mode::Dry : config == kDigestConfigs - 1 ? Mode::Reference : Mode::Engine;
    const size_t n = (size_t) (fs * seconds);
    Buf radio (n), local (n), l (n), r (n);
    TestSource broadcast, test;
    broadcast.prepare (fs * 0.73); test.prepare (fs);                 // two different streams from the same deterministic source
    for (size_t i = 0; i < n; ++i) { radio[i] = 1.6f * broadcast.next(); local[i] = test.next(); }
    Engine e;
    e.prepare (fs);
    Controls c = played (model, place, mode);
    std::mt19937 g (1000u + (unsigned) config);
    auto u = [&] { return (float) (g() % 1000) / 999.0f; };
    size_t nextMove = 0;
    for (size_t at = 0; at < n;)
    {
        if (at >= nextMove)
        {
            c.p[g() % kNumParams] = u();
            c.p[kLevel] = std::max (0.35f, c.p[kLevel]);
            c.detune = g() % 3 == 0 ? u() : 0.0f;
            if (alsoMove) alsoMove (c, g);
            nextMove = at + (size_t) (fs * (0.1 + 0.4 * u()));
        }
        const int block = (int) std::min<size_t> (256, n - at);
        e.process (radio.data() + at, radio.data() + at, local.data() + at, l.data() + at, r.data() + at, block, c);
        at += (size_t) block;
    }
    return { l, r };
}

// Captured from 488987a's engine (`wildband_room_section_tests --print-digests`), before ROOM's code.
static const uint64_t kBaselineDigests[4][kDigestConfigs] = {
    { 0xcd6ed79e0f87e37bull, 0xa487f21804ab513eull, 0x9109b6952e713d17ull, 0x0a72b918013fa788ull, 0xc1677b5710fee89full, 0x3605db8636034746ull, 0xff0bb4fb59652567ull, 0xf46e0e7f9f932cfdull, 0xf659320f041fcdbdull, 0x31f147297f7a036eull, 0x90aeda416e210f0full, 0x6c04f3fe65989b63ull, 0x1e6e1608b288054eull, 0x5647380059d8b92eull, 0x703bc4c45511061aull, 0x7a3262b06726e785ull, 0xeb045af3cf93141dull, },
    { 0x2fe4ec33f32759b2ull, 0x77d781d769427f5full, 0xff3008cae95fddf5ull, 0x52bbfd65f387ef63ull, 0xf16f4204d5ae6b84ull, 0xe22e5696722eedffull, 0x22ba16a57ddc54adull, 0xce28109f1bd694c0ull, 0x5862bda98b9ebdbdull, 0x11a76c8a3848d521ull, 0xeef98827320156d3ull, 0x7b47e6e85afae876ull, 0x0c8de3dcc0922953ull, 0xdbaebbc485e36984ull, 0xedb603725e2884b7ull, 0xd7fbe68aa27298d9ull, 0x73042daf536f7325ull, },
    { 0x8ab08a1276f7ad2dull, 0x1aac2ce98f81be4full, 0x630a483eb76862dbull, 0x24fe4398aea80811ull, 0xa23008ba6c7ae258ull, 0xb4bb2b08a656cda4ull, 0x68299952b4712cf3ull, 0x7f50e4665afbcbb8ull, 0xd5689b482eaa1e27ull, 0xda4ab9077745dd32ull, 0x03764f11906dbca0ull, 0xb123c821b097fa12ull, 0x54dba8e8a14a1df2ull, 0xa9eeb12584f10d1cull, 0x2518ac9901fe3ac2ull, 0x69049766cd185915ull, 0x42820a0214b9d53dull, },
    { 0xe16f1896808339aaull, 0x398766de4731fb46ull, 0xa9dd4432354dcb25ull, 0xa81ccf9f59573ddfull, 0xa9ccfe8fde25fc61ull, 0x4c04d8201963d164ull, 0xea4e22e7254d9ab0ull, 0x2e99a7f069543b46ull, 0xd5eab71e29e41ba4ull, 0x73d291a4c09c45bfull, 0xea69d7c30ec76ecfull, 0x58784e6f8c68d33dull, 0x5ac4975f87ac429bull, 0x1c1b41b6df9aa822ull, 0x697c6150377a7a9full, 0x423412532be624d5ull, 0xaac00367da87b205ull, },
};

static void roomOffIsTheBaseline (bool print)      // RQ-01
{
    std::printf ("RQ-01 ROOM off: the baseline's output, sample for sample\n");
    if (print) std::printf ("static const uint64_t kBaselineDigests[4][kDigestConfigs] = {\n");
    for (int ri = 0; ri < 4; ++ri)
    {
        if (print) std::printf ("    {");
        int same = 0, audible = 0;
        for (int config = 0; config < kDigestConfigs; ++config)
        {
            const auto y = render (kDigestRates[ri], config, 10.0);
            double e = 0;
            for (size_t i = 0; i < y.first.size(); ++i) e += (double) y.first[i] * y.first[i] + (double) y.second[i] * y.second[i];
            audible += 10.0 * std::log10 (e / (double) (2 * y.first.size()) + 1e-30) > -40.0;      // a digest of silence would prove nothing
            const uint64_t d = fnv (fnv (0xcbf29ce484222325ull, y.first), y.second);
            if (print) std::printf (" 0x%016llxull,", (unsigned long long) d);
            same += d == kBaselineDigests[ri][config];
        }
        if (print) std::printf (" },\n");
        check (audible == kDigestConfigs, "RQ-01 at " + std::to_string ((int) kDigestRates[ri]) + " Hz: every render is audible (above -40 dB RMS): " + std::to_string (audible) + " of " + std::to_string (kDigestConfigs));
        check (same == kDigestConfigs, "RQ-01 at " + std::to_string ((int) kDigestRates[ri]) + " Hz: " + std::to_string (same) + " of " + std::to_string (kDigestConfigs) + " renders identical to the baseline's");
    }
    if (print) std::printf ("};\n");
}

int main (int argc, char** argv)
{
    const bool print = argc > 1 && std::string (argv[1]) == "--print-digests";
    roomOffIsTheBaseline (print);
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// KORUPT in the instrument (docs/p1/KORUPT.md, section 8): the engine-level gates. ctest: wildband_korupt_integration_tests.
// KI-01: KORUPT off is the engine as it was before KORUPT, sample for sample. The reference is a digest of every output
// sample, rendered by this test from the engine at e33e4d3 (ROOM accepted, KORUPT not yet in the engine) before
// KORUPT's first edit to it, and committed with it. ROOM off is also held to the engine before ROOM (RoomSectionTests, RQ-01).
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
    c.model = model; c.dissolve = place; c.mode = mode;
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
    c.space = room ? 1 : 0;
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

static void offIsTheEngineBefore (bool print)      // KI-01
{
    std::printf ("KI-01 KORUPT off: the engine before KORUPT, sample for sample\n");
    if (print) std::printf ("static const uint64_t kBefore[kRatesN][kConfigs] = {\n");
    for (int ri = 0; ri < kRatesN; ++ri)
    {
        if (print) std::printf ("    {");
        int same = 0, audible = 0;
        for (int config = 0; config < kConfigs; ++config)
        {
            const auto y = render (kRates[ri], config);
            double e = 0;
            for (size_t i = 0; i < y.first.size(); ++i) e += (double) y.first[i] * y.first[i] + (double) y.second[i] * y.second[i];
            audible += 10.0 * std::log10 (e / (double) (2 * y.first.size()) + 1e-30) > -40.0;      // a digest of silence would prove nothing
            const uint64_t d = fnv (fnv (0xcbf29ce484222325ull, y.first), y.second);
            if (print) std::printf ("%s 0x%016llxull,", config % 6 == 0 ? "\n        " : "", (unsigned long long) d);
            same += d == kBefore[ri][config];
        }
        if (print) std::printf (" },\n");
        const std::string at = " at " + std::to_string ((int) kRates[ri]) + " Hz";
        check (audible == kConfigs, "KI-01" + at + ": every render is audible (above -40 dB RMS): " + std::to_string (audible) + " of " + std::to_string (kConfigs));
        check (same == kConfigs, "KI-01" + at + ": " + std::to_string (same) + " of " + std::to_string (kConfigs) + " renders (ROOM off and on) identical to the engine before KORUPT");
    }
    if (print) std::printf ("};\n");
}

int main (int argc, char** argv)
{
    const bool print = argc > 1 && std::string (argv[1]) == "--print-digests";
    std::printf ("KORUPT in the instrument, docs/p1/KORUPT.md section 8\n");
    offIsTheEngineBefore (print);
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

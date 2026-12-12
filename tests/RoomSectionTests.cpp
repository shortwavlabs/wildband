// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// ROOM (filter, delay, reverb): the gates of docs/p1/ROOM.md that need no JUCE. ctest: wildband_room_section_tests.
// (Not the microphone: that is `room.*` and the wildband_room helper.)
#include "../src/Engine.h"
#include "D7Dump.h"      // D7's renders for the historical comparison (A57)
#include "Legacy.h"      // DISSOLVE's place and ROOM's switch of before, by migration (A51, section 16.2)

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <pthread.h>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace wildband;
using Buf = std::vector<float>;

// ---- allocation on a given thread (malloc_logger, as in RingsTests.cpp)
using MallocLogger = void (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
extern "C" MallocLogger* malloc_logger;
static std::atomic<int> allocs { 0 };
static pthread_t watched;
static void countAllocs (uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) { if ((type & 2) != 0 && pthread_equal (pthread_self(), watched)) ++allocs; }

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
    c.model = model; legacy (c, place); c.mode = mode;
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
    return c;
}

/** The engine's output for one configuration, in blocks of 256, with every knob moved every 0.1 to 0.5 s. */
static std::pair<Buf, Buf> render (double fs, int config, double seconds, const std::function<void (Controls&)>& alsoMove = {})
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
            if (alsoMove) alsoMove (c);      // its own randomness: the baseline's moves stay the same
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

// A58: RQ-01's three configurations that RD12's limit at 12 moves (DISSOLVE instead, three models), re-baselined in a table of
// their own, the baseline above kept (docs/p2/ROUTING.md section 16.10; R3 approved where measured: each render byte-identical
// to one A57 measured rounding-level against 488987a's, docs/p2/evidence/A58-rebaseline.txt). [rate][kRebaselinedA58's order]
static const int kRebaselinedA58[3] = { 1, 6, 11 };
static const uint64_t kBaselineA58[4][3] = {
    {
         0xf87b12eff3d07d7cull, 0x65b315bc0dca035dull, 0x5c5b09ee33e976b1ull, },
    {
         0x5847e4ae0636be77ull, 0xd44113b3d9e1ef2full, 0x24ee40831e4e09daull, },
    {
         0xdcdf4912aa29d302ull, 0x9deb48fe635434f4ull, 0x311f691702c5e090ull, },
    {
         0x71586920c9add7d3ull, 0xf68774d59c627b82ull, 0xfe9afb8923a14892ull, },
};
/** The digest a render is judged against: its A58 re-baseline for those three, the baseline's for the others */
static uint64_t inForce (int ri, int config)
{
    for (int k = 0; k < 3; ++k) if (kRebaselinedA58[k] == config) return kBaselineA58[ri][k];
    return kBaselineDigests[ri][config];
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
    for (int ri = 0; ri < 4; ++ri)
        for (int config = 0; config < kDigestConfigs; ++config)
            if (d7::listed (list, config))
            {
                const auto y = render (kDigestRates[ri], config, 10.0);
                failed += ! d7::one (dir, "rq01", list, config, (int) kDigestRates[ri], fnv (fnv (0xcbf29ce484222325ull, y.first), y.second) == kBaselineDigests[ri][config], y.first, y.second);
            }
    return failed;
}

static void roomOffIsTheBaseline (bool print)      // RQ-01
{
    std::printf ("RQ-01 ROOM off: the baseline's output, sample for sample\n");
    if (print) std::printf ("static const uint64_t kBaselineDigests[4][kDigestConfigs] = {\n");
    for (int ri = 0; ri < 4; ++ri)
    {
        if (print) std::printf ("    {");
        int same = 0, now = 0, audible = 0;
        std::string differ;      // reported: which renders differ (A56's matrix)
        for (int config = 0; config < kDigestConfigs; ++config)
        {
            const auto y = render (kDigestRates[ri], config, 10.0);
            double e = 0;
            for (size_t i = 0; i < y.first.size(); ++i) e += (double) y.first[i] * y.first[i] + (double) y.second[i] * y.second[i];
            audible += 10.0 * std::log10 (e / (double) (2 * y.first.size()) + 1e-30) > -40.0;      // a digest of silence would prove nothing
            const uint64_t d = fnv (fnv (0xcbf29ce484222325ull, y.first), y.second);
            if (print) std::printf (" 0x%016llxull,", (unsigned long long) d);
            same += d == kBaselineDigests[ri][config];
            now += d == inForce (ri, config);
            if (d != kBaselineDigests[ri][config]) differ += (differ.empty() ? "" : "; ") + voiceName (config);
        }
        if (! print) std::printf ("  report  RQ-01 at %d Hz: against the baseline (kept), %d of %d identical; the renders that differ: %s\n", (int) kDigestRates[ri], same, kDigestConfigs, differ.empty() ? "none" : differ.c_str());
        if (print) std::printf (" },\n");
        check (audible == kDigestConfigs, "RQ-01 at " + std::to_string ((int) kDigestRates[ri]) + " Hz: every render is audible (above -40 dB RMS): " + std::to_string (audible) + " of " + std::to_string (kDigestConfigs));
        check (now == kDigestConfigs, "RQ-01 at " + std::to_string ((int) kDigestRates[ri]) + " Hz: " + std::to_string (now) + " of " + std::to_string (kDigestConfigs) + " renders identical to the baseline's, or to their A58 re-baseline (three)");
        if (print) continue;
        int still = 0;      // ROOM's controls moving and CLEAR pressed while it is off change nothing
        for (int config = 0; config < kDigestConfigs; ++config)
        {
            std::mt19937 h (5000u + (unsigned) config);
            const auto y = render (kDigestRates[ri], config, 10.0, [&] (Controls& c)
            {
                c.sp[h() % kNumSpaceParams] = (float) (h() % 1000) / 999.0f;
                if (h() % 3 == 0) ++c.spaceClear;
                (void) (h() % 5);      // ROOM's switch at 2 or 0, both off, as the plan already has it (by migration): the draw kept, so the script is unchanged
            });
            still += fnv (fnv (0xcbf29ce484222325ull, y.first), y.second) == inForce (ri, config);
        }
        check (still == kDigestConfigs, "RQ-01 at " + std::to_string ((int) kDigestRates[ri]) + " Hz, ROOM off with its controls moving and CLEAR pressed: " + std::to_string (still) + " of " + std::to_string (kDigestConfigs) + " identical (as judged above)");
    }
    if (print) std::printf ("};\n");
}


// ---- ROOM alone ------------------------------------------------------------------------------------------------------------
struct Stereo { Buf l, r; };
using Space = std::array<float, kNumSpaceParams>;
static Space knobs (std::initializer_list<std::pair<int, float>> set) { Space s = spaceDefaults(); for (auto& kv : set) s[(size_t) kv.first] = kv.second; return s; }
static Buf noise (size_t n, float a, unsigned seed) { Buf x (n); std::mt19937 g (seed); std::uniform_real_distribution<float> u (-a, a); for (auto& v : x) v = u (g); return x; }
static Buf tone (size_t n, double fs, double hz, float a) { Buf x (n); for (size_t i = 0; i < n; ++i) x[i] = a * (float) std::sin (2.0 * 3.14159265358979 * hz * (double) i / fs); return x; }
static Buf then (Buf x, size_t silence) { x.resize (x.size() + silence, 0.0f); return x; }
/** ROOM over a stereo input; `at (i, room)` runs before sample i. */
static Stereo run (RoomSection& room, const Buf& l, const Buf& r, const std::function<void (size_t, RoomSection&)>& at = {})
{
    Stereo y { l, r };
    for (size_t i = 0; i < l.size(); ++i) { if (at) at (i, room); room.process (y.l[i], y.r[i]); }
    return y;
}
static Stereo runSettled (double fs, const Space& s, const Buf& l, const Buf& r, const std::function<void (size_t, RoomSection&)>& at = {})
{
    RoomSection room;
    room.prepare (fs);
    room.set (s.data());
    room.snap();
    return run (room, l, r, at);
}
static double energyDb (const Buf& x, size_t from, size_t to) { double e = 0; for (size_t i = from; i < to && i < x.size(); ++i) e += (double) x[i] * x[i]; return 10.0 * std::log10 (e / (double) std::max<size_t> (1, to - from) + 1e-30); }
static float steepest (const Buf& x, size_t from, size_t to) { float s = 0; for (size_t i = std::max<size_t> (1, from); i < std::min (to, x.size()); ++i) s = std::max (s, std::abs (x[i] - x[i - 1])); return s; }
static std::string num (double v, int places = 1) { char b[40]; std::snprintf (b, sizeof b, "%.*f", places, v); return b; }
static const double kRates[] = { 44100.0, 48000.0, 96000.0, 192000.0 };
constexpr double kMinus90 = 3.1622776e-5;      // -90 dBFS

static void stereo()      // RQ-03 (RM-03)
{
    std::printf ("RQ-03 stereo\n");
    const double fs = 48000.0;
    const size_t n = (size_t) fs;
    const Buf in = then (noise (n, 0.3f, 1), 3 * n), zero (in.size(), 0.0f);
    const auto mono = runSettled (fs, knobs ({ { kDelay, 0.5f }, { kReverb, 0.5f } }), in, in);
    check (energyDb (mono.l, n + n / 5, 4 * n) > -60.0, "RQ-03 ROOM has a tail once its input stops: " + num (energyDb (mono.l, n + n / 5, 4 * n)) + " dB");
    const double dl = energyDb (mono.l, 0, 4 * n), dr = energyDb (mono.r, 0, 4 * n);
    check (std::abs (dl - dr) <= 1.0, "RQ-03 a mono input: L and R within 1 dB (" + num (dl) + ", " + num (dr) + " dB)");
    const auto left = runSettled (fs, knobs ({ { kDelay, 0.5f }, { kReverb, 0.0f } }), in, zero);
    const double ll = energyDb (left.l, 0, 4 * n), lr = energyDb (left.r, 0, 4 * n);
    check (ll > -40.0 && lr <= ll - 40.0, "RQ-03 a hard-left input, REVERB 0: its dry and delayed sound stays left (L " + num (ll) + ", R " + num (lr) + " dB)");
    const Buf shortIn = then (noise (n / 2, 0.3f, 2), 3 * n);
    const auto rev = runSettled (fs, knobs ({ { kDelay, 0.0f }, { kReverb, 1.0f }, { kDecay, 0.6f } }), shortIn, shortIn);
    double lr2 = 0, l2 = 0, r2 = 0;
    for (size_t i = n / 2 + n / 5; i < n / 2 + n / 5 + 2 * n; ++i) { lr2 += (double) rev.l[i] * rev.r[i]; l2 += (double) rev.l[i] * rev.l[i]; r2 += (double) rev.r[i] * rev.r[i]; }
    const double rho = l2 > 1e-12 && r2 > 1e-12 ? lr2 / std::sqrt (l2 * r2) : 1.0;
    check (std::abs (rho) < 0.5, "RQ-03 the reverb's tail is decorrelated: correlation " + num (rho, 2) + " (|r| < 0.5; 1.0 = no tail)");
    double sum = 0, mean = 0;
    for (size_t i = 0; i < mono.l.size(); ++i) { const double m = ((double) mono.l[i] + mono.r[i]) / std::sqrt (2.0); sum += m * m; mean += 0.5 * ((double) mono.l[i] * mono.l[i] + (double) mono.r[i] * mono.r[i]); }
    const double fold = 10.0 * std::log10 ((sum + 1e-30) / (mean + 1e-30));
    check (fold >= -3.0, "RQ-03 mono compatibility: (L+R)/sqrt 2 no more than 3 dB below the mean of L and R, no cancellation (" + num (fold) + " dB; a mono signal is +3.0)");
}

static void bounds()      // RQ-04 (RM-04, RM-12)
{
    std::printf ("RQ-04 hostile input, every control at its ends\n");
    for (double fs : kRates)
    {
        std::mt19937 g (7);
        bool finite = true;
        double worst = 0;
        for (int corner = 0; corner < 8; ++corner)
        {
            Space s;
            for (auto& v : s) v = (float) (g() % 2);
            const size_t n = (size_t) (2 * fs);
            Buf x (3 * n, 0.0f);
            for (size_t i = 0; i < n; ++i) x[i] = (i / (size_t) (fs / 200.0)) % 2 ? 4.0f : -4.0f;
            const Buf hot = noise (n, 4.0f, 11u + (unsigned) corner);
            std::copy (hot.begin(), hot.end(), x.begin() + (long) n);
            const auto y = runSettled (fs, s, x, x);
            for (size_t i = 0; i < y.l.size(); ++i) { finite = finite && std::isfinite (y.l[i]) && std::isfinite (y.r[i]); worst = std::max (worst, (double) std::max (std::abs (y.l[i]), std::abs (y.r[i]))); }
        }
        check (finite && worst <= 4.0 * 2.0, "RQ-04 at " + std::to_string ((int) fs) + " Hz: finite, and within 6 dB of the input's peak (RM-04); the loudest sample " + num (worst, 2) + " for an input of 4.0");
    }
    // the resonance where it rises most: a tone at the cutoff, RESONANCE at its end, the filter alone
    double rise = -300;
    for (float cutoff : { 0.3f, 0.5f, 0.7f, 0.9f })
    {
        const double fs = 48000.0, hz = 20.0 * std::pow (1000.0, (double) cutoff);
        const auto y = runSettled (fs, knobs ({ { kCutoff, cutoff }, { kResonance, 1.0f }, { kDelay, 0.0f }, { kReverb, 0.0f } }), tone ((size_t) fs, fs, hz, 0.25f), tone ((size_t) fs, fs, hz, 0.25f));
        double peak = 0;
        for (float v : y.l) peak = std::max (peak, (double) std::abs (v));
        rise = std::max (rise, 20.0 * std::log10 (peak / 0.25));
    }
    check (rise <= 6.0, "RQ-04 a tone at the cutoff, RESONANCE at its end: at most 6 dB above the input's peak (RM-04; " + num (rise) + " dB)");
}

static void decays()      // RQ-06 (RM-06)
{
    std::printf ("RQ-06 every loop decays below the stop\n");
    const double fs = 48000.0;
    const std::pair<float, float> loops[] = { { 0.25f, 0.25f }, { 0.5f, 0.5f }, { 0.75f, 0.75f }, { 0.95f, 0.95f }, { 0.95f, 0.0f }, { 0.0f, 0.95f } };
    int ok = 0, total = 0;
    double longest = 0;
    std::string worst;
    for (auto [repeats, decay] : loops)
        for (float age : { 0.0f, 0.5f, 1.0f })
            for (float size : { 0.0f, 1.0f })
                for (float time : { 0.3f, 1.0f })
                {
                    RoomSection room;
                    room.prepare (fs);
                    const Space s = knobs ({ { kRepeats, repeats }, { kDecay, decay }, { kAge, age }, { kSize, size }, { kTime, time }, { kDelay, 1.0f }, { kReverb, 1.0f } });
                    room.set (s.data()); room.snap();
                    const Buf burst = noise ((size_t) (2 * fs), 0.548f, 3);
                    double quietSince = -1, t = 0;
                    for (size_t i = 0; t < 62.0; ++i, t = (double) i / fs)
                    {
                        float l = i < burst.size() ? burst[i] : 0.0f, r = l;
                        room.process (l, r);
                        if (i < burst.size()) continue;
                        if (std::max (std::abs (l), std::abs (r)) >= kMinus90) quietSince = -1;
                        else if (quietSince < 0) quietSince = t;
                        if (quietSince >= 0 && t - quietSince > 1.0) break;
                    }
                    ++total;
                    const double took = quietSince < 0 ? 1e9 : quietSince - 2.0;
                    if (took <= 60.0) ++ok;
                    if (took > longest) { longest = took; worst = "REPEATS " + num (repeats, 2) + " DECAY " + num (decay, 2) + " AGE " + num (age, 1) + " SIZE " + num (size, 0) + " TIME " + num (time, 1); }
                }
    check (ok == total, "RQ-06 below -90 dBFS within 60 s after 2 s of noise at -10 dBFS: " + std::to_string (ok) + " of " + std::to_string (total) + "; the longest " + (longest > 1e8 ? std::string ("never") : num (longest) + " s") + " (" + worst + ")");
}

static std::vector<double> windowsDb (const Buf& x, double fs, double from, double to, double width)
{
    std::vector<double> w;
    for (double t = from; t + width <= to; t += width) w.push_back (energyDb (x, (size_t) (t * fs), (size_t) ((t + width) * fs)));
    return w;
}

static void holds()      // RQ-07 (RM-07)
{
    std::printf ("RQ-07 the hold at the stop\n");
    const double fs = 48000.0;
    const size_t n = (size_t) fs;
    const Buf in = then (tone (n, fs, 220.0, 0.3f), 32 * n);
    const std::pair<const char*, Space> stops[] = {
        { "REPEATS at its stop", knobs ({ { kRepeats, 1.0f }, { kDelay, 1.0f }, { kReverb, 0.0f }, { kTime, 0.5f } }) },
        { "DECAY at its stop", knobs ({ { kDecay, 1.0f }, { kReverb, 1.0f }, { kDelay, 0.0f }, { kSize, 0.5f } }) } };
    for (auto& [what, s] : stops)
    {
        RoomSection room;
        room.prepare (fs);
        room.set (s.data()); room.snap();
        const Space after = [&] { Space a = s; a[(size_t) kRepeats] = std::min (a[(size_t) kRepeats], 0.9f); a[(size_t) kDecay] = std::min (a[(size_t) kDecay], 0.9f); return a; }();
        const auto y = run (room, in, in, [&] (size_t i, RoomSection& r) { if (i == 33 * n - 1) r.set (after.data()); });
        const auto w = windowsDb (y.l, fs, 2.0, 32.0, 0.5);
        double lo = 1e9, hi = -1e9;
        for (double v : w) { lo = std::min (lo, v - w.front()); hi = std::max (hi, v - w.front()); }
        check (w.front() > -40.0 && lo >= -3.0 && hi <= 3.0, std::string ("RQ-07 ") + what + ": a held tone stays within 3 dB over 30 s (" + num (w.front()) + " dB at first, then " + num (lo) + " to +" + num (hi) + " dB)");
    }
    for (auto& [what, s] : stops)
    {
        RoomSection room;
        room.prepare (fs);
        room.set (s.data()); room.snap();
        const Buf hot = noise (10 * n, 1.0f, 5);
        double loop = 0;
        run (room, hot, hot, [&] (size_t, RoomSection& r) { loop = std::max (loop, (double) std::max (r.loopPeak[0], r.loopPeak[1])); r.loopPeak[0] = r.loopPeak[1] = 0.0f; });
        loop = std::max (loop, (double) std::max (room.loopPeak[0], room.loopPeak[1]));
        check (loop > 0.0 && loop <= 0.5, std::string ("RQ-07 ") + what + ", 10 s of full-scale noise: the loop never above -6 dBFS (its loudest sample " + num (20.0 * std::log10 (loop + 1e-30)) + " dBFS)");
    }
    {   // leaving the stop decays again
        RoomSection room;
        room.prepare (fs);
        const Space s = knobs ({ { kRepeats, 1.0f }, { kDelay, 1.0f }, { kReverb, 0.0f }, { kTime, 0.5f } }), below = knobs ({ { kRepeats, 0.9f }, { kDelay, 1.0f }, { kReverb, 0.0f }, { kTime, 0.5f } });
        room.set (s.data()); room.snap();
        const auto y = run (room, then (tone (n, fs, 220.0, 0.3f), 40 * n), Buf (41 * n, 0.0f), [&] (size_t i, RoomSection& r) { if (i == 11 * n) r.set (below.data()); });
        const double held = energyDb (y.l, 10 * n, 11 * n), later = energyDb (y.l, 40 * n, 41 * n);
        check (held > -40.0 && later < held - 40.0, "RQ-07 the stop left (REPEATS 0.9): it decays again (" + num (held) + " dB held, " + num (later) + " dB 30 s later)");
    }
}

static void noiseGate()      // RQ-08 (RM-08)
{
    std::printf ("RQ-08 the delay's noise follows its input, and silence stays silent\n");
    const double fs = 48000.0;
    const size_t n = (size_t) fs;
    std::mt19937 g (21);
    std::vector<Space> settings = { knobs ({ { kRepeats, 1.0f }, { kDecay, 1.0f }, { kDelay, 1.0f }, { kReverb, 1.0f } }), knobs ({ { kRepeats, 1.0f }, { kAge, 1.0f }, { kDelay, 1.0f } }) };
    for (int k = 0; k < 4; ++k) { Space s; for (auto& v : s) v = (float) (g() % 1000) / 999.0f; settings.push_back (s); }
    int silent = 0;
    for (auto& s : settings)
    {
        const Buf zero (60 * n, 0.0f);
        const auto y = runSettled (fs, s, zero, zero);
        bool all = true;
        for (size_t i = 0; i < y.l.size(); ++i) all = all && y.l[i] == 0.0f && y.r[i] == 0.0f;
        silent += all;
    }
    check (silent == (int) settings.size(), "RQ-08 from silence, silent input, the stops and four random settings: exactly zero for 60 s in " + std::to_string (silent) + " of " + std::to_string (settings.size()));
    const std::pair<const char*, Space> bursts[] = {
        { "REPEATS 0.99, AGE 0", knobs ({ { kRepeats, 0.99f }, { kAge, 0.0f }, { kDelay, 1.0f }, { kReverb, 0.0f } }) },
        { "REPEATS 0.99, AGE 1", knobs ({ { kRepeats, 0.99f }, { kAge, 1.0f }, { kDelay, 1.0f }, { kReverb, 0.0f } }) },
        { "REPEATS at its stop", knobs ({ { kRepeats, 1.0f }, { kDelay, 1.0f }, { kReverb, 0.0f } }) } };
    for (auto& [what, s] : bursts)
    {
        RoomSection room;
        room.prepare (fs);
        room.set (s.data()); room.snap();
        const Buf in = then (noise (2 * n, 0.3f, 9), 70 * n);
        float open = 0;
        double closedAt = -1, quietAt = -1;
        const auto y = run (room, in, in, [&] (size_t i, RoomSection& r)
        {
            if (i < 2 * n) { open = std::max (open, std::min (r.gate[0], r.gate[1])); return; }
            const bool closed = r.gate[0] == 0.0f && r.gate[1] == 0.0f;
            if (! closed) closedAt = -1; else if (closedAt < 0) closedAt = (double) i / fs;
        });
        for (size_t i = 2 * n; i < y.l.size(); ++i)
            if (std::max (std::abs (y.l[i]), std::abs (y.r[i])) >= kMinus90) quietAt = -1; else if (quietAt < 0) quietAt = (double) i / fs;
        check (open > 0.5f, std::string ("RQ-08 ") + what + ": the noise is there while the input is (its gate reached " + num (open, 2) + ")");
        check (closedAt >= 0 && closedAt - 2.0 <= 10.5, std::string ("RQ-08 ") + what + ": the noise is exactly zero " + (closedAt < 0 ? std::string ("never") : num (closedAt - 2.0) + " s") + " after its input stopped, and stays so (at most 10 s)");
        if (s[(size_t) kRepeats] < 1.0f)
            check (quietAt >= 0 && quietAt - 2.0 <= 60.0, std::string ("RQ-08 ") + what + ": below -90 dBFS " + (quietAt < 0 ? std::string ("never") : num (quietAt - 2.0) + " s") + " after the burst (RM-06's 60 s)");
    }
}

static void clearing()      // RQ-09, RQ-10 (RM-09, RM-10, RM-11)
{
    std::printf ("RQ-09 PANIC and a reset; RQ-10 CLEAR\n");
    const double fs = 48000.0;
    const size_t n = (size_t) fs;
    const Space stops = knobs ({ { kRepeats, 1.0f }, { kDecay, 1.0f }, { kDelay, 1.0f }, { kReverb, 1.0f }, { kTime, 0.5f } });
    {
        RoomSection room;
        room.prepare (fs);
        room.set (stops.data()); room.snap();
        const Buf in = then (noise (3 * n, 0.5f, 4), n);
        const auto filled = run (room, in, in);
        check (energyDb (filled.l, 3 * n, 4 * n) > -40.0, "RQ-09 the loops are full at the stops: " + num (energyDb (filled.l, 3 * n, 4 * n)) + " dB after the input stopped");
        room.clear();
        const Buf zero (30 * n, 0.0f);
        const auto after = run (room, zero, zero);
        size_t nonzero = 0;
        for (size_t i = 0; i < after.l.size(); ++i) nonzero += after.l[i] != 0.0f || after.r[i] != 0.0f;
        check (nonzero == 0, "RQ-09 after clear(), silent input: exactly zero for 30 s (" + std::to_string (nonzero) + " samples not)");
        const Buf again = tone (n, fs, 330.0, 0.3f);
        const auto y = run (room, again, again);
        size_t first = 0;
        while (first < y.l.size() && y.l[first] == 0.0f) ++first;
        check (first < (size_t) (0.16 * fs), "RQ-09 and it sounds again with new input, " + num (1000.0 * (double) first / fs) + " ms later (TIME 0.5 is about 110 ms)");
        RoomSection fresh;
        fresh.prepare (fs);
        fresh.set (stops.data()); fresh.snap();
        room.clear();
        const Buf more = then (noise (n, 0.3f, 8), 2 * n);
        const auto a = run (room, more, more), b = run (fresh, more, more);
        check (a.l == b.l && a.r == b.r, "RQ-09 after clear(), ROOM is a new ROOM: identical to a new instance, bit for bit, for 3 s");
    }
    {
        const Space s = knobs ({ { kDelay, 0.5f }, { kReverb, 0.5f }, { kRepeats, 0.9f }, { kDecay, 0.9f } });
        RoomSection room;
        room.prepare (fs);
        room.set (s.data()); room.snap();
        const Buf in = then (noise (2 * n, 0.3f, 6), 11 * n);
        const size_t press = 2 * n + n / 2;
        const auto y = run (room, in, in, [&] (size_t i, RoomSection& r) { if (i == press) r.startClear(); });
        check (energyDb (y.l, 2 * n, press) > -50.0, "RQ-10 a tail is ringing when CLEAR is pressed: " + num (energyDb (y.l, 2 * n, press)) + " dB");
        const size_t by = press + (size_t) (0.05 * fs);
        size_t loud = 0;
        for (size_t i = by; i < y.l.size(); ++i) loud += std::max (std::abs (y.l[i]), std::abs (y.r[i])) >= kMinus90;
        size_t nonzero = 0;
        for (size_t i = by + n / 10; i < y.l.size(); ++i) nonzero += y.l[i] != 0.0f || y.r[i] != 0.0f;
        check (loud == 0 && nonzero == 0, "RQ-10 CLEAR: below -90 dBFS within 50 ms, then exactly zero and nothing returns over 10 s (" + std::to_string (loud) + " samples above, " + std::to_string (nonzero) + " not zero)");
        const Buf t = tone (4 * n, fs, 220.0, 0.25f);
        const auto with = runSettled (fs, knobs ({ { kDelay, 0.0f }, { kReverb, 0.0f } }), t, t, [&] (size_t i, RoomSection& r) { if (i == 2 * n) r.startClear(); });
        const auto without = runSettled (fs, knobs ({ { kDelay, 0.0f }, { kReverb, 0.0f } }), t, t);
        check (with.l == without.l && with.r == without.r, "RQ-10 CLEAR leaves the filtered signal itself untouched (DELAY and REVERB at 0: identical output)");
        const auto wet = runSettled (fs, s, t, t, [&] (size_t i, RoomSection& r) { if (i == 2 * n) r.startClear(); });
        const float own = steepest (t, 0, t.size()), step = steepest (wet.l, 2 * n - n / 10, 2 * n + n / 5);
        check (step <= 3.0f * own, "RQ-10 CLEAR during a tone: no click (steepest step " + num (step, 4) + ", the tone's own " + num (own, 4) + ")");
    }
}

static void smoothControls()      // RQ-05 (RM-05)
{
    std::printf ("RQ-05 every control jumped end to end during a tone\n");
    const double fs = 48000.0;
    const size_t n = (size_t) fs;
    const Buf t = tone (3 * n, fs, 220.0, 0.25f);
    const float own = steepest (t, 0, t.size());
    for (int k = 0; k < kNumSpaceParams; ++k)
    {
        if (k == kTime) continue;      // TIME glides as on tape: a pitch sweep, measured below, not a step
        Space s = knobs ({ { kDelay, 0.5f }, { kReverb, 0.5f } });
        s[(size_t) k] = 0.0f;
        Space up = s;
        up[(size_t) k] = 1.0f;
        if (k == kRepeats || k == kDecay) { s[(size_t) k] = 0.0f; up[(size_t) k] = 0.95f; }
        const auto y = runSettled (fs, s, t, t, [&] (size_t i, RoomSection& r) { if (i == n) r.set (up.data()); if (i == 2 * n) r.set (s.data()); });
        const float step = std::max (steepest (y.l, n - n / 20, n + n / 5), steepest (y.l, 2 * n - n / 20, 2 * n + n / 5));
        check (step <= 3.0f * own, std::string ("RQ-05 ") + spaceParamNames[k] + " 0 to its end and back: no click (steepest step " + num (step, 4) + ", the tone's own " + num (own, 4) + ")");
    }
    Space s = knobs ({ { kDelay, 0.5f }, { kReverb, 0.0f }, { kTime, 0.0f } }), up = s;
    up[(size_t) kTime] = 1.0f;
    const auto y = runSettled (fs, s, t, t, [&] (size_t i, RoomSection& r) { if (i == n) r.set (up.data()); });
    std::printf ("  (TIME 0 to 1 during the tone: its glide's steepest step %.4f, the tone's own %.4f; a tape-like sweep, heard at the audition)\n", steepest (y.l, n, 2 * n), own);
}

// ---- ROOM in the engine ------------------------------------------------------------------------------------------------------
/** The voice alone in the output (MIX 1), so that what ROOM does to it is not diluted by the dry radio. */
static Controls withRoom (int on, const Space& s) { Controls c = played (0, Controls::kPlayedDissolve, Mode::Engine); c.p[kMix] = 1.0f; legacy (c, Controls::kPlayedDissolve, on); c.sp = s; return c; }
static Stereo engineRun (double fs, const Buf& radio, const std::function<void (size_t, Controls&, Engine&)>& at, Controls c, int block = 64)
{
    Engine e;
    e.prepare (fs);
    const Buf local (radio.size(), 0.0f);
    Stereo y { Buf (radio.size()), Buf (radio.size()) };
    for (size_t i = 0; i < radio.size();)
    {
        at (i, c, e);
        const int m = (int) std::min<size_t> ((size_t) block, radio.size() - i);
        e.process (radio.data() + i, radio.data() + i, local.data() + i, y.l.data() + i, y.r.data() + i, m, c);
        i += (size_t) m;
    }
    return y;
}

static void onAndOff()      // RQ-02 (RM-02)
{
    std::printf ("RQ-02 ROOM on and off in the engine\n");
    const double fs = 48000.0;
    const size_t n = (size_t) fs;
    const Buf radio = tone (3 * n, fs, 220.0, 0.3f);
    const Space s = knobs ({ { kDelay, 0.5f }, { kReverb, 0.5f } });
    const auto off = engineRun (fs, radio, [] (size_t, Controls&, Engine&) {}, withRoom (0, s));
    const auto on = engineRun (fs, radio, [] (size_t, Controls&, Engine&) {}, withRoom (1, s));
    Buf diff (on.l.size());
    for (size_t i = 0; i < diff.size(); ++i) diff[i] = on.l[i] - off.l[i];
    check (energyDb (diff, n, 3 * n) > energyDb (off.l, n, 3 * n) - 20.0, "RQ-02 ROOM on is heard: what it changes is " + num (energyDb (diff, n, 3 * n) - energyDb (off.l, n, 3 * n)) + " dB against the output");
    const auto toggled = engineRun (fs, radio, [&] (size_t i, Controls& c, Engine&) { legacy (c, Controls::kPlayedDissolve, i >= n && i < 2 * n ? 1 : 0); }, withRoom (0, s));
    const float own = std::max (steepest (off.l, n / 2, n), steepest (on.l, 3 * n / 2, 2 * n)), step = std::max (steepest (toggled.l, n - 640, n + n / 10), steepest (toggled.l, 2 * n - 640, 2 * n + n / 10));
    check (step <= 1.5f * own, "RQ-02 switched on and off during a tone: no step above the tone's own (" + num (step, 4) + ", without switching " + num (own, 4) + ")");
    // the old tails never return: a hold, the voice gone (DRY, nothing on the radio), ROOM off, then on again: from then on,
    // exactly what a ROOM that was never on plays (the engine's own output is not silent in DRY, so this compares, not counts zeros)
    const Space hold = knobs ({ { kRepeats, 1.0f }, { kDelay, 1.0f }, { kReverb, 1.0f }, { kDecay, 1.0f }, { kTime, 0.5f } });
    const Buf burst = then (tone (n, fs, 220.0, 0.3f), 5 * n);
    const auto y = engineRun (fs, burst, [&] (size_t i, Controls& c, Engine&) { c.mode = i < n ? Mode::Engine : Mode::Dry; legacy (c, Controls::kPlayedDissolve, i < 3 * n / 2 || i >= 2 * n ? 1 : 0); }, withRoom (1, hold));
    const auto never = engineRun (fs, burst, [&] (size_t i, Controls& c, Engine&) { c.mode = i < n ? Mode::Engine : Mode::Dry; legacy (c, Controls::kPlayedDissolve, i >= 2 * n ? 1 : 0); }, withRoom (0, hold));
    check (energyDb (y.l, 5 * n / 4, 3 * n / 2) > energyDb (never.l, 5 * n / 4, 3 * n / 2) + 20.0, "RQ-02 the hold sounds on with the voice gone: " + num (energyDb (y.l, 5 * n / 4, 3 * n / 2)) + " dB, without ROOM " + num (energyDb (never.l, 5 * n / 4, 3 * n / 2)) + " dB");
    size_t differ = 0;
    for (size_t i = 2 * n; i < y.l.size(); ++i) differ += y.l[i] != never.l[i] || y.r[i] != never.r[i];
    check (differ == 0, "RQ-02 ROOM off, then on again: what it held is gone; identical to a ROOM never on, for 4 s (" + std::to_string (differ) + " samples differ)");
}

static void enginePanic()      // RQ-09 in the engine
{
    std::printf ("RQ-09 PANIC in the engine silences ROOM\n");
    const double fs = 48000.0;
    const size_t n = (size_t) fs;
    const Space hold = knobs ({ { kRepeats, 1.0f }, { kDelay, 1.0f }, { kReverb, 1.0f }, { kDecay, 1.0f }, { kTime, 0.5f } });
    const Buf burst = then (tone (n, fs, 220.0, 0.3f), 5 * n);
    for (int block : { 64, 1, 511 })
    {
        const auto y = engineRun (fs, burst, [&] (size_t i, Controls& c, Engine& e) { c.mode = i < n ? Mode::Engine : Mode::Dry; if (i <= 2 * n && i + (size_t) block > 2 * n) e.panic(); }, withRoom (1, hold), block);
        const size_t from = (2 * n + (size_t) block - 1) / (size_t) block * (size_t) block;
        size_t nonzero = 0;
        for (size_t i = from; i < y.l.size(); ++i) nonzero += y.l[i] != 0.0f || y.r[i] != 0.0f;
        check (energyDb (y.l, 3 * n / 2, 2 * n) > -50.0 && nonzero == 0, "RQ-09 blocks of " + std::to_string (block) + ": ROOM holding (" + num (energyDb (y.l, 3 * n / 2, 2 * n)) + " dB), then PANIC: exactly zero from its block for 4 s (" + std::to_string (nonzero) + " samples not)");
    }
}

/** Blocks of at most `block`, cut where `next` says something is due (a host's sample-accurate automation). */
static void cables()      // RQ-13 (RM-15): a cable into each of ROOM's inputs moves its control, and only that one
{
    std::printf ("RQ-13 a cable into each space.* input moves its control\n");
    const double fs = 48000.0;
    const Buf silence ((size_t) (fs / 2), 0.0f);
    for (const float couple : { 0.5f, 0.0f })      // the patch field's rule: COUPLE is the master depth of every cable
    {
        int moved = 0;
        for (int i = 0; i < kNumSpaceParams; ++i)
        {
            Space s;
            s.fill (0.2f);
            Controls c = withRoom (1, s);
            c.p[kCouple] = couple;
            c.room = { 0.5f, 0.0f, 0.0f };      // the microphone's LEVEL at 0.5
            Graph g = legacyDefault();
            const bool patched = g.connect (kRoomLevelOut, kFirstSpaceIn + i, 0.6f) == ConnectError::None;
            legacy (c, Controls::kPlayedDissolve, 1, g);
            Engine e;
            e.prepare (fs);
            Stereo y { Buf (silence.size()), Buf (silence.size()) };
            e.process (silence.data(), silence.data(), silence.data(), y.l.data(), y.r.data(), (int) silence.size(), c);
            bool ok = patched;
            for (int j = 0; j < kNumSpaceParams; ++j) ok = ok && std::abs (e.roomSection.target[j] - (j == i ? 0.2f + 0.6f * couple * 0.5f : 0.2f)) < 0.005f;
            moved += ok;
        }
        check (moved == kNumSpaceParams, std::string ("RQ-13 COUPLE ") + (couple > 0.0f ? "0.5" : "0") + ": " + std::to_string (moved) + " of " + std::to_string (kNumSpaceParams) + " inputs are the knob plus COUPLE x depth x source, the others untouched");
    }
}

static Stereo engineScripted (Engine& e, const Buf& radio, int block, const std::function<size_t (size_t, Controls&, Engine&)>& next)
{
    Stereo y { Buf (radio.size()), Buf (radio.size()) };
    const Buf local (radio.size(), 0.0f);
    Controls c = withRoom (1, spaceDefaults());
    for (size_t at = 0; at < radio.size();)
    {
        const size_t due = std::min (radio.size(), next (at, c, e));
        while (at < due)
        {
            const int m = (int) std::min<size_t> ((size_t) block, due - at);
            e.process (radio.data() + at, radio.data() + at, local.data() + at, y.l.data() + at, y.r.data() + at, m, c);
            at += (size_t) m;
        }
    }
    return y;
}
static std::function<size_t (size_t, Controls&, Engine&)> roomScript (unsigned seed)
{
    auto g = std::make_shared<std::mt19937> (seed);
    auto pending = std::make_shared<size_t> (0);
    return [g, pending] (size_t at, Controls& c, Engine& e) -> size_t
    {
        if (at == *pending)
        {
            auto u = [&] { return (float) ((*g)() % 1000) / 999.0f; };
            const unsigned what = (*g)() % 8;
            if (what < 4) c.sp[(*g)() % kNumSpaceParams] = u();
            else if (what == 4) c.p[(*g)() % kNumParams] = u();
            else if (what == 5) ++c.spaceClear;
            else if (what == 6) legacy (c, Controls::kPlayedDissolve, (*g)() % 4 != 0 ? 1 : 0);      // (engineScripted's controls: withRoom)
            else if ((*g)() % 3 == 0) e.panic();
            c.p[kMix] = std::max (0.5f, c.p[kMix]); c.p[kLevel] = std::max (0.35f, c.p[kLevel]);
            *pending += 101 + (*g)() % 4000;
        }
        return *pending;
    };
}

static void invariance()      // RQ-16 (RM-19), RQ-11's allocation part
{
    std::printf ("RQ-16 ROOM on: host blocks, and two instances on two threads\n");
    for (double fs : { 44100.0, 96000.0 })
    {
        const size_t n = (size_t) (fs * 3.0);
        Buf radio (n);
        TestSource src; src.prepare (fs);
        for (auto& v : radio) v = 1.6f * src.next();
        Stereo ref;
        for (int block : { 64, 1, 16, 24, 511, 1024 })
        {
            Engine e;
            e.prepare (fs);
            const auto y = engineScripted (e, radio, block, roomScript (31));
            size_t differ = 0;
            if (block == 64) { ref = y; check (energyDb (y.l, 0, n) > -60.0, std::to_string ((int) fs) + " Hz: it sounds"); continue; }
            for (size_t i = 0; i < n; ++i) differ += y.l[i] != ref.l[i] || y.r[i] != ref.r[i];
            check (differ == 0, "RQ-16 " + std::to_string ((int) fs) + " Hz, blocks of " + std::to_string (block) + ": " + std::to_string (differ) + " samples differ from blocks of 64");
        }
        Stereo a, b;
        std::thread t1 ([&] { Engine e; e.prepare (fs); a = engineScripted (e, radio, 64, roomScript (31)); }), t2 ([&] { Engine e; e.prepare (fs); b = engineScripted (e, radio, 64, roomScript (31)); });
        t1.join(); t2.join();
        check (a.l == ref.l && a.r == ref.r && b.l == ref.l && b.r == ref.r, "RQ-16 " + std::to_string ((int) fs) + " Hz: two instances on two threads, each identical to one alone");
    }
    std::printf ("RQ-11 no allocation with ROOM on, on a thread that has never run the engine\n");
    for (double fs : { 44100.0, 192000.0 })
    {
        auto e = std::make_unique<Engine>();
        e->prepare (fs);
        const Buf x = noise (64, 0.4f, 5);
        int during = -1;
        std::thread t ([&]
        {
            Buf l (64), r (64);
            Controls c = withRoom (1, spaceDefaults());
            watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
            for (int k = 0; k < 3000; ++k)
            {
                c.sp[(size_t) (k % kNumSpaceParams)] = (float) (k % 17) / 16.0f;
                if (k % 300 == 0) ++c.spaceClear;
                legacy (c, Controls::kPlayedDissolve, (k / 500) % 4 != 3 ? 1 : 0);
                e->process (x.data(), x.data(), x.data(), l.data(), r.data(), 64, c);
                if (k % 700 == 699) e->panic();
            }
            malloc_logger = nullptr; during = allocs.load();
        });
        t.join();
        check (during == 0, "RQ-11 " + std::to_string ((int) fs) + " Hz: " + std::to_string (during) + " allocations in 3000 blocks with every control moving, CLEAR, on/off and PANIC");
        check (e->roomMemoryBytes() > 0, "RQ-11 " + std::to_string ((int) fs) + " Hz: ROOM's memory, allocated in prepare: " + std::to_string (e->roomMemoryBytes() / 1024) + " KiB");
    }
}

/** RQ-18, the audition's level match (docs/p1/ROOM.md, section 6): ROOM on at its provisional defaults against ROOM off, the
    engine as played (each model, DISSOLVE half and half, every knob at its default), 20 s of a broadcast-like programme (RP-21's)
    and of tuner static; the output's power, both channels, from 2 s to 20 s. Within 1.0 dB, each case. */
static void levels()
{
    const double fs = 48000.0;
    const size_t n = (size_t) (fs * 20.0);
    Buf programme (n);
    {
        std::mt19937 g (101);
        std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        float lp = 0, env = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double t = (double) i / fs;
            const float gate = std::fmod (t, 0.45) < 0.28 ? 1.0f : 0.0f;
            env += (gate > env ? 0.004f : 0.0006f) * (gate - env);
            lp += 0.2f * (u (g) - lp);
            programme[i] = env * (0.3f * (float) std::sin (2.0 * 3.14159265358979 * 110.0 * t) + 0.4f * lp);
        }
    }
    const Buf silence (n, 0.0f);
    for (int model = 0; model < kNumModels; ++model)
        for (int source = 0; source < 2; ++source)
        {
            double db[2];
            for (int on = 0; on < 2; ++on)
            {
                Controls c = played (model, Controls::kPlayedDissolve, Mode::Engine);
                c.gap = source == 1 ? 1.0f : 0.0f;
                legacy (c, Controls::kPlayedDissolve, on); c.sp = spaceDefaults();
                const auto y = engineRun (fs, source == 0 ? programme : silence, [] (size_t, Controls&, Engine&) {}, c);
                db[on] = 0.5 * (std::pow (10.0, energyDb (y.l, (size_t) (2 * fs), n) / 10.0) + std::pow (10.0, energyDb (y.r, (size_t) (2 * fs), n) / 10.0));
                db[on] = 10.0 * std::log10 (db[on] + 1e-30);
            }
            check (std::abs (db[1] - db[0]) <= 1.0, std::string ("RQ-18 ") + modelNames[model] + ", " + (source == 0 ? "broadcast-like" : "tuner static") + ": ROOM on at its defaults " + num (db[1]) + " dBFS, off " + num (db[0]) + " (" + num (db[1] - db[0], 2) + " dB; within 1.0)");
        }
}

/** RQ-11's choice of "heaviest" (RM-13), offline and reported only: the engine's time per 32-sample block at 96 kHz with ROOM
    off, at its defaults, at the stops (every control at 1), just below them (REPEATS and DECAY 0.999, the rest at 1) and with
    every control moving. */
static void cost()
{
    const double fs = 96000.0;
    const Buf radio = noise ((size_t) (fs * 20.0), 0.3f, 5);
    Space ones; ones.fill (1.0f);
    Space below = ones; below[(size_t) kRepeats] = below[(size_t) kDecay] = 0.999f;
    const std::pair<const char*, Controls> cases[] = { { "ROOM off", withRoom (0, spaceDefaults()) }, { "ROOM on, defaults", withRoom (1, spaceDefaults()) },
                                                       { "ROOM on, every control at 1 (the stops)", withRoom (1, ones) }, { "ROOM on, at 1 but REPEATS and DECAY 0.999", withRoom (1, below) },
                                                       { "ROOM on, every control moving (a new value every 10 ms)", withRoom (1, spaceDefaults()) } };
    for (const auto& [what, c] : cases)
    {
        const bool moving = std::string (what).find ("moving") != std::string::npos;
        double best = 1.0e30;
        for (int round = 0; round < 3; ++round)
        {
            std::mt19937 g (9);
            const auto t0 = std::chrono::steady_clock::now();
            engineRun (fs, radio, [&] (size_t i, Controls& k, Engine&) { if (moving && i % 960 == 0) for (auto& v : k.sp) v = (float) (g() % 1001) / 1000.0f; }, c, 32);
            best = std::min (best, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count());
        }
        std::printf ("  report  RQ-11 96 kHz / 32: %s: %.2f us per block, the best of 3 (period %.1f us)\n", what, best / (double) (radio.size() / 32), 32.0e6 / fs);
    }
}

int main (int argc, char** argv)
{
    if (argc > 1 && std::string (argv[1]) == "--cost") { cost(); return 0; }
    if (argc > 3 && std::string (argv[1]) == "--dump") return dump (argv[2], argv[3]) == 0 ? 0 : 1;
    const bool print = argc > 1 && std::string (argv[1]) == "--print-digests";
    roomOffIsTheBaseline (print);
    if (print) return 0;
    stereo();
    bounds();
    smoothControls();
    decays();
    holds();
    noiseGate();
    clearing();
    onAndOff();
    enginePanic();
    cables();
    invariance();
    levels();
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

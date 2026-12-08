// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// WILDBAND voice lab (docs/p0/VOICE-RESEARCH.md): renders every candidate voice over the same synthesized fixtures,
// with a WORLD cable connected and pulled, level-matched, into WAV files for quick A/B listening, and prints a table
// of cost, memory, level and how much WORLD changed the result.
//
//   wildband_voice_lab [output-directory] [voice]  (default: voice-lab, every voice; a voice: only the voices whose name begins with it)
//
// Fixtures are generated here; there are no recordings. The WORLD track is a SCRIPTED STAND-IN for a room, not a
// measurement. Candidates from other repositories are compiled from their own checkout when CMake is given
// -DTAPESTRY_DIR (Wyrd, Drift) and -DRACK_SDK_DIR (Korupt); none of their code is in this repository.
// The output is research material for listening on this machine: it is written to the build tree and not committed.
#include "../src/Engine.h"
#include "../tests/DemoPatches.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <sys/stat.h>

#if WILDBAND_LAB_TAPESTRY
 #include "dsp/drif-dsp.h"
 #include "dsp/wyrd-dsp.h"
#endif
#if WILDBAND_LAB_RACK
 #include "dsp/korupt-dsp.h"
#endif

using namespace wildband;

namespace
{
constexpr double fs = 48000.0;
constexpr int seconds = 12;
constexpr size_t N = (size_t) (fs * seconds);
constexpr double kTarget = 0.0708, kSilent = 0.000316;      // -23 dBFS RMS; below -70 dBFS a render counts as silent
using Buf = std::vector<float>;
struct Stereo { Buf l, r; };

uint32_t seed = 12345u;
float rnd() { seed = seed * 1664525u + 1013904223u; return (float) (int32_t) seed * (1.0f / 2147483648.0f); }
float rnd01() { return 0.5f * (rnd() + 1.0f); }

struct Band   // two-pole band-pass (TPT state-variable)
{
    float s1 = 0, s2 = 0;
    float operator() (float x, float hz, float q) { const float g = std::tan (kPi * hz / (float) fs), k = 1.0f / q, a1 = 1.0f / (1.0f + g * (g + k)); const float v1 = a1 * (s1 + g * (x - s2)), v2 = s2 + g * v1; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; return v1 * k; }
};

// ---- fixtures -------------------------------------------------------------------------------------------------------
Buf speechLike()   // a formant voice saying nothing: syllables, vowels that move, pauses, a few noisy consonants
{
    static const float vowels[5][3] = { { 730, 1090, 2440 }, { 270, 2290, 3010 }, { 300, 870, 2240 }, { 530, 1840, 2480 }, { 570, 840, 2410 } };
    Buf x (N);
    Band f[3], hiss;
    float phase = 0, env = 0, target = 0, formant[3] = { 500, 1500, 2500 };
    int until = 0, vowel = 0, syllablesLeft = 0;
    bool consonant = false;
    seed = 7;
    for (size_t i = 0; i < N; ++i)
    {
        if ((int) i >= until)
        {
            if (syllablesLeft > 0) { --syllablesLeft; vowel = (int) (rnd01() * 4.99f); target = 0.6f + 0.4f * rnd01(); consonant = rnd01() < 0.35f; until = (int) i + (int) (fs * (0.12 + 0.14 * rnd01())); }
            else { syllablesLeft = 3 + (int) (rnd01() * 4); target = 0.0f; until = (int) i + (int) (fs * (0.3 + 0.6 * rnd01())); }
        }
        env += (target > env ? 0.002f : 0.0006f) * (target - env);
        const float f0 = 118.0f + 14.0f * std::sin (2 * kPi * 0.31f * (float) i / (float) fs) + 3.0f * std::sin (2 * kPi * 5.2f * (float) i / (float) fs);
        phase += f0 / (float) fs; if (phase >= 1) phase -= 1;
        const float glottal = 2.0f * phase - 1.0f - 0.6f * (phase < 0.1f ? 1.0f : 0.0f);
        float y = 0;
        for (int k = 0; k < 3; ++k) { formant[k] += 0.0015f * (vowels[vowel][k] - formant[k]); y += f[k] (glottal, formant[k], 9.0f) * (k == 0 ? 1.0f : k == 1 ? 0.6f : 0.3f); }
        const float burst = consonant && until - (int) i > (int) (fs * 0.09) ? hiss (rnd(), 4200.0f, 1.2f) * 0.5f : 0.0f;
        x[i] = 0.5f * env * y + env * burst;
    }
    return x;
}

Buf percussion()   // kick, snare and hat at 110 bpm
{
    Buf x (N, 0.0f);
    const double beat = 60.0 / 110.0;
    seed = 11;
    Band hat;
    for (size_t i = 0; i < N; ++i)
    {
        const double t = (double) i / fs, inBar = std::fmod (t, beat * 4), step = std::fmod (t, beat / 2);
        float y = 0;
        for (double k : { 0.0, beat * 2.5 }) { const double d = inBar - k; if (d >= 0 && d < 0.25) y += 0.9f * (float) (std::exp (-d * 18) * std::sin (2 * kPi * (45 * d + 75 / 30.0 * (1 - std::exp (-d * 30))))); }
        for (double k : { beat, beat * 3 }) { const double d = inBar - k; if (d >= 0 && d < 0.18) y += (float) std::exp (-d * 28) * (0.5f * rnd() + 0.35f * (float) std::sin (2 * kPi * 190 * d)); }
        if (step < 0.04) y += 0.25f * (float) std::exp (-step * 110) * hat (rnd(), 8000.0f, 0.8f);
        x[i] = 0.7f * y;
    }
    return x;
}

Buf music()   // Am - F - C - G: a soft pad and a plucked arpeggio
{
    static const float chords[4][3] = { { 220.0f, 261.63f, 329.63f }, { 174.61f, 220.0f, 261.63f }, { 261.63f, 329.63f, 392.0f }, { 196.0f, 246.94f, 293.66f } };
    Buf x (N);
    float ph[3] = {}, lp = 0, pluckPhase = 0;
    for (size_t i = 0; i < N; ++i)
    {
        const double t = (double) i / fs;
        const int chord = (int) (t / 1.5) % 4, note = (int) (t / 0.1875) % 3;
        float pad = 0;
        for (int k = 0; k < 3; ++k) { ph[k] += chords[chord][k] / (float) fs; if (ph[k] >= 1) ph[k] -= 1; pad += 2 * ph[k] - 1; }
        lp += 0.06f * (pad / 3 - lp);
        const double d = std::fmod (t, 0.1875);
        pluckPhase += 2.0f * chords[chord][note] / (float) fs; if (pluckPhase >= 1) pluckPhase -= 1;
        const float pluck = (float) std::exp (-d * 14) * (4.0f * std::abs (pluckPhase - 0.5f) - 1.0f);
        x[i] = 0.45f * lp + 0.35f * pluck;
    }
    return x;
}

Buf staticNoise() { StaticSource s; s.prepare (fs); Buf x (N); for (auto& v : x) v = 0.5f * s.next(); return x; }

/** SCRIPTED STAND-IN for a room: irregular bursts of activity over a slow swell. Not a measurement of anything. */
std::vector<EnvFrame> scriptedWorld()
{
    std::vector<EnvFrame> w (N / 64 + 1);
    seed = 23;
    float activity = 0;
    int next = 40;
    for (size_t k = 0; k < w.size(); ++k)
    {
        const double t = (double) k * 64 / fs;
        if ((int) k >= next) { activity = 0.6f + 0.4f * rnd01(); next = (int) k + (int) ((0.25 + 1.4 * rnd01()) * fs / 64); }
        activity *= 0.94f;
        w[k] = { (float) (0.15 + 0.65 * (0.5 - 0.5 * std::cos (2 * kPi * t / 12.0)) + 0.1 * std::sin (2 * kPi * 0.7 * t)), activity, 0.3f };
    }
    return w;
}

// ---- measuring and writing ------------------------------------------------------------------------------------------
double rms (const Stereo& s) { double a = 0; for (size_t i = 0; i < s.l.size(); ++i) a += (double) s.l[i] * s.l[i] + (double) s.r[i] * s.r[i]; return std::sqrt (a / (2.0 * (double) s.l.size())); }
float peak (const Stereo& s) { float p = 0; for (size_t i = 0; i < s.l.size(); ++i) p = std::max (p, std::max (std::abs (s.l[i]), std::abs (s.r[i]))); return p; }
bool finite (const Stereo& s) { for (size_t i = 0; i < s.l.size(); ++i) if (! std::isfinite (s.l[i]) || ! std::isfinite (s.r[i])) return false; return true; }

void writeWav (const std::string& path, const Stereo& s)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) return;
    const uint32_t bytes = (uint32_t) (s.l.size() * 4), rate = (uint32_t) fs, byteRate = rate * 4, riff = 36 + bytes, fmtSize = 16;
    const uint16_t pcm = 1, channels = 2, align = 4, bits = 16;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riff, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f); std::fwrite (&fmtSize, 4, 1, f);
    std::fwrite (&pcm, 2, 1, f); std::fwrite (&channels, 2, 1, f); std::fwrite (&rate, 4, 1, f); std::fwrite (&byteRate, 4, 1, f); std::fwrite (&align, 2, 1, f); std::fwrite (&bits, 2, 1, f);
    std::fwrite ("data", 1, 4, f); std::fwrite (&bytes, 4, 1, f);
    for (size_t i = 0; i < s.l.size(); ++i) for (float v : { s.l[i], s.r[i] }) { const int16_t q = (int16_t) std::lrint (32767.0f * std::min (1.0f, std::max (-1.0f, v))); std::fwrite (&q, 2, 1, f); }
    std::fclose (f);
}

// ---- voices ---------------------------------------------------------------------------------------------------------
struct Voice { std::string name, origin, note; size_t memory; std::function<Stereo (const Buf&, const std::vector<EnvFrame>*)> render; };

/** The instrument's engine in one of its modes, with a model and a place for DISSOLVE. WORLD: ROOM LEVEL -> FEEDBACK and ROOM HITS -> STRIKE. */
Stereo engineRender (const Buf& x, const std::vector<EnvFrame>* world, Mode mode, int model = 0, int dissolve = 0, int stereo = 0, float driftFrom = -1.0f, float driftTo = -1.0f)
{
    Engine e;
    e.prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.p[kMix] = 1.0f; c.p[kLevel] = 0.7071f; c.p[kCouple] = 0.8f; c.p[kFeedback] = 0.62f;      // the voice alone, at unity level
    c.mode = mode; c.model = model; c.stereo = stereo;
    if (driftFrom >= 0.0f) { c.p[kShape] = 0.8f; c.p[kDrift] = driftFrom; c.p[kCouple] = 0.0f; }      // the modal centre (R6): the silent place is widest with SHAPE high
    Graph g;
    g.connect (kRadioAudioOut, kResAudioIn);
    g.connect (kRoomLevelOut, kResFeedbackIn);
    g.connect (kRoomActivityOut, kResExciteIn);
    Legacy L { g };      // A51: the old voice's normals and DISSOLVE's place, as cables (Migrate.h)
    L.dissolve = dissolve;
    apply (migrate (L), c);
    Stereo out { Buf (N), Buf (N) };
    const Buf local (64, 0.0f);
    for (size_t at = 0; at + 64 <= N; at += 64)
    {
        c.room = world != nullptr ? (*world)[at / 64] : EnvFrame {};
        if (driftFrom >= 0.0f) c.p[kDrift] = driftFrom + (driftTo - driftFrom) * (float) at / (float) N;
        e.process (x.data() + at, x.data() + at, local.data(), out.l.data() + at, out.r.data() + at, 64, c);
    }
    return out;
}

#if WILDBAND_LAB_TAPESTRY
Stereo wyrdRender (const Buf& x, const std::vector<EnvFrame>* world)   // Wyrd's time/filter delay, as written, wet only; WORLD: level -> decay
{
    auto delay = std::make_unique<shortwav::wyrd::TimeFilterExperiment>();
    Stereo out { Buf (N), Buf (N) };
    for (size_t i = 0; i < N; ++i)
    {
        const float level = world != nullptr ? (*world)[i / 64].level : 0.0f;
        const auto r = delay->process (x[i] * 5.0f, 0.0f, 0.42f, 0.0f, std::min (1.0f, 0.45f + 0.45f * level), 0.55f, 0.3f, (float) fs);   // Rack levels: +/-5 V
        out.l[i] = out.r[i] = 0.2f * r.wet;                                   // wet only, like every other voice here (Rack +/-5 V -> +/-1)
    }
    return out;
}

/** Drift is a control source, not a voice: the resonator with its PITCH and TONE inputs driven by `source`. This is
    INTERNAL modulation; it travels on the engine's ROOM LEVEL wire here only because that is the lab's one free
    control wire, and it is never reported as WORLD. */
Stereo modulatedResonator (const Buf& x, int source)
{
    Engine e;
    e.prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.p[kMix] = 1.0f; c.p[kLevel] = 0.7071f; c.p[kCouple] = 0.8f; c.p[kFeedback] = 0.62f; c.p[kDrift] = 0.0f;
    Graph g;
    g.connect (kRadioAudioOut, kResAudioIn);
    g.connect (kRoomLevelOut, kResPitchIn);
    g.connect (kRoomLevelOut, kResDampIn);
    apply (migrate (Legacy { g }), c);      // A51: the old voice's normals, as cables (Migrate.h)
    shortwav::drift::DriftCoreProcessor drift;
    shortwav::drift::Controls dc;
    Stereo out { Buf (N), Buf (N) };
    const Buf local (64, 0.0f);
    float value = 0.5f;
    for (size_t at = 0; at + 64 <= N; at += 64)
    {
        if (source == 1) for (int i = 0; i < 64; ++i) value = 0.5f + 0.1f * drift.process ({ 1.0f / (float) fs, 0.0f, false }, dc).outputVolts;   // +/-5 V -> 0..1
        if (source == 2) value = 0.5f + 0.5f * std::sin (2 * kPi * 0.21f * (float) at / (float) fs);
        c.room = { source == 0 ? 0.0f : value, 0.0f, 0.0f };
        e.process (x.data() + at, x.data() + at, local.data(), out.l.data() + at, out.r.data() + at, 64, c);
    }
    return out;
}
#endif

#if WILDBAND_LAB_RACK
struct KoruptStats { double lock = 0, tracking = 0, glitch = 0; };
KoruptStats lastKorupt;
// Korupt as written, driven the way its own module drives it (input at Rack full scale, Schmitt trigger at +/-0.18).
// WORLD: room level -> oscillator mix. (Room activity -> RATE was tried first and changed nothing in the output.)
Stereo koruptRender (const Buf& x, const std::vector<EnvFrame>* world)
{
    ShortwavDSP::KoruptInputStage stage;
    ShortwavDSP::KoruptDSP dsp;
    stage.setSampleRate ((float) fs); stage.reset();
    dsp.setSampleRate ((float) fs); dsp.reset();
    ShortwavDSP::KoruptParams p;
    Stereo out { Buf (N), Buf (N) };
    bool high = false;
    lastKorupt = {};
    for (size_t i = 0; i < N; ++i)
    {
        p.oscillatorMix = world != nullptr ? std::min (1.0f, 0.15f + (*world)[i / 64].level) : 0.7f;
        const auto conditioned = stage.process (x[i]);
        bool rising = false;                                                  // the module wrapper's Schmitt trigger, +/-0.18
        if (! high && conditioned.comparator >= 0.18f) { high = true; rising = true; }
        else if (high && conditioned.comparator <= -0.18f) high = false;
        const auto r = dsp.process (conditioned.audio, rising, high, p);
        out.l[i] = out.r[i] = r.mixed;
        lastKorupt.lock += r.lock; lastKorupt.tracking += r.tracking; lastKorupt.glitch += r.glitch;
    }
    lastKorupt.lock /= N; lastKorupt.tracking /= N; lastKorupt.glitch /= N;
    return out;
}
#endif
/** KORUPT's port (src/Korupt.h, docs/p1/KORUPT.md), driven as koruptRender drives the original: the same input, Schmitt trigger and WORLD (room level ->
    oscillator mix), so that its as-written renders can be set beside the original's (korupt-unverified/) and its corrected ones beside both. */
Stereo koruptPortRender (const Buf& x, const std::vector<EnvFrame>* world, korupt::Corrections k)
{
    korupt::Channel c;
    c.prepare ((float) fs);
    c.corrections = k;
    c.reset();
    Stereo out { Buf (N), Buf (N) };
    for (size_t i = 0; i < N; ++i)
    {
        c.params.oscillatorMix = world != nullptr ? std::min (1.0f, 0.15f + (*world)[i / 64].level) : 0.7f;
        out.l[i] = out.r[i] = c.process (x[i]).mixed;
    }
    return out;
}
/** The port as written with this lab's own trigger in front of its core instead of the module's: it starts low, so a signal already above +0.18 at the
    first sample is an edge (the module's first crossing only sets its state). That is how koruptRender drove the original for korupt-unverified/; driven
    so, the port reproduces those renders (docs/p1/evidence/korupt-reference-renders.txt). A check, not a voice to listen to. */
Stereo koruptPortLabTrigger (const Buf& x, const std::vector<EnvFrame>* world)
{
    korupt::InputStage stage;
    korupt::Core core;
    stage.setSampleRate ((float) fs); stage.reset();
    core.setSampleRate ((float) fs); core.reset();
    korupt::Params p;
    Stereo out { Buf (N), Buf (N) };
    bool high = false;
    for (size_t i = 0; i < N; ++i)
    {
        p.oscillatorMix = world != nullptr ? std::min (1.0f, 0.15f + (*world)[i / 64].level) : 0.7f;
        const auto conditioned = stage.process (x[i]);
        bool rising = false;
        if (! high && conditioned.comparator >= 0.18f) { high = true; rising = true; }
        else if (high && conditioned.comparator <= -0.18f) high = false;
        out.l[i] = out.r[i] = core.process (conditioned.audio, rising, high, p).mixed;
    }
    return out;
}

// ---- korupt-ab: ORIGINAL against corrected in the instrument, matched by loudness (docs/p1/KORUPT.md, section 9) -------
struct Biquad { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0; double operator() (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
constexpr size_t kBlock = (size_t) (0.4 * fs), kStep = (size_t) (0.1 * fs);      // BS.1770-4: 400 ms blocks, 75 % overlap
/** Per block, the sum over both channels of the K-weighted mean square (the standard's tabulated 48 kHz coefficients). */
std::vector<double> kPowers (const Stereo& s)
{
    std::vector<double> sq (s.l.size(), 0.0), z;
    for (const Buf* ch : { &s.l, &s.r })
    {
        Biquad shelf { 1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585 };
        Biquad high { 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621 };
        for (size_t i = 0; i < sq.size(); ++i) { const double y = high (shelf ((*ch)[i])); sq[i] += y * y; }
    }
    for (size_t at = 0; at + kBlock <= sq.size(); at += kStep) { double e = 0; for (size_t i = at; i < at + kBlock; ++i) e += sq[i]; z.push_back (e / (double) kBlock); }
    return z;
}
/** Gated integrated loudness, LUFS: absolute gate -70, relative gate -10 LU; only the blocks `keep` marks, if given. */
double lufs (const std::vector<double>& z, const std::vector<bool>* keep = nullptr)
{
    const auto L = [] (double p) { return -0.691 + 10.0 * std::log10 (p + 1e-300); };
    double sum = 0, gate = -70.0;
    for (int pass = 0; pass < 2; ++pass)
    {
        sum = 0;
        size_t count = 0;
        for (size_t j = 0; j < z.size(); ++j) if ((keep == nullptr || (*keep)[j]) && L (z[j]) > -70.0 && L (z[j]) > gate) { sum += z[j]; ++count; }
        if (count == 0) return -HUGE_VAL;
        sum /= (double) count;
        gate = L (sum) - 10.0;
    }
    return -0.691 + 10.0 * std::log10 (sum);
}
/** The blocks where the input itself is active: its plain mean square above -50 dBFS. */
std::vector<bool> activeBlocks (const Buf& x)
{
    std::vector<bool> a;
    for (size_t at = 0; at + kBlock <= x.size(); at += kStep) { double e = 0; for (size_t i = at; i < at + kBlock; ++i) e += (double) x[i] * x[i]; a.push_back (10.0 * std::log10 (e / (double) kBlock + 1e-30) > -50.0); }
    return a;
}
Stereo readWav16 (const std::string& path)      // what writeWav writes: 44-byte header, 16-bit stereo
{
    Stereo s;
    FILE* f = std::fopen (path.c_str(), "rb");
    if (f == nullptr) return s;
    std::fseek (f, 44, SEEK_SET);
    int16_t q[2];
    while (std::fread (q, 2, 2, f) == 2) { s.l.push_back ((float) q[0] / 32767.0f); s.r.push_back ((float) q[1] / 32767.0f); }
    std::fclose (f);
    return s;
}
/** The meter, before any figure is used: a 997 Hz sine at full scale in one channel -3.01; at -23 dBFS in both -23.0; then
    with 10 s of silence after it. Appends the check to `report`; true if it passes. */
bool meterCheck (std::string& report)
{
    const auto tone = [] (double seconds, double amplitude, bool both, double silence)
    {
        Stereo s { Buf ((size_t) (fs * (seconds + silence)), 0.0f), Buf ((size_t) (fs * (seconds + silence)), 0.0f) };
        for (size_t i = 0; i < (size_t) (fs * seconds); ++i) { const float v = (float) (amplitude * std::sin (2.0 * M_PI * 997.0 * (double) i / fs)); s.l[i] = v; if (both) s.r[i] = v; }
        return s;
    };
    const double m1 = lufs (kPowers (tone (10, 1.0, false, 0))), m2 = lufs (kPowers (tone (10, std::pow (10.0, -23.0 / 20.0), true, 0))), m3 = lufs (kPowers (tone (10, std::pow (10.0, -23.0 / 20.0), true, 10)));
    // with silence after it, the three blocks across the tone's end hold 3/4, 1/2 and 1/4 of it and pass both gates:
    // 97 full blocks and those three, -23 + 10 log10 (98.5 / 100) = -23.07; without the gate (197 blocks), -26.0
    const double m3expected = -23.0 + 10.0 * std::log10 (98.5 / 100.0);
    const bool meterOk = std::abs (m1 + 3.01) <= 0.05 && std::abs (m2 + 23.0) <= 0.05 && std::abs (m3 - m3expected) <= 0.05;
    char line[1024];
    std::snprintf (line, sizeof (line), "- 997 Hz, full scale, one channel: %.3f LKFS (expected -3.01)\n- 997 Hz, -23 dBFS, both channels: %.3f (expected -23.0)\n- the same, then 10 s of silence: %.3f (expected %.3f: the blocks across the tone's end; -26.0 without the gate)\n- **%s** (each within 0.05 LU)\n\n",
                   m1, m2, m3, m3expected, meterOk ? "pass" : "FAIL");
    report += line;
    std::printf ("%s", line);
    return meterOk;
}
/** The instrument as the candidate plays it: the integration tests' played defaults, KORUPT on at its defaults (the original
    with its trim, as the engine applies it), ROOM off; `x` where the radio enters, both channels, LOCAL silent. */
Stereo instrument (const Buf& x, Mode mode, bool original)
{
    Engine e;
    e.prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.mode = mode;
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
    apply (wildbandPatch(), c);      // A51: the default patch, DISSOLVE half and half, migrated
    c.korupt = 1; c.koruptOriginal = original;
    Stereo out { Buf (x.size()), Buf (x.size()) };
    const Buf silent (256, 0.0f);
    for (size_t at = 0; at < x.size(); at += 256)
    {
        const int m = (int) std::min<size_t> (256, x.size() - at);
        e.process (x.data() + at, x.data() + at, silent.data(), out.l.data() + at, out.r.data() + at, m, c);
    }
    return out;
}
int koruptAB (const std::string& dir, const std::vector<std::pair<std::string, Buf>>& sources)
{
    std::string report = "# KORUPT: ORIGINAL against corrected, matched by loudness\n\n"
                         "docs/p1/KORUPT.md, section 9. `wildband_voice_lab <folder> korupt-ab`. The instrument as the candidate plays it (played defaults, KORUPT on at its defaults, ROOM off), "
                         "each source where the radio enters. Loudness: ITU-R BS.1770-4 integrated (48 kHz K-weighting, 400 ms blocks, 75 % overlap, gates -70 LKFS and -10 LU). "
                         "Each pair is brought to one target, -23 LUFS unless a peak above -1 dBFS lowers it for both. Nothing is clipped or limited.\n\n## The meter's own check\n\n";
    if (! meterCheck (report)) { std::printf ("the meter fails its own check: nothing rendered\n"); return 1; }
    char line[1024];

    report += "## The pairs\n\n| source | mode | corrected, as played, LUFS | original, as played, LUFS | **original minus corrected, LU** | the same, input active only, LU | peak corrected, dB below the ceiling | peak original, dB below the ceiling | target LUFS | gain corrected, original dB | written, read back: corrected, original LUFS | match |\n|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    std::string notes;
    int bad = 0;
    const double kPeakLimit = std::pow (10.0, -1.0 / 20.0);
    for (const auto& [name, x] : sources)
        for (Mode mode : { Mode::Dry, Mode::Engine })
        {
            const char* modeName = mode == Mode::Dry ? "dry" : "engine";
            Stereo y[2] = { instrument (x, mode, false), instrument (x, mode, true) };      // corrected, original
            const auto active = activeBlocks (x);
            double L[2], La[2], P[2];
            for (int k = 0; k < 2; ++k)
            {
                if (! finite (y[k])) { notes += "- `" + name + "`, " + modeName + ": NOT FINITE\n"; ++bad; }
                const auto z = kPowers (y[k]);
                L[k] = lufs (z); La[k] = lufs (z, &active); P[k] = peak (y[k]);
            }
            const auto belowCeiling = [] (double p) { return 20.0 * std::log10 (Engine::kCeiling / (p + 1e-30)); };
            if (! std::isfinite (L[0]) || ! std::isfinite (L[1]))
            {
                const auto show = [&] (int k, bool loud) { char v[32]; if (P[k] <= 0.0) std::snprintf (v, sizeof (v), "silent"); else std::snprintf (v, sizeof (v), "%.1f", loud ? L[k] : belowCeiling (P[k])); return std::string (v); };
                std::snprintf (line, sizeof (line), "| %s | %s | %s | %s | not matched | | %s | %s | | | | not written |\n", name.c_str(), modeName, show (0, true).c_str(), show (1, true).c_str(), show (0, false).c_str(), show (1, false).c_str());
                report += line;
                notes += "- `" + name + "`, " + modeName + ": not matched and not written (a version below the meter's absolute gate: silent)\n";
                continue;
            }
            double target = -23.0, g[2];
            for (int k = 0; k < 2; ++k) g[k] = std::pow (10.0, (target - L[k]) / 20.0);
            const double loudest = std::max (P[0] * g[0], P[1] * g[1]);
            if (loudest > kPeakLimit) { const double down = 20.0 * std::log10 (kPeakLimit / loudest); target += down; for (double& v : g) v *= std::pow (10.0, down / 20.0); }
            double W[2];
            for (int k = 0; k < 2; ++k)
            {
                for (size_t i = 0; i < y[k].l.size(); ++i) { y[k].l[i] *= (float) g[k]; y[k].r[i] *= (float) g[k]; }
                const std::string path = dir + "/" + name + "__" + modeName + "__" + (k == 0 ? "corrected" : "original") + ".wav";
                writeWav (path, y[k]);
                W[k] = lufs (kPowers (readWav16 (path)));
            }
            const bool matched = std::abs (W[0] - target) <= 0.1 && std::abs (W[1] - target) <= 0.1 && std::abs (W[0] - W[1]) <= 0.1;
            bad += ! matched;
            std::snprintf (line, sizeof (line), "| %s | %s | %.1f | %.1f | **%+.1f** | %+.1f | %.1f | %.1f | %.1f | %+.1f, %+.1f | %.2f, %.2f | %s |\n", name.c_str(), modeName, L[0], L[1], L[1] - L[0],
                           La[1] - La[0], belowCeiling (P[0]), belowCeiling (P[1]), target, 20.0 * std::log10 (g[0]), 20.0 * std::log10 (g[1]), W[0], W[1], matched ? "yes" : "**NO**");
            report += line;
            if (std::abs ((L[1] - L[0]) - (La[1] - La[0])) > 0.5)
            {
                std::snprintf (line, sizeof (line), "- `%s`, %s: the whole-programme difference (%+.1f LU) and the input-active one (%+.1f LU) disagree by more than 0.5 LU\n", name.c_str(), modeName, L[1] - L[0], La[1] - La[0]);
                notes += line;
            }
            for (int k = 0; k < 2; ++k)
                if (belowCeiling (P[k]) < 1.0)
                {
                    std::snprintf (line, sizeof (line), "- `%s`, %s, %s: its peak is within 1 dB of the instrument's ceiling (%.2f dB below), where the ceiling's soft clip shapes it; output gain does not undo that\n",
                                   name.c_str(), modeName, k == 0 ? "corrected" : "original", belowCeiling (P[k]));
                    notes += line;
                }
        }
    report += "\n" + (notes.empty() ? std::string ("Nothing to name.\n") : "Named:\n" + notes);
    report += std::string ("\n") + (bad == 0 ? "Every written pair matched within 0.1 LU." : "SOME PAIRS FAILED: see above.") + "\n";
    if (FILE* f = std::fopen ((dir + "/REPORT.md").c_str(), "w")) { std::fputs (report.c_str(), f); std::fclose (f); }
    std::printf ("%s", report.c_str());
    return bad == 0 ? 0 : 1;
}
// ---- loop-ab: LOOP as written against what the candidate plays, matched by loudness (docs/p1/LOOP.md, LD5) ----------------
/** LOOP alone, one version, one setting: PLAY (the module normals it high: as written, it plays while capturing; corrected, it does nothing on an empty
    loop), CAPTURE at 0 and again at 2 s, then the gestures; the output is LOOP's alone. The same knobs for both versions. */
Stereo loopRender (const Buf& x, const std::array<float, kNumLoopParams>& k, bool corrected, bool gestures)
{
    constexpr size_t n = (size_t) (8 * fs);
    auto lp = std::make_unique<loop::Loop>();
    lp->corrections = corrected ? loop::Corrections::all() : loop::Corrections {};
    lp->prepare (fs);
    lp->setSpeed (k[(size_t) kLoopSpeed]); lp->setSize (k[(size_t) kLoopSize]); lp->setDensity (k[(size_t) kLoopDensity]); lp->setScan (k[(size_t) kLoopScan]);
    Stereo y { Buf (n), Buf (n) };
    lp->play();
    lp->capture();
    for (size_t i = 0; i < n; ++i)
    {
        if (i == (size_t) (2 * fs)) lp->capture();
        if (gestures && i == (size_t) (3 * fs)) lp->mark();
        if (gestures && i == (size_t) (4 * fs)) lp->next();
        if (gestures && (i == (size_t) (5 * fs) || i == (size_t) (6 * fs))) lp->play();      // corrected: STOP, then PLAY (N4); as written, PLAY again
        lp->process (x[i], x[i], y.l[i], y.r[i]);
    }
    return y;
}
int loopAB (const std::string& dir, const std::vector<std::pair<std::string, Buf>>& sources)
{
    struct Setting { const char* name; const char* what; std::array<float, kNumLoopParams> k; bool gestures; };
    auto knobs = [] (float speed, float size, float density, float scan) { auto a = loopDefaults(); a[(size_t) kLoopSpeed] = speed; a[(size_t) kLoopSize] = size; a[(size_t) kLoopDensity] = density; a[(size_t) kLoopScan] = scan; return a; };
    const Setting settings[] = {
        { "defaults", "the candidate's defaults: SPEED 0.75, SIZE 0, DENSITY 0.3, SCAN 0", loopDefaults(), false },
        { "x2", "SPEED 1 (corrected: x2)", knobs (1.0f, 0.0f, 0.3f, 0.0f), false },
        { "reverse", "SPEED 0.25 (corrected: x-1)", knobs (0.25f, 0.0f, 0.3f, 0.0f), false },
        { "grains", "SPEED 0.75, SIZE 0.5, DENSITY 1, SCAN 0.3", knobs (0.75f, 0.5f, 1.0f, 0.3f), false },
        { "gestures", "the defaults; MARK at 3 s, NEXT at 4 s, PLAY at 5 s and 6 s (corrected: STOP, then PLAY)", loopDefaults(), true } };
    std::string report = "# LOOP: as written against what the candidate plays (LD5), matched by loudness\n\n"
                         "docs/p1/LOOP.md, LD5. `wildband_voice_lab <folder> loop-ab`. LOOP alone, its output only, 8 s at 48 kHz: PLAY pressed first (the module normals it high), "
                         "CAPTURE at 0 s and at 2 s (a 2 s loop), the source continuing unrecorded. *As written* is the port with every correction off (LQ-01: identical to the original); "
                         "*corrected* is C1, M1, M2 and N1 to N4, as the candidate plays it. The knobs are the same for both: M2 (SPEED's default) is a default value only, so neither starts stopped. "
                         "Loudness: ITU-R BS.1770-4 integrated (48 kHz K-weighting, 400 ms blocks, 75 % overlap, gates -70 LKFS and -10 LU). Each pair is brought to one target, -23 LUFS unless a peak above -1 dBFS lowers it for both. Nothing is clipped or limited.\n\n## Settings\n\n";
    for (const auto& st : settings) report += std::string ("- `") + st.name + "`: " + st.what + "\n";
    report += "\n## The meter's own check\n\n";
    if (! meterCheck (report)) { std::printf ("the meter fails its own check: nothing rendered\n"); return 1; }
    report += "## The pairs\n\n| source | setting | corrected LUFS | as written LUFS | **as written minus corrected, LU** | peak corrected dBFS | peak as written dBFS | target LUFS | gain corrected, as written dB | written, read back: corrected, as written LUFS | match |\n|---|---|---|---|---|---|---|---|---|---|---|\n";
    const double kPeakLimit = std::pow (10.0, -1.0 / 20.0);
    std::string notes;
    int bad = 0;
    char line[1024];
    for (const auto& [name, x] : sources)
        for (const auto& st : settings)
        {
            Stereo y[2] = { loopRender (x, st.k, true, st.gestures), loopRender (x, st.k, false, st.gestures) };      // corrected, as written
            double L[2], P[2];
            for (int k = 0; k < 2; ++k)
            {
                if (! finite (y[k])) { notes += "- `" + name + "`, " + st.name + ": NOT FINITE\n"; ++bad; }
                L[k] = lufs (kPowers (y[k])); P[k] = peak (y[k]);
            }
            const auto dbfs = [] (double p) { return 20.0 * std::log10 (p + 1e-30); };
            if (! std::isfinite (L[0]) || ! std::isfinite (L[1]))
            {
                std::snprintf (line, sizeof (line), "| %s | %s | %s | %s | not matched | %.1f | %.1f | | | | not written |\n", name.c_str(), st.name, std::isfinite (L[0]) ? std::to_string (L[0]).substr (0, 5).c_str() : "silent",
                               std::isfinite (L[1]) ? std::to_string (L[1]).substr (0, 5).c_str() : "silent", dbfs (P[0]), dbfs (P[1]));
                report += line;
                notes += "- `" + name + "`, " + st.name + ": not matched and not written (a version below the meter's absolute gate: silent)\n";
                continue;
            }
            double target = -23.0, g[2];
            for (int k = 0; k < 2; ++k) g[k] = std::pow (10.0, (target - L[k]) / 20.0);
            const double loudest = std::max (P[0] * g[0], P[1] * g[1]);
            if (loudest > kPeakLimit) { const double down = 20.0 * std::log10 (kPeakLimit / loudest); target += down; for (double& v : g) v *= std::pow (10.0, down / 20.0); }
            double W[2];
            for (int k = 0; k < 2; ++k)
            {
                for (size_t i = 0; i < y[k].l.size(); ++i) { y[k].l[i] *= (float) g[k]; y[k].r[i] *= (float) g[k]; }
                const std::string path = dir + "/" + name + "__" + st.name + "__" + (k == 0 ? "corrected" : "as-written") + ".wav";
                writeWav (path, y[k]);
                W[k] = lufs (kPowers (readWav16 (path)));
            }
            const bool matched = std::abs (W[0] - target) <= 0.1 && std::abs (W[1] - target) <= 0.1 && std::abs (W[0] - W[1]) <= 0.1;
            bad += ! matched;
            std::snprintf (line, sizeof (line), "| %s | %s | %.1f | %.1f | **%+.1f** | %.1f | %.1f | %.1f | %+.1f, %+.1f | %.2f, %.2f | %s |\n", name.c_str(), st.name, L[0], L[1], L[1] - L[0], dbfs (P[0]), dbfs (P[1]), target,
                           20.0 * std::log10 (g[0]), 20.0 * std::log10 (g[1]), W[0], W[1], matched ? "yes" : "**NO**");
            report += line;
        }
    report += "\n" + (notes.empty() ? std::string ("Nothing to name.\n") : "Named:\n" + notes);
    report += std::string ("\n") + (bad == 0 ? "Every written pair matched within 0.1 LU." : "SOME PAIRS FAILED: see above.") + "\n";
    if (FILE* f = std::fopen ((dir + "/REPORT.md").c_str(), "w")) { std::fputs (report.c_str(), f); std::fclose (f); }
    std::printf ("%s", report.c_str());
    return bad == 0 ? 0 : 1;
}

// ---- korupt-sub: the sub-oscillator investigation (docs/p1/KORUPT.md, section 10, KS) --------------------------------
// Writes the inputs and the cases research/KoruptRackHost.cpp reads (in/, cases.tsv, cases-noreset.tsv, meta.tsv); runs
// the port on the same cases as the module would (pv/ as written, pc/ corrected: the same digests and files as the host's);
// and renders the instrument stage by stage (w/, w.tsv). Nothing here measures: research/korupt_sub_analysis.py does.
uint64_t fnv64 (const Buf& v)
{
    uint64_t h = 1469598103934665603ull;
    for (float f : v) { uint32_t b; std::memcpy (&b, &f, 4); for (int i = 0; i < 4; ++i) { h ^= (b >> (8 * i)) & 0xffu; h *= 1099511628211ull; } }
    return h;
}
void writeRaw (const std::string& path, const Buf& v, bool half)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) { std::fprintf (stderr, "cannot write %s\n", path.c_str()); std::exit (2); }
    if (half) { std::vector<_Float16> h (v.size()); for (size_t i = 0; i < v.size(); ++i) h[i] = (_Float16) v[i]; std::fwrite (h.data(), 2, h.size(), f); }
    else std::fwrite (v.data(), 4, v.size(), f);
    std::fclose (f);
}
Buf toneAt (double rate, double hz, float amp, double secs, bool saw)
{
    Buf x ((size_t) (rate * secs));
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double ph = hz * (double) i / rate;
        x[i] = amp * (float) (saw ? 2.0 * (ph - std::floor (ph)) - 1.0 : std::sin (2.0 * kPi * ph));      // the sawtooth naive, as a VCO's
    }
    return x;
}
/** The module's parameters by the names it configures them with (Korupt.cpp), exactly representable. */
std::string rackParams (const korupt::Params& p)
{
    char s[600];
    std::snprintf (s, sizeof (s), "Square voice level=%.9g;Subharmonic voice level=%.9g;Oscillator voice level=%.9g;Output level=%.9g;Frequency modulator rate=%.9g;"
                   "Subharmonic interval=%d;Subharmonic root=%d;Frequency modulator mode=%d;Master oscillator interval=%d;Master oscillator root=%d",
                   p.squareMix, p.subharmonicMix, p.oscillatorMix, p.level, p.rate, p.subharmonicProgram, p.subharmonicRoot, p.vibratoMode ? 1 : 0, p.oscillatorProgram, p.oscillatorRoot);
    return s;
}
/** The port as the module drives it: the input through volts and back (x * 5 V / 5), the outputs in volts as it sets them. */
std::string portCase (const std::string& out, const std::string& id, double rate, const Buf& x, const korupt::Params& p, korupt::Corrections k)
{
    korupt::Channel ch;
    ch.prepare ((float) rate);
    ch.reset();
    ch.params = p;
    ch.corrections = k;
    Buf o[4];
    for (auto& v : o) v.resize (x.size());
    for (size_t i = 0; i < x.size(); ++i)
    {
        const float volts = x[i] * 5.0f;
        const korupt::Result r = ch.process (volts / 5.0f);
        o[0][i] = korupt::clampf (r.mixed * 5.0f, -10.0f, 10.0f);
        o[1][i] = r.subharmonic * 5.0f;
        o[2][i] = r.square * 5.0f;
        o[3][i] = r.oscillator * 5.0f;
    }
    writeRaw (out + "/" + id + ".audio.f16", o[0], true);
    writeRaw (out + "/" + id + ".sub.f16", o[1], true);
    writeRaw (out + "/" + id + ".osc.f16", o[3], true);
    char line[200];
    std::snprintf (line, sizeof (line), "%s %zu %016llx %016llx %016llx %016llx\n", id.c_str(), x.size(), (unsigned long long) fnv64 (o[0]), (unsigned long long) fnv64 (o[1]),
                   (unsigned long long) fnv64 (o[2]), (unsigned long long) fnv64 (o[3]));
    return line;
}
/** The instrument (Engine) as it plays, with KORUPT on (unless `koruptOn` is false) and the choices given: `x` where the radio
    enters, LOCAL silent. */
Stereo stagePlay (const Buf& x, const korupt::Params& kp, bool vintage, Mode mode, int dissolve, int model, bool room, float mix, float level, bool koruptOn = true)
{
    Engine e;
    e.prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.p[kMix] = mix; c.p[kLevel] = level;
    c.mode = mode; c.model = model;
    apply (legacyInstrument (dissolve, room ? 1 : 0), c);      // A51: the default patch with DISSOLVE and ROOM as set, migrated
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse;
    c.korupt = koruptOn ? 1 : 0; c.koruptOriginal = vintage;
    c.kp = { kp.level, kp.squareMix, kp.oscillatorMix, kp.subharmonicMix, kp.rate };
    c.kc = { kp.oscillatorProgram, kp.oscillatorRoot, kp.subharmonicProgram, kp.subharmonicRoot, kp.vibratoMode ? 1 : 0 };
    Buf l (x.size()), r (x.size());
    const Buf silent (256, 0.0f);
    for (size_t at = 0; at < x.size(); at += 256)
    {
        const int m = (int) std::min<size_t> (256, x.size() - at);
        e.process (x.data() + at, x.data() + at, silent.data(), l.data() + at, r.data() + at, m, c);
    }
    return { l, r };
}
/** The same, the two channels' mean. */
Buf stageRender (const Buf& x, const korupt::Params& kp, bool vintage, Mode mode, int dissolve, int model, bool room, float mix, float level, bool koruptOn = true)
{
    const Stereo y = stagePlay (x, kp, vintage, mode, dissolve, model, room, mix, level, koruptOn);
    Buf mid (x.size());
    for (size_t i = 0; i < x.size(); ++i) mid[i] = 0.5f * (y.l[i] + y.r[i]);
    return mid;
}
int koruptSub (const std::string& dir, const Buf& radio, const Buf& local, const std::vector<std::pair<std::string, Buf>>& programme)
{
    for (const char* sub : { "/in", "/pv", "/pc", "/w", "/r1", "/r1nr", "/r2", "/r3" }) mkdir ((dir + sub).c_str(), 0755);
    const auto rmsOf = [] (const Buf& x) { double a = 0; for (float v : x) a += (double) v * v; return std::sqrt (a / (double) x.size()); };
    const float radioRms = (float) rmsOf (radio), localRms = (float) rmsOf (local);
    const float sineNative = radioRms * (float) std::sqrt (2.0), sawNative = radioRms * (float) std::sqrt (3.0);      // the radio stand-in's RMS
    std::string cases, noreset, meta = "id\trate\tfixture\tf_in\tmix\tsub_program\tsub_source\tmode\tseconds\n", digestsV, digestsC;
    const auto addInput = [&] (const std::string& name, const Buf& x) { writeRaw (dir + "/in/" + name + ".f32", x, false); };
    struct Fixture { std::string name; double rate, hz, secs; Buf x; };
    std::vector<Fixture> steady;
    for (double rate : { 48000.0, 44100.0 })
    {
        const std::string at = rate == 48000.0 ? "" : "@44k1";
        steady.push_back ({ "sine110" + at, rate, 110.0, 1.5, toneAt (rate, 110.0, 1.0f, 1.5, false) });
        steady.push_back ({ "saw110" + at, rate, 110.0, 1.5, toneAt (rate, 110.0, 1.0f, 1.5, true) });
        if (rate != 48000.0) continue;
        steady.push_back ({ "sine220-low", rate, 220.0, 1.5, toneAt (rate, 220.0, 0.1f, 1.5, false) });
        steady.push_back ({ "sine110-native", rate, 110.0, 1.5, toneAt (rate, 110.0, sineNative, 1.5, false) });
        steady.push_back ({ "saw110-native", rate, 110.0, 1.5, toneAt (rate, 110.0, sawNative, 1.5, true) });
    }
    std::vector<Fixture> prog;
    for (const auto& p : programme) prog.push_back ({ p.first, 48000.0, 0.0, 4.0, Buf (p.second.begin(), p.second.begin() + (long) (4.0 * fs)) });
    for (const auto& f : steady) addInput (f.name, f.x);
    for (const auto& f : prog) addInput (f.name, f.x);

    const auto setting = [] (bool subAlone, int program, int source, bool vibrato) { korupt::Params p; if (subAlone) { p.squareMix = 0.0f; p.oscillatorMix = 0.0f; } p.subharmonicProgram = program; p.subharmonicRoot = source; p.vibratoMode = vibrato; return p; };
    const auto addCase = [&] (const Fixture& f, bool subAlone, int program, int source, bool vibrato)
    {
        const korupt::Params p = setting (subAlone, program, source, vibrato);
        char id[160];
        std::snprintf (id, sizeof (id), "%s_%s_d%d_%s_%s", f.name.c_str(), subAlone ? "sub" : "def", program + 2, source == 0 ? "in" : "osc", vibrato ? "vib" : "gli");
        char rate[32];
        std::snprintf (rate, sizeof (rate), "%.0f", f.rate);
        cases += std::string (id) + "\t" + rate + "\t1\t" + dir + "/in/" + f.name + ".f32\t" + rackParams (p) + "\n";
        char m[300];
        std::snprintf (m, sizeof (m), "%s\t%s\t%s\t%g\t%s\t%d\t%s\t%s\t%g\n", id, rate, f.name.c_str(), f.hz, subAlone ? "sub" : "def", program, source == 0 ? "in" : "osc", vibrato ? "vib" : "gli", f.secs);
        meta += m;
        digestsV += portCase (dir + "/pv", id, f.rate, f.x, p, korupt::Corrections {});
        digestsC += portCase (dir + "/pc", id, f.rate, f.x, p, korupt::Corrections::all());
        if (subAlone && program == 0 && f.rate == 48000.0 && (f.name == "sine110" || f.name == "saw110"))      // as Rack adds a module: no onReset
            noreset += std::string (id) + "\t" + rate + "\t0\t" + dir + "/in/" + f.name + ".f32\t" + rackParams (p) + "\n";
    };
    for (const auto& f : steady)
        for (int vib = 0; vib < 2; ++vib)
            for (int source = 0; source < 2; ++source)
            {
                for (int program = 0; program < 8; ++program) addCase (f, true, program, source, vib == 1);
                if (f.rate == 48000.0 && source == 0) for (int program : { 0, 2 }) addCase (f, false, program, source, vib == 1);
            }
    for (const auto& f : prog)
        for (int vib = 0; vib < 2; ++vib) { addCase (f, true, 0, 0, vib == 1); addCase (f, false, 0, 0, vib == 1); }

    // The instrument, stage by stage (48 kHz, 3 s, measured by the analysis over the last 2 s). LEVEL 0.1 keeps the ceiling linear
    // (a gain of 2 x 0.1^2); LEVEL 0.5, MIX 0.7 and DISSOLVE half and half are what the instrument plays (the played defaults).
    std::string w = "id\tfixture\tf_in\tsetting\tsub_divisor\tversion\tconfig\tgain\n";
    struct Config { const char* name; Mode mode; int dissolve, model; bool room; float mix, level; };
    const Config configs[] = {
        { "dry-lin", Mode::Dry, Controls::kPlayedDissolve, 0, false, 0.7f, 0.1f }, { "dry", Mode::Dry, Controls::kPlayedDissolve, 0, false, 0.7f, 0.5f },
        { "played-lin", Mode::Engine, Controls::kPlayedDissolve, 0, false, 0.7f, 0.1f }, { "played", Mode::Engine, Controls::kPlayedDissolve, 0, false, 0.7f, 0.5f },
        { "res-lin-m0", Mode::Engine, 0, 0, false, 1.0f, 0.1f }, { "res-lin-m1", Mode::Engine, 0, 1, false, 1.0f, 0.1f }, { "res-lin-m2", Mode::Engine, 0, 2, false, 1.0f, 0.1f },
        { "instead-lin", Mode::Engine, 1, 0, false, 0.7f, 0.1f }, { "instead", Mode::Engine, 1, 0, false, 0.7f, 0.5f },
        { "room", Mode::Engine, Controls::kPlayedDissolve, 0, true, 0.7f, 0.5f } };
    struct WFixture { const char* name; double hz; Buf x; };
    const WFixture wf[] = { { "sine110", 110.0, toneAt (fs, 110.0, 1.0f, 3.0, false) }, { "saw110", 110.0, toneAt (fs, 110.0, 1.0f, 3.0, true) },
                            { "sine110-native", 110.0, toneAt (fs, 110.0, sineNative, 3.0, false) }, { "saw110-native", 110.0, toneAt (fs, 110.0, sawNative, 3.0, true) } };
    struct WSetting { const char* name; bool subAlone; int program; };
    const WSetting ws[] = { { "sub", true, 0 }, { "sub", true, 2 }, { "def", false, 0 } };
    for (const auto& f : wf)
        for (const auto& s : ws)
            for (int vintage = 0; vintage < 2; ++vintage)
                for (const auto& k : configs)
                {
                    const korupt::Params p = setting (s.subAlone, s.program, 0, false);
                    char id[160];
                    std::snprintf (id, sizeof (id), "%s_%s_d%d_%s_%s", f.name, s.name, s.program + 2, vintage ? "vintage" : "corrected", k.name);
                    writeRaw (dir + "/w/" + id + ".f16", stageRender (f.x, p, vintage == 1, k.mode, k.dissolve, k.model, k.room, k.mix, k.level), true);
                    char m[300];
                    std::snprintf (m, sizeof (m), "%s\t%s\t%g\t%s\t%d\t%s\t%s\t%.9g\n", id, f.name, f.hz, s.name, s.program + 2, vintage ? "vintage" : "corrected", k.name, 2.0 * k.level * k.level);
                    w += m;
                }
    const auto save = [&] (const std::string& name, const std::string& text) { FILE* f = std::fopen ((dir + "/" + name).c_str(), "w"); if (f) { std::fputs (text.c_str(), f); std::fclose (f); } };
    save ("cases.tsv", cases); save ("cases-noreset.tsv", noreset); save ("meta.tsv", meta); save ("pv.digests", digestsV); save ("pc.digests", digestsC); save ("w.tsv", w);
    char levels[200];
    std::snprintf (levels, sizeof (levels), "radio stand-in RMS %.6f (%.2f dBFS), LOCAL RMS %.6f (%.2f dBFS)\n", radioRms, 20.0 * std::log10 (radioRms), localRms, 20.0 * std::log10 (localRms));
    save ("levels.txt", levels);
    std::printf ("korupt-sub: %s", levels);
    return 0;
}
/** KS, the second pass: programme through the instrument's stages (with KORUPT off as the control for the radio itself), and the
    staging control: KORUPT off, a 55 Hz square where the radio enters, at the radio stand-in's RMS and at KORUPT's own output RMS
    (the sub alone at /2, -2.17 dBFS), so that the resonator's answer to the same sub at the two levels can be compared. */
int koruptSubStages (const std::string& dir, const Buf& radio, const std::vector<std::pair<std::string, Buf>>& programme)
{
    mkdir ((dir + "/w2").c_str(), 0755);
    double a = 0; for (float v : radio) a += (double) v * v;
    const float radioRms = (float) std::sqrt (a / (double) radio.size()), koruptRms = std::pow (10.0f, -2.17f / 20.0f);
    struct Config { const char* name; Mode mode; int dissolve, model; float mix, level; };
    const Config configs[] = {
        { "dry-lin", Mode::Dry, Controls::kPlayedDissolve, 0, 0.7f, 0.1f }, { "played-lin", Mode::Engine, Controls::kPlayedDissolve, 0, 0.7f, 0.1f },
        { "instead-lin", Mode::Engine, 1, 0, 0.7f, 0.1f }, { "res-lin-m0", Mode::Engine, 0, 0, 1.0f, 0.1f }, { "res-lin-m1", Mode::Engine, 0, 1, 1.0f, 0.1f },
        { "res-lin-m2", Mode::Engine, 0, 2, 1.0f, 0.1f }, { "dry", Mode::Dry, Controls::kPlayedDissolve, 0, 0.7f, 0.5f },
        { "played", Mode::Engine, Controls::kPlayedDissolve, 0, 0.7f, 0.5f }, { "instead", Mode::Engine, 1, 0, 0.7f, 0.5f } };
    std::string w = "id\tfixture\tsetting\tversion\tconfig\tgain\tinput_rms\n";
    const auto render = [&] (const std::string& fixture, const Buf& x, const std::string& settingName, const korupt::Params& p, const char* version, bool on, float inputRms)
    {
        for (const auto& k : configs)
        {
            const std::string id = fixture + "_" + settingName + "_" + version + "_" + k.name;
            writeRaw (dir + "/w2/" + id + ".f16", stageRender (x, p, std::string (version) == "vintage", k.mode, k.dissolve, k.model, false, k.mix, k.level, on), true);
            char m[300];
            std::snprintf (m, sizeof (m), "%s\t%s\t%s\t%s\t%s\t%.9g\t%.9g\n", id.c_str(), fixture.c_str(), settingName.c_str(), version, k.name, 2.0 * k.level * k.level, inputRms);
            w += m;
        }
    };
    for (const auto& prog : programme)
    {
        if (prog.first != "radio-stand-in" && prog.first != "music" && prog.first != "speech-like") continue;
        const Buf x (prog.second.begin(), prog.second.begin() + (long) (4.0 * fs));
        for (int sub = 0; sub < 2; ++sub)
        {
            korupt::Params p;
            if (sub == 1) { p.squareMix = 0.0f; p.oscillatorMix = 0.0f; }
            render (prog.first, x, sub == 1 ? "sub" : "def", p, "vintage", true, 0.0f);
            render (prog.first, x, sub == 1 ? "sub" : "def", p, "corrected", true, 0.0f);
        }
        render (prog.first, x, "none", korupt::Params {}, "off", false, 0.0f);
    }
    for (float level : { radioRms, koruptRms })
    {
        Buf sq ((size_t) (4.0 * fs));
        for (size_t n = 0; n < sq.size(); ++n) sq[n] = std::fmod ((double) n * 55.0 / fs, 1.0) < 0.5 ? level : -level;
        render (level == radioRms ? "square55-radio" : "square55-korupt", sq, "none", korupt::Params {}, "off", false, level);
    }
    FILE* f = std::fopen ((dir + "/w2.tsv").c_str(), "w");
    if (f == nullptr) return 1;
    std::fputs (w.c_str(), f);
    std::fclose (f);
    std::printf ("korupt-sub-stages: radio %.6f, KORUPT %.6f\n", radioRms, koruptRms);
    return 0;
}
// ---- korupt-sub-ab: KS's findings as level-matched renders (docs/p1/KORUPT.md, section 10) ---------------------------------
// korupt-sub-ab-inputs <scratch> writes the inputs and the cases for research/KoruptRackHost.cpp (waves 2, into
// <scratch>/rack); korupt-sub-ab <folder> <scratch> then renders the instrument, reads the module's renders, and writes
// every group at one loudness.
struct SubAbSource { std::string name; Buf x; };
std::vector<SubAbSource> subAbSources (const Buf& radio, const std::vector<std::pair<std::string, Buf>>& programme)
{
    const long n = (long) (8.0 * fs);
    std::vector<SubAbSource> s { { "saw110", toneAt (fs, 110.0, 1.0f, 8.0, true) }, { "radio-stand-in", Buf (radio.begin(), radio.begin() + n) } };
    for (const auto& p : programme) if (p.first == "music") s.push_back ({ "music", Buf (p.second.begin(), p.second.begin() + n) });
    return s;
}
korupt::Params subAbSetting (bool subAlone) { korupt::Params p; if (subAlone) { p.squareMix = 0.0f; p.oscillatorMix = 0.0f; } return p; }      // SUB /2, the input, GLIDE
int koruptSubAbInputs (const std::string& scratch, const std::vector<SubAbSource>& sources)
{
    mkdir ((scratch + "/in").c_str(), 0755);
    mkdir ((scratch + "/rack").c_str(), 0755);
    std::string cases;
    for (const auto& src : sources)
    {
        writeRaw (scratch + "/in/" + src.name + ".f32", src.x, false);
        for (int sub = 1; sub >= 0; --sub)
            cases += src.name + (sub ? "__sub" : "__def") + "\t48000\t1\t" + scratch + "/in/" + src.name + ".f32\t" + rackParams (subAbSetting (sub == 1)) + "\n";
    }
    FILE* f = std::fopen ((scratch + "/cases.tsv").c_str(), "w");
    if (f == nullptr) return 1;
    std::fputs (cases.c_str(), f);
    std::fclose (f);
    std::printf ("korupt-sub-ab-inputs: %zu sources\n", sources.size());
    return 0;
}
int koruptSubAb (const std::string& dir, const std::string& scratch, const std::vector<SubAbSource>& sources)
{
    std::string report = "# KORUPT's sub-oscillator: the investigation's findings, matched by loudness\n\n"
                         "docs/p1/KORUPT.md, section 10, KS. `wildband_voice_lab <folder> korupt-sub-ab <scratch>`. Loudness: ITU-R BS.1770-4 integrated, as `korupt-ab`. "
                         "Each group is brought to one target, -23 LUFS unless a peak above -1 dBFS lowers it for the whole group. Nothing is clipped or limited after the instrument.\n\n## The meter's own check\n\n";
    if (! meterCheck (report)) { std::printf ("the meter fails its own check: nothing rendered\n"); return 1; }
    report += "## The groups\n\n| group | file | as played, LUFS | as played, re the group's first, LU | peak as played, dBFS | gain, dB | read back, LUFS | match |\n|---|---|---|---|---|---|---|---|\n";
    int bad = 0;
    const double kPeakLimit = std::pow (10.0, -1.0 / 20.0);
    const auto group = [&] (const std::string& name, std::vector<std::pair<std::string, Stereo>> ys)
    {
        std::vector<double> L, P;
        for (auto& [stem, y] : ys) { L.push_back (finite (y) ? lufs (kPowers (y)) : -HUGE_VAL); P.push_back (peak (y)); }
        for (double v : L) if (! std::isfinite (v)) { report += "| " + name + " | not matched: a render is silent or not finite | | | | | | **NO** |\n"; ++bad; return; }
        double target = -23.0, loudest = 0.0;
        for (size_t k = 0; k < ys.size(); ++k) loudest = std::max (loudest, P[k] * std::pow (10.0, (target - L[k]) / 20.0));
        if (loudest > kPeakLimit) target += 20.0 * std::log10 (kPeakLimit / loudest);
        for (size_t k = 0; k < ys.size(); ++k)
        {
            const double g = std::pow (10.0, (target - L[k]) / 20.0);
            Stereo& y = ys[k].second;
            for (size_t i = 0; i < y.l.size(); ++i) { y.l[i] *= (float) g; y.r[i] *= (float) g; }
            const std::string path = dir + "/" + name + "__" + ys[k].first + ".wav";
            writeWav (path, y);
            const double W = lufs (kPowers (readWav16 (path)));
            const bool ok = std::abs (W - target) <= 0.1;
            bad += ! ok;
            char line[600];
            std::snprintf (line, sizeof (line), "| %s | `%s__%s.wav` | %.1f | %+.1f | %.1f | %+.1f | %.2f | %s |\n", name.c_str(), name.c_str(), ys[k].first.c_str(), L[k], L[k] - L[0],
                           20.0 * std::log10 (P[k] + 1e-30), 20.0 * std::log10 (g), W, ok ? "yes" : "**NO**");
            report += line;
        }
    };
    const auto mono = [] (const Buf& v, float scale) { Stereo y { Buf (v.size()), Buf (v.size()) }; for (size_t i = 0; i < v.size(); ++i) y.l[i] = y.r[i] = scale * v[i]; return y; };
    const auto rack = [&] (const std::string& id, const char* out) { Buf v; if (FILE* f = std::fopen ((scratch + "/rack/" + id + "." + out + ".f32").c_str(), "rb")) { float x; while (std::fread (&x, 4, 1, f) == 1) v.push_back (x); std::fclose (f); } return v; };
    const float m = 0.7f, lv = 0.5f;      // the played defaults: MIX 0.7, LEVEL 0.5
    for (const auto& src : sources)
        for (int sub = 1; sub >= 0; --sub)
        {
            const std::string setting = sub ? "sub" : "def", id = src.name + "__" + setting;
            const korupt::Params p = subAbSetting (sub == 1);
            const Buf audio = rack (id, "audio"), jack = rack (id, "sub");
            if (audio.size() != src.x.size() || jack.size() != src.x.size()) { report += "| 1-module__" + id + " | the module's render is missing: run the host | | | | | | **NO** |\n"; ++bad; continue; }
            // 1: the module (Rack plays 10 V as full scale) against DRY, VINTAGE (as the module is), at the played LEVEL
            std::vector<std::pair<std::string, Stereo>> g1 { { "rack", mono (audio, 0.1f) }, { "dry-vintage", stagePlay (src.x, p, true, Mode::Dry, Controls::kPlayedDissolve, 0, false, m, lv) } };
            if (sub) g1.push_back ({ "rack-sub-jack", mono (jack, 0.1f) });
            group ("1-module__" + id, g1);
            // 2: where the sub goes in the instrument, as ON plays it (corrected)
            group ("2-stages__" + id, { { "dry", stagePlay (src.x, p, false, Mode::Dry, Controls::kPlayedDissolve, 0, false, m, lv) },
                                        { "resonator", stagePlay (src.x, p, false, Mode::Engine, Controls::kPlayedDissolve, 0, false, m, lv) },
                                        { "instead", stagePlay (src.x, p, false, Mode::Engine, 1, 0, false, m, lv) } });
            // 3: VINTAGE against corrected through the resonator (programme only: on the steady tone the sub alone is the same)
            if (src.name != "saw110")
                group ("3-versions__" + id, { { "vintage", stagePlay (src.x, p, true, Mode::Engine, Controls::kPlayedDissolve, 0, false, m, lv) },
                                              { "corrected", stagePlay (src.x, p, false, Mode::Engine, Controls::kPlayedDissolve, 0, false, m, lv) } });
        }
    // 4: the staging control: KORUPT off, a 55 Hz square into the resonator alone (MIX 1, DISSOLVE off), at the radio's level and at KORUPT's
    {
        double a = 0; for (float v : sources[1].x) a += (double) v * v;
        const float radioRms = (float) std::sqrt (a / (double) sources[1].x.size()), koruptRms = std::pow (10.0f, -2.17f / 20.0f);
        std::vector<std::pair<std::string, Stereo>> g4;
        for (float level : { radioRms, koruptRms })
        {
            Buf sq ((size_t) (8.0 * fs));
            for (size_t n = 0; n < sq.size(); ++n) sq[n] = std::fmod ((double) n * 55.0 / fs, 1.0) < 0.5 ? level : -level;
            g4.push_back ({ level == radioRms ? "radio-level" : "korupt-level", stagePlay (sq, korupt::Params {}, false, Mode::Engine, 0, 0, false, 1.0f, lv, false) });
        }
        group ("4-staging__square55-resonator", g4);
    }
    report += std::string ("\n") + (bad == 0 ? "Every file matched its group's target within 0.1 LU." : "SOME FILES FAILED: see above.") + "\n";
    if (FILE* f = std::fopen ((dir + "/REPORT.md").c_str(), "w")) { std::fputs (report.c_str(), f); std::fclose (f); }
    std::printf ("%s", report.c_str());
    return bad == 0 ? 0 : 1;
}
// ---- routing-gain: KORUPT's patch outputs trimmed, and DC blockers under evaluation (docs/p2/ROUTING.md, A31) -----------
// The demo patches that route KORUPT or LOOP through a cable, and KORUPT's sub-oscillator straight into the mixer, each in
// three versions: A, this engine with the trim at 1 (KORUPT's patch outputs as e9fa44c gave them); B, as built (KORUPT's patch outputs at -18 dB); C, B with a one-pole
// DC blocker (5 Hz) on KORUPT's four patch outputs and LOOP's, the lab's only (the probe's output hook). The radio's
// stand-in as RT-16 (1.6 x the test source at 0.73 fs), LOCAL silent, KORUPT and ROOM on, LOOP capturing at 0.5 s and
// playing from 1.5 s; 12 s, measured from 2 s. Each version as played (LUFS, peak, DC, the share below 40 Hz, the crest
// factor), and its wires; then the three matched by loudness as korupt-ab.
constexpr double kDcCorner = 5.0;
struct GainCase { std::string name, what; Legacy g; std::array<float, kNumMixerParams> mx; int loopVoice; bool loopAt1 = false; };      // loopAt1: LOOP's knobs at 1 (RT-16's DC)
struct Routed { Stereo out; double wireRms[kFirstCvOut] = {}, wirePeak[kFirstCvOut] = {}, wireDc[kFirstCvOut] = {}; };
Routed routedRender (const GainCase& k, const Buf& radio, int version)
{
    Engine e;
    e.prepare (fs);
    e.koruptOutTrim = version == 0 ? 1.0f : kKoruptOutTrim;
    struct Hp { double x1 = 0, y1 = 0, sx1 = 0, sy1 = 0; size_t at = (size_t) -1; };
    std::vector<std::array<Hp, 2>> hp (kFirstCvOut);
    const double R = 1.0 - 2.0 * M_PI * kDcCorner / fs;
    size_t now = 0;
    if (version == 2)
        e.shape = [&] (int o, float& l, float& r) {
            if (o != kLoopAudioOut && (o < kKoruptMixedOut || o > kKoruptSubharmonicOut)) return;
            for (int sd = 0; sd < 2; ++sd)
            {
                auto& h = hp[(size_t) o][(size_t) sd];
                if (h.at == now) { h.x1 = h.sx1; h.y1 = h.sy1; }      // written again this sample: the last write stands
                else { h.sx1 = h.x1; h.sy1 = h.y1; h.at = now; }
                float& v = sd ? r : l;
                const double y = (double) v - h.x1 + R * h.y1;
                h.x1 = v; h.y1 = y; v = (float) y;
            }
        };
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    Legacy L = k.g;      // A51: the older patch, ROOM on, migrated (Migrate.h)
    L.loopVoice = k.loopVoice;
    L.space = 1;
    apply (migrate (L), c);
    c.mx = k.mx;
    c.korupt = 1;
    if (k.loopAt1) for (auto& v : c.lp) v = 1.0f;
    Routed res { { Buf (N), Buf (N) } };
    const size_t from = (size_t) (2.0 * fs);
    double sq[kFirstCvOut] = {}, sum[kFirstCvOut] = {};
    e.eachSample = [&] (const Engine& en) {
        if (now >= from)
            for (int o = 0; o < kFirstCvOut; ++o)
                for (int sd = 0; sd < 2; ++sd) { const double x = en.output (o, sd); sq[o] += x * x; sum[o] += x; res.wirePeak[o] = std::max (res.wirePeak[o], std::abs (x)); }
        ++now;
    };
    const Buf silent (N, 0.0f);
    for (size_t i = 0; i < N; i += 64)
    {
        if (i == (size_t) (0.5 * fs) / 64 * 64 || i == (size_t) (1.5 * fs) / 64 * 64) ++c.la[kLoopCapture];      // capture 1 s, then play
        e.process (&radio[i], &radio[i], &silent[i], &res.out.l[i], &res.out.r[i], 64, c);
    }
    const double m = 2.0 * (double) (N - from);
    for (int o = 0; o < kFirstCvOut; ++o) { res.wireRms[o] = std::sqrt (sq[o] / m); res.wireDc[o] = sum[o] / m; }
    return res;
}
double dbOf (double x) { return x > 0 ? 20.0 * std::log10 (x) : -180.0; }
int routingGain (const std::string& dir, const Buf& radio)
{
    std::string report = "# KORUPT's patch outputs at -18 dB, and DC blockers, matched by loudness\n\n"
                         "docs/p2/ROUTING.md, A31. `wildband_voice_lab <folder> routing-gain`. Each patch in three versions: **A** this engine with the trim at 1 (KORUPT's patch outputs as `e9fa44c` gave them, the rest as built); "
                         "**B** as built (KORUPT's four patch outputs at -18 dB; its place in the voice unchanged); **C** B with a one-pole DC blocker at 5 Hz on KORUPT's four patch outputs and on LOOP's, "
                         "in this lab only (not in the candidate). The radio's stand-in (1.6 x the test source at 0.73 fs, as RT-16), LOCAL silent, KORUPT and ROOM on, LOOP capturing at 0.5 s and playing from 1.5 s; "
                         "12 s at 48 kHz, measured from 2 s. Loudness: ITU-R BS.1770-4 integrated. The files: the three versions of a patch brought to one target, -23 LUFS unless a peak above -1 dBFS lowers it "
                         "for all three. Nothing is clipped or limited after the instrument.\n\n## The meter's own check\n\n";
    if (! meterCheck (report)) { std::printf ("the meter fails its own check: nothing rendered\n"); return 1; }
    const auto patch = [] (int n) {
        const auto d = loadDemoPatch (WILDBAND_FIXTURES "/patches", n);
        return GainCase { d.name, d.values.count ("cables") ? d.values.at ("cables") : "", d.legacy, d.mx, d.legacy.loopVoice };
    };
    std::vector<GainCase> cases = { patch (3), patch (4), patch (7), patch (8), patch (1) };
    {
        GainCase sub { "sub-direct", "korupt.subharmonic_out|mixer.in_2 (channel 1 muted)", Legacy { legacyDefault() }, mixerDefaults(), 1 };
        sub.g.cables.connect (kKoruptSubharmonicOut, kMixerIn2);
        sub.mx[(size_t) kMixMute1] = 1.0f;
        cases.push_back (sub);
        GainCase loud = patch (1);      // RT-16 found LOOP's output mostly DC at its knobs at 1
        loud.name = "DP-1-loop-at-1"; loud.what += " (LOOP's knobs at 1)"; loud.loopAt1 = true;
        cases.push_back (loud);
    }
    for (const auto& k : cases) if (k.g.cables.size() <= legacyDefault().size()) { std::printf ("%s: not loaded\n", k.name.c_str()); return 1; }
    const char* names[3] = { "A-untrimmed", "B-trimmed", "C-trimmed-dc5" };
    const int wires[] = { kKoruptMixedOut, kKoruptSquareOut, kKoruptOscillatorOut, kKoruptSubharmonicOut, kLoopAudioOut };
    std::string table = "## At the master, as played\n\n| patch | version | LUFS | peak dBFS | dB below the ceiling | DC L / R | below 40 Hz, dB of the whole | crest dB |\n|---|---|---|---|---|---|---|---|\n";
    std::string wiresTable = "## The routed outputs, as played (RMS / peak dBFS, DC; both sides)\n\n| patch | version |";
    for (const int o : wires) wiresTable += std::string (" `") + ports[o].id + "` |";
    wiresTable += "\n|---|---|";
    for (size_t i = 0; i < std::size (wires); ++i) wiresTable += "---|";
    wiresTable += "\n";
    std::string match = "## Matched by loudness (the files)\n\n| patch | target LUFS | gains A, B, C dB | written, read back LUFS A, B, C | match |\n|---|---|---|---|---|\n";
    int bad = 0;
    char line[2048];
    const double kPeakLimit = std::pow (10.0, -1.0 / 20.0);
    for (const auto& k : cases)
    {
        Routed y[3] = { routedRender (k, radio, 0), routedRender (k, radio, 1), routedRender (k, radio, 2) };
        double L[3], P[3];
        for (int v = 0; v < 3; ++v)
        {
            Stereo cut { Buf (y[v].out.l.begin() + (long) (2.0 * fs), y[v].out.l.end()), Buf (y[v].out.r.begin() + (long) (2.0 * fs), y[v].out.r.end()) };
            if (! finite (cut)) { std::printf ("%s %s: NOT FINITE\n", k.name.c_str(), names[v]); ++bad; }
            L[v] = lufs (kPowers (cut)); P[v] = peak (cut);
            double dc[2] = {}, all = 0, low = 0;
            for (int sd = 0; sd < 2; ++sd)
            {
                const Buf& x = sd ? cut.r : cut.l;
                Biquad lp { 0, 0, 0, 0, 0 };      // 40 Hz Butterworth low-pass (RBJ)
                { const double w = 2.0 * M_PI * 40.0 / fs, al = std::sin (w) / std::sqrt (2.0), a0 = 1.0 + al; lp = { (1.0 - std::cos (w)) / 2.0 / a0, (1.0 - std::cos (w)) / a0, (1.0 - std::cos (w)) / 2.0 / a0, -2.0 * std::cos (w) / a0, (1.0 - al) / a0 }; }
                for (const float v2 : x) { dc[sd] += v2; all += (double) v2 * v2; const double q = lp (v2); low += q * q; }
                dc[sd] /= (double) x.size();
            }
            const double rms = std::sqrt (all / (2.0 * (double) cut.l.size()));
            std::snprintf (line, sizeof (line), "| %s | %s | %.1f | %.1f | %.1f | %+.4f / %+.4f | %.1f | %.1f |\n", k.name.c_str(), names[v], L[v], dbOf (P[v]), dbOf (Engine::kCeiling) - dbOf (P[v]),
                           dc[0], dc[1], all > 0 ? 10.0 * std::log10 (low / all + 1e-30) : -180.0, dbOf (P[v]) - dbOf (rms));
            table += line;
            wiresTable += "| " + k.name + " | " + names[v] + " |";
            for (const int o : wires)
            {
                std::snprintf (line, sizeof (line), " %.1f / %.1f, %+.3f |", dbOf (y[v].wireRms[o]), dbOf (y[v].wirePeak[o]), y[v].wireDc[o]);
                wiresTable += line;
            }
            wiresTable += "\n";
        }
        if (! std::isfinite (L[0]) || ! std::isfinite (L[1]) || ! std::isfinite (L[2])) { match += "| " + k.name + " | not matched (a version is silent) | | | |\n"; continue; }
        double target = -23.0, g[3];
        for (int v = 0; v < 3; ++v) g[v] = std::pow (10.0, (target - L[v]) / 20.0);
        double loudest = 0;
        for (int v = 0; v < 3; ++v) loudest = std::max (loudest, P[v] * g[v]);
        if (loudest > kPeakLimit) { const double down = 20.0 * std::log10 (kPeakLimit / loudest); target += down; for (double& v : g) v *= std::pow (10.0, down / 20.0); }
        double W[3];
        for (int v = 0; v < 3; ++v)
        {
            Stereo z { Buf (y[v].out.l.begin() + (long) (2.0 * fs), y[v].out.l.end()), Buf (y[v].out.r.begin() + (long) (2.0 * fs), y[v].out.r.end()) };
            for (size_t i = 0; i < z.l.size(); ++i) { z.l[i] *= (float) g[v]; z.r[i] *= (float) g[v]; }
            const std::string path = dir + "/" + k.name + "__" + names[v] + ".wav";
            writeWav (path, z);
            W[v] = lufs (kPowers (readWav16 (path)));
        }
        const bool ok = std::abs (W[0] - target) <= 0.1 && std::abs (W[1] - target) <= 0.1 && std::abs (W[2] - target) <= 0.1;
        bad += ! ok;
        std::snprintf (line, sizeof (line), "| %s | %.1f | %+.1f, %+.1f, %+.1f | %.2f, %.2f, %.2f | %s |\n", k.name.c_str(), target, dbOf (g[0]), dbOf (g[1]), dbOf (g[2]), W[0], W[1], W[2], ok ? "yes" : "**NO**");
        match += line;
    }
    report += "## The patches\n\n";
    for (const auto& k : cases) report += "- **" + k.name + "**: `" + k.what + "`\n";
    report += "\n" + table + "\n" + wiresTable + "\n" + match + "\n" + (bad == 0 ? std::string ("Every written set matched within 0.1 LU.") : std::string ("SOME SETS FAILED: see above.")) + "\n";
    if (FILE* f = std::fopen ((dir + "/REPORT.md").c_str(), "w")) { std::fputs (report.c_str(), f); std::fclose (f); }
    std::printf ("%s", report.c_str());
    return bad == 0 ? 0 : 1;
}
} // namespace

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : "voice-lab";
    mkdir (dir.c_str(), 0755);
    const std::pair<const char*, Buf> fixtures[] = { { "speech-like", speechLike() }, { "percussion", percussion() }, { "music", music() }, { "static", staticNoise() }, { "silence", Buf (N, 0.0f) },
                                                    { "sine-220", [] { Buf x (N); for (size_t i = 0; i < N; ++i) x[i] = 0.5f * std::sin (2 * kPi * 220.0f * (float) i / (float) fs); return x; }() } };   // a diagnostic, not a musical fixture
    const auto world = scriptedWorld();
    if (argc > 2 && std::string (argv[2]) == "korupt-ab")      // docs/p1/KORUPT.md, section 9: its own mode, nothing of the voices' matching
    {
        Buf radio (N), local (N);
        { TestSource b; b.prepare (fs * 0.73); for (auto& v : radio) v = 1.6f * b.next(); }      // the radio's stand-in, as KI-01 renders it
        { TestSource t; t.prepare (fs); for (auto& v : local) v = t.next(); }                    // LOCAL's generator, as KR-11
        std::vector<std::pair<std::string, Buf>> sources;
        for (const char* keep : { "speech-like", "music", "percussion", "static", "silence" })
            for (const auto& f : fixtures) if (std::string (f.first) == keep) sources.emplace_back (f.first, f.second);
        sources.emplace_back ("radio-stand-in", radio);
        sources.emplace_back ("local", local);
        return koruptAB (dir, sources);
    }
    if (argc > 2 && std::string (argv[2]) == "routing-gain")      // docs/p2/ROUTING.md, A31: KORUPT's patch outputs trimmed; DC blockers, the lab's only
    {
        Buf radio (N);
        { TestSource b; b.prepare (fs * 0.73); for (auto& v : radio) v = 1.6f * b.next(); }      // as RT-16
        return routingGain (dir, radio);
    }
    if (argc > 2 && std::string (argv[2]) == "loop-ab")      // docs/p1/LOOP.md, LD5: LOOP alone, as written against corrected
    {
        Buf radio (N);
        { TestSource b; b.prepare (fs * 0.73); for (auto& v : radio) v = 1.6f * b.next(); }      // as korupt-ab
        std::vector<std::pair<std::string, Buf>> sources;
        for (const char* keep : { "speech-like", "music" })
            for (const auto& f : fixtures) if (std::string (f.first) == keep) sources.emplace_back (f.first, f.second);
        sources.emplace_back ("radio-stand-in", radio);
        return loopAB (dir, sources);
    }
    if (argc > 2 && std::string (argv[2]).rfind ("korupt-sub", 0) == 0)     // docs/p1/KORUPT.md, section 10, KS
    {
        Buf radio (N), local (N);
        { TestSource b; b.prepare (fs * 0.73); for (auto& v : radio) v = 1.6f * b.next(); }      // as korupt-ab
        { TestSource t; t.prepare (fs); for (auto& v : local) v = t.next(); }
        std::vector<std::pair<std::string, Buf>> programme;
        for (const char* keep : { "speech-like", "music", "percussion", "static" })
            for (const auto& f : fixtures) if (std::string (f.first) == keep) programme.emplace_back (f.first, f.second);
        programme.emplace_back ("radio-stand-in", radio);
        programme.emplace_back ("local", local);
        if (std::string (argv[2]) == "korupt-sub-stages") return koruptSubStages (dir, radio, programme);
        if (std::string (argv[2]) == "korupt-sub-ab-inputs") return koruptSubAbInputs (dir, subAbSources (radio, programme));
        if (std::string (argv[2]) == "korupt-sub-ab") return argc > 3 ? koruptSubAb (dir, argv[3], subAbSources (radio, programme)) : 2;
        return koruptSub (dir, radio, local, programme);
    }

    std::vector<Voice> voices = {
        { "dry", "WILDBAND", "the fixture itself", 0, [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Dry); } },
        { "reference", "WILDBAND", "ordinary filter + delay", (size_t) (fs * 0.33 * 2 * 4), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Reference); } },
        { "modal", "Rings (Emilie Gillet, MIT), upstream in place", "the resonator, external excitation", RingsVoice::memoryBytes(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 0, 0); } },
        { "modal-dissolve-before", "Rings (Emilie Gillet, MIT), upstream in place; DISSOLVE: WILDBAND", "DISSOLVE before the resonator", RingsVoice::memoryBytes(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 0, 2); } },
        { "modal-dissolve-after", "Rings (Emilie Gillet, MIT), upstream in place; DISSOLVE: WILDBAND", "DISSOLVE after the resonator", RingsVoice::memoryBytes(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 0, 3); } },
        { "modal-dissolve-both", "Rings (Emilie Gillet, MIT), upstream in place; DISSOLVE: WILDBAND", "half before, half after", RingsVoice::memoryBytes(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 0, 4); } },
        { "sympathetic", "Rings (Emilie Gillet, MIT), upstream in place", "the resonator, external excitation", RingsVoice::memoryBytes(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 1, 0); } },
        { "sympathetic-dissolve-before", "Rings (Emilie Gillet, MIT), upstream in place; DISSOLVE: WILDBAND", "DISSOLVE before the resonator", RingsVoice::memoryBytes(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 1, 2); } },
        { "sympathetic-dissolve-after", "Rings (Emilie Gillet, MIT), upstream in place; DISSOLVE: WILDBAND", "DISSOLVE after the resonator", RingsVoice::memoryBytes(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 1, 3); } },
        { "sympathetic-dissolve-both", "Rings (Emilie Gillet, MIT), upstream in place; DISSOLVE: WILDBAND", "half before, half after", RingsVoice::memoryBytes(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 1, 4); } },
        { "string", "Rings (Emilie Gillet, MIT), upstream in place", "the resonator, external excitation", RingsVoice::memoryBytes(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 2, 0); } },
        { "string-dissolve-before", "Rings (Emilie Gillet, MIT), upstream in place; DISSOLVE: WILDBAND", "DISSOLVE before the resonator", RingsVoice::memoryBytes(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 2, 2); } },
        { "string-dissolve-after", "Rings (Emilie Gillet, MIT), upstream in place; DISSOLVE: WILDBAND", "DISSOLVE after the resonator", RingsVoice::memoryBytes(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 2, 3); } },
        { "string-dissolve-both", "Rings (Emilie Gillet, MIT), upstream in place; DISSOLVE: WILDBAND", "half before, half after", RingsVoice::memoryBytes(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 2, 4); } },
        { "modal-centre-0-upstream", "Rings (Emilie Gillet, MIT), upstream in place", "DRIFT 50 %, SHAPE 80 %", 0, [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 0, 0, 0, 0.5f, 0.5f); } },
        { "modal-centre-1-stepped", "Rings (Emilie Gillet, MIT), upstream in place", "DRIFT 50 %, SHAPE 80 %", 0, [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 0, 0, 1, 0.5f, 0.5f); } },
        { "modal-centre-3-at-rest", "Rings (Emilie Gillet, MIT), upstream in place", "DRIFT 50 %, SHAPE 80 %", 0, [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 0, 0, 3, 0.5f, 0.5f); } },
        { "modal-sweep-0-upstream", "Rings (Emilie Gillet, MIT), upstream in place", "DRIFT 40 to 60 %, SHAPE 80 %", 0, [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 0, 0, 0, 0.4f, 0.6f); } },
        { "modal-sweep-1-stepped", "Rings (Emilie Gillet, MIT), upstream in place", "DRIFT 40 to 60 %, SHAPE 80 %", 0, [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 0, 0, 1, 0.4f, 0.6f); } },
        { "modal-sweep-3-at-rest", "Rings (Emilie Gillet, MIT), upstream in place", "DRIFT 40 to 60 %, SHAPE 80 %", 0, [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 0, 0, 3, 0.4f, 0.6f); } },
        { "korupt-port-as-written", "WILDBAND's port of vcv-tapestry's Korupt (GPL-3.0-or-later)", "corrections off", sizeof (korupt::Channel), [] (const Buf& x, const std::vector<EnvFrame>* w) { return koruptPortRender (x, w, korupt::Corrections {}); } },
        { "korupt-port-corrected", "WILDBAND's port of vcv-tapestry's Korupt (GPL-3.0-or-later)", "C1 to C3, as the instrument plays it", sizeof (korupt::Channel), [] (const Buf& x, const std::vector<EnvFrame>* w) { return koruptPortRender (x, w, korupt::Corrections::all()); } },
        { "korupt-check-lab-trigger", "WILDBAND's port of vcv-tapestry's Korupt (GPL-3.0-or-later)", "as written, this lab's trigger (a check against korupt-unverified/)", sizeof (korupt::Channel), koruptPortLabTrigger },
        { "dissolve-alone", "WILDBAND (D2)", "rolling granular delay, no resonator", [] { Dissolve d; d.prepare (fs); return d.memoryBytes(); }(), [] (const Buf& x, const std::vector<EnvFrame>* w) { return engineRender (x, w, Mode::Engine, 0, 1); } },
       #if WILDBAND_LAB_RACK
        { "korupt", "vcv-tapestry, in place (D1)", "as written, Rack SDK types", sizeof (ShortwavDSP::KoruptDSP) + sizeof (ShortwavDSP::KoruptInputStage), koruptRender },
       #endif
       #if WILDBAND_LAB_TAPESTRY
        { "wyrd-timefilter", "vcv-tapestry, in place (D3)", "as written; wet only", (size_t) shortwav::wyrd::TimeFilterExperiment::kMaxDelaySamples * 4 + (32768 + 24576 + 16384) * 4, wyrdRender },
       #endif
    };

    std::string report = "# Voice lab render report\n\nFixtures: synthesized, " + std::to_string (seconds) + " s, 48 kHz. Every file is level-matched to -23 dBFS RMS; a render below -70 dBFS is left as it is and reported as silent. WORLD is a scripted stand-in.\n"
                         "For the WILDBAND voices, ns/sample is the whole engine with that voice selected, not the voice alone.\n"
                         "Cost is one thread, no audio device: a comparison between voices, not a CoreAudio measurement.\n\n"
                         "| voice | origin | fixture | ns/sample | memory kB | level before matching dBFS | crest dB | WORLD on vs off dB | finite | file stem |\n|---|---|---|---|---|---|---|---|---|---|\n";
    if (argc > 2) voices.erase (std::remove_if (voices.begin(), voices.end(), [&] (const Voice& v) { return v.name.rfind (argv[2], 0) != 0; }), voices.end());
    int bad = 0;
    std::string notes;
    for (auto& v : voices)
        for (auto& f : fixtures)
        {
            const auto t0 = std::chrono::steady_clock::now();
            Stereo off = v.render (f.second, nullptr);
            const double ns = std::chrono::duration<double, std::nano> (std::chrono::steady_clock::now() - t0).count() / (double) N;
            Stereo on = v.render (f.second, &world);
            Stereo diff { Buf (N), Buf (N) };
            for (size_t i = 0; i < N; ++i) { diff.l[i] = on.l[i] - off.l[i]; diff.r[i] = on.r[i] - off.r[i]; }
            const double level = rms (off), change = rms (diff);
            const bool ok = finite (off) && finite (on);
            bad += ! ok;
            const std::string stem = std::string (f.first) + "__" + v.name;
            char line[512];
            std::snprintf (line, sizeof (line), "| %s | %s | %s | %.0f | %.0f | %.1f | %.1f | %s | %s | `%s` |\n", v.name.c_str(), v.origin.c_str(), f.first, ns, (double) v.memory / 1024.0,
                           20 * std::log10 (level + 1e-9), level > kSilent ? 20 * std::log10 (peak (off) / level) : 0.0,
                           level > kSilent ? (change < 1e-9 ? std::string ("no change") : std::to_string ((int) std::lrint (20 * std::log10 (change / level)))).c_str() : (change > kSilent ? "sound only with WORLD" : "silent"), ok ? "yes" : "NO", stem.c_str());
            report += line;
            for (auto* s : { &off, &on })
            {
                const double r = rms (*s);
                if (r > kSilent) { const float gain = (float) (kTarget / r); for (size_t i = 0; i < N; ++i) { s->l[i] *= gain; s->r[i] *= gain; } }
                if (peak (*s) > 1.0f) { const float trim = 0.999f / peak (*s); for (size_t i = 0; i < N; ++i) { s->l[i] *= trim; s->r[i] *= trim; } notes += "- `" + stem + "` would have clipped at the matched level and was turned down by " + std::to_string (-20 * std::log10 (trim)).substr (0, 3) + " dB.\n"; }
            }
            const std::string where = v.name == "korupt" ? dir + "/korupt-unverified" : dir;      // see the diagnostic in the report
            mkdir (where.c_str(), 0755);
            writeWav (where + "/" + stem + "__world-off.wav", off);
            writeWav (where + "/" + stem + "__world-on.wav", on);
           #if WILDBAND_LAB_RACK
            if (v.name == "korupt") { char k[200]; std::snprintf (k, sizeof (k), "|  |  | %s: mean lock %.2f, tracking %.2f, glitch %.3f (WORLD on) |  |  |  |  |  |  |  |\n", f.first, lastKorupt.lock, lastKorupt.tracking, lastKorupt.glitch); report += k; }
           #endif
        }

    if (! notes.empty()) report += "\nNot exactly level-matched:\n" + notes;
   #if WILDBAND_LAB_RACK
    {
        // Diagnostic: Korupt's core driven exactly as its own unit tests drive it (a 400 Hz square straight into
        // KoruptDSP, no input stage), then silence. This separates "the lab drives it wrongly" from "that is what it does".
        ShortwavDSP::KoruptDSP dsp;
        dsp.setSampleRate ((float) fs); dsp.reset();
        ShortwavDSP::KoruptParams p;
        double lock = 0, tracking = 0, maxLock = 0;
        for (int i = 0; i < 48000 * 4; ++i) { const int phase = i % 120; const auto r = dsp.process (phase < 60 ? 1.0f : -1.0f, phase == 0, phase < 60, p); if (i >= 48000) { lock += r.lock; tracking += r.tracking; maxLock = std::max (maxLock, (double) r.lock); } }
        ShortwavDSP::KoruptResult silent;
        for (int i = 0; i < 48000 * 4; ++i) silent = dsp.process (0.0f, false, false, p);
        ShortwavDSP::KoruptInputStage stage;
        stage.setSampleRate ((float) fs); stage.reset();
        ShortwavDSP::KoruptConditionedInput rest;
        for (int i = 0; i < 48000 * 2; ++i) rest = stage.process (0.0f);
        char line[600];
        std::snprintf (line, sizeof (line), "\n## Korupt diagnostic\n\nCore driven as in its own tests (400 Hz square, default parameters, 3 s): mean lock %.3f, highest lock %.3f, mean tracking %.2f. "
                       "Then 4 s of zero input straight into the core: tracking %.3f. Its input stage fed 2 s of silence settles at audio = %.3f, comparator = %.3f, envelope = %.3f "
                       "(the core is given that 'audio' value, so with the input stage in front it does not see silence as zero).\n", lock / (48000.0 * 3), maxLock, tracking / (48000.0 * 3), (double) silent.tracking, (double) rest.audio, (double) rest.comparator, (double) rest.envelope);
        report += line;
    }
   #endif
   #if WILDBAND_LAB_TAPESTRY
    report += "\n## Drift as a control source (INTERNAL modulation, not WORLD)\n\nResonator with PITCH and TONE driven by: nothing, Drift (vcv-tapestry, in place), a plain 0.21 Hz sine.\n\n| fixture | Drift vs none dB | sine vs none dB | Drift ns/sample (core alone) |\n|---|---|---|---|\n";
    for (auto& f : fixtures)
    {
        Stereo none = modulatedResonator (f.second, 0), drift = modulatedResonator (f.second, 1), sine = modulatedResonator (f.second, 2);
        auto difference = [&] (const Stereo& a) { Stereo d { Buf (N), Buf (N) }; for (size_t i = 0; i < N; ++i) { d.l[i] = a.l[i] - none.l[i]; d.r[i] = a.r[i] - none.r[i]; } const double n = rms (none); return n > kSilent ? 20 * std::log10 (rms (d) / n + 1e-9) : 0.0; };
        shortwav::drift::DriftCoreProcessor core;
        shortwav::drift::Controls dc;
        const auto t0 = std::chrono::steady_clock::now();
        float sink = 0;
        for (size_t i = 0; i < N; ++i) sink += core.process ({ 1.0f / (float) fs, 0.0f, false }, dc).outputVolts;
        const double ns = std::chrono::duration<double, std::nano> (std::chrono::steady_clock::now() - t0).count() / (double) N;
        char line[300];
        std::snprintf (line, sizeof (line), "| %s | %.0f | %.0f | %.0f%s |\n", f.first, difference (drift), difference (sine), ns, sink == 12345.0f ? " " : "");
        report += line;
        const std::string stem = std::string (f.first) + "__resonator";
        for (auto item : { std::pair<const char*, Stereo*> { "__mod-none.wav", &none }, { "__mod-drift.wav", &drift }, { "__mod-sine.wav", &sine } })
        {
            const double r = rms (*item.second);
            if (r > kSilent) { const float gain = (float) (kTarget / r); for (size_t i = 0; i < N; ++i) { item.second->l[i] *= gain; item.second->r[i] *= gain; } }
            writeWav (dir + "/" + stem + item.first, *item.second);
        }
    }
   #endif

    if (FILE* f = std::fopen ((dir + "/REPORT.md").c_str(), "w")) { std::fputs (report.c_str(), f); std::fclose (f); }
    std::fputs (report.c_str(), stdout);
    return bad;
}

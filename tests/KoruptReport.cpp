// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Stephane P. Pericat
//
// KORUPT's reports (docs/p1/KORUPT.md, sections 4 and 8): the pilot, KQ-05's worst case, the matched level, KQ-08's cost,
// KQ-09's lock table and KQ-10's aliasing figures. Reported, without thresholds, so not a ctest. Their methods were
// registered in KORUPT.md section 8 (d1840d2) before this was written or run.
//   wildband_korupt_report [pilot] [settle] [match] [cost] [lock] [alias]        the parts named, or all of them
#include "../src/Korupt.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace korupt;
using Cx = std::complex<double>;
using Wave = std::vector<float>;
static const double kPi = 3.14159265358979323846;

static double dbPow (double p) { return 10.0 * std::log10 (p + 1e-300); }
static double fromDb (double d) { return std::pow (10.0, d / 20.0); }
static float sineAt (long i, double fs, double hz, double level) { return (float) (level * std::sin (2.0 * kPi * hz * (double) i / fs)); }
static double harmonicPeak()       // the peak of sum(sin(n x) / n), n = 1..8, to set the tone's level by its peak
{
    static const double h = [] { double m = 0; for (int i = 0; i < 40000; ++i) { double s = 0; for (int n = 1; n <= 8; ++n) s += std::sin (2.0 * kPi * n * i / 40000.0) / n; m = std::max (m, std::abs (s)); } return m; }();
    return h;
}
/** Eight partials at 1/n (those below 0.45 fs), peak `level`. */
static float tone (long i, double fs, double hz, double level)
{
    double s = 0;
    for (int n = 1; n <= 8; ++n) if (n * hz < 0.45 * fs) s += std::sin (2.0 * kPi * n * hz * (double) i / fs) / n;
    return (float) (level * s / harmonicPeak());
}
static Corrections asWritten() { return {}; }
static Corrections c1Only() { return { true, false, false }; }
static const char* versionName (Corrections k) { return k.leak && k.envelope ? "C1-C3" : k.leak ? "C1" : "as written"; }

// ---- FFT (as tests/RingsTests.cpp) ------------------------------------------------------------------------------------
static void fft (std::vector<Cx>& a, bool inverse = false)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    static thread_local std::vector<Cx> tables[2][32];
    size_t bits = 0;
    while ((size_t) 1 << bits < n) ++bits;
    auto& w = tables[inverse ? 1 : 0][bits];
    if (w.size() != n / 2) { w.resize (n / 2); for (size_t i = 0; i < n / 2; ++i) w[i] = std::polar (1.0, (inverse ? 2.0 : -2.0) * kPi * (double) i / (double) n); }
    for (size_t len = 2; len <= n; len <<= 1)
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k) { const Cx u = a[i + k], v = a[i + k + len / 2] * w[k * (n / len)]; a[i + k] = u + v; a[i + k + len / 2] = u - v; }
}

// ---- the pilot ----------------------------------------------------------------------------------------------------------
struct Seg { long from, to; };                       // where the input plays
struct Fixture { std::string name; Wave x; std::vector<Seg> on; };

static Fixture sineFixture (std::string name, double fs, double hz, double level, std::vector<double> onSeconds, double total)
{
    Fixture f { std::move (name), Wave ((size_t) (fs * total), 0.f), {} };
    for (size_t k = 0; k + 1 < onSeconds.size(); k += 2)
    {
        const long a = (long) (fs * onSeconds[k]), b = (long) (fs * onSeconds[k + 1]);
        for (long i = a; i < b; ++i) f.x[(size_t) i] = sineAt (i - a, fs, hz, level);
        f.on.push_back ({ a, b });
    }
    return f;
}
/** Synthetic speech-like (not speech): a glottal pulse train at 110 to 140 Hz through three formant resonators, syllables of
    0.18 to 0.30 s under a half-sine envelope, phrases of 3 to 6 syllables, pauses of 0.2 to 0.6 s. Peak `level`. */
static Wave speechLike (double fs, double seconds, double level)
{
    std::mt19937 g (2026);
    std::uniform_real_distribution<double> u (0.0, 1.0);
    static const double vowels[5][3] = { { 730, 1090, 2440 }, { 270, 2290, 3010 }, { 530, 1840, 2480 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
    const long n = (long) (fs * seconds);
    std::vector<double> y ((size_t) n, 0.0);
    double z1[3] = {}, z2[3] = {}, phase = 0.0;
    const double* v = vowels[0];
    auto resonate = [&] (double x)
    {
        double out = 0;
        for (int f = 0; f < 3; ++f)
        {
            const double r = std::exp (-kPi * (80.0 + 40.0 * f) / fs), w = 2.0 * kPi * v[f] / fs;
            const double yv = x * (1.0 - r) + 2.0 * r * std::cos (w) * z1[f] - r * r * z2[f];
            z2[f] = z1[f]; z1[f] = yv; out += yv / (f + 1);
        }
        return out;
    };
    long i = 0;
    while (i < n)
    {
        const int syllables = 3 + (int) (u (g) * 4.0);
        for (int s = 0; s < syllables && i < n; ++s)
        {
            const long len = (long) (fs * (0.18 + 0.12 * u (g)));
            v = vowels[(int) (u (g) * 5.0) % 5];
            const double f0 = 110.0 + 30.0 * u (g);
            for (long k = 0; k < len && i < n; ++k, ++i)
            {
                phase += f0 * (1.0 + 0.03 * std::sin (2.0 * kPi * 5.0 * (double) i / fs)) / fs;
                double pulse = 0.0;
                if (phase >= 1.0) { phase -= 1.0; pulse = 1.0; }
                y[(size_t) i] = resonate (pulse * std::sin (kPi * (double) k / (double) len));
            }
        }
        const long pause = (long) (fs * (0.2 + 0.4 * u (g)));
        for (long k = 0; k < pause && i < n; ++k, ++i) y[(size_t) i] = resonate (0.0);
    }
    double peak = 0;
    for (double s : y) peak = std::max (peak, std::abs (s));
    Wave out ((size_t) n);
    for (long k = 0; k < n; ++k) out[(size_t) k] = (float) (y[(size_t) k] * level / peak);
    return out;
}

/** Every output of one run, for the measures. */
struct Trace { Wave tracking, mixed, peak; std::vector<uint8_t> zero; Wave lock, glitch, vco; };
static Trace play (double fs, Corrections k, const Params& p, const Wave& x)
{
    Channel ch;
    ch.corrections = k;
    ch.params = p;
    ch.prepare ((float) fs);
    ch.reset();
    Trace t;
    const size_t n = x.size();
    t.tracking.resize (n); t.mixed.resize (n); t.peak.resize (n); t.zero.resize (n); t.lock.resize (n); t.glitch.resize (n); t.vco.resize (n);
    for (size_t i = 0; i < n; ++i)
    {
        const Result r = ch.process (x[i]);
        float peak = 0.f; bool z = true;
        for (float v : { r.mixed, r.square, r.oscillator, r.subharmonic, r.lock, r.tracking, r.glitch }) { peak = std::max (peak, std::abs (v)); z = z && v == 0.f; }
        t.tracking[i] = r.tracking; t.mixed[i] = r.mixed; t.peak[i] = peak; t.zero[i] = z; t.lock[i] = r.lock; t.glitch[i] = r.glitch; t.vco[i] = ch.core().vcoFrequency();
    }
    return t;
}

struct OnStats { double rise = -1, plateau = 0, rmsDb = -300; };
struct OffStats { double hold = -1, mixed60 = -1, all60 = -1, all120 = -1, zero = -1, minTracking = 1, length = 0; };
static OnStats onStats (const Trace& t, double fs, Seg s)
{
    OnStats o;
    const long tail = std::max (s.from, s.to - (long) (0.5 * fs));
    Wave last (t.tracking.begin() + tail, t.tracking.begin() + s.to);
    std::nth_element (last.begin(), last.begin() + (long) last.size() / 2, last.end());
    o.plateau = last[last.size() / 2];
    if (o.plateau >= 0.02) for (long i = s.from; i < s.to; ++i) if (t.tracking[(size_t) i] >= 0.9f * (float) o.plateau) { o.rise = (double) (i - s.from) / fs; break; }
    double sum = 0; long count = 0;
    for (long i = s.from + (long) (0.2 * fs); i < s.to; ++i) { sum += (double) t.mixed[(size_t) i] * t.mixed[(size_t) i]; ++count; }
    o.rmsDb = dbPow (sum / (double) std::max (1L, count));
    return o;
}
/** After the input stops (from `a` to `b`): when each measure was last true, as seconds after `a`; -1: still true at `b`. */
static OffStats offStats (const Trace& t, double fs, long a, long b)
{
    OffStats o;
    o.length = (double) (b - a) / fs;
    long hold = a - 1, mixed60 = a - 1, all60 = a - 1, all120 = a - 1, zero = a - 1;
    for (long i = a; i < b; ++i)
    {
        const size_t j = (size_t) i;
        o.minTracking = std::min (o.minTracking, (double) t.tracking[j]);
        if (t.tracking[j] >= 0.1f) hold = i;
        if (std::abs (t.mixed[j]) > 1.0e-3f) mixed60 = i;
        if (t.peak[j] > 1.0e-3f) all60 = i;
        if (t.peak[j] > 1.0e-6f) all120 = i;
        if (! t.zero[j]) zero = i;
    }
    auto at = [&] (long last) { return last == b - 1 ? -1.0 : (double) (last + 1 - a) / fs; };
    o.hold = at (hold); o.mixed60 = at (mixed60); o.all60 = at (all60); o.all120 = at (all120); o.zero = at (zero);
    return o;
}
static std::string secs (double s, double length) { char b[32]; if (s < 0) std::snprintf (b, sizeof b, "> %.1f s", length); else std::snprintf (b, sizeof b, "%.3f s", s); return b; }

static void pilot()
{
    const double fs = 48000.0;
    std::printf ("\n## The pilot (48 kHz; glide, RATE 0.35, every other control at its default)\n\n");
    std::printf ("Input-on columns: tracking's rise (to 0.9 of its plateau), the plateau, the mixed output's RMS while it plays (from 0.2 s).\n");
    std::printf ("After the input stops (exact zero): tracking's hold (until < 0.1 for good); when the mixed output stays below -60 dBFS; when every\n");
    std::printf ("output (mixed, the three voices, lock, tracking, glitch) stays below -60 and -120 dBFS; when every output is exactly zero.\n\n");
    std::vector<Fixture> fixtures;
    for (double d : { -60.0, -50.0, -40.0, -30.0, -20.0 })
        fixtures.push_back (sineFixture ("sine 220 Hz at " + std::to_string ((int) d) + " dBFS", fs, 220.0, fromDb (d), { 0.0, 3.0 }, 11.0));
    {
        Fixture f { "plucks 330 Hz, peak -6 dBFS, every 0.5 s", Wave ((size_t) (fs * 11.0), 0.f), { { 0, (long) (fs * 3.0) } } };
        for (long i = 0; i < (long) (fs * 3.0); ++i)
        {
            const double t = std::fmod ((double) i / fs, 0.5), env = t < 0.005 ? t / 0.005 : std::exp (-(t - 0.005) / 0.08);
            f.x[(size_t) i] = (float) (env * sineAt (i, fs, 330.0, 0.5));
        }
        fixtures.push_back (f);
    }
    {
        Fixture f { "synthetic speech-like, peak -6 dBFS", speechLike (fs, 4.0, 0.5), { { 0, (long) (fs * 4.0) } } };
        double sum = 0; for (float v : f.x) sum += (double) v * v;
        f.name += " (RMS " + std::to_string ((int) std::lround (dbPow (sum / (double) f.x.size()))) + " dBFS)";
        f.x.resize ((size_t) (fs * 12.0), 0.f);
        fixtures.push_back (f);
    }
    {
        Fixture f { "sustained tone 220 Hz, 8 partials, peak -12 dBFS", Wave ((size_t) (fs * 11.0), 0.f), { { 0, (long) (fs * 3.0) } } };
        for (long i = 0; i < (long) (fs * 3.0); ++i) f.x[(size_t) i] = tone (i, fs, 220.0, fromDb (-12.0));
        fixtures.push_back (f);
    }
    for (double g : { 0.1, 0.3, 1.0, 2.0, 5.0 })
    {
        char name[64]; std::snprintf (name, sizeof name, "sine 220 Hz at -12 dBFS, a gap of %.1f s", g);
        fixtures.push_back (sineFixture (name, fs, 220.0, fromDb (-12.0), { 0.0, 1.0, 1.0 + g, 2.0 + g }, 10.0 + g));
    }

    std::printf ("| fixture | version | rise | plateau | RMS playing | hold | mixed < -60 | all < -60 | all < -120 | all exactly 0 |\n|---|---|---|---|---|---|---|---|---|---|\n");
    for (const auto& f : fixtures)
        for (Corrections k : { asWritten(), Corrections::all() })
        {
            const Trace t = play (fs, k, {}, f.x);
            const OnStats on = onStats (t, fs, f.on.front());
            const OffStats off = offStats (t, fs, f.on.back().to, (long) f.x.size());
            std::printf ("| %s | %s | %s | %.2f | %.1f dBFS | %s | %s | %s | %s | %s |\n", f.name.c_str(), versionName (k), on.rise < 0 ? "none" : secs (on.rise, 0).c_str(),
                         on.plateau, on.rmsDb, secs (off.hold, off.length).c_str(), secs (off.mixed60, off.length).c_str(), secs (off.all60, off.length).c_str(),
                         secs (off.all120, off.length).c_str(), secs (off.zero, off.length).c_str());
            if (f.on.size() == 2)       // a gap: what happened inside it, and the input's return
            {
                const OffStats gap = offStats (t, fs, f.on[0].to, f.on[1].from);
                const OnStats back = onStats (t, fs, f.on[1]);
                std::printf ("| ... inside the gap | %s | back: %s | %.2f | %.1f dBFS | %s | %s | %s | %s | %s (lowest tracking %.3f) |\n", versionName (k),
                             back.rise < 0 ? "none" : secs (back.rise, 0).c_str(), back.plateau, back.rmsDb, secs (gap.hold, gap.length).c_str(), secs (gap.mixed60, gap.length).c_str(),
                             secs (gap.all60, gap.length).c_str(), secs (gap.all120, gap.length).c_str(), secs (gap.zero, gap.length).c_str(), gap.minTracking);
            }
        }
}

// ---- KQ-05's worst case ---------------------------------------------------------------------------------------------------
static void settle()
{
    std::printf ("\n## KQ-05's worst case (C1 to C3): 1 s of input, then exact zero for 14 s\n\n");
    std::printf ("Grid: 44.1, 48 and 96 kHz; glide and vibrato; RATE 0, 0.35, 0.65, 1; a 220 Hz sine and a 220 Hz tone (8 partials) at peaks of -24, -12, -2 dBFS.\n\n");
    struct Worst { double s = -1; std::string where; };
    Worst w60, w120, wZero;
    std::map<int, Worst> byLevel120, byLevelZero;
    int runs = 0, unsettled = 0;
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (bool vibrato : { false, true })
            for (float rate : { 0.f, 0.35f, 0.65f, 1.f })
                for (int shape = 0; shape < 2; ++shape)
                    for (double level : { -24.0, -12.0, -2.0 })
                    {
                        Wave x ((size_t) (fs * 15.0), 0.f);
                        for (long i = 0; i < (long) fs; ++i) x[(size_t) i] = shape == 0 ? sineAt (i, fs, 220.0, fromDb (level)) : tone (i, fs, 220.0, fromDb (level));
                        Params p; p.vibratoMode = vibrato; p.rate = rate;
                        const Trace t = play (fs, Corrections::all(), p, x);
                        const OffStats o = offStats (t, fs, (long) fs, (long) x.size());
                        ++runs;
                        unsettled += o.zero < 0;
                        char where[160];
                        std::snprintf (where, sizeof where, "%.1f kHz, %s, RATE %.2f, %s at %d dBFS", fs / 1000.0, vibrato ? "vibrato" : "glide", rate, shape == 0 ? "sine" : "tone", (int) level);
                        auto worse = [&] (Worst& m, double v) { if (v < 0) v = 99.0; if (v > m.s) { m.s = v; m.where = where; } };
                        worse (w60, o.mixed60); worse (w120, o.all120); worse (wZero, o.zero);
                        worse (byLevel120[(int) level], o.all120); worse (byLevelZero[(int) level], o.zero);
                    }
    std::printf ("%d runs; %d not exactly zero by 14 s.\n\n", runs, unsettled);
    std::printf ("| measure | worst | where |\n|---|---|---|\n");
    std::printf ("| mixed output below -60 dBFS | %.3f s | %s |\n", w60.s, w60.where.c_str());
    std::printf ("| every output below -120 dBFS | %.3f s | %s |\n", w120.s, w120.where.c_str());
    std::printf ("| every output exactly zero | %.3f s | %s |\n\n", wZero.s, wZero.where.c_str());
    std::printf ("By the level that stopped (worst over the rest of the grid):\n\n| peak | below -120 dBFS | exactly zero |\n|---|---|---|\n");
    for (auto& [level, m] : byLevel120) std::printf ("| %d dBFS | %.3f s | %.3f s |\n", level, m.s, byLevelZero[level].s);
    auto bound = [] (double s) { return std::ceil (s * 1.5 * 10.0 - 1e-9) / 10.0; };
    std::printf ("\nKQ-05's rule (worst x 1.5, rounded up to 0.1 s): below -120 dBFS within %.1f s; exactly zero within %.1f s.\n", bound (w120.s), bound (wZero.s));
}

// ---- matched levels (KD1) -----------------------------------------------------------------------------------------------
static void match()
{
    const double fs = 48000.0;
    std::printf ("\n## Matched levels (KD1): the original's trim, where tracking is fully open in both versions\n\n");
    std::printf ("48 kHz, default controls. The mixed output's RMS from 1 s to 4 s; a fixture counts only if tracking is at least 0.99 there in both versions.\n");
    std::printf ("Trim = corrected RMS / original RMS (dB), to be applied to the original only.\n\n");
    std::printf ("| fixture | mode | original | corrected | trim | counted |\n|---|---|---|---|---|---|\n");
    std::vector<double> trims;
    struct F { std::string name; std::function<float (long)> at; };
    std::vector<F> fixtures;
    for (double level : { -20.0, -12.0 })
        for (double hz : { 110.0, 220.0, 440.0 })
            fixtures.push_back ({ "tone " + std::to_string ((int) hz) + " Hz, peak " + std::to_string ((int) level) + " dBFS", [=] (long i) { return tone (i, fs, hz, fromDb (level)); } });
    fixtures.push_back ({ "chord 220, 277.2, 330 Hz, peak -12 dBFS", [=] (long i) { return (tone (i, fs, 220.0, 1.0) + tone (i, fs, 277.18, 1.0) + tone (i, fs, 329.63, 1.0)) * (float) (fromDb (-12.0) / 2.2); } });
    for (const auto& f : fixtures)
        for (bool vibrato : { false, true })
        {
            Wave x ((size_t) (fs * 4.0));
            for (size_t i = 0; i < x.size(); ++i) x[i] = f.at ((long) i);
            Params p; p.vibratoMode = vibrato;
            double rms[2]; bool open = true;
            for (int v = 0; v < 2; ++v)
            {
                const Trace t = play (fs, v == 0 ? asWritten() : Corrections::all(), p, x);
                double sum = 0;
                for (size_t i = (size_t) fs; i < x.size(); ++i) { sum += (double) t.mixed[i] * t.mixed[i]; open = open && t.tracking[i] >= 0.99f; }
                rms[v] = std::sqrt (sum / (double) (x.size() - (size_t) fs));
            }
            const double trim = 20.0 * std::log10 (rms[1] / rms[0]);
            if (open) trims.push_back (trim);
            std::printf ("| %s | %s | %.2f dBFS | %.2f dBFS | %+.2f dB | %s |\n", f.name.c_str(), vibrato ? "vibrato" : "glide", 20.0 * std::log10 (rms[0]), 20.0 * std::log10 (rms[1]), trim, open ? "yes" : "no: tracking below 0.99");
        }
    if (trims.empty()) { std::printf ("\nNo fixture had tracking fully open in both versions: no trim.\n"); return; }
    std::sort (trims.begin(), trims.end());
    const double median = trims.size() % 2 ? trims[trims.size() / 2] : 0.5 * (trims[trims.size() / 2 - 1] + trims[trims.size() / 2]);
    std::printf ("\n%zu fixtures counted. Median trim %+.2f dB; spread %.2f dB (%+.2f to %+.2f).%s\n", trims.size(), median, trims.back() - trims.front(), trims.front(), trims.back(),
                 trims.back() - trims.front() > 2.0 ? " The spread exceeds 2 dB: reported, not forced into one number." : "");
    Wave quiet ((size_t) (fs * 3.0), 0.f);
    const Trace t = play (fs, asWritten(), {}, quiet);
    double sum = 0; for (size_t i = (size_t) fs; i < quiet.size(); ++i) sum += (double) t.mixed[i] * t.mixed[i];
    std::printf ("On silence the original plays at %.1f dBFS RMS (F3); the corrected version is exactly silent: no trim can match them there.\n", dbPow (sum / (double) (quiet.size() - (size_t) fs)));
}

// ---- KQ-08's cost -------------------------------------------------------------------------------------------------------
static void cost()
{
    std::printf ("\n## KQ-08's cost: nanoseconds per sample, best of five (10 s of a moving programme), this machine, Release\n\n| rate | as written | C1-C3 |\n|---|---|---|\n");
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        Wave x ((size_t) (fs * 10.0));
        for (size_t i = 0; i < x.size(); ++i) x[i] = tone ((long) i, fs, 110.0 + 330.0 * (double) i / (double) x.size(), 0.5) + 0.05f * sineAt ((long) i, fs, 3.1, 1.0);
        double best[2] = { 1e9, 1e9 };
        volatile float sink = 0.f;
        for (int v = 0; v < 2; ++v)
            for (int round = 0; round < 5; ++round)
            {
                Channel ch;
                ch.corrections = v == 0 ? asWritten() : Corrections::all();
                ch.prepare ((float) fs);
                ch.reset();
                float acc = 0.f;
                const auto a = std::chrono::steady_clock::now();
                for (float s : x) acc += ch.process (s).mixed;
                const auto b = std::chrono::steady_clock::now();
                sink = sink + acc;
                best[v] = std::min (best[v], std::chrono::duration<double, std::nano> (b - a).count() / (double) x.size());
            }
        std::printf ("| %.1f kHz | %.1f ns | %.1f ns |\n", fs / 1000.0, best[0], best[1]);
    }
}

// ---- KQ-09: lock, hunting, octave jumps, glitch rate ---------------------------------------------------------------------
struct LockStats { double vcoLow = 0, vcoHigh = 0, hunting = 0, capLow = 0, capHigh = 0, meanLock = 0, maxLock = 0, jumps = 0, glitches = 0; };
/** One second of silence, then 3 s of the fixture; measured over the last 2 s. */
static LockStats lockRun (double fs, Corrections k, const Params& p, const std::function<float (long)>& at)
{
    Channel ch;
    ch.corrections = k;
    ch.params = p;
    ch.prepare ((float) fs);
    ch.reset();
    const long start = (long) (2.0 * fs), end = (long) (4.0 * fs), ms = (long) (fs / 1000.0);
    LockStats s;
    s.vcoLow = s.capLow = 1e9; s.vcoHigh = s.capHigh = -1e9;
    std::vector<float> perMs;
    bool wasJump = false, wasHigh = false;
    double lockSum = 0;
    for (long i = 0; i < end; ++i)
    {
        const Result r = ch.process (i < (long) fs ? 0.f : at (i - (long) fs));
        if (i < start) continue;
        const double vco = ch.core().vcoFrequency(), cap = ch.core().loopCapacitor();
        s.vcoLow = std::min (s.vcoLow, vco); s.vcoHigh = std::max (s.vcoHigh, vco);
        s.capLow = std::min (s.capLow, cap); s.capHigh = std::max (s.capHigh, cap);
        lockSum += r.lock; s.maxLock = std::max (s.maxLock, (double) r.lock);
        const bool high = r.glitch > 0.5f;
        s.glitches += high && ! wasHigh;
        wasHigh = high;
        if ((i - start) % ms == 0)
        {
            perMs.push_back ((float) vco);
            if (perMs.size() > 10)
            {
                const double ratio = perMs.back() / std::max (1e-6f, perMs[perMs.size() - 11]);
                const bool jump = ratio >= 1.9 || ratio <= 1.0 / 1.9;
                s.jumps += jump && ! wasJump;
                wasJump = jump;
            }
        }
    }
    const double seconds = (double) (end - start) / fs;
    s.meanLock = lockSum / (double) (end - start);
    s.hunting = std::log2 (std::max (1e-6, s.vcoHigh) / std::max (1e-6, s.vcoLow));
    s.jumps /= seconds; s.glitches /= seconds;
    return s;
}

static void lock()
{
    std::printf ("\n## KQ-09: lock, hunting, octave jumps and glitches (1 s of silence, then 3 s of the fixture; the last 2 s measured)\n\n");
    std::printf ("Hunting: log2 of the VCO's highest over its lowest frequency (octaves). Octave jumps: the VCO changing by 1.9x or more within 10 ms, per\n");
    std::printf ("second. Glitch rate: GLITCH rising through 0.5, per second. Every other control at its default.\n\n");
    struct Fx { const char* name; std::function<float (long, double)> at; };
    const Fx fixtures[] = {
        { "sine 220 Hz, 0.5", [] (long i, double fs) { return sineAt (i, fs, 220.0, 0.5); } },
        { "sine 110 Hz, 0.25", [] (long i, double fs) { return sineAt (i, fs, 110.0, 0.25); } },
        { "tone 330 Hz, peak 0.5", [] (long i, double fs) { return tone (i, fs, 330.0, 0.5); } },
    };
    // Does the loop depend on the oscillator's program? Compared exactly; rows collapse only where it does not.
    int combos = 0, independent = 0;
    std::printf ("| rate | mode | RATE | version | fixture | VCO, Hz | hunting | capacitor | mean lock | highest lock | octave jumps/s | glitches/s |\n|---|---|---|---|---|---|---|---|---|---|---|---|\n");
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (bool vibrato : { false, true })
            for (float rate : { 0.f, 0.35f, 0.65f, 1.f })
                for (Corrections k : { asWritten(), c1Only(), Corrections::all() })
                    for (const Fx& f : fixtures)
                    {
                        LockStats byProgram[3];
                        const int programs[3] = { 0, 4, 7 };
                        for (int q = 0; q < 3; ++q)
                        {
                            Params p; p.vibratoMode = vibrato; p.rate = rate; p.oscillatorProgram = programs[q];
                            byProgram[q] = lockRun (fs, k, p, [&] (long i) { return f.at (i, fs); });
                        }
                        ++combos;
                        auto same = [] (const LockStats& a, const LockStats& b) { return a.vcoLow == b.vcoLow && a.vcoHigh == b.vcoHigh && a.meanLock == b.meanLock && a.maxLock == b.maxLock && a.jumps == b.jumps && a.glitches == b.glitches; };
                        const bool collapse = same (byProgram[0], byProgram[1]) && same (byProgram[0], byProgram[2]);
                        independent += collapse;
                        for (int q = 0; q < (collapse ? 1 : 3); ++q)
                        {
                            const LockStats& s = byProgram[q];
                            char v[40]; std::snprintf (v, sizeof v, "%s%s", versionName (k), collapse ? "" : (" program " + std::to_string (programs[q])).c_str());
                            std::printf ("| %.1f kHz | %s | %.2f | %s | %s | %.1f to %.1f | %.2f oct | %.4f to %.4f | %.3f | %.3f | %.1f | %.1f |\n", fs / 1000.0, vibrato ? "vibrato" : "glide", rate, v, f.name,
                                         s.vcoLow, s.vcoHigh, s.hunting, s.capLow, s.capHigh, s.meanLock, s.maxLock, s.jumps, s.glitches);
                        }
                    }
    std::printf ("\nThe oscillator's program (0, 4, 7): the loop's measures identical across the three in %d of %d settings (rows collapsed there; each program shown elsewhere).\n", independent, combos);
}

// ---- KQ-10: Korupt's own aliasing -----------------------------------------------------------------------------------------
static double besselI0 (double x) { double s = 1.0, t = 1.0; for (int k = 1; k < 200; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; if (t < 1e-21 * s) break; } return s; }
static std::vector<double> kaiser (size_t n, double beta)
{
    std::vector<double> w (n);
    const double d = besselI0 (beta);
    for (size_t i = 0; i < n; ++i) { const double r = 2.0 * (double) i / (double) (n - 1) - 1.0; w[i] = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / d; }
    return w;
}
/** The window's highest sidelobe (dB below its peak) and its main lobe's half-width (bins). */
static std::pair<double, double> windowShape (const std::vector<double>& w)
{
    const size_t pad = 8;
    std::vector<Cx> a (w.size() * pad);
    for (size_t i = 0; i < w.size(); ++i) a[i] = w[i];
    fft (a);
    const double peak = std::norm (a[0]);
    size_t b = 1;
    while (b < a.size() / 2 && std::norm (a[b + 1]) < std::norm (a[b])) ++b;
    double side = 0;
    for (size_t j = b; j < a.size() / 2; ++j) side = std::max (side, std::norm (a[j]));
    return { dbPow (side / peak), (double) b / (double) pad };
}

/** Energy in 20 Hz to 19.5 kHz away from the harmonics of f0 (within `guard` bins of one), relative to all of it, in dB. */
static double inharmonic (const std::vector<double>& x, double fs, double f0, const std::vector<double>* window, double guard)
{
    const size_t n = x.size();
    double mean = 0; for (double v : x) mean += v; mean /= (double) n;
    std::vector<Cx> a (n);
    for (size_t i = 0; i < n; ++i) a[i] = (x[i] - mean) * (window != nullptr ? (*window)[i] : 1.0);
    fft (a);
    double harmonic = 0, other = 0;
    for (size_t b = 1; b < n / 2; ++b)
    {
        const double f = (double) b * fs / (double) n;
        if (f < 20.0 || f > 19500.0) continue;
        const double h = f / f0, nearest = std::round (h);
        const bool near = nearest >= 1.0 && std::abs ((h - nearest) * f0 * (double) n / fs) <= guard + 1e-6;
        (near ? harmonic : other) += std::norm (a[b]);
    }
    return dbPow (other / (harmonic + other));
}
/** Everything above `cut` removed (an FFT brick wall over the whole capture, zero phase), then every factor-th sample. */
static std::vector<double> brickWall (const std::vector<double>& x, double fs, int factor, double cut)
{
    const size_t n = x.size();
    std::vector<Cx> a (n);
    for (size_t i = 0; i < n; ++i) a[i] = x[i];
    fft (a);
    for (size_t b = 0; b < n; ++b) if ((double) std::min (b, n - b) * fs / (double) n > cut) a[b] = 0.0;
    fft (a, true);
    std::vector<double> y (n / (size_t) factor);
    for (size_t j = 0; j < y.size(); ++j) y[j] = a[j * (size_t) factor].real() / (double) n;
    return y;
}
static std::vector<double> middle (const std::vector<double>& x, size_t n) { return std::vector<double> (x.begin() + (long) ((x.size() - n) / 2), x.begin() + (long) ((x.size() - n) / 2 + n)); }
/** The fundamental from rising crossings of the mean over the capture. */
static double fundamental (const std::vector<double>& x, double fs)
{
    double mean = 0; for (double v : x) mean += v; mean /= (double) x.size();
    long first = -1, last = -1, count = 0;
    for (size_t i = 1; i < x.size(); ++i)
        if (x[i - 1] < mean && x[i] >= mean)
        {
            if (first < 0) first = (long) i;
            last = (long) i; ++count;
        }
    return count < 2 ? 0.0 : (double) (count - 1) * fs / (double) (last - first);
}

enum class Voice { square, oscillator, subharmonic, mixed };
static const char* voiceName (Voice v) { return v == Voice::square ? "square" : v == Voice::oscillator ? "oscillator" : v == Voice::subharmonic ? "subharmonic" : "mixed"; }
static float pick (const Result& r, Voice v) { return v == Voice::square ? r.square : v == Voice::oscillator ? r.oscillator : v == Voice::subharmonic ? r.subharmonic : r.mixed; }
/** A voice at fs·factor, the input a sine at `hz`, after `settle` seconds: `samples` samples (at fs·factor). shift delays the input by one sample. */
static std::vector<double> capture (double fs, int factor, Corrections k, const Params& p, double hz, double level, Voice v, double settle, size_t samples, bool shift = false, std::vector<double>* vco = nullptr, std::vector<double>* lockOut = nullptr)
{
    const double rate = fs * factor;
    Channel ch;
    ch.corrections = k;
    ch.params = p;
    ch.prepare ((float) rate);
    ch.reset();
    const long skip = (long) (settle * rate);
    std::vector<double> y (samples);
    for (long i = 0; i < skip + (long) samples; ++i)
    {
        const long j = shift ? i - 1 : i;
        const Result r = ch.process (j < 0 ? 0.f : sineAt (j, rate, hz, level));
        if (i < skip) continue;
        y[(size_t) (i - skip)] = pick (r, v);
        if (vco != nullptr) vco->push_back (ch.core().vcoFrequency());
        if (lockOut != nullptr) lockOut->push_back (r.lock);
    }
    return y;
}

static void alias()
{
    const size_t N = 65536;
    const auto kw = kaiser (N, 18.0);
    const auto shape = windowShape (kw);
    const double guard = std::ceil (shape.second) + 2.0;
    std::printf ("\n## KQ-10: Korupt's own aliasing, reported for KD4 (no threshold; not RP-21)\n\n");
    std::printf ("N = %zu. Kaiser window, beta 18: highest sidelobe %.1f dB, main lobe half-width %.1f bins; bins within %.0f of a harmonic are excluded.\n", N, shape.first, shape.second, guard);
    std::printf ("8x: the voice computed at 8x the rate, an FFT brick wall at 19.5 kHz over 4N samples (at the base rate), decimated, the middle N analysed.\n");
    std::printf ("Figures: energy in 20 Hz to 19.5 kHz that is not harmonic, relative to the voice's, dB. Lower is cleaner.\n\n");

    std::printf ("### (a) Spectral aliasing with the fundamental held fixed\n\n| rate | voice | version | fundamental | native | 8x, band-limited | analyser floor, native / 8x | naive square, native (positive control) / at 8x through the same path |\n|---|---|---|---|---|---|---|---|\n");
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        long kBin = std::lround (220.0 * (double) N / fs); if (kBin % 2 == 0) ++kBin;
        const double f0 = (double) kBin * fs / (double) N;              // coherent: kBin cycles in N samples, kBin odd
        // controls: a band-limited square (every odd harmonic below Nyquist, in float) and a naive one, coherent
        auto bandLimited = [&] (double rate, size_t n) { std::vector<double> y (n); for (size_t i = 0; i < n; ++i) { double s = 0; for (int h = 1; h * f0 < 0.5 * rate; h += 2) s += std::sin (2.0 * kPi * h * f0 * (double) i / rate) / h; y[i] = (double) (float) (s * 4.0 / kPi); } return y; };
        const double floorNative = inharmonic (bandLimited (fs, N), fs, f0, nullptr, 0.0);
        const double floor8 = inharmonic (middle (brickWall (bandLimited (8.0 * fs, 4 * 8 * N), 8.0 * fs, 8, 19500.0), N), fs, f0, nullptr, 0.0);
        std::vector<double> naive (N);
        for (size_t i = 0; i < N; ++i) naive[i] = std::sin (2.0 * kPi * f0 * (double) i / fs) >= 0.0 ? 1.0 : -1.0;
        const double naiveDb = inharmonic (naive, fs, f0, nullptr, 0.0);
        std::vector<double> naive8 (4 * 8 * N);
        for (size_t i = 0; i < naive8.size(); ++i) naive8[i] = std::sin (2.0 * kPi * f0 * (double) i / (8.0 * fs)) >= 0.0 ? 1.0 : -1.0;
        const double naive8Db = inharmonic (middle (brickWall (naive8, 8.0 * fs, 8, 19500.0), N), fs, f0, nullptr, 0.0);
        for (Corrections k : { asWritten(), Corrections::all() })
        {
            const auto native = capture (fs, 1, k, {}, f0, 0.5, Voice::square, 2.0, N);
            const auto high = middle (brickWall (capture (fs, 8, k, {}, f0, 0.5, Voice::square, 2.0, 4 * 8 * N), 8.0 * fs, 8, 19500.0), N);
            std::printf ("| %.1f kHz | square (a sine at %.2f Hz in, coherent) | %s | %.2f Hz | %.1f dB | %.1f dB | %.1f / %.1f dB | %.1f / %.1f dB |\n", fs / 1000.0, f0, versionName (k), f0,
                         inharmonic (native, fs, f0, nullptr, 0.0), inharmonic (high, fs, f0, nullptr, 0.0), floorNative, floor8, naiveDb, naive8Db);
        }
        // the oscillator and subharmonic voices as written in glide: the VCO stands still (F1); not coherent, so windowed
        for (Voice v : { Voice::oscillator, Voice::subharmonic })
        {
            const auto native = capture (fs, 1, asWritten(), {}, 220.0, 0.5, v, 2.0, N);
            const auto high = middle (brickWall (capture (fs, 8, asWritten(), {}, 220.0, 0.5, v, 2.0, 4 * 8 * N), 8.0 * fs, 8, 19500.0), N);
            const double fn = fundamental (native, fs), fh = fundamental (high, fs);
            std::vector<double> blNative (N), naiveV (N), naiveV8 (4 * 8 * N);
            for (size_t i = 0; i < naiveV8.size(); ++i) naiveV8[i] = std::sin (2.0 * kPi * fh * (double) i / (8.0 * fs)) >= 0.0 ? 1.0 : -1.0;
            for (size_t i = 0; i < N; ++i)
            {
                double s = 0; for (int h = 1; h * fn < 0.5 * fs; h += 2) s += std::sin (2.0 * kPi * h * fn * (double) i / fs) / h;
                blNative[i] = (double) (float) s;
                naiveV[i] = std::sin (2.0 * kPi * fn * (double) i / fs) >= 0.0 ? 1.0 : -1.0;
            }
            std::printf ("| %.1f kHz | %s (glide, VCO still) | as written | %.2f Hz (8x: %.2f) | %.1f dB | %.1f dB | %.1f dB (windowed, native) | %.1f / %.1f dB |\n", fs / 1000.0, voiceName (v), fn, fh,
                         inharmonic (native, fs, fn, &kw, guard), inharmonic (high, fs, fh, &kw, guard), inharmonic (blNative, fs, fn, &kw, guard), inharmonic (naiveV, fs, fn, &kw, guard),
                         inharmonic (middle (brickWall (naiveV8, 8.0 * fs, 8, 19500.0), N), fs, fh, &kw, guard));
        }
    }

    std::printf ("\n### (b) The loop's own rate dependence (glide, 220 Hz at 0.5; the VCO sampled every 1 ms over 3 s after 1 s)\n\n");
    std::printf ("Control: native against native with the input one sample later. Only differences beyond that spread are rate dependence.\n\n");
    std::printf ("| rate | version | run | VCO median | VCO 5th to 95th percentile | span | mean lock | octave jumps/s |\n|---|---|---|---|---|---|---|---|\n");
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (Corrections k : { c1Only(), Corrections::all() })
            for (int run = 0; run < 3; ++run)
            {
                const int factor = run == 2 ? 8 : 1;
                std::vector<double> vco, lk;
                capture (fs, factor, k, {}, 220.0, 0.5, Voice::mixed, 1.0, (size_t) (3.0 * fs * factor), run == 1, &vco, &lk);
                const size_t step = (size_t) (fs * factor / 1000.0);
                std::vector<double> perMs;
                for (size_t i = 0; i < vco.size(); i += step) perMs.push_back (vco[i]);
                double jumps = 0; bool was = false;
                for (size_t i = 10; i < perMs.size(); ++i) { const double r = perMs[i] / std::max (1e-6, perMs[i - 10]); const bool j = r >= 1.9 || r <= 1.0 / 1.9; jumps += j && ! was; was = j; }
                std::vector<double> sorted = perMs;
                std::sort (sorted.begin(), sorted.end());
                const double p5 = sorted[sorted.size() / 20], p50 = sorted[sorted.size() / 2], p95 = sorted[sorted.size() * 19 / 20];
                double lockMean = 0; for (double v : lk) lockMean += v; lockMean /= (double) lk.size();
                std::printf ("| %.1f kHz | %s | %s | %.1f Hz | %.1f to %.1f Hz | %.2f oct | %.3f | %.1f |\n", fs / 1000.0, versionName (k), run == 0 ? "native" : run == 1 ? "native, input 1 sample later (control)" : "8x",
                             p50, p5, p95, std::log2 (p95 / std::max (1e-6, p5)), lockMean, jumps / 3.0);
            }

    std::printf ("\n### (c) The raw difference, native against 8x (both band-limited at 19.5 kHz; not attributed to aliasing: it holds (b) too)\n\n");
    std::printf ("2^18 samples at the base rate after 1 s; the middle half compared. RMS of the difference relative to the native voice's RMS.\n\n");
    std::printf ("| rate | version | mixed | square | oscillator | subharmonic | control: native vs input 1 sample later, mixed |\n|---|---|---|---|---|---|---|\n");
    const size_t M = (size_t) 1 << 18;
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (Corrections k : { asWritten(), Corrections::all() })
        {
            auto rel = [&] (const std::vector<double>& a, const std::vector<double>& b)
            {
                const auto x = middle (a, M / 2), y = middle (b, M / 2);
                double d = 0, s = 0; for (size_t i = 0; i < x.size(); ++i) { d += (x[i] - y[i]) * (x[i] - y[i]); s += x[i] * x[i]; }
                return dbPow (d / (s + 1e-300));
            };
            double figures[4];
            int i = 0;
            for (Voice v : { Voice::mixed, Voice::square, Voice::oscillator, Voice::subharmonic })
            {
                const auto native = brickWall (capture (fs, 1, k, {}, 220.0, 0.5, v, 1.0, M), fs, 1, 19500.0);
                const auto high = brickWall (capture (fs, 8, k, {}, 220.0, 0.5, v, 1.0, 8 * M), 8.0 * fs, 8, 19500.0);
                figures[i++] = rel (native, high);
            }
            const auto a = brickWall (capture (fs, 1, k, {}, 220.0, 0.5, Voice::mixed, 1.0, M), fs, 1, 19500.0);
            const auto b = brickWall (capture (fs, 1, k, {}, 220.0, 0.5, Voice::mixed, 1.0, M, true), fs, 1, 19500.0);
            std::printf ("| %.1f kHz | %s | %.1f dB | %.1f dB | %.1f dB | %.1f dB | %.1f dB |\n", fs / 1000.0, versionName (k), figures[0], figures[1], figures[2], figures[3], rel (a, b));
        }
}

int main (int argc, char** argv)
{
    auto wanted = [&] (const char* part) { if (argc < 2) return true; for (int i = 1; i < argc; ++i) if (std::strcmp (argv[i], part) == 0) return true; return false; };
    std::printf ("# KORUPT reports (docs/p1/KORUPT.md, sections 4 and 8)\n");
    if (wanted ("pilot")) pilot();
    if (wanted ("settle")) settle();
    if (wanted ("match")) match();
    if (wanted ("cost")) cost();
    if (wanted ("lock")) lock();
    if (wanted ("alias")) alias();
    return 0;
}

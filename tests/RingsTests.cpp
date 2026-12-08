// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// P1-R acceptance gates that need no JUCE (docs/p1/RINGS-PRODUCTION-PLAN.md): RP-02 ... RP-07, RP-09, RP-22. ctest: wildband_rings_tests.
// Compiled with -fno-access-control: the gates look inside (Rings' own bypass, the delay), the product has no test hooks.
#include <vector>

/** RP-21: what leaves the converters, recorded or replaced (per thread). src/RingsPath.h calls it only where this macro is defined, which is here. */
struct Tap
{
    std::vector<float> l48, r48, l, r;      // Rings' own output; what the converter gives the device
    const std::vector<float>* putL = nullptr; const std::vector<float>* putR = nullptr;
    size_t at = 0;
    bool keep = false;      // KQ-12 (docs/p1/KORUPT.md): record Rings' own output in the replay too, to show the products enter after KORUPT
    static Tap*& now() { static thread_local Tap* t = nullptr; return t; }
    static void native (float a, float b) { if (auto* t = now(); t != nullptr && (t->putL == nullptr || t->keep)) { t->l48.push_back (a); t->r48.push_back (b); } }
    static void device (float& a, float& b)
    {
        auto* t = now();
        if (t == nullptr) return;
        if (t->putL == nullptr) { t->l.push_back (a); t->r.push_back (b); return; }
        a = t->at < t->putL->size() ? (*t->putL)[t->at] : 0.0f;
        b = t->at < t->putR->size() ? (*t->putR)[t->at] : 0.0f;
        ++t->at;
    }
};
#define WILDBAND_TEST_TAP Tap
#include "../src/Engine.h"
#include "Legacy.h"

#include <atomic>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <memory>
#include <mutex>
#include <pthread.h>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace wildband;
using Buf = std::vector<float>;

static int checks = 0, failures = 0;
static void check (bool ok, const std::string& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.c_str()); }

// ---- allocation on a given thread (malloc_logger, as in Tests.cpp)
using MallocLogger = void (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
extern "C" MallocLogger* malloc_logger;
static std::atomic<int> allocs { 0 };
static pthread_t watched;
static void countAllocs (uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) { if ((type & 2) != 0 && pthread_equal (pthread_self(), watched)) ++allocs; }

static Buf noiseBuf (size_t n, float a, unsigned seed) { Buf x (n); std::mt19937 g (seed); std::uniform_real_distribution<float> u (-a, a); for (auto& v : x) v = u (g); return x; }
static Buf broadcastLike (size_t n, unsigned seed)       // bursts and gaps; what the string model's noise then colours
{
    Buf x (n);
    std::mt19937 g (seed);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    float lp = 0, env = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / 48000.0;
        const float gate = std::fmod (t, 0.45) < 0.28 ? 1.0f : 0.0f;
        env += (gate > env ? 0.004f : 0.0006f) * (gate - env);
        lp += 0.2f * (u (g) - lp);
        x[i] = env * (0.3f * (float) std::sin (2.0 * 3.14159265358979 * 110.0 * t) + 0.4f * lp);
    }
    return x;
}
static RingsVoice::Params stringParams (float note = 48.0f) { RingsVoice::Params p; p.model = RingsVoice::kString; p.note = note; p.structure = 0.95f; p.brightness = 0.6f; p.damping = 0.7f; p.position = 0.3f; return p; }
/** The 8 s the noise of a dispersive string shapes, in two channels one after the other. */
struct Run
{
    RingsVoice voice;
    RingsVoice::Params p = stringParams();
    Buf x = broadcastLike (48000 * 2, 1), y;
    size_t at = 0;
    Run (float note = 48.0f, unsigned seed = 1) { p.note = note; x = broadcastLike (48000 * 2, seed); y.reserve (2 * x.size()); }
    void step (size_t n) { for (size_t i = 0; i < n && at < x.size(); ++i, ++at) { float l, r; voice.process (x[at], l, r, p); y.push_back (l); y.push_back (r); } }
    bool done() const { return at >= x.size(); }
};
static Buf alone (float note = 48.0f, unsigned seed = 1) { Run r (note, seed); while (! r.done()) r.step (480); return r.y; }

static void randomState()      // RP-06, RP-07
{
    std::printf ("RP-06 random state\n");
    const auto a = alone (48.0f, 1), b = alone (55.0f, 2);
    check (a == alone (48.0f, 1), "a fresh instance is deterministic, whatever ran before it in the process");
    {
        Run r; while (! r.done()) r.step (480);
        r.voice.reset(); r.at = 0; r.y.clear(); while (! r.done()) r.step (480);
        check (r.y == a, "reset() restores the same stream");
    }
    {   // interleaved on one thread, at sizes that are not the block size
        Run r1 (48.0f, 1), r2 (55.0f, 2);
        while (! r1.done() || ! r2.done()) { r1.step (37); r2.step (101); }
        check (r1.y == a && r2.y == b, "two instances interleaved on one thread: each as if alone");
    }
    {   // concurrently
        Run r1 (48.0f, 1), r2 (55.0f, 2);
        std::thread t1 ([&] { while (! r1.done()) r1.step (64); }), t2 ([&] { while (! r2.done()) r2.step (64); });
        t1.join(); t2.join();
        check (r1.y == a && r2.y == b, "two instances on two threads at once: each as if alone");
    }
    {   // an instance moving between threads, each of which also runs another instance
        Run r1 (48.0f, 1), r2 (55.0f, 2);
        std::atomic<int> turn { 0 };
        auto worker = [&] (int me) { for (;;) { while (turn.load (std::memory_order_acquire) % 2 != me) { if (turn.load() < 0) return; std::this_thread::yield(); } if (turn.load() < 0) return;
            r1.step (113); r2.step (59); const bool end = r1.done() && r2.done(); turn.store (end ? -2 : turn.load() + 1, std::memory_order_release); if (end) return; } };
        std::thread t1 (worker, 0), t2 (worker, 1);
        t1.join(); t2.join();
        check (r1.y == a && r2.y == b, "an instance moved between threads mid-stream: as if it had stayed");
    }
    {   // the test can tell: the noise does shape this model's output
        Run other; other.voice.reset();
        Run mute; mute.p.structure = 0.5f; while (! mute.done()) mute.step (480);
        check (mute.y != a, "control: the output depends on the settings under which the noise is heard");
    }
    std::printf ("RP-07 first use on a fresh thread\n");
    {
        Run r; int during = -1;
        std::thread t ([&] { watched = pthread_self(); allocs = 0; malloc_logger = countAllocs; for (int i = 0; i < 200; ++i) { for (int k = 0; k < 24; ++k) { float l, q; r.voice.process (r.x[(size_t) (i * 24 + k)], l, q, r.p); } } malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (during == 0, "no allocation when a thread that never ran Rings processes an instance (" + std::to_string (during) + ")");
    }
    {
        int during = -1;
        std::thread t ([&] { watched = pthread_self(); allocs = 0; malloc_logger = countAllocs; { void* volatile q = std::malloc (64); std::free (q); } malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (during == 1, "control: the counter sees an allocation on a fresh thread");
    }
    check (stmlib::Random::unbound_calls() == 0, "no draw was ever made outside a binding");
    {
        uint32_t w = stmlib::Random::kSeed, mine = stmlib::Random::kSeed; bool same = true;
        const stmlib::Random::Binding bind (&mine);
        for (int i = 0; i < 1000; ++i) { w = w * 1664525u + 1013904223u; same = same && stmlib::Random::GetWord() == w; uint32_t other = 7; { const stmlib::Random::Binding inner (&other); stmlib::Random::GetWord(); } }
        check (same, "upstream's generator and seed; an inner binding does not disturb the outer");
    }
}

// =====================================================================================================================
// R3: Rings at 48 kHz behind resamplers
static const double kRates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };
static const char* const kModels[] = { "modal", "sympathetic", "string" };
static std::string num (double v, int places = 2) { char b[40]; std::snprintf (b, sizeof b, "%.*f", places, v); return b; }
static double rmsOf (const Buf& x, size_t from = 0) { double s = 0; for (size_t i = from; i < x.size(); ++i) s += (double) x[i] * x[i]; return std::sqrt (s / (double) std::max<size_t> (1, x.size() - from)); }
static double db (double r) { return 20.0 * std::log10 (r + 1.0e-15); }
using Path = RingsPath;
static void noisy (Path& p) { for (auto& v : p.voice.voice) v.part->set_bypass (true); }      // Rings hands its input to its outputs (upstream's own bypass): the path alone
struct Stereo { Buf l, r; };
static Stereo through (Path& path, const Buf& x, const RingsVoice::Params& p)
{
    Stereo y { Buf (x.size()), Buf (x.size()) };
    for (size_t i = 0; i < x.size(); ++i) path.process (x[i], y.l[i], y.r[i], p);
    return y;
}

// ---- the same continuous-time signals at any rate: sums of sinusoids below 10 kHz
struct Partials
{
    std::vector<double> f, a, ph;
    Partials (int n, double lo, double hi, double rms, unsigned seed)
    {
        std::mt19937 g (seed);
        std::uniform_real_distribution<double> u (0.0, 1.0);
        double e = 0;
        for (int i = 0; i < n; ++i) { f.push_back (lo * std::pow (hi / lo, (i + u (g)) / n)); a.push_back (1.0); ph.push_back (6.283185307 * u (g)); e += 0.5; }
        for (auto& x : a) x *= rms / std::sqrt (e);
    }
    /** `window` (t) multiplies the sum; it is smooth, so nothing leaves the band by more than a few hundred hertz. */
    Buf render (double fs, double seconds, const std::function<double (double)>& window) const
    {
        const size_t n = (size_t) (fs * seconds);
        std::vector<double> y (n, 0.0);
        for (size_t k = 0; k < f.size(); ++k)
        {
            const std::complex<double> step = std::polar (1.0, 2.0 * 3.14159265358979323846 * f[k] / fs);
            std::complex<double> z = std::polar (a[k], ph[k]);
            for (size_t i = 0; i < n; ++i) { y[i] += z.imag(); z *= step; }
        }
        Buf out (n);
        for (size_t i = 0; i < n; ++i) out[i] = (float) (y[i] * window ((double) i / fs));
        return out;
    }
};
static Buf broadcast (double fs) { return Partials (150, 70.0, 9500.0, 0.15, 3).render (fs, 10.0, [] (double t) { return 0.55 + 0.45 * std::sin (2.0 * 3.14159265 * 0.7 * t) * std::sin (2.0 * 3.14159265 * 2.3 * t); }); }
static Buf burst (double fs) { return Partials (90, 80.0, 9000.0, 1.0, 5).render (fs, 9.0, [] (double t) { const double x = (t - 0.03) / 0.006; return std::exp (-x * x); }); }

using Cx = std::complex<double>;
static void fft (std::vector<Cx>& a, bool inverse = false)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    static thread_local std::vector<Cx> tables[2][32];
    size_t bits = 0;
    while ((size_t) 1 << bits < n) ++bits;
    auto& w = tables[inverse ? 1 : 0][bits];
    if (w.size() != n / 2) { w.resize (n / 2); for (size_t i = 0; i < n / 2; ++i) w[i] = std::polar (1.0, (inverse ? 2.0 : -2.0) * 3.14159265358979323846 * (double) i / (double) n); }
    for (size_t len = 2; len <= n; len <<= 1)
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k) { const Cx u = a[i + k], v = a[i + k + len / 2] * w[k * (n / len)]; a[i + k] = u + v; a[i + k + len / 2] = u - v; }
}
static size_t pow2 (size_t n) { size_t p = 1; while (p < n) p <<= 1; return p; }
static std::vector<Cx> spectrum (const Buf& x, size_t from, size_t len, bool hann, size_t size)
{
    std::vector<Cx> a (size);
    for (size_t i = 0; i < len && from + i < x.size(); ++i) a[i] = x[from + i] * (hann ? 0.5 - 0.5 * std::cos (2.0 * 3.14159265358979 * (double) i / (double) len) : 1.0);
    fft (a);
    return a;
}
/** Energy in the third octaves 100 Hz .. 10 kHz, in dB (per second of signal, so rates compare). */
static std::vector<double> thirdOctaves (const Buf& x, double fs)
{
    const size_t size = pow2 (x.size());
    const auto a = spectrum (x, 0, x.size(), false, size);
    std::vector<double> bands;
    for (int b = 0; b <= 20; ++b)
    {
        const double centre = 1000.0 * std::pow (2.0, (b - 10) / 3.0), lo = centre * std::pow (2.0, -1.0 / 6.0), hi = centre * std::pow (2.0, 1.0 / 6.0);
        double e = 0;
        for (size_t i = (size_t) std::ceil (lo * (double) size / fs); (double) i < hi * (double) size / fs; ++i) e += std::norm (a[i]);
        bands.push_back (10.0 * std::log10 (e / ((double) size * fs) + 1e-30));
    }
    return bands;
}
/** Spectral peaks of the ring-out, strongest first: frequency (zero-padded Hann, parabolic) and level. */
struct Peak { double hz, db; };
static std::vector<Peak> peaks (const Buf& x, double fs, double below)
{
    const size_t from = (size_t) (fs * 0.12), len = (size_t) (fs * 1.6), size = pow2 ((size_t) (fs * 10.0));
    const auto a = spectrum (x, from, len, true, size);
    std::vector<double> m;
    for (size_t i = 0; (double) i < 10000.0 * (double) size / fs; ++i) m.push_back (10.0 * std::log10 (std::norm (a[i]) + 1e-30));
    const double top = *std::max_element (m.begin(), m.end());
    std::vector<Peak> found;
    const size_t reach = (size_t) (2.5 * (double) size / (double) len);                 // a Hann main lobe: side lobes are not peaks
    for (size_t i = reach; i + reach < m.size(); ++i)
    {
        if (m[i] < top - below) continue;
        bool highest = true;
        for (size_t k = i - reach; k <= i + reach && highest; ++k) highest = m[k] <= m[i];
        if (! highest) continue;
        const double p = 0.5 * (m[i - 1] - m[i + 1]) / (m[i - 1] - 2.0 * m[i] + m[i + 1]);
        found.push_back ({ ((double) i + p) * fs / (double) size, m[i] });
        i += reach;
    }
    std::sort (found.begin(), found.end(), [] (const Peak& p, const Peak& q) { return p.db > q.db; });
    return found;
}
/** Decay to -60 dB by backward integration (-10 to -40 dB, doubled), of the part of x between lo and hi Hz. */
static double decay (const Buf& x, double fs, double lo, double hi)
{
    std::vector<double> e (x.size());
    if (lo > 0.0)
    {
        auto a = spectrum (x, 0, x.size(), false, pow2 (2 * x.size()));
        const double step = fs / (double) a.size();
        for (size_t i = 0; i < a.size(); ++i) { const double f = step * (double) std::min (i, a.size() - i); if (f < lo || f > hi) a[i] = 0.0; }
        fft (a, true);
        for (size_t i = 0; i < x.size(); ++i) e[i] = std::norm (a[i]);
    }
    else for (size_t i = 0; i < x.size(); ++i) e[i] = (double) x[i] * x[i];
    for (size_t i = e.size() - 1; i-- > 0;) e[i] += e[i + 1];
    const double all = e[0];
    double t10 = -1, t40 = -1;
    for (size_t i = 0; i < e.size() && t40 < 0; ++i) { const double level = 10.0 * std::log10 (e[i] / all + 1e-30); if (t10 < 0 && level < -10.0) t10 = (double) i / fs; if (level < -40.0) t40 = (double) i / fs; }
    return t40 < 0 ? -1.0 : 2.0 * (t40 - t10);
}
/** Amplitude of a sinusoid of `hz` in x[from..], and what is left when it is taken out, both as RMS. */
struct Fit { double rms, residual; Cx phasor; };
static Fit fit (const Buf& x, double fs, double hz, size_t from)
{
    double cc = 0, ss = 0, cs = 0, xc = 0, xs = 0, e = 0;
    for (size_t i = from; i < x.size(); ++i) { const double w = 2.0 * 3.14159265358979323846 * hz * (double) i / fs, c = std::cos (w), s = std::sin (w); cc += c * c; ss += s * s; cs += c * s; xc += x[i] * c; xs += x[i] * s; e += (double) x[i] * x[i]; }
    const double det = cc * ss - cs * cs, a = (xc * ss - xs * cs) / det, b = (xs * cc - xc * cs) / det, n = (double) (x.size() - from);
    return { std::sqrt (0.5 * (a * a + b * b)), std::sqrt (std::max (0.0, e - a * xc - b * xs) / n), Cx (a, -b) };
}
/** Everything that comes out of a converter beside the sine that went in (amplitude 0.5): the strongest line at or below 20 kHz, or
    the same share of a lower rate, which RP-03 limits, and the strongest above it, in the filters' transition band, which is reported. */
struct Products
{
    double low = -300, lowHz = 0, lowFrom = 0, high = -300, highHz = 0, highFrom = 0, edge = 0;
    void add (const Buf& y, double fs, double hz)
    {
        edge = 20000.0 * std::min (1.0, fs / 44056.0);
        const size_t len = 4096, from = y.size() - len, size = 16384;
        Buf x (y.begin() + (long) from, y.end());
        if (hz < 0.5 * std::min (fs, 48000.0)) { const auto f = fit (x, fs, hz, 0); for (size_t i = 0; i < len; ++i) { const double w = 2.0 * 3.14159265358979323846 * hz * (double) i / fs; x[i] -= (float) (f.phasor.real() * std::cos (w) - f.phasor.imag() * std::sin (w)); } }
        const auto a = spectrum (x, 0, len, true, size);
        for (size_t i = 1; i < size / 2; ++i)
        {
            const double f = fs * (double) i / (double) size, level = db (4.0 * std::abs (a[i]) / (double) len / 0.5);
            if (f <= edge) { if (level > low) { low = level; lowHz = f; lowFrom = hz; } }
            else if (level > high) { high = level; highHz = f; highFrom = hz; }
        }
    }
    void report (const std::string& who, bool agreed) const
    {
        if (! agreed) std::printf ("        (not an agreed rate, reported) %s: at most %.1f dB at or below %.1f kHz\n", who.c_str(), low, edge / 1000.0);
        else check (low < -80.0, who + ": nothing above " + num (low, 1) + " dB lands at or below " + num (edge / 1000.0, 1) + " kHz (" + num (lowFrom, 0) + " -> " + num (lowHz, 0) + " Hz)");
        std::printf ("        (above it, in the transition band: at most %.1f dB, %.0f -> %.0f Hz)\n", high, highFrom, highHz);
    }
};
static Buf sine (double fs, double hz, double seconds, double amplitude) { Buf x ((size_t) (fs * seconds)); for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (amplitude * std::sin (2.0 * 3.14159265358979323846 * hz * (double) i / fs)); return x; }
static RingsVoice::Params params (int model, float note, float structure, float brightness, float damping, float position)
{
    RingsVoice::Params p; p.model = model; p.note = note; p.structure = structure; p.brightness = brightness; p.damping = damping; p.position = position; return p;
}

static void upstreamParity()      // RP-02
{
    std::printf ("RP-02 at 48 kHz the output is upstream's\n");
    for (int plucked = 0; plucked < 3; ++plucked)                          // a hit every 0.37 s: 1, with upstream's own pluck; 2, with the pluck beside the broadcast: Rings is told nothing of it, only its input has the pluck added
    for (int model = 0; model < 3; ++model)
    {
        const auto x = broadcastLike (48000 * 60, 40 + (unsigned) model);
        Path path;
        path.prepare (48000.0);
        // upstream alone, with nothing of WILDBAND's: same seed, initialisation, parameters per 24-sample block, gain
        auto part = std::make_unique<rings::Part>();
        std::vector<uint16_t> reverb (32768, 0);
        std::memset (static_cast<void*> (part.get()), 0, sizeof (rings::Part));
        part->Init (reverb.data());
        part->set_polyphony (1);
        part->set_model (model == 0 ? rings::RESONATOR_MODEL_MODAL : model == 1 ? rings::RESONATOR_MODEL_SYMPATHETIC_STRING : rings::RESONATOR_MODEL_STRING);
        RingsVoice plucker;                                                                      // only for what it adds to the input
        plucker.model = model;
        uint32_t seed = 0x21;
        size_t wrong = 0, offByOne = 0, compared = 0;
        float expectL[24] = {}, expectR[24] = {};
        double energy = 0;
        for (size_t b = 0; (b + 1) * 24 <= x.size(); ++b)
        {
            const double t = (double) b * 24.0 / 48000.0;
            auto wave = [&] (double period) { return (float) (0.5 + 0.5 * std::sin (6.283185307 * t / period)); };
            RingsVoice::Params p = params (model, 36.0f + 48.0f * wave (7.1), wave (5.3), wave (3.7), wave (11.0), wave (4.1));
            if (std::fmod (t, 2.0) < 1.0) p.note = 45.0f;                                        // steps as well as glides
            p.drive = 3.0f * wave (9.0);
            p.strum = plucked; p.hits = (int) (b / 740); p.velocity = 0.1f + 0.9f * wave (2.3);
            float got[24][2], in[24];
            for (size_t i = 0; i < 24; ++i)
            {
                path.process (x[b * 24 + i], got[i][0], got[i][1], p);
                in[i] = std::min (4.0f, std::max (-4.0f, x[b * 24 + i] * p.drive));
            }
            for (int i = 0; i < 24; ++i)                                                         // what comes out is the block before
            {
                wrong += std::memcmp (&got[i][0], &expectL[i], 4) != 0 || std::memcmp (&got[i][1], &expectR[i], 4) != 0;
                offByOne += got[i][0] != expectL[(i + 1) % 24];
                energy += (double) got[i][0] * got[i][0];
                ++compared;
            }
            rings::Patch patch { p.structure * 0.9995f, p.brightness, p.damping, p.position };
            rings::PerformanceState state {};
            const bool hit = b > 0 && b % 740 == 0;
            state.strum = plucked == 1 && hit; state.internal_exciter = plucked == 1; state.internal_strum = state.internal_note = false;
            state.tonic = 0.0f; state.fm = 0.0f; state.chord = 0;
            state.note = p.note;
            stmlib::Random::Binding bind (&seed);
            if (plucked == 2) { std::copy (in, in + 24, plucker.in); plucker.pluck (hit ? p.velocity : 0.0f, patch, state.note); std::copy (plucker.in, plucker.in + 24, in); }
            part->Process (state, patch, in, expectL, expectR, 24);
        }
        check (wrong == 0 && compared == x.size() && offByOne > compared / 2 && energy > 1.0, std::string (kModels[model]) + (plucked == 1 ? ", upstream's own pluck" : plucked == 2 ? ", the pluck beside the broadcast" : "") + ": 60 s with moving controls, " + std::to_string (wrong) + " of " + std::to_string (compared) + " samples differ from rings::Part (control: shifted by one, " + std::to_string (offByOne) + ")");
    }
}

static void rateParity()      // RP-03
{
    std::printf ("RP-03 the same instrument at every rate (reference: 48 kHz)\n");
    struct Setting { const char* name; float note, structure, brightness, damping, position; };
    static const Setting settings[] = { { "A", 48.0f, 0.25f, 0.55f, 0.55f, 0.3f }, { "B", 62.0f, 0.75f, 0.8f, 0.65f, 0.62f } };
    struct Figures { std::vector<double> bands[2]; std::vector<Peak> peaks; double decays[3]; };
    std::vector<Buf> casts, bursts;
    for (double fs : kRates) { casts.push_back (broadcast (fs)); bursts.push_back (burst (fs)); }
    for (int model = 0; model < 3; ++model)
        for (const auto& s : settings)
        {
            const auto p = params (model, s.note, s.structure, s.brightness, s.damping, s.position);
            double centre[2] = {};
            Figures ref;
            for (size_t pass = 0; pass < 5; ++pass)
            {
                const size_t at = pass == 0 ? 1 : pass == 1 ? 0 : pass;                        // 48 kHz first
                const double fs = kRates[at];
                Path a, b;
                a.prepare (fs); b.prepare (fs);
                const auto y = through (a, casts[at], p), ring = through (b, bursts[at], p);
                Figures now;
                now.bands[0] = thirdOctaves (y.l, fs); now.bands[1] = thirdOctaves (y.r, fs);
                now.peaks = peaks (ring.l, fs, 30.0);
                if (pass == 0)
                {
                    centre[0] = 440.0 * std::exp2 ((s.note - 69.0) / 12.0);
                    for (const auto& q : now.peaks) if (std::abs (std::log2 (q.hz / centre[0])) > 1.0) { centre[1] = q.hz; break; }
                    if (centre[1] == 0.0) centre[1] = 4.0 * centre[0];
                }
                now.decays[0] = decay (ring.l, fs, 0.0, 0.0);
                for (int k = 0; k < 2; ++k) now.decays[k + 1] = model == 0 && k == 1 ? now.decays[0] : decay (ring.l, fs, centre[k] / std::sqrt (2.0), centre[k] * std::sqrt (2.0));
                const std::string who = std::string (kModels[model]) + " " + s.name + ", " + num (fs / 1000.0, 1) + " kHz: ";
                if (pass == 0)
                {
                    ref = now;
                    std::printf ("        %s%zu peaks within 30 dB (%.1f Hz strongest), decay %.2f / %.2f / %.2f s\n", who.c_str(), ref.peaks.size(), ref.peaks.empty() ? 0.0 : ref.peaks[0].hz, ref.decays[0], ref.decays[1], ref.decays[2]);
                    check (ref.peaks.size() >= 1 && ref.decays[0] > 0.1 && ref.decays[1] > 0.0 && ref.decays[2] > 0.0, who + "the reference can be measured");
                    continue;
                }
                double band = 0;
                int used = 0;
                for (int ch = 0; ch < 2; ++ch)
                {
                    const double top = *std::max_element (ref.bands[ch].begin(), ref.bands[ch].end());
                    for (size_t k = 0; k < ref.bands[ch].size(); ++k) if (ref.bands[ch][k] > top - 40.0) { band = std::max (band, std::abs (now.bands[ch][k] - ref.bands[ch][k])); ++used; }
                }
                check (band < 1.0 && used >= 20, who + "third octaves within " + num (band, 3) + " dB (" + std::to_string (used) + " bands)");
                double cents = 0;
                size_t matched = 0, wanted = model == 0 ? 1 : model == 2 ? std::min<size_t> (3, ref.peaks.size()) : ref.peaks.size();
                for (size_t k = 0, taken = 0; k < ref.peaks.size() && taken < wanted; ++k)
                {
                    if (model == 0 && std::abs (1200.0 * std::log2 (ref.peaks[k].hz / centre[0])) > 50.0) continue;      // modal: its fundamental
                    ++taken;
                    double best = 1e9;
                    for (const auto& q : now.peaks) best = std::min (best, std::abs (1200.0 * std::log2 (q.hz / ref.peaks[k].hz)));
                    if (best < 50.0) ++matched;
                    cents = std::max (cents, best);
                }
                check (matched == wanted && cents < 5.0, who + std::to_string (matched) + " of " + std::to_string (wanted) + " peaks, pitch within " + num (cents, 3) + " cents");
                double off = 0;
                for (int k = 0; k < 3; ++k) off = std::max (off, std::abs (now.decays[k] / ref.decays[k] - 1.0));
                check (off < 0.05, who + "decay within " + num (100.0 * off, 3) + " % (" + num (now.decays[0]) + " / " + num (now.decays[1]) + " / " + num (now.decays[2]) + " s)");
            }
        }
    std::printf ("RP-03 images and aliases\n");
    for (double fs : { 44100.0, 88200.0, 96000.0, 192000.0, 32000.0, 44056.0, 47952.0 })      // (and three nobody promised: a low one, and two whose phases are interpolated)
    {
        double worst = -300, flat = 0, at = 0;
        int starved = 0;
        for (double hz : { 60.0, 440.0, 1000.0, 3000.0, 7000.0, 10000.0, 12500.0, 15000.0, 17000.0, 19000.0, 20000.0 })
        {
            if (hz > 20000.0 * std::min (1.0, fs / 44056.0)) continue;
            Path path;
            path.prepare (fs);
            noisy (path);
            const auto x = sine (fs, hz, 0.6, 0.5);
            const auto y = through (path, x, params (0, 48, 0.3f, 0.5f, 0.5f, 0.3f));
            starved += path.starved;
            const auto f = fit (y.l, fs, hz, (size_t) (fs * 0.1));
            const double gain = db (f.rms / (0.5 / std::sqrt (2.0)));
            if (hz <= 19000.0 * std::min (1.0, fs / 44056.0)) flat = std::max (flat, std::abs (gain));
            if (db (f.residual / (0.5 / std::sqrt (2.0))) > worst) { worst = db (f.residual / (0.5 / std::sqrt (2.0))); at = hz; }
        }
        check (worst < -80.0 && starved == 0, num (fs / 1000.0, 3) + " kHz: everything but the sine itself, 60 Hz to " + num (20.0 * std::min (1.0, fs / 44056.0), 1) + " kHz: " + num (worst, 1) + " dB (worst at " + num (at, 0) + " Hz)");
        check (flat < 0.1, num (fs / 1000.0, 1) + " kHz: path flat within " + num (flat, 4) + " dB to " + num (19.0 * std::min (1.0, fs / 44056.0), 1) + " kHz");
        Products all;                                                                           // every input up to the end of the band, every 250 Hz: what comes out where it did not go in
        for (double hz = 1000.0; hz < 0.4995 * fs; hz += 250.0)
        {
            Path path;
            path.prepare (fs);
            noisy (path);
            all.add (through (path, sine (fs, hz, 8192.0 / fs, 0.5), params (0, 48, 0.3f, 0.5f, 0.5f, 0.3f)).l, fs, hz);
        }
        all.report (num (fs / 1000.0, 3) + " kHz, any input up to " + num (0.4995 * fs / 1000.0, 1) + " kHz", fs != 32000.0 && fs != 44056.0 && fs != 47952.0);
    }
    for (double to : { 44100.0, 44056.0, 32000.0 })      // Rings' own output, up to 24 kHz, at the rates that cannot carry it
    {
        Products all;
        for (double hz = 1000.0; hz < 23950.0; hz += 250.0)
        {
            Resampler<1> r;
            r.prepare (48000, (int) to);
            Buf y;
            for (float v : sine (48000.0, hz, 8192.0 / to, 0.5)) { r.push ({ v }); while (r.ready()) y.push_back (r.next()[0]); }
            all.add (y, to, hz);
        }
        all.report ("Rings at 48 kHz into " + num (to / 1000.0, 3) + " kHz, any output of Rings up to 24 kHz", to == 44100.0);
    }
}

// ---- what Rings really puts above 20 kHz, and what becomes of it (R3 review: the ultrasonic side of RP-03 is measured, not assumed harmless)
static double bandPower (const Buf& x, double fs, double lo, double hi)      // mean square between lo and hi Hz, Hann, without the ends (a cut there is not a product)
{
    const size_t skip = x.size() / 8, len = x.size() - 2 * skip, size = pow2 (len);
    const auto a = spectrum (x, skip, len, true, size);
    double e = 0;
    for (size_t i = (size_t) (lo * (double) size / fs); i < size / 2 && (double) i < hi * (double) size / fs; ++i) e += 2.0 * std::norm (a[i]);
    return e * (8.0 / 3.0) / ((double) size * (double) len);
}
static Buf onlyBand (const Buf& x, double fs, double lo, double hi)          // brick wall, linear phase (FFT)
{
    auto a = spectrum (x, 0, x.size(), false, pow2 (2 * x.size()));
    const double step = fs / (double) a.size();
    for (size_t i = 0; i < a.size(); ++i) { const double f = step * (double) std::min (i, a.size() - i); if (f < lo || f > hi) a[i] = 0.0; }
    fft (a, true);
    Buf y (x.size());
    for (size_t i = 0; i < x.size(); ++i) y[i] = (float) (a[i].real() / (double) a.size());
    return y;
}
static Buf convert (const Buf& x, int from, int to) { Resampler<1> r; r.prepare (from, to); Buf y; for (float v : x) { r.push ({ v }); while (r.ready()) y.push_back (r.next()[0]); } return y; }
static Buf clipped (const Buf& x, float gain) { Buf y (x.size()); for (size_t i = 0; i < x.size(); ++i) y[i] = Engine::kCeiling * std::tanh (gain * x[i] / Engine::kCeiling); return y; }      // the one nonlinear stage after Rings today

static void ultrasonic()
{
    std::printf ("RP-03 (review) what the three models put above 20 kHz, at 48 kHz: the loudest of 180 settings each, dB below that setting's own output up to 20 kHz\n");
    const size_t n = 1 << 16;
    Buf white = noiseBuf (n, 0.4f, 21), hiss (n);
    { StaticSource st; st.prepare (48000.0); for (auto& v : hiss) v = st.next(); }
    static const float st[] = { 0.05f, 0.25f, 0.5f, 0.75f, 0.95f }, br[] = { 0.3f, 0.6f, 1.0f }, da[] = { 0.3f, 0.6f, 0.95f }, po[] = { 0.1f, 0.3f, 0.6f, 0.9f };
    for (int model = 0; model < 3; ++model)
        for (int source = 0; source < 2; ++source)
        {
            struct Worst { double high = -300, top = -300, level = 0; RingsVoice::Params p; } worst;
            double mean = 0, landed = -300, image = -300, inter = -300, whole = -300;
            int count = 0;
            for (float a : st) for (float b : br) for (float c : da) for (float d : po)
            {
                RingsVoice v;
                const auto p = params (model, 84.0f, a, b, c, d);          // C6, the top of PITCH
                Buf l (n), r (n);
                for (size_t i = 0; i < n; ++i) v.process ((source == 0 ? white : hiss)[i], l[i], r[i], p);
                for (const Buf* y : { &l, &r })
                {
                    const double low = bandPower (*y, 48000.0, 20.0, 20000.0);
                    if (low < 1.0e-9) continue;
                    const double high = 10.0 * std::log10 (bandPower (*y, 48000.0, 20000.0, 24000.0) / low + 1e-30), top = 10.0 * std::log10 (bandPower (*y, 48000.0, 22050.0, 24000.0) / low + 1e-30);
                    mean += top; ++count;
                    if (top > worst.top) { worst.top = top; worst.p = p; worst.level = 10.0 * std::log10 (low); }
                    worst.high = std::max (worst.high, high);
                }
            }
            // the worst setting, through the converters
            RingsVoice v;
            Buf l (n), r (n);
            for (size_t i = 0; i < n; ++i) v.process ((source == 0 ? white : hiss)[i], l[i], r[i], worst.p);
            const Buf& y = bandPower (l, 48000.0, 22050.0, 24000.0) > bandPower (r, 48000.0, 22050.0, 24000.0) ? l : r;
            const double low = bandPower (y, 48000.0, 20.0, 20000.0);
            const Buf above = convert (onlyBand (y, 48000.0, 22050.0, 24000.0), 48000, 44100);      // all of this is alias
            landed = 10.0 * std::log10 (bandPower (above, 44100.0, 20000.0, 22050.0) / low + 1e-30);
            const double audible = 10.0 * std::log10 (bandPower (above, 44100.0, 20.0, 20000.0) / low + 1e-30);
            image = 10.0 * std::log10 (bandPower (convert (y, 48000, 96000), 96000.0, 24000.0, 48000.0) / low + 1e-30);
            // the safety clip, driven to an RMS of 0.7 (full scale 0.89): how much of what is heard below 19.5 kHz comes from alias and image (against the same
            // signal converted without them), and how much from everything above 20 kHz, most of which is Rings' own sound
            for (int to : { 44100, 96000 })
            {
                const float gain = (float) (0.7 / std::sqrt (low));
                const Buf real = convert (y, 48000, to), clean = to == 44100 ? convert (onlyBand (y, 48000.0, 0.0, 22050.0), 48000, to) : onlyBand (real, to, 0.0, 24000.0);
                const Buf hot = clipped (real, gain), ref = clipped (clean, gain), dark = clipped (convert (onlyBand (y, 48000.0, 0.0, 20000.0), 48000, to), gain);
                Buf d1 (hot.size()), d2 (hot.size());
                for (size_t i = 0; i < d1.size(); ++i) { d1[i] = hot[i] - ref[i]; d2[i] = hot[i] - dark[i]; }
                const double heard = bandPower (ref, to, 20.0, 19500.0);
                inter = std::max (inter, 10.0 * std::log10 (bandPower (d1, to, 20.0, 19500.0) / heard + 1e-30));
                whole = std::max (whole, 10.0 * std::log10 (bandPower (d2, to, 20.0, 19500.0) / heard + 1e-30));
            }
            std::printf ("        %-12s %-12s 20-24 kHz %6.1f dB, 22.05-24 kHz %6.1f dB (mean %6.1f; at level %5.1f dB; structure %.2f brightness %.1f damping %.2f position %.1f)\n", kModels[model], source == 0 ? "white noise" : "tuner static",
                         worst.high, worst.top, mean / std::max (1, count), worst.level, (double) worst.p.structure, (double) worst.p.brightness, (double) worst.p.damping, (double) worst.p.position);
            std::printf ("          at 44.1 kHz its alias: %.1f dB at 20-22.05 kHz, %.1f dB up to 20 kHz; at 96 kHz its image above 24 kHz: %.1f dB; through the safety clip at full scale, below 19.5 kHz: %.1f dB from alias and image, %.1f dB from everything above 20 kHz\n", landed, audible, image, inter, whole);
            {   // RP-21, through DISSOLVE after the resonator (grains, saturated regeneration): against the same sound without alias and image
                Dissolve::Params d;
                d.time = 0.2f; d.dissolve = 0.6f; d.spray = 0.5f; d.regen = 0.8f; d.damp = 0.9f;
                double cloud = -300;
                for (int to : { 44100, 96000 })
                {
                    const float gain = (float) (0.35 / std::sqrt (low));
                    const Buf real = convert (y, 48000, to), clean = to == 44100 ? convert (onlyBand (y, 48000.0, 0.0, 22050.0), 48000, to) : onlyBand (real, to, 0.0, 24000.0);
                    Dissolve d1, d2;
                    d1.prepare (to); d2.prepare (to);
                    Buf diff (real.size()), heard (real.size());
                    for (size_t i = 0; i < real.size(); ++i) { float a, b, q, w; d1.process (gain * real[i], gain * real[i], a, q, d); d2.process (gain * clean[i], gain * clean[i], b, w, d); diff[i] = a - b; heard[i] = b; }
                    cloud = std::max (cloud, 10.0 * std::log10 (bandPower (diff, to, 20.0, 19500.0) / bandPower (heard, to, 20.0, 19500.0) + 1e-30));
                }
                std::printf ("          RP-21 through DISSOLVE (cloud, regeneration 0.8), below 19.5 kHz: %.1f dB from alias and image\n", cloud);
            }
            check (audible < -80.0, std::string (kModels[model]) + ", " + (source == 0 ? "white noise" : "tuner static") + ": the alias of Rings' real output at or below 20 kHz is " + num (audible, 1) + " dB of its output");
        }
    for (double fs : { 88200.0, 96000.0, 192000.0 })      // the other way: what static (noise up to the top of the device's band) folds into Rings
    {
        StaticSource st2; st2.prepare (fs);
        Buf x (n);
        for (auto& q : x) q = st2.next();
        const Buf folded = convert (onlyBand (x, fs, 24000.0, fs), (int) fs, 48000);
        const double low = bandPower (x, fs, 20.0, 20000.0), audible = 10.0 * std::log10 (bandPower (folded, 48000.0, 20.0, 20000.0) / low + 1e-30);
        check (audible < -80.0, num (fs / 1000.0, 1) + " kHz: tuner static above 24 kHz folds into Rings' input at " + num (10.0 * std::log10 (bandPower (folded, 48000.0, 20000.0, 24000.0) / low + 1e-30), 1) + " dB above 20 kHz and " + num (audible, 1) + " dB at or below it");
    }
}

// ---- the whole engine
static Controls ringsControls (int model = 0, int dissolve = 0) { Controls c; for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i]; c.p[kMix] = 1.0f; c.p[kCouple] = 0.0f; c.model = model; legacy (c, dissolve); return c; }      // DISSOLVE's place of before, by migration (A51)
static Controls as (Controls c, bool played) { c.strum = played ? Controls::kPlayedStrum : 0; c.stereo = played ? Controls::kPlayedStereo : 0; c.strikeResponse = played ? Controls::kPlayedStrikeResponse : 0; return c; }
static Stereo runEngine (Engine& e, const Buf& x, const Buf& local, int block, const std::function<size_t (size_t, Controls&, Engine&)>& next)
{   // next (at, c, e): applies what is due at sample `at`, returns the next sample where something is due
    Stereo y { Buf (x.size()), Buf (x.size()) };
    Controls c = ringsControls();
    for (size_t at = 0; at < x.size();)
    {
        const size_t due = std::min (x.size(), next (at, c, e));
        while (at < due)
        {
            const int n = (int) std::min<size_t> ((size_t) block, due - at);
            e.process (x.data() + at, x.data() + at, local.data() + at, y.l.data() + at, y.r.data() + at, n, c);
            at += (size_t) n;
        }
    }
    return y;
}

static void blockInvariance()      // RP-04
{
    std::printf ("RP-04 host blocks: identical sample-positioned controls, models, DISSOLVE, modes, PANIC\n");
    for (double fs : kRates)
    {
        const size_t n = (size_t) (fs * 2.5);
        const auto x = noiseBuf (n, 0.3f, 9), local = noiseBuf (n, 0.2f, 10);
        auto script = [&]
        {
            auto rng = std::make_shared<std::mt19937> (77);
            auto pending = std::make_shared<size_t> (0);
            return [rng, pending] (size_t at, Controls& c, Engine& e) -> size_t
            {
                auto u = [&] { return (float) ((*rng)() % 1000) / 999.0f; };
                if (at == *pending)
                {
                    const unsigned what = (*rng)() % 8;
                    if (what < 3) { c.model = (int) ((*rng)() % 3); legacy (c, (int) ((*rng)() % 5)); c.stereo = (int) ((*rng)() % 4); c.strum = (int) ((*rng)() % 3); c.staging = (int) ((*rng)() % 2); c.decay = (int) ((*rng)() % 2); c.drift = (int) ((*rng)() % 3); }
                    else if (what < 6) c.p[(*rng)() % kNumParams] = u();
                    else if (what == 6) c.room = { u(), u(), u() };
                    else { c.mode = (Mode) ((*rng)() % 3); if ((*rng)() % 4 == 0) e.panic(); }
                    c.p[kMix] = std::max (0.5f, c.p[kMix]); c.p[kLevel] = std::max (0.3f, c.p[kLevel]);
                    *pending += 101 + (*rng)() % 4000;
                }
                return *pending;
            };
        };
        Stereo ref;
        for (int block : { 64, 1, 16, 24, 511, 1024 })
        {
            Engine e;
            e.prepare (fs);
            const auto y = runEngine (e, x, local, block, script());
            size_t differ = 0;
            if (block == 64) ref = y; else for (size_t i = 0; i < n; ++i) differ += y.l[i] != ref.l[i] || y.r[i] != ref.r[i];
            if (block == 64) check (rmsOf (y.l) > 1.0e-3 && e.faults.load() == 0, num (fs / 1000.0, 1) + " kHz: it sounds");
            else check (differ == 0, num (fs / 1000.0, 1) + " kHz, blocks of " + std::to_string (block) + ": " + std::to_string (differ) + " samples differ from blocks of 64");
            check (e.rings.starved == 0, num (fs / 1000.0, 1) + " kHz, blocks of " + std::to_string (block) + ": the resampler always has its next sample");
        }
    }
}

static void alignment()      // RP-05
{
    std::printf ("RP-05 alignment and latency\n");
    for (double fs : kRates)
    {
        const std::string who = num (fs / 1000.0, 1) + " kHz: ";
        const size_t n = (size_t) (fs * 1.2) / 64 * 64;
        auto x = Partials (60, 100.0, 9000.0, 0.02, 11).render (fs, 1.2, [] (double) { return 1.0; });
        x.resize (n);
        const Buf local = noiseBuf (n, 0.02f, 12);
        Engine probe;
        probe.prepare (fs);
        const int late = probe.latency();
        check ((double) late / fs <= (fs == 48000.0 ? 0.0005 : 0.0025) + 1.0e-12, who + "latency " + std::to_string (late) + " samples, " + num (1000.0 * late / fs, 3) + " ms");

        // DISSOLVE alone, dry, REFERENCE, and MIX, LEVEL and the mode moving over them: the engine without its delay, exactly `late` samples later
        for (int which = 0; which < 4; ++which)
        {
            size_t differ = 0;
            for (int mode = which == 2 ? 1 : 0; mode < 3; ++mode)
            {
                Engine now, ref;
                now.prepare (fs); ref.prepare (fs);
                ref.late = 0;
                std::mt19937 moves (19);
                auto c = ringsControls (0, which == 1 || which == 2 ? 0 : 1);      // which 1: dry under the resonator (MIX 0); 2: DRY and REFERENCE
                c.mode = (Mode) mode; c.p[kMix] = which == 1 ? 0.0f : 0.7f; c.p[kCouple] = 0.6f; c.p[kPitch] = 0.8f; c.room = { 0.5f, 0.4f, 0.3f };
                Stereo a { Buf (n), Buf (n) }, b = a;
                for (size_t at = 0; at + 64 <= n; at += 64)
                {
                    if (which == 3 && (at / 64) % 9 == 0) { c.p[kMix] = (float) (moves() % 100) / 99.0f; c.p[kLevel] = (float) (moves() % 100) / 99.0f; c.mode = (Mode) (moves() % 3); }
                    now.process (x.data() + at, x.data() + at, local.data() + at, a.l.data() + at, a.r.data() + at, 64, c);
                    ref.process (x.data() + at, x.data() + at, local.data() + at, b.l.data() + at, b.r.data() + at, 64, c);
                }
                for (size_t i = 0; i < n; ++i) { const float l = i < (size_t) late ? 0.0f : b.l[i - (size_t) late], r = i < (size_t) late ? 0.0f : b.r[i - (size_t) late]; differ += (a.l[i] != l || a.r[i] != r); }
                differ += rmsOf (b.l) < 1.0e-5 ? n : 0;             // and it must sound, or it proves nothing
            }
            static const char* const names[] = { "DISSOLVE alone, in ENGINE, DRY and REFERENCE", "dry under the resonator", "DRY and REFERENCE", "MIX, LEVEL and the mode moving" };
            check (differ == 0, who + names[which] + ": delayed by exactly the latency (" + std::to_string (differ) + " samples differ)");
        }

        // Rings' own path, with Rings handing its input through: delay measured from the phase of sines, at mix 1
        double worst = 0;
        for (double hz : { 110.0, 997.0, 5003.0, 9001.0 })
        {
            Engine e;
            e.prepare (fs);
            noisy (e.rings);
            const auto in = sine (fs, hz, 0.5, 0.01);
            const auto y = runEngine (e, in, Buf (in.size(), 0.0f), 64, [] (size_t, Controls& c, Engine&) { c = ringsControls(); return (size_t) 1 << 40; });
            const size_t from = (size_t) (fs * 0.4);                    // past the 30 ms fade into the voice
            Buf inCut (in.begin(), in.end());
            const double lag = std::arg (fit (inCut, fs, hz, from).phasor * std::conj (fit (y.l, fs, hz, from).phasor)) / (2.0 * 3.14159265358979323846 * hz) * fs;   // modulo a period
            const double period = fs / hz;
            double off = std::fmod (lag - late, period);
            if (off > 0.5 * period) off -= period;
            if (off < -0.5 * period) off += period;
            worst = std::max (worst, std::abs (off));
        }
        check (worst < 1.0, who + "Rings' path is the reported latency within " + num (worst, 4) + " samples");

        // half dry, half wet: two copies of the same signal. Any misalignment is a comb filter
        double lo = 1e9, hi = -1e9;
        for (double hz : { 100.0, 250.0, 500.0, 750.0, 1000.0, 1500.0, 2000.0, 3000.0, 5000.0, 7000.0, 10000.0 })
        {
            Engine e;
            e.prepare (fs);
            noisy (e.rings);
            const auto in = sine (fs, hz, 0.4, 0.01);
            const auto y = runEngine (e, in, Buf (in.size(), 0.0f), 64, [] (size_t, Controls& c, Engine&) { c = ringsControls(); c.p[kMix] = 0.5f; return (size_t) 1 << 40; });
            const double g = db (fit (y.l, fs, hz, (size_t) (fs * 0.35)).rms);
            lo = std::min (lo, g); hi = std::max (hi, g);
        }
        check (hi - lo < 0.1, who + "MIX 50 %: flat within " + num (hi - lo, 4) + " dB from 100 Hz to 10 kHz (no comb)");

        // Transitions between every model and every place of DISSOLVE (RP-05, restated in explicit terms: docs/p2/ROUTING.md,
        // section 16.10, A57): 18 changes every 60 ms, DISSOLVE at its shortest time, Rings handing its input through, MIX at 0.5
        // so that DRY is heard. Against an oracle of the test's own, at VOICE WET's and VOICE BLEND's outputs and at the master.
        // It never reads RINGS' output nor anything after it: RINGS' output is RINGS IN's signal `late` samples earlier, as
        // before, and each wait is the test's reading of RT-38's rule. From the engine it takes values, not alignment: the
        // cables, RD10's gate, the alignment's crossfade weight while it moves, and the controls as the engine computes them,
        // before their wait, which the test delays itself. Controls: 1, the probe hands VOICE BLEND's DRY one sample late; 2, the
        // test reads the controls without their wait. Each must be detected: at one point, at least -60 dB and 10 dB above the
        // primary. Reported: the controls read one sample late (the measure's resolution), the master at MIX 1, and how well
        // Rings hands its input through, by the model and by a replica (a RingsPath of the test's own, fed RINGS IN)
        {
            static const int order[][2] = { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 2 }, { 2, 0 }, { 2, 1 }, { 2, 2 }, { 0, 2 }, { 0, 1 }, { 1, 1 }, { 1, 0 }, { 0, 0 }, { 2, 0 }, { 2, 1 }, { 0, 0 }, { 1, 2 }, { 1, 1 }, { 2, 2 } };
            std::vector<Controls> step;
            for (const auto& o : order) { auto c = ringsControls (o[0], o[1]); c.p[kPitch] = 0.9f; step.push_back (c); }
            const size_t every = (size_t) (fs * 0.06);
            struct Two { float l = 0.0f, r = 0.0f; };
            auto clip = [] (float v) { return std::isfinite (v) ? std::min (4.0f, std::max (-4.0f, v)) : 0.0f; };
            auto transitions = [&] (int control, float mixAt, double& ringsModel, double& replica) -> std::array<double, 3>
            {
                Engine e;
                e.prepare (fs);
                const size_t L = (size_t) e.latency(), extra = control == 3 ? 1 : 0;
                RingsPath twin;
                twin.prepare (fs);
                if (control == 1) e.replace = [held = Two {}] (int input, float& l, float& r) mutable { if (input == kResAudioIn) { std::swap (l, held.l); std::swap (r, held.r); } };
                std::vector<Engine::Waiting> fresh (n);
                std::vector<float> given (n, 0.0f);                 // what the resonator was given: RINGS IN's signal, mono, times its drive
                std::vector<std::vector<Two>> line (kNumAligned, std::vector<Two> (n));
                double err[3] = {}, sig[3] = {}, rErr = 0, rSig = 0, tErr = 0;
                size_t from = 0;
                bool was = false, first = true, after[kNumNodes] = {};
                std::string unknown;      // what the oracle does not model, the first time it is met
                RoutingPlan seen {};
                for (size_t i = 0; i < n; ++i)
                {
                    float ml, mr;
                    noisy (e.rings);
                    auto c = step[(i / every) % 18];
                    c.p[kMix] = mixAt;
                    e.process (&x[i], &x[i], &local[i], &ml, &mr, 1, c);
                    fresh[i] = e.waiting[(size_t) (((int) e.waitAt + (int) L - 1) % (int) L)];      // this sample's controls, before their wait
                    if (first || std::memcmp (seen.source, e.live.source, sizeof (seen.source)) != 0)
                    {   // RT-38, read by the test: the steps the resonator's answer reaches, and those after them
                        first = false; seen = e.live;
                        std::fill (after, after + kNumNodes, false);
                        after[kNodeRings] = after[kNodeVoiceWet] = after[kNodeVoice] = true;
                        for (bool more = true; more;)
                        {
                            more = false;
                            for (int k = 0; k < kNumInputs; ++k)
                                for (int q = 0; q < kMaxFanIn && seen.source[k][q] >= 0; ++q)
                                    if (const int to = ports[kFirstInput + k].node; ! after[to] && after[ports[seen.source[k][q]].node]) after[to] = more = true;
                        }
                    }
                    Two rings, dissolveB, vw, room[3], vb, mix;
                    auto out = [&] (int port) -> Two
                    {
                        switch (port)
                        {
                            case kRingsAudioOut:     return rings;
                            case kDissolveBAudioOut: return dissolveB;
                            case kVoiceWetAudioOut:  return vw;
                            case kFilterAudioOut:    return room[0];
                            case kDelayAudioOut:     return room[1];
                            case kReverbAudioOut:    return room[2];
                            case kResAudioOut:       return vb;
                            case kMixerMixOut:       return mix;
                            default:                 if (after[ports[port].node] && unknown.empty()) unknown = std::string (ports[port].id) + " (after the resonator) at sample " + std::to_string (i); return { e.output (port, 0), e.output (port, 1) };
                        }
                    };
                    auto in = [&] (int input) -> Two      // its cables, each held to 4, summed, times RD10's gate
                    {
                        const int k = input - kFirstInput;
                        Two s;
                        for (int q = 0; q < kMaxFanIn && e.live.source[k][q] >= 0; ++q) { const Two v = out (e.live.source[k][q]); s.l += clip (v.l); s.r += clip (v.r); }
                        return { s.l * e.gate[k], s.r * e.gate[k] };
                    };
                    auto aligned = [&] (int a, Two v) -> Two      // `late` samples earlier if it waits, by the test's rule
                    {
                        line[(size_t) a][i] = v;
                        const int k = kAligned[a] - kFirstInput;
                        bool waits = e.live.source[k][0] >= 0;
                        for (int q = 0; q < kMaxFanIn && e.live.source[k][q] >= 0; ++q) waits = waits && ! after[ports[e.live.source[k][q]].node];
                        const float w = e.alignW[a] > 0.0f && e.alignW[a] < 1.0f ? e.alignW[a] : waits ? 1.0f : 0.0f;
                        const Two d = i >= L ? line[(size_t) a][i - L] : Two {};
                        return w == 1.0f ? d : w == 0.0f ? v : Two { (1.0f - w) * v.l + w * d.l, (1.0f - w) * v.r + w * d.r };
                    };
                    // RINGS, handing its input through: what it was given `late` samples earlier, from its start
                    const Two ri = in (kRingsAudioIn);
                    given[i] = e.ringsRunning ? 0.5f * (ri.l + ri.r) * e.ringsP.drive : 0.0f;
                    if (e.ringsRunning && ! was) from = i;
                    if (! e.ringsRunning && was) twin.reset();      // the replica rests where the engine's does
                    float tl = 0.0f, tr = 0.0f;
                    if (e.ringsRunning) { noisy (twin); twin.process (0.5f * (ri.l + ri.r), tl, tr, e.ringsP); }
                    tErr += (double) (0.5f * tl - e.output (kRingsAudioOut, 0)) * (0.5f * tl - e.output (kRingsAudioOut, 0));
                    was = e.ringsRunning;
                    const float ro = e.ringsRunning && i >= L && i - L >= from ? 0.5f * given[i - L] : 0.0f;
                    rings = { ro, ro };
                    rErr += (double) (ro - e.output (kRingsAudioOut, 0)) * (ro - e.output (kRingsAudioOut, 0)); rSig += (double) ro * ro;
                    if (e.bRuns && unknown.empty()) unknown = "DISSOLVE B running at sample " + std::to_string (i);      // bypassed throughout: its output is its input
                    dissolveB = e.hears[kNodeDissolveB] ? in (kDissolveBAudioIn) : Two {};
                    const bool known = i >= L + extra;
                    const auto& wt = control == 2 ? fresh[i] : known ? fresh[i - L - extra] : e.now;      // (the first `late` samples are not compared)
                    const Two en = aligned (0, in (kVoiceWetEngineIn)), re = aligned (1, in (kVoiceWetReferenceIn));
                    if (e.hears[kNodeVoiceWet]) vw = { wt.engine * (wt.trim * en.l) + wt.reference * re.l, wt.engine * (wt.trim * en.r) + wt.reference * re.r };
                    for (int k = 0; k < 3; ++k)      // ROOM's three, bypassed throughout (ROOM off): each its input where heard
                    {
                        if (e.roomRuns[k] && unknown.empty()) unknown = "ROOM running at sample " + std::to_string (i);
                        if (e.hears[kNodeFilter + k]) room[k] = in (kFilterAudioIn + k);
                    }
                    const Two dry = aligned (2, in (kResAudioIn)), wet = aligned (3, in (kVoiceBlendWetIn));
                    if (e.hears[kNodeVoice]) vb = { wt.dry * dry.l + (1.0f - wt.dry) * (1.0f - wt.mix) * dry.l + wt.mix * wet.l, wt.dry * dry.r + (1.0f - wt.dry) * (1.0f - wt.mix) * dry.r + wt.mix * wet.r };
                    for (int ch = 1; ch < kNumChannels; ++ch) if (e.live.source[kMixerIn1 + ch - kFirstInput][0] >= 0 && unknown.empty()) unknown = "mixer channel " + std::to_string (ch + 1) + " cabled";
                    mix = aligned (kFirstMixerAligned, in (kMixerIn1));      // one channel at its defaults passes it bit for bit (MX-01)
                    const Two m = in (kMasterAudioIn);
                    const float level = 2.0f * wt.level * wt.level;
                    const Two master { Engine::kCeiling * std::tanh (level * m.l / Engine::kCeiling), Engine::kCeiling * std::tanh (level * m.r / Engine::kCeiling) };
                    if (! known) continue;
                    auto add = [&] (int k, Two want, float l, float r) { err[k] += (double) (l - want.l) * (l - want.l) + (double) (r - want.r) * (r - want.r); sig[k] += (double) want.l * want.l + (double) want.r * want.r; };
                    add (0, vw, e.output (kVoiceWetAudioOut, 0), e.output (kVoiceWetAudioOut, 1));
                    add (1, vb, e.output (kResAudioOut, 0), e.output (kResAudioOut, 1));
                    add (2, master, ml, mr);
                }
                ringsModel = rSig > 0 ? db (std::sqrt (rErr / rSig)) : 0.0;
                replica = rSig > 0 ? db (std::sqrt (tErr / rSig)) : 0.0;
                std::array<double, 3> d;
                if (! unknown.empty()) std::printf ("          RP-05 transitions, control %d: not modelled: %s\n", control, unknown.c_str());
                for (int k = 0; k < 3; ++k) d[(size_t) k] = ! unknown.empty() || sig[k] <= 0 ? 999.0 : db (std::sqrt (err[k] / sig[k]));
                return d;
            };
            double rm = 0, twin = 0, unused = 0;
            const auto r0 = transitions (0, 0.5f, rm, twin), r1 = transitions (1, 0.5f, unused, unused), r2 = transitions (2, 0.5f, unused, unused);
            const auto r3 = transitions (3, 0.5f, unused, unused), one = transitions (0, 1.0f, unused, unused);
            auto passes = [] (const std::array<double, 3>& r) { return r[0] < -60.0 && r[1] < -60.0 && r[2] < -60.0; };
            auto detected = [&] (const std::array<double, 3>& r) { bool d = false; for (size_t k = 0; k < 3; ++k) d = d || (r[k] >= -60.0 && r[k] >= r0[k] + 10.0); return d; };
            auto three = [] (const std::array<double, 3>& r) { return num (r[0], 1) + ", " + num (r[1], 1) + ", " + num (r[2], 1); };
            std::printf ("          RP-05 transitions (reported): Rings handing its input through, the model (RINGS IN `late` samples earlier) against RINGS' output %.1f dB, the replica %.1f dB; "
                         "the controls read one sample late %s dB; at MIX 1, %s dB\n", rm, twin, three (r3).c_str(), three (one).c_str());
            check (passes (r0) && detected (r1) && detected (r2), who + "through 18 changes of model and DISSOLVE, MIX 0.5, against the test's own oracle (RT-38's rule; RINGS IN `late` samples earlier): "
                   + three (r0) + " dB at VOICE WET, VOICE BLEND and the master (below -60 dB); the controls: DRY one sample late " + three (r1) + " dB, the controls without their wait " + three (r2) + " dB (each detected)");
        }
        {   // DISSOLVE after the resonator, and half and half: its echo stands as far behind the dry sound as it does alone
            double gap[5] = {};
            for (int place : { 1, 3, 4 })
            {
                Engine e;
                e.prepare (fs);
                Buf click ((size_t) (fs * 1.0), 0.0f);
                for (size_t i = 0; i < click.size(); ++i) { const double t = ((double) i / fs - 0.3) / 0.0004; click[i] = (float) (0.2 * std::exp (-t * t)); }
                Buf l (click.size()), r (click.size());
                auto c = ringsControls (0, place);
                c.p[kMix] = 0.5f; c.p[kShape] = 0.0f; c.p[kFeedback] = 0.0f; c.p[kPitch] = 0.6f; c.p[kDrift] = 0.0f; c.p[kTone] = 1.0f;
                for (size_t i = 0; i < click.size(); ++i) { noisy (e.rings); e.process (&click[i], &click[i], &click[i], &l[i], &r[i], 1, c); }
                auto peakAt = [&] (size_t a, size_t b) { size_t best = a; for (size_t i = a; i < b; ++i) if (std::abs (l[i]) > std::abs (l[best])) best = i; const double p = std::abs (l[best - 1]), q = std::abs (l[best]), s = std::abs (l[best + 1]); return (double) best + 0.5 * (p - s) / (p - 2.0 * q + s); };
                const size_t dry = (size_t) (fs * 0.3) + (size_t) late;
                gap[place] = peakAt (dry + (size_t) (fs * 0.02), l.size() - 2) - peakAt (dry - (size_t) (fs * 0.005), dry + (size_t) (fs * 0.005));
            }
            check (gap[1] > 0.02 * fs && std::abs (gap[3] - gap[1]) < 1.0, who + "DISSOLVE after the resonator: its echo is " + num (gap[3] - gap[1], 3) + " samples from where it is alone (" + num (1000.0 * gap[1] / fs, 2) + " ms behind the dry)");
        }
        check (probe.latency() == late && [&] { std::mt19937 g (3); bool same = true; Controls c = ringsControls(); Buf l (256), r (256);
            for (int k = 0; k < 400; ++k) { c.model = (int) (g() % 3); legacy (c, (int) (g() % 5)); c.mode = (Mode) (g() % 3); c.p[g() % kNumParams] = (float) (g() % 100) / 99.0f; if (k % 50 == 0) probe.panic(); probe.process (x.data(), x.data(), local.data(), l.data(), r.data(), 256, c); same = same && probe.latency() == late; } return same; }(),
               who + "the latency is set in prepare only (400 blocks of random models, DISSOLVE, modes and parameters, and PANIC)");

        // PANIC: nothing in any history, from any voice, in the middle of a change
        bool silent = true, sounded = true;
        int changes = 0;
        for (int from = 0; from < 15; ++from)
            for (int to = 0; to < 15; ++to)
            {
                if (fs != 48000.0 && (from * 15 + to) % 7 != 0) continue;      // all 225 at 48 kHz, every seventh elsewhere
                ++changes;
                Engine e;
                e.prepare (fs);
                Buf l (2048), r (2048);
                const auto loud = noiseBuf (2048, 0.4f, 5);
                const Buf quiet (2048, 0.0f);
                for (int k = 0; k < (int) (fs * 0.8 / 2048); ++k) e.process (loud.data(), loud.data(), loud.data(), l.data(), r.data(), 2048, ringsControls (from % 3, from / 3));
                sounded = sounded && rmsOf (l) > 1.0e-4;
                e.process (loud.data(), loud.data(), loud.data(), l.data(), r.data(), 300, ringsControls (to % 3, to / 3));      // mid-change
                e.panic();
                for (int k = 0; k < 8; ++k) { e.process (quiet.data(), quiet.data(), quiet.data(), l.data(), r.data(), 2048, ringsControls ((to + k / 3) % 3, to / 3)); for (float v : l) silent = silent && v == 0.0f; for (float v : r) silent = silent && v == 0.0f; }
            }
        check (silent && sounded, who + "PANIC in the middle of " + std::to_string (changes) + " changes of model and place of DISSOLVE, silence in: exact silence out");
        {   // and reset gives the path of a new one: nothing of what came before
            Path used, fresh;
            used.prepare (fs); fresh.prepare (fs);
            const auto p = stringParams();
            through (used, noiseBuf (7001, 0.4f, 8), p);
            used.reset();
            const auto a = through (used, x, p), b = through (fresh, x, p);
            check (a.l == b.l && a.r == b.r, who + "a reset path is a new path, bit for bit");
        }
    }
    std::printf ("RP-07 no allocation with the resamplers, on a thread that has never run the engine\n");
    for (double fs : { 44100.0, 96000.0 })
    {
        auto e = std::make_unique<Engine>();
        e->prepare (fs);
        const auto x = noiseBuf (64, 0.4f, 5);
        int during = -1;
        std::thread t ([&] { Tap::now() = nullptr;      // (the tests' own tap: its first use on a thread allocates, the product has none)
            Buf l (64), r (64); Controls c = ringsControls(); watched = pthread_self(); allocs = 0; malloc_logger = countAllocs;
            for (int b = 0; b < 3000; ++b) { c.model = (b / 40) % 3; legacy (c, (b / 90) % 5); c.strum = (b / 70) % 3; c.p[b % kNumParams] = (float) (b % 17) / 16.0f; e->process (x.data(), x.data(), x.data(), l.data(), r.data(), 64, c); if (b % 700 == 699) e->panic(); }
            malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (during == 0, num (fs / 1000.0, 1) + " kHz: " + std::to_string (during) + " allocations in 3000 blocks with model and DISSOLVE changes and PANIC");
    }
}

// =====================================================================================================================
// R5: switching the model keeps what is ringing (RP-08)
static float steepest (const Buf& x, size_t from, size_t to) { float s = 0; for (size_t i = std::max<size_t> (1, from); i < std::min (to, x.size()); ++i) s = std::max (s, std::abs (x[i] - x[i - 1])); return s; }
static double levelDb (const Stereo& y, size_t from, size_t to) { double e = 0; for (size_t i = from; i < to && i < y.l.size(); ++i) e += (double) y.l[i] * y.l[i] + (double) y.r[i] * y.r[i]; return 10.0 * std::log10 (e / (double) (2 * (to - from)) + 1e-20); }
/** 48 kHz. `plan (i)`: the model at sample i. */
static Stereo switched (const Buf& x, RingsVoice::Params p, const std::function<int (size_t)>& plan, Path* keep = nullptr)
{
    Path own;
    Path& path = keep != nullptr ? *keep : own;
    path.prepare (48000.0);
    Stereo y { Buf (x.size()), Buf (x.size()) };
    for (size_t i = 0; i < x.size(); ++i) { p.model = plan (i); path.process (x[i], y.l[i], y.r[i], p); }
    return y;
}
static void modelSwitching (int strum, int stereo)
{
    std::printf ("RP-08 switching the model, strum %d, centre %d\n", strum, stereo);
    const size_t s = 48000;
    auto ringing = params (0, 48.0f, 0.4f, 0.7f, 0.7f, 0.3f);
    ringing.strum = strum; ringing.stereo = stereo;
    {   // while ringing with nothing coming in: no step, and the tail goes on, until it rests 60 dB down
        auto brief = ringing;
        brief.damping = 0.45f;
        for (int from = 0; from < 3; ++from)
            for (int to = 0; to < 3; ++to)
            {
                if (from == to) continue;
                Buf x = noiseBuf (s * 9, 0.3f, 31);
                std::fill (x.begin() + (long) s, x.end(), 0.0f);
                const size_t at = s + 4801;                           // 0.1 s after the input ends
                const auto kept = switched (x, brief, [=] (size_t) { return from; }), y = switched (x, brief, [=] (size_t i) { return i < at ? from : to; });
                const float step = std::max (steepest (y.l, at, at + 4800), steepest (y.r, at, at + 4800)), was = std::max (steepest (kept.l, at, at + 4800), steepest (kept.r, at, at + 4800));
                double off = 0, until = 0, down = 0;
                for (size_t w = at + 480; w + 4800 < x.size(); w += 4800) { down = levelDb (kept, w, w + 4800) - levelDb (kept, at - 4800, at); if (down < -55.0) break; off = std::max (off, std::abs (levelDb (y, w, w + 4800) - levelDb (kept, w, w + 4800))); until = (double) (w + 4800 - at) / s; }
                const std::string who = std::string (kModels[from]) + " to " + kModels[to] + ": ";
                check (step < was + 0.03f, who + "steepest sample step " + num (step, 4) + " (without the switch " + num (was, 4) + ")");
                check (off < 1.0 && until > 0.3 && (down < -55.0 || until > 7.5), who + "the old tail within " + num (off, 3) + " dB of itself without the switch, for " + num (until, 1) + " s, down to " + num (down, 1) + " dB");
            }
    }
    {   // while a broadcast plays, all six pairs: exactly one engine left to its excitation fading out over 10 ms, plus one whose excitation fades in. Nothing else, so no step.
        // (Steps against a tone, and a switch every 50 ms: RP-08 in Tests.cpp. The steepest step of two loud, noisy sounds together says nothing: docs/p1/RINGS-R5.md)
        const auto x = broadcastLike (s * 3, 33);
        const size_t at = s + 1234;
        for (int from = 0; from < 3; ++from)
            for (int to = 0; to < 3; ++to)
            {
                if (from == to) continue;
                const auto y = switched (x, ringing, [=] (size_t i) { return i < at ? from : to; });
                RingsVoice left, taken;
                auto p = ringing, q = ringing;
                p.model = from; q.model = to;
                size_t differ = 0;
                double energy = 0;
                for (size_t i = 0; i < 2 * s; ++i)
                {
                    const float e = i < at ? 0.0f : i >= at + 480 ? 1.0f : 0.5f * (1.0f + std::cos (3.14159265358979f * (float) (480 - (i - at)) / 480.0f));
                    float l, r, l2 = 0.0f, r2 = 0.0f;
                    left.process (i < at ? x[i] : (1.0f - e) * x[i], l, r, p);
                    if (i >= at) taken.process (e * x[i], l2, r2, q);
                    differ += i < at ? y.l[i] != l : y.l[i] != l2 + l;
                    energy += (double) l2 * l2;
                }
                check (differ == 0 && energy > 1.0, std::string (kModels[from]) + " to " + kModels[to] + " while a broadcast plays: the two engines and nothing else, for a second (" + std::to_string (differ) + " samples differ)");
            }
    }
    {   // a tail that outlasts 8 s is faded over one, not cut
        auto p = ringing;
        p.damping = 1.0f; p.note = 36.0f;
        Buf x = noiseBuf (s * 11, 0.3f, 35);
        std::fill (x.begin() + (long) s, x.end(), 0.0f);
        const auto kept = switched (x, p, [] (size_t) { return 1; }), y = switched (x, p, [=] (size_t i) { return i < s ? 1 : 0; });
        const size_t end = s + 9 * s;
        const double at8 = levelDb (kept, s + 8 * s, s + 8 * s + 4800);
        check (at8 > levelDb (kept, s - 4800, s) - 60.0, "the tail used here does outlast 8 s (" + num (at8 - levelDb (kept, s - 4800, s), 1) + " dB)");
        double off = 0;
        for (size_t w = s + 960; w + 4800 <= s + 8 * s; w += 4800) off = std::max (off, std::abs (levelDb (y, w, w + 4800) - levelDb (kept, w, w + 4800)));
        check (off < 1.0, "for 8 s it is within " + num (off, 3) + " dB of itself without the switch");
        const double half = levelDb (y, s + 8 * s + s / 2 - 1200, s + 8 * s + s / 2 + 1200) - levelDb (kept, s + 8 * s + s / 2 - 1200, s + 8 * s + s / 2 + 1200);
        check (std::abs (half + 6.0) < 1.0, "half way through the second it is " + num (half, 2) + " dB (a raised cosine is -6)");
        check (levelDb (y, end + 100, x.size()) < -190.0, "after it, nothing: " + num (levelDb (y, end + 100, x.size()), 0) + " dB");
        check (steepest (y.l, s + 8 * s - 100, x.size()) < steepest (kept.l, s + 8 * s - 100, x.size()) + 0.001f, "without a step");
    }
    {   // switches closer together than the tail: the newest tail is kept, the older fades in 20 ms
        auto p = ringing;
        p.damping = 0.9f;
        Buf x = noiseBuf (s * 3, 0.3f, 37);
        std::fill (x.begin() + (long) s, x.end(), 0.0f);              // only the first model is ever excited
        const size_t first = s + 480, second = first + s / 2;
        const auto kept = switched (x, p, [] (size_t) { return 1; }), y = switched (x, p, [=] (size_t i) { return i < first ? 1 : i < second ? 0 : 2; });
        check (levelDb (y, second - 2400, second) > levelDb (kept, second - 2400, second) - 1.0, "before the second switch the first tail is there");
        check (levelDb (y, second + 960 + 24 + 2, second + 960 + 4800) < -190.0, "20 ms after the second switch it is gone (" + num (levelDb (y, second + 960 + 26, second + 960 + 4800), 0) + " dB)");
        check (steepest (y.l, second - 10, second + 1200) < steepest (kept.l, second - 10, second + 1200) + 0.001f, "without a step");
    }
    {   // a switch that has come to rest leaves the engine as a new one would be
        Path used;
        Buf x = noiseBuf (s * 2, 0.3f, 39);
        std::fill (x.begin() + (long) s / 2, x.end(), 0.0f);
        auto p = params (0, 60.0f, 0.3f, 0.6f, 0.05f, 0.3f);          // a short tail
        p.strum = strum; p.stereo = stereo;
        Buf again = x;
        again.insert (again.end(), x.begin(), x.end());
        const auto y = switched (again, p, [=] (size_t i) { return i < x.size() ? 2 : 0; }), fresh = switched (x, p, [] (size_t) { return 0; });
        size_t differ = 0;
        for (size_t i = 960; i < x.size(); ++i) differ += std::abs (y.l[x.size() + i] - fresh.l[i]) > 0.02f * 0.3f;
        check (differ < x.size() / 50, "after the crossfade of the excitation the new model sounds as it does alone (" + std::to_string (differ) + " samples apart)");
    }
}

// =====================================================================================================================
// R6: what the LAB offers
static void strum()
{
    std::printf ("R6 strum: one pluck per hit, none from a model switch, none in a tail\n");
    for (int kind : { 1, 2 }) {
    auto path = [kind] (int model, bool pluck, const std::function<int (size_t)>& hits, const std::function<int (size_t)>& plan) {
        Path p; p.prepare (48000.0);
        auto q = params (model, 48.0f, 0.3f, 0.6f, 0.5f, 0.3f); q.strum = pluck ? kind : 0;
        Stereo y { Buf (48000 * 3), Buf (48000 * 3) };
        for (size_t i = 0; i < y.l.size(); ++i) { q.hits = hits (i); q.model = plan (i); p.process (0.0f, y.l[i], y.r[i], q); }
        return y; };
    auto level = [] (const Buf& x, size_t a, size_t b) { float m = 0; for (size_t i = a; i < b; ++i) m = std::max (m, std::abs (x[i])); return m; };
    for (int model = 0; model < 3; ++model)
    {
        auto one = path (model, true, [] (size_t i) { return i >= 48000 ? 1 : 0; }, [=] (size_t) { return model; });
        check (level (one.l, 0, 48000) == 0.0f && level (one.l, 48000, 96000) > 1.0e-3f, std::string (kModels[model]) + ": silent before the hit, plucked by it (peak " + num (level (one.l, 48000, 96000), 4) + ")");
        auto none = path (model, false, [] (size_t i) { return i >= 48000 ? 1 : 0; }, [=] (size_t) { return model; });
        check (level (none.l, 0, none.l.size()) == 0.0f, std::string (kModels[model]) + ": without the option a hit plucks nothing");
        auto later = path (model, true, [] (size_t) { return 7; }, [=] (size_t i) { return i < 48000 ? model : (model + 1) % 3; });
        check (level (later.l, 0, later.l.size()) == 0.0f, std::string (kModels[model]) + ": neither a start nor a switch plucks, whatever the count of hits");
        auto tail = path (model, true, [] (size_t i) { return i >= 96000 ? 2 : i >= 24000 ? 1 : 0; }, [=] (size_t i) { return i < 48000 ? model : (model + 1) % 3; });
        auto fresh = path ((model + 1) % 3, true, [] (size_t i) { return i >= 48000 ? 1 : 0; }, [=] (size_t) { return (model + 1) % 3; });      // begun when the switch began it: the strings' noise is the same
        auto kept = path (model, true, [] (size_t i) { return i >= 24000 ? 1 : 0; }, [=] (size_t) { return model; });
        double off = 0;
        for (size_t i = 96100; i < 120000; ++i) off = std::max (off, (double) std::abs (tail.l[i] - (fresh.l[i - 48000] + kept.l[i])));
        check (off < 0.02, std::string (kModels[model]) + ": a hit after a switch plucks the new model only (" + num (off, 4) + " from the new one plucked plus the old one ringing on)");
    }
    }
}
// R7: the pluck into the external input (strum 2): strength, kinship with upstream's, and the broadcast left alone
static void strike()
{
    std::printf ("R7 strike: the pluck beside the broadcast\n");
    auto voice = [] (RingsVoice::Params p, const std::function<float (size_t)>& in, size_t n, size_t hit) { RingsVoice v; Stereo y { Buf (n), Buf (n) }; for (size_t i = 0; i < n; ++i) { p.hits = i >= hit ? 1 : 0; v.process (in (i), y.l[i], y.r[i], p); } return y; };
    auto silence = [] (size_t) { return 0.0f; };
    auto levelOf = [] (const Stereo& y, size_t a, size_t b) { return levelDb (y, a, b); };
    for (int model = 0; model < 3; ++model)
    {
        double least = 400, worst = 0, closest = 400, farthest = 0;
        for (float note : { 36.0f, 48.0f, 72.0f }) for (float brightness : { 0.2f, 0.6f, 1.0f }) for (float position : { 0.2f, 0.7f })
        {
            auto p = params (model, note, 0.4f, brightness, 0.55f, position);
            p.strum = 2;
            double last = -400;
            for (float velocity : { 0.1f, 0.25f, 0.5f, 1.0f }) { p.velocity = velocity; const double d = levelOf (voice (p, silence, 48000, 12000), 12000, 36000); if (velocity > 0.1f) least = std::min (least, d - last); last = d; }
            p.strum = 1;
            const double own = levelOf (voice (p, silence, 48000, 12000), 12000, 36000);
            worst = std::max (worst, std::abs (last - own)); closest = std::min (closest, last - own); farthest = std::max (farthest, last - own);
        }
        check (least >= 2.0, std::string (kModels[model]) + ": a harder hit is louder, 0.1, 0.25, 0.5, 1.0, at 3 notes, 3 brightnesses, 2 positions (smallest rise " + num (least, 1) + " dB, at least 2)");
        if (model == RingsVoice::kSympathetic) std::printf ("        (listed for the owner) sympathetic: all strings are struck, upstream's own strikes one: %.1f to %.1f dB from its level\n", closest, farthest);
        else check (worst <= 6.0, std::string (kModels[model]) + ": at full strength within 6 dB of upstream's own pluck (" + num (closest, 1) + " to " + num (farthest, 1) + ")");

        auto p = params (model, 48.0f, 0.3f, 0.6f, 0.5f, 0.3f);
        const Buf x = broadcastLike (96000, 31);
        auto broadcastIn = [&] (size_t i) { return x[i]; };
        const auto without = voice (p, broadcastIn, x.size(), x.size());
        p.strum = 2;
        const auto with = voice (p, broadcastIn, x.size(), x.size());
        check (with.l == without.l && with.r == without.r, std::string (kModels[model]) + ": between hits the broadcast sounds as without it, sample for sample");
        // a pluck into a ringing tail: no step the same pluck into silence does not have
        p.strum = 1; p.strum = 2;
        auto ping = [&] (size_t i) { return i < 4800 ? x[i + 9600] : 0.0f; };
        const auto tail = voice (p, ping, 48000, 48000), plucked = voice (p, ping, 48000, 24000), fresh = voice (p, silence, 48000, 24000);
        float beyond = 0;
        for (size_t i = 23900; i < 26400; ++i) beyond = std::max (beyond, std::abs ((plucked.l[i] - plucked.l[i - 1])) - std::abs (tail.l[i] - tail.l[i - 1]) - std::abs (fresh.l[i] - fresh.l[i - 1]));
        check (beyond < 0.03f, std::string (kModels[model]) + ": a pluck into a ringing tail adds no step of its own (" + num (beyond, 4) + ")");
        // reset in the middle of it
        RingsVoice v;
        p.hits = 0; float l, r, most = 0;
        for (int i = 0; i < 4800; ++i) v.process (0.0f, l, r, p);
        ++p.hits;
        for (int i = 0; i < 30; ++i) v.process (0.0f, l, r, p);
        v.reset();
        for (int i = 0; i < 48000; ++i) { v.process (0.0f, l, r, p); most = std::max ({ most, std::abs (l), std::abs (r) }); }
        check (most == 0.0f, std::string (kModels[model]) + ": reset in the middle of a pluck leaves silence");
    }
    // the engine: what the hit is worth
    auto engine = [] (int strum, float depth, float couple, float hit)
    {
        auto c = ringsControls();
        Graph g;
        g.connect (kLocalAudioOut, kResAudioIn);
        g.connect (kRoomActivityOut, kResExciteIn, depth);
        apply (migrate ({ .cables = g }), c);
        c.strum = strum; c.p[kCouple] = couple; c.p[kLevel] = 0.3f;
        auto e = std::make_unique<Engine>();
        e->prepare (48000.0);
        const Buf zero (480, 0.0f);
        Buf l (480), r (480);
        double sum = 0;
        for (int b = 0; b < 150; ++b) { c.room = { 0.0f, b % 50 == 25 || b % 50 == 26 ? hit : 0.0f, 0.0f }; e->process (zero.data(), zero.data(), zero.data(), l.data(), r.data(), 480, c); for (float v : l) sum += (double) v * v; }
        return 10.0 * std::log10 (sum / 72000.0 + 1e-30);
    };
    for (int strum : { 1, 2 })
    {
        const std::string who = "strum " + std::to_string (strum) + ": ";
        check (engine (strum, 1.0f, 0.8f, 1.0f) > -60.0, who + "a hit plucks (" + num (engine (strum, 1.0f, 0.8f, 1.0f), 1) + " dBFS)");
        check (engine (strum, 1.0f, 0.0f, 1.0f) < -200.0 && engine (strum, 0.0f, 0.8f, 1.0f) < -200.0 && engine (strum, -1.0f, 0.8f, 1.0f) < -200.0 && engine (strum, 1.0f, 0.8f, 0.1f) < -200.0, who + "nothing with COUPLE 0, DEPTH 0, a negative DEPTH (it ducks) or too small a hit");
    }
    auto rises = [&] (const std::function<double (float)>& f) { const double a = f (0.25f), b = f (0.5f), c = f (1.0f); return std::min (b - a, c - b); };
    check (rises ([&] (float v) { return engine (2, v, 0.8f, 1.0f); }) > 2.0, "strum 2: DEPTH 0.25, 0.5, 1.0: each louder (smallest rise " + num (rises ([&] (float v) { return engine (2, v, 0.8f, 1.0f); }), 1) + " dB)");
    check (rises ([&] (float v) { return engine (2, 1.0f, v, 1.0f); }) > 2.0, "strum 2: COUPLE 0.25, 0.5, 1.0: each louder (smallest rise " + num (rises ([&] (float v) { return engine (2, 1.0f, v, 1.0f); }), 1) + " dB)");
    auto rising = [] (float peak)      // 0.4 for 1 ms, then the peak: what the hit is worth is its peak, not where it crossed the threshold
    {
        auto c = ringsControls();
        Graph g;
        g.connect (kRoomActivityOut, kResExciteIn);
        apply (migrate ({ .cables = g }), c);
        c.strum = 2; c.p[kCouple] = 0.8f;
        auto e = std::make_unique<Engine>();
        e->prepare (48000.0);
        const Buf zero (48, 0.0f);
        Buf l (48), r (48);
        for (int b = 0; b < 200; ++b) { c.room = { 0.0f, b == 100 ? 0.4f : b > 100 && b < 120 ? peak : 0.0f, 0.0f }; e->process (zero.data(), zero.data(), zero.data(), l.data(), r.data(), 48, c); }
        return (double) e->resonator().velocity;
    };
    check (std::abs (rising (1.0f) - 0.8) < 0.01 && std::abs (rising (0.5f) - 0.4) < 0.01, "strum 2: a hit's strength is its peak in its first 4 ms, times COUPLE (" + num (rising (1.0f)) + ", " + num (rising (0.5f)) + ")");
    check (engine (2, 1.0f, 0.8f, 1.0f) - engine (2, 1.0f, 0.8f, 0.5f) > 2.0, "strum 2: a hit of 1.0 is louder than one of 0.5 (" + num (engine (2, 1.0f, 0.8f, 1.0f) - engine (2, 1.0f, 0.8f, 0.5f), 1) + " dB)");
}

/** RP-19, on its registered fixture: 5 s of noise bursts (half a second on, half off), 5 values each of structure, brightness, damping and position; no setting left
    out of balance and mono. Character: mean side to mid energy over the settings that are not dropouts as auditioned (a channel more than 24 dB down there).
    Position through 0.5 in steps of 0.01, at five structures and two brightnesses. Option 0 is as auditioned, 1 steps over the silent place, 2 fills it. */
// R7: what FEEDBACK and DRIFT are (docs/p1/RINGS-R7.md)
static double ringTime (int model, int decayLaw, float feedback, float note, bool played, double* atEnd = nullptr)      // seconds to -60 dB of what a one second burst left ringing
{
    auto e = std::make_unique<Engine>();
    e->prepare (48000.0);
    auto c = ringsControls (model);
    c.p[kPitch] = (note - 36.0f) / 48.0f; c.p[kFeedback] = feedback; c.p[kLevel] = 0.3f; c.decay = decayLaw;
    c.strum = played ? Controls::kPlayedStrum : 0; c.stereo = played ? Controls::kPlayedStereo : 0; c.strikeResponse = played ? Controls::kPlayedStrikeResponse : 0;
    const size_t n = 48000 * 13 / 480 * 480;
    const Buf x = noiseBuf (48000, 0.3f, 9);
    Buf l (n), r (n), in (n, 0.0f);
    std::copy (x.begin(), x.end(), in.begin());
    for (size_t a = 0; a < n; a += 480) e->process (&in[a], &in[a], &in[a], &l[a], &r[a], 480, c);
    auto level = [&] (double t) { return levelDb ({ l, r }, (size_t) (48000.0 * t), (size_t) (48000.0 * (t + 0.05))); };
    const double from = level (1.1);
    if (atEnd != nullptr) *atEnd = level (12.5) - from;
    // the time it takes to fall by 20 dB, three times; or, if it has not by the end, the slope there
    for (double t = 1.1; t < 12.9; t += 0.02) if (level (t) < from - 20.0) return 3.0 * (t - 1.1);
    return 60.0 * 11.4 / std::max (1.0e-3, from - level (12.5));
}
static void feedbackDrift (bool played)
{
    std::printf ("R7 FEEDBACK: seconds to -60 dB at FEEDBACK 0.1 ... 1.0, notes 36, 48, 72, %s\n", played ? "as played" : "in the gates' configuration");
    static const float ks[] = { 0.1f, 0.25f, 0.4f, 0.55f, 0.7f, 0.85f, 1.0f };
    double t[2][3][3][7];
    std::vector<std::function<void()>> jobs;
    for (int law = 0; law < 2; ++law) for (int m = 0; m < 3; ++m) for (int q = 0; q < 3; ++q) for (int k = 0; k < 7; ++k) jobs.push_back ([&, law, m, q, k] { t[law][m][q][k] = ringTime (m, law, ks[k], q == 0 ? 36.0f : q == 1 ? 48.0f : 72.0f, played); });
    { std::atomic<size_t> next { 0 }; std::vector<std::thread> pool; for (unsigned i = 0; i < std::max (2u, std::thread::hardware_concurrency()); ++i) pool.emplace_back ([&] { for (size_t k; (k = next++) < jobs.size();) jobs[k](); }); for (auto& p : pool) p.join(); }
    for (int law = 0; law < 2; ++law) for (int m = 0; m < 3; ++m) for (int q = 0; q < 3; ++q) { std::printf ("        %-24s %-12s note %d:", law == 0 ? "as auditioned" : "strings damped", kModels[m], q == 0 ? 36 : q == 1 ? 48 : 72); for (int k = 0; k < 7; ++k) std::printf (" %7.2f", t[law][m][q][k]); std::printf ("\n"); }
    for (int m = 0; m < 3; ++m)
    {
        double worst = 1;
        for (int k = 0; k < 6; ++k)
        {
            const double want = 0.12 * std::exp (6.17 * (double) ks[k]);
            if (m == RingsVoice::kSympathetic && want < 0.9 * t[0][m][1][k]) worst = std::max (worst, std::max (t[1][m][1][k] / want, want / t[1][m][1][k]));
        }
        if (m == RingsVoice::kSympathetic && played && worst >= 1.6) std::printf ("        (TARGET NOT MET, listed for the owner) sympathetic, strings damped, as played: within a factor of %.2f (1.6): the strings ring longer by themselves there\n", worst);
        else if (m == RingsVoice::kSympathetic) check (worst < 1.6, "sympathetic, strings damped: within a factor of " + num (worst) + " of 0.12 e^(6.17 FEEDBACK) seconds at note 48, where that is shorter than its own (1.6)");
        else check (std::memcmp (t[0][m], t[1][m], sizeof t[0][m]) == 0, std::string (kModels[m]) + ": as auditioned either way");
        check (t[1][m][1][6] > 60.0, std::string (kModels[m]) + ": at the stop it holds, as auditioned (" + num (t[1][m][1][6], 0) + " s)");
    }
    {   // the sympathetic strings' decay is made by an output gain: while the broadcast goes on it must not be heard
        auto render = [] (int law, const Buf& x) { auto e = std::make_unique<Engine>(); e->prepare (48000.0); auto c = ringsControls (1); c.p[kFeedback] = 0.4f; c.p[kLevel] = 0.3f; c.decay = law; Stereo y { Buf (x.size()), Buf (x.size()) }; for (size_t a = 0; a + 480 <= x.size(); a += 480) e->process (&x[a], &x[a], &x[a], &y.l[a], &y.r[a], 480, c); return y; };
        const Buf steady = noiseBuf (48000 * 8, 0.2f, 4);
        check (std::abs (levelDb (render (1, steady), 96000, 384000) - levelDb (render (0, steady), 96000, 384000)) < 1.5, "sympathetic: a steady broadcast keeps its level (" + num (levelDb (render (1, steady), 96000, 384000) - levelDb (render (0, steady), 96000, 384000)) + " dB)");
        Buf steps = noiseBuf (48000 * 10, 0.4f, 5);
        for (size_t i = 48000 * 3; i < steps.size(); ++i) steps[i] *= 0.316f;                // 10 dB down at 3 s
        const auto y0 = render (0, steps), y1 = render (1, steps);
        const double late = levelDb (y1, 48000 * 7, 48000 * 10) - levelDb (y0, 48000 * 7, 48000 * 10);
        std::printf ("        (listed for the owner) sympathetic, 10 dB softer from 3 s on: %.1f dB below as auditioned in the first second after, %.1f in the third, %.1f later\n", levelDb (y1, 48000 * 3, 48000 * 4) - levelDb (y0, 48000 * 3, 48000 * 4), levelDb (y1, 48000 * 5, 48000 * 6) - levelDb (y0, 48000 * 5, 48000 * 6), late);
        check (late > -3.0, "sympathetic: 4 s after a 10 dB drop the softer broadcast has its level back (" + num (late) + " dB)");
        check (steepest (y1.l, 48000, 480000) < 1.2f * steepest (y0.l, 48000, 480000) + 0.01f, "sympathetic: no step from it (" + num (steepest (y1.l, 48000, 480000), 4) + ", as auditioned " + num (steepest (y0.l, 48000, 480000), 4) + ")");
    }

    for (int strum : { 1, 2 })
    {   // a hit long after everything was damped away is heard as ever
        auto pluckLevel = [&] (float damp) { RingsVoice v; auto p = params (1, 48.0f, 0.4f, 0.6f, 0.3f, 0.2f); p.strum = strum; p.damp = damp; Stereo y { Buf (48000 * 6), Buf (48000 * 6) }; const Buf x = noiseBuf (48000, 0.5f, 3); for (size_t i = 0; i < y.l.size(); ++i) { p.hits = i >= 240000 ? 1 : 0; v.process (i < x.size() ? x[i] : 0.0f, y.l[i], y.r[i], p); } return std::pair<double, double> { levelDb (y, 230000, 239000), levelDb (y, 240000, 245000) }; };
        const auto plain = pluckLevel (0.0f), damped = pluckLevel (2.0f);
        check (damped.first < plain.first - 60.0 && damped.second > plain.second - 4.0, "sympathetic, damped, strum " + std::to_string (strum) + ": what rang before is gone (" + num (damped.first - plain.first, 1) + " dB), a hit is heard (" + num (damped.second - plain.second, 1) + " dB)");
    }

    {   // what has been damped stays so when the model is left, and comes back gently when the choice is
        auto leave = [] (int kind)      // 0: stays; 1: the model is left after 1 s of silence; 2: the LAB choice is
        {
            auto e = std::make_unique<Engine>();
            e->prepare (48000.0);
            auto c = ringsControls (1);
            c.p[kFeedback] = 0.4f; c.p[kLevel] = 0.3f; c.decay = 1;
            const Buf x = noiseBuf (48000, 0.3f, 9);
            Stereo y { Buf (48000 * 3), Buf (48000 * 3) };
            Buf in (y.l.size(), 0.0f);
            std::copy (x.begin(), x.end(), in.begin());
            for (size_t a = 0; a < in.size(); a += 480) { if (a >= 96000) { if (kind == 1) c.model = 0; if (kind == 2) c.decay = 0; } e->process (&in[a], &in[a], &in[a], &y.l[a], &y.r[a], 480, c); }
            return y;
        };
        const auto stays = leave (0), left = leave (1), off = leave (2);
        check (std::abs (levelDb (left, 98400, 108000) - levelDb (stays, 98400, 108000)) < 1.0, "sympathetic, damped: its tail stays damped when the model is left (" + num (levelDb (left, 98400, 108000) - levelDb (stays, 98400, 108000), 1) + " dB from staying)");
        check (levelDb (off, 96000, 98400) < levelDb (off, 110000, 120000) - 6.0, "the choice undone comes back over a fifth of a second, not at once (" + num (levelDb (off, 96000, 98400), 1) + " dB in the first 50 ms, " + num (levelDb (off, 110000, 120000), 1) + " after 0.3 s)");
    }

    std::printf ("R7 DRIFT: position over 60 s\n");
    struct Walk { double lo = 9, hi = -9, path = 0, step = 0, mean = 0; };
    auto walk = [] (int kind, float knob, float depth, float source)
    {
        auto e = std::make_unique<Engine>();
        e->prepare (48000.0);
        auto c = ringsControls();
        Graph g;
        g.connect (kRoomLevelOut, kResDriftIn, depth);
        apply (migrate ({ .cables = g }), c);
        c.room = { source, 0.0f, 0.0f };
        c.drift = kind; c.p[kDrift] = knob; c.p[kCouple] = 1.0f;
        const Buf zero (16, 0.0f);
        Buf l (16), r (16);
        Walk w;
        double last = -1;
        int n = 0;
        for (int b = 0; b < 48000 * 60 / 16; ++b)
        {
            e->process (zero.data(), zero.data(), zero.data(), l.data(), r.data(), 16, c);
            if (b < 1500) continue;                                                                  // the smoothing of the cable has settled
            const double p = (double) e->resonator().position;
            if (last >= 0) { w.path += std::abs (p - last); w.step = std::max (w.step, std::abs (p - last)); }
            last = p; w.lo = std::min (w.lo, p); w.hi = std::max (w.hi, p); w.mean += p; ++n;
        }
        w.mean /= n;
        return w;
    };
    const auto still = walk (0, 0.4f, 1.0f, 0.0f);
    check (still.path == 0.0 && std::abs (still.mean - 0.4) < 1e-5, "as auditioned: the knob is the position, which stays");
    const auto none = walk (1, 0.0f, 1.0f, 0.0f), some = walk (1, 0.4f, 1.0f, 0.0f), more = walk (1, 0.9f, 1.0f, 0.0f);
    check (none.path < 1e-6 && some.hi - some.lo > 0.1 && more.hi - more.lo > some.hi - some.lo && more.path > 2.0 * some.path && more.lo >= 0.0 && more.hi <= 1.0, "movement: none at 0, wider and faster with the knob (" + num (some.hi - some.lo) + " wide at 0.4, " + num (more.hi - more.lo) + " at 0.9)");
    const auto other = walk (2, 0.4f, 1.0f, 0.0f);
    check (other.path == 0.0 && std::abs (other.mean - 0.4) < 1e-5, "anything else is a position");
    const auto fast = walk (1, 0.4f, 1.0f, 1.0f), slow = walk (1, 0.4f, -1.0f, 1.0f), neutral = walk (1, 0.4f, 0.0f, 1.0f);
    check (fast.path > 2.5 * some.path && slow.path < some.path / 2.5 && neutral.path == some.path, "movement: its cable moves it faster (" + num (fast.path / some.path) + " times at full depth), slower when negative (" + num (slow.path / some.path) + "), not at all at depth 0");
    check (fast.step < 1.0e-3 && more.step < 1.0e-3, "movement: no steps (" + num (fast.step, 6) + " per 16 samples)");
}

// R8: what the instrument opens with (docs/p1/OWNER-R7-AUDITION.md)
static void production()
{
    std::printf ("R8 what the instrument opens with: the pluck beside the broadcast, stepped over, DISSOLVE half and half\n");
    const Buf x = broadcastLike (48000 * 4, 41);
    auto render = [&] (int model, int strum, bool cable)
    {
        auto c = ringsControls (model);
        Graph g;
        g.connect (kRadioAudioOut, kResAudioIn);
        if (cable) g.connect (kRoomActivityOut, kResExciteIn);
        apply (migrate ({ .cables = g }), c);
        c.p[kCouple] = 0.8f; c.stereo = Controls::kPlayedStereo; c.strum = strum; c.strikeResponse = Controls::kPlayedStrikeResponse;
        auto e = std::make_unique<Engine>();
        e->prepare (48000.0);
        Stereo y { Buf (x.size()), Buf (x.size()) };
        for (size_t a = 0; a < x.size(); a += 480) { c.room.activity = (a / 480) % 50 == 25 ? 1.0f : 0.0f; e->process (&x[a], &x[a], &x[a], &y.l[a], &y.r[a], 480, c); }
        return y;
    };
    for (int model = 0; model < 3; ++model)
    {
        const auto plain = render (model, 0, false), opens = render (model, Controls::kPlayedStrum, false), hit = render (model, Controls::kPlayedStrum, true), unhit = render (model, 0, true);
        check (opens.l == plain.l && opens.r == plain.r, std::string (kModels[model]) + ": without hits the broadcast sounds as the resonator alone makes it sound, sample for sample");
        check (hit.l != unhit.l, std::string (kModels[model]) + ": a hit plucks");
    }
    check (Controls::kPlayedStrum == 2 && Controls::kPlayedStereo == 1 && Controls::kPlayedDissolve == 4 && Controls::kPlayedStrikeResponse == 2, "the pluck beside the broadcast, STEP OVER, DISSOLVE half before and half after, STRIKE's response Organic");
    {   // Organic, by what it does: the steady excitation backs off in over 0.3 s and comes back in seconds (docs/p0/STRIKE-RESPONSE.md, SR-04); Held would be at once, and 14 s
        auto c = ringsControls();
        c.strikeResponse = Controls::kPlayedStrikeResponse; c.p[kCouple] = 1.0f;
        Graph g;
        g.connect (kRoomActivityOut, kResExciteIn);
        apply (migrate ({ .cables = g }), c);
        auto e = std::make_unique<Engine>();
        e->prepare (48000.0);
        Buf zero (480, 0.0f), l (480), r (480);
        double to90 = -1, below50 = -1, below1 = -1;
        for (int b = 0; b < 1600; ++b)
        {
            const double t = b * 0.01;
            c.room.activity = t < 2.0 ? 1.0f : 0.0f;
            e->process (zero.data(), zero.data(), zero.data(), l.data(), r.data(), 480, c);
            const float now = e->strikeBackoff();
            if (to90 < 0 && now >= 0.9f) to90 = t;
            if (t > 2.0 && below50 < 0 && now < 0.5f) below50 = t - 2.0;
            if (t > 2.0 && below1 < 0 && now < 0.01f) below1 = t - 2.0;
        }
        check (to90 > 0.3 && to90 < 1.0 && below50 > 2.0 && below50 < 6.0 && below1 > 4.0 && below1 < 12.0, "STRIKE backs off as Organic does: 90 % after " + num (to90) + " s, under half " + num (below50) + " s after the hits end, under 1 % after " + num (below1) + " s");
    }
}

// R8, RP-09: after a reset, a PANIC or another prepare() the engine is a new one: nothing of what it heard, nor of what that did to its controls
static void likeNew()
{
    std::printf ("RP-09 as played, after reset, PANIC and prepare: a new engine's samples\n");
    const Buf x = broadcastLike (48000 * 2, 91), y = broadcastLike (48000 * 2, 92);
    static const char* const ways[] = { "reset", "PANIC", "prepare" };
    for (double fs : { 48000.0, 44100.0 })
        for (int way = 0; way < 3; ++way)
        {
            std::string off;
            for (int model = 0; model < 3; ++model) for (int place = 0; place < 5; ++place) for (int alternatives = 0; alternatives < 2; ++alternatives)
            {
                auto c = ringsControls (model, place);
                c = as (c, true); c.p[kCouple] = 0.8f; c.decay = c.drift = alternatives; c.p[kFeedback] = 0.9f; c.room = { 0.5f, 0.3f, 0.4f };
                Engine used, fresh;
                used.prepare (fs); fresh.prepare (fs);
                Buf l (x.size()), r (x.size()), l2 (x.size()), r2 (x.size());
                for (size_t a = 0; a + 64 <= x.size(); a += 64) { if (a == 48000) c.model = (model + 1) % 3; used.process (&x[a], &x[a], &x[a], &l[a], &r[a], 64, c); }      // (a tail rings too)
                c.model = model;
                if (way == 0) used.reset(); else if (way == 1) used.panic(); else used.prepare (fs);
                for (size_t a = 0; a + 64 <= y.size(); a += 64) { used.process (&y[a], &y[a], &y[a], &l[a], &r[a], 64, c); fresh.process (&y[a], &y[a], &y[a], &l2[a], &r2[a], 64, c); }
                if (l != l2 || r != r2) off += std::string (" ") + kModels[model] + "/" + std::to_string (place) + "/" + std::to_string (alternatives);
            }
            check (off.empty(), std::string (ways[way]) + ", " + num (fs / 1000.0, 1) + " kHz, live input afterwards, 30 configurations:" + (off.empty() ? " 0 differ" : off));
        }
}

// The modal centre as played: STEP OVER. At rest, and while it moves, the place it stands on is the nearer edge of the hole, sample for sample; only the crossing
// itself takes 5 ms (as auditioned it jumped, in half a millisecond: docs/p1/RINGS-R8.md)
static void centre()
{
    std::printf ("STEP OVER: the nearer edge, and the crossing between the two\n");
    const Buf x = broadcastLike (48000 * 6, 51);
    auto render = [&] (int stereo, const std::function<float (size_t)>& position, int model = 0, float drive = 1.0f)
    {
        RingsVoice v;
        auto q = params (model, 48.0f, 0.4f, 0.6f, 0.7f, 0.0f);
        q.stereo = stereo; q.drive = drive;
        Stereo y { Buf (x.size()), Buf (x.size()) };
        for (size_t i = 0; i < x.size(); ++i) { q.position = position (i); v.process (x[i], y.l[i], y.r[i], q); }
        return y;
    };
    auto jumped = [] (float p) { return std::abs (p - 0.5f) >= 0.04f ? p : p < 0.5f ? 0.46f : 0.54f; };      // where the jump stood
    struct Move { const char* name; std::function<float (size_t)> at; };
    const Move moves[] = { { "at rest at 0.50", [] (size_t) { return 0.5f; } }, { "at rest at 0.47", [] (size_t) { return 0.47f; } }, { "at rest at 0.53", [] (size_t) { return 0.53f; } }, { "at rest elsewhere", [] (size_t) { return 0.3f; } },
                           { "through it in 6 s", [] (size_t i) { return 0.3f + 0.4f * (float) i / (48000.0f * 6.0f); } }, { "through it and back, in 0.25 s", [] (size_t i) { const float t = std::fmod ((float) i / 48000.0f, 1.0f); return t < 0.25f ? 0.3f + 1.6f * t : t < 0.5f ? 0.7f : t < 0.75f ? 0.7f - 1.6f * (t - 0.5f) : 0.3f; } },
                           { "a knob that jumps over it", [] (size_t i) { return (i / 24000) % 2 ? 0.7f : 0.3f; } },
                           { "one that jumps over it and then goes in from there", [] (size_t i) { return i < 48000 ? 0.3f : i < 96000 ? 0.7f : 0.53f; } } };
    for (const auto& m : moves)
        for (float drive : { 0.1f, 1.0f })          // below Rings' limiter; and with it at work: it hears the 5 ms too and lets go of it over half a second
        {
            const auto y = render (1, m.at, 0, drive), z = render (0, [&] (size_t i) { return jumped (m.at (i)); }, 0, drive);
            std::vector<bool> crossing (x.size(), false);
            float side = 0;
            int window = 0;
            size_t outside = 0;
            for (size_t i = 0; i < x.size(); ++i)
            {
                const float p = m.at (i), now = p < 0.5f ? -1.0f : 1.0f;
                if (std::abs (p - 0.5f) < 0.04f && side != 0 && now != side) window = 240 + 72;               // 5 ms, and the blocks around it
                side = now;
                crossing[i] = window > 0;
                if (window > 0) --window;
                outside += ! crossing[i] && (y.l[i] != z.l[i] || y.r[i] != z.r[i]);
            }
            double apart = -400, louder = 0;
            for (size_t a = 0; a + 2400 <= x.size(); a += 2400)
            {
                double d = 0, e = 0, f = 0;
                for (size_t i = a; i < a + 2400; ++i) if (! crossing[i]) { d += std::pow ((double) y.l[i] - z.l[i], 2) + std::pow ((double) y.r[i] - z.r[i], 2); e += std::pow ((double) z.l[i], 2) + std::pow ((double) z.r[i], 2); f += std::pow ((double) y.l[i], 2) + std::pow ((double) y.r[i], 2); }
                if (e > 1e-6) { apart = std::max (apart, 10.0 * std::log10 ((d + 1e-30) / e)); louder = std::max (louder, std::abs (10.0 * std::log10 (f / e))); }
            }
            const std::string who = std::string (m.name) + (drive < 0.5f ? "" : ", Rings' limiter at work") + ": ";
            if (drive < 0.5f) check (outside == 0, who + "where the jump stood, sample for sample, outside 5 ms at each crossing (" + std::to_string (outside) + " differ)");
            else check (louder < 0.5, who + "outside 5 ms at each crossing the same within " + num (louder, 2) + " dB in any 50 ms (0.5), the difference " + num (std::max (apart, -200.0), 0) + " dB of the sound at most");
        }
    for (int model : { 1, 2 }) { auto through = [] (size_t i) { return 0.3f + 0.4f * (float) i / (48000.0f * 6.0f); }; const auto a = render (1, through, model), b = render (0, through, model); check (a.l == b.l && a.r == b.r, std::string (kModels[model]) + ": not touched"); }
    { auto through = [] (size_t i) { return 0.3f + 0.4f * (float) i / (48000.0f * 6.0f); }; const auto a = render (2, through), b = render (3, through), c = render (0, through); check (a.l == c.l && a.r == c.r && b.l == c.l && b.r == c.r, "anything else (FILL, stepped over at rest, as they were) is upstream's, sample for sample"); }
}
static void denseCentre()      // RP-19 between its grid's positions; a measurement, not a gate
{
    Buf x (48000 * 5);
    { std::mt19937 g (5); std::uniform_real_distribution<float> u (-0.4f, 0.4f); for (size_t i = 0; i < x.size(); ++i) x[i] = (i % 48000) < 24000 ? u (g) : 0.0f; }
    std::printf ("modal at rest, positions 0.40 to 0.60 by 0.0025, 5 structures, damping 0.6: positions and settings beyond 24 dB, worst balance, largest change of either channel per 0.0025\n");
    struct Job { RingsVoice::Params p; double l = 0, r = 0; };
    for (int option : { 0, 1 })
        for (float brightness : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
        {
            std::vector<Job> jobs;
            for (float structure : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f }) for (int k = 0; k <= 80; ++k) { jobs.push_back ({ params (0, 48.0f, structure, brightness, 0.6f, 0.4f + 0.0025f * (float) k) }); jobs.back().p.stereo = option; }
            std::atomic<size_t> next { 0 };
            std::vector<std::thread> pool;
            for (unsigned t = 0; t < std::max (2u, std::thread::hardware_concurrency()); ++t) pool.emplace_back ([&] { for (size_t k; (k = next++) < jobs.size();) { RingsVoice v; for (float in : x) { float l, r; v.process (in, l, r, jobs[k].p); jobs[k].l += (double) l * l; jobs[k].r += (double) r * r; } } });
            for (auto& t : pool) t.join();
            auto level = [] (double e) { return 10.0 * std::log10 (e + 1e-30); };
            int beyond = 0;
            double worst = 0, step = 0;
            for (size_t k = 0; k < jobs.size(); ++k)
            {
                const double b = std::abs (level (jobs[k].l) - level (jobs[k].r));
                beyond += b > 24.0; worst = std::max (worst, b);
                if (k % 81 != 0) step = std::max ({ step, std::abs (level (jobs[k].l) - level (jobs[k - 1].l)), std::abs (level (jobs[k].r) - level (jobs[k - 1].r)) });
            }
            std::printf ("        option %d, brightness %.2f: %3d of %zu beyond 24 dB, worst %6.1f dB, largest change %5.1f dB\n", option, (double) brightness, beyond, jobs.size(), worst, step);
        }
}
static void centreInMotion()      // R8, RP-19: what moving position through the middle does, as played (stepped over) and as upstream. Levels are a measurement; that crossing it makes no step is checked
{
    std::printf ("RP-19 modal, position moving through the middle: five structures, TONE 0 to 1, two damping, noise; levels over 50 ms windows; steps of Rings' own output with a 220 Hz tone\n");
    struct Job { int stereo, move; float structure, brightness, damping; double step = 0, elsewhere = 0, weak = 0, jump = 0, worst = 0; };
    static const char* const moves[] = { "by hand, 0.3 to 0.7 in 0.25 s", "by hand, in 2 s", "by hand, in 8 s", "DRIFT as movement, knob 0.6 (0.13 to 0.47)", "DRIFT as movement, knob 1 (0.02 to 0.58)", "a cable, 0.35 to 0.65 twice a second" };
    std::vector<Job> jobs;
    for (int stereo : { 0, 1 }) for (int move = 0; move < 6; ++move) for (float structure : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f }) for (float brightness : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f }) for (float damping : { 0.6f, 0.9f }) jobs.push_back ({ stereo, move, structure, brightness, damping });
    const size_t n = 48000 * 12;
    const Buf x = noiseBuf (n, 0.3f, 61), tone = sine (48000.0, 220.0, 12.0, 0.3);
    auto everywhereNow = [] (size_t count, const std::function<void (size_t)>& f) { std::atomic<size_t> next { 0 }; std::vector<std::thread> pool; for (unsigned t = 0; t < std::max (2u, std::thread::hardware_concurrency()); ++t) pool.emplace_back ([&] { for (size_t k; (k = next++) < count;) f (k); }); for (auto& t : pool) t.join(); };
    everywhereNow (jobs.size(), [&] (size_t k)
    {
        auto& j = jobs[k];
        auto render = [&] (const Buf& in, float shift)
        {
            RingsVoice v;
            Stereo y { Buf (n), Buf (n) };
            auto p = params (0, 48.0f, j.structure, j.brightness, j.damping, 0.3f);
            p.stereo = j.stereo;
            for (size_t i = 0; i < n; ++i)
            {
                const double t = (double) i / 48000.0;
                const double seconds = j.move == 0 ? 0.25 : j.move == 1 ? 2.0 : 8.0;
                const float move = (float) std::sin (2.0 * 3.14159265358979 * 0.13 * 1.62 * t + 0.8 * std::sin (2.0 * 3.14159265358979 * 0.083 * 1.62 * t + 1.7));
                p.position = shift + (j.move < 3 ? 0.3f + 0.4f * (float) std::min (1.0, std::max (0.0, (t - 3.0) / seconds)) : j.move == 3 ? 0.3f + 0.168f * move : j.move == 4 ? 0.3f + 0.28f * move : 0.5f + 0.15f * (float) std::sin (2.0 * 3.14159265358979 * 2.0 * t));
                v.process (in[i], y.l[i], y.r[i], p);
            }
            return y;
        };
        const auto y = render (x, 0.0f), steps = render (tone, 0.0f), away = render (tone, j.move < 3 || j.move == 5 ? -0.25f : -0.28f);      // the last: the same movement where there is no middle to cross
        j.step = std::max (steepest (steps.l, 48000, n), steepest (steps.r, 48000, n));
        j.elsewhere = std::max (steepest (away.l, 48000, n), steepest (away.r, 48000, n));
        double lastL = 0, lastR = 0;
        int windows = 0, weak = 0;
        for (size_t a = 96000; a + 2400 <= n; a += 2400)
        {
            auto level = [&] (const Buf& b) { double e = 0; for (size_t i = a; i < a + 2400; ++i) e += (double) b[i] * b[i]; return 10.0 * std::log10 (e / 2400.0 + 1e-30); };
            const double l = level (y.l), r = level (y.r);
            ++windows; weak += std::abs (l - r) > 24.0; j.worst = std::max (j.worst, std::abs (l - r));
            if (windows > 1) j.jump = std::max ({ j.jump, std::abs (l - lastL), std::abs (r - lastR) });
            lastL = l; lastR = r;
        }
        j.weak = 100.0 * weak / windows;
    });
    for (int move = 0; move < 6; ++move)
        for (int stereo : { 0, 1 })
        {
            std::printf ("        %-44s %-12s", moves[move], stereo == 0 ? "as upstream" : "stepped over");
            for (float brightness : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
            {
                double step = 0, jump = 0, weak = 0, worst = 0;
                for (const auto& j : jobs) if (j.move == move && j.stereo == stereo && j.brightness == brightness) { step = std::max (step, j.step - j.elsewhere); jump = std::max (jump, j.jump); weak = std::max (weak, j.weak); worst = std::max (worst, j.worst); }
                std::printf (" | TONE %.2f: one side 24 dB down %4.1f %% of the time at most, worst %5.1f dB, largest change per 50 ms %4.1f dB, step over elsewhere %+.4f", (double) brightness, weak, worst, jump, step);
            }
            std::printf ("\n");
            double step = 0;
            for (const auto& j : jobs) if (j.move == move && j.stereo == stereo) step = std::max (step, j.step - j.elsewhere);
            if (stereo == 1) check (step < 0.03, std::string ("RP-19 ") + moves[move] + ", stepped over: what crossing the middle adds to the steepest sample step of Rings' own output with a tone: " + num (step, 4) + " (0.03)");
        }
}
static void destinations()      // RP-13
{
    std::printf ("RP-13 every destination, per model\n");
    static const char* const names[] = { "PITCH", "SHAPE", "TONE", "STRIKE", "DRIFT", "FEEDBACK" };
    static const int inputs[] = { kResPitchIn, kResShapeIn, kResDampIn, kResExciteIn, kResDriftIn, kResFeedbackIn };
    const Buf x = broadcastLike (48000 * 2, 61), steady = sine (48000.0, 220.0, 2.0, 0.2);
    struct Result { Stereo y; RingsPath::Params told; };
    auto run = [&] (const Buf& in, int model, const std::function<void (Controls&, Graph&)>& set, const std::function<void (size_t, Controls&)>& as = {})
    {
        auto c = ringsControls (model);
        c.p[kCouple] = 0.8f; c.p[kFeedback] = 0.5f; c.p[kDrift] = 0.4f; c.p[kShape] = 0.5f; c.p[kTone] = 0.5f;
        Graph g;
        g.connect (kRadioAudioOut, kResAudioIn);
        c.room = { 0.6f, 0.0f, 0.0f };
        set (c, g);
        apply (migrate ({ .cables = g }), c);
        auto e = std::make_unique<Engine>();
        e->prepare (48000.0);
        Result r { { Buf (in.size()), Buf (in.size()) }, {} };
        for (size_t a = 0; a + 48 <= in.size(); a += 48) { if (as) as (a, c); e->process (&in[a], &in[a], &in[a], &r.y.l[a], &r.y.r[a], 48, c); }
        r.told = e->resonator();
        return r;
    };
    auto same = [] (const Result& a, const Result& b) { return a.y.l == b.y.l && a.y.r == b.y.r; };
    struct Setting { const char* name; int strum, stereo, decay, drift, response; };
    static const Setting settings[] = { { "gates' configuration", 0, 0, 0, 0, 0 }, { "what is played", Controls::kPlayedStrum, Controls::kPlayedStereo, 0, 0, Controls::kPlayedStrikeResponse }, { "what is played, FEEDBACK damping, DRIFT a movement", Controls::kPlayedStrum, Controls::kPlayedStereo, 1, 1, Controls::kPlayedStrikeResponse } };
    for (const auto& s : settings)
        for (int model = 0; model < 3; ++model)
        {
            auto with = [&] (Controls& c) { c.strum = s.strum; c.stereo = s.stereo; c.decay = s.decay; c.drift = s.drift; c.strikeResponse = s.response; };
            const auto none = run (x, model, [&] (Controls& c, Graph&) { with (c); });
            std::string zero, couple, silent, sign, click;
            for (int d = 0; d < 6; ++d)
            {
                auto cable = [&] (float depth, float coupleAt, float source) { return run (x, model, [&] (Controls& c, Graph& g) { with (c); g.connect (d == 3 ? kRoomActivityOut : kRoomLevelOut, inputs[d], depth); c.p[kCouple] = coupleAt; c.room = { source, source, source }; }); };
                if (! same (cable (0.0f, 0.8f, 0.6f), none)) zero += std::string (" ") + names[d];
                if (! same (cable (1.0f, 0.0f, 0.6f), run (x, model, [&] (Controls& c, Graph&) { with (c); c.p[kCouple] = 0.0f; }))) couple += std::string (" ") + names[d];
                for (float depth : { -1.0f, 0.5f, 1.0f }) if (! same (cable (depth, 0.8f, 0.0f), none)) { silent += std::string (" ") + names[d]; break; }
                auto seen = [&] (const Result& r) { return (double) (d == 0 ? r.told.note : d == 1 ? r.told.structure : d == 2 ? r.told.brightness : d == 3 ? r.told.drive : d == 4 ? r.told.position : r.told.damping); };
                if (! (d == 4 && s.drift == 1))      // (movement has no place of its own: its speed is checked with DRIFT)
                {
                    const auto down = cable (-1.0f, 0.8f, 0.6f), half = cable (0.5f, 0.8f, 0.6f), up = cable (1.0f, 0.8f, 0.6f);
                    if (! (seen (down) < seen (none) - 1e-4 && seen (none) < seen (half) - 1e-4 && seen (half) < seen (up) - 1e-4)) sign += std::string (" ") + names[d];
                    if (same (up, none) || same (down, none)) sign += std::string (" ") + names[d] + "(inaudible)";
                }
                // the depth jumps between -1 and +1 every 25 ms, on a steady tone
                auto flips = [&] (bool flip) { return run (steady, model, [&] (Controls& c, Graph& g) { with (c); c.strum = 0; g.connect (kRoomLevelOut, inputs[d], 0.3f); }, [&] (size_t at, Controls& c) { if (flip) { Graph g; g.connect (kRadioAudioOut, kResAudioIn); g.connect (kRoomLevelOut, inputs[d], (at / 1200) % 2 ? 1.0f : -1.0f); apply (migrate ({ .cables = g }), c); } }); };
                const auto still = flips (false), moved = flips (true);
                const float step = std::max (steepest (moved.y.l, 4800, x.size()), steepest (moved.y.r, 4800, x.size())), base = std::max (steepest (still.y.l, 4800, x.size()), steepest (still.y.r, 4800, x.size()));
                if (step > base + 0.03f) click += std::string (" ") + names[d] + " " + num (step, 3);
            }
            const std::string who = std::string (kModels[model]) + ", " + s.name + ": ";
            check (zero.empty(), who + "depth 0 is neutral" + zero);
            check (couple.empty(), who + "COUPLE 0 is neutral" + couple);
            check (silent.empty(), who + "a source that reads zero is neutral at any depth" + silent);
            check (sign.empty(), who + "depths -1, 0, 0.5, 1 act in order" + sign);
            check (click.empty(), who + "depth flipped every 25 ms: no click" + click);
        }
}
static void balance()
{
    std::printf ("RP-19 balance, mono and character, registered fixture (5 s): as auditioned (0), stepped over, as played (1)\n");
    Buf x (48000 * 5);
    { std::mt19937 g (5); std::uniform_real_distribution<float> u (-0.4f, 0.4f); for (size_t i = 0; i < x.size(); ++i) x[i] = (i % 48000) < 24000 ? u (g) : 0.0f; }
    struct Energy { double l = 0, r = 0, m = 0, s = 0; };
    auto measure = [&] (const RingsVoice::Params& p) { RingsVoice v; Energy e; for (float in : x) { float l, r; v.process (in, l, r, p); e.l += (double) l * l; e.r += (double) r * r; e.m += (double) (l + r) * (l + r); e.s += (double) (l - r) * (l - r); } return e; };
    auto all = [&] (const std::vector<RingsVoice::Params>& ps) { std::vector<Energy> out (ps.size()); std::atomic<size_t> next { 0 }; std::vector<std::thread> pool; for (unsigned t = 0; t < std::max (2u, std::thread::hardware_concurrency()); ++t) pool.emplace_back ([&] { for (size_t k; (k = next++) < ps.size();) out[k] = measure (ps[k]); }); for (auto& t : pool) t.join(); return out; };
    auto dbOf = [] (double e) { return 10.0 * std::log10 (e + 1e-30); };
    static const float grid[] = { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
    for (int model = 0; model < 3; ++model)
    {
        std::vector<bool> dropout (625, false);
        double widthBefore = 0;
        for (int option : { 0, 1 })                                                    // it touches the modal model only (2 was FILL, 3 stepped over at rest: docs/p1/RINGS-R6.md, RINGS-R7.md)
        {
            if (model > 0 && option > 0) continue;
            std::vector<RingsVoice::Params> ps;
            for (float a : grid) for (float b : grid) for (float c : grid) for (float d : grid) { ps.push_back (params (model, 48.0f, a, b, c, d)); ps.back().stereo = option; }
            const auto es = all (ps);
            double worst = 0, mono = 0, width = 0;
            int counted = 0, beyond = 0, centre = 0;
            for (size_t k = 0; k < es.size(); ++k)
            {
                const auto& e = es[k];
                const double bal = std::abs (dbOf (e.l) - dbOf (e.r));
                if (bal > 24.0) { ++beyond; if (ps[k].position == 0.5f) ++centre; if (option == 0) dropout[k] = true; if (option == 1 || (option == 0 && ps[k].position != 0.5f)) std::printf ("        (listed for the owner) %s, option %d: structure %.2f brightness %.2f damping %.2f position %.2f: %.1f dB, loudest channel %.1f dBFS\n", kModels[model], option, (double) ps[k].structure, (double) ps[k].brightness, (double) ps[k].damping, (double) ps[k].position, bal, dbOf (std::max (e.l, e.r) / (double) x.size())); }
                worst = std::max (worst, bal);
                mono = std::min (mono, dbOf (e.m) - dbOf (e.l + e.r));
            }
            for (size_t k = 0; k < es.size(); ++k) if (! dropout[k]) { width += dbOf (es[k].s) - dbOf (es[k].m); ++counted; }
            width /= std::max (1, counted);
            if (option == 0) widthBefore = width;
            std::vector<RingsVoice::Params> walk;
            for (float a : grid) for (float b : { 0.25f, 0.75f }) for (int k = -10; k <= 10; ++k) { walk.push_back (params (model, 48.0f, a, b, 0.6f, 0.5f + 0.01f * (float) k)); walk.back().stereo = option; }
            const auto ws = all (walk);
            double step = 0;
            size_t where = 0;
            for (size_t k = 1; k < ws.size(); ++k) if (k % 21 != 0) { const double v = std::max (std::abs (dbOf (ws[k].l) - dbOf (ws[k - 1].l)), std::abs (dbOf (ws[k].r) - dbOf (ws[k - 1].r))); if (v > step) { step = v; where = k; } }
            const std::string who = std::string (kModels[model]) + ", option " + std::to_string (option) + ": ";
            std::printf ("        %sworst balance %.1f dB, %d of 625 settings beyond 24 (%d of them at position 0.5); mono sum %.2f dB at worst; width %.2f dB over %d settings (%+.2f from as auditioned); largest level step %.2f dB (structure %.2f brightness %.2f, to position %.2f)\n",
                         who.c_str(), worst, beyond, centre, mono, width, counted, width - widthBefore, step, (double) walk[where].structure, (double) walk[where].brightness, (double) walk[where].position);
            check (mono > -6.0, who + "mono sum not more than 6 dB below the power sum");
            check (std::abs (width - widthBefore) < 3.0, who + "character within 3 dB of as auditioned");
            // Balance and step decide nothing until the owner has chosen by ear (R4 to R6 review: the criterion stays open); what is outside is printed, not asserted.
            std::printf ("        RP-19 balance (24 dB) %s; step (6 dB) %s: %srecorded (docs/p1/RINGS-R8.md)\n", beyond == 0 ? "met" : "NOT MET", step < 6.0 ? "met" : "NOT MET", who.c_str());
        }
    }
}

/** RP-22: when a control moved at one sample is first heard. At 48 kHz, to the sample; elsewhere, by when 1 % of the change of the next 40 ms has
    been heard, against 48 kHz. The moment (0.64 s) is a control tick and a Rings block boundary at every rate, so only the engine can differ. */
// R7, R8: levels into the output clip (docs/p1/RINGS-R7.md, RINGS-R8.md)
struct Level { double rms = 0, peak = 0, hot = 0; };      // into the clip at LEVEL 0.5: dBFS, dBFS, percent of samples beyond half the ceiling
static std::vector<Level> levels (const std::vector<std::pair<const Buf*, Controls>>& jobs)
{
    std::vector<Level> out (jobs.size());
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < std::max (2u, std::thread::hardware_concurrency()); ++t)
        pool.emplace_back ([&] {
            for (size_t k; (k = next++) < jobs.size();)
            {
                const Buf& x = *jobs[k].first;
                auto e = std::make_unique<Engine>();
                e->prepare (48000.0);
                Controls c = jobs[k].second;
                c.p[kLevel] = 0.1f;                                                   // 28 dB below LEVEL 0.5: the clip is linear, and is read as if it were not there
                Buf l (x.size()), r (x.size());
                for (size_t a = 0; a + 64 <= x.size(); a += 64) e->process (&x[a], &x[a], &x[a], &l[a], &r[a], 64, c);
                double sum = 0, peak = 0;
                int hot = 0;
                const size_t from = x.size() / 2;
                for (size_t i = from; i < x.size(); ++i)
                    for (const double v : { 25.0 * (double) l[i], 25.0 * (double) r[i] }) { sum += v * v; peak = std::max (peak, std::abs (v)); hot += std::abs (v) > 0.5 * (double) Engine::kCeiling; }
                const double n = 2.0 * (double) (x.size() - from);
                out[k] = { db (std::sqrt (sum / n)), db (peak), 100.0 * hot / n };
            }
        });
    for (auto& t : pool) t.join();
    return out;
}
static Buf atLevel (Buf x, double dbfs) { const double k = std::pow (10.0, dbfs / 20.0) / rmsOf (x); for (auto& v : x) v = std::min (1.0f, std::max (-1.0f, (float) (k * (double) v))); return x; }
static Buf chord (size_t n)      // six triangle waves that swell and fade: sustained, tonal
{
    static const double hz[6] = { 110.0, 164.8, 220.0, 277.2, 329.6, 440.0 };
    Buf x (n);
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / 48000.0;
        double v = 0;
        for (int k = 0; k < 6; ++k) { const double ph = hz[k] * t; v += (2.0 * std::abs (2.0 * (ph - std::floor (ph + 0.5))) - 1.0) * (0.5 + 0.5 * std::sin (2.0 * 3.14159265 * t * (0.1 + 0.07 * k) + k)); }
        x[i] = (float) v;
    }
    return x;
}
// R8: DISSOLVE's levels in what the instrument plays (docs/p1/RINGS-R8.md, section 1: L1 to L4, registered before the change). staging 0: R6's
static Buf hitsLike (size_t n)      // four hits a second over a quiet hiss
{
    Buf x = noiseBuf (n, 0.02f, 77);
    std::mt19937 g (78);
    std::uniform_real_distribution<float> u (-0.9f, 0.9f);
    for (size_t i = 0; i < n; ++i) { const double t = std::fmod ((double) i / 48000.0, 0.25); if (t < 0.03) x[i] += (float) std::exp (-t / 0.008) * u (g); }
    return x;
}
static Graph cables (int kind)      // 0: the default patch; 1: every radio control plugged in; 2: hits into FEEDBACK, TONE closing
{
    Graph g = legacyDefault();
    if (kind == 0) return g;
    g = Graph();
    g.connect (kRadioAudioOut, kResAudioIn);
    g.connect (kRadioActivityOut, kResExciteIn);
    g.connect (kRadioLevelOut, kResDampIn, kind == 2 ? -1.0f : 1.0f);
    g.connect (kind == 2 ? kRadioActivityOut : kRadioLevelOut, kResFeedbackIn);
    if (kind == 1) { g.connect (kRadioLevelOut, kResShapeIn); g.connect (kRadioActivityOut, kResPitchIn); g.connect (kRadioActivityOut, kResDriftIn); }
    return g;
}
static void dissolveLevels()
{
    std::printf ("R8 DISSOLVE's levels, as played\n");
    static const char* const places[] = { "off", "instead", "before", "after", "half and half" };
    const size_t n = 48000 * 10;
    const std::vector<Buf> programme { atLevel (broadcastLike (n, 21), -20.0), atLevel (broadcastLike (n, 22), -14.0), atLevel (chord (n), -14.0), atLevel (chord (n), -10.0) };
    auto playedWith = [] (int model, int place, int staging, float feedback) { auto c = as (ringsControls (model, place), true); c.staging = staging; c.p[kFeedback] = feedback; return c; };
    auto render = [] (const Buf& x, Controls c) { auto e = std::make_unique<Engine>(); e->prepare (48000.0); Stereo y { Buf (x.size()), Buf (x.size()) }; for (size_t a = 0; a + 64 <= x.size(); a += 64) e->process (&x[a], &x[a], &x[a], &y.l[a], &y.r[a], 64, c); return y; };
    {   // L1
        std::string differ;
        for (int place : { 0, 1, 2 }) for (int model = 0; model < 3; ++model) for (float feedback : { 0.55f, 1.0f })
        { auto c = playedWith (model, place, 0, feedback); c.p[kCouple] = paramDefaults[kCouple]; const auto a = render (programme[3], c); c.staging = 1; const auto b = render (programme[3], c); if (a.l != b.l || a.r != b.r) differ += std::string (" ") + kModels[model] + "/" + places[place]; }
        check (differ.empty(), "L1 off, alone and before: R6's samples" + differ);
        static const float r6[5] = { 1.0f, 1.39f, 1.16f, 1.43f, 1.58f };
        check (std::equal (r6, r6 + 5, Engine::kTrim), "L1 and R6's wet levels, every place (the comparison above is within this build; with R6's own sources: docs/p1/RINGS-R8.md)");
        std::vector<std::pair<const Buf*, Controls>> jobs;
        std::vector<int> placeOf;
        for (const auto& x : programme) for (int model = 0; model < 3; ++model) for (float feedback : { 0.3f, 0.55f, 0.8f, 1.0f }) for (int place : { 3, 4 }) for (int staging : { 0, 1 }) { auto c = playedWith (model, place, staging, feedback); c.p[kCouple] = paramDefaults[kCouple]; jobs.push_back ({ &x, c }); placeOf.push_back (place); }
        const auto got = levels (jobs);
        for (int place : { 3, 4 }) for (float feedback : { 0.3f, 0.55f, 0.8f, 1.0f })
        {
            double lo = 400, hi = -400;
            for (size_t k = 1; k < got.size(); k += 2) if (placeOf[k] == place && jobs[k].second.p[kFeedback] == feedback) { lo = std::min (lo, got[k].rms - got[k - 1].rms); hi = std::max (hi, got[k].rms - got[k - 1].rms); }
            check (hi <= 0.5 && lo >= (feedback > 0.9f ? -2.0 : -0.5), std::string ("L1 stations, ") + places[place] + ", FEEDBACK " + num (feedback) + ": " + num (lo) + " to " + num (hi) + " dB from R6's levels (" + (feedback > 0.9f ? "-2.0" : "-0.5") + " to +0.5)");
        }
    }
    {   // L2
        struct Job { int model, place, staging; float feedback; double at[3] = {}; };
        std::vector<Job> jobs;
        for (int model = 0; model < 3; ++model) for (int place : { 3, 4 }) for (float feedback : { 0.55f, 0.8f, 1.0f }) for (int staging : { 0, 1 }) jobs.push_back ({ model, place, staging, feedback });
        Buf x (48000 * 13 / 64 * 64, 0.0f);
        std::copy (programme[1].begin(), programme[1].begin() + 48000 * 6, x.begin());
        std::atomic<size_t> next { 0 };
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < std::max (2u, std::thread::hardware_concurrency()); ++t) pool.emplace_back ([&] { for (size_t k; (k = next++) < jobs.size();) { auto& j = jobs[k]; auto c = playedWith (j.model, j.place, j.staging, j.feedback); c.p[kLevel] = 0.1f; const auto y = render (x, c); for (int q = 0; q < 3; ++q) { const size_t from = (size_t) (48000 * (6 + (q == 0 ? 1 : q == 1 ? 3 : 6))); j.at[q] = levelDb (y, from, from + 24000) + 28.0; } } });
        for (auto& t : pool) t.join();
        for (int place : { 3, 4 })
            for (bool drone : { false, true })      // the sympathetic strings at the stop go on by themselves, louder and louder with R6's levels: there this and L4 ask for opposite things
            {
                double worst = 0;
                for (size_t k = 1; k < jobs.size(); k += 2) if (jobs[k].place == place && (jobs[k].model == RingsVoice::kSympathetic && jobs[k].feedback > 0.9f) == drone) for (int q = 0; q < 3; ++q) if (jobs[k - 1].at[q] > -80.0) worst = std::max (worst, std::abs (jobs[k].at[q] - jobs[k - 1].at[q]));
                const std::string line = std::string ("L2 ") + places[place] + (drone ? ", sympathetic at FEEDBACK 1.0" : "") + ": 1, 3 and 6 s after a station stops, FEEDBACK 0.55, 0.8, 1.0: within " + num (worst) + " dB of R6's levels (1.5)";
                if (drone && worst > 1.5) std::printf ("        (NOT MET, listed for the owner) %s\n", line.c_str());
                else check (worst <= 1.5, line);
            }
    }
    {   // L3: what the clip takes off at LEVEL 0.5
        std::vector<Buf> sources { atLevel (broadcastLike (n, 22), -14.0), atLevel (broadcastLike (n, 23), -10.0), atLevel (chord (n), -14.0), atLevel (chord (n), -10.0), hitsLike (n), noiseBuf (n, 0.4f, 21), sine (48000.0, 220.0, 10.0, 0.28), Buf (n, 0.0f), Buf (n, 0.0f) };      // the last two: tuner static, STATIC 0.5 and 1
        struct Job { int model, place, source, kind, staging; float feedback, couple; double off = 0, hot = 0; };
        std::vector<Job> jobs;
        for (int staging : { 0, 1 }) for (int model = 0; model < 3; ++model) for (int place : { 1, 2, 3, 4 }) for (int source = 0; source < 9; ++source) for (int kind : { 0, 1 }) for (float feedback : { 0.55f, 0.8f, 1.0f }) for (float couple : { 0.4f, 1.0f }) jobs.push_back ({ model, place, source, kind, staging, feedback, couple });
        std::atomic<size_t> next { 0 };
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < std::max (2u, std::thread::hardware_concurrency()); ++t) pool.emplace_back ([&] { for (size_t k; (k = next++) < jobs.size();)
        {
            auto& j = jobs[k];
            auto c = playedWith (j.model, j.place, j.staging, j.feedback);
            c.p[kLevel] = 0.1f; c.p[kCouple] = j.couple; c.p[kStatic] = j.source == 7 ? 0.5f : 1.0f; c.gap = j.source >= 7 ? 1.0f : 0.0f; apply (migrate ({ .cables = cables (j.kind) }), c); c.room = { 0.5f, 0.0f, 0.5f };
            auto e = std::make_unique<Engine>();
            e->prepare (48000.0);
            const Buf& x = sources[(size_t) j.source];
            Buf l (n), r (n);
            for (size_t a = 0; a + 64 <= n; a += 64) { if (j.source >= 7 && a % 96000 == 0) ++c.request; e->process (&x[a], &x[a], &x[a], &l[a], &r[a], 64, c); }
            double before = 0, after = 0;
            int hot = 0;
            for (size_t i = n / 4; i < n; ++i) for (const double v : { 25.0 * (double) l[i], 25.0 * (double) r[i] }) { const double w = (double) Engine::kCeiling * std::tanh (v / (double) Engine::kCeiling); before += v * v; after += w * w; hot += std::abs (v) > 0.5 * (double) Engine::kCeiling; }
            j.off = 10.0 * std::log10 ((before + 1e-30) / (after + 1e-30)); j.hot = 100.0 * hot / (2.0 * (double) (n - n / 4));
        } });
        for (auto& t : pool) t.join();
        for (int staging : { 0, 1 }) for (int place : { 1, 2, 3, 4 }) for (float couple : { 0.4f, 1.0f })
        {
            double off = 0, hot = 0;
            for (const auto& j : jobs) if (j.staging == staging && j.place == place && j.couple == couple) { off = std::max (off, j.off); hot = std::max (hot, j.hot); }
            const std::string line = std::string ("L3 ") + places[place] + ", COUPLE " + num (couple, 1) + ": the clip takes at most " + num (off) + " dB off at LEVEL 0.5 (1.0), " + num (hot, 0) + " % of samples beyond half the ceiling at most";
            if (staging == 1 && place > 1) check (off <= 1.0, line);
            else std::printf ("        (listed, %s) %s\n", staging == 0 ? "R6's levels" : "R6's level, on purpose", line.c_str());
        }
    }
    {   // L4: 120 s of input, 120 s of silence
        struct Job { int model, place, staging, input; float tone, pitch, feedback; double w[12] = {}; };
        std::vector<Job> jobs;
        for (int staging : { 0, 1 }) for (int model = 0; model < 3; ++model) for (int place = 1; place < 5; ++place) for (int input : { 0, 1 }) for (float tone : { 0.1f, 0.6f, 1.0f }) for (float pitch : { 0.33f, 1.0f }) for (float feedback : { 0.8f, 1.0f }) if (staging == 1 || place > 2) jobs.push_back ({ model, place, staging, input, tone, pitch, feedback });
        const size_t w20 = 48000 * 20;
        const Buf inputs[2] = { noiseBuf (w20, 0.4f, 21), sine (48000.0, 220.0, 20.0, 0.28) }, silence (w20, 0.0f);
        std::atomic<size_t> next { 0 };
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < std::max (2u, std::thread::hardware_concurrency()); ++t) pool.emplace_back ([&] { for (size_t k; (k = next++) < jobs.size();)
        {
            auto& j = jobs[k];
            auto c = playedWith (j.model, j.place, j.staging, j.feedback);
            c.p[kTone] = j.tone; c.p[kPitch] = j.pitch; c.p[kLevel] = 0.1f;
            auto e = std::make_unique<Engine>();
            e->prepare (48000.0);
            Buf l (w20), r (w20);
            for (int w = 0; w < 12; ++w)
            {
                const Buf& x = w < 6 ? inputs[j.input] : silence;
                for (size_t a = 0; a + 64 <= w20; a += 64) e->process (&x[a], &x[a], &x[a], &l[a], &r[a], 64, c);
                j.w[w] = levelDb ({ l, r }, 0, w20 / 64 * 64) + 28.0;
            }
        } });
        for (auto& t : pool) t.join();
        for (int staging : { 0, 1 }) for (float feedback : { 0.8f, 1.0f })
            for (int place = 1; place < 5; ++place)
            {
                double grows = -400, loudest = -400, left = -400;
                for (const auto& j : jobs) if (j.staging == staging && j.place == place && j.feedback == feedback) { for (int w = 7; w < 12; ++w) { grows = std::max (grows, j.w[w] - j.w[w - 1]); loudest = std::max (loudest, j.w[w]); } left = std::max (left, j.w[11]); }
                if (loudest < -300.0) continue;
                const std::string line = std::string ("L4 ") + places[place] + ", FEEDBACK " + num (feedback, 1) + ": in silence the largest change from one 20 s to the next " + num (grows) + " dB, loudest " + num (loudest, 1) + " dBFS RMS, " + num (left, 1) + " after 120 s";
                if (staging == 0) std::printf ("        (listed, R6's levels) %s\n", line.c_str());
                else check (feedback < 0.9f ? grows <= 0.05 : loudest <= -8.0, line + (feedback < 0.9f ? " (no growth)" : " (goes on by itself, on purpose: at most -8 dBFS)"));
            }
    }
}

template <typename F> static void everywhere (size_t n, F f) { std::atomic<size_t> next { 0 }; std::vector<std::thread> pool; for (unsigned t = 0; t < std::max (2u, std::thread::hardware_concurrency()); ++t) pool.emplace_back ([&] { for (size_t k; (k = next++) < n;) f (k); }); for (auto& t : pool) t.join(); }
static Controls asPlayed (int model, int place) { return as (ringsControls (model, place), true); }
// R8, RP-09: silence in, and below -90 dBFS once what rang has decayed, as played. At the stop FEEDBACK holds on purpose: there, a host's reset and PANIC end it, exactly
static void quiet()
{
    std::printf ("RP-09 as played: 2 s of noise, then silence\n");
    struct Job { int model, place, decay; float feedback, tone; double until = -1, after = -400, reset = 0; };
    std::vector<Job> jobs;
    for (int model = 0; model < 3; ++model) for (int place = 0; place < 5; ++place) for (int decay = 0; decay < 2; ++decay) for (float tone : { 0.1f, 0.6f, 1.0f }) for (float feedback : { 0.1f, 0.4f, 0.55f, 0.8f, 0.9f, 1.0f })
        if (decay == 0 || model == RingsVoice::kSympathetic) jobs.push_back ({ model, place, decay, feedback, tone });
    everywhere (jobs.size(), [&] (size_t k)
    {
        auto& j = jobs[k];
        auto c = asPlayed (j.model, j.place);
        c.p[kFeedback] = j.feedback; c.p[kTone] = j.tone; c.decay = j.decay; c.p[kCouple] = paramDefaults[kCouple];
        auto e = std::make_unique<Engine>();
        e->prepare (48000.0);
        Buf x = noiseBuf (48000, 0.3f, 71), zero (48000, 0.0f), l (48000), r (48000);
        for (int second = 0; second < 2 + 600; ++second)
        {
            const Buf& in = second < 2 ? x : zero;
            for (size_t a = 0; a < 48000; a += 480) e->process (&in[a], &in[a], &in[a], &l[a], &r[a], 480, c);
            float peak = 0;
            for (size_t i = 0; i < 48000; ++i) peak = std::max ({ peak, std::abs (l[i]), std::abs (r[i]) });
            if (second < 2) continue;
            if (db (peak) >= -90.0) j.until = second - 1;
            else if (second - 1 > j.until + 20.0) break;                       // and it has stayed below for 20 s
            if (second == 60 && j.feedback > 0.95f) break;
        }
        if (j.feedback > 0.95f)                                                // hold: a host's reset, then (sounding again) PANIC
            for (int way = 0; way < 2; ++way)
            {
                for (size_t a = 0; a < 48000; a += 480) e->process (&x[a], &x[a], &x[a], &l[a], &r[a], 480, c);
                if (way == 0) e->reset(); else e->panic();
                for (int second = 0; second < 3; ++second) { for (size_t a = 0; a < 48000; a += 480) e->process (&zero[a], &zero[a], &zero[a], &l[a], &r[a], 480, c); for (size_t i = 0; i < 48000; ++i) j.reset = std::max ({ j.reset, (double) std::abs (l[i]), (double) std::abs (r[i]) }); }
            }
    });
    static const char* const places[] = { "off", "instead", "before", "after", "half and half" };
    double held = 0;
    for (int place = 0; place < 5; ++place)
    {
        double longest = 0, at[5] = {};
        const Job* who = nullptr;
        bool all = true;
        for (const auto& j : jobs)
        {
            if (j.place != place) continue;
            if (j.feedback > 0.95f) { held = std::max (held, j.reset); continue; }
            all = all && j.until < 570.0;
            if (j.until > longest) { longest = j.until; who = &j; }
            for (int q = 0; q < 5; ++q) if (j.feedback == (q == 0 ? 0.1f : q == 1 ? 0.4f : q == 2 ? 0.55f : q == 3 ? 0.8f : 0.9f)) at[q] = std::max (at[q], j.until);
        }
        check (all, std::string ("RP-09 ") + places[place] + ": below -90 dBFS and staying there, every FEEDBACK up to 0.9, TONE 0.1, 0.6, 1.0, three models, both FEEDBACK modes; at most after " + num (at[0], 0) + " / " + num (at[1], 0) + " / " + num (at[2], 0) + " / " + num (at[3], 0) + " / " + num (at[4], 0) + " s at FEEDBACK 0.1 / 0.4 / 0.55 / 0.8 / 0.9 (longest: " + (who != nullptr ? std::string (kModels[who->model]) + ", TONE " + num (who->tone, 1) + (who->decay ? ", damped" : "") : std::string ("none")) + ")");
    }
    check (held == 0.0, "RP-09 at the stop, where it holds: after a host's reset, and after PANIC, exact silence in all of them (" + num (held, 9) + ")");
}
// R8, RP-10: ten minutes per model and rate, hostile input, every control jumping between its ends, every choice
static void hostile()
{
    std::printf ("RP-10 ten minutes per model and rate, as played and every choice, hostile input, every control at its ends\n");
    struct Job { int model; double fs; double peak = 0, bad = 0; int faults = 0; double loud = 0, quiet = 0; };
    std::vector<Job> jobs;
    for (int model = 0; model < 3; ++model) for (double fs : kRates) jobs.push_back ({ model, fs });
    everywhere (jobs.size(), [&] (size_t k)
    {
        auto& j = jobs[k];
        auto e = std::make_unique<Engine>();
        e->prepare (j.fs);
        std::mt19937 g (1000 + (unsigned) k);
        std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        const size_t block = (size_t) (j.fs * 0.25) / 64 * 64;
        Buf x (block), y (block), l (block), r (block);
        auto now = [] { timespec t; clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t); return (double) t.tv_sec + 1e-9 * (double) t.tv_nsec; };
        for (int b = 0; b < 4 * 600; ++b)
        {
            auto c = asPlayed (j.model, (b / 7) % 5);
            for (auto& v : c.p) v = (float) (g() & 1);
            c.p[kLevel] = 1.0f; c.p[kMix] = 1.0f; c.decay = (b / 11) & 1; c.drift = (b / 13) & 1; c.staging = 1;
            apply (migrate ({ .cables = cables (b % 3) }), c); c.room = { (float) (g() & 1), (float) (g() & 1), (float) (g() & 1) }; c.gap = b % 5 == 0 ? 1.0f : 0.0f; c.request = b / 5; c.detune = b % 17 == 0 ? 1.0f : 0.0f;
            const int kind = b % 8;
            for (size_t i = 0; i < block; ++i)
            {
                const float n = u (g);
                x[i] = kind == 0 ? n : kind == 1 ? 4.0f * n : kind == 2 ? (i % 3000 < 1500 ? 4.0f : -4.0f) : kind == 3 ? (i % 997 == 0 ? std::numeric_limits<float>::quiet_NaN() : n) : kind == 4 ? (i % 1009 == 0 ? std::numeric_limits<float>::infinity() : -0.5f) : kind == 5 ? 1.0e-39f * n : kind == 6 ? 0.0f : 1.0e30f * n;
                y[i] = -x[i];
            }
            for (size_t a = 0; a < block; a += 64) e->process (&x[a], &y[a], &x[a], &l[a], &r[a], 64, c);
            for (size_t i = 0; i < block; ++i) { j.bad += ! std::isfinite (l[i]) || ! std::isfinite (r[i]); j.peak = std::max ({ j.peak, (double) std::abs (l[i]), (double) std::abs (r[i]) }); }
        }
        j.faults = e->faults.load();
        // no denormal slowdown: half a minute of noise, then of the last of a short decay (flush-to-zero is not set here; the shells set it)
        auto c = asPlayed (j.model, 4);
        c.p[kFeedback] = 0.1f;
        auto f = std::make_unique<Engine>();
        f->prepare (j.fs);
        for (auto& v : x) v = 0.3f * u (g);
        const double t0 = now();
        for (int b = 0; b < 120; ++b) for (size_t a = 0; a < block; a += 64) f->process (&x[a], &x[a], &x[a], &l[a], &r[a], 64, c);
        const double t1 = now();
        std::fill (x.begin(), x.end(), 0.0f);
        for (int b = 0; b < 4 * 20; ++b) for (size_t a = 0; a < block; a += 64) f->process (&x[a], &x[a], &x[a], &l[a], &r[a], 64, c);
        const double t2 = now();
        for (int b = 0; b < 120; ++b) for (size_t a = 0; a < block; a += 64) f->process (&x[a], &x[a], &x[a], &l[a], &r[a], 64, c);
        j.loud = t1 - t0; j.quiet = now() - t2;
    });
    for (const auto& j : jobs) check (j.bad == 0 && j.faults == 0 && j.peak <= (double) Engine::kCeiling && j.quiet < 1.5 * j.loud, std::string ("RP-10 ") + kModels[j.model] + ", " + num (j.fs / 1000.0, 1) + " kHz: 600 s, peak " + num (j.peak, 4) + ", " + num (j.bad, 0) + " not finite, " + std::to_string (j.faults) + " faults; the end of a decay costs " + num (j.quiet / j.loud) + " of noise (1.5)");
}

static void controlTiming()
{
    std::printf ("RP-22 control timing\n");
    struct Move { const char* name; std::function<void (Controls&)> to; bool mix; };
    const Move moves[] = { { "MIX", [] (Controls& c) { c.p[kMix] = 0.2f; }, true }, { "LEVEL", [] (Controls& c) { c.p[kLevel] = 0.8f; }, true }, { "DRY", [] (Controls& c) { c.mode = Mode::Dry; }, true }, { "REFERENCE", [] (Controls& c) { c.mode = Mode::Reference; }, true },
                           { "PITCH", [] (Controls& c) { c.p[kPitch] = 0.7f; }, false }, { "SHAPE", [] (Controls& c) { c.p[kShape] = 0.9f; }, false }, { "TONE", [] (Controls& c) { c.p[kTone] = 0.95f; }, false },
                           { "FEEDBACK", [] (Controls& c) { c.p[kFeedback] = 0.1f; }, false }, { "DRIFT", [] (Controls& c) { c.p[kDrift] = 0.8f; }, false } };
    for (const auto& m : moves)
    {
        double at48 = 0;
        for (size_t pass = 0; pass < 5; ++pass)
        {
            const double fs = kRates[pass == 0 ? 1 : pass == 1 ? 0 : pass];
            const auto x = Partials (60, 100.0, 9000.0, 0.1, 23).render (fs, 0.8, [] (double) { return 1.0; });
            const size_t t = (size_t) std::lround (0.64 * fs);
            Engine a, b;
            a.prepare (fs); b.prepare (fs);
            auto plain = [&] (size_t, Controls& c, Engine&) { c = ringsControls(); c.p[kMix] = 0.7f; return (size_t) 1 << 40; };
            auto moved = [&] (size_t at, Controls& c, Engine&) { c = ringsControls(); c.p[kMix] = 0.7f; if (at < t) return t; m.to (c); return (size_t) 1 << 40; };
            const auto y = runEngine (a, x, x, 64, plain), z = runEngine (b, x, x, 64, moved);
            const size_t due = t + (size_t) a.latency(), end = due + (size_t) (0.04 * fs);
            size_t first = 0;
            while (first < end && y.l[first] == z.l[first] && y.r[first] == z.r[first]) ++first;
            double all = 0, run = 0;
            for (size_t i = t; i < end; ++i) all += std::pow ((double) z.l[i] - y.l[i], 2);
            size_t i = t;
            for (; i < end && run < 0.01 * all; ++i) run += std::pow ((double) z.l[i] - y.l[i], 2);
            const double heard = ((double) i - (double) due) / fs;
            if (pass == 0) at48 = heard;
            const std::string who = std::string (m.name) + ", " + num (fs / 1000.0, 1) + " kHz: ";
            if (m.mix) check (first >= due && first <= due + 16, who + "first heard " + std::to_string ((long long) first - (long long) due) + " samples after the latency (one control tick is 16)");
            else if (pass == 0) check (first + 23 >= due && first <= due + 16 + 24, who + "first heard " + std::to_string ((long long) first - (long long) due) + " samples after the latency (one block of Rings is 24)");
            if (! m.mix && pass > 0) check (std::abs (heard - at48) < 16.0 / 44100.0, who + num (1000.0 * (heard - at48), 3) + " ms from 48 kHz");
        }
    }
}

static void cost()      // not a gate (RP-16 is, on the device): where the time goes
{
    std::printf ("cost of the Rings path alone, ns per device sample (modal / sympathetic / string), synthetic\n");
    for (double fs : kRates)
    {
        std::printf ("        %5.1f kHz:", fs / 1000.0);
        for (int model = 0; model < 3; ++model)
        {
            Path path;
            path.prepare (fs);
            const auto x = noiseBuf ((size_t) (fs * 2), 0.3f, 4);
            timespec a, b;
            clock_gettime (CLOCK_MONOTONIC, &a);
            const auto y = through (path, x, params (model, 48, 0.6f, 0.7f, 0.7f, 0.3f));
            clock_gettime (CLOCK_MONOTONIC, &b);
            std::printf (" %6.1f", ((double) (b.tv_sec - a.tv_sec) * 1e9 + (double) (b.tv_nsec - a.tv_nsec)) / (double) x.size() + (y.l[0] > 9.0f ? 1.0 : 0.0));
        }
        std::printf ("\n");
    }
}

/** RP-03 as first registered: "images and aliases below -80 dB", with no band. The whole transition band, for the record. */
static void originalCriterion()
{
    std::printf ("rate kHz | sine in, Hz | strongest other line, dB | at Hz | where\n");
    for (double fs : { 44100.0, 88200.0, 96000.0, 192000.0 })
        for (double hz = 19000.0; hz <= 28000.0 && hz < 0.4995 * fs; hz += 250.0)
        {
            Path path;
            path.prepare (fs);
            noisy (path);
            Products one;
            one.add (through (path, sine (fs, hz, 8192.0 / fs, 0.5), params (0, 48, 0.3f, 0.5f, 0.5f, 0.3f)).l, fs, hz);
            const bool up = one.high > one.low;
            std::printf ("%8.1f | %11.0f | %24.1f | %5.0f | %s%s\n", fs / 1000.0, hz, std::max (one.low, one.high), up ? one.highHz : one.lowHz, up ? "above 20 kHz" : "at or below 20 kHz", std::max (one.low, one.high) < -80.0 ? "" : "  NOT MET");
        }
    for (double hz = 19000.0; hz < 24000.0; hz += 250.0)
    {
        Products one;
        one.add (convert (sine (48000.0, hz, 8192.0 / 44100.0, 0.5), 48000, 44100), 44100.0, hz);
        const bool up = one.high > one.low;
        std::printf ("%s | %11.0f | %24.1f | %5.0f | %s%s\n", "out 44.1", hz, std::max (one.low, one.high), up ? one.highHz : one.lowHz, up ? "above 20 kHz" : "at or below 20 kHz", std::max (one.low, one.high) < -80.0 ? "" : "  NOT MET");
    }
}

/** RP-21, the investigation asked for by the R4 to R6 review (docs/p1/RP-21-INVESTIGATION.md): what the output clip makes, below 19.5 kHz, of the
    converters' alias (44.1 kHz) and images (88.2, 96, 192 kHz), over all 180 settings, against the same sound without them; and, for scale, what the clip's own
    aliasing is (against the same clip 8 times oversampled). dB relative to the sound below 19.5 kHz. */
static Buf clippedOversampled (const Buf& x, float gain)      // brick-wall up 8, clip, brick-wall down 8; length a power of two
{
    const size_t n = x.size(), big = 8 * n;
    auto a = spectrum (x, 0, n, false, n);
    std::vector<Cx> b (big);
    for (size_t i = 0; i < n / 2; ++i) { b[i] = a[i]; if (i > 0) b[big - i] = a[n - i]; }
    fft (b, true);
    for (auto& z : b) z = Engine::kCeiling * std::tanh (gain * z.real() / (double) n / Engine::kCeiling);
    fft (b);
    std::vector<Cx> c (n);
    for (size_t i = 0; i < n / 2; ++i) { c[i] = b[i]; if (i > 0) c[n - i] = b[big - i]; }
    fft (c, true);
    Buf y (n);
    for (size_t i = 0; i < n; ++i) y[i] = (float) (c[i].real() / (double) big);
    return y;
}
static void rp21 (double stop, double hardest)
{
    const size_t n = 1 << 16;
    std::vector<RingsVoice::Params> ps;
    for (int model = 0; model < 3; ++model)
        for (float note : { 48.0f, 84.0f })
            for (float a : { 0.05f, 0.25f, 0.5f, 0.75f, 0.95f }) for (float b : { 0.3f, 0.6f, 1.0f }) for (float c : { 0.3f, 0.6f, 0.95f }) for (float d : { 0.1f, 0.3f, 0.6f, 0.9f })
                ps.push_back (params (model, note, a, b, c, d));
    const Buf white = noiseBuf (n, 0.4f, 21);
    Buf hiss (n);
    { StaticSource st; st.prepare (48000.0); for (auto& v : hiss) v = st.next(); }
    const double levels[] = { -25.0, stop, hardest, -3.0 };       // RMS into the clip, dBFS: LEVEL at its default, the most with LEVEL at its stop and DISSOLVE nowhere, the most the engine reaches, and the reviewed case
    static const int rates[] = { 44100, 88200, 96000, 192000 };
    struct Result { double product[4][4], own[4][4]; double level; };
    for (int source = 0; source < 2; ++source)
    {
        std::vector<Result> out (ps.size());
        std::atomic<size_t> next { 0 };
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < std::max (2u, std::thread::hardware_concurrency()); ++t) pool.emplace_back ([&] { for (size_t k; (k = next++) < ps.size();)
        {
            RingsVoice v;
            Buf left (n), right (n);
            for (size_t i = 0; i < n; ++i) v.process ((source == 0 ? white : hiss)[i], left[i], right[i], ps[k]);
            auto& r = out[k];
            r.level = 10.0 * std::log10 (std::max (bandPower (left, 48000.0, 20.0, 20000.0), bandPower (right, 48000.0, 20.0, 20000.0)) + 1e-30);
            for (auto& a : r.product) for (auto& q : a) q = -300.0;
            for (auto& a : r.own) for (auto& q : a) q = -300.0;
            for (const Buf* y : { &left, &right })          // both outputs, the whole second (the ends trimmed by bandPower); the worse counts
            {
                const double low = bandPower (*y, 48000.0, 20.0, 20000.0);
                if (10.0 * std::log10 (low + 1e-30) < -70.0) continue;
                for (int at = 0; at < 4; ++at)
                {
                    const int to = rates[at];
                    const Buf real = convert (*y, 48000, to), clean = at == 0 ? convert (onlyBand (*y, 48000.0, 0.0, 22050.0), 48000, to) : onlyBand (real, to, 0.0, 24000.0);
                    const size_t len = at == 0 ? 1 << 15 : 1 << 16;
                    const Buf piece (clean.end() - (long) (len + 4096), clean.end() - 4096);
                    for (int l = 0; l < 4; ++l)
                    {
                        const float gain = (float) (std::pow (10.0, levels[l] / 20.0) / std::sqrt (low));
                        const Buf hot = clipped (real, gain), ref = clipped (clean, gain);
                        Buf d1 (hot.size());
                        for (size_t i = 0; i < d1.size(); ++i) d1[i] = hot[i] - ref[i];
                        r.product[at][l] = std::max (r.product[at][l], 10.0 * std::log10 (bandPower (d1, to, 20.0, 19500.0) / bandPower (ref, to, 20.0, 19500.0) + 1e-30));
                        if (k % 6 != 0 || at == 1 || at == 3) continue;
                        const Buf plain = clipped (piece, gain), ideal = clippedOversampled (piece, gain);
                        Buf d2 (len);
                        for (size_t i = 0; i < len; ++i) d2[i] = plain[i] - ideal[i];
                        r.own[at][l] = std::max (r.own[at][l], 10.0 * std::log10 (bandPower (d2, to, 20.0, 19500.0) / bandPower (plain, to, 20.0, 19500.0) + 1e-30));
                    }
                }
            }
        } });
        for (auto& t : pool) t.join();
        for (int model = 0; model < 3; ++model)
            for (int at = 0; at < 4; ++at)
            {
                double worst[4] = { -300, -300, -300, -300 }, own[4] = { -300, -300, -300, -300 }, ownMean = 0;
                size_t who = 0;
                int above = 0, counted = 0, ownCount = 0;
                for (size_t k = 0; k < ps.size(); ++k)
                {
                    if (ps[k].model != model || out[k].level < -70.0) continue;
                    ++counted;
                    above += out[k].product[at][1] > -80.0;
                    for (int l = 0; l < 4; ++l) { if (out[k].product[at][l] > worst[l]) { worst[l] = out[k].product[at][l]; if (l == 2) who = k; } own[l] = std::max (own[l], out[k].own[at][l]); }
                    if (out[k].own[at][2] > -299.0) { ownMean += out[k].own[at][2]; ++ownCount; }
                }
                std::printf ("%-12s %-6s %5.1f kHz: conversion products at %.1f/%.1f/%.1f/%.1f dBFS RMS: %6.1f %6.1f %6.1f %6.1f dB (%d of %d settings above -80 at the second); the clip's own aliasing, worst: %6.1f %6.1f %6.1f %6.1f, mean at the third: %6.1f; worst setting: note %.0f structure %.2f brightness %.1f damping %.2f position %.1f\n",
                             kModels[model], source == 0 ? "white" : "static", rates[at] / 1000.0, levels[0], levels[1], levels[2], levels[3], worst[0], worst[1], worst[2], worst[3], above, counted, own[0], own[1], own[2], own[3], ownMean / std::max (1, ownCount),
                             (double) ps[who].note, (double) ps[who].structure, (double) ps[who].brightness, (double) ps[who].damping, (double) ps[who].position);
            }
    }
}

/** What reaches the output clip in the real engine (RMS before it, 48 kHz; the gain before it is 2 LEVEL squared, so it is read at a LEVEL where the clip is
    straight and scaled), MIX fully right, for the settings with the largest products and for ordinary ones. */
static void clipLevels()
{
    struct Case { const char* name; int model; float pitch, shape, tone, feedback, drift; };
    static const Case cases[] = { { "ordinary (defaults), modal", 0, 0.33f, 0.4f, 0.6f, 0.55f, 0.2f }, { "ordinary (defaults), sympathetic", 1, 0.33f, 0.4f, 0.6f, 0.55f, 0.2f }, { "ordinary (defaults), string", 2, 0.33f, 0.4f, 0.6f, 0.55f, 0.2f },
                                  { "modal, the reviewed case", 0, 1.0f, 0.75f, 1.0f, 0.3f, 0.3f }, { "modal, worst of the search", 0, 1.0f, 0.75f, 0.6f, 0.3f, 0.3f }, { "string, worst of the search", 2, 1.0f, 0.95f, 1.0f, 0.6f, 0.6f }, { "modal, loudest decay", 0, 0.5f, 0.4f, 1.0f, 1.0f, 0.3f } };
    std::printf ("RMS into the output clip, dBFS (ceiling %.2f = %.1f), worse channel, at LEVEL 0.5 (default) / 1.0 (maximum)\n", (double) Engine::kCeiling, 20.0 * std::log10 (Engine::kCeiling));
    for (const auto& k : cases)
        for (int source = 0; source < 3; ++source)
        {
            Engine e;
            e.prepare (48000.0);
            auto c = ringsControls (k.model);
            c.p[kPitch] = k.pitch; c.p[kShape] = k.shape; c.p[kTone] = k.tone; c.p[kFeedback] = k.feedback; c.p[kDrift] = k.drift; c.p[kLevel] = 0.1f; c.p[kStatic] = 1.0f;
            c.gap = source == 1 ? 1.0f : 0.0f;
            const Buf x = source == 0 ? noiseBuf (48000 * 3, 0.4f, 21) : source == 1 ? Buf (48000 * 3, 0.0f) : broadcastLike (48000 * 3, 21);
            Buf l (x.size()), r (x.size());
            for (size_t at = 0; at + 64 <= x.size(); at += 64) e.process (x.data() + at, x.data() + at, x.data() + at, l.data() + at, r.data() + at, 64, c);
            const double rmsNow = std::max (rmsOf (l, 48000), rmsOf (r, 48000)), gain = 2.0 * 0.1 * 0.1;
            std::printf ("%-34s %-22s %6.1f / %6.1f\n", k.name, source == 0 ? "white noise, -12.7 dBFS" : source == 1 ? "tuner static, full" : "broadcast-like, -12.3", db (rmsNow * 0.5 / gain), db (rmsNow * 2.0 / gain));
        }
}

/** ...and the most that does, over models, places of DISSOLVE, bright and dark, long and short, three sources: LEVEL 1.0. */
static void outputStage (bool played)      // R7: how hard the output clip works, and what it aliases by itself (docs/p1/RINGS-R7.md). A measurement, not a gate
{
    auto oversampled = [] (const Buf& x, float gain, int factor)      // brick wall up, clip, brick wall down; length a power of two
    {
        const size_t n = x.size(), big = (size_t) factor * n;
        auto a = spectrum (x, 0, n, false, n);
        std::vector<Cx> b (big), c (n);
        for (size_t i = 0; i < n / 2; ++i) { b[i] = a[i]; if (i > 0) b[big - i] = a[n - i]; }
        fft (b, true);
        for (auto& z : b) z = Engine::kCeiling * std::tanh (gain * z.real() / (double) n / Engine::kCeiling);
        fft (b);
        for (size_t i = 0; i < n / 2; ++i) { c[i] = b[i]; if (i > 0) c[n - i] = b[big - i]; }
        fft (c, true);
        Buf y (n);
        for (size_t i = 0; i < n; ++i) y[i] = (float) (c[i].real() / (double) big);
        return y;
    };
    struct Job { int rate, model, place, source; float tone, pitch, feedback; bool switching; double rms = 0, hot[3] = {}, alias[3] = {}, twice[3] = {}; };
    static const float at[3] = { 0.5f, 0.75f, 1.0f };
    std::vector<Job> jobs;
    for (int rate : { 44100, 48000, 96000 }) for (int model = 0; model < 3; ++model) for (int place : { 0, 3, 4 }) for (int source = 0; source < 3; ++source) for (float tone : { 0.6f, 1.0f }) for (float pitch : { 0.33f, 1.0f }) for (float feedback : { 0.55f, 1.0f })
        for (bool switching : { false, true }) if (! switching || model == 0) jobs.push_back ({ rate, model, place, source, tone, pitch, feedback, switching });
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < std::max (2u, std::thread::hardware_concurrency()); ++t) pool.emplace_back ([&] { for (size_t k; (k = next++) < jobs.size();)
    {
        auto& j = jobs[k];
        const double fs = j.rate;
        const size_t n = (size_t) (fs * 6.0) / 64 * 64;
        Buf x = j.source == 0 ? broadcastLike (n, 22) : j.source == 1 ? broadcast (fs) : chord (n);
        x.resize (n);
        x = atLevel (x, -10.0);                                                                    // a loud station
        auto e = std::make_unique<Engine>();
        e->prepare (fs);
        auto c = ringsControls (j.model, j.place);
        c = as (c, played);
        c.p[kTone] = j.tone; c.p[kPitch] = j.pitch; c.p[kFeedback] = j.feedback; c.p[kLevel] = 0.1f;
        Buf l (n), r (n);
        for (size_t a = 0; a + 64 <= n; a += 64) { if (j.switching) c.model = (int) (a / (size_t) fs) % 3; e->process (&x[a], &x[a], &x[a], &l[a], &r[a], 64, c); }
        const size_t size = 1u << 17;
        Buf y (l.end() - (long) size, l.end());
        for (size_t i = 0; i < 2048; ++i) { const float w = 0.5f - 0.5f * std::cos (3.14159265f * (float) i / 2048.0f); y[i] *= w; y[size - 1 - i] *= w; }
        j.rms = db (rmsOf (y) * 25.0);
        for (int q = 0; q < 3; ++q)
        {
            const float gain = 2.0f * at[q] * at[q] / 0.02f;
            const Buf reference = oversampled (y, gain, 16), plain = clipped (y, gain), two = oversampled (y, gain, 2);
            int hot = 0;
            Buf d1 (size), d2 (size);
            for (size_t i = 0; i < size; ++i) { hot += std::abs (gain * y[i]) > 0.5f * Engine::kCeiling; d1[i] = plain[i] - reference[i]; d2[i] = two[i] - reference[i]; }
            const double hi = std::min (19500.0, 0.45 * fs), own = bandPower (reference, fs, 20.0, hi) + 1e-24;
            j.hot[q] = 100.0 * hot / (double) size;
            j.alias[q] = 10.0 * std::log10 ((bandPower (d1, fs, 20.0, hi) + 1e-24) / own);
            j.twice[q] = 10.0 * std::log10 ((bandPower (d2, fs, 20.0, hi) + 1e-24) / own);
        }
    } });
    for (auto& t : pool) t.join();
    std::printf ("%s\n", played ? "as played" : "in the gates' configuration");
    std::printf ("a station at -10 dBFS RMS, MIX fully wet: RMS into the clip, samples beyond half the ceiling, and what the clip aliases into 20 Hz to 19.5 kHz, relative to its output\n");
    for (int rate : { 44100, 48000, 96000 }) for (bool switching : { false, true }) for (int q = 0; q < 3; ++q)
    {
        std::vector<double> rms, hot, alias, twice;
        const Job* worst = nullptr;
        for (const auto& j : jobs) if (j.rate == rate && j.switching == switching) { rms.push_back (j.rms + 40.0 * std::log10 (at[q] / 0.5)); hot.push_back (j.hot[q]); alias.push_back (j.alias[q]); twice.push_back (j.twice[q]); if (worst == nullptr || j.alias[q] > worst->alias[q]) worst = &j; }
        auto part = [] (std::vector<double> v, double f) { std::sort (v.begin(), v.end()); return v[(size_t) (f * (double) (v.size() - 1))]; };
        std::printf ("%6d Hz, %-28s LEVEL %.2f: %6.1f dBFS median, %5.1f loudest; beyond half the ceiling %5.2f %% median, %5.1f worst; aliasing %4.0f dB median, %4.0f in 1 of 10, %4.0f worst (%s, DISSOLVE %d, TONE %.1f PITCH %.2f FEEDBACK %.2f); twice oversampled %4.0f worst\n",
                     rate, switching ? "the model switched each second" : "steady", (double) at[q], part (rms, 0.5), part (rms, 1), part (hot, 0.5), part (hot, 1), part (alias, 0.5), part (alias, 0.9), part (alias, 1), kModels[worst->model], worst->place, (double) worst->tone, (double) worst->pitch, (double) worst->feedback, part (twice, 1));
    }
}
/** KORUPT in the path, for RP-21 (docs/p1/KORUPT.md, KQ-11 and KQ-12). 0: off, as every line before KORUPT was registered. Otherwise on, corrected, where the
    owner's KD2 puts it (on the excitation, before the resonator): at its defaults where a harness drives by default, its five knobs at 1 where it drives to its
    maximum. The level surveys take 1 (its defaults) or 2 (its knobs at 1). */
static int koruptMode = 0;
static void withKorupt (Controls& c, bool maximum) { if (koruptMode == 0) return; c.korupt = 1; c.kp = koruptDefaults(); if (maximum) c.kp.fill (1.0f); }
/** LOOP in the path, for RP-21 (docs/p1/LOOP.md, LQ-11 and LQ-12). 0: not used, as every line before LOOP was registered. Otherwise, where LD3 puts it (on
    the excitation, before KORUPT), it captures the excitation's first second from `from` (CAPTURE one block after it, again a second after it) and plays
    it beside the live input: 1, at its defaults (the plain loop at unity); 2, at DENSITY 1 (LQ-11's maximum reachable drive: four grains at random
    pitches); 3, its five knobs at 1 (the levels survey). Called before every block. */
static int loopMode = 0;
static std::atomic<int> loopPlayed { 0 }, loopRunsCounted { 0 };      // the survey's own check: runs that end with LOOP playing, of those counted
static void countLoop (const Engine& e) { if (loopMode == 0) return; ++loopRunsCounted; loopPlayed += e.loopState.load() == (int) loop::State::playing ? 1 : 0; }
static std::array<float, kNumLoopParams> loopKnobsOf (int mode)      // 1: defaults; 2: the grains at DENSITY 1 (SIZE 0.5: at SIZE 0 it is the plain loop, N1); 3: five knobs at 1
{
    auto k = loopDefaults();
    if (mode == 2) { k[(size_t) kLoopDensity] = 1.0f; k[(size_t) kLoopSize] = 0.5f; }
    if (mode == 3) k.fill (1.0f);
    return k;
}
/** LOOP's knobs: the survey's mode; in the gates (loopMode 1), its defaults at default drive and its five knobs at 1 at the maximum reachable one. */
static void loopKnobs (Controls& c, bool maximum) { if (loopMode != 0) c.lp = loopKnobsOf (maximum ? 3 : loopMode); }
static bool premiseCounted() { return koruptMode != 0 || loopMode != 0; }      // KQ-12's and LQ-12's: the products enter after KORUPT and LOOP
static void withLoop (Controls& c, size_t at, size_t from, double fs)
{
    if (loopMode == 0) return;
    c.la[(size_t) kLoopCapture] = at < from + 64 ? 0 : at < from + (size_t) fs ? 1 : 2;
}
static std::pair<double, double> hardestClip (int staging = 0)      // { with DISSOLVE nowhere, with it anywhere }; staging 0: as when RP-21's drives were registered
{
    struct Job { int model, dissolve, source; float tone, feedback, pitch; };
    std::vector<Job> jobs;
    for (int m = 0; m < 3; ++m) for (int d = 0; d < 5; ++d) for (int s = 0; s < 3; ++s) for (float t : { 0.3f, 0.6f, 1.0f }) for (float f : { 0.3f, 0.6f, 1.0f }) for (float q : { 0.2f, 0.5f, 1.0f }) jobs.push_back ({ m, d, s, t, f, q });
    std::vector<double> level (jobs.size());
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < std::max (2u, std::thread::hardware_concurrency()); ++t) pool.emplace_back ([&] { for (size_t k; (k = next++) < jobs.size();)
    {
        const auto& j = jobs[k];
        Engine e;
        e.prepare (48000.0);
        auto c = ringsControls (j.model, j.dissolve);
        c.staging = staging;
        c.p[kPitch] = j.pitch; c.p[kTone] = j.tone; c.p[kFeedback] = j.feedback; c.p[kLevel] = 0.1f; c.p[kStatic] = 1.0f;
        c.gap = j.source == 1 ? 1.0f : 0.0f;
        withKorupt (c, koruptMode == 2);
        loopKnobs (c, false);
        const Buf x = j.source == 0 ? noiseBuf (48000 * 4, 0.4f, 21) : j.source == 1 ? Buf (48000 * 4, 0.0f) : broadcastLike (48000 * 4, 21);
        Buf l (x.size()), r (x.size());
        for (size_t at = 0; at + 64 <= x.size(); at += 64) { withLoop (c, at, 0, 48000.0); e.process (x.data() + at, x.data() + at, x.data() + at, l.data() + at, r.data() + at, 64, c); }
        countLoop (e);
        level[k] = db (std::max (rmsOf (l, 96000), rmsOf (r, 96000)) * 100.0);      // 2 LEVEL squared: 0.02 here, 2 at the stop
    } });
    for (auto& t : pool) t.join();
    double nowhere = -300;
    for (int d = 0; d < 5; ++d)
    {
        double worst = -300, at70 = -300;
        for (size_t k = 0; k < jobs.size(); ++k) if (jobs[k].dissolve == d && jobs[k].feedback < 0.9f) at70 = std::max (at70, level[k]);
        for (size_t k = 0; k < jobs.size(); ++k) if (jobs[k].dissolve == d) worst = std::max (worst, level[k]);
        if (d == 0) nowhere = worst;
        std::printf ("hardest, DISSOLVE %d: %.1f dBFS RMS at LEVEL 1.0 (with FEEDBACK at 0.6 at most: %.1f)\n", d, worst, at70);
    }
    return { nowhere, *std::max_element (level.begin(), level.end()) };
}

/** Where the converters' filters stand, for RP-21's options. */
static void filterFigures()
{
    for (double fs : { 44100.0, 88200.0, 96000.0, 192000.0 })
    {
        std::printf ("%5.1f kHz, in and out:", fs / 1000.0);
        Products all;
        for (double hz : { 10000.0, 15000.0, 18000.0, 18500.0, 19000.0, 19500.0, 20000.0, 20500.0, 21000.0 })
        {
            Path path;
            path.prepare (fs);
            noisy (path);
            const auto y = through (path, sine (fs, hz, 0.3, 0.5), params (0, 48, 0.3f, 0.5f, 0.5f, 0.3f));
            std::printf (" %.1fk %.2f", hz / 1000.0, db (fit (y.l, fs, hz, (size_t) (fs * 0.1)).rms / (0.5 / std::sqrt (2.0))));
        }
        for (double hz = 1000.0; hz < 0.4995 * fs; hz += 250.0) { Path path; path.prepare (fs); noisy (path); all.add (through (path, sine (fs, hz, 8192.0 / fs, 0.5), params (0, 48, 0.3f, 0.5f, 0.5f, 0.3f)).l, fs, hz); }
        Products out;
        if (fs == 44100.0) for (double hz = 1000.0; hz < 23950.0; hz += 125.0) out.add (convert (sine (48000.0, hz, 8192.0 / 44100.0, 0.5), 48000, 44100), 44100.0, hz);
        Path path; path.prepare (fs);
        std::printf (" dB | strongest product at or below 20 kHz %.1f, above %.1f dB", std::max (all.low, out.low), std::max (all.high, out.high));
        std::printf (" | latency %d\n", path.latency());
    }
}

// =====================================================================================================================
// RP-21, the gate (docs/p1/RP-21-INVESTIGATION.md, "Decided"): -90 dB at default drive, -80 dB at maximum reachable drive, on the set registered
// there before any run. Reference and near-silence as defined there.
namespace rp21gate
{
constexpr double kDefault = -90.0, kMaximum = -80.0, kQuiet = -60.0, kFloor = -170.0;
struct Verdict { double worst = -400; int failed = 0, relative = 0, absolute = 0, floor = 0; std::string where; };
/** Seconds of silence before every signal. 0: as registered. The registered records begin with the sound at full level at their first sample, where the reference's
    linear-phase filter has no samples to ring into: an error of the reference in the first milliseconds, which a regenerating processor carries on past the half second
    that is left out. 0.5: the method as amended at the final P1-R review (docs/p1/RP-21-INVESTIGATION.md). */
static double lead = 0.0;
static size_t leadSamples (double fs) { return (size_t) (lead * fs) / 64 * 64; }
static Buf led (Buf x, double fs) { x.insert (x.begin(), leadSamples (fs), 0.0f); return x; }
/** ROOM in the path (docs/p1/ROOM.md, RM-18, RQ-15). 0: off, as registered. Otherwise ROOM on, at its default drive (DELAY, REPEATS, REVERB and DECAY 0.5) where the
    harness drives by default; at its maximum where the harness drives to its maximum: 1, its longest decays below the stop (REPEATS and DECAY 0.999); 2, the hold
    (REPEATS and DECAY 1). Both with RESONANCE, DELAY, REVERB and SIZE at 1. */
static int roomDrive = 0;
static int onlyRate = 0;      // the pilot (--rp21-room-pilot): one rate, for the run's cost; its lines are not results
static const char* roomNamed() { return roomDrive == 1 ? ", ROOM at its longest decays below the stop" : roomDrive == 2 ? ", ROOM holding" : ""; }
static const char* roomLabel (bool maximum)
{
    if (koruptMode == 0) return roomDrive == 0 ? "" : maximum ? roomNamed() : ", ROOM at its default drive";
    static const char* const k[3][2] = { { ", KORUPT at its defaults", ", KORUPT's knobs at 1" }, { ", KORUPT at its defaults, ROOM at its default drive", ", KORUPT's knobs at 1, ROOM at its longest decays below the stop" },
                                         { ", KORUPT at its defaults, ROOM at its default drive", ", KORUPT's knobs at 1, ROOM holding" } };
    return k[roomDrive][maximum ? 1 : 0];
}
static std::array<float, kNumSpaceParams> roomControls (bool maximum)
{
    auto sp = spaceDefaults();
    for (int i : { kDelay, kRepeats, kReverb, kDecay }) sp[(size_t) i] = 0.5f;
    if (maximum) { for (int i : { kResonance, kDelay, kReverb, kSize }) sp[(size_t) i] = 1.0f; sp[(size_t) kRepeats] = sp[(size_t) kDecay] = roomDrive == 2 ? 1.0f : 0.999f; }
    return sp;
}
static void withRoom (Controls& c, bool maximum, int place, const Graph& cables) { if (roomDrive != 0) { legacy (c, place, 1, cables); c.sp = roomControls (maximum); } }      // ROOM's switch of before, by migration (A51)
struct Window { size_t from, to; };      // of the record, in samples; bandPower leaves an eighth of it out at either end, and a Hann window the rest
/** The registered one: the sound's first half second left out. `first`: where in the record the sound begins. */
static Window settled (size_t size, size_t first, double fs) { return { first + std::min ((size - first) / 2, (size_t) (0.5 * fs)), size }; }
/** Half a second, centred on the sound's first sample. Needs silence before it. */
static Window onset (size_t first, double fs) { const size_t side = (size_t) (fs / 3.0); return { first - side, first + side }; }
static double power (const Buf& x, double fs, Window w) { return bandPower (Buf (x.begin() + (long) w.from, x.begin() + (long) w.to), fs, 20.0, 19500.0); }
/** One case: `with` and `without` the converters' products, the same processor's output. */
struct Case { double reference, product; };
static Case measured (const Buf& with, const Buf& without, double fs, Window w)
{
    Buf d (with.size());
    for (size_t i = 0; i < d.size(); ++i) d[i] = with[i] - without[i];
    return { 10.0 * std::log10 (power (without, fs, w) + 1e-40), 10.0 * std::log10 (power (d, fs, w) + 1e-40) };
}
/** The revised onset (registered after the installed-qualification review): where the processor's output begins, in the run with conversion. */
static size_t outputOnset (const Buf& with, size_t from) { for (size_t i = from; i < with.size(); ++i) if (std::abs (with[i]) > 1.0e-6f) return i; return with.size(); }
/** In-band power over [from, to), weighted 0 to 1 over the first `rise` samples, 1 to 0 over the last quarter. */
static double risePower (const Buf& x, double fs, size_t from, size_t to, size_t rise)
{
    const size_t len = std::min (to, x.size()) - from, fall = len / 4, size = pow2 (len);
    std::vector<Cx> a (size);
    double ww = 0;
    for (size_t i = 0; i < len; ++i)
    {
        const double w = i < rise ? 0.5 - 0.5 * std::cos (3.14159265358979 * (double) i / (double) rise) : i >= len - fall ? 0.5 + 0.5 * std::cos (3.14159265358979 * (double) (i - (len - fall)) / (double) fall) : 1.0;
        a[i] = x[from + i] * w; ww += w * w;
    }
    fft (a);
    double e = 0;
    for (size_t i = (size_t) (20.0 * (double) size / fs); i < size / 2 && (double) i < 19500.0 * (double) size / fs; ++i) e += 2.0 * std::norm (a[i]);
    return e / ((double) size * ww);
}
struct Onset { Case transient { -400, -400 }; double preReference = -400, preProduct = -400, wideReference = -400, wideProduct = -400; size_t at = 0; bool silent = true; };
/** The transient window from 2 ms before the output's onset to 0.5 s after it; the half second before it reported apart (the reference's pre-ringing). */
static Onset outputOnsetCase (const Buf& with, const Buf& without, double fs, size_t soundFirst)
{
    Onset o;
    o.at = outputOnset (with, soundFirst > (size_t) (0.6 * fs) ? soundFirst - (size_t) (0.6 * fs) : 0);
    if (o.at >= with.size()) return o;
    o.silent = false;
    const size_t rise = (size_t) (0.002 * fs), from = o.at - rise, to = std::min (with.size(), o.at + (size_t) (0.5 * fs));
    Buf d (with.size()); for (size_t i = 0; i < d.size(); ++i) d[i] = with[i] - without[i];
    o.transient = { 10.0 * std::log10 (risePower (without, fs, from, to, rise) + 1e-40), 10.0 * std::log10 (risePower (d, fs, from, to, rise) + 1e-40) };
    const size_t pre = from > (size_t) (0.5 * fs) ? from - (size_t) (0.5 * fs) : 0;
    if (from > pre + 64) { o.preReference = 10.0 * std::log10 (bandPower (Buf (without.begin() + (long) pre, without.begin() + (long) from), fs, 20.0, 19500.0) + 1e-40); o.preProduct = 10.0 * std::log10 (bandPower (Buf (d.begin() + (long) pre, d.begin() + (long) from), fs, 20.0, 19500.0) + 1e-40); }
    // added after OC4 failed (post hoc, reported only): from half a second before the *sound's* onset to the window, so that a processor's delay cannot put the pre-ringing out of reach; a flat window, its energy over its length
    const size_t wide = soundFirst > (size_t) (0.5 * fs) ? soundFirst - (size_t) (0.5 * fs) : 0;
    if (from > wide + 64) { const size_t len = from - wide; std::vector<Cx> a (pow2 (len)), e (pow2 (len)); for (size_t i = 0; i < len; ++i) { a[i] = without[wide + i]; e[i] = d[wide + i]; } fft (a); fft (e); double pa = 0, pe = 0; const size_t size = a.size(); for (size_t i = (size_t) (20.0 * (double) size / fs); i < size / 2 && (double) i < 19500.0 * (double) size / fs; ++i) { pa += 2.0 * std::norm (a[i]); pe += 2.0 * std::norm (e[i]); } o.wideReference = 10.0 * std::log10 (pa / ((double) size * (double) len) + 1e-40); o.wideProduct = 10.0 * std::log10 (pe / ((double) size * (double) len) + 1e-40); }
    return o;
}
struct PreRing { double worstReference = -400, worstProduct = -400, wideReference = -400, wideProduct = -400; std::string where, wideWhere; void add (const Onset& o, const std::string& w) { if (o.preReference - o.transient.reference > worstReference) { worstReference = o.preReference - o.transient.reference; where = w; } worstProduct = std::max (worstProduct, o.preProduct); if (o.wideReference > wideReference) { wideReference = o.wideReference; wideWhere = w; } wideProduct = std::max (wideProduct, o.wideProduct); } };
static double relative (Case c) { return c.product < kFloor ? -400 : c.product - std::max (c.reference, kQuiet); }
static void judge (Verdict& v, Case c, double limit, const std::string& where)
{
    double level;
    if (c.product < kFloor) { ++v.floor; level = -400; }
    else if (c.reference >= kQuiet) { ++v.relative; level = c.product - c.reference; }
    else { ++v.absolute; level = c.product - kQuiet; }              // the absolute limit meets the relative one at -60 dBFS
    if (level > v.worst) { v.worst = level; v.where = where + (c.reference < kQuiet ? " (near-silent)" : ""); }
    if (level > limit) ++v.failed;
}
static Buf pink (size_t n, unsigned seed) { Buf x (n); std::mt19937 g (seed); std::uniform_real_distribution<float> u (-1.0f, 1.0f); float b[6] = {}; for (auto& v : x) { const float w = u (g); b[0] = 0.99765f * b[0] + w * 0.0990460f; b[1] = 0.963f * b[1] + w * 0.2965164f; b[2] = 0.57f * b[2] + w * 1.0526913f; v = 0.15f * (b[0] + b[1] + b[2] + w * 0.1848f); } return x; }
static Buf sweepLog (size_t n, double fs) { Buf x (n); double ph = 0; for (size_t i = 0; i < n; ++i) { const double t = (double) i / fs, hz = std::min (0.49 * fs, 20.0 * std::pow (1000.0, t / 4.0)); ph += 2.0 * 3.14159265358979323846 * hz / fs; x[i] = (float) (0.4 * std::sin (ph)); } return x; }
static Buf impulses (size_t n, double fs) { Buf x (n, 0.0f); for (double t = 0.05; t < (double) n / fs; t += 1.0 / 7.0) x[(size_t) (t * fs)] = 0.9f; return x; }
static const char* const kSignals[] = { "pink", "sweep", "impulses", "broadcast-like" };
static Buf signal (int which, size_t n, double fs) { return which == 0 ? pink (n, 71) : which == 1 ? sweepLog (n, fs) : which == 2 ? impulses (n, fs) : broadcastLike (n, 101); }
static std::vector<RingsVoice::Params> settings (int count)
{
    std::mt19937 g (2026);
    std::uniform_real_distribution<float> u (0.0f, 1.0f);
    std::vector<RingsVoice::Params> ps;
    for (int i = 0; i < count; ++i) { const float a = u (g), b = u (g), c = u (g), d = u (g); ps.push_back (params (0, 60.0f, a, b, c, d)); }
    return ps;
}
template <typename F> static void parallel (size_t n, F f) { std::atomic<size_t> next { 0 }; std::vector<std::thread> pool; for (unsigned t = 0; t < std::max (2u, std::thread::hardware_concurrency()); ++t) pool.emplace_back ([&] { for (size_t k; (k = next++) < n;) f (k); }); for (auto& t : pool) t.join(); }
static Buf cleanOf (const Buf& y48, const Buf& real, int to) { return to < 48000 ? convert (onlyBand (y48, 48000.0, 0.0, 0.5 * to), 48000, to) : onlyBand (real, to, 0.0, 24000.0); }

/** Rings, the converter, and one processor alone: the output clip, or DISSOLVE. `maximum`: the RMS into it at the most the engine reaches. */
static void isolated (const char* what, bool dissolve, double defaultGain, double maximum, float knee = 1.0f, int stereo = 0)      // knee: DISSOLVE's (Engine::kKneeAfter after the resonator)
{
    const auto base = settings (64);
    std::vector<RingsVoice::Params> ps;
    for (int model = 0; model < 3; ++model) for (float note : { 41.0f, 60.0f, 72.0f, 90.0f }) for (auto p : base) { p.model = model; p.note = note; p.stereo = stereo; ps.push_back (p); }
    const int rates[] = { 44100, 88200, 96000, 192000 };
    Verdict v[4][2], edge[4][2], out[4][2];
    PreRing pre[4][2];
    std::mutex lock;
    parallel (ps.size() * 4, [&] (size_t k)
    {
        const auto& p = ps[k / 4];
        const int which = (int) (k % 4);
        const Buf x = led (signal (which, which == 1 ? 48000 * 4 : 48000 * 2, 48000.0), 48000.0);
        const size_t n = x.size();
        RingsVoice voice;
        Buf y[2] = { Buf (n), Buf (n) };
        for (size_t i = 0; i < n; ++i) voice.process (x[i], y[0][i], y[1][i], p);
        for (int at = 0; at < 4; ++at)
            for (int ch = 0; ch < 2; ++ch)
            {
                const int to = rates[at];
                const Buf real = convert (y[ch], 48000, to), clean = cleanOf (y[ch], real, to);
                const size_t first = (size_t) (lead * to);
                const double rmsNow = rmsOf (clean, first + (size_t) (0.5 * to));
                for (int drive = 0; drive < 2; ++drive)
                {
                    const float gain = (float) (drive == 0 ? defaultGain : rmsNow > 1.0e-5 ? std::pow (10.0, maximum / 20.0) / rmsNow : defaultGain);
                    auto run = [&] (const Buf& in)
                    {
                        if (! dissolve) return clipped (in, gain);
                        Dissolve d;
                        d.prepare (to);
                        Dissolve::Params q;
                        q.time = drive == 0 ? 0.43f : 0.1f; q.dissolve = drive == 0 ? 0.4f : 0.8f; q.spray = drive == 0 ? 0.2f : 0.7f; q.regen = drive == 0 ? 0.52f : 0.95f; q.damp = drive == 0 ? 0.6f : 1.0f; q.drive = 1.0f; q.knee = knee;
                        Buf z (in.size());
                        for (size_t i = 0; i < in.size(); ++i) { float a, b; d.process (gain * in[i], gain * in[i], a, b, q); z[i] = a; }
                        return z;
                    };
                    const Buf a = run (real), b = run (clean);
                    char where[200];
                    std::snprintf (where, sizeof where, "%s note %.0f structure %.2f brightness %.2f damping %.2f position %.2f, %s, %s", kModels[p.model], (double) p.note, (double) p.structure, (double) p.brightness, (double) p.damping, (double) p.position, kSignals[which], ch == 0 ? "left" : "right");
                    const auto c = measured (a, b, to, settled (a.size(), first, to));
                    const auto o = lead > 0.0 ? measured (a, b, to, onset (first, to)) : Case { -400, -400 };
                    const auto u = lead > 0.0 ? outputOnsetCase (a, b, to, first) : Onset {};
                    const std::lock_guard<std::mutex> g (lock);
                    judge (v[at][drive], c, drive == 0 ? kDefault : kMaximum, where);
                    if (lead > 0.0) { judge (edge[at][drive], o, drive == 0 ? kDefault : kMaximum, where); judge (out[at][drive], u.transient, drive == 0 ? kDefault : kMaximum, where); if (! u.silent) pre[at][drive].add (u, where); }
                }
            }
    });
    for (int which = 0; which < (lead > 0.0 ? 3 : 1); ++which) for (int at = 0; at < 4; ++at)
        for (int drive = 0; drive < 2; ++drive)
        {
            const auto& q = which == 0 ? v[at][drive] : which == 1 ? edge[at][drive] : out[at][drive];
            char line[500];
            std::snprintf (line, sizeof line, "RP-21%s %s alone, %.1f kHz, %s drive (limit %.0f): worst %.1f dB; %d of %d cases fail (%d relative, %d near-silent, %d at the floor); worst: %s", lead > 0.0 ? which == 0 ? ", silence first," : which == 1 ? ", onset," : ", output onset," : "", what, rates[at] / 1000.0, drive == 0 ? "default" : "maximum reachable", drive == 0 ? kDefault : kMaximum,
                           q.worst, q.failed, q.relative + q.absolute + q.floor, q.relative, q.absolute, q.floor, q.where.c_str());
            check (q.failed == 0, line);
        }
    if (lead > 0.0) for (int at = 0; at < 4; ++at) for (int drive = 0; drive < 2; ++drive)
        std::printf ("  report  RP-21, reference pre-ringing before the output's onset, %s alone, %.1f kHz, %s drive: the reference's own, at most %.1f dB of it in the window (%s); the difference there, at most %.1f dBFS (reported, not judged)\n", what, rates[at] / 1000.0, drive == 0 ? "default" : "maximum reachable", pre[at][drive].worstReference, pre[at][drive].where.c_str(), pre[at][drive].worstProduct);
    if (lead > 0.0) for (int at = 0; at < 4; ++at) for (int drive = 0; drive < 2; ++drive)
        std::printf ("  report  RP-21, reference pre-ringing from 0.5 s before the sound to the window (added after OC4 failed), %s alone, %.1f kHz, %s drive: the reference at most %.1f dBFS (%s); the difference there at most %.1f dBFS (reported, not judged)\n", what, rates[at] / 1000.0, drive == 0 ? "default" : "maximum reachable", pre[at][drive].wideReference, pre[at][drive].wideWhere.c_str(), pre[at][drive].wideProduct);
}

/** The engine, one run. The sound is x[first .. last); tuner static sounds there too, and the hits in STRIKE keep time with it. */
static void play (Controls c, const Buf& x, size_t first, size_t last, bool tunerStatic, bool hits, double fs, Tap& tap, Buf& l, Buf& r)
{
    Tap::now() = &tap;
    Engine e;
    e.prepare (fs);
    const Buf zero (64, 0.0f);
    for (size_t i = 0; i < x.size(); i += 64)
    {
        const bool on = i >= first && i < last;
        c.gap = tunerStatic && on ? 1.0f : 0.0f;
        if (hits) c.room.activity = on && ((i - first) / 64) % 188 < 6 ? 1.0f : 0.0f;
        withLoop (c, i, first, fs);
        e.process (x.data() + i, x.data() + i, zero.data(), l.data() + i, r.data() + i, 64, c);
    }
    countLoop (e);      // LQ-12's: LOOP plays to the end of every run
    Tap::now() = nullptr;
}
/** KQ-12 (docs/p1/KORUPT.md): its premise, counted (cases where Rings' own output differs between the run and its reference: the products reached the resonator,
    and so possibly KORUPT); connected()'s worst case (the settled window, by its margin to its limit) for M4; and M4's single case again (`onlyJob`, nothing printed). */
struct Worst { double margin = -1.0e9; long job = -1; int at = 0, drive = 0, place = 0, played = 0; };
static Worst connectedWorst;
static long onlyJob = -1;
static double onlyRelative[2] = { -400, -400 };
static int fedBack = 0, fedChecked = 0;
/** The engine as it is connected: Rings, DISSOLVE's place, MIX, LEVEL and the clip in one go; the reference is the same engine given Rings' output without alias and image. */
static void connected (int place, int played)      // 1: as played. 2: and with hits in STRIKE, COUPLE and the default patch (default drive) or every radio control (maximum). 0: the configuration the gate was registered with
{
    const auto base = settings (16);
    struct Job { RingsVoice::Params p; int which; };
    std::vector<Job> jobs;
    for (int model = 0; model < 3; ++model) for (float note : { 41.0f, 60.0f, 72.0f, 78.0f }) for (auto p : base) for (int which = 0; which < 5; ++which) { p.model = model; p.note = note; jobs.push_back ({ p, which }); }      // (the engine's highest note is 84, a pilot note: 78 stands for 90 here)
    const int rates[] = { 44100, 48000, 88200, 96000, 192000 };
    Verdict v[5][2], edge[5][2], out[5][2];
    PreRing pre[5][2];
    std::mutex lock;
    parallel (jobs.size(), [&] (size_t k)
    {
        if (onlyJob >= 0 && (long) k != onlyJob) return;
        const auto& j = jobs[k];
        for (int at = 0; at < 5; ++at)
            for (int drive = 0; drive < 2; ++drive)
            {
                if (onlyRate != 0 && rates[at] != onlyRate) continue;
                const double fs = rates[at];
                const size_t sounding = (size_t) (fs * (j.which == 1 ? 4.0 : 2.0)) / 64 * 64;
                const Buf x = led (j.which == 4 ? Buf (sounding, 0.0f) : signal (j.which, sounding, fs), fs);      // 4: tuner static, made by the engine at the device's rate
                const size_t n = x.size(), first = n - sounding;
                const Buf zero (n, 0.0f);
                auto controls = [&]
                {
                    auto c = ringsControls (j.p.model, place);
                    c.staging = played ? 1 : 0; c = as (c, played != 0);
                    c.p[kPitch] = (j.p.note - 36.0f) / 48.0f; c.p[kShape] = j.p.structure; c.p[kTone] = j.p.brightness; c.p[kFeedback] = drive == 0 ? std::min (j.p.damping, 0.55f) : std::max (j.p.damping, 0.8f); c.p[kDrift] = j.p.position;
                    c.p[kLevel] = drive == 0 ? 0.5f : 1.0f; c.p[kStatic] = 1.0f; c.gap = j.which == 4 ? 1.0f : 0.0f;
                    if (played == 2) { c.p[kCouple] = drive == 0 ? paramDefaults[kCouple] : 1.0f; legacy (c, place, 0, cables (drive)); c.room = { 0.5f, 0.0f, 0.5f }; }
                    withRoom (c, drive != 0, place, played == 2 ? cables (drive) : legacyDefault());
                    withKorupt (c, drive != 0);
                    loopKnobs (c, drive != 0);
                    return c;
                };
                auto run = [&] (Tap& tap, Buf& l, Buf& r) { play (controls(), x, first, n, j.which == 4, played == 2, fs, tap, l, r); };
                Tap record, replay;
                replay.keep = premiseCounted();
                Buf a[2] = { Buf (n), Buf (n) }, b[2] = { Buf (n), Buf (n) };
                run (record, a[0], a[1]);
                if (rates[at] == 48000) { b[0] = a[0]; b[1] = a[1]; }                 // no converter: the engine never calls the tap (checked below)
                else
                {
                    const Buf cl = cleanOf (record.l48, record.l, rates[at]), cr = cleanOf (record.r48, record.r, rates[at]);
                    replay.putL = &cl; replay.putR = &cr;
                    run (replay, b[0], b[1]);
                }
                char where[200];
                std::snprintf (where, sizeof where, "%s note %.0f shape %.2f tone %.2f feedback %.2f drift %.2f, %s", kModels[j.p.model], (double) j.p.note, (double) j.p.structure, (double) j.p.brightness, (double) controls().p[kFeedback], (double) j.p.position, j.which == 4 ? "tuner static" : kSignals[j.which]);
                const Window w = settled (n, first, fs);
                const Case c[2] = { measured (a[0], b[0], fs, w), measured (a[1], b[1], fs, w) };
                Case o[2] = { { -400, -400 }, { -400, -400 } };
                Onset u[2];
                if (lead > 0.0) for (int ch = 0; ch < 2; ++ch) { o[ch] = measured (a[ch], b[ch], fs, onset (first, fs)); u[ch] = outputOnsetCase (a[ch], b[ch], fs, first); }
                const std::lock_guard<std::mutex> g (lock);
                if (onlyJob >= 0) { onlyRelative[drive] = std::max (relative (c[0]), relative (c[1])); continue; }
                if (premiseCounted() && rates[at] != 48000) { ++fedChecked; if (replay.l48 != record.l48 || replay.r48 != record.r48) ++fedBack; }
                if (premiseCounted()) { const double m = std::max (relative (c[0]), relative (c[1])) - (drive == 0 ? kDefault : kMaximum); if (m > connectedWorst.margin) connectedWorst = { m, (long) k, at, drive, place, played }; }
                if (rates[at] == 48000 && ! record.l.empty()) ++v[at][drive].failed;
                for (int ch = 0; ch < 2; ++ch) judge (v[at][drive], c[ch], drive == 0 ? kDefault : kMaximum, std::string (where) + (ch == 0 ? ", left" : ", right"));
                if (lead > 0.0) for (int ch = 0; ch < 2; ++ch) { judge (edge[at][drive], o[ch], drive == 0 ? kDefault : kMaximum, std::string (where) + (ch == 0 ? ", left" : ", right")); judge (out[at][drive], u[ch].transient, drive == 0 ? kDefault : kMaximum, std::string (where) + (ch == 0 ? ", left" : ", right")); if (! u[ch].silent) pre[at][drive].add (u[ch], std::string (where) + (ch == 0 ? ", left" : ", right")); }
            }
    });
    if (onlyJob >= 0) return;
    for (int which = 0; which < (lead > 0.0 ? 3 : 1); ++which) for (int at = 0; at < 5; ++at)
        for (int drive = 0; drive < 2; ++drive)
        {
            const auto& q = which == 0 ? v[at][drive] : which == 1 ? edge[at][drive] : out[at][drive];
            char line[700];
            std::snprintf (line, sizeof line, "RP-21%s connected%s%s, DISSOLVE %d, %.1f kHz, %s drive (limit %.0f): worst %.1f dB; %d of %d cases fail (%d relative, %d near-silent, %d at the floor); worst: %s", lead > 0.0 ? which == 0 ? ", silence first," : which == 1 ? ", onset," : ", output onset," : "", played == 2 ? " as played, hits and cables" : played ? " as played" : "", roomLabel (drive != 0), place, rates[at] / 1000.0, drive == 0 ? "default" : "LEVEL 1.0, long", drive == 0 ? kDefault : kMaximum,
                           q.worst, q.failed, q.relative + q.absolute + q.floor, q.relative, q.absolute, q.floor, q.where.c_str());
            check (q.failed == 0, line);
        }
    if (lead > 0.0) for (int at = 0; at < 5; ++at) for (int drive = 0; drive < 2; ++drive)
        std::printf ("  report  RP-21, reference pre-ringing before the output's onset, connected%s%s, DISSOLVE %d, %.1f kHz, %s drive: the reference's own, at most %.1f dB of it in the window (%s); the difference there, at most %.1f dBFS (reported, not judged)\n", played == 2 ? " as played, hits and cables" : played ? " as played" : "", roomLabel (drive != 0), place, rates[at] / 1000.0, drive == 0 ? "default" : "LEVEL 1.0, long", pre[at][drive].worstReference, pre[at][drive].where.c_str(), pre[at][drive].worstProduct);
    if (lead > 0.0) for (int at = 0; at < 5; ++at) for (int drive = 0; drive < 2; ++drive)
        std::printf ("  report  RP-21, reference pre-ringing from 0.5 s before the sound to the window (added after OC4 failed), connected%s%s, DISSOLVE %d, %.1f kHz, %s drive: the reference at most %.1f dBFS (%s); the difference there at most %.1f dBFS (reported, not judged)\n", played == 2 ? " as played, hits and cables" : played ? " as played" : "", roomLabel (drive != 0), place, rates[at] / 1000.0, drive == 0 ? "default" : "LEVEL 1.0, long", pre[at][drive].wideReference, pre[at][drive].wideWhere.c_str(), pre[at][drive].wideProduct);
}

/** A model switch while ringing: two engines at once, which is the most the converters carry. */
static double hardestWithTails (int staging)
{
    double worst = -300;
    for (int place : { 0, 4 })
        for (int from = 0; from < 3; ++from)
        {
            Engine e;
            e.prepare (48000.0);
            const Buf x = noiseBuf (48000 * 4, 0.4f, 21);
            Buf l (x.size()), r (x.size());
            for (size_t i = 0; i + 64 <= x.size(); i += 64) { auto c = ringsControls ((from + (int) (i / 96000)) % 3, place); c.staging = staging; c.p[kFeedback] = 1.0f; c.p[kTone] = 0.3f; c.p[kPitch] = 1.0f; c.p[kLevel] = 0.1f; withKorupt (c, koruptMode == 2); loopKnobs (c, false); withLoop (c, i, 0, 48000.0); e.process (x.data() + i, x.data() + i, x.data() + i, l.data() + i, r.data() + i, 64, c); }
            countLoop (e);
            worst = std::max (worst, db (std::max (rmsOf (l, 96000), rmsOf (r, 96000)) * 100.0));
        }
    return worst;
}
/** R8: the most that reaches the clip in what is played, with hits in STRIKE, COUPLE at 0, 0.4 and 1.0, three patches, also with the model switched while it rings. { with Rings in the path, DISSOLVE alone } */
static std::pair<double, double> hardestPlayed()
{
    struct Job { int model, place, source, kind; float couple, tone, feedback, pitch; bool switching; double level = -300; };
    std::vector<Job> jobs;
    for (int m = 0; m < 3; ++m) for (int d = 0; d < 5; ++d) for (int s = 0; s < 5; ++s) for (float couple : { 0.0f, 0.4f, 1.0f }) for (int kind = 0; kind < (couple > 0.0f ? 3 : 1); ++kind) for (float t : { 0.1f, 0.3f, 0.6f, 1.0f }) for (float f : { 0.55f, 1.0f }) for (float q : { 0.2f, 0.5f, 1.0f })
        for (bool switching : { false, true }) if (! switching || d == 4) jobs.push_back ({ m, d, s, kind, couple, t, f, q, switching });
    const size_t n = 48000 * 4;
    const Buf sources[] = { noiseBuf (n, 0.4f, 21), Buf (n, 0.0f), broadcastLike (n, 21), hitsLike (n), sine (48000.0, 220.0, 4.0, 0.28) };      // the second: tuner static
    everywhere (jobs.size(), [&] (size_t k)
    {
        auto& j = jobs[k];
        auto e = std::make_unique<Engine>();
        e->prepare (48000.0);
        auto c = asPlayed (j.model, j.place);
        c.p[kCouple] = j.couple; c.p[kTone] = j.tone; c.p[kFeedback] = j.feedback; c.p[kPitch] = j.pitch; c.p[kLevel] = 0.1f; c.p[kStatic] = 1.0f; c.gap = j.source == 1 ? 1.0f : 0.0f;
        apply (migrate ({ .cables = cables (j.kind) }), c); c.room = { 0.7f, 0.0f, 0.7f };
        withKorupt (c, koruptMode == 2);
        loopKnobs (c, false);
        const Buf& x = sources[j.source];
        Buf l (n), r (n);
        for (size_t a = 0; a + 64 <= n; a += 64) { c.room.activity = (a / 64) % 188 < 6 ? 1.0f : 0.0f; if (j.switching) c.model = (j.model + (int) (a / 48000)) % 3; withLoop (c, a, 0, 48000.0); e->process (&x[a], &x[a], &x[a], &l[a], &r[a], 64, c); }
        countLoop (*e);
        j.level = db (std::max (rmsOf (l, 96000), rmsOf (r, 96000)) * 100.0);
    });
    double with = -300, alone = -300;
    for (int d = 0; d < 5; ++d) for (float couple : { 0.0f, 0.4f, 1.0f })
    {
        const Job* worst = nullptr;
        for (const auto& j : jobs) if (j.place == d && j.couple == couple && (worst == nullptr || j.level > worst->level)) worst = &j;
        std::printf ("as played, DISSOLVE %d, COUPLE %.1f: %.1f dBFS RMS into the clip at LEVEL 1.0 (%s%s, source %d, patch %d, TONE %.1f FEEDBACK %.2f PITCH %.1f)\n", d, (double) couple, worst->level, kModels[worst->model], worst->switching ? " and on, switched every second" : "", worst->source, worst->kind, (double) worst->tone, (double) worst->feedback, (double) worst->pitch);
        (d == 1 ? alone : with) = std::max (d == 1 ? alone : with, worst->level);
    }
    return { with, alone };
}
static void all()
{
    const auto h = hardestClip();
    const double tails = hardestWithTails (0), most = std::max (h.second, tails);
    std::printf ("maximum reachable drive as registered (R6's levels, COUPLE 0): output clip %.1f dBFS RMS (a switch while ringing: %.1f); DISSOLVE after the resonator: Rings' own output at half, normalised to -6 dBFS RMS (its limiter keeps it at or below that)\n", h.second, tails);
    const auto played = hardestPlayed();
    std::printf ("maximum reachable drive of what is played, with hits, COUPLE and cables, written down before the products: %.1f dBFS RMS with Rings in the path; %.1f with DISSOLVE alone, where Rings rests and nothing is converted\n", played.first, played.second);
    isolated ("output clip", false, 0.25, most);
    isolated ("output clip at what is played", false, 0.25, played.first);
    isolated ("output clip at DISSOLVE alone's level", false, 0.25, played.second);
    isolated ("DISSOLVE", true, 0.5, -6.0);
    isolated ("DISSOLVE as it is after the resonator", true, 0.5, -6.0, Engine::kKneeAfter);
    isolated ("DISSOLVE as it is after the resonator, centre stepped over", true, 0.5, -6.0, Engine::kKneeAfter, Controls::kPlayedStereo);
    for (int kind : { 0, 1, 2 }) { connected (0, kind); connected (4, kind); }
}
/** DISSOLVE alone, as isolated() runs it at default drive, 44.1 kHz, pink noise, right: the registered set's two failing cases. The clip at `level`: its worst one. */
static Case historical (float note, float knee)
{
    auto base = settings (64);
    for (auto p : base)
        if (std::abs (p.structure - 0.60f) < 0.005f && std::abs (p.brightness - 0.92f) < 0.005f && std::abs (p.damping - 0.96f) < 0.005f)
        {
            p.model = RingsVoice::kModal; p.note = note;
            const Buf x = led (signal (0, 48000 * 2, 48000.0), 48000.0);
            RingsVoice voice;
            Buf l (x.size()), y (x.size());
            for (size_t i = 0; i < x.size(); ++i) voice.process (x[i], l[i], y[i], p);
            const Buf real = convert (y, 48000, 44100), clean = cleanOf (y, real, 44100);
            auto run = [&] (const Buf& in)
            {
                Dissolve d; d.prepare (44100.0);
                Dissolve::Params q; q.time = 0.43f; q.dissolve = 0.4f; q.spray = 0.2f; q.regen = 0.52f; q.damp = 0.6f; q.drive = 1.0f; q.knee = knee;
                Buf z (in.size());
                for (size_t i = 0; i < in.size(); ++i) { float a, b; d.process (0.5f * in[i], 0.5f * in[i], a, b, q); z[i] = a; }
                return z;
            };
            return measured (run (real), run (clean), 44100.0, settled (real.size(), (size_t) (lead * 44100.0), 44100.0));
        }
    return { 0, 0 };
}
static Case clipWorst (double level)
{
    Case worst { -400, -400 };
    for (auto p : settings (64))
    {
        p.model = RingsVoice::kModal; p.note = 72.0f;
        const Buf x = led (signal (0, 48000 * 2, 48000.0), 48000.0);
        RingsVoice voice;
        Buf l (x.size()), y (x.size());
        for (size_t i = 0; i < x.size(); ++i) voice.process (x[i], l[i], y[i], p);
        const Buf real = convert (l, 48000, 44100), clean = cleanOf (l, real, 44100);
        const size_t first = (size_t) (lead * 44100.0);
        const float gain = (float) (std::pow (10.0, level / 20.0) / rmsOf (clean, first + 22050));
        const auto c = measured (clipped (real, gain), clipped (clean, gain), 44100.0, settled (real.size(), first, 44100.0));
        if (relative (c) > relative (worst)) worst = c;
    }
    return worst;
}
/** The engine as played, DISSOLVE at `place`, at 44.1 kHz and up, with hits and cables: silence, `sound` seconds, `tail` seconds of silence; the worse channel in each window. */
struct Long { int model, place; float note; RingsVoice::Params p; int which, rate; float feedback; bool full; double sound = 6.0, tail = 3.0; Case settledCase { -400, -400 }, tailCase { -400, -400 }; bool fedBack = false; };
static Controls longControls (const Long& j)
{
    auto c = asPlayed (j.model, j.place);
    c.p[kPitch] = (j.note - 36.0f) / 48.0f; c.p[kShape] = j.p.structure; c.p[kTone] = j.p.brightness; c.p[kDrift] = j.p.position; c.p[kFeedback] = j.feedback; c.p[kStatic] = 1.0f;
    c.p[kLevel] = j.full ? 1.0f : 0.5f; c.p[kCouple] = j.full ? 1.0f : paramDefaults[kCouple];
    legacy (c, j.place, 0, cables (j.full ? 1 : 0)); c.room = { 0.5f, 0.0f, 0.5f };
    withRoom (c, j.full, j.place, cables (j.full ? 1 : 0));
    withKorupt (c, j.full);
    loopKnobs (c, j.full);
    return c;
}
static void longRun (Long& j)
{
    const double fs = j.rate;
    const size_t sounding = (size_t) (fs * j.sound) / 64 * 64, after = (size_t) (fs * j.tail) / 64 * 64;
    Buf x = led (j.which == 4 ? Buf (sounding, 0.0f) : signal (j.which, sounding, fs), fs);
    const size_t last = x.size(), first = last - sounding;
    x.resize (last + after, 0.0f);
    const size_t n = x.size();
    Tap record, replay;
    Buf a[2] = { Buf (n), Buf (n) }, b[2] = { Buf (n), Buf (n) };
    play (longControls (j), x, first, last, j.which == 4, true, fs, record, a[0], a[1]);
    {
        const Buf cl = cleanOf (record.l48, record.l, j.rate), cr = cleanOf (record.r48, record.r, j.rate);
        replay.putL = &cl; replay.putR = &cr;
        replay.keep = premiseCounted();
        play (longControls (j), x, first, last, j.which == 4, true, fs, replay, b[0], b[1]);
        j.fedBack = premiseCounted() && (replay.l48 != record.l48 || replay.r48 != record.r48);
    }
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto c = measured (a[ch], b[ch], fs, { last - (size_t) (fs * j.sound * 0.5), last });
        const auto t = j.tail > 0.0 ? measured (a[ch], b[ch], fs, { last + (size_t) (0.5 * fs), n }) : Case { -400, -400 };
        if (ch == 0 || relative (c) > relative (j.settledCase)) j.settledCase = c;
        if (ch == 0 || relative (t) > relative (j.tailCase)) j.tailCase = t;
    }
}
static std::string named (const Long& j)
{
    char t[160];
    std::snprintf (t, sizeof t, "%s note %.0f shape %.2f tone %.2f feedback %.2f drift %.2f, %s", kModels[j.model], (double) j.note, (double) j.p.structure, (double) j.p.brightness, (double) j.feedback, (double) j.p.position, j.which == 4 ? "tuner static" : kSignals[j.which]);
    return t;
}
static const char* const kPlaces[] = { "off", "instead", "before", "after", "half and half" };
static void report (const char* what, const std::vector<Long>& jobs, int place, int rate, float feedback, bool full, bool tail)
{
    Verdict v;
    for (const auto& j : jobs) if (j.place == place && j.rate == rate && j.feedback == feedback && j.full == full) judge (v, tail ? j.tailCase : j.settledCase, full ? kMaximum : kDefault, named (j));
    char line[700];
    std::snprintf (line, sizeof line, "RP-21, %s%s%s, %s, %.1f kHz, FEEDBACK %.2f, %s drive (limit %.0f): worst %.1f dB; %d of %d cases fail (%d relative, %d near-silent, %d at the floor); worst: %s", what, roomLabel (full), tail ? ", what is carried on" : "", kPlaces[place], rate / 1000.0, (double) feedback,
                   full ? "LEVEL 1.0, every cable" : "default", full ? kMaximum : kDefault, v.worst, v.failed, v.relative + v.absolute + v.floor, v.relative, v.absolute, v.floor, v.where.c_str());
    check (v.failed == 0, line);
}
static void sustained()
{
    std::vector<Long> jobs;
    auto base = settings (64);
    for (int place : { 2, 3, 4 }) for (int model = 0; model < 3; ++model) for (float note : { 41.0f, 60.0f, 78.0f }) for (int k = 0; k < 4; ++k) for (int which : { 0, 3, 4 }) for (int rate : { 44100, 88200, 96000, 192000 })
        for (float f : { 0.55f, 0.8f, 0.9f, 1.0f }) jobs.push_back ({ model, place, note, base[(size_t) k], which, rate, f, f > 0.6f });
    parallel (jobs.size(), [&] (size_t k) { longRun (jobs[k]); });
    for (bool tail : { false, true }) for (int place : { 2, 3, 4 }) for (int rate : { 44100, 88200, 96000, 192000 }) for (float f : { 0.55f, 0.8f, 0.9f, 1.0f }) report ("sustained", jobs, place, rate, f, f > 0.6f, tail);
    std::vector<Long> held;
    for (int place : { 3, 4 }) for (int model = 0; model < 3; ++model) for (int rate : { 44100, 88200, 96000, 192000 }) { Long j { model, place, 60.0f, base[0], 0, rate, 1.0f, true }; j.sound = 30.0; j.tail = 0.0; held.push_back (j); }
    parallel (held.size(), [&] (size_t k) { longRun (held[k]); });
    for (int place : { 3, 4 }) for (int rate : { 44100, 88200, 96000, 192000 }) report ("held for 30 s", held, place, rate, 1.0f, true, false);
}
/** M1 to M5: the method itself. */
static void method()
{
    std::printf ("RP-21, the method (M1 to M5)\n");
    char line[300];
    lead = 0.5;
    {
        Long j { 0, 4, 60.0f, settings (64)[0], 0, 44100, 0.9f, true };
        const Buf x = led (signal (0, 44100 * 2 / 64 * 64, 44100.0), 44100.0);
        const size_t first = leadSamples (44100.0), n = x.size();
        Tap t1, t2;
        Buf a (n), b (n), o (n);
        play (longControls (j), x, first, n, false, true, 44100.0, t1, a, o);
        play (longControls (j), x, first, n, false, true, 44100.0, t2, b, o);
        const auto c = measured (a, b, 44100.0, settled (n, first, 44100.0));
        std::snprintf (line, sizeof line, "M1 the same run twice has no product: %.1f dBFS, the sound %.1f (at most -170)", c.product, c.reference);
        check (c.product < kFloor && c.reference > -60.0, line);
    }
    {
        const double fs = 44100.0;
        const Buf x = led (pink (44100 * 2 / 64 * 64, 5), fs);
        const size_t first = leadSamples (fs);
        const Window w[2] = { settled (x.size(), first, fs), onset (first, fs) };
        double worst = 0, outside = -400;
        for (const auto& q : w)
        {
            const double ref = 10.0 * std::log10 (power (x, fs, q)), amp = std::sqrt (2.0 * std::pow (10.0, (ref - 85.0) / 10.0));
            const size_t eighth = (q.to - q.from) / 8;
            Buf in = x, out = x;
            for (size_t i = 0; i < x.size(); ++i)
            {
                const float tone = (float) std::sin (2.0 * 3.14159265358979 * 1000.0 * (double) i / fs);
                in[i] += (float) amp * tone;
                if (i < q.from + eighth || i >= q.to - eighth) out[i] += tone;
            }
            worst = std::max (worst, std::abs (measured (in, x, fs, q).product - ref + 85.0));
            outside = std::max (outside, measured (out, x, fs, q).product - ref);
        }
        std::snprintf (line, sizeof line, "M2 a tone 85 dB below the sound is found at -85 dB in both windows: off by %.2f dB (at most 0.2)", worst);
        check (worst < 0.2, line);
        std::snprintf (line, sizeof line, "M3 a tone as loud as full scale before and after the windows is not counted: %.1f dB (at most -150)", outside);
        check (outside < -150.0, line);
    }
    {
        int worst = 0;
        for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
            for (double seconds : { 2.0, 4.0 })
            {
                const size_t sounding = (size_t) (fs * seconds) / 64 * 64;
                const Buf with = led (Buf (sounding, 0.0f), fs);
                const size_t first = with.size() - sounding;
                const auto a = settled (sounding, 0, fs), b = settled (with.size(), first, fs);
                worst = std::max ({ worst, std::abs ((int) (b.from - first) - (int) a.from), std::abs ((int) (b.to - first) - (int) a.to) });
            }
        std::snprintf (line, sizeof line, "M5 the window is at the same place of the sound with the silence as without: %d samples off at most (0)", worst);
        check (worst == 0, line);
    }
    struct Named { const char* what; double limit; Case c[2]; } cases[] = { { "modal, note 60, through DISSOLVE alone", kDefault, {} }, { "modal, note 72, through DISSOLVE alone", kDefault, {} }, { "the same two with the loop after the resonator, the worse", kDefault, {} }, { "connected at hold with hits and cables, modal, note 78, sweep", kMaximum, {} }, { "the output clip at 11.7 dBFS RMS, the worst of 64", kMaximum, {} } };
    const auto base = settings (16);
    for (int k = 0; k < 2; ++k)
    {
        lead = k == 0 ? 0.5 : 1.0;
        cases[0].c[k] = historical (60.0f, 1.0f); cases[1].c[k] = historical (72.0f, 1.0f);
        const auto a = historical (60.0f, Engine::kKneeAfter), b = historical (72.0f, Engine::kKneeAfter);
        cases[2].c[k] = relative (a) > relative (b) ? a : b;
        Long j { 0, 4, 78.0f, base[0], 1, 44100, 0.8f, true };
        for (const auto& p : base) if (std::abs (p.structure - 0.22f) < 0.005f && std::abs (p.brightness - 0.77f) < 0.005f) j.p = p;
        j.sound = 4.0; j.tail = 0.0;
        {   // as connected() measures it: the first half second left out, the rest to the end
            const double fs = 44100.0;
            const size_t sounding = (size_t) (fs * 4.0) / 64 * 64;
            const Buf x = led (signal (1, sounding, fs), fs);
            const size_t n = x.size(), first = n - sounding;
            Tap record, replay;
            Buf p[2] = { Buf (n), Buf (n) }, q[2] = { Buf (n), Buf (n) };
            play (longControls (j), x, first, n, false, true, fs, record, p[0], p[1]);
            const Buf cl = cleanOf (record.l48, record.l, 44100), cr = cleanOf (record.r48, record.r, 44100);
            replay.putL = &cl; replay.putR = &cr;
            play (longControls (j), x, first, n, false, true, fs, replay, q[0], q[1]);
            const auto l = measured (p[0], q[0], fs, settled (n, first, fs)), r = measured (p[1], q[1], fs, settled (n, first, fs));
            cases[3].c[k] = relative (l) > relative (r) ? l : r;
        }
        cases[4].c[k] = clipWorst (11.7);
    }
    for (const auto& q : cases)
    {
        const double a = relative (q.c[0]), b = relative (q.c[1]);
        std::snprintf (line, sizeof line, "M4 silence of 0.5 and of 1.0 s give the same verdict, %s: %.1f and %.1f dB (limit %.0f; within 1 dB, or both 30 under it)", q.what, a, b, q.limit);
        check (std::abs (a - b) < 1.0 || (a < q.limit - 30.0 && b < q.limit - 30.0), line);
    }
    // M7: the reference's boundary, alone
    for (int kind = 0; kind < 2; ++kind)
        for (double kept : { 0.5, 0.0 })
        {
            lead = 1.5;
            const double limit = kind == 0 ? kMaximum : kDefault;
            auto cut = [&] (const Buf& y48, double silence) { Buf z = onlyBand (y48, 48000.0, 0.0, 22050.0); for (size_t i = 0; i < (size_t) ((lead - silence) * 48000.0); ++i) z[i] = 0.0f; return convert (z, 48000, 44100); };
            double worst = -400;
            if (kind == 0)
            {
                const double fs = 44100.0;
                Long j { 0, 4, 78.0f, base[0], 1, 44100, 0.8f, true };
                for (const auto& p : base) if (std::abs (p.structure - 0.22f) < 0.005f && std::abs (p.brightness - 0.77f) < 0.005f) j.p = p;
                const size_t sounding = (size_t) (fs * 4.0) / 64 * 64;
                const Buf x = led (signal (1, sounding, fs), fs);
                const size_t n = x.size(), first = n - sounding;
                Tap record, whole, shorter;
                Buf a[2] = { Buf (n), Buf (n) }, b[2] = { Buf (n), Buf (n) }, c[2] = { Buf (n), Buf (n) };
                play (longControls (j), x, first, n, false, true, fs, record, a[0], a[1]);
                const Buf wl = cut (record.l48, lead), wr = cut (record.r48, lead), sl = cut (record.l48, kept), sr = cut (record.r48, kept);
                whole.putL = &wl; whole.putR = &wr; shorter.putL = &sl; shorter.putR = &sr;
                play (longControls (j), x, first, n, false, true, fs, whole, b[0], b[1]);
                play (longControls (j), x, first, n, false, true, fs, shorter, c[0], c[1]);
                for (int ch = 0; ch < 2; ++ch) worst = std::max (worst, relative (measured (c[ch], b[ch], fs, settled (n, first, fs))));
            }
            else
                for (auto p : settings (64))
                    if (std::abs (p.structure - 0.60f) < 0.005f && std::abs (p.brightness - 0.92f) < 0.005f && std::abs (p.damping - 0.96f) < 0.005f)
                    {
                        p.model = RingsVoice::kModal; p.note = 60.0f;
                        const Buf x = signal (0, 48000 * 2, 48000.0);      // as registered: Rings from its reset, whose first block is loud (a settled Rings begins softly, and shows nothing)
                        RingsVoice voice;
                        Buf l (x.size()), y (x.size());
                        for (size_t i = 0; i < x.size(); ++i) voice.process (x[i], l[i], y[i], p);
                        y = led (y, 48000.0);
                        auto run = [&] (const Buf& in)
                        {
                            Dissolve d; d.prepare (44100.0);
                            Dissolve::Params q; q.time = 0.43f; q.dissolve = 0.4f; q.spray = 0.2f; q.regen = 0.52f; q.damp = 0.6f; q.drive = 1.0f; q.knee = 1.0f;
                            Buf z (in.size());
                            for (size_t i = 0; i < in.size(); ++i) { float s, t; d.process (0.5f * in[i], 0.5f * in[i], s, t, q); z[i] = s; }
                            return z;
                        };
                        const Buf w = run (cut (y, lead)), c = run (cut (y, kept));
                        worst = relative (measured (c, w, 44100.0, settled (w.size(), (size_t) (lead * 44100.0), 44100.0)));
                    }
            std::snprintf (line, sizeof line, "M7 the reference's boundary alone, %s, a record beginning %.1f s before the sound: %.1f dB (limit %.0f; %s)", kind == 0 ? "connected at hold" : "modal, note 60, through DISSOLVE alone", kept, worst, limit, kept > 0.0 ? "at least 20 under it" : "control: over it");
            check (kept > 0.0 ? worst < limit - 20.0 : worst > limit, line);
        }
    lead = 0.0;
}
/** DISSOLVE alone at default drive, 44.1 kHz, as isolated() runs it: Rings with silence first, the product's output and the reference's. */
static std::pair<Buf, Buf> dissolveCase (RingsVoice::Params p, int which, int ch, float knee, int stereo)
{
    p.stereo = stereo;
    const Buf x = led (signal (which, which == 1 ? 48000 * 4 : 48000 * 2, 48000.0), 48000.0);
    RingsVoice voice; Buf y[2] = { Buf (x.size()), Buf (x.size()) };
    for (size_t i = 0; i < x.size(); ++i) voice.process (x[i], y[0][i], y[1][i], p);
    const Buf real = convert (y[ch], 48000, 44100), clean = cleanOf (y[ch], real, 44100);
    auto run = [&] (const Buf& in) { Dissolve d; d.prepare (44100.0); Dissolve::Params q; q.time = 0.43f; q.dissolve = 0.4f; q.spray = 0.2f; q.regen = 0.52f; q.damp = 0.6f; q.drive = 1.0f; q.knee = knee; Buf z (in.size()); for (size_t i = 0; i < in.size(); ++i) { float s, t; d.process (0.5f * in[i], 0.5f * in[i], s, t, q); z[i] = s; } return z; };
    return { run (real), run (clean) };
}
/** OC1 to OC4: the revised onset's own controls. */
static void onsetControls()
{
    std::printf ("RP-21, the output onset's controls (OC1, OC2, OC4; OC3 in a scratch copy)\n");
    char line[400];
    lead = 0.5;
    const double fs = 44100.0;
    auto p = settings (64)[0]; p.model = RingsVoice::kModal; p.note = 60.0f;
    const auto [with, without] = dissolveCase (p, 0, 0, Engine::kKneeAfter, Controls::kPlayedStereo);
    const size_t first = (size_t) (lead * fs);
    const auto base = outputOnsetCase (with, without, fs, first);
    auto burstAt = [&] (size_t at, double dbUnder)
    {
        const size_t n = (size_t) (0.02 * fs); Buf b (n);
        for (size_t i = 0; i < n; ++i) b[i] = (float) ((0.5 - 0.5 * std::cos (2.0 * 3.14159265358979 * (double) i / (double) n)) * std::sin (2.0 * 3.14159265358979 * 1000.0 * (double) i / fs));
        // its power in the window: all of it lies where the weight is 1
        const size_t rise = (size_t) (0.002 * fs), from = base.at - rise, to = base.at + (size_t) (0.5 * fs);
        Buf probe (with.size(), 0.0f); for (size_t i = 0; i < n; ++i) probe[base.at + (size_t) (0.005 * fs) + i] = b[i];
        const double unit = risePower (probe, fs, from, to, rise), want = std::pow (10.0, (base.transient.reference - dbUnder) / 10.0), g = std::sqrt (want / unit);
        Buf w = with; for (size_t i = 0; i < n; ++i) w[at + i] += (float) (g * b[i]);
        return outputOnsetCase (w, without, fs, first);
    };
    const auto in = burstAt (base.at + (size_t) (0.005 * fs), 85.0);
    std::snprintf (line, sizeof line, "OC1 a 1 kHz burst 5 ms after the output's onset (%.3f s after the sound's), 85 dB under the reference in the window: measured %.2f dB (-85 +- 1); without it the product is %.1f dB", (double) (base.at - first) / fs, in.transient.product - in.transient.reference, relative (base.transient));
    check (std::abs (in.transient.product - in.transient.reference + 85.0) < 1.0, line);
    const size_t before = base.at - (size_t) (0.002 * fs) - (size_t) (0.2 * fs);
    const auto out = burstAt (before, 85.0);
    std::snprintf (line, sizeof line, "OC2 the same burst 0.2 s before the window: transient product %.1f dB (under -150; the case without it: %.1f), and it is in the pre-ringing report's difference: %.1f dBFS (without it %.1f)", relative (out.transient), relative (base.transient), out.preProduct, base.preProduct);
    check (relative (out.transient) < -150.0 || std::abs (relative (out.transient) - relative (base.transient)) < 0.01, line);
    {   // OC2' (added after OC2 failed, post hoc): the burst in the reference, not in the instrument's output
        const size_t n = (size_t) (0.02 * fs); Buf wo = without; for (size_t i = 0; i < n; ++i) wo[before + i] += (float) (1.0e-3 * std::sin (2.0 * 3.14159265358979 * 1000.0 * (double) i / fs) * (0.5 - 0.5 * std::cos (2.0 * 3.14159265358979 * (double) i / (double) n)));
        const auto o = outputOnsetCase (with, wo, fs, first);
        std::snprintf (line, sizeof line, "OC2' (post hoc) a burst in the reference 0.2 s before the window: the transient product %.2f dB (unchanged: %.2f), the output's onset unchanged (%s); the difference before the window %.1f dBFS (without it %.1f)", relative (o.transient), relative (base.transient), o.at == base.at ? "yes" : "NO", o.wideProduct, base.wideProduct);
        check (std::abs (relative (o.transient) - relative (base.transient)) < 0.01 && o.at == base.at && o.wideProduct > base.wideProduct + 20.0, line);
    }
    // OC4: the cases that failed the amended onset with the instrument silent
    struct N { float structure, brightness, note; int which, ch; } names[] = { { 0.60f, 0.92f, 41.0f, 0, 1 }, { 0.60f, 0.92f, 90.0f, 0, 0 }, { 0.64f, 0.88f, 72.0f, 0, 0 }, { 0.64f, 0.88f, 72.0f, 3, 0 }, { 0.64f, 0.88f, 90.0f, 3, 0 } };
    for (const auto& k : names)
        for (auto q : settings (64))
            if (std::abs (q.structure - k.structure) < 0.005f && std::abs (q.brightness - k.brightness) < 0.005f)
            {
                q.model = RingsVoice::kModal; q.note = k.note;
                const auto [w, wo] = dissolveCase (q, k.which, k.ch, Engine::kKneeAfter, Controls::kPlayedStereo);
                const auto o = outputOnsetCase (w, wo, fs, first);
                const double shortest = 0.43 * (1.0 - 0.6 * 0.2);
                std::snprintf (line, sizeof line, "OC4 modal note %.0f structure %.2f, %s, %s: the output begins %.3f s after the sound (the shortest read of DISSOLVE: %.3f s); the reference's pre-ringing %.1f dBFS (above -150); the new onset verdict %.1f dB", (double) k.note, (double) k.structure, kSignals[k.which], k.ch ? "right" : "left", o.silent ? -1.0 : (double) (o.at - first) / fs, shortest, o.preReference, relative (o.transient));
                check (! o.silent && (double) (o.at - first) / fs >= shortest - 0.001 && o.preReference > -150.0, line);
                std::snprintf (line, sizeof line, "OC4' (post hoc) the same, the reference's pre-ringing from 0.5 s before the sound: %.1f dBFS (above -150); the instrument's output before its onset exactly silent: %s", o.wideReference, [&] { for (size_t i = 0; i + 1 < o.at; ++i) if (std::abs (w[i]) > 1.0e-6f) return "NO"; return "yes"; }());
                check (! o.silent && o.wideReference > -150.0, line);
                break;
            }
    lead = 0.0;
}
/** M4': the boundary alone, with the processor's state and history matched: one record with 1.5 s of silence, one product run, references cut 0.5 and 1.0 s before the sound. */
static void boundaryMatched()
{
    std::printf ("RP-21, M4' (the boundary alone, one trajectory)\n");
    char line[400];
    lead = 1.5;
    const double fs = 44100.0;
    auto cut = [&] (const Buf& y48, double silence) { Buf z = onlyBand (y48, 48000.0, 0.0, 22050.0); for (size_t i = 0; i < (size_t) ((lead - silence) * 48000.0); ++i) z[i] = 0.0f; return convert (z, 48000, 44100); };
    auto verdicts = [&] (const std::function<Buf (const Buf&)>& run, const Buf& y48)      // product against each reference
    {
        const Buf real = convert (y48, 48000, 44100), p = run (real);
        const size_t first = (size_t) (lead * fs);
        return std::pair<double, double> { relative (measured (p, run (cut (y48, 0.5)), fs, settled (p.size(), first, fs))), relative (measured (p, run (cut (y48, 1.0)), fs, settled (p.size(), first, fs))) };
    };
    auto report = [&] (const char* what, double a, double b, double limit)
    {
        std::snprintf (line, sizeof line, "M4' %s: the reference cut 0.5 s and 1.0 s before the sound gives %.1f and %.1f dB (limit %.0f; within 1 dB, or both 30 under it)", what, a, b, limit);
        check (std::abs (a - b) < 1.0 || (a < limit - 30.0 && b < limit - 30.0), line);
    };
    auto rings = [&] (RingsVoice::Params p, int ch) { const Buf x = led (signal (0, 48000 * 2, 48000.0), 48000.0); RingsVoice v; Buf y[2] = { Buf (x.size()), Buf (x.size()) }; for (size_t i = 0; i < x.size(); ++i) v.process (x[i], y[0][i], y[1][i], p); return y[ch]; };
    auto dissolve = [&] (float knee) { return [knee] (const Buf& in) { Dissolve d; d.prepare (44100.0); Dissolve::Params q; q.time = 0.43f; q.dissolve = 0.4f; q.spray = 0.2f; q.regen = 0.52f; q.damp = 0.6f; q.drive = 1.0f; q.knee = knee; Buf z (in.size()); for (size_t i = 0; i < in.size(); ++i) { float s, t; d.process (0.5f * in[i], 0.5f * in[i], s, t, q); z[i] = s; } return z; }; };
    for (auto p : settings (64))
        if (std::abs (p.structure - 0.60f) < 0.005f && std::abs (p.brightness - 0.92f) < 0.005f && std::abs (p.damping - 0.96f) < 0.005f)
        {
            p.model = RingsVoice::kModal;
            for (float note : { 60.0f, 72.0f }) { p.note = note; const auto v = verdicts (dissolve (1.0f), rings (p, 1)); report (note == 60.0f ? "modal, note 60, through DISSOLVE alone" : "modal, note 72, through DISSOLVE alone", v.first, v.second, kDefault); }
            double a = -400, b = -400; for (float note : { 60.0f, 72.0f }) { p.note = note; const auto v = verdicts (dissolve (Engine::kKneeAfter), rings (p, 1)); if (v.first > a) { a = v.first; b = v.second; } }
            report ("the same two with the loop after the resonator, the worse", a, b, kDefault);
        }
    {   // the connected case at hold
        const auto base = settings (16);
        Long j { 0, 4, 78.0f, base[0], 1, 44100, 0.8f, true };
        for (const auto& p : base) if (std::abs (p.structure - 0.22f) < 0.005f && std::abs (p.brightness - 0.77f) < 0.005f) j.p = p;
        const size_t sounding = (size_t) (fs * 4.0) / 64 * 64; const Buf x = led (signal (1, sounding, fs), fs); const size_t n = x.size(), first = n - sounding;
        Tap record; Buf a[2] = { Buf (n), Buf (n) };
        play (longControls (j), x, first, n, false, true, fs, record, a[0], a[1]);
        double v[2] = { -400, -400 };
        for (int k = 0; k < 2; ++k)
        {
            const double keep = k == 0 ? 0.5 : 1.0;
            const Buf cl = cut (record.l48, keep), cr = cut (record.r48, keep);
            Tap t; t.putL = &cl; t.putR = &cr; Buf b[2] = { Buf (n), Buf (n) };
            play (longControls (j), x, first, n, false, true, fs, t, b[0], b[1]);
            for (int ch = 0; ch < 2; ++ch) v[k] = std::max (v[k], relative (measured (a[ch], b[ch], fs, settled (n, first, fs))));
        }
        report ("connected at hold with hits and cables, modal, note 78, sweep", v[0], v[1], kMaximum);
    }
    {   // the clip at 11.7 dBFS RMS, the worst of 64
        double a = -400, b = -400;
        for (auto p : settings (64))
        {
            p.model = RingsVoice::kModal; p.note = 72.0f;
            const Buf y = rings (p, 0), clean0 = cleanOf (y, convert (y, 48000, 44100), 44100);
            const float gain = (float) (std::pow (10.0, 11.7 / 20.0) / rmsOf (clean0, (size_t) ((lead + 0.5) * fs)));
            const auto v = verdicts ([gain] (const Buf& in) { return clipped (in, gain); }, y);
            if (v.first > a) { a = v.first; b = v.second; }
        }
        report ("the output clip at 11.7 dBFS RMS, the worst of 64", a, b, kMaximum);
    }
    lead = 0.0;
}
/** The whole registered set with half a second of silence first (the method as amended), the onsets of the same records, and sustained feedback. */
/** ROOM alone (RM-18): Rings, the converter, and ROOM, both channels as the engine feeds them, with 3 s after the sound. The
    registered windows over the sound (silence first; onset; output onset) and what ROOM carries on after it, from 0.5 s after the
    sound to the end. Default drive: Rings at half, ROOM at its default drive; maximum: Rings normalised to -6 dBFS RMS (the most of
    the voice; DISSOLVE's limiter holds it there) with ROOM at its maximum (roomDrive). */
static void roomAlone()
{
    const auto base = settings (16);
    std::vector<RingsVoice::Params> ps;
    for (int model = 0; model < 3; ++model) for (float note : { 41.0f, 60.0f, 72.0f, 90.0f }) for (auto p : base) { p.model = model; p.note = note; ps.push_back (p); }
    const int rates[] = { 44100, 88200, 96000, 192000 };
    Verdict v[4][4][2];      // [window: settled, onset, output onset, carried on][rate][drive]
    std::mutex lock;
    parallel (ps.size() * 4, [&] (size_t k)
    {
        const auto& p = ps[k / 4];
        const int which = (int) (k % 4);
        Buf x = led (signal (which, which == 1 ? 48000 * 4 : 48000 * 2, 48000.0), 48000.0);
        const size_t sound = x.size();
        x.resize (sound + 48000 * 3, 0.0f);
        RingsVoice voice;
        Buf y[2] = { Buf (x.size()), Buf (x.size()) };
        for (size_t i = 0; i < x.size(); ++i) voice.process (x[i], y[0][i], y[1][i], p);
        for (int at = 0; at < 4; ++at)
        {
            const int to = rates[at];
            if (onlyRate != 0 && to != onlyRate) continue;
            Buf real[2], clean[2];
            for (int ch = 0; ch < 2; ++ch) { real[ch] = convert (y[ch], 48000, to); clean[ch] = cleanOf (y[ch], real[ch], to); }
            const size_t first = (size_t) (lead * to), end = (size_t) ((double) sound * to / 48000.0);
            const double rmsNow = std::max (rmsOf (Buf (clean[0].begin(), clean[0].begin() + (long) end), first + (size_t) (0.5 * to)), rmsOf (Buf (clean[1].begin(), clean[1].begin() + (long) end), first + (size_t) (0.5 * to)));
            for (int drive = 0; drive < 2; ++drive)
            {
                const float gain = (float) (drive == 0 ? 0.5 : rmsNow > 1.0e-5 ? std::pow (10.0, -6.0 / 20.0) / rmsNow : 0.5);
                const auto sp = roomControls (drive != 0);
                auto run = [&] (const Buf* in, Buf* out)
                {
                    auto r = std::make_unique<RoomSection>();
                    r->prepare (to);
                    r->set (sp.data());
                    r->snap();
                    for (size_t i = 0; i < in[0].size(); ++i) { float l = gain * in[0][i], q = gain * in[1][i]; r->process (l, q); out[0][i] = l; out[1][i] = q; }
                };
                Buf a[2] = { Buf (real[0].size()), Buf (real[0].size()) }, b[2] = { Buf (clean[0].size()), Buf (clean[0].size()) };
                run (real, a);
                run (clean, b);
                char where[200];
                std::snprintf (where, sizeof where, "%s note %.0f structure %.2f brightness %.2f damping %.2f position %.2f, %s", kModels[p.model], (double) p.note, (double) p.structure, (double) p.brightness, (double) p.damping, (double) p.position, kSignals[which]);
                Case c[4][2];
                for (int ch = 0; ch < 2; ++ch)
                {
                    const Buf ac (a[ch].begin(), a[ch].begin() + (long) end), bc (b[ch].begin(), b[ch].begin() + (long) end);
                    c[0][ch] = measured (ac, bc, to, settled (end, first, to));
                    c[1][ch] = measured (ac, bc, to, onset (first, to));
                    c[2][ch] = outputOnsetCase (ac, bc, to, first).transient;
                    c[3][ch] = measured (a[ch], b[ch], to, { end + (size_t) (0.5 * to), a[ch].size() });
                }
                const std::lock_guard<std::mutex> g (lock);
                for (int w = 0; w < 4; ++w) for (int ch = 0; ch < 2; ++ch) judge (v[w][at][drive], c[w][ch], drive == 0 ? kDefault : kMaximum, std::string (where) + (ch == 0 ? ", left" : ", right"));
            }
        }
    });
    static const char* const kWindows[] = { ", silence first,", ", onset,", ", output onset,", ", what is carried on," };
    for (int w = 0; w < 4; ++w) for (int at = 0; at < 4; ++at)
        for (int drive = 0; drive < 2; ++drive)
        {
            const auto& q = v[w][at][drive];
            char line[700];
            std::snprintf (line, sizeof line, "RP-21%s ROOM alone%s, %.1f kHz, %s drive (limit %.0f): worst %.1f dB; %d of %d cases fail (%d relative, %d near-silent, %d at the floor); worst: %s", kWindows[w], roomLabel (drive != 0), rates[at] / 1000.0,
                           drive == 0 ? "default" : "maximum reachable", drive == 0 ? kDefault : kMaximum, q.worst, q.failed, q.relative + q.absolute + q.floor, q.relative, q.absolute, q.floor, q.where.c_str());
            check (q.failed == 0, line);
        }
}
/** The null control (RQ-15): the same input twice gives the same output, in ROOM alone and in the engine with ROOM on, at each
    ROOM maximum, so that what RP-21 measures through ROOM is the converters' products and nothing of ROOM's own. */
static void roomNull()
{
    for (int d : { 1, 2 })
    {
        roomDrive = d;
        const double fs = 44100.0;
        const Buf x = led (signal (3, 44100 * 2 / 64 * 64, fs), fs);
        Buf out[2][2];
        for (int k = 0; k < 2; ++k)
        {
            auto r = std::make_unique<RoomSection>();
            r->prepare (fs); r->set (roomControls (true).data()); r->snap();
            out[k][0] = out[k][1] = Buf (x.size());
            for (size_t i = 0; i < x.size(); ++i) { float l = x[i], q = 0.7f * x[i]; r->process (l, q); out[k][0][i] = l; out[k][1][i] = q; }
        }
        Case worst { -400, -400 };
        for (int ch = 0; ch < 2; ++ch) { const auto c = measured (out[0][ch], out[1][ch], fs, settled (x.size(), leadSamples (fs), fs)); if (ch == 0 || c.product > worst.product) worst = c; }
        check (worst.product < kFloor && worst.reference > kQuiet, std::string ("RP-21 null control, ROOM alone") + roomNamed() + ", 44.1 kHz, broadcast-like, twice: the output at " + std::to_string (worst.reference) + " dBFS, the difference " + (worst.product < kFloor ? "at the floor" : std::to_string (worst.product) + " dBFS"));
        Long j { 0, 4, 60.0f, settings (64)[0], 3, 44100, 1.0f, true };
        const size_t first = leadSamples (fs), n = x.size();
        Tap t1, t2;
        Buf a[2] = { Buf (n), Buf (n) }, b[2] = { Buf (n), Buf (n) };
        play (longControls (j), x, first, n, false, true, fs, t1, a[0], a[1]);
        play (longControls (j), x, first, n, false, true, fs, t2, b[0], b[1]);
        Case e { -400, -400 };
        for (int ch = 0; ch < 2; ++ch) { const auto c = measured (a[ch], b[ch], fs, settled (n, first, fs)); if (ch == 0 || c.product > e.product) e = c; }
        check (e.product < kFloor && e.reference > kQuiet, std::string ("RP-21 null control, the engine") + roomNamed() + ", 44.1 kHz, broadcast-like, played twice: the output at " + std::to_string (e.reference) + " dBFS, the difference " + (e.product < kFloor ? "at the floor" : std::to_string (e.product) + " dBFS"));
    }
    roomDrive = 0;
}
/** RQ-15 (docs/p1/ROOM.md, RM-18): RP-21's amended method with ROOM in the path. The null control first; then, for each of
    ROOM's maxima, ROOM alone, the connected path as played (half and half; with hits and cables), and the sustained runs, whose
    hold at the stop is measured while it builds up (the sound's second half) and settled (what is carried on after it). */
static void room()
{
    lead = 0.5;
    roomNull();
    auto base = settings (64);
    for (int d : { 1, 2 })
    {
        roomDrive = d;
        std::printf ("RP-21 with ROOM%s\n", roomNamed());
        roomAlone();
        connected (4, 1);
        connected (4, 2);
        std::vector<Long> jobs;
        for (int model = 0; model < 3; ++model) for (float note : { 41.0f, 60.0f, 78.0f }) for (int k = 0; k < 2; ++k) for (int which : { 0, 3, 4 }) for (int rate : { 44100, 88200, 96000, 192000 })
            for (float f : { 0.55f, 1.0f }) if (onlyRate == 0 || rate == onlyRate) jobs.push_back ({ model, 4, note, base[(size_t) k], which, rate, f, f > 0.6f });
        if (d == 2) for (int model = 0; model < 3; ++model) for (int rate : { 44100, 88200, 96000, 192000 }) if (onlyRate == 0 || rate == onlyRate) { Long j { model, 4, 60.0f, base[0], 0, rate, 1.0f, true }; j.sound = 30.0; jobs.push_back (j); }
        parallel (jobs.size(), [&] (size_t k) { longRun (jobs[k]); });
        std::vector<Long> held, rest;
        for (const auto& j : jobs) (j.sound > 6.0 ? held : rest).push_back (j);
        for (bool tail : { false, true }) for (int rate : { 44100, 88200, 96000, 192000 }) for (float f : { 0.55f, 1.0f }) report ("sustained", rest, 4, rate, f, f > 0.6f, tail);
        if (d == 2) for (bool tail : { false, true }) for (int rate : { 44100, 88200, 96000, 192000 }) report ("held for 30 s", held, 4, rate, 1.0f, true, tail);
    }
    roomDrive = 0;
}
/** KORUPT alone, corrected, as the engine runs it (its knobs snapped): its defaults, or its five knobs at 1. */
static Buf koruptOf (const Buf& in, float gain, double fs, bool maximum)
{
    korupt::Channel k;
    k.prepare ((float) fs);
    k.corrections = korupt::Corrections::all();
    if (maximum) k.params.level = k.params.squareMix = k.params.oscillatorMix = k.params.subharmonicMix = k.params.rate = 1.0f;
    k.reset();
    Buf y (in.size());
    for (size_t i = 0; i < in.size(); ++i) y[i] = k.process (gain * in[i]).mixed;
    return y;
}
/** KQ-11 (docs/p1/KORUPT.md): Rings, the converter, and KORUPT alone, one KORUPT on each of Rings' outputs (it has one input and one output), RP-21's
    registered set (isolated()'s: 3 models, notes 41, 60, 72, 90, 64 settings, four signals, four rates) and the amended method's three windows. Default drive:
    Rings at half and KORUPT at its defaults; maximum: Rings normalised to -6 dBFS RMS (the most of the voice, as DISSOLVE's and ROOM's lines) and KORUPT's five
    knobs at 1. Nothing converted reaches KORUPT in P1 (it is on the excitation); P2's patch field may put it after the resonator. `only` >= 0: that one case
    again, its settled window's relative product returned, nothing printed (M4). */
static double koruptAlone (long only = -1, int onlyCh = 0, int onlyAt = 0, int onlyDrive = 0)
{
    const auto base = settings (64);
    std::vector<RingsVoice::Params> ps;
    for (int model = 0; model < 3; ++model) for (float note : { 41.0f, 60.0f, 72.0f, 90.0f }) for (auto p : base) { p.model = model; p.note = note; ps.push_back (p); }
    const int rates[] = { 44100, 88200, 96000, 192000 };
    Verdict v[4][2], edge[4][2], out[4][2];
    struct { double margin = -1.0e9; long k = -1; int ch = 0, at = 0, drive = 0; } worst;
    double onlyResult = -400;
    std::mutex lock;
    parallel (ps.size() * 4, [&] (size_t k)
    {
        if (only >= 0 && (long) k != only) return;
        const auto& p = ps[k / 4];
        const int which = (int) (k % 4);
        const Buf x = led (signal (which, which == 1 ? 48000 * 4 : 48000 * 2, 48000.0), 48000.0);
        const size_t n = x.size();
        RingsVoice voice;
        Buf y[2] = { Buf (n), Buf (n) };
        for (size_t i = 0; i < n; ++i) voice.process (x[i], y[0][i], y[1][i], p);
        for (int at = 0; at < 4; ++at)
            for (int ch = 0; ch < 2; ++ch)
            {
                if (onlyRate != 0 && rates[at] != onlyRate) continue;
                if (only >= 0 && (ch != onlyCh || at != onlyAt)) continue;
                const int to = rates[at];
                const Buf real = convert (y[ch], 48000, to), clean = cleanOf (y[ch], real, to);
                const size_t first = (size_t) (lead * to);
                const double rmsNow = rmsOf (clean, first + (size_t) (0.5 * to));
                for (int drive = 0; drive < 2; ++drive)
                {
                    if (only >= 0 && drive != onlyDrive) continue;
                    const float gain = (float) (drive == 0 ? 0.5 : rmsNow > 1.0e-5 ? std::pow (10.0, -6.0 / 20.0) / rmsNow : 0.5);
                    const Buf a = koruptOf (real, gain, to, drive != 0), b = koruptOf (clean, gain, to, drive != 0);
                    char where[200];
                    std::snprintf (where, sizeof where, "%s note %.0f structure %.2f brightness %.2f damping %.2f position %.2f, %s, %s", kModels[p.model], (double) p.note, (double) p.structure, (double) p.brightness, (double) p.damping, (double) p.position, kSignals[which], ch == 0 ? "left" : "right");
                    const auto c = measured (a, b, to, settled (a.size(), first, to));
                    const std::lock_guard<std::mutex> g (lock);
                    if (only >= 0) { onlyResult = relative (c); continue; }
                    const auto o = measured (a, b, to, onset (first, to));
                    const auto u = outputOnsetCase (a, b, to, first);
                    const double limit = drive == 0 ? kDefault : kMaximum;
                    if (relative (c) - limit > worst.margin) { worst.margin = relative (c) - limit; worst.k = (long) k; worst.ch = ch; worst.at = at; worst.drive = drive; }
                    judge (v[at][drive], c, limit, where);
                    judge (edge[at][drive], o, limit, where);
                    judge (out[at][drive], u.transient, limit, where);
                }
            }
    });
    if (only >= 0) return onlyResult;
    for (int which = 0; which < 3; ++which) for (int at = 0; at < 4; ++at)
        for (int drive = 0; drive < 2; ++drive)
        {
            if (onlyRate != 0 && rates[at] != onlyRate) continue;
            const auto& q = which == 0 ? v[at][drive] : which == 1 ? edge[at][drive] : out[at][drive];
            char line[700];
            std::snprintf (line, sizeof line, "RP-21%s KORUPT alone, %.1f kHz, %s drive (limit %.0f): worst %.1f dB; %d of %d cases fail (%d relative, %d near-silent, %d at the floor); worst: %s", which == 0 ? ", silence first," : which == 1 ? ", onset," : ", output onset,", rates[at] / 1000.0,
                           drive == 0 ? "default (Rings at half, KORUPT at its defaults)" : "maximum reachable (Rings at -6 dBFS RMS, KORUPT's knobs at 1)", drive == 0 ? kDefault : kMaximum, q.worst, q.failed, q.relative + q.absolute + q.floor, q.relative, q.absolute, q.floor, q.where.c_str());
            check (q.failed == 0, line);
        }
    if (onlyRate == 0 && worst.k >= 0)
    {   // M4 on KQ-11's worst case: half a second of silence and a whole one
        const double a = koruptAlone (worst.k, worst.ch, worst.at, worst.drive);
        lead = 1.0;
        const double b = koruptAlone (worst.k, worst.ch, worst.at, worst.drive);
        lead = 0.5;
        const double limit = worst.drive == 0 ? kDefault : kMaximum;
        char line[400];
        std::snprintf (line, sizeof line, "M4 silence of 0.5 and of 1.0 s give the same verdict, KORUPT alone's worst case (%.1f kHz, %s drive, %s): %.1f and %.1f dB (limit %.0f; within 1 dB, or both 30 under it)", rates[worst.at] / 1000.0, worst.drive == 0 ? "default" : "maximum reachable", worst.ch == 0 ? "left" : "right", a, b, limit);
        check (std::abs (a - b) < 1.0 || (a < limit - 30.0 && b < limit - 30.0), line);
    }
    return 0;
}
/** M1 for KORUPT: the same input twice gives the same output, KORUPT alone at both drives and the engine with KORUPT on (and ROOM, as in KQ-12), so that what
    KQ-11 and KQ-12 measure is the converters' products and nothing of KORUPT's own. */
static void koruptNull()
{
    const double fs = 44100.0;
    const Buf x = led (signal (3, 44100 * 2 / 64 * 64, fs), fs);
    for (int drive = 0; drive < 2; ++drive)
    {
        const Buf a = koruptOf (x, 0.5f, fs, drive != 0), b = koruptOf (x, 0.5f, fs, drive != 0);
        const auto c = measured (a, b, fs, settled (x.size(), leadSamples (fs), fs));
        check (c.product < kFloor && c.reference > kQuiet, std::string ("RP-21 null control, KORUPT alone, ") + (drive == 0 ? "its defaults" : "its knobs at 1") + ", 44.1 kHz, broadcast-like, twice: the output at " + std::to_string (c.reference) + " dBFS, the difference " + (c.product < kFloor ? "at the floor" : std::to_string (c.product) + " dBFS"));
    }
    for (int r : { 0, 1 })
    {
        roomDrive = r;
        Long j { 0, 4, 60.0f, settings (64)[0], 3, 44100, 1.0f, true };
        const size_t first = leadSamples (fs), n = x.size();
        Tap t1, t2;
        Buf a[2] = { Buf (n), Buf (n) }, b[2] = { Buf (n), Buf (n) };
        play (longControls (j), x, first, n, false, true, fs, t1, a[0], a[1]);
        play (longControls (j), x, first, n, false, true, fs, t2, b[0], b[1]);
        Case e { -400, -400 };
        for (int ch = 0; ch < 2; ++ch) { const auto c = measured (a[ch], b[ch], fs, settled (n, first, fs)); if (ch == 0 || c.product > e.product) e = c; }
        check (e.product < kFloor && e.reference > kQuiet, std::string ("RP-21 null control, the engine") + roomLabel (true) + ", 44.1 kHz, broadcast-like, played twice: the output at " + std::to_string (e.reference) + " dBFS, the difference " + (e.product < kFloor ? "at the floor" : std::to_string (e.product) + " dBFS"));
    }
    roomDrive = 0;
}
/** KQ-12's sustained runs, as RQ-15's (half and half; 3 models, notes 41, 60, 78, 2 settings, pink, broadcast-like and tuner static, four rates, FEEDBACK 0.55 and
    1.0), and the long ones (after and half and half, FEEDBACK 1.0, 30 s). */
static void koruptSustained()
{
    auto base = settings (64);
    std::vector<Long> jobs, held;
    for (int model = 0; model < 3; ++model) for (float note : { 41.0f, 60.0f, 78.0f }) for (int k = 0; k < 2; ++k) for (int which : { 0, 3, 4 }) for (int rate : { 44100, 88200, 96000, 192000 })
        for (float f : { 0.55f, 1.0f }) if (onlyRate == 0 || rate == onlyRate) jobs.push_back ({ model, 4, note, base[(size_t) k], which, rate, f, f > 0.6f });
    for (int place : { 3, 4 }) for (int model = 0; model < 3; ++model) for (int rate : { 44100, 88200, 96000, 192000 }) if (onlyRate == 0 || rate == onlyRate) { Long j { model, place, 60.0f, base[0], 0, rate, 1.0f, true }; j.sound = 30.0; j.tail = 0.0; held.push_back (j); }
    parallel (jobs.size(), [&] (size_t k) { longRun (jobs[k]); });
    parallel (held.size(), [&] (size_t k) { longRun (held[k]); });
    for (const auto& j : jobs) { ++fedChecked; fedBack += j.fedBack ? 1 : 0; }
    for (const auto& j : held) { ++fedChecked; fedBack += j.fedBack ? 1 : 0; }
    for (bool tail : { false, true }) for (int rate : { 44100, 88200, 96000, 192000 }) for (float f : { 0.55f, 1.0f }) if (onlyRate == 0 || rate == onlyRate) report ("sustained", jobs, 4, rate, f, f > 0.6f, tail);
    for (int place : { 3, 4 }) for (int rate : { 44100, 88200, 96000, 192000 }) if (onlyRate == 0 || rate == onlyRate) report ("held for 30 s", held, place, rate, 1.0f, true, false);
}
/** The drives KORUPT brings to what follows it, written down before any product (KQ-12; RP-21's maximum reachable drive is measured, not assumed). The same
    surveys as RP-21's registered figures: without KORUPT (a control: the registered figures), with it at its defaults, and with its knobs at 1. */
static void koruptLevels()
{
    for (int mode : { 0, 1, 2 })
    {
        koruptMode = mode;
        std::printf ("RP-21's level surveys, KORUPT %s\n", mode == 0 ? "off (the registered figures)" : mode == 1 ? "on at its defaults" : "on, its knobs at 1");
        const auto h = hardestClip();
        const double tails = hardestWithTails (0);
        std::printf ("into the clip at LEVEL 1.0: %.1f dBFS RMS with DISSOLVE nowhere, %.1f anywhere, %.1f with a switch while ringing; the voice into ROOM is 6.0 dB under these (LEVEL 1.0 is a gain of 2)\n", h.first, h.second, tails);
        {
            const auto played = hardestPlayed();
            std::printf ("as played, with hits, COUPLE and cables: %.1f dBFS RMS into the clip with Rings in the path; %.1f with DISSOLVE alone\n", played.first, played.second);
        }
    }
    koruptMode = 0;
}
/** The drives LOOP brings to what follows it (docs/p1/LOOP.md, LQ-12), measured before any product, as koruptLevels(): LOOP not used (the control: the
    registered figures), then playing at its defaults, at DENSITY 1 and with its five knobs at 1; each with KORUPT off, and with KORUPT's knobs at 1. */
static void loopLevels (int only = -1)
{
    for (int korupt : { 0, 2 })
        for (int mode : { 0, 1, 2, 3 })
        {
            if ((korupt != 0 && mode == 0) || (only >= 0 && mode != only)) continue;      // KORUPT's own survey, recorded in docs/p1/KORUPT.md
            loopMode = mode;
            koruptMode = korupt;
            loopPlayed = loopRunsCounted = 0;
            std::printf ("RP-21's level surveys, LOOP %s, KORUPT %s\n", mode == 0 ? "not used (the registered figures)" : mode == 1 ? "playing at its defaults (the plain loop at unity)" : mode == 2 ? "playing, the grains at DENSITY 1 (SIZE 0.5)" : "playing, its five knobs at 1",
                         korupt == 0 ? "off" : "on, its knobs at 1");
            const auto h = hardestClip();
            const double tails = hardestWithTails (0);
            std::printf ("into the clip at LEVEL 1.0: %.1f dBFS RMS with DISSOLVE nowhere, %.1f anywhere, %.1f with a switch while ringing\n", h.first, h.second, tails);
            const auto played = hardestPlayed();
            std::printf ("as played, with hits, COUPLE and cables: %.1f dBFS RMS into the clip with Rings in the path; %.1f with DISSOLVE alone\n", played.first, played.second);
            if (mode != 0) std::printf ("LOOP playing at the end of %d of %d runs\n", loopPlayed.load(), loopRunsCounted.load());
            std::fflush (stdout);
        }
    loopMode = 0;
    koruptMode = 0;
}
// ---- LOOP (docs/p1/LOOP.md, LQ-11 and LQ-12) ------------------------------------------------------------------------------------------------------
static double besselI0 (double x) { double s = 1.0, t = 1.0; for (int k = 1; k < 80; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; }
/** LQ-11(b)'s reference reel: the port's reads through a band-limited interpolator in place of the cubic, with the same splice wraps. A Kaiser-windowed
    sinc (beta 12, 128 taps), its cutoff at the reel's Nyquist times min (1, 1 / |step|), `step` being the read's advance per sample. */
struct SincReel : loop::Reel
{
    static constexpr int kHalf = 64;
    static const std::vector<double>& window()
    {
        static const std::vector<double> w = []
        {
            std::vector<double> t (4098);
            for (size_t i = 0; i < t.size(); ++i) { const double x = std::min (1.0, (double) i / 4096.0); t[i] = besselI0 (12.0 * std::sqrt (1.0 - x * x)) / besselI0 (12.0); }
            return t;
        }();
        return w;
    }
    void readBounded (double position, size_t start, size_t end, float step, float& outL, float& outR) const noexcept
    {
        constexpr double pi = 3.14159265358979323846;
        outL = outR = 0.0f;
        if (used() == 0 || start >= end) return;
        end = std::min (end, used());
        const long length = (long) (end - start);
        const double at = (double) start + loop::wrapRelative (position - (double) start, (double) length);
        const double base = std::floor (at), frac = at - base;
        const double fc = std::min (1.0, 1.0 / std::max (1.0e-9, std::fabs ((double) step)));
        const auto& w = window();
        double sl = 0.0, sr = 0.0;
        for (int k = -kHalf + 1; k <= kHalf; ++k)
        {
            const double t = (double) k - frac, x = std::fabs (t) * 4096.0 / kHalf;
            if (x >= 4096.0) continue;
            const size_t xi = (size_t) x;
            const double h = (t == 0.0 ? fc : std::sin (pi * fc * t) / (pi * t)) * (w[xi] + (x - (double) xi) * (w[xi + 1] - w[xi]));
            long i = ((long) base + k - (long) start) % length;
            if (i < 0) i += length;
            float a, b;
            read (start + (size_t) i, a, b);
            sl += h * a;
            sr += h * b;
        }
        outL = (float) sl;
        outR = (float) sr;
    }
};
struct CubicReel : loop::Reel {};      // the null control's: the cubic put back, through the same machinery as SincReel's
/** M1's inverse (as LP-08's): the SPEED that gives this ratio. */
static float speedFor (double ratio)
{
    const double semis = 12.0 * std::log2 (std::fabs (ratio));
    const double a = semis <= 0.0 ? 0.02 + 0.48 * (semis + 24.0) / 24.0 : 0.5 + 0.5 * semis / 12.0;
    return (float) (ratio > 0.0 ? 0.5 + a / 2.0 : 0.5 - a / 2.0);
}
/** One LOOP alone (corrections on, as the candidate plays): it captures `inL` and `inR` from `from` to their end, then plays from `from` to `size`, silence
    in; before `from` the output is silence. LEVEL is the engine's. In the engine a capture starts after the lead's silence (LQ-12): so here, since at SCAN 1
    and SIZE 1 the grains play the capture's first millisecond (the original's wrap, kept), which would otherwise be the lead's silence. */
template <class L> static void loopPlays (const Buf& inL, const Buf& inR, size_t from, size_t size, const std::array<float, kNumLoopParams>& k, double fs, Buf& outL, Buf& outR)
{
    auto lp = std::make_unique<L>();
    lp->corrections = loop::Corrections::all();
    lp->prepare (fs);
    lp->setSpeed (k[(size_t) kLoopSpeed]); lp->setSize (k[(size_t) kLoopSize]); lp->setDensity (k[(size_t) kLoopDensity]); lp->setScan (k[(size_t) kLoopScan]);
    float l, r;
    lp->capture();
    for (size_t i = from; i < inL.size(); ++i) lp->process (inL[i], inR[i], l, r);
    lp->capture();
    outL.assign (size, 0.0f);
    outR.assign (size, 0.0f);
    for (size_t i = from; i < size; ++i) lp->process (0.0f, 0.0f, outL[i], outR[i]);
}
/** LQ-11(a)'s maximum: LOOP's knobs at 1 but SCAN at 0.25. At SCAN 1 (and 0) the grains replay the capture's first milliseconds, where Rings' output is
    still building up: a levels-only pass before the registration found 2955 of 6144 clean playbacks under -60 dBFS at 44.1 kHz (every impulse case), 14 at
    SCAN 0.25 and 78 at 0.5. In the engine (LQ-12) the capture is the excitation, which sounds from its start: there the knobs stay at 1. */
static constexpr float kAloneScan = 0.25f;
static std::array<float, kNumLoopParams> aloneKnobs (bool maximum) { auto k = loopKnobsOf (maximum ? 3 : 1); if (maximum) k[(size_t) kLoopScan] = kAloneScan; return k; }
static Buf scaled (const Buf& x, float g) { Buf y (x.size()); for (size_t i = 0; i < x.size(); ++i) y[i] = g * x[i]; return y; }
/** LQ-11(a): Rings, the converter and LOOP alone (stereo: both of Rings' outputs), RP-21's registered set (3 models, notes 41, 60, 72, 90, 64 settings, four
    signals, 44.1, 88.2, 96 and 192 kHz) and the amended method's three windows on the playback, which starts at the capture's start. Default drive: Rings at
    half, LOOP at its defaults (the plain loop at unity: its premise, that it plays the captured frames, is counted). Maximum: Rings normalised to -6 dBFS
    RMS, LOOP's five knobs at 1 but SCAN 0.25 (kAloneScan). `only` >= 0: that one case again, its settled window's relative product returned, nothing
    printed (M4). */
static std::atomic<size_t> unityFrames { 0 }, unityDiffer { 0 };
static double loopAlone (long only = -1, int onlyAt = 0, int onlyDrive = 0)
{
    const auto base = settings (64);
    std::vector<RingsVoice::Params> ps;
    for (int model = 0; model < 3; ++model) for (float note : { 41.0f, 60.0f, 72.0f, 90.0f }) for (auto p : base) { p.model = model; p.note = note; ps.push_back (p); }
    const int rates[] = { 44100, 88200, 96000, 192000 };
    Verdict v[4][2], edge[4][2], out[4][2];
    struct { double margin = -1.0e9; long k = -1; int at = 0, drive = 0; } worst;
    double onlyResult = -400;
    std::mutex lock;
    parallel (ps.size() * 4, [&] (size_t k)
    {
        if (only >= 0 && (long) k != only) return;
        const auto& p = ps[k / 4];
        const int which = (int) (k % 4);
        const Buf x = led (signal (which, which == 1 ? 48000 * 4 : 48000 * 2, 48000.0), 48000.0);
        const size_t n = x.size();
        RingsVoice voice;
        Buf y[2] = { Buf (n), Buf (n) };
        for (size_t i = 0; i < n; ++i) voice.process (x[i], y[0][i], y[1][i], p);
        for (int at = 0; at < 4; ++at)
        {
            if (onlyRate != 0 && rates[at] != onlyRate) continue;
            if (only >= 0 && at != onlyAt) continue;
            const int to = rates[at];
            const Buf realL = convert (y[0], 48000, to), realR = convert (y[1], 48000, to), cleanL = cleanOf (y[0], realL, to), cleanR = cleanOf (y[1], realR, to);
            const size_t first = (size_t) (lead * to), m = realL.size();
            const double rmsNow = std::max (rmsOf (cleanL, first + (size_t) (0.5 * to)), rmsOf (cleanR, first + (size_t) (0.5 * to)));
            for (int drive = 0; drive < 2; ++drive)
            {
                if (only >= 0 && drive != onlyDrive) continue;
                const float gain = (float) (drive == 0 ? 0.5 : rmsNow > 1.0e-5 ? std::pow (10.0, -6.0 / 20.0) / rmsNow : 0.5);
                const auto knobs = aloneKnobs (drive != 0);
                const Buf inL = scaled (realL, gain), inR = scaled (realR, gain);
                Buf a[2], b[2];
                loopPlays<loop::Loop> (inL, inR, first, m, knobs, to, a[0], a[1]);
                loopPlays<loop::Loop> (scaled (cleanL, gain), scaled (cleanR, gain), first, m, knobs, to, b[0], b[1]);
                if (drive == 0 && only < 0)      // the plain loop at unity plays the captured frames, away from its seam's fade and the start's
                {
                    const size_t seam = (size_t) std::max (1L, std::lround (0.005 * to));
                    size_t differ = 0;
                    for (size_t i = first + seam; i + seam < m; ++i) differ += (a[0][i] != inL[i]) + (a[1][i] != inR[i]);
                    unityFrames += 2 * (m - first - 2 * seam);
                    unityDiffer += differ;
                }
                char where[200];
                std::snprintf (where, sizeof where, "%s note %.0f structure %.2f brightness %.2f damping %.2f position %.2f, %s", kModels[p.model], (double) p.note, (double) p.structure, (double) p.brightness, (double) p.damping, (double) p.position, kSignals[which]);
                for (int ch = 0; ch < 2; ++ch)
                {
                    const auto c = measured (a[ch], b[ch], to, settled (m, first, to));
                    const std::lock_guard<std::mutex> g (lock);
                    if (only >= 0) { onlyResult = std::max (onlyResult, relative (c)); continue; }
                    const auto o = measured (a[ch], b[ch], to, onset (first, to));
                    const auto u = outputOnsetCase (a[ch], b[ch], to, first);
                    const double limit = drive == 0 ? kDefault : kMaximum;
                    if (relative (c) - limit > worst.margin) { worst.margin = relative (c) - limit; worst.k = (long) k; worst.at = at; worst.drive = drive; }
                    const std::string w = std::string (where) + (ch == 0 ? ", left" : ", right");
                    judge (v[at][drive], c, limit, w);
                    judge (edge[at][drive], o, limit, w);
                    judge (out[at][drive], u.transient, limit, w);
                }
            }
        }
    });
    if (only >= 0) return onlyResult;
    for (int which = 0; which < 3; ++which) for (int at = 0; at < 4; ++at)
        for (int drive = 0; drive < 2; ++drive)
        {
            if (onlyRate != 0 && rates[at] != onlyRate) continue;
            const auto& q = which == 0 ? v[at][drive] : which == 1 ? edge[at][drive] : out[at][drive];
            char line[700];
            std::snprintf (line, sizeof line, "LQ-11(a) RP-21%s LOOP alone, %.1f kHz, %s drive (limit %.0f): worst %.1f dB; %d of %d cases fail (%d relative, %d near-silent, %d at the floor); worst: %s", which == 0 ? ", silence first," : which == 1 ? ", onset," : ", output onset,", rates[at] / 1000.0,
                           drive == 0 ? "default (Rings at half, LOOP at its defaults)" : "maximum reachable (Rings at -6 dBFS RMS, LOOP's knobs at 1, SCAN 0.25)", drive == 0 ? kDefault : kMaximum, q.worst, q.failed, q.relative + q.absolute + q.floor, q.relative, q.absolute, q.floor, q.where.c_str());
            check (q.failed == 0, line);
        }
    char line[300];
    std::snprintf (line, sizeof line, "LQ-11(a)'s premise: at its defaults LOOP plays the captured frames (away from the seam's fade and the start's): %zu of %zu differ", unityDiffer.load(), unityFrames.load());
    check (unityDiffer.load() == 0 && unityFrames.load() > 0, line);
    if (onlyRate == 0 && worst.k >= 0)
    {   // M4 on LQ-11(a)'s worst case: half a second of silence and a whole one
        const double a = loopAlone (worst.k, worst.at, worst.drive);
        lead = 1.0;
        const double b = loopAlone (worst.k, worst.at, worst.drive);
        lead = 0.5;
        const double limit = worst.drive == 0 ? kDefault : kMaximum;
        std::snprintf (line, sizeof line, "M4 silence of 0.5 and of 1.0 s give the same verdict, LOOP alone's worst case (%.1f kHz, %s drive): %.1f and %.1f dB (limit %.0f; within 1 dB, or both 30 under it)", rates[worst.at] / 1000.0, worst.drive == 0 ? "default" : "maximum reachable", a, b, limit);
        check (std::abs (a - b) < 1.0 || (a < limit - 30.0 && b < limit - 30.0), line);
    }
    return 0;
}
/** Before LQ-11(a) is registered: the level of its clean playback in the settled window, at both drives, at 44.1 kHz, and how many cases are under -60 dBFS
    (the method's near-silent). No product is computed. */
static void loopAloneLevels (float scan)
{
    const auto base = settings (64);
    std::vector<RingsVoice::Params> ps;
    for (int model = 0; model < 3; ++model) for (float note : { 41.0f, 60.0f, 72.0f, 90.0f }) for (auto p : base) { p.model = model; p.note = note; ps.push_back (p); }
    std::atomic<int> quiet[2][4] {}, all[2][4] {};
    std::mutex lock;
    std::vector<double> levels[2];
    parallel (ps.size() * 4, [&] (size_t k)
    {
        const auto& p = ps[k / 4];
        const int which = (int) (k % 4), to = 44100;
        const Buf x = led (signal (which, which == 1 ? 48000 * 4 : 48000 * 2, 48000.0), 48000.0);
        const size_t n = x.size();
        RingsVoice voice;
        Buf y[2] = { Buf (n), Buf (n) };
        for (size_t i = 0; i < n; ++i) voice.process (x[i], y[0][i], y[1][i], p);
        const Buf realL = convert (y[0], 48000, to), realR = convert (y[1], 48000, to), cleanL = cleanOf (y[0], realL, to), cleanR = cleanOf (y[1], realR, to);
        const size_t first = (size_t) (lead * to), m = realL.size();
        const double rmsNow = std::max (rmsOf (cleanL, first + (size_t) (0.5 * to)), rmsOf (cleanR, first + (size_t) (0.5 * to)));
        for (int drive = 0; drive < 2; ++drive)
        {
            const float gain = (float) (drive == 0 ? 0.5 : rmsNow > 1.0e-5 ? std::pow (10.0, -6.0 / 20.0) / rmsNow : 0.5);
            Buf b[2];
            auto knobs = aloneKnobs (drive != 0);
            if (drive != 0) knobs[(size_t) kLoopScan] = scan;
            loopPlays<loop::Loop> (scaled (cleanL, gain), scaled (cleanR, gain), first, m, knobs, to, b[0], b[1]);
            const auto w = settled (m, first, to);
            for (int ch = 0; ch < 2; ++ch)
            {
                double e = 0.0;
                for (size_t i = w.from; i < w.to; ++i) e += (double) b[ch][i] * b[ch][i];
                const double level = db (std::sqrt (e / (double) std::max<size_t> (1, w.to - w.from)));
                ++all[drive][which];
                if (level < kQuiet) ++quiet[drive][which];
                const std::lock_guard<std::mutex> g (lock);
                levels[drive].push_back (level);
            }
        }
    });
    for (int drive = 0; drive < 2; ++drive)
    {
        auto& v = levels[drive];
        std::sort (v.begin(), v.end());
        std::printf ("LQ-11(a)'s clean playback, 44.1 kHz, %s: median %.1f dBFS RMS, lowest %.1f, 10th percentile %.1f; under -60 dBFS:", drive == 0 ? "default drive (LOOP at its defaults)" : "maximum reachable (LOOP's knobs at 1, SCAN as given)", v[v.size() / 2], v.front(), v[v.size() / 10]);
        for (int which = 0; which < 4; ++which) std::printf (" %s %d of %d;", kSignals[which], quiet[drive][which].load(), all[drive][which].load());
        std::printf ("\n");
    }
}
/** LQ-11(b)'s settings: the plain loop at x2, x0.5, the slowest outside the dead zone and x-2 (LOOP's defaults otherwise; limit -90); the grains at DENSITY 1
    (SIZE 0.5, unity: random pitches x1 to x2), which §4 registered as the maximum reachable drive (limit -80); and LOOP's five knobs at 1 (limit -80). */
struct Varispeed { const char* name; std::array<float, kNumLoopParams> k; double ratio; bool maximum; };
static std::vector<Varispeed> varispeeds()
{
    auto plain = [] (double ratio) { auto k = loopDefaults(); k[(size_t) kLoopSpeed] = speedFor (ratio); return k; };
    return { { "the plain loop at x2", plain (2.0), 2.0, false }, { "the plain loop at x0.5", plain (0.5), 0.5, false },
             { "the plain loop at x0.2516 (-23.9 semitones, the slowest outside the dead zone)", plain (std::pow (2.0, -23.9 / 12.0)), std::pow (2.0, -23.9 / 12.0), false },
             { "the plain loop at x-2", plain (-2.0), -2.0, false }, { "the grains at DENSITY 1 (SIZE 0.5, unity, random pitches x1 to x2)", loopKnobsOf (2), 0.0, true },
             { "LOOP's five knobs at 1 (the grains at x2, random pitches x1 to x2)", loopKnobsOf (3), 0.0, true } };
}
/** LQ-11(b)'s fixture, band-limited as a whole (and so across the loop's wrap: the band limit is circular) to 20 Hz .. min (18 kHz, 0.4 fs), below the
    reference's own transition band. The plain loop's: 1 s of silence, 2 s of pink noise or the broadcast-like signal, 1 s of silence. The grains': 4 s of it,
    since they play from the capture's start (at SCAN 1 and SIZE 1, its first millisecond: the original's wrap). */
static Buf varispeedFixture (int which, double fs, bool grains)
{
    const size_t s = (size_t) fs;
    const Buf sound = which == 0 ? pink ((grains ? 4 : 2) * s, 71) : broadcastLike ((grains ? 4 : 2) * s, 101);
    Buf x (grains ? 0 : s, 0.0f);
    x.insert (x.end(), sound.begin(), sound.end());
    if (! grains) x.resize (x.size() + s, 0.0f);
    return onlyBand (x, fs, 20.0, std::min (18000.0, 0.4 * fs));
}
static size_t varispeedLength (const Varispeed& v, double fs) { return v.ratio == 0.0 ? (size_t) (4.0 * fs) : (size_t) (std::min (10.0, 4.0 / std::fabs (v.ratio)) * fs); }
/** LQ-11(b)'s null control: the reference's machinery with the cubic put back plays the port's output, sample for sample, in every case. */
static void varispeedNull()
{
    const auto vs = varispeeds();
    std::atomic<size_t> differ { 0 }, total { 0 };
    parallel (vs.size() * 2 * 4, [&] (size_t k)
    {
        const int rates[] = { 44100, 48000, 96000, 192000 };
        const auto& v = vs[k / 8];
        const int which = (int) ((k / 4) % 2), to = rates[k % 4];
        if (onlyRate != 0 && to != onlyRate) return;
        const Buf x = varispeedFixture (which, to, v.ratio == 0.0);
        const size_t n = varispeedLength (v, to);
        Buf a[2], b[2];
        loopPlays<loop::Loop> (x, x, 0, n, v.k, to, a[0], a[1]);
        loopPlays<loop::LoopT<CubicReel>> (x, x, 0, n, v.k, to, b[0], b[1]);
        size_t d = 0;
        for (int ch = 0; ch < 2; ++ch) for (size_t i = 0; i < n; ++i) d += a[ch][i] != b[ch][i];
        differ += d;
        total += 2 * n;
    });
    char line[300];
    std::snprintf (line, sizeof line, "LQ-11(b)'s null control: the reference's machinery with the cubic put back plays the port's output in every case: %zu of %zu samples differ", differ.load(), total.load());
    check (differ.load() == 0 && total.load() > 0, line);
    // the reference itself (its positions, wraps and kernel): at x1 and x-1 the plain loop reads whole frames, where the sinc is the sample, through the seam
    for (int to : { 44100, 48000, 96000, 192000 })
        for (double ratio : { 1.0, -1.0 })
        {
            if (onlyRate != 0 && to != onlyRate) continue;
            const Buf x = varispeedFixture (1, to, true);
            const size_t n = (size_t) (6.0 * to);
            auto k = loopDefaults();
            k[(size_t) kLoopSpeed] = speedFor (ratio);
            Buf a[2], b[2];
            loopPlays<loop::Loop> (x, x, 0, n, k, to, a[0], a[1]);
            loopPlays<loop::LoopT<SincReel>> (x, x, 0, n, k, to, b[0], b[1]);
            Case e { -400, -400 };
            for (int ch = 0; ch < 2; ++ch) { const auto c = measured (a[ch], b[ch], to, Window { 0, n }); if (ch == 0 || c.product > e.product) e = c; }
            std::snprintf (line, sizeof line, "LQ-11(b)'s reference at x%.0f, the plain loop through its seam, %.1f kHz: the port's output at %.1f dBFS, the difference %s", ratio, to / 1000.0, e.reference, e.product < kFloor ? "at the floor" : (std::to_string (e.product) + " dBFS").c_str());
            check (e.product < kFloor && e.reference > kQuiet, line);
        }
}
/** LQ-11(b): LOOP's own varispeed against the same port reading through SincReel (everything else identical), on the band-limited fixture; the plain loop's
    onset (its silence ends at 1 s / |ratio| into the playback, either way) and its sustain apart; the grains', sustain only (from 1 s). */
static void loopVarispeed()
{
    const auto vs = varispeeds();
    const int rates[] = { 44100, 48000, 96000, 192000 };
    std::vector<Verdict> sustain (vs.size() * 4), edge (vs.size() * 4);
    std::mutex lock;
    parallel (vs.size() * 2 * 4, [&] (size_t k)
    {
        const auto& v = vs[k / 8];
        const int which = (int) ((k / 4) % 2), at = (int) (k % 4), to = rates[at];
        if (onlyRate != 0 && to != onlyRate) return;
        const Buf x = varispeedFixture (which, to, v.ratio == 0.0);
        const size_t n = varispeedLength (v, to);
        Buf a[2], b[2];
        loopPlays<loop::Loop> (x, x, 0, n, v.k, to, a[0], a[1]);
        loopPlays<loop::LoopT<SincReel>> (x, x, 0, n, v.k, to, b[0], b[1]);
        const size_t first = v.ratio == 0.0 ? (size_t) to : (size_t) ((double) to / std::fabs (v.ratio));
        const double limit = v.maximum ? kMaximum : kDefault;
        for (int ch = 0; ch < 2; ++ch)
        {
            const std::string w = std::string (which == 0 ? "pink" : "broadcast-like") + (ch == 0 ? ", left" : ", right");
            const auto c = measured (a[ch], b[ch], to, v.ratio == 0.0 ? Window { first, n } : settled (n, first, to));
            const auto o = v.ratio == 0.0 ? Case { -400, -400 } : measured (a[ch], b[ch], to, onset (first, to));
            const std::lock_guard<std::mutex> g (lock);
            judge (sustain[(k / 8) * 4 + (size_t) at], c, limit, w);
            if (v.ratio != 0.0) judge (edge[(k / 8) * 4 + (size_t) at], o, limit, w);
        }
    });
    for (size_t i = 0; i < vs.size(); ++i)
        for (int at = 0; at < 4; ++at)
            for (int part = 0; part < (vs[i].ratio == 0.0 ? 1 : 2); ++part)
            {
                if (onlyRate != 0 && rates[at] != onlyRate) continue;
                const auto& q = part == 0 ? sustain[i * 4 + (size_t) at] : edge[i * 4 + (size_t) at];
                char line[600];
                std::snprintf (line, sizeof line, "LQ-11(b) LOOP's varispeed against a band-limited interpolator, %s, %s, %.1f kHz (limit %.0f): worst %.1f dB; %d of %d cases fail; worst: %s", vs[i].name, part == 0 ? "sustain" : "onset", rates[at] / 1000.0,
                               vs[i].maximum ? kMaximum : kDefault, q.worst, q.failed, q.relative + q.absolute + q.floor, q.where.c_str());
                check (q.failed == 0, line);
            }
}
/** M1 for LOOP: the same input twice gives the same output, LOOP alone at both drives and the engine with LOOP playing (and with ROOM and KORUPT on, LQ-12's
    second pass), so that what LQ-11 and LQ-12 measure is the converters' and the interpolation's products and nothing of LOOP's own. */
static void loopNull()
{
    const double fs = 44100.0;
    const Buf x = led (signal (3, 44100 * 2 / 64 * 64, fs), fs);
    for (int drive = 0; drive < 2; ++drive)
    {
        Buf a[2], b[2];
        loopPlays<loop::Loop> (x, x, leadSamples (fs), x.size(), aloneKnobs (drive != 0), fs, a[0], a[1]);
        loopPlays<loop::Loop> (x, x, leadSamples (fs), x.size(), aloneKnobs (drive != 0), fs, b[0], b[1]);
        Case e { -400, -400 };
        for (int ch = 0; ch < 2; ++ch) { const auto c = measured (a[ch], b[ch], fs, settled (x.size(), leadSamples (fs), fs)); if (ch == 0 || c.product > e.product) e = c; }
        check (e.product < kFloor && e.reference > kQuiet, std::string ("RP-21 null control, LOOP alone, ") + (drive == 0 ? "its defaults" : "its knobs at 1, SCAN 0.25") + ", 44.1 kHz, broadcast-like, twice: the output at " + std::to_string (e.reference) + " dBFS, the difference " + (e.product < kFloor ? "at the floor" : std::to_string (e.product) + " dBFS"));
    }
    for (int r : { 0, 1 })
    {
        roomDrive = r;
        koruptMode = r;
        Long j { 0, 4, 60.0f, settings (64)[0], 3, 44100, 1.0f, true };
        const size_t first = leadSamples (fs), n = x.size();
        Tap t1, t2;
        Buf a[2] = { Buf (n), Buf (n) }, b[2] = { Buf (n), Buf (n) };
        play (longControls (j), x, first, n, false, true, fs, t1, a[0], a[1]);
        play (longControls (j), x, first, n, false, true, fs, t2, b[0], b[1]);
        Case e { -400, -400 };
        for (int ch = 0; ch < 2; ++ch) { const auto c = measured (a[ch], b[ch], fs, settled (n, first, fs)); if (ch == 0 || c.product > e.product) e = c; }
        check (e.product < kFloor && e.reference > kQuiet, std::string ("RP-21 null control, the engine with LOOP playing, its knobs at 1") + (r == 0 ? "" : ", ROOM and KORUPT on") + ", 44.1 kHz, broadcast-like, played twice: the output at " + std::to_string (e.reference) + " dBFS, the difference " + (e.product < kFloor ? "at the floor" : std::to_string (e.product) + " dBFS"));
    }
    roomDrive = 0;
    koruptMode = 0;
}
/** LQ-11 and LQ-12 (docs/p1/LOOP.md): RP-21's amended method with LOOP in the path, as registered there before any run. */
static void loopGate()
{
    lead = 0.5;
    loopMode = 1;
    std::printf ("RP-21 with LOOP: null controls (M1, and LQ-11(b)'s)\n");
    loopNull();
    varispeedNull();
    std::printf ("RP-21 with LOOP: LQ-11(a), LOOP alone, fed Rings' converted output\n");
    loopAlone();
    std::printf ("RP-21 with LOOP: LQ-11(b), LOOP's own varispeed\n");
    loopVarispeed();
    connectedWorst = {};
    for (int pass : { 0, 1 })
    {
        roomDrive = pass;
        koruptMode = pass;
        std::printf ("RP-21 with LOOP: LQ-12, connected, LOOP playing a capture of the excitation beside it%s\n", pass == 0 ? ", ROOM and KORUPT off" : ", ROOM and KORUPT on (each at its default drive, and at the maximum: ROOM's longest decays below the stop, KORUPT's knobs at 1)");
        fedBack = fedChecked = 0;
        loopPlayed = loopRunsCounted = 0;
        for (int place : { 0, 4 }) for (int played : { 1, 2 }) connected (place, played);
        if (pass == 0) koruptSustained();
        char line[300];
        std::snprintf (line, sizeof line, "LQ-12, %s: LOOP is playing at the end of every run: %d of %d", pass == 0 ? "ROOM and KORUPT off" : "ROOM and KORUPT on", loopPlayed.load(), loopRunsCounted.load());
        check (loopPlayed.load() == loopRunsCounted.load() && loopRunsCounted.load() > 0, line);
        std::snprintf (line, sizeof line, "LQ-12's premise, %s: Rings' own output is the same in each run and its reference (the products enter after LOOP): differs in %d of %d", pass == 0 ? "ROOM and KORUPT off" : "ROOM and KORUPT on", fedBack, fedChecked);
        check (fedBack == 0 && fedChecked > 0, line);
    }
    roomDrive = 0;
    koruptMode = 0;
    std::printf ("RP-21 with LOOP: LQ-12, the output clip at the drives LOOP brings\n");
    isolated ("output clip at LOOP's maximum (10.4 dBFS RMS)", false, 0.25, 10.4);
    isolated ("output clip at DISSOLVE alone's level with LOOP and KORUPT (16.5 dBFS RMS)", false, 0.25, 16.5);
    if (onlyRate == 0 && connectedWorst.job >= 0)
    {   // M4 on LQ-12's worst connected case: half a second of silence and a whole one, in both passes
        const auto w = connectedWorst;
        const int rates[] = { 44100, 48000, 88200, 96000, 192000 };
        for (int r : { 0, 1 })
        {
            roomDrive = r;
            koruptMode = r;
            onlyJob = w.job; onlyRate = rates[w.at];
            lead = 0.5; connected (w.place, w.played); const double a = onlyRelative[w.drive];
            lead = 1.0; connected (w.place, w.played); const double b = onlyRelative[w.drive];
            onlyJob = -1; onlyRate = 0; lead = 0.5;
            const double limit = w.drive == 0 ? kDefault : kMaximum;
            char line[400];
            std::snprintf (line, sizeof line, "M4 silence of 0.5 and of 1.0 s give the same verdict, LQ-12's worst connected case (DISSOLVE %d, %s, %.1f kHz, %s drive, ROOM and KORUPT %s): %.1f and %.1f dB (limit %.0f; within 1 dB, or both 30 under it)", w.place, w.played == 2 ? "as played, hits and cables" : "as played",
                           rates[w.at] / 1000.0, w.drive == 0 ? "default" : "maximum reachable", r == 0 ? "off" : "on", a, b, limit);
            check (std::abs (a - b) < 1.0 || (a < limit - 30.0 && b < limit - 30.0), line);
        }
    }
    roomDrive = 0;
    koruptMode = 0;
    loopMode = 0;
}
/** KQ-11 and KQ-12 (docs/p1/KORUPT.md): RP-21's amended method with KORUPT in the path, as registered there before any run. */
static void koruptGate()
{
    lead = 0.5;
    koruptMode = 1;
    std::printf ("RP-21 with KORUPT: null controls (M1)\n");
    koruptNull();
    std::printf ("RP-21 with KORUPT: KQ-11, KORUPT alone\n");
    koruptAlone();
    connectedWorst = {};
    for (int r : { 0, 1 })
    {
        roomDrive = r;
        std::printf ("RP-21 with KORUPT: KQ-12, connected, ROOM %s\n", r == 0 ? "off" : "on (its default drive, and its longest decays below the stop)");
        fedBack = fedChecked = 0;
        for (int place : { 0, 4 }) for (int played : { 1, 2 }) connected (place, played);
        koruptSustained();
        char line[300];
        std::snprintf (line, sizeof line, "KQ-12's premise, ROOM %s: Rings' own output is the same in each run and its reference (the products enter after KORUPT): differs in %d of %d", r == 0 ? "off" : "on", fedBack, fedChecked);
        check (fedBack == 0, line);
    }
    roomDrive = 0;
    // the drives KORUPT brings to the output clip, above RP-21's registered figures (koruptLevels(), recorded in docs/p1/KORUPT.md before any product): the
    // registered isolated set at them. The second, as the registered 11.7 line: production in level, synthetic in signal (DISSOLVE alone: nothing is converted)
    std::printf ("RP-21 with KORUPT: KQ-12, the output clip at the drives KORUPT brings\n");
    isolated ("output clip at KORUPT's maximum (8.2 dBFS RMS)", false, 0.25, 8.2);
    isolated ("output clip at DISSOLVE alone's level with KORUPT (16.4 dBFS RMS)", false, 0.25, 16.4);
    if (onlyRate == 0 && connectedWorst.job >= 0)
    {   // M4 on KQ-12's worst connected case: half a second of silence and a whole one
        const auto w = connectedWorst;
        const int rates[] = { 44100, 48000, 88200, 96000, 192000 };
        for (int r : { 0, 1 })      // the worst case, with ROOM off and on
        {
            roomDrive = r;
            onlyJob = w.job; onlyRate = rates[w.at];
            lead = 0.5; connected (w.place, w.played); const double a = onlyRelative[w.drive];
            lead = 1.0; connected (w.place, w.played); const double b = onlyRelative[w.drive];
            onlyJob = -1; onlyRate = 0; lead = 0.5;
            const double limit = w.drive == 0 ? kDefault : kMaximum;
            char line[400];
            std::snprintf (line, sizeof line, "M4 silence of 0.5 and of 1.0 s give the same verdict, KQ-12's worst connected case (DISSOLVE %d, %s, %.1f kHz, %s drive, ROOM %s): %.1f and %.1f dB (limit %.0f; within 1 dB, or both 30 under it)", w.place, w.played == 2 ? "as played, hits and cables" : "as played",
                           rates[w.at] / 1000.0, w.drive == 0 ? "default" : "maximum reachable", r == 0 ? "off" : "on", a, b, limit);
            check (std::abs (a - b) < 1.0 || (a < limit - 30.0 && b < limit - 30.0), line);
        }
    }
    roomDrive = 0;
    koruptMode = 0;
}
static void amended()
{
    method();
    lead = 0.5;
    all();
    sustained();
}
} // namespace rp21gate

int main (int argc, char** argv)
{
    if (argc > 1 && std::string (argv[1]) == "--rp05") { alignment(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }      // RP-05 alone (A57)
    if (argc > 1 && std::string (argv[1]) == "--rp21-gate") { rp21gate::all(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-onset") { rp21gate::onsetControls(); rp21gate::boundaryMatched(); rp21gate::lead = 0.5; rp21gate::all(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-revised-controls") { rp21gate::onsetControls(); rp21gate::boundaryMatched(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-method") { rp21gate::method(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-sustained") { rp21gate::lead = 0.5; rp21gate::sustained(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-room-pilot") { rp21gate::onlyRate = 44100; rp21gate::room(); std::printf ("PILOT, 44.1 kHz only: for the run's cost, not a result\n"); return 0; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-korupt-levels") { rp21gate::koruptLevels(); return 0; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-loop-levels") { rp21gate::loopLevels (argc > 2 ? std::atoi (argv[2]) : -1); return 0; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-loop-alone-levels") { loopMode = 1; rp21gate::lead = 0.5; rp21gate::loopAloneLevels (argc > 2 ? (float) std::atof (argv[2]) : rp21gate::kAloneScan); return 0; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-loop-null") { loopMode = 1; rp21gate::lead = 0.5; rp21gate::loopNull(); rp21gate::varispeedNull(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-loop-pilot") { rp21gate::onlyRate = 44100; rp21gate::loopGate(); std::printf ("PILOT, 44.1 kHz only: for the run's cost, not a result\n"); return 0; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-loop") { rp21gate::method(); rp21gate::loopGate(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-korupt-pilot") { rp21gate::onlyRate = 44100; rp21gate::koruptGate(); std::printf ("PILOT, 44.1 kHz only: for the run's cost, not a result\n"); return 0; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-korupt") { rp21gate::method(); rp21gate::koruptGate(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-room") { rp21gate::room(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--rp21-amended") { rp21gate::amended(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--rp21") { filterFigures(); clipLevels(); const auto h = hardestClip(); rp21 (h.first, h.second); return 0; }
    if (argc > 1 && std::string (argv[1]) == "--like-new") { likeNew(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--quiet") { quiet(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--hostile") { hostile(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--upstream") { upstreamParity(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--levels") { dissolveLevels(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--production") { production(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--strike") { strum(); strike(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--feedback-drift") { feedbackDrift (false); feedbackDrift (true); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--centre") { centre(); balance(); denseCentre(); centreInMotion(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--destinations") { destinations(); std::printf ("%d checks, %d failed\n", checks, failures); return failures == 0 ? 0 : 1; }
    if (argc > 1 && std::string (argv[1]) == "--output-stage") { outputStage (false); outputStage (true); return 0; }
    if (argc > 1 && std::string (argv[1]) == "--original-criterion") { originalCriterion(); return 0; }
    randomState();
    upstreamParity();
    rateParity();
    ultrasonic();
    blockInvariance();
    alignment();
    controlTiming();
    modelSwitching (0, 0);
    modelSwitching (Controls::kPlayedStrum, Controls::kPlayedStereo);
    production();
    likeNew();
    strum();
    strike();
    feedbackDrift (false);
    feedbackDrift (true);
    centre();
    centreInMotion();
    destinations();
    balance();
    dissolveLevels();
    quiet();
    hostile();
    cost();
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// MIC's audio through its own helper (docs/p2/MIC-INPUT.md): the ring and the reader, MI-01 to MI-04, as registered in section 3
// before the code. No audio device: the two clocks are simulated. ctest: wildband_mic_tests. MI-03b (section 5) is reported, not judged.
#include "../src/MicInput.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include <pthread.h>

using namespace wildband;

static int checks = 0, failures = 0;
static void check (bool ok, const std::string& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.c_str()); }
static std::string num (double x, int d) { char b[64]; std::snprintf (b, sizeof b, "%.*f", d, x); return b; }

// ---- allocation on a watched thread (malloc_logger, as in KoruptIntegrationTests.cpp)
using MallocLogger = void (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
extern "C" MallocLogger* malloc_logger;
static std::atomic<int> allocs { 0 };
static pthread_t watched;
static void countAllocs (uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) { if ((type & 2) != 0 && pthread_equal (pthread_self(), watched)) ++allocs; }

static const double kRates[] = { 44100.0, 48000.0, 96000.0 };
static constexpr double kPi = 3.14159265358979323846;
static double hostNow() { return std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count(); }

/** The two clocks, simulated on one thread. The writer runs at `fsIn` times (1 + `ppm` / 10^6) in real time, its tone sampled at
    that true rate (a real tone at `hz`); the reader at exactly `fsOut`. Callbacks interleave by their real times. `stopAt`: the
    writer's last callback (seconds); `out` receives the reader's left channel. */
struct Sim
{
    double fsIn, fsOut, ppm, hz = 997.0, amp = 0.5;
    int blockIn, blockOut;
    double stopAt = 1.0e30;
    double jitter = 0.0;      // seconds (standard deviation): white noise on the clock both sides read, not on the callbacks' times
    double offset = 0.0;      // seconds: the reader's stamps this much later than the writer's (an output buffer's time against an input buffer's)
};
struct SimResult
{
    std::vector<float> out;
    std::vector<double> fillAt;      // per reader callback: its time, then fill over target
    std::vector<double> fillRatio;
    double stoppedAt = -1.0, dryAt = -1.0;      // the writer's last callback; the ring dry (from the ring's counters)
    double stoppedSaidAt = -1.0;                // the reader's status first reads stopped
    uint64_t primes = 0, reprimes = 0, underruns = 0;
};
static SimResult simulate (const Sim& s, double seconds)
{
    SimResult res;
    auto owned = std::make_unique<MicRing>();
    MicRing& ring = *owned;
    MicReader reader;
    reader.prepare (&ring, s.fsIn, s.fsOut, s.blockOut);
    const double trueIn = s.fsIn * (1.0 + s.ppm * 1.0e-6);
    std::vector<float> wl ((size_t) s.blockIn), wr ((size_t) s.blockIn), l ((size_t) s.blockOut), r ((size_t) s.blockOut);
    uint64_t made = 0;
    int64_t outs = 0;
    res.out.reserve ((size_t) (seconds * s.fsOut) + (size_t) s.blockOut);
    double tw = 0.0, tr = 0.0;
    bool writing = true;
    std::mt19937 rng (13);
    std::normal_distribution<double> noise (0.0, s.jitter);
    auto read = [&] (double t) { return s.jitter > 0.0 ? t + noise (rng) : t; };
    while (tr < seconds)
    {
        if (writing && tw <= tr)
        {
            if (tw > s.stopAt)
            {      // the ring runs dry when the reader, consuming at the writer's true rate, reaches the last frame
                // what the ring still holds (its own counters), less the window the reader keeps behind its position (the filter's
                // half length, a design constant), consumed at the writer's true rate
                writing = false;
                res.stoppedAt = tw;
                const double kept = std::ceil (Resampler<2>::kHalf * std::max (1.0, s.fsIn / s.fsOut)) - 1.0;
                res.dryAt = tr + ((double) (ring.written.load() - ring.read.load()) - kept) / trueIn;
                continue;
            }
            for (int i = 0; i < s.blockIn; ++i)
            {
                const double t = (double) made++ / trueIn;
                wl[(size_t) i] = (float) (s.amp * std::sin (2.0 * kPi * s.hz * t));
                wr[(size_t) i] = -wl[(size_t) i];
            }
            ring.write (wl.data(), wr.data(), (uint32_t) s.blockIn, (uint32_t) s.fsIn, read (tw));
            tw += s.blockIn / trueIn;
            continue;
        }
        reader.process (l.data(), r.data(), s.blockOut, read (tr) + s.offset);
        res.out.insert (res.out.end(), l.begin(), l.end());
        res.fillAt.push_back (tr);
        res.fillRatio.push_back (reader.target() > 0 ? reader.fill() / reader.target() : 0.0);
        if (! writing && res.stoppedSaidAt < 0 && reader.writerStopped()) res.stoppedSaidAt = tr;
        outs += s.blockOut;
        tr = (double) outs / s.fsOut;
    }
    res.primes = reader.primes();
    res.reprimes = reader.reprimes();
    res.underruns = reader.underruns();
    return res;
}

/** MI-03's measure: the energy within 24 bins of the tone over everything else from 20 Hz to 20 kHz, in dB (a Kaiser window, beta 24). */
static double cleanliness (const float* y, size_t n, double fs, double hz)
{
    std::vector<std::complex<double>> x (n);
    auto bessel = [] (double v) { double sum = 1.0, t = 1.0; for (int k = 1; k < 200; ++k) { t *= (v / (2.0 * k)) * (v / (2.0 * k)); sum += t; if (t < 1.0e-20 * sum) break; } return sum; };
    const double beta = 24.0, norm = bessel (beta);
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 2.0 * (double) i / (double) (n - 1) - 1.0;
        x[i] = y[i] * bessel (beta * std::sqrt (std::max (0.0, 1.0 - w * w))) / norm;
    }
    for (size_t i = 1, j = 0; i < n; ++i)      // radix-2, in place
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (x[i], x[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const std::complex<double> wl = std::polar (1.0, -2.0 * kPi / (double) len);
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w = 1.0;
            for (size_t k = 0; k < len / 2; ++k, w *= wl)
            {
                const auto u = x[i + k], v = x[i + k + len / 2] * w;
                x[i + k] = u + v;
                x[i + k + len / 2] = u - v;
            }
        }
    }
    double tone = 0.0, rest = 0.0;
    for (size_t k = 1; k < n / 2; ++k)
    {
        const double f = (double) k * fs / (double) n, p = std::norm (x[k]);
        if (std::abs (f - hz) <= 24.0 * fs / (double) n) tone += p;
        else if (f >= 20.0 && f <= 20000.0) rest += p;
    }
    return 10.0 * std::log10 (tone / std::max (rest, 1.0e-300));
}

/** The tone's frequency over a stretch, from its zero crossings upward (interpolated), in Hz. */
static double frequency (const std::vector<float>& y, size_t from, size_t to, double fs)
{
    double first = -1.0, last = -1.0;
    int64_t crossings = -1;
    for (size_t i = from + 1; i < to; ++i)
        if (y[i - 1] < 0.0f && y[i] >= 0.0f)
        {
            const double at = (double) (i - 1) + (double) y[i - 1] / ((double) y[i - 1] - (double) y[i]);
            if (first < 0) first = at;
            last = at;
            ++crossings;
        }
    return crossings > 0 ? (double) crossings * fs / (last - first) : 0.0;
}

/** MI-01: the ring, one writer thread and one reader thread, random block sizes; then the reader's processing on its thread. */
static void mi01()
{
    std::printf ("MI-01 the ring: single writer, single reader, bounded; no allocation, lock or system call on the reader's side\n");
    constexpr uint64_t kTotal = 10000000;      // 10^7 frames; each frame's value its index (exact in a float below 2^24)
    auto ring = std::make_unique<MicRing>();
    std::atomic<bool> writerDone { false };
    std::thread writer ([&] {
        std::mt19937 rng (7);
        std::vector<float> l (1024), r (1024);
        uint64_t k = 0;
        while (k < kTotal)
        {
            const uint32_t n = (uint32_t) std::min<uint64_t> (1 + rng() % 1024, kTotal - k);
            for (uint32_t i = 0; i < n; ++i) { l[i] = (float) (k + i); r[i] = -(float) (k + i); }
            ring->write (l.data(), r.data(), n, 48000, hostNow());
            k += n;
            if (rng() % 8 == 0) std::this_thread::yield();
        }
        writerDone = true;
    });
    uint64_t got = 0, outOfOrder = 0, mismatched = 0, gaps = 0;
    int64_t expected = 0;
    int readerAllocs = 0;
    std::thread reader ([&] {
        watched = pthread_self();
        allocs = 0;
        malloc_logger = countAllocs;
        std::mt19937 rng (11);
        uint64_t at = 0;
        for (;;)
        {
            const bool done = writerDone.load();
            const uint64_t end = ring->end();
            const uint64_t n = std::min<uint64_t> (end - at, 1 + rng() % 1024);
            const float* l = ring->at (0, at);
            const float* r = ring->at (1, at);
            for (uint64_t i = 0; i < n; ++i)
            {
                const int64_t v = (int64_t) l[i];
                if (v < expected) ++outOfOrder;
                else if (v > expected) gaps += (uint64_t) (v - expected);
                if (r[i] != -l[i]) ++mismatched;
                expected = v + 1;
            }
            got += n;
            at += n;
            ring->release (at);
            if (done && at == ring->end()) break;
            if (rng() % 8 == 0) std::this_thread::yield();
        }
        malloc_logger = nullptr;
        readerAllocs = allocs.load();
    });
    writer.join();
    reader.join();
    const uint64_t dropped = ring->dropped.load();
    gaps += kTotal - (uint64_t) expected;      // frames dropped after the last one read
    check (outOfOrder == 0 && mismatched == 0 && got + dropped == kTotal && gaps == dropped,
           "MI-01 10^7 frames, random blocks of 1 to 1024 on both sides: every frame read once, in order, or counted as lost (read "
               + std::to_string (got) + ", counted lost " + std::to_string (dropped) + ", gaps seen " + std::to_string (gaps) + ", out of order "
               + std::to_string (outOfOrder) + ", left and right apart " + std::to_string (mismatched) + ")");
    allocs = 0;
    watched = pthread_self();
    malloc_logger = countAllocs;
    { std::vector<float> probe (4096, 1.0f); readerAllocs += probe[7] == 2.0f; }      // an allocation the hook must see
    malloc_logger = nullptr;
    check (allocs.load() > 0, "control: the hook counts an allocation on the watched thread");
    check (readerAllocs == 0, "MI-01 the reader's thread reading the ring: " + std::to_string (readerAllocs) + " allocations");

    // The reader's processing (rate conversion, servo, fades, re-primes) on its own thread, the writer on another, under the counter
    int total = 0;
    for (const double fsIn : kRates)
        for (const double fsOut : kRates)
        {
            ring = std::make_unique<MicRing>();
            MicReader m;
            m.prepare (ring.get(), fsIn, fsOut, 1024);
            std::atomic<bool> stop { false };
            std::thread w ([&] {
                std::mt19937 rng (3);
                std::vector<float> l (1024, 0.25f), r (1024, -0.25f);
                while (! stop) { ring->write (l.data(), r.data(), 32 + rng() % 993, (uint32_t) fsIn, hostNow()); std::this_thread::yield(); }
            });
            std::thread rd ([&] {
                watched = pthread_self();
                std::vector<float> l (1024), r (1024);
                std::mt19937 rng (5);
                allocs = 0;
                malloc_logger = countAllocs;
                for (int b = 0; b < 3000; ++b) { const double now = hostNow(); m.process (l.data(), r.data(), 32 + (int) (rng() % 993), now); if (b % 3 == 0) std::this_thread::yield(); }
                malloc_logger = nullptr;
                total += allocs.load();
            });
            rd.join();
            stop = true;
            w.join();
        }
    check (total == 0, "MI-01 the reader's processing on its thread, 3000 blocks of 32 to 1024 at each of the nine pairs of rates, a writer on another: "
                           + std::to_string (total) + " allocations");
}

/** MI-02: drift. Ten minutes for each pair of rates and each sign of the writer's error, the callbacks' sizes at the extremes. */
static void mi02()
{
    std::printf ("MI-02 drift: the fill bounded, the output's rate the instrument's\n");
    const int blocks[4][2] = { { 32, 1024 }, { 1024, 32 }, { 32, 32 }, { 1024, 1024 } };
    int k = 0;
    for (const double fsIn : kRates)
        for (const double fsOut : kRates)
            for (const double ppm : { 200.0, -200.0 })
            {
                const Sim s { fsIn, fsOut, ppm, 997.0, 0.5, blocks[k % 4][0], blocks[k % 4][1] };
                ++k;
                const auto res = simulate (s, 600.0);
                double lo = 1.0e9, hi = -1.0e9;
                for (size_t i = 0; i < res.fillAt.size(); ++i)
                    if (res.fillAt[i] >= 10.0) { lo = std::min (lo, res.fillRatio[i]); hi = std::max (hi, res.fillRatio[i]); }
                const double hz = frequency (res.out, (size_t) (60.0 * fsOut), res.out.size(), fsOut), err = (hz / 997.0 - 1.0) * 100.0;
                const std::string what = num (fsIn / 1000.0, 1) + " kHz " + (ppm > 0 ? "+" : "") + num (ppm, 0) + " ppm into " + num (fsOut / 1000.0, 1)
                                         + " kHz, blocks " + std::to_string (s.blockIn) + " and " + std::to_string (s.blockOut);
                check (res.reprimes == 0 && res.underruns == 0 && lo >= 0.75 && hi <= 1.25 && std::abs (err) <= 0.01,
                       "MI-02 " + what + ", 10 minutes: after 10 s no re-prime (" + std::to_string (res.reprimes) + ", underruns " + std::to_string (res.underruns)
                           + "); the fill " + num (lo * 100.0, 1) + " to " + num (hi * 100.0, 1) + " % of its target (75 to 125); 997 Hz read at " + num (hz, 4)
                           + " Hz from 1 minute on (" + (err >= 0 ? "+" : "") + num (err, 5) + " %; within 0.01)");
            }
}

/** MI-03: quality, the servo settled. MI-03b (section 5, proposed, not adopted): reported only. */
static void mi03()
{
    std::printf ("MI-03 quality: a 997 Hz sine at -6 dBFS through each pair of rates, the servo settled (the writer 200 ppm fast)\n");
    constexpr size_t kN = 1 << 16;
    for (const double fsIn : kRates)
        for (const double fsOut : kRates)
        {
            const std::string pair = num (fsIn / 1000.0, 1) + " kHz into " + num (fsOut / 1000.0, 1) + " kHz";
            std::string reported;
            for (const double hz : { 997.0, 5000.0, 15000.0, 19000.0 })
            {
                Sim s { fsIn, fsOut, 200.0, hz, 0.5, 256, 256 };
                const auto res = simulate (s, 40.0);
                const size_t from = (size_t) (30.0 * fsOut);
                const double db = cleanliness (res.out.data() + from, kN, fsOut, hz);
                if (hz == 997.0)
                    check (db >= 80.0 && res.reprimes == 0, "MI-03 " + pair + ": everything else, 20 Hz to 20 kHz, " + num (db, 1) + " dB below the tone (at least 80)");
                else
                    reported += (reported.empty() ? "" : ", ") + num (hz / 1000.0, 0) + " kHz " + num (db, 1) + " dB";
            }
            std::printf ("  report  MI-03b %s, not judged (section 5): %s\n", pair.c_str(), reported.c_str());
            std::string jittered;      // the clock each side reads, read with an error (the callbacks themselves on time): reported, not judged
            for (const double j : { 1.0e-4, 1.0e-3 })
            {
                Sim s { fsIn, fsOut, 200.0, 997.0, 0.5, 256, 256 };
                s.jitter = j;
                const auto res = simulate (s, 40.0);
                jittered += (jittered.empty() ? "" : ", ") + num (j * 1000.0, 1) + " ms " + num (cleanliness (res.out.data() + (size_t) (30.0 * fsOut), kN, fsOut, 997.0), 1) + " dB"
                            + (res.reprimes ? " (" + std::to_string (res.reprimes) + " re-primes)" : "");
            }
            std::printf ("  report  MI-03 %s, the clock read with a random error (standard deviation), not judged: %s\n", pair.c_str(), jittered.c_str());
            std::string offset;      // the two sides' stamps a constant apart: reported, not judged
            for (const double d : { -0.020, -0.005, 0.005, 0.020 })
            {
                Sim s { fsIn, fsOut, 200.0, 997.0, 0.5, 256, 256 };
                s.offset = d;
                const auto res = simulate (s, 40.0);
                offset += (offset.empty() ? "" : ", ") + num (d * 1000.0, 0) + " ms " + num (cleanliness (res.out.data() + (size_t) (30.0 * fsOut), kN, fsOut, 997.0), 1) + " dB"
                          + (res.reprimes ? " (" + std::to_string (res.reprimes) + " re-primes)" : "");
            }
            std::printf ("  report  MI-03 %s, the reader's stamps a constant later than the writer's, not judged: %s\n", pair.c_str(), offset.c_str());
        }
}

/** MI-04: a stalled writer. */
static void mi04()
{
    std::printf ("MI-04 a stalled or missing writer: silence, faded, and reported\n");
    int k = 0;
    for (const double fsIn : kRates)
        for (const double fsOut : kRates)
        {
            const int blockIn = k % 2 ? 1024 : 32, blockOut = k % 2 ? 32 : 1024;
            ++k;
            Sim s { fsIn, fsOut, 200.0, 997.0, 0.5, blockIn, blockOut };
            s.stopAt = 20.0;
            const auto res = simulate (s, 30.0);
            const auto& y = res.out;
            const size_t stop = (size_t) (res.stoppedAt * fsOut), steadyFrom = (size_t) (10.0 * fsOut), steadyTo = stop - (size_t) (0.1 * fsOut);
            double steady = 0.0, during = 0.0;
            for (size_t i = steadyFrom + 1; i < steadyTo; ++i) steady = std::max (steady, (double) std::abs (y[i] - y[i - 1]));
            for (size_t i = steadyTo; i < y.size(); ++i) during = std::max (during, (double) std::abs (y[i] - y[i - 1]));
            size_t zeroFrom = y.size();
            while (zeroFrom > 0 && y[zeroFrom - 1] == 0.0f) --zeroFrom;
            const double zeroAt = (double) zeroFrom / fsOut, late = (zeroAt - res.dryAt) * 1000.0, said = res.stoppedSaidAt - res.stoppedAt;
            const std::string what = num (fsIn / 1000.0, 1) + " kHz into " + num (fsOut / 1000.0, 1) + " kHz, blocks " + std::to_string (blockIn) + " and " + std::to_string (blockOut);
            const double expected = 2.0 * s.amp * std::sin (kPi * s.hz / fsOut);      // the tone's largest step at the output's rate
            check (steady >= 0.99 * expected && zeroFrom >= stop, "MI-04 " + what + ": the tone heard until the writer stopped (largest step " + num (steady, 5)
                                                                     + ", the tone's " + num (expected, 5) + "), and not silent before (" + num (zeroAt - res.stoppedAt, 3) + " s after it)");
            check (res.dryAt > 0 && zeroFrom >= stop && late <= 10.0 && zeroFrom < y.size() && during <= steady,
                   "MI-04 " + what + ", the writer stopped at 20 s: exact zero from " + num (late, 2) + " ms after the ring ran dry (within 10), to the end; the largest step "
                       + num (during, 5) + ", the input's own " + num (steady, 5));
            check (res.stoppedSaidAt > 0 && said <= 3.0, "MI-04 " + what + ": the status reads stopped " + num (said, 2) + " s after the writer's last callback (within 3)");
        }
}

int main()
{
    std::printf ("MIC's helper: the ring and the reader, docs/p2/MIC-INPUT.md\n");
    mi01();
    mi04();
    mi03();
    mi02();
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

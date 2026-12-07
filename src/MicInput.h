// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// MIC's audio through its own helper (docs/p2/MIC-INPUT.md, section 2): the ring the helper writes into shared memory, and the
// instrument's reader. The reader converts from the helper's rate to the instrument's with Resampler.h's filter at a variable
// ratio; a slow servo holds the ring's fill at a target; a fill out of bounds is re-primed, faded out and in over 5 ms. One
// writer, one reader: neither locks, allocates or calls the system in its callback. The servo reads the fill from the middle
// of the sawtooth the writer's blocks make, found from the writer's time stamps, so their arriving between the reader's
// callbacks does not modulate the ratio (MI-03's sidebands at the beat of the two callback rates). The two sides' stamps may
// be a constant apart (an input buffer's time against an output buffer's): only the lag's variation about its mean is used.
#pragma once

#include "Resampler.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace wildband
{

/** The ring, laid out to live in shared memory. Positions are 64-bit frame counters. Frame k is stored at k mod kFrames and
    again kFrames later, so kFrames frames from any start are contiguous. Frames [read, written) are the reader's; the writer
    writes only past `written`, up to `read` + kFrames. */
struct MicRing
{
    static constexpr uint32_t kFrames = 32768;      // a power of two: 0.68 s at 48 kHz, 0.34 s at 96 kHz
    static_assert (std::atomic<uint64_t>::is_always_lock_free && std::atomic<double>::is_always_lock_free, "the ring's counters are shared between processes");

    std::atomic<uint64_t> written { 0 };            // the writer's: frames published (release)
    std::atomic<uint64_t> read { 0 };               // the reader's: frames it no longer needs (release)
    std::atomic<uint64_t> dropped { 0 };            // frames the writer could not place, the ring full
    std::atomic<uint64_t> callbacks { 0 };          // the writer's callbacks (its liveness)
    std::atomic<uint32_t> rate { 0 }, block { 0 };  // the writer's rate, and its last callback's size
    std::atomic<double> stamp { 0.0 };              // the writer's last callback: its time (seconds of the host's clock, shared by both)
    std::atomic<uint64_t> stamped { 0 };            // ... and `written` at that time
    float data[2][2 * kFrames];

    /** The writer's callback, at `now` (seconds of the host's clock): places what fits, counts the rest as dropped. */
    void write (const float* l, const float* r, uint32_t n, uint32_t fs, double now) noexcept
    {
        const uint64_t w = written.load (std::memory_order_relaxed);
        const uint64_t room = kFrames - (w - read.load (std::memory_order_acquire));
        const uint32_t m = (uint32_t) std::min<uint64_t> (n, room);
        for (uint32_t i = 0; i < m; ++i)
        {
            const size_t at = (size_t) ((w + i) & (kFrames - 1));
            data[0][at] = data[0][at + kFrames] = l[i];
            data[1][at] = data[1][at + kFrames] = r[i];
        }
        written.store (w + m, std::memory_order_release);
        stamped.store (0, std::memory_order_release);      // the pair below is being changed
        stamp.store (now, std::memory_order_release);
        stamped.store (w + m, std::memory_order_release);
        if (m < n) dropped.fetch_add (n - m, std::memory_order_relaxed);
        rate.store (fs, std::memory_order_relaxed);
        block.store (n, std::memory_order_relaxed);
        callbacks.fetch_add (1, std::memory_order_release);
    }
    /** The reader's side. */
    uint64_t end() const noexcept { return written.load (std::memory_order_acquire); }
    const float* at (int ch, uint64_t k) const noexcept { return data[ch] + (k & (kFrames - 1)); }
    void release (uint64_t upTo) noexcept { read.store (upTo, std::memory_order_release); }
};

/** The instrument's side: one per ring, called from the audio callback. */
class MicReader
{
public:
    static constexpr int kPhases = 1024;            // the filter's rows; positions between them interpolated
    static constexpr double kMaxCorrection = 1.0e-3;
    static constexpr double kStoppedAfter = 1.0;    // seconds without a writer's callback: stopped

    /** Off the audio thread, before the first process(): the ring, the helper's rate, the instrument's rate and largest block. */
    void prepare (MicRing* r, double fsIn, double fsOut, int maxBlock)
    {
        ring = r;
        inRate = fsIn;
        outRate = fsOut;
        nominal = fsIn / fsOut;
        const double ratio = std::max (1.0, nominal);
        halfIn = (int) std::ceil (Resampler<2>::kHalf * ratio);
        taps = 2 * halfIn;
        Resampler<2>::design (table, kPhases, halfIn, Resampler<2>::centreOf ((int) std::min (fsIn, fsOut)) / ratio);
        fadeLen = (int) std::lround (0.005 * fsOut);
        reserve = halfIn + 1 + std::ceil ((maxBlock + fadeLen) * nominal * (1.0 + kMaxCorrection));
        margin = std::ceil (0.010 * fsIn);
        maxOut = maxBlock;
        writerBlock = 0;
        playing = false;
        fadePos = 0;
        primed = false;
        ip = 0;
        fp = 0.0;
        averaged = integral = correction = lagMean = 0.0;
        lagCount = 0;
        lastCallbacks = 0;
        for (auto* a : { &primes_, &reprimes_, &underruns_, &lost_, &quiet_ }) a->store (0);
        fill_ = target_ = position_ = 0.0;
    }

    /** The audio callback, at `now` (seconds of the host's clock). */
    void process (float* l, float* r, int n, double now) noexcept
    {
        const uint64_t w = ring->end();
        double centre = (double) w;      // the middle of the writer's sawtooth: its last stamp carried forward by the lag since it,
        {                                // less the lag's mean (at most a block either way); while the writer changes the pair, `w`
            const double block = ring->block.load (std::memory_order_relaxed);
            const uint64_t a = ring->stamped.load (std::memory_order_acquire);
            const double t = ring->stamp.load (std::memory_order_acquire);
            if (a != 0 && a == ring->stamped.load (std::memory_order_acquire))
            {
                const double lag = now - t;
                ++lagCount;      // the plain mean of the readings so far, until that weighs less than the slow average's
                lagMean += (lag - lagMean) * std::min (1.0, std::max (n / outRate / kLagAverage, 1.0 / (double) lagCount));
                centre = (double) a + std::clamp ((lag - lagMean) * inRate, -block, block);
            }
        }
        const uint64_t cb = ring->callbacks.load (std::memory_order_acquire);
        if (cb != lastCallbacks) { lastCallbacks = cb; quiet_.store (0, std::memory_order_relaxed); }
        else quiet_.store (quiet_.load (std::memory_order_relaxed) + (uint64_t) n, std::memory_order_relaxed);
        writerBlock = std::max<uint32_t> (writerBlock, ring->block.load (std::memory_order_relaxed));
        const double target = 2.0 * std::max ((double) writerBlock, std::ceil (maxOut * nominal)) + reserve + margin;
        target_.store (target, std::memory_order_relaxed);

        if (! playing && fadePos == 0)
        {      // waiting: (re)prime once the writer has put the target and the window behind it there
            const uint64_t from = ring->read.load (std::memory_order_relaxed);      // this reader's own last release
            if (w >= from + (uint64_t) target + (uint64_t) halfIn)
            {
                ip = (int64_t) w - (int64_t) target;
                fp = 0.0;
                const uint64_t oldest = (uint64_t) (ip - halfIn + 1);
                lost_.fetch_add (oldest - from, std::memory_order_relaxed);
                ring->release (oldest);
                (primed ? reprimes_ : primes_).fetch_add (1, std::memory_order_relaxed);
                primed = true;
                playing = true;
                averaged = target;
            }
        }
        const bool running = playing || fadePos > 0;
        const double fill = running ? (double) ((int64_t) w - ip) - fp : 0.0;
        fill_.store (fill, std::memory_order_relaxed);
        if (playing && (fill < reserve || fill > 2.0 * target)) playing = false;      // fade out; then wait, and re-prime
        if (running)
        {      // the servo: a PI on the averaged fill (from the sawtooth's middle), its correction clamped, and its integral with it
            const double dt = n / outRate, e = std::min (1.0, dt / kAverage);
            averaged += (centre - (double) ip - fp - averaged) * e;
            const double error = (averaged - target) / inRate;
            integral = std::clamp (integral + kKi * error * dt, -kMaxCorrection, kMaxCorrection);
            correction = std::clamp (kKp * error + integral, -kMaxCorrection, kMaxCorrection);
        }
        const double step = nominal * (1.0 + correction);
        for (int i = 0; i < n; ++i)
        {
            if (! playing && fadePos == 0) { l[i] = r[i] = 0.0f; continue; }
            if (ip + halfIn >= (int64_t) w)
            {      // the frames ran out before the fade could finish: silence at once, counted
                underruns_.fetch_add (1, std::memory_order_relaxed);
                playing = false;
                fadePos = 0;
                l[i] = r[i] = 0.0f;
                continue;
            }
            const double row = fp * kPhases;
            const int r0 = std::min ((int) row, kPhases - 1);
            const float f = (float) (row - r0);
            const float* h0 = table.data() + (size_t) r0 * (size_t) taps;
            const uint64_t first = (uint64_t) (ip - halfIn + 1);
            fadePos = playing ? std::min (fadeLen, fadePos + 1) : fadePos - 1;
            const float g = fadePos == fadeLen ? 1.0f : (float) (0.5 - 0.5 * std::cos (kPi * fadePos / fadeLen));
            l[i] = g * Resampler<2>::convolve (ring->at (0, first), h0, h0 + taps, f, taps);
            r[i] = g * Resampler<2>::convolve (ring->at (1, first), h0, h0 + taps, f, taps);
            fp += step;
            const double whole = std::floor (fp);
            ip += (int64_t) whole;
            fp -= whole;
        }
        if (playing || fadePos > 0) ring->release ((uint64_t) (ip - halfIn + 1));
        position_.store ((double) ip + fp, std::memory_order_relaxed);
    }

    /** Any thread. */
    double fill() const noexcept { return fill_.load (std::memory_order_relaxed); }
    double target() const noexcept { return target_.load (std::memory_order_relaxed); }
    double position() const noexcept { return position_.load (std::memory_order_relaxed); }
    bool writerStopped() const noexcept { return (double) quiet_.load (std::memory_order_relaxed) >= kStoppedAfter * outRate; }
    uint64_t primes() const noexcept { return primes_.load (std::memory_order_relaxed); }
    uint64_t reprimes() const noexcept { return reprimes_.load (std::memory_order_relaxed); }
    uint64_t underruns() const noexcept { return underruns_.load (std::memory_order_relaxed); }
    uint64_t lost() const noexcept { return lost_.load (std::memory_order_relaxed); }

private:
    static constexpr double kPi = 3.14159265358979323846;
    // The servo, in the fill's error over the writer's rate: natural frequency 0.05 Hz, damping 0.9; the fill averaged over 0.5 s
    static constexpr double kOmega = 2.0 * kPi * 0.05, kKp = 2.0 * 0.9 * kOmega, kKi = kOmega * kOmega, kAverage = 0.5;
    static constexpr double kLagAverage = 10.0;      // seconds: the mean lag from the writer's stamp to the reader's

    MicRing* ring = nullptr;
    std::vector<float> table;
    double inRate = 48000.0, outRate = 48000.0, nominal = 1.0, reserve = 0.0, margin = 0.0;
    int halfIn = Resampler<2>::kHalf, taps = 2 * Resampler<2>::kHalf, fadeLen = 240, maxOut = 1024;
    uint32_t writerBlock = 0;
    bool playing = false, primed = false;
    int fadePos = 0;
    int64_t ip = 0;
    double fp = 0.0, averaged = 0.0, integral = 0.0, correction = 0.0, lagMean = 0.0;
    uint64_t lastCallbacks = 0, lagCount = 0;
    std::atomic<uint64_t> primes_ { 0 }, reprimes_ { 0 }, underruns_ { 0 }, lost_ { 0 }, quiet_ { 0 };
    std::atomic<double> fill_ { 0.0 }, target_ { 0.0 }, position_ { 0.0 };
};

} // namespace wildband

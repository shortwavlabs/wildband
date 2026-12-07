// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// A streaming windowed-sinc resampler for a fixed pair of rates (docs/p1/RINGS-PRODUCTION-PLAN.md, section 3). Positions are exact
// integers, so it never drifts and does not depend on how the samples are grouped into blocks. Linear phase: output k is the
// input at k * from / to exactly, once `half()` later input samples have arrived. No allocation after prepare.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <vector>

namespace wildband
{

template <int Channels>
class Resampler
{
public:
    /** Half the filter's length at the lower of the two rates: 80 taps there, stop band below -80 dB, transition about 3.1 kHz wide at 44.1 kHz. */
    static constexpr int kHalf = 40;
    /** The middle of the transition, as a fraction of the lower rate (docs/p1/RP-21-INVESTIGATION.md, "Decided"): where the lower rate is 48 kHz, low enough
        that alias and images are under -95 dB everywhere, flat to 20.5 kHz; at 44.1 kHz a compromise, -0.5 dB at 20 kHz. Same length, same latency. */
    static constexpr double centreOf (int lower) noexcept { return lower < 48000 ? 0.475 : 0.4652; }
    static constexpr int kMaxPhases = 1024;        // more phases than this are interpolated (unusual rates only)

    void prepare (int from, int to)
    {
        const int g = std::gcd (from, to);
        num = from / g;
        den = to / g;
        const double ratio = std::max (1.0, (double) from / (double) to);       // input samples per sample of the lower rate
        halfIn = (int) std::ceil (kHalf * ratio);
        taps = 2 * halfIn;
        phases = std::min (den, kMaxPhases);
        design (table, phases, halfIn, centreOf (std::min (from, to)) / ratio);
        size = 1;
        while (size < taps + num / den + 4) size <<= 1;
        for (auto& h : history) h.assign ((size_t) (2 * size), 0.0f);
        reset();
    }
    void reset() noexcept
    {
        for (auto& h : history) std::fill (h.begin(), h.end(), 0.0f);
        newest = -1;
        nextInt = 0;
        nextNum = 0;
    }
    int half() const noexcept { return halfIn; }

    void push (const std::array<float, Channels>& x) noexcept
    {
        ++newest;
        const size_t w = (size_t) (newest & (size - 1));
        for (size_t c = 0; c < (size_t) Channels; ++c) history[c][w] = history[c][w + (size_t) size] = x[c];
    }
    bool ready() const noexcept { return newest >= nextInt + halfIn; }
    std::array<float, Channels> next() noexcept
    {
        std::array<float, Channels> out {};
        const size_t start = (size_t) ((nextInt - halfIn + 1) & (size - 1));
        const bool exact = phases == den;
        const double at = exact ? 0.0 : (double) nextNum * phases / den;
        const int row = exact ? nextNum : (int) at;
        const float* h0 = table.data() + (size_t) row * (size_t) taps;
        const float* h1 = h0 + taps;
        const float f = exact ? 0.0f : (float) (at - row);
        for (size_t c = 0; c < (size_t) Channels; ++c) out[c] = convolve (history[c].data() + start, h0, h1, f, taps);
        nextNum += num;
        nextInt += nextNum / den;
        nextNum %= den;
        return out;
    }

    /** The filter's table: `phases` + 1 rows of 2 `halfIn` taps, row p for an output `p / phases` of an input sample past the
        tap `halfIn` - 1; `fc` the transition's middle in cycles per input sample. Kaiser, 88 dB; unity at DC for every row.
        Shared with MIC's variable-ratio reader (MicInput.h). */
    static void design (std::vector<float>& table, int phases, int halfIn, double fc)
    {
        const int taps = 2 * halfIn;
        const double beta = 0.1102 * (88.0 - 8.7);
        table.assign ((size_t) (phases + 1) * (size_t) taps, 0.0f);
        for (int p = 0; p <= phases; ++p)
        {
            const double frac = (double) p / phases;
            double sum = 0.0;
            std::vector<double> row ((size_t) taps);
            for (int i = 0; i < taps; ++i)
            {
                const double x = (double) (i - halfIn + 1) - frac;              // distance from the output's position, in input samples
                const double w = x / halfIn;
                const double window = std::abs (w) < 1.0 ? bessel (beta * std::sqrt (1.0 - w * w)) / bessel (beta) : 0.0;
                const double s = 2.0 * fc * x, sinc = std::abs (s) < 1.0e-12 ? 1.0 : std::sin (kPi * s) / (kPi * s);
                row[(size_t) i] = 2.0 * fc * sinc * window;
                sum += row[(size_t) i];
            }
            for (int i = 0; i < taps; ++i) table[(size_t) p * (size_t) taps + (size_t) i] = (float) (row[(size_t) i] / sum);     // unity at DC for every phase
        }
    }
    /** One output sample: the taps `x` against row `h0`, and against the next row `h1` weighted by `f` when `f` is above 0. */
    static float convolve (const float* x, const float* h0, const float* h1, float f, int taps) noexcept
    {
        float a[4] = {}, b[4] = {};
        for (int i = 0; i + 4 <= taps; i += 4) for (int k = 0; k < 4; ++k) a[k] += x[i + k] * h0[i + k];
        float y = (a[0] + a[1]) + (a[2] + a[3]);
        for (int i = taps & ~3; i < taps; ++i) y += x[i] * h0[i];
        if (f > 0.0f)
        {
            for (int i = 0; i + 4 <= taps; i += 4) for (int k = 0; k < 4; ++k) b[k] += x[i + k] * h1[i + k];
            float z = (b[0] + b[1]) + (b[2] + b[3]);
            for (int i = taps & ~3; i < taps; ++i) z += x[i] * h1[i];
            y += f * (z - y);
        }
        return y;
    }

private:
    static constexpr double kPi = 3.14159265358979323846;
    static double bessel (double x) { double s = 1.0, t = 1.0; for (int k = 1; k < 64; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; if (t < 1.0e-18 * s) break; } return s; }
    std::vector<float> table;
    std::array<std::vector<float>, (size_t) Channels> history;
    int num = 1, den = 1, halfIn = kHalf, taps = 2 * kHalf, phases = 1, nextNum = 0;
    int64_t size = 0, newest = -1, nextInt = 0;
};

} // namespace wildband

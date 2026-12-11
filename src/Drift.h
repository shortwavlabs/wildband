// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Stephane P. Pericat
//
// DRIFT (docs/p2/DRIFT-AUDIT.md): a port of Tapestry's Drift from shortwavlabs/vcv-tapestry at 48517c8 (src/dsp/vult/
// drift_core.vult, in the C++ Vult generated from it, src/dsp/generated/drift_core.cpp, and its wrapper src/dsp/drif-dsp.h),
// the owner's code, GPL-3.0-or-later. Combined with WILDBAND's AGPL-3.0 code under GPLv3 section 13 (docs/LICENSING.md).
// Core: the original's process() and helpers, expression for expression, with two changes (the audit, section 3, 1 and 2): the seed
// it starts from is given (the original's 0.374151 is generator A's), and a new segment is reported (`wrapped`, D10's
// event). Floating-point contraction is off in this file, so that the core equals the original bit for bit (DQ-01).
// Generator: WILDBAND's, after the original's wrapper: what is not finite is read as the wrapper reads it, the output is
// the core's in its own unit (1 = the original's 5 V), so within the original's +-10 V (+-2) and never clipped short of it
// (the owner, A68's review), and it runs at the rate it is given (the instrument's control rate). normalizedSum(): output
// C (D5), WILDBAND's.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#pragma STDC FP_CONTRACT OFF

namespace drift
{
inline constexpr float kSeedA = 0.374151f;      // the original's seed
inline constexpr float kSeedB = 0.731937f;      // WILDBAND's, for the second generator (C3.1): any other value would do
/** RESEED's next seed (A72): the golden ratio's step, in 0 .. 1, never the same seed twice in a row */
inline float reseeded (float s) noexcept { const float n = s + 0.61803398875f; return n - std::floor (n); }

namespace detail
{
inline float clip (float x, float lo, float hi) noexcept { const float a = x > hi ? hi : x; return x < lo ? lo : a; }
inline float abs1 (float x) noexcept { return x < 0.0f ? (- x) : x; }
inline float fract (float x) noexcept { return (x + (- floorf (x))); }
inline float smoothstep (float t) noexcept { const float x = clip (t, 0.0f, 1.f); return (x * x * (3.f + (-2.f * x))); }
inline float smoothParam (float target, float current, float seconds, float sampleRate) noexcept
{
    const float safeSeconds = clip (seconds, 0.0001f, 0.4f);
    const float safeRate = clip (sampleRate, 1000.f, 384000.f);
    const float a = (1.f + (- expf ((-1.f / (safeRate * safeSeconds)))));
    return (current + (a * (target + (- current))));
}
inline float hash01 (float seed) noexcept { return fract ((43758.5453123f * sinf ((311.7f + (127.1f * seed))))); }
inline float speedHz (float speed) noexcept { const float shaped = smoothstep (clip (speed, 0.0f, 1.f)); return (0.01f * expf ((6.39692965522f * shaped))); }
} // namespace detail

/** The original's core (Drift_core_process), its context and its four results */
struct Core
{
    float targetAmp = 0, speedSmooth = 0, segmentTarget = 0, segmentStart = 0, segmentBend = 0, seed = 0, rangeSmooth = 0, phase = 0, offsetSmooth = 0, mixSmooth = 0,
          jitterTimer = 0, jitterTarget = 0, jitter = 0, interferencePhase = 0, glitchEnv = 0, amp = 0;
    bool initialized = false;
    float startSeed = kSeedA;          // changed: the original's is 0.374151, always
    float random = 0, mixed = 0, output = 0, activity = 0;      // process_ret_0 to 3
    bool wrapped = false;              // added: a new segment began in this call (D10)

    /** From its initial state, as at its first call, from `s` */
    void restart (float s) noexcept { *this = Core {}; startSeed = s; }

    void process (float speedControl, float rangeControl, float offsetControl, float inputNorm, float mixControl, float inputConnected, float sampleRateIn) noexcept
    {
        using namespace detail;
        wrapped = false;
        const float sampleRate = clip (sampleRateIn, 1000.f, 384000.f);
        const float speedTarget = clip (speedControl, 0.0f, 1.f);
        const float rangeTarget = clip (rangeControl, 0.0f, 1.f);
        const float offsetTarget = clip (offsetControl, 0.0f, 1.f);
        const float mixTarget = clip (mixControl, -1.f, 1.f);
        if (! initialized)
        {
            initialized = true;
            seed = startSeed;
            phase = 0.0f;
            segmentStart = -0.21f;
            segmentTarget = 0.34f;
            segmentBend = 0.0f;
            amp = 0.82f;
            targetAmp = 0.82f;
            jitter = 0.0f;
            jitterTarget = 0.0f;
            jitterTimer = 0.08f;
            glitchEnv = 0.0f;
            interferencePhase = 0.173f;
            speedSmooth = speedTarget;
            rangeSmooth = rangeTarget;
            offsetSmooth = offsetTarget;
            mixSmooth = mixTarget;
        }
        else
        {
            speedSmooth = clip (smoothParam (speedTarget, speedSmooth, 0.018f, sampleRate), 0.0f, 1.f);
            rangeSmooth = clip (smoothParam (rangeTarget, rangeSmooth, 0.012f, sampleRate), 0.0f, 1.f);
            offsetSmooth = clip (smoothParam (offsetTarget, offsetSmooth, 0.012f, sampleRate), 0.0f, 1.f);
            mixSmooth = clip (smoothParam (mixTarget, mixSmooth, 0.01f, sampleRate), -1.f, 1.f);
        }
        const float rateHz = speedHz (speedSmooth);
        phase = (phase + (rateHz / sampleRate));
        if (phase >= 1.f)
        {
            wrapped = true;
            phase = (phase + (- floorf (phase)));
            segmentStart = segmentTarget;
            seed = fract ((0.61803398875f + seed + (0.013f * segmentTarget) + (0.071f * speedSmooth)));
            const float r1 = hash01 (seed);
            seed = fract ((0.38196601125f + seed + (0.17f * r1)));
            const float r2 = hash01 (seed);
            seed = fract ((0.75487766625f + seed + (0.11f * r2)));
            const float r3 = hash01 (seed);
            seed = fract ((0.56984029f + seed + (0.19f * r3)));
            const float r4 = hash01 (seed);
            const float candidate = clip (((0.32f * (-1.f + (2.f * r2))) + (0.78f * (-1.f + (2.f * r1)))), -1.f, 1.f);
            segmentTarget = clip (((0.16f * segmentTarget) + (0.84f * candidate)), -1.f, 1.f);
            segmentBend = ((-1.f + (2.f * r3)) * (0.12f + (0.18f * speedSmooth)));
            targetAmp = (0.56f + (0.44f * r4));
            const float glitchChance = (0.74f + (-0.24f * speedSmooth));
            if (r4 > glitchChance) glitchEnv = ((-1.f + (2.f * r2)) * (0.035f + (0.115f * speedSmooth)));
        }
        jitterTimer = (jitterTimer + (- (1.f / sampleRate)));
        if (jitterTimer <= 0.0f)
        {
            seed = fract ((0.2360679775f + seed + (0.021f * jitter)));
            const float jr = hash01 (seed);
            seed = fract ((0.41421356237f + seed + (0.13f * jr)));
            const float jt = hash01 (seed);
            jitterTarget = ((-1.f + (2.f * jr)) * (0.28f + (0.52f * speedSmooth)));
            jitterTimer = ((0.035f + (0.23f * jt)) / (0.45f + (1.85f * speedSmooth)));
        }
        amp = clip (smoothParam (targetAmp, amp, 0.24f, sampleRate), 0.45f, 1.f);
        jitter = clip (smoothParam (jitterTarget, jitter, (0.08f + (0.15f * (1.f + (- speedSmooth)))), sampleRate), -1.f, 1.f);
        interferencePhase = (interferencePhase + ((0.017f + (0.004f * abs1 (jitter)) + (0.13f * rateHz)) / sampleRate));
        if (interferencePhase >= 1.f) interferencePhase = (interferencePhase + (- floorf (interferencePhase)));
        const float glitchDecay = expf ((-1.f / (sampleRate * (0.006f + (0.028f * (1.f + (- speedSmooth)))))));
        glitchEnv = (glitchEnv * glitchDecay);
        const float glide = smoothstep (phase);
        const float arc = (segmentBend * sinf ((3.14159265359f * phase)));
        const float slowInterference = (0.045f * sinf (((4.f * segmentBend) + (6.28318530718f * interferencePhase))));
        const float fastInterference = (sinf (((2.f * jitter) + (18.8495559215f * phase))) * (0.012f + (0.015f * speedSmooth)));
        const float fluctuating = (amp * (segmentStart + arc + (glide * (segmentTarget + (- segmentStart)))));
        const float randomNorm = clip ((glitchEnv + fastInterference + fluctuating + slowInterference + (0.055f * jitter)), -1.25f, 1.25f);
        const float inputAmount = inputConnected > 0.5f ? abs1 (mixSmooth) : 0.0f;
        const float inputPolarity = mixSmooth < 0.0f ? -1.f : 1.f;
        const float signalB = clip ((inputNorm * inputPolarity), -1.4f, 1.4f);
        const float mixedNorm = clip (((inputAmount * signalB) + (randomNorm * (1.f + (- inputAmount)))), -1.4f, 1.4f);
        const float offsetNorm = (2.f * (-0.5f + offsetSmooth));
        const float rangeAmount = smoothstep (rangeSmooth);
        const float outputNorm = clip ((offsetNorm + (mixedNorm * rangeAmount)), -2.f, 2.f);
        const float act = clip (((0.25f * abs1 (jitter)) + (5.f * abs1 (glitchEnv))), 0.0f, 1.f);
        random = randomNorm;
        mixed = mixedNorm;
        output = outputNorm;
        activity = act;
    }
};

/** DRIFT's controls, each the original's, at its defaults (Drift.hpp: OFFSET 0.5, SPEED 0.38, RANGE 0.72, MIX 0) */
struct Controls { float speed = 0.38f, range = 0.72f, offset = 0.5f, mix = 0.0f; };

/** One generator, as the instrument plays it (C3.1): the core at the rate it is given, its output in the original's range,
    its event at each new segment (D10) */
struct Generator
{
    Core core;
    float seed = kSeedA;      // where its trajectory starts (C3.8): saved, never its position
    float out = 0.0f;         // -2 .. +2: the core's output, 1 being the original's 5 V (it reaches the original's 10 V)
    bool event = false;       // a new segment began at the last process()

    explicit Generator (float s = kSeedA) noexcept { restart (s); }
    void restart (float s) noexcept { seed = std::isfinite (s) ? s : kSeedA; core.restart (seed); out = 0.0f; event = false; }

    /** One step. `signalB` in the instrument's unit (the original's volts / 5), `connected` whether a cable is in its input */
    void process (const Controls& k, float signalB, bool connected, float rate) noexcept
    {
        auto finite = [] (float v, float otherwise) { return std::isfinite (v) ? v : otherwise; };      // the wrapper's safeFinite
        core.process (detail::clip (finite (k.speed, 0.38f), 0.f, 1.f), detail::clip (finite (k.range, 0.72f), 0.f, 1.f), detail::clip (finite (k.offset, 0.5f), 0.f, 1.f),
                      detail::clip (finite (signalB, 0.0f), -1.4f, 1.4f), detail::clip (finite (k.mix, 0.0f), -1.f, 1.f), connected ? 1.f : 0.f, rate);
        if (! std::isfinite (core.output) || ! std::isfinite (core.random) || ! std::isfinite (core.mixed) || ! std::isfinite (core.activity))
        {
            core.restart (seed);      // the wrapper's reset, and its zeros
            out = 0.0f;
            event = false;
            return;
        }
        out = core.output;
        event = core.wrapped;
    }
};

/** Output C (C3.5, D5): (A + B) / sqrt 2, clamped to -1 .. +1 */
inline float normalizedSum (float a, float b) noexcept { return std::clamp ((a + b) / std::sqrt (2.0f), -1.0f, 1.0f); }
} // namespace drift

#pragma STDC FP_CONTRACT DEFAULT

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// ROOM: the filter, delay and reverb after the voice (docs/p1/ROOM.md). Not the microphone (`room.*`, RoomAnalyser).
//
// The delay and the reverb are the owner's own code from Tapestry's Wyrd (`shortwavlabs/vcv-tapestry` at 48517c8,
// src/dsp/wyrd-dsp.h: TimeFilterExperiment, WyrdAmbientReverb and the helpers they use), incorporated here under
// AGPL-3.0-only by the owner's decision of 2026-12-04; in Tapestry the same code stays GPL-3.0-or-later. No Vult or Rack
// code. Modified for WILDBAND (also listed in docs/LICENSING.md):
//   - extracted without the Vult include; Rack's ±5 V scaling and the colored feedback from Wyrd's core removed;
//   - memory sized at prepare() for the rate, not fixed for 384 kHz; coefficients at control rate;
//   - every delay line invalidated by a count of samples written (PANIC, CLEAR, reset) and read by age;
//   - the allpasses read with linear interpolation, so that moving a control glides instead of clicking;
//   - ROOM's control mapping (TIME, REPEATS, AGE, SIZE, DECAY); the loops' gains remapped to decay below the stop
//     (within a bounded time); at the stop, the loops hold what they have, losslessly (the delay's tape recirculated
//     unchanged, the reverb's tank without its damping), under a ceiling; a DC blocker inside each loop below the stop;
//   - the delay's noise gated by its input's activity;
//   - the 1e-24 offsets removed and small values flushed, so that silence reaches zero;
//   - two delays, one per channel, for stereo; the reverb fed their mid.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace wildband
{

/** ROOM's nine controls, in their fixed order: their IDs are saved, automated and mapped. New ones go at the end. */
enum SpaceParam : int { kCutoff, kResonance, kTime, kRepeats, kAge, kDelay, kSize, kDecay, kReverb, kNumSpaceParams };
inline constexpr const char* spaceParamNames[kNumSpaceParams] = { "CUTOFF", "RESONANCE", "TIME", "REPEATS", "AGE", "DELAY", "SIZE", "DECAY", "REVERB" };
inline constexpr const char* spaceParamIds[kNumSpaceParams] = { "space.cutoff", "space.resonance", "space.time", "space.repeats", "space.age", "space.delay", "space.size", "space.decay", "space.reverb" };
/** A new instrument's values, and what an older state or settings file migrates to (with ROOM off). Provisional: the audition decides. */
inline constexpr float spaceParamDefaults[kNumSpaceParams] = { 1.0f, 0.2f, 0.686f, 0.35f, 0.4f, 0.3f, 0.45f, 0.45f, 0.25f };      // REVERB 0.25: RQ-18 (docs/p1/ROOM.md, section 6)

inline std::array<float, kNumSpaceParams> spaceDefaults() noexcept { std::array<float, kNumSpaceParams> a {}; for (int i = 0; i < kNumSpaceParams; ++i) a[(size_t) i] = spaceParamDefaults[i]; return a; }

namespace space
{

inline float flush (float x) noexcept { return std::abs (x) < 1.0e-15f ? 0.0f : x; }

/** A delay line that reads nothing written before its last invalidation (RM-09): invalidating is immediate, needs no
    clearing pass, and every sample written replaces one stale one. */
struct Line
{
    std::vector<float> buf;
    int size = 0, w = 0, fresh = 0;

    void allocate (int n) { buf.assign ((size_t) n, 0.0f); size = n; invalidate(); }
    void invalidate() noexcept { w = 0; fresh = 0; }
    /** The sample written `age` samples ago (1: the last one); 0 for anything not written since the invalidation. */
    float at (int age) const noexcept { if (age < 1 || age > fresh) return 0.0f; int i = w - age; if (i < 0) i += size; return buf[(size_t) i]; }
    void write (float x) noexcept { buf[(size_t) w] = x; if (++w == size) w = 0; if (fresh < size) ++fresh; }
    /** Wyrd's four-point read (ReverbDelayLine's is the linear one), by age, `d` samples ago. */
    float cubic (float d) const noexcept
    {
        d = std::min (std::max (d, 1.0f), (float) (size - 4));
        const int a = (int) std::ceil (d);
        const float t = (float) a - d;
        const float y0 = at (a), ym1 = at (a + 1), y1 = at (a - 1), y2 = at (a - 2);
        const float c1 = 0.5f * (y1 - ym1), c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2, c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * t + c2) * t + c1) * t + y0;
    }
    float linear (float d) const noexcept
    {
        d = std::min (std::max (d, 1.0f), (float) (size - 4));
        const int a = (int) std::ceil (d);
        const float t = (float) a - d, y0 = at (a);
        return y0 + (at (a - 1) - y0) * t;
    }
};

/** Wyrd's DelayAllpass, read with linear interpolation. */
struct Allpass
{
    Line line;
    float process (float in, float delay, float g) noexcept
    {
        delay = std::min (std::max (delay, 1.0f), (float) (line.size - 4));
        g = std::min (std::max (g, -0.86f), 0.86f);
        const float out = line.linear (delay) - g * in;
        line.write (flush (in + g * out));
        return std::min (std::max (out, -2.0f), 2.0f);
    }
};

/** A loop's level control (RM-07): a ceiling on what is fed back, at every setting. */
struct Level
{
    float peak = 0;
    void clear() noexcept { peak = 0.0f; }
    /** `a`, `b`: what comes back (one loop, or the two sides of one), limited to `ceiling`, recovering over `release`. */
    void process (float& a, float& b, float release, float ceiling) noexcept;
};

/** Wyrd's TimeFilterExperiment: one channel of the delay. */
struct TapeDelay
{
    Line line;
    Allpass apA, apB, apC;
    float glide = 0, fbState = 0, ageLp = 0, fbLp = 0, wetLp = 0, dcX = 0, dcY = 0, loop = 0;
    float still = 0;    // the delay in samples without the wow: one pass of the held loop (RM-07)
    bool glideSet = false;
    std::uint32_t rng = 0, seed = 0;
    Level level;
    float gate = 0;
    int heard = 0;      // samples left before the input counts as ended

    void allocate (double fs);
    void clear() noexcept;
    float nextNoise() noexcept { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng & 0x00ffffffu) / (float) 0x007fffffu - 1.0f; }
};

/** Wyrd's WyrdAmbientReverb. */
struct Reverb
{
    Allpass inA, inB, inC, inD, tankApL, tankApR;
    Line tankL, tankR;
    float dampL = 0, dampR = 0, dcL[2] = {}, dcR[2] = {}, loopDcL[2] = {}, loopDcR[2] = {};
    Level level;
    int heard = 0;

    void allocate (double fs);
    void clear() noexcept;
};

} // namespace space

class RoomSection
{
public:
    void prepare (double sampleRate);
    /** PANIC, a host's reset: everything ROOM holds is gone at once, and never read again. Safe on the audio thread. */
    void clear() noexcept;
    /** CLEAR: the delay's and the reverb's output fades out, then their memory is cleared; the filtered signal goes on. */
    void startClear() noexcept;
    /** The nine controls' targets, 0..1 (smoothed inside). */
    void set (const float* controls) noexcept;
    /** The smoothed controls jump to their targets (a new instance's first block). */
    void snap() noexcept;
    void process (float& l, float& r) noexcept { begin(); filter (l, r); delay (l, r); reverb (l, r); end(); }
    /** The three processors apart (docs/p2/ROUTING.md, RD15), on one control clock and one CLEAR. Each sample: begin() once,
        then any of filter, delay and reverb, each on its own input, then end(). In this order, chained, they are process(). */
    void begin() noexcept;
    void filter (float& l, float& r) noexcept;
    void delay (float& l, float& r) noexcept;
    void reverb (float& l, float& r) noexcept;
    void end() noexcept;
    size_t memoryBytes() const noexcept;

private:
    void coefficients (bool jump) noexcept;
    float delay (space::TapeDelay& d, float in, float seconds, float wow) noexcept;
    void reverb (float in, float& l, float& r) noexcept;

    double fs = 48000;
    float target[kNumSpaceParams] = {}, now[kNumSpaceParams] = {};
    space::TapeDelay tape[2];
    space::Reverb room;
    float svf1[2] = {}, svf2[2] = {};
    int tick = 0;
    float clearGain = 1.0f, inGain = 0.0f, inNow = 0.0f;      // CLEAR's fade of the wet parts; what the loops hear after they were cleared (this sample's: inNow)
    bool clearing = false;

    // ---- control rate (coefficients), and what is ramped across each control interval
    struct Ramp { float v = 0, step = 0; void to (float t, int n) noexcept { step = (t - v) / (float) n; } float next() noexcept { v += step; return v; } void snap (float t) noexcept { v = t; step = 0; } };
    float g = 0, k = 2, a1 = 0, resGain = 1;                      // the filter
    float seconds[2] = {}, wowDepth = 0, wowInc = 0, wowPhase[2] = {};
    Ramp wow[2], lenA, lenB, lenC, mixDry, mixWet, revDry, revWet, sizeScale, modL, modR;
    float aAge = 0, aFilter = 0, passGain = 0, gainA = 0, gainB = 0, gainC = 0, presentGain = 0, asym2 = 0, asym3 = 0;
    float loopGain = 0, hold = 0, holdRev = 0, noiseAmp = 0, gateRelease = 0, gateAttack = 0;
    float decayGain = 0, aTone = 0, diffusion = 0, modPhaseL = 0, modPhaseR = 0.37f, modIncL = 0, modIncR = 0, modDepth = 0;
    float sizeNow = 0, aSize = 0;
    float aGlide = 0, aSmooth = 0, limitRelease = 0, dcLoop = 0, dcOut = 0, clearStep = 0;
    int heardSamples = 0;

    float gate[2] = {};        // the delay's noise gate, per channel (0..1), as last processed
    float loopPeak[2] = {};    // the loudest sample fed back into the delay's loops [0] and the reverb's tank [1] since the last look
};

} // namespace wildband

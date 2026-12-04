// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// ROOM: the filter, delay and reverb after the voice (docs/p1/ROOM.md). Not the microphone (`room.*`, RoomAnalyser).
// STUB: the interface only, so that the tests can be written first. It passes its input through unchanged.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace wildband
{

/** ROOM's nine controls, in their fixed order: their IDs are saved, automated and mapped. New ones go at the end. */
enum SpaceParam : int { kCutoff, kResonance, kTime, kRepeats, kAge, kDelay, kSize, kDecay, kReverb, kNumSpaceParams };
inline constexpr const char* spaceParamNames[kNumSpaceParams] = { "CUTOFF", "RESONANCE", "TIME", "REPEATS", "AGE", "DELAY", "SIZE", "DECAY", "REVERB" };
inline constexpr const char* spaceParamIds[kNumSpaceParams] = { "space.cutoff", "space.resonance", "space.time", "space.repeats", "space.age", "space.delay", "space.size", "space.decay", "space.reverb" };
/** A new instrument's values, and what an older state or settings file migrates to (with ROOM off). Provisional: the audition decides. */
inline constexpr float spaceParamDefaults[kNumSpaceParams] = { 1.0f, 0.2f, 0.686f, 0.35f, 0.4f, 0.3f, 0.45f, 0.45f, 0.3f };

inline std::array<float, kNumSpaceParams> spaceDefaults() noexcept { std::array<float, kNumSpaceParams> a {}; for (int i = 0; i < kNumSpaceParams; ++i) a[(size_t) i] = spaceParamDefaults[i]; return a; }

class RoomSection
{
public:
    void prepare (double sampleRate) { fs = sampleRate; }
    /** PANIC, a host's reset: everything ROOM holds is gone at once, and never read again. Safe on the audio thread. */
    void clear() noexcept {}
    /** CLEAR: the delay's and the reverb's output fades out, then their memory is cleared; the filtered signal goes on. */
    void startClear() noexcept {}
    /** The nine controls' targets, 0..1 (smoothed inside). */
    void set (const float* controls) noexcept { for (int i = 0; i < kNumSpaceParams; ++i) target[i] = controls[i]; }
    /** The smoothed controls jump to their targets (a new instance's first block). */
    void snap() noexcept {}
    void process (float& l, float& r) noexcept { (void) l; (void) r; }
    size_t memoryBytes() const noexcept { return 0; }

private:
    double fs = 48000;
    float target[kNumSpaceParams] = {};
    float gate[2] = {};        // the delay's noise gate, per channel (0..1)
    float loopPeak[2] = {};    // the loudest sample written into the delay's loop and the reverb's tank since the last look
};

} // namespace wildband

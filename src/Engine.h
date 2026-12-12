// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// The WILDBAND engine. No JUCE, no allocation after prepare(), no locks: driven by the audio callback only.
// Signal path: radio -> "detune" ring modulator -> [patched audio source] -> KORUPT, when on -> resonator (Rings, at 48 kHz:
// RingsPath.h), with DISSOLVE before it or instead of it -> mix -> ROOM, when on -> safety clip. Which control signal reaches which resonator input is decided by
// the patch (Patch.h); COUPLE is the depth of all of them. Everything leaves latency() samples after it entered.
// docs/p1/RINGS-PRODUCTION-PLAN.md; the instrument's history: docs/p0/ARCHITECTURE.md
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#ifdef WILDBAND_ENGINE_PROBE
#include <functional>
#endif

#include "Dissolve.h"
#include "Drift.h"
#include "Korupt.h"
#include "Loop.h"
#include "LoopEdit.h"
#include "Migrate.h"
#include "Patch.h"
#include "RingsPath.h"
#include "Room.h"

namespace wildband
{

constexpr float kPi = 3.14159265358979f;

enum Param : int { kTune, kPitch, kShape, kTone, kCouple, kDrift, kFeedback, kMix, kLevel, kStatic, kNumParams };   // new parameters go at the end
inline constexpr const char* paramNames[kNumParams] = { "TUNE", "PITCH", "SHAPE", "TONE", "COUPLE", "DRIFT", "FEEDBACK", "MIX", "LEVEL", "STATIC" };
inline constexpr float paramDefaults[kNumParams] = { 0.0f, 0.33f, 0.4f, 0.6f, 0.4f, 0.2f, 0.55f, 0.7f, 0.5f, 0.5f };

enum class Mode : int { Engine, Dry, Reference };

inline float clamp01 (float v) noexcept { return std::min (1.0f, std::max (0.0f, v)); }
inline float onePoleCoeff (double seconds, double fs) noexcept { return (float) (1.0 - std::exp (-1.0 / (seconds * fs))); }

// ---------------------------------------------------------------------------------------------------------------------
// TUNE is a dial over station slots, not an RF frequency. Each slot owns an equal arc; the middle 40 % of an arc is
// clean reception, and toward the edges `offCentre` rises to 1, which the engine turns into ring modulation.
struct Dial { int station; float offCentre; float within = 0.5f; };      // within: where in its slot, 0..1 (A72)
inline Dial dial (float tune, int numStations) noexcept
{
    if (numStations <= 1) return { 0, 0.0f };
    const float pos = clamp01 (tune) * (float) numStations;
    const int i = std::min (numStations - 1, (int) pos);
    const float d = std::abs (pos - (float) i - 0.5f) * 2.0f;
    return { i, clamp01 ((d - 0.4f) / 0.6f), pos - (float) i };
}
inline float dialCentre (int station, int numStations) noexcept { return ((float) station + 0.5f) / (float) std::max (1, numStations); }

// ---------------------------------------------------------------------------------------------------------------------
// Environment: every source publishes the same three bounded, already-smoothed values. Only the microphone exists in
// P0; the other slots are placeholders for sources that are NOT implemented. A source that stops publishing goes stale
// and reads as neutral (0), which the engine then glides to.
struct EnvFrame { float level = 0.0f, activity = 0.0f, brightness = 0.0f; };
enum EnvSource : int { kEnvMicrophone, kEnvWeather, kEnvBluetoothRssi, kEnvWifi, kEnvExternalRf, kNumEnvSources };

class EnvBus
{
public:
    void publish (EnvSource s, EnvFrame f, int64_t nowMs) noexcept
    {
        auto& slot = slots[(size_t) s];
        slot.level = clamp01 (f.level); slot.activity = clamp01 (f.activity); slot.brightness = clamp01 (f.brightness);
        slot.stampMs = nowMs;
    }
    void withdraw (EnvSource s) noexcept { slots[(size_t) s].stampMs = -1; }
    bool fresh (EnvSource s, int64_t nowMs) const noexcept
    {
        const auto t = slots[(size_t) s].stampMs.load();
        return t >= 0 && nowMs - t < staleMs;
    }
    /** The strongest fresh value of each feature; neutral when nothing is fresh. */
    EnvFrame read (int64_t nowMs) const noexcept
    {
        EnvFrame f;
        for (int s = 0; s < kNumEnvSources; ++s)
            if (fresh ((EnvSource) s, nowMs))
            {
                f.level = std::max (f.level, slots[(size_t) s].level.load());
                f.activity = std::max (f.activity, slots[(size_t) s].activity.load());
                f.brightness = std::max (f.brightness, slots[(size_t) s].brightness.load());
            }
        return f;
    }
    static constexpr int64_t staleMs = 1500;

private:
    struct Slot { std::atomic<float> level { 0 }, activity { 0 }, brightness { 0 }; std::atomic<int64_t> stampMs { -1 }; };
    std::array<Slot, kNumEnvSources> slots;
};

/** Microphone -> control features. The audio itself goes nowhere else. */
class RoomAnalyser
{
public:
    void prepare (double fs) noexcept
    {
        aEnergy = onePoleCoeff (0.05, fs); aSplit = onePoleCoeff (1.0 / (2.0 * kPi * 2000.0), fs);
        aAttack = onePoleCoeff (0.001, fs); aRelease = onePoleCoeff (0.03, fs); aSlow = onePoleCoeff (0.4, fs);
        activityDecayPerSample = (float) std::exp (-1.0 / (0.25 * fs));
        eTotal = eHigh = lp = fast = slow = activity = 0.0f;
    }

    EnvFrame process (const float* x, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float s = std::isfinite (x[i]) ? x[i] : 0.0f;
            lp += aSplit * (s - lp);
            const float high = s - lp;
            eTotal += aEnergy * (s * s - eTotal);
            eHigh += aEnergy * (high * high - eHigh);
            const float mag = std::abs (s);
            fast += (mag > fast ? aAttack : aRelease) * (mag - fast);
            slow += aSlow * (mag - slow);
            const float onset = clamp01 ((fast / (slow + 1.0e-3f) - 2.0f) * 0.25f);
            activity = std::max (onset, activity * activityDecayPerSample);
        }
        EnvFrame f;
        const float db = 10.0f * std::log10 (eTotal + 1.0e-12f);
        f.level = clamp01 ((db + 60.0f) / 50.0f);          // -60 dBFS .. -10 dBFS RMS
        f.activity = f.level > 0.05f ? activity : 0.0f;    // no onsets out of the noise floor
        f.brightness = f.level > 0.05f ? clamp01 (1.5f * std::sqrt (eHigh / (eTotal + 1.0e-12f))) : 0.0f;
        return f;
    }

private:
    float aEnergy = 0, aSplit = 0, aAttack = 0, aRelease = 0, aSlow = 0, activityDecayPerSample = 0;
    float eTotal = 0, eHigh = 0, lp = 0, fast = 0, slow = 0, activity = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
/** Deterministic stand-in for a broadcast: pings, noise bursts and rests. Labelled LOCAL TEST SOURCE in the UI; it is
    never presented as live radio. Also the fixed input of the DSP tests. */
class TestSource
{
public:
    void prepare (double sampleRate) noexcept { fs = sampleRate; seed = 0x1234567u; pos = 0; env = 0; phase = 0; kind = 0; lp = 0; }
    float next() noexcept
    {
        if (pos-- <= 0)
        {
            pos = (int) (fs * 0.125) * (1 + (int) (rand() % 3));
            kind = (int) (rand() % 4);                                   // 0 rest, 1/2 ping, 3 noise burst
            static constexpr float notes[5] = { 110.0f, 164.81f, 220.0f, 277.18f, 329.63f };
            freq = notes[rand() % 5] * (kind == 2 ? 2.0f : 1.0f);
            env = kind == 0 ? 0.0f : 1.0f;
        }
        env *= (float) std::exp (-1.0 / (0.08 * fs));
        phase += 2.0f * kPi * freq / (float) fs;
        if (phase > 2.0f * kPi) phase -= 2.0f * kPi;
        const float noise = (float) (int32_t) rand() * (1.0f / 2147483648.0f);
        lp += 0.2f * (noise - lp);
        return 0.25f * env * (kind == 3 ? lp * 2.0f : std::sin (phase)) + 0.01f * lp;
    }

private:
    uint32_t rand() noexcept { seed = seed * 1664525u + 1013904223u; return seed; }
    double fs = 48000;
    uint32_t seed = 0;
    int pos = 0, kind = 0;
    float env = 0, phase = 0, freq = 110, lp = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
/** Tuner static: SYNTHESIZED noise that fills the real wait for a station (docs/p0/TUNER-ACCEPTANCE.md). It is not
    received radio, RF or interference from anywhere; only its timing comes from the world (the receiver's state).
    Band-passed noise whose centre wanders slowly, a little hiss, and sparse crackle. Deterministic, no allocation,
    zero-mean, never above 0.9. */
class StaticSource
{
public:
    static constexpr float kPeak = 0.9f;
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        seed = 0x9E3779B9u; counter = 0; s1 = s2 = crackle = 0.0f; wander1 = 0.0f; wander2 = 1.7f;
        crackleDecay = (float) std::exp (-1.0 / (0.0004 * fs));
        crackleChance = (float) (9.0 / fs);                                    // about nine crackles a second
        level = 0.62f * (float) std::sqrt (fs / 48000.0);                      // keeps the band's loudness the same at every sample rate
    }
    float next() noexcept
    {
        if ((counter++ & 31) == 0)                                             // the band's centre drifts between about 0.5 and 3.2 kHz
        {
            wander1 += 32.0f * 2.0f * kPi * 0.13f / (float) fs; if (wander1 > 2.0f * kPi) wander1 -= 2.0f * kPi;
            wander2 += 32.0f * 2.0f * kPi * 0.31f / (float) fs; if (wander2 > 2.0f * kPi) wander2 -= 2.0f * kPi;
            const float centre = 1300.0f * std::exp2 (1.3f * (0.6f * std::sin (wander1) + 0.4f * std::sin (wander2)));
            g = std::tan (kPi * std::min (centre, (float) fs * 0.2f) / (float) fs);
            a1 = 1.0f / (1.0f + g * (g + kDamping));
        }
        const float white = uniform();
        const float v1 = a1 * (s1 + g * (white - s2)), v2 = s2 + g * v1;       // TPT state-variable band-pass
        s1 = 2.0f * v1 - s1;
        s2 = 2.0f * v2 - s2;
        if (0.5f * (uniform() + 1.0f) < crackleChance) crackle = 0.9f * uniform();
        crackle *= crackleDecay;
        return std::min (kPeak, std::max (-kPeak, level * v1 + 0.05f * white + 0.5f * crackle));
    }

private:
    float uniform() noexcept { seed = seed * 1664525u + 1013904223u; return (float) (int32_t) seed * (1.0f / 2147483648.0f); }   // -1 .. 1
    static constexpr float kDamping = 1.0f / 1.4f;
    double fs = 48000;
    uint32_t seed = 0, counter = 0;
    float s1 = 0, s2 = 0, g = 0, a1 = 0, crackle = 0, crackleDecay = 0, crackleChance = 0, wander1 = 0, wander2 = 0, level = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
/** The resonator's models, in their fixed order: their indices are saved and automated. Names provisional (the owner's). */
constexpr int kNumModels = 3;
inline constexpr const char* modelNames[kNumModels] = { "modal", "sympathetic strings", "inharmonic string" };
/** What every shell offers besides the parameters, and saves: Controls::dissolve, decay and drift. Their indices are saved: never reorder. Names provisional. */
constexpr int kNumDissolves = 5, kNumModes = 2;
inline constexpr const char* dissolveNames[kNumDissolves] = { "off", "instead of the resonator", "before the resonator", "after the resonator", "half before, half after" };
inline constexpr const char* feedbackModeNames[kNumModes] = { "strings as upstream", "damps the strings" };
inline constexpr const char* driftModeNames[kNumModes] = { "a position", "a movement" };
/** A saved choice, or this one where none was saved or it makes no sense. */
inline int choiceOr (int fallback, int saved, int count) noexcept { return saved >= 0 && saved < count ? saved : fallback; }

/** KORUPT (docs/p1/KORUPT.md): its five knobs, host parameters after ROOM's (KR-06), and its five choices, saved by name
    (KR-07). Their order is fixed: never reorder. Defaults are upstream's. */
enum KoruptParam : int { kKoruptLevel, kKoruptSquare, kKoruptOscillator, kKoruptSubharmonic, kKoruptRate, kNumKoruptParams };
inline constexpr const char* koruptParamIds[kNumKoruptParams] = { "korupt.level", "korupt.square", "korupt.oscillator", "korupt.subharmonic", "korupt.rate" };
inline constexpr const char* koruptParamNames[kNumKoruptParams] = { "LEVEL", "SQUARE", "OSC", "SUB", "RATE" };      // on KORUPT's panel; hosts show "KORUPT " + these
inline constexpr float koruptParamDefaults[kNumKoruptParams] = { 0.8f, 0.7f, 0.7f, 0.7f, 0.35f };
inline std::array<float, kNumKoruptParams> koruptDefaults() noexcept { std::array<float, kNumKoruptParams> a {}; for (int i = 0; i < kNumKoruptParams; ++i) a[(size_t) i] = koruptParamDefaults[i]; return a; }
enum KoruptChoice : int { kKoruptOscProgram, kKoruptOscRoot, kKoruptSubProgram, kKoruptSubSource, kKoruptMode, kNumKoruptChoices };
inline constexpr const char* koruptChoiceIds[kNumKoruptChoices] = { "korupt.oscProgram", "korupt.oscRoot", "korupt.subProgram", "korupt.subSource", "korupt.mode" };
inline constexpr const char* koruptChoiceTitles[kNumKoruptChoices] = { "OSC", "OSC ROOT", "SUB", "SUB SOURCE", "MODE" };
inline constexpr int koruptChoiceCounts[kNumKoruptChoices] = { 8, 3, 8, 2, 2 };
inline constexpr const char* koruptChoiceNames[kNumKoruptChoices][8] = {
    { "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8" },                   // the oscillator: the input's frequency times n
    { "every cycle", "every 2nd", "every 4th" },                         // which of the input's cycles it locks to
    { "/2", "/3", "/4", "/5", "/6", "/7", "/8", "/9" },                   // the subharmonic: divided by n
    { "the input", "the oscillator" },                                   // what the subharmonic divides
    { "glide", "vibrato" } };
/** The original as written plays this much louder, to match the corrected version's level (+0.06 dB, KORUPT.md section 7). */
inline constexpr float kKoruptOriginalTrim = 1.00693f;
/** KORUPT's four patch outputs leave through a cable this much lower than KORUPT makes them, near the other modules' level
    (docs/p2/ROUTING.md, A31: the owner's starting point for audition, about -18 dB). Its place in the voice is not trimmed. */
inline constexpr float kKoruptOutTrim = 0.12589254f;      // 10^(-18 / 20)

/** LOOP (docs/p1/LOOP.md): its five knobs, host parameters after KORUPT's (LI-05), saved by name; and its six actions,
    MIDI-learnable, never host parameters (automation must never capture) and never saved. Their order is fixed. */
enum LoopParam : int { kLoopLevel, kLoopSpeed, kLoopSize, kLoopDensity, kLoopScan, kNumLoopParams };
inline constexpr const char* loopParamIds[kNumLoopParams] = { "loop.level", "loop.speed", "loop.size", "loop.density", "loop.scan" };
inline constexpr const char* loopParamNames[kNumLoopParams] = { "LEVEL", "SPEED", "SIZE", "DENSITY", "SCAN" };      // on LOOP's panel; hosts show "LOOP " + these
inline constexpr float loopParamDefaults[kNumLoopParams] = { 1.0f, 0.75f, 0.0f, 0.3f, 0.0f };      // SPEED 0.75: unity forward (M2)
inline std::array<float, kNumLoopParams> loopDefaults() noexcept { std::array<float, kNumLoopParams> a {}; for (int i = 0; i < kNumLoopParams; ++i) a[(size_t) i] = loopParamDefaults[i]; return a; }
enum LoopAction : int { kLoopCapture, kLoopPlay, kLoopMark, kLoopNext, kLoopClear, kLoopClearMarkers, kNumLoopActions };      // CLEAR MARKERS (A74), appended
inline constexpr const char* loopActionNames[kNumLoopActions] = { "CAPTURE", "PLAY", "MARK", "NEXT", "CLEAR LOOP", "CLEAR MARKERS" };
inline constexpr const char* loopActionIds[kNumLoopActions] = { "loop.capture", "loop.play", "loop.mark", "loop.next", "loop.clear", "loop.clear_markers" };      // MIDI targets, saved by name (LI-08)
/** The mixer (docs/p2/ROUTING.md, section 5): each channel's LEVEL, PAN and MUTE, host parameters after LOOP's (RT-11,
    version hint 6), MIDI-learnable, saved by name. MUTE is a switch, on from 0.5. Their order is fixed. */
enum MixerParam : int { kMixLevel1, kMixLevel2, kMixLevel3, kMixLevel4, kMixPan1, kMixPan2, kMixPan3, kMixPan4, kMixMute1, kMixMute2, kMixMute3, kMixMute4, kNumMixerParams };
constexpr int kNumChannels = 4;
inline constexpr const char* mixerParamIds[kNumMixerParams] = { "mixer.level_1", "mixer.level_2", "mixer.level_3", "mixer.level_4", "mixer.pan_1", "mixer.pan_2", "mixer.pan_3",
                                                                "mixer.pan_4", "mixer.mute_1", "mixer.mute_2", "mixer.mute_3", "mixer.mute_4" };
inline constexpr const char* mixerParamNames[kNumMixerParams] = { "LEVEL 1", "LEVEL 2", "LEVEL 3", "LEVEL 4", "PAN 1", "PAN 2", "PAN 3", "PAN 4", "MUTE 1", "MUTE 2", "MUTE 3", "MUTE 4" };   // hosts show "MIXER " + these
inline constexpr float mixerParamDefaults[kNumMixerParams] = { 0.75f, 0.75f, 0.75f, 0.75f, 0.5f, 0.5f, 0.5f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f };      // unity, centre, on (MX-01)
inline std::array<float, kNumMixerParams> mixerDefaults() noexcept { std::array<float, kNumMixerParams> a {}; for (int i = 0; i < kNumMixerParams; ++i) a[(size_t) i] = mixerParamDefaults[i]; return a; }
/** DRIFT A and B (docs/p2/DRIFT-AUDIT.md, C3.2): each generator's SPEED, RANGE, OFFSET and MIX, the original's controls at its
    defaults and in its ranges (MIX -1 .. +1, the others 0 .. 1). Host parameters after the mixer's (version hint 7), MIDI-learnable,
    saved by name. Their order is fixed */
enum DriftParam : int { kDriftASpeed, kDriftARange, kDriftAOffset, kDriftAMix, kDriftBSpeed, kDriftBRange, kDriftBOffset, kDriftBMix, kNumDriftParams };
inline constexpr const char* driftParamIds[kNumDriftParams] = { "drift_a.speed", "drift_a.range", "drift_a.offset", "drift_a.mix",
                                                                "drift_b.speed", "drift_b.range", "drift_b.offset", "drift_b.mix" };
inline constexpr const char* driftParamNames[kNumDriftParams] = { "A SPEED", "A RANGE", "A OFFSET", "A MIX", "B SPEED", "B RANGE", "B OFFSET", "B MIX" };      // hosts show "DRIFT " + these
inline constexpr float driftParamDefaults[kNumDriftParams] = { 0.38f, 0.72f, 0.5f, 0.0f, 0.38f, 0.72f, 0.5f, 0.0f };      // Drift.hpp's
inline constexpr float driftParamMin (int i) noexcept { return i % 4 == 3 ? -1.0f : 0.0f; }      // MIX is signed; the maximum is 1 for each
inline std::array<float, kNumDriftParams> driftDefaults() noexcept { std::array<float, kNumDriftParams> a {}; for (int i = 0; i < kNumDriftParams; ++i) a[(size_t) i] = driftParamDefaults[i]; return a; }
inline constexpr const char* driftSeedIds[2] = { "drift_a.seed", "drift_b.seed" };      // saved, never a parameter (C3.8)

/** The P1 instrument with DISSOLVE nowhere and ROOM off, as its cables (Migrate.h): what a Controls plays until it is
    given a patch, as before Stage 2 (docs/p2/ROUTING.md, section 16.2). Built once. */
inline const RoutingPlan& legacyPlan()
{
    static const RoutingPlan p = RoutingPlan::fromGraph (legacyInstrument().graph);      // ponytail: a static's first use takes a lock; Engine::prepare makes it
    return p;
}

struct Controls
{
    float p[kNumParams] = {};
    Mode mode = Mode::Engine;
    float detune = 0.0f;   // Dial::offCentre
    float tuneWithin = 0.5f;      // Dial::within: where TUNE sits in its station's slot, 0..1 (A72: TUNE's input moves it there)
    float gap = 0.0f;      // Radio::tuneGap: 0 = the station is playing, 1 = the receiver is fetching the one just asked for
    int request = 0;       // Radio::request: changes with every station request, so each one gets its own static
    int model = 0;         // the resonator: 0 = modal, 1 = sympathetic strings, 2 = inharmonic string (RingsVoice::Model)
    // Selectable in every shell and saved (docs/p1/RINGS-R8.md):
    int decay = 0;         // FEEDBACK in the sympathetic strings, whose own decay upstream keeps near 10 s: 0 = as upstream, 1 = their output is damped with it
    int drift = 0;         // DRIFT in the resonator: 1 = movement around a fixed position, anything else = its position, which stays
    // What the instrument plays, not offered as a choice. The values here are what the gates were registered with:
    int stereo = 0;        // the modal model near DRIFT's centre, where upstream's right output is silent: 1 = step over it, anything else = as upstream
    int strum = 0;         // what a hit in STRIKE adds: 2 = a pluck beside the broadcast, which sounds as without it, as strong as the hit, its DEPTH and COUPLE; 0 = nothing; 1 = upstream's own pluck
    int staging = 1;       // DISSOLVE B's loop: 1 = saturating lower (kKneeAfter); 0 = as auditioned at R6, which the gates compare with
    static constexpr int kPlayedStereo = 1, kPlayedStrum = 2, kPlayedDissolve = 4, kPlayedStrikeResponse = 2;      // what the instrument plays, and DISSOLVE's old place in "WILDBAND" (docs/p1/OWNER-R7-AUDITION.md)
    int strikeResponse = 0;   // how the steady excitation backs off for hits (docs/p0/STRIKE-RESPONSE.md): 0 = Held, as the gates were registered, 1 = Fast, 2 = Organic, which is what is played
    EnvFrame room;         // EnvBus::read (the microphone, not ROOM)
    // ROOM, the filter, delay and reverb (docs/p1/ROOM.md): the nine are controls
    std::array<float, kNumSpaceParams> sp = spaceDefaults();
    int spaceClear = 0;    // changes with every press of CLEAR (ROOM only)
    // Each processor's own switch (Stage 2, A51; D3): 1 on, anything else bypassed: its main output is its input, its DSP
    // stopped. Saved with the patch (PatchState), but KORUPT's, which is a host's setting (docs/p1/KORUPT.md, KD2)
    int korupt = 0, dissolveA = 0, dissolveB = 0, reference = 1;
    std::array<int, 3> spaceOn {};      // FILTER, DELAY and REVERB
    float wetA = 1.0f, wetB = 1.0f;     // how much of each DISSOLVE's grains its output carries (Q2)
    float voiceLevel = 1.0f;            // VOICE WET's LEVEL (Q6)
    bool strikeHeld = false;      // PR-4 (D21, A67): the shell's PANIC hold on STRIKE's plucks, until the user restarts a source; its edges consumed, never queued
    int mic = 0;           // MIC's audio input (docs/p2/ROUTING.md, A18): 1 = on, while the shell hands the engine a stream; anything else, off. Never saved
    std::array<float, kNumKoruptParams> kp = koruptDefaults();
    std::array<int, kNumKoruptChoices> kc {};      // each within koruptChoiceCounts; anything else counts as 0
    bool koruptOriginal = false;
    // LOOP (docs/p1/LOOP.md): the five knobs are controls; each action is a counter that changes with every press, applied
    // at the next control tick (one of each per tick at most), never saved
    std::array<float, kNumLoopParams> lp = loopDefaults();
    std::array<int, kNumLoopActions> la {};
    int loopOverdub = 0;      // LOOP's OVERDUB switch (LD12): how CAPTURE records into a loop that is there. A setting, not an action
    std::array<float, kNumMixerParams> mx = mixerDefaults();      // the mixer (section 5): LEVEL, PAN, MUTE (on from 0.5)
    std::array<float, kNumDriftParams> dp = driftDefaults();      // DRIFT A's and B's knobs (C3.2)
    RoutingPlan plan = legacyPlan();
};

/** A patch's modules' settings, apart from its cables' plan (which a shell derives once per change: Instrument) */
inline void applySettings (const PatchState& s, Controls& c) noexcept
{
    c.dissolveA = s.dissolveA; c.dissolveB = s.dissolveB; c.reference = s.reference;
    c.wetA = s.wetA; c.wetB = s.wetB; c.voiceLevel = s.voiceLevel; c.spaceOn = s.spaceOn;
}
/** A patch, as the engine is given it: its cables' plan and its modules' settings */
inline void apply (const PatchState& s, Controls& c) noexcept
{
    c.plan = RoutingPlan::fromGraph (s.graph);
    applySettings (s, c);
}
/** "WILDBAND", the factory patch: the accepted instrument as cables (RT-32), DISSOLVE half before and half after */
inline PatchState wildbandPatch() { return legacyInstrument (Controls::kPlayedDissolve); }

/** The three configurations (EXPLICIT-PATCHING.md, section 4), as the shells hold them: Clear and New explicit, "WILDBAND"
    in the older form it migrates from, which the patch bay edits until the patch field (step 2c) */
enum class Factory { Clear, New, Wildband };
inline HeldPatch factoryPatch (Factory f)
{
    if (f == Factory::Wildband) return { Legacy { legacyDefault(), 0, Controls::kPlayedDissolve } };
    return { {}, f == Factory::New ? newPatch() : PatchState {}, true };
}

/** What the standalone's `labVoice` setting (before P1-R: 0 = original resonator, 1 = Dissolve, 2 = Dissolve into it, 3..5 = Rings) means now.
    The original resonator is gone by decision; what replaces it is the default model. */
struct SavedVoice { int model, dissolve; };
inline SavedVoice fromLabVoice (int v) noexcept { return v >= 3 && v <= 5 ? SavedVoice { v - 3, 0 } : v == 1 || v == 2 ? SavedVoice { 0, v } : SavedVoice { 0, 0 }; }

/** The inputs that wait for the resonator (RT-38): VOICE WET's two, VOICE BLEND's two and the mixer's four */
inline constexpr int kAligned[] = { kVoiceWetEngineIn, kVoiceWetReferenceIn, kResAudioIn, kVoiceBlendWetIn, kMixerIn1, kMixerIn2, kMixerIn3, kMixerIn4 };
constexpr int kNumAligned = 8, kFirstMixerAligned = 4;
/** RT-38 (RD9 extended): the alignable inputs that wait `late`, to align them with what passed through the resonator: those
    with cables, none of them from an aligning step (RINGS, VOICE WET, VOICE BLEND) or one downstream of it. Paths summed at
    an input are not aligned with each other (RD9) */
inline std::array<bool, kNumAligned> alignedInputs (const RoutingPlan& p) noexcept
{
    Mask after = maskBit (kStepRings) | maskBit (kStepVoiceWet) | maskBit (kStepVoiceBlend);
    for (bool grew = true; grew;)
    {
        grew = false;
        p.forEachEdge ([&] (int from, int to, bool) { if (inMask (after, from) && ! inMask (after, to)) { after |= maskBit (to); grew = true; } });
    }
    std::array<bool, kNumAligned> a {};
    for (int k = 0; k < kNumAligned; ++k)
    {
        const int i = kAligned[k] - kFirstInput;
        bool fromAfter = false;
        for (int s = 0; s < kMaxFanIn && p.source[i][s] >= 0; ++s) fromAfter = fromAfter || inMask (after, stepOf (p.source[i][s]));
        a[(size_t) k] = p.source[i][0] >= 0 && ! fromAfter;
    }
    return a;
}
/** The mixer's channels among them (RD9) */
inline std::array<bool, kNumChannels> alignedChannels (const RoutingPlan& p) noexcept
{
    const auto a = alignedInputs (p);
    return { a[kFirstMixerAligned], a[kFirstMixerAligned + 1], a[kFirstMixerAligned + 2], a[kFirstMixerAligned + 3] };
}

class Engine
{
public:
    static constexpr float kCeiling = 0.89f;   // about -1 dBFS; the output never exceeds it
    static constexpr int kControlInterval = 16;
    /** A pluck from STRIKE IN (A72, OD-11): one strength, whatever its source or COUPLE (no trigger input is scaled by COUPLE).
        0.6 is what a full-scale hit into STRIKE's CV gives at COUPLE 0.6; 0.4, COUPLE's default, was "too soft" (the owner,
        A74). Provisional: the owner's audition decides */
    static constexpr float kStrikeTriggerVelocity = 0.6f;
    /** VOICE WET's level by DISSOLVE's old place (Migrate.h) */
    static constexpr const auto& kTrim = kVoiceTrim;
    /** The one thing R8 changed of those levels (docs/p1/RINGS-R8.md): after the resonator, whose output is some 10 dB lower than a broadcast, DISSOLVE's loop
        saturates at a quarter, not at 1, so that what builds up there does not rely on the safety clip. Stations sound as they did. DISSOLVE B's (A51) */
    static constexpr float kKneeAfter = 4.0f;

    void prepare (double sampleRate)
    {
        (void) legacyPlan();
        fs = sampleRate;
        refSize = (int) (fs * kRefDelaySeconds) + 4;
        for (auto& d : refDelay) d.assign ((size_t) refSize, 0.0f);
        aParam = onePoleCoeff (0.015, fs); aMode = onePoleCoeff (0.03, fs);
        aMod = onePoleCoeff (0.02, fs / kControlInterval);
        driftRate = (float) (fs / kControlInterval);      // DRIFT runs once a control interval (C3.6): its trajectory goes on across a new rate
        tunerStatic.prepare (fs);
        dissolve.prepare (fs);
        after.prepare (fs);
        rings.prepare (fs);
        roomSection.prepare (fs);
        switchStep = (float) (1.0 / (kSwitchSeconds * fs));
        korupt.prepare ((float) fs);
        gateStep = (float) (1.0 / (0.005 * fs));            // RD10: 5 ms
        loop.corrections = loop::Corrections::all();      // what the candidate plays (LD5)
        loop.prepare (fs);                                 // at the same rate it keeps the loop as it is; at another it empties (LD8)
        loopRuns = loop.capturing() || loop.sounding();
        loopRanBefore = loopRuns;      // a loop kept across a prepare (LD8) is not a start (A57)
        late = rings.latency();
        waiting.assign ((size_t) late, {});
        for (auto& a : alignLine) a.assign ((size_t) (2 * std::max (late, 1)), 0.0f);      // RT-38: the alignment lines
        alignAt = 0;
        std::fill (drain, drain + kNumAligned, 0);
        gapSeconds = 0.0f;
        staticMuted = false;
        strikeRelease = (float) std::exp (-1.0 / (2.0 * fs / kControlInterval));
        strikeReleaseFast = (float) std::exp (-1.0 / (0.25 * fs / kControlInterval));
        strikeReleaseOrganic = (float) std::exp (-1.0 / (1.5 * fs / kControlInterval));
        aEaseUp = onePoleCoeff (0.35, fs / kControlInterval);
        aEaseDown = onePoleCoeff (1.2, fs / kControlInterval);
        aFast = onePoleCoeff (0.002, fs); aFastRel = onePoleCoeff (0.06, fs); aSlow = onePoleCoeff (0.3, fs);
        aLoopAttack = onePoleCoeff (0.001, fs); aLoopRelease = onePoleCoeff (0.1, fs);      // LOOP's ENV: the original's 1 ms and 100 ms (A72)
        reset();
    }

    /** PANIC: clears all audio state, and keeps the tuner static silent until the current retune has finished or the
        player asks for another station. */
    void panic() noexcept
    {
        reset();
        staticMuted = true;
        micHeld = true;          // MIC stays off until its control has been seen off and then on again (A18)
        for (auto& m : meterChannel) m = 0.0f;      // MX-04
        loop.panic();      // LOOP: exact silence, the loop kept, STOPPED until PLAY (IR8); reset() leaves it as it is (LD8)
        sliceHeld = true;      // PR-2: its slice trigger held until the user's PLAY restarts LOOP, or CAPTURE completes a new loop
        loopRuns = loopRanBefore = false;
    }

    /** A restore: the sample-and-hold's value is not saved, so it is 0 again (C4.3, C4.6). Audio thread */
    void clearHold() noexcept { shHeld = 0.0f; cvNow[kShHoldOut - kFirstCvOut] = 0.0f; }
    /** A restore: DRIFT A and B start again from the seeds it gives (C3.8, D6); nothing else restarts them. Audio thread */
    void restartDrift (float seedA, float seedB) noexcept { driftGen[0].restart (seedA); driftGen[1].restart (seedB); showDrift(); }
    /** The seed generator `g` (0, 1) last restarted from: a restore's, or a RESEED's (A72). Audio thread */
    float driftSeed (int g) const noexcept { return driftGen[g].seed; }
    /** Clears all audio state; controls keep their values. Safe on the audio thread. */
    void reset() noexcept
    {
        staticGain = 0.0f;
        if (aHeard || aRuns) dissolve.reset();      // (1-2 MB: only if it has been used since it was last cleared)
        if (bHeard || bRuns) after.reset();
        aHeard = bHeard = false;
        rings.reset();
        roomSection.clear();      // ROOM: exact silence at once (RM-09, RM-11)
        for (int k = 0; k < 3; ++k) { roomE[k] = roomET[k] = 0.0f; roomRuns[k] = false; }
        korupt.reset();           // KORUPT: empty, and silent on silence in the corrected version (KR-05)
        koruptE = koruptET = 0.0f; koruptRuns = false;
        eA = eAT = eB = eBT = eR = eRT = 0.0f;
        clearReference();
        refRuns = false;
        micW = micT = 0.0f;
        restIn = late; bIn = 0;      // DISSOLVE B: from its first tick, where it is on (RT-35: bypassed, it never runs)
        strikeHits.reset(); hitScan = hitPeak = 0.0f; wander[0] = 0.0f; wander[1] = 1.7f;
        std::fill (waiting.begin(), waiting.end(), Waiting {});
        for (auto& a : alignLine) std::fill (a.begin(), a.end(), 0.0f);      // A3
        std::fill (drain, drain + kNumAligned, 0);
        waitAt = 0;
        tick = 0; ringPhase = 0.0f; rFast = rSlow = bFast = bSlow = 0.0f;      // TUNE's ring modulator and the radio's two followers, as before Stage 2
        static_assert (kDriftAIn + 2 * kNumDriftInputs == kDriftBMixIn + 1);      // DRIFT's ten together: what they hear is kept (C3.9), with DRIFT and HOLD's outputs
        std::fill (mod.begin(), mod.begin() + (kDriftAIn - kFirstInput), 0.0f);
        std::fill (mod.begin() + (kDriftBMixIn + 1 - kFirstInput), mod.end(), 0.0f);      // and every input after them
        strikeSeen = strikeEase = strikePlugged = 0.0f;
        loopEnv = 0.0f; loopEndsSeen = loop.ends();      // LOOP's ENV at 0 and no END> for an end before (A72): PANIC drops it
        wire = {};
        std::fill (cvNow, cvNow + kNumCvOuts, 0.0f);
        showDrift();
        cvNow[kShHoldOut - kFirstCvOut] = shHeld;
        live = next;                                         // nothing to fade: the plan waited for is adopted
        for (auto& g : gate) g = 1.0f;
        for (auto& g : gateT) g = 1.0f;
        gating = false;
        planChanged = false;
        first = true;
    }

    /** `radioL/R`: the live source. `local`: the test source (mono). Which of them is heard is up to the patch. */
    void process (const float* radioL, const float* radioR, const float* local, float* outL, float* outR, int n, const Controls& c) noexcept
    {
        process (radioL, radioR, local, nullptr, nullptr, outL, outR, n, c);
    }
    /** With MIC's audio (A18): `micL` and `micR` (the same for a mono input), or null for none. The plug-ins hand it none. */
    void process (const float* radioL, const float* radioR, const float* local, const float* micL, const float* micR, float* outL, float* outR, int n, const Controls& c) noexcept
    {
        micFed = micL != nullptr;
        if (first) { snapControls (c); first = false; }
        if (loopSnap) { for (int a = 0; a < kNumLoopActions; ++a) lastLoopAction[a] = c.la[(size_t) a]; loopSnap = false; }

        bool bad = false;
        float peak = 0.0f;

        for (int s = 0; s < n; ++s)
        {
            if (tick-- <= 0) { tick = kControlInterval - 1; updateTargets (c); keepVoices (c); }
            smooth();
            // the controls that wait for the resonator with what they act on: VOICE WET's, VOICE BLEND's, DISSOLVE B's and
            // the master's LEVEL (RT-38; D4)
            now = { pc[kMix], pc[kLevel], modeW[0], modeW[1], modeW[2], levelW, stagingW, eB * wetBW, dissolveNow };
            if (late > 0)
            {
                std::swap (now, waiting[(size_t) waitAt]);
                if (++waitAt == late) waitAt = 0;
            }

            // Each processor, in the plan's order, reads its cables and nothing else (A51). ROOM's clock runs once a
            // sample, before and after, wherever its three are (RD15). The master comes last, where no patch reaches it.
#ifdef WILDBAND_ENGINE_PROBE
            std::fill (heardL, heardL + kNumInputs, 0.0f); std::fill (heardR, heardR + kNumInputs, 0.0f);
#endif
            const bool room = roomRuns[0] || roomRuns[1] || roomRuns[2];
            micW = micT > micW ? std::min (micT, micW + gateStep) : std::max (micT, micW - gateStep);      // 5 ms, on and off (A18)
            micL_ = micFed ? micW * sanitize (micL[s]) : 0.0f; micR_ = micFed ? micW * sanitize (micR != nullptr ? micR[s] : micL[s]) : 0.0f;
            if (room) roomSection.begin();
            for (const auto step : live.order) run (step, radioL[s], radioR[s], local[s]);
            if (room) roomSection.end();
            if (late > 0 && ++alignAt == late) alignAt = 0;
            master (outL[s], outR[s]);
            bad = bad || ! std::isfinite (outL[s]) || ! std::isfinite (outR[s]);
            peak = std::max (peak, std::max (std::abs (outL[s]), std::abs (outR[s])));
#ifdef WILDBAND_ENGINE_PROBE
            if (eachSample) eachSample (*this);
#endif
        }

        if (bad) // cannot happen by construction (every state is bounded); if it ever does, fail silent rather than loud
        {
            reset();
            std::fill (outL, outL + n, 0.0f);
            std::fill (outR, outR + n, 0.0f);
            faults.fetch_add (1);
            peak = 0.0f;
        }
        meterRadioLevel = radioLevel(); meterRadioActivity = radioActivity(); meterOut = peak; meterStatic = staticGain;
        const float fall = std::exp (-(float) n / (0.3f * (float) fs));
        for (int ch = 0; ch < kNumChannels; ++ch)
        {
            meterChannel[(size_t) ch] = std::max (bad ? 0.0f : chanPeak[ch], fall * meterChannel[(size_t) ch].load (std::memory_order_relaxed));
            chanPeak[ch] = 0.0f;
        }
        const loop::State ls = loop.state();
        loopState = (int) ls; loopSeconds = (float) ((double) loop.capturedFrames() / fs);
        loopSplice = loop.splices().current() + 1; loopSplices = loop.splices().count();
        loopStatic = loopHasStatic && ls != loop::State::empty; loopEmptied = loop.emptiedByRate();
        publishLoopView();
    }

    /** Samples between input and output through the resonator, and of every path the alignment waits (RT-38). Depends on the sample rate only. */
    int latency() const noexcept { return late; }
    /** What the resonator is told at this moment (tests, telemetry). */
    const RingsPath::Params& resonator() const noexcept { return ringsP; }
    float strikeBackoff() const noexcept { return strikePlugged; }                     // 0..1: how far the steady excitation is backed off (tests, LAB)
    size_t dissolveMemoryBytes() const noexcept { return dissolve.memoryBytes() + after.memoryBytes(); }
    size_t roomMemoryBytes() const noexcept { return roomSection.memoryBytes(); }
    /** Whether a processor's DSP runs (D3, RT-33): where a cable hears it, and, for one with a switch, on or fading. VOICE
        WET, VOICE BLEND and the mixer run where they are heard; the sources and the master always (tests) */
    bool running (int node) const noexcept
    {
        switch (node)
        {
            case kNodeLoop:       return loopRuns;
            case kNodeKorupt:     return koruptRuns;
            case kNodeDissolve:   return aRuns;
            case kNodeDissolveB:  return bRuns;
            case kNodeRings:      return ringsRunning;
            case kNodeReference:  return refRuns;
            case kNodeFilter: case kNodeDelay: case kNodeReverb: return roomRuns[node - kNodeFilter];
            case kNodeVoiceWet: case kNodeVoice: case kNodeMixer: return hears[node];
            default:              return true;
        }
    }
    bool koruptRunning() const noexcept { return koruptRuns; }      // tests
    bool loopRunning() const noexcept { return loopRuns; }          // tests
    bool roomRunning() const noexcept { return roomRuns[0] || roomRuns[1] || roomRuns[2]; }      // tests
    bool dissolveRunningNow() const noexcept { return aRuns; }      // tests (DISSOLVE A)
    bool resonatorRunning() const noexcept { return ringsRunning; }
    /** An audio output's last sample, left (0) or right (1) (tests). */
    float output (int port, int side) const noexcept
    {
        if (port >= 0 && port < kFirstCvOut) return side == 0 ? wire.l[port] : wire.r[port];
        return port >= kFirstCvOut && port < kFirstTrigOut ? cvNow[port - kFirstCvOut] : 0.0f;
    }
    const loop::Loop& looper() const noexcept { return loop; }      // tests
#ifdef WILDBAND_ENGINE_PROBE
    /** Tests only, never compiled into the instrument (docs/p2/ROUTING.md, A16): each audio input as its module read it this
        sample, after RD10's gate (0 if nothing read it), and a call after each sample, so that a test reads inputs and
        outputs sample by sample at any block size. No sample changes. */
    float heard (int input, int side) const noexcept { return side == 0 ? heardL[input - kFirstInput] : heardR[input - kFirstInput]; }
    /** Tests only (A47, A57): the plan in use, as RD10 adopted it, not the one requested */
    const RoutingPlan& adoptedPlan() const noexcept { return live; }
    std::function<void (const Engine&)> eachSample;
    /** Tests only (A29, A30): what an input reads this sample, replaced after RD10's gate (a replay of a recorded input, or a
        gain in a loop for RT-07's positive control). Unset, it changes nothing */
    std::function<void (int input, float& l, float& r)> replace;
    /** Tests and the lab only (A31): the trim on KORUPT's SQUARE, OSC and SUB; at 1, untrimmed, to compare with */
    float koruptOutTrim = kKoruptOutTrim;
    /** The lab only (A31): what an output carries, changed as it is written (a DC blocker under evaluation). A step may write
        its output more than once a sample (zero first, then its value): the last write stands. Unset, it changes nothing */
    std::function<void (int output, float& l, float& r)> shape;
#else
    static constexpr float koruptOutTrim = kKoruptOutTrim;
#endif
    /** A restore (LI-06): LOOP empties (after its fade, if it sounds). A press counted before it is not a press (LP-04). Audio thread, before process. */
    void clearLoop() noexcept
    {
        loop.clear();
        loopRuns = loop.capturing() || loop.sounding();
        loopSnap = true;
    }
    std::atomic<int> faults { 0 };
    // LOOP's status, for the panel (loop::State; seconds captured; splice k of n; tuner static in it; emptied by a rate change)
    std::atomic<int> loopState { 0 }, loopSplice { 0 }, loopSplices { 0 };
    /** PR-4 (the owner, A67's review): PLAY presses, button or MIDI, that started LOOP playing. Only LOOP's PLAY action counts:
        no trigger (step 4's) ever does. Audio thread; the instrument's callback reads it */
    std::atomic<int> loopStarts { 0 };
    /** RADIO's PREV (0) and NEXT (1) trigger inputs (A74; C6.2): the events accepted since the shell last took them
        (Instrument::takeRadioSteps). The audio thread only counts them; nothing here hears or changes the radio */
    std::atomic<int> radioSteps[2] { 0, 0 };
    std::atomic<float> loopSeconds { 0 };
    std::atomic<bool> loopStatic { false }, loopEmptied { false };

    // LOOP's editor (docs/p1/LOOP-EDITOR.md). The overview: each bin the largest |L| or |R| of its frames, the bins spread over
    // the reel's capacity; only those below the captured length mean anything. The snapshot, once per callback. The edits:
    // one taken per control tick when no gesture waits on a fade; dropped when the queue is full, refused when stale
    static constexpr int kLoopBins = 4096;
    std::array<std::atomic<float>, kLoopBins> loopOverview {};
    Mailbox<LoopView> loopView;                     // read by the UI thread only
    std::atomic<int> loopEditsDropped { 0 }, loopEditsRefused { 0 };
    /** The UI thread: an edit for the audio thread. False if the queue is full (counted). */
    bool editLoop (const loop::Edit& e) noexcept
    {
        if (loopEdits.push (e))
            return true;
        loopEditsDropped.fetch_add (1);
        return false;
    }
    std::atomic<float> meterRadioLevel { 0 }, meterRadioActivity { 0 }, meterOut { 0 }, meterStatic { 0 };
    /** The mixer's meters (MX-04): each channel's peak after LEVEL, PAN and MUTE, held per block and decaying (20 dB in
        about 0.7 s); PANIC clears them */
    std::array<std::atomic<float>, kNumChannels> meterChannel {};

private:
    static constexpr double kRefDelaySeconds = 0.33;
    static constexpr double kSwitchSeconds = 0.02;      // every processor's switch crosses in 20 ms (D5, KR-03)
    static float sanitize (float x) noexcept { return std::isfinite (x) ? std::min (4.0f, std::max (-4.0f, x)) : 0.0f; }
public:
    /** RD12: the limit on an audio cable's read, 12 (the owner's R3 decision, A58; 4 before). CV and trigger cables keep
        `sanitize`'s 4; a non-finite sample is 0 at any limit */
    static constexpr float kAudioCableLimit = 12.0f;
#ifdef WILDBAND_ENGINE_PROBE
    /** Tests only, never in the instrument (RD12's investigation, A57): the limit on an audio cable's read, the product's
        unless a test sets it */
    static inline float cableLimit = kAudioCableLimit;
    /** Tests only (RD12's census, A57): with `census` set, for each audio input (index: input - kFirstInput), the largest
        cable value it read before the limit, its cable reads beyond the limit (a side of a cable, a sample), its
        non-finite reads, the largest summed read, and the most cables it read at once (fan-in). Off, nothing is counted;
        one thread at a time while on */
    static inline bool census = false;
    static inline std::array<float, kNumInputs> censusPeak {}, censusSum {};
    static inline std::array<uint64_t, kNumInputs> censusOver {}, censusBad {};
    static inline std::array<int, kNumInputs> censusFan {};
    /** Tests only (A66): what a control input hears, smoothed, before COUPLE and its knob */
    float modOf (int input) const noexcept { return mod[(size_t) (input - kFirstInput)]; }
    /** Tests only (A67): the sample-and-hold's value, and the events each trigger output has sent */
    float holdOf() const noexcept { return shHeld; }
    int trigCount (int port) const noexcept { return fired[port - kFirstTrigOut]; }
    /** Tests only (A69): STRIKE's last pluck (strum 2), its count and velocity */
    int pluckCount() const noexcept { return ringsP.hits; }
    float pluckVelocity() const noexcept { return ringsP.velocity; }
    /** Tests only: what RADIO's HITS trigger output heard at the last control interval (the broadcast, without the static) */
    float broadcastOf() const noexcept { return broadcastNow; }
    float broadcastNow = 0.0f;
    int fired[kNumTrigOuts] {};
    /** Tests only (A69): LOOP's slice trigger. Events past its 20 ms, held or not, and those past the hold too, whatever LOOP
        then does; and a value read in place of its cable when not negative */
    int sliceHeard = 0, slicePassed = 0;
    float slicePush = -1.0f;
    /** Tests only (A72): read in place of NEXT IN's and MARK IN's cables when not negative */
    float nextPush = -1.0f, markPush = -1.0f, unmarkPush = -1.0f;
    float strikePush = -1.0f, clearPush = -1.0f;      // A72, step 6: STRIKE IN's and CLEAR IN's signal, when >= 0
    float reseedPush[2] = { -1.0f, -1.0f };           // and DRIFT A's and B's RESEED
    /** Tests only (A72): KORUPT's five targets, and its two programs as the engine set them */
    const float* koruptTargets() const noexcept { return koruptTo; }
    const float* loopTargets() const noexcept { return loopTo; }
    /** Step 5's sixteen targets, in their ports' order: the detune, STATIC, MIX, COUPLE, DISSOLVE A's and B's WET, VOICE WET's
        LEVEL, the mixer's LEVEL 1 to 4 and PAN 1 to 4, the master's LEVEL */
    std::array<float, 16> mainTargets() const noexcept
    { return { detuneT, pt[kStatic], pt[kMix], pt[kCouple], wetAT, wetBT, levelT, mixT[0], mixT[1], mixT[2], mixT[3], mixT[4], mixT[5], mixT[6], mixT[7], pt[kLevel] }; }
    std::array<int, 2> koruptPrograms() const noexcept { return { korupt.params.oscillatorProgram, korupt.params.subharmonicProgram }; }
#else
    static constexpr float cableLimit = kAudioCableLimit;
#endif
    /** A cable's read (RD12): an audio cable's limited to `cableLimit`, a CV or trigger cable's to 4, a non-finite sample 0 */
    static float cable (float x, bool audio) noexcept
    {
        const float m = audio ? cableLimit : 4.0f;
        return std::isfinite (x) ? std::min (m, std::max (-m, x)) : 0.0f;
    }
private:
    float radioLevel() const noexcept { return clamp01 ((20.0f * std::log10 (rSlow + 1.0e-6f) + 50.0f) / 40.0f); } // -50 .. -10 dBFS
    float radioActivity() const noexcept { return clamp01 ((rFast - rSlow) / (rSlow + 0.01f)); }
    float broadcastActivity() const noexcept { return clamp01 ((bFast - bSlow) / (bSlow + 0.01f)); }      // HITS without the static

    // ---- the patch's wires (A3, A9): each audio output's last sample, kept from one sample to the next, so that a read one
    // sample late (LOOP's input) finds it
    struct Wire { float l[kFirstCvOut] {}, r[kFirstCvOut] {}; };
    Wire wire;
    float cvNow[kNumCvOuts] {};      // the control outputs: the radio's and the room's at the control rate, KORUPT's every sample
    float trigNow[kNumTrigOuts] {};  // the trigger outputs, this control interval: 1 for an event (C5.1)
    TriggerDetector radioHitsTrig, roomHitsTrig;      // HITS's trigger outputs (C5.2)
    TriggerInput shTrigger { 0.010f };                // the sample-and-hold's TRIGGER IN: 10 ms (C5.4)
    TriggerInput loopTrigger { 0.020f };              // LOOP's PLAY IN: 20 ms, two N3 fades (C7.7, D11)
    TriggerInput loopNextTrigger { 0.020f }, loopMarkTrigger { 0.020f }, loopUnmarkTrigger { 0.020f };      // LOOP's NEXT IN and MARK IN (A72), CLEAR MARKERS IN (A74): 20 ms
    TriggerInput strikeTrigger { 0.080f }, spaceClearTrigger { 0.020f };      // STRIKE IN: STRIKE's own 80 ms; CLEAR IN: 20 ms (A72, step 6)
    TriggerInput radioTrigger[2] { TriggerInput { 0.150f }, TriggerInput { 0.150f } };       // RADIO's PREV and NEXT: 150 ms (C6.5; A74)
    TriggerInput reseedTrigger[2] { TriggerInput { 0.020f }, TriggerInput { 0.020f } };      // DRIFT A's and B's RESEED: 20 ms
    bool sliceHeld = false;                           // PR-2: set by PANIC, cleared only by a PLAY that restarts LOOP or a CAPTURE that completes a new loop (PR-3)
    float shHeld = 0.0f;                              // its value (C4.2): not saved (C4.6), kept through PANIC (C4.4)
    drift::Generator driftGen[2] { drift::Generator { drift::kSeedA }, drift::Generator { drift::kSeedB } };      // DRIFT A and B (C3.1)
    float driftRate = 3000.0f;                        // the control rate (C3.6)
    /** DRIFT's A, B and C, as the generators hold them (C3.4, C3.5) */
    void showDrift() noexcept
    {
        cvNow[kDriftAOut - kFirstCvOut] = driftGen[0].out;
        cvNow[kDriftBOut - kFirstCvOut] = driftGen[1].out;
        cvNow[kDriftCOut - kFirstCvOut] = drift::normalizedSum (driftGen[0].out, driftGen[1].out);
    }
    bool strikeHeld = false;                          // PR-4: Controls::strikeHeld, at the control rate
    void put (int output, float l, float r) noexcept
    {
#ifdef WILDBAND_ENGINE_PROBE
        if (shape) shape (output, l, r);
#endif
        wire.l[output] = l; wire.r[output] = r;
    }
    void glide20 (float& e, float target) const noexcept { e = target > e ? std::min (target, e + switchStep) : std::max (target, e - switchStep); }

    /** The controls that wait `late` samples (RT-38): VOICE BLEND's MIX, the master's LEVEL, MODE's three weights, VOICE
        WET's LEVEL, and DISSOLVE B's staging, weight and parameters */
    struct Waiting { float mix, level, engine, dry, reference, trim, staging, after; Dissolve::Params dissolve; };
    Waiting now {};

    /** RADIO, with the TUNE "detune" ring modulator. While the receiver is fetching a station, synthesized static takes the
        broadcast's place HERE, at the radio input, so it is detuned, patched and resonated like one. (Nothing is added when
        there is no static, so STATIC at 0 leaves every sample as it was.) And its control (PRD P0-04): slow level and activity */
    void radioNode (float inL, float inR) noexcept
    {
        float l = sanitize (inL), r = sanitize (inR);
        const float bl = l, br = r;      // the broadcast alone, before the static
        if (staticGain > 1.0e-6f || staticT > 0.0f)
        {
            const float hiss = staticGain * tunerStatic.next();
            l += hiss; r += hiss;
        }
        ringPhase += 2.0f * kPi * (20.0f + 380.0f * detune * detune) / (float) fs;
        if (ringPhase > 2.0f * kPi) ringPhase -= 2.0f * kPi;
        const float ring = (1.0f - detune + detune * std::cos (ringPhase)) * (1.0f - 0.4f * detune);
        l *= ring; r *= ring;
        const float mag = 0.5f * std::abs (l + r);
        rFast += (mag > rFast ? aFast : aFastRel) * (mag - rFast);
        rSlow += aSlow * (mag - rSlow);
        // the HITS trigger output's followers (the owner, A67's review): the same, on the broadcast without the static, so
        // the static fires no trigger. Without static they are the CV's, bit for bit (TG-02)
        const float blr = bl * ring, brr = br * ring;      // two statements, as l and r are: no fused multiply-add may differ
        const float bmag = 0.5f * std::abs (blr + brr);
        bFast += (bmag > bFast ? aFast : aFastRel) * (bmag - bFast);
        bSlow += aSlow * (bmag - bSlow);
        put (kRadioAudioOut, l, r);
    }
    /** LOOP: what its cables bring (LI-10: never itself but a sample late). Its output, the playback times LEVEL. While it
        is EMPTY or STOPPED (its fade ended), none of this runs (LI-01): a source, it has no bypass */
    void loopNode() noexcept
    {
        put (kLoopAudioOut, 0.0f, 0.0f);
        if (! loopRuns) { followLoop (0.0f); return; }
        for (int i = 0; i < kNumLoopParams; ++i) loopNow[i] += aParam * (loopTo[i] - loopNow[i]);
        setLoopKnobs();
        if (loop.capturing() && staticGain > 1.0e-3f && live.has (kLoopAudioIn, kRadioAudioOut)) loopHasStatic = true;      // LI-03
        float il, ir;
        read (kLoopAudioIn, il, ir);
        const bool sounding = loop.sounding();
        float ll, lr;
        loop.process (il, ir, ll, lr);
        if (loop.capturedFrames() > loopFolded) foldOverview();      // LOOP's editor: the overview, from the reel
        else if (loop.layering()) foldFrame (loop.layerFrame());     // a layer (LD12): the frame it wrote
        if (sounding) put (kLoopAudioOut, loopNow[kLoopLevel] * ll, loopNow[kLoopLevel] * lr);
        followLoop (sounding ? std::max (std::abs (ll), std::abs (lr)) : 0.0f);
        loopRuns = loop.capturing() || loop.sounding();
    }
    /** ENV (A72, step 7; OD-17): the original's envelope follower, on LOOP's playback before LEVEL (the original has no level
        after it, and so ENV into LEVEL's CV closes no loop). Every sample, LOOP running or not: STOPPED, it falls */
    void followLoop (float peak) noexcept { loopEnv += (peak > loopEnv ? aLoopAttack : aLoopRelease) * (peak - loopEnv); }
    /** KORUPT, where a cable hears it. Its switch is a bypass (A42, S1; D3): on, MIXED is `in + e (y - in)`, `e` its 20 ms
        switch, at every `e`, 1 included, VINTAGE's trim in `y` and not A31's (Q5); bypassed and faded, MIXED is its input,
        exactly, SQUARE, OSC, SUB and its control outputs nothing, and its DSP does not run. Mono in, the same out on both channels */
    void koruptNode() noexcept
    {
        for (const int o : { kKoruptMixedOut, kKoruptSquareOut, kKoruptOscillatorOut, kKoruptSubharmonicOut }) put (o, 0.0f, 0.0f);
        for (const int o : { kKoruptLockOut, kKoruptTrackingOut, kKoruptGlitchOut }) cvNow[o - kFirstCvOut] = 0.0f;
        if (! hears[kNodeKorupt]) return;
        glide20 (koruptE, koruptET);
        float il, ir;
        read (kKoruptAudioIn, il, ir);
        if (! koruptRuns) { put (kKoruptMixedOut, il, ir); return; }      // bypassed
        for (int i = 0; i < kNumKoruptParams; ++i) koruptNow[i] += aParam * (koruptTo[i] - koruptNow[i]);
        auto& kp = korupt.params;
        kp.level = koruptNow[kKoruptLevel]; kp.squareMix = koruptNow[kKoruptSquare]; kp.oscillatorMix = koruptNow[kKoruptOscillator];
        kp.subharmonicMix = koruptNow[kKoruptSubharmonic]; kp.rate = koruptNow[kKoruptRate];
        const auto out = korupt.process (0.5f * (il + ir));
        const float y = koruptGain * out.mixed, t = koruptOutTrim, e = koruptE;
        put (kKoruptMixedOut, il + e * (y - il), ir + e * (y - ir));
        const float g = e == 1.0f ? t : e * t;
        put (kKoruptSquareOut, g * out.square, g * out.square);      // the three voices raw (RD13), A31's trim
        put (kKoruptOscillatorOut, g * out.oscillator, g * out.oscillator);
        put (kKoruptSubharmonicOut, g * out.subharmonic, g * out.subharmonic);
        cvNow[kKoruptLockOut - kFirstCvOut] = e == 1.0f ? out.lock : e * out.lock;      // read by the control inputs at the control rate
        cvNow[kKoruptTrackingOut - kFirstCvOut] = e == 1.0f ? out.tracking : e * out.tracking;
        cvNow[kKoruptGlitchOut - kFirstCvOut] = e == 1.0f ? out.glitch : e * out.glitch;
        if (koruptE == 0.0f && koruptET == 0.0f) { koruptRuns = false; korupt.reset(); }     // off and faded: bypassed from here (KR-01)
    }
    /** DISSOLVE A, a rolling granular delay, where a cable hears it: `in + w (grains - in)`, `w` its switch times its wet
        (Q2); bypassed and faded, its input exactly (D3) */
    void dissolveNode() noexcept
    {
        put (kDissolveAudioOut, 0.0f, 0.0f);
        if (! hears[kNodeDissolve]) return;
        glide20 (eA, eAT);
        float il, ir;
        read (kDissolveAudioIn, il, ir);
        if (! aRuns) { put (kDissolveAudioOut, il, ir); return; }
        aHeard = true;
        float gl, gr;
        dissolve.process (il, ir, gl, gr, dissolveNow);
        const float w = eA * wetAW;
        put (kDissolveAudioOut, il + w * (gl - il), ir + w * (gr - ir));
    }
    /** DISSOLVE B (A51): the second instance, its own state, the panel's controls as they were `late` samples ago, its
        drive 1 and its knee by the staging setting (EXPLICIT-PATCHING.md, section 9.5) */
    void dissolveBNode() noexcept
    {
        put (kDissolveBAudioOut, 0.0f, 0.0f);
        if (! hears[kNodeDissolveB]) return;
        float il, ir;
        read (kDissolveBAudioIn, il, ir);
        if (! bRuns) { put (kDissolveBAudioOut, il, ir); return; }
        bHeard = true;
        auto p = now.dissolve;
        p.drive = 1.0f;                                 // (STRIKE acts on the resonator, not here)
        p.knee = 1.0f + now.staging * (kKneeAfter - 1.0f);
        float gl, gr;
        after.process (il, ir, gl, gr, p);
        put (kDissolveBAudioOut, il + now.after * (gl - il), ir + now.after * (gr - ir));
    }
    /** REFERENCE: an ordinary resonant filter into a feedback delay, for A/B listening, where a cable hears it */
    void referenceNode() noexcept
    {
        put (kReferenceAudioOut, 0.0f, 0.0f);
        if (! hears[kNodeReference]) return;
        glide20 (eR, eRT);
        float il, ir;
        read (kReferenceAudioIn, il, ir);
        if (! refRuns) { put (kReferenceAudioOut, il, ir); return; }
        refLfo += 2.0f * kPi * 0.3f / (float) fs;
        if (refLfo > 2.0f * kPi) refLfo -= 2.0f * kPi;
        const float fc = std::min ((float) fs * 0.2f, rootHz * std::exp2 (pc[kDrift] * std::sin (refLfo)));
        const float g = std::tan (kPi * fc / (float) fs), kq = 1.0f / (0.7f + 11.0f * pc[kShape]);
        const float a1 = 1.0f / (1.0f + g * (g + kq));
        const float in[2] = { il, ir };
        float out[2];
        for (size_t ch = 0; ch < 2; ++ch)
        {
            const float delayed = refDelay[ch][(size_t) refW];
            refLp[ch] += damp * (delayed - refLp[ch]);
            const float x = in[ch] + std::tanh (0.9f * pc[kFeedback] * refLp[ch]);
            const float v1 = a1 * (svfA[ch] + g * (x - svfB[ch])), v2 = svfB[ch] + g * v1; // TPT state-variable filter
            svfA[ch] = 2.0f * v1 - svfA[ch];
            svfB[ch] = 2.0f * v2 - svfB[ch];
            const float filtered = 0.5f * (v2 + kq * v1);                                    // low-pass + band-pass
            refDelay[ch][(size_t) refW] = filtered;
            out[ch] = filtered + 0.6f * delayed;
        }
        refW = (refW + 1) % refSize;
        const float e = eR;
        if (e == 1.0f) put (kReferenceAudioOut, out[0], out[1]);
        else put (kReferenceAudioOut, il + e * (out[0] - il), ir + e * (out[1] - ir));
    }
    void clearReference() noexcept
    {
        for (auto& d : refDelay) std::fill (d.begin(), d.end(), 0.0f);
        svfA = {}; svfB = {}; refLp = {};
        refW = 0; refLfo = 0.0f;
    }
    /** RINGS: the resonator hears the signal now and answers `late` samples later */
    void ringsNode() noexcept
    {
        float rl = 0.0f, rr = 0.0f;
        if (ringsRunning)
        {
            float il, ir;
            read (kRingsAudioIn, il, ir);
            rings.process (0.5f * (il + ir), rl, rr, ringsP);
        }
        put (kRingsOddOut, 0.5f * rl, 0.5f * rl); put (kRingsEvenOut, 0.5f * rr, 0.5f * rr); put (kRingsAudioOut, 0.5f * rl, 0.5f * rr);
    }
    /** VOICE WET (A51): ENGINE times LEVEL, crossed with REFERENCE by MODE, its controls waiting for the resonator */
    void voiceWet() noexcept
    {
        put (kVoiceWetAudioOut, 0.0f, 0.0f);
        if (! hears[kNodeVoiceWet]) return;
        float el, er, rl, rr;
        readAligned (kVoiceWetEngineIn, 0, el, er);
        readAligned (kVoiceWetReferenceIn, 1, rl, rr);
        const float wl = now.trim * el, wr = now.trim * er;
        put (kVoiceWetAudioOut, now.engine * wl + now.reference * rl, now.engine * wr + now.reference * rr);
    }
    /** VOICE BLEND (A51): DRY and WET by MIX, MODE's DRY passing the dry alone. Its output keeps VOICE's ID */
    void voiceBlend() noexcept
    {
        put (kResAudioOut, 0.0f, 0.0f);
        if (! hears[kNodeVoice]) return;
        float dl, dr, wl, wr;
        readAligned (kResAudioIn, 2, dl, dr);
        readAligned (kVoiceBlendWetIn, 3, wl, wr);
        put (kResAudioOut, now.dry * dl + (1.0f - now.dry) * (1.0f - now.mix) * dl + now.mix * wl,
                           now.dry * dr + (1.0f - now.dry) * (1.0f - now.mix) * dr + now.mix * wr);
    }
    /** One step of the plan. Each step writes its outputs every sample: zeros where its module is not heard (A3, A9) */
    void run (int step, float inL, float inR, float loc) noexcept
    {
        switch (step)
        {
            case kStepRadio:      radioNode (inL, inR); break;
            case kStepLocal:      { const float x = sanitize (loc); put (kLocalAudioOut, x, x); } break;
            case kStepMic:        put (kRoomAudioOut, micL_, micR_); break;      // A18: only while MIC is on
            case kStepLoop:       loopNode(); break;
            case kStepKorupt:     koruptNode(); break;
            case kStepDissolve:   dissolveNode(); break;
            case kStepReference:  referenceNode(); break;
            case kStepRings:      ringsNode(); break;
            case kStepDissolveB:  dissolveBNode(); break;
            case kStepVoiceWet:   voiceWet(); break;
            case kStepFilter:     roomStep (0, kFilterAudioIn, kFilterAudioOut); break;
            case kStepDelay:      roomStep (1, kDelayAudioIn, kDelayAudioOut); break;
            case kStepReverb:     roomStep (2, kReverbAudioIn, kReverbAudioOut); break;
            case kStepVoiceBlend: voiceBlend(); break;
            case kStepMixer:      mixer(); break;
            default:              break;
        }
    }
    /** An input: the sum of its cables, each sanitized (RD7, RD12); nothing without one (A51). A cable from a step that
        runs later in the plan reads that output's last sample: LOOP's late edges */
    void read (int input, float& l, float& r) const noexcept
    {
        const int i = input - kFirstInput;
        const PortIndex* from = live.source[i];
        if (from[0] < 0) l = r = 0.0f;
        else
        {
            const bool audio = ports[input].type == PortType::Audio;
            l = cable (wire.l[from[0]], audio); r = cable (wire.r[from[0]], audio);
            for (int k = 1; k < kMaxFanIn && from[k] >= 0; ++k) { l += cable (wire.l[from[k]], audio); r += cable (wire.r[from[k]], audio); }
        }
        if (gate[i] != 1.0f) { l *= gate[i]; r *= gate[i]; }      // RD10: on its way out or in
#ifdef WILDBAND_ENGINE_PROBE
        if (census && from[0] >= 0 && ports[input].type == PortType::Audio)
        {
            int k = 0;
            for (; k < kMaxFanIn && from[k] >= 0; ++k)
                for (const float x : { wire.l[from[k]], wire.r[from[k]] })
                {
                    if (! std::isfinite (x)) { ++censusBad[(size_t) i]; continue; }
                    censusPeak[(size_t) i] = std::max (censusPeak[(size_t) i], std::abs (x));
                    censusOver[(size_t) i] += std::abs (x) > cableLimit;
                }
            censusFan[(size_t) i] = std::max (censusFan[(size_t) i], k);
            censusSum[(size_t) i] = std::max (censusSum[(size_t) i], std::max (std::abs (l), std::abs (r)));
        }
        if (replace) replace (input, l, r);
        heardL[i] = l; heardR[i] = r;
#endif
    }
    /** An input that waits for the resonator (RT-38): its cables, `late` samples later where none comes from the resonator
        or after it. One pulled plays out what its line holds, and is left empty (A26) */
    void readAligned (int input, int a, float& l, float& r) noexcept
    {
        if (live.source[input - kFirstInput][0] >= 0) { read (input, l, r); align (a, l, r); drain[a] = late; }
        else if (drain[a] > 0) { l = r = 0.0f; align (a, l, r); --drain[a]; }
        else l = r = 0.0f;
    }
    /** RD9, extended (RT-38): exactly the line's sample, or exactly the input, once there; a change of which crosses over in 5 ms */
    void align (int a, float& l, float& r) noexcept
    {
        if (late <= 0) return;
        auto& line = alignLine[a];
        const size_t at = 2 * (size_t) alignAt;
        const float dl = line[at], dr = line[at + 1];
        line[at] = l; line[at + 1] = r;
        lineUsed[a] = true;
        glide (alignW[a], alignT[a]);
        const float w = alignW[a];
        if (w == 1.0f) { l = dl; r = dr; }
        else if (w > 0.0f) { l = (1.0f - w) * l + w * dl; r = (1.0f - w) * r + w * dr; }
    }
    /** ROOM's FILTER, DELAY or REVERB (`k` 0, 1, 2), each on its own input and switch, on ROOM's one clock (RD15). On, its
        output is `e == 1 ? out : in + e (out - in)`; bypassed and faded, its input exactly */
    void roomStep (int k, int input, int output) noexcept
    {
        put (output, 0.0f, 0.0f);
        if (! hears[kNodeFilter + k]) return;
        glide20 (roomE[k], roomET[k]);
        float il, ir;
        read (input, il, ir);
        if (! roomRuns[k]) { put (output, il, ir); return; }
        float l = il, r = ir;
        if (k == 0) roomSection.filter (l, r); else if (k == 1) roomSection.delay (l, r); else roomSection.reverb (l, r);
        const float e = roomE[k];
        if (e == 1.0f) put (output, l, r);
        else put (output, il + e * (l - il), ir + e * (r - ir));
    }
    /** The mixer (section 5): what is in each channel, through LEVEL ((x / 0.75)²), PAN (a balance) and MUTE, then added. A
        channel with nothing in it adds nothing. At their defaults every gain is exactly 1, so one channel passes its
        input bit for bit (MX-01, RT-01) */
    void channel (int ch, float& l, float& r) noexcept
    {
        const float x = mixNow[ch] / 0.75f, g = x * x * muteW[ch], p = mixNow[kNumChannels + ch];
        l *= g * std::min (1.0f, 2.0f * (1.0f - p));
        r *= g * std::min (1.0f, 2.0f * p);
        chanPeak[ch] = std::max (chanPeak[ch], std::max (std::abs (l), std::abs (r)));
    }
    void mixer() noexcept
    {
        float l = 0.0f, r = 0.0f;
        bool any = false;
        for (int ch = 0; ch < kNumChannels; ++ch)
        {
            const int a = kFirstMixerAligned + ch;
            if (live.source[kMixerIn1 + ch - kFirstInput][0] < 0 && drain[a] == 0) continue;
            float x, y;
            readAligned (kMixerIn1 + ch, a, x, y);
            channel (ch, x, y);
            if (any) { l += x; r += y; } else { l = x; r = y; any = true; }      // the first assigns: a lone channel passes exactly
        }
        put (kMixerMixOut, l, r);
    }
    /** The master (docs/p2/ROUTING.md, section 13, S7), after every step: MASTER IN's cables, nothing without one (RT-29),
        then LEVEL (RD4, waiting with the voice: D4), then the ceiling. GLUE's place is between LEVEL and the ceiling (S6),
        when it is built */
    void master (float& outL, float& outR) noexcept
    {
        float l, r;
        read (kMasterAudioIn, l, r);
        const float level = 2.0f * now.level * now.level;
        l = level * l; r = level * r;
        outL = kCeiling * std::tanh (l / kCeiling);
        outR = kCeiling * std::tanh (r / kCeiling);
    }

    /** RD10, at the control rate. The newest valid plan is the one to adopt. The audio inputs it changes fade out over 5 ms,
        still reading the plan in use; at their zero the new plan is adopted, and they fade in. A plan that changes none of
        them, or arrives while nothing waits, is adopted at once. A newer plan arriving during a fade replaces the one
        waited for: what it changes fades out, what it no longer changes fades back */
    void adopt() noexcept
    {
        bool silent = true;
        for (int i = 0; i < kNumInputs; ++i)
        {
            const bool changed = ports[kFirstInput + i].type == PortType::Audio && std::memcmp (live.source[i], next.source[i], sizeof (live.source[i])) != 0;
            gateT[i] = changed ? 0.0f : 1.0f;
            silent = silent && (! changed || gate[i] == 0.0f);
        }
        if (silent)
        {
            planChanged = planChanged || std::memcmp (live.source, next.source, sizeof (live.source)) != 0;
            live = next;
            for (auto& g : gateT) g = 1.0f;
        }
        gating = true;
    }
    void glide (float& g, float target) const noexcept { g = target > g ? std::min (target, g + gateStep) : std::max (target, g - gateStep); }
    /** What a cable hears (D3, A51): MASTER, and LOOP while it runs, and back from them through every cable. The resonator's
        six control inputs act on the resonator, both DISSOLVEs and REFERENCE (EXPLICIT-PATCHING.md, section 9.5): heard
        where one of them is */
    void hearing() noexcept
    {
        bool h[kNumNodes] = {};
        h[kNodeMaster] = true;
        h[kNodeLoop] = loopRuns;
        for (bool more = true; more;)
        {
            more = false;
            for (int i = 0; i < kNumInputs; ++i)
            {
                const int in = kFirstInput + i, to = ports[in].node;
                const bool heardThere = to == kNodeVoice && ports[in].type == PortType::CV
                    ? h[kNodeVoice] || h[kNodeRings] || h[kNodeDissolve] || h[kNodeDissolveB] || h[kNodeReference]
                    : h[to];
                if (! heardThere) continue;
                for (int k = 0; k < kMaxFanIn && live.source[i][k] >= 0; ++k)
                {
                    const int from = ports[live.source[i][k]].node;
                    if (! h[from]) { h[from] = true; more = true; }
                }
            }
        }
        // RT-24f: a processor a plan change (A56), or LOOP's start (A57), makes heard again starts with its cabled audio inputs fading
        // in, over RD10's 5 ms. LOOP's own inputs are left to it at its start: its gestures have their own fades (N3)
        const bool loopStarted = loopRuns && ! loopRanBefore;
        loopRanBefore = loopRuns;
        if (planChanged || loopStarted)
            for (int i = 0; i < kNumInputs; ++i)
                if (const int n = ports[kFirstInput + i].node; h[n] && ! hears[n] && (planChanged || n != kNodeLoop) && ports[kFirstInput + i].type == PortType::Audio && live.source[i][0] >= 0)
                { gate[i] = 0.0f; gateT[i] = 1.0f; gating = true; }
        planChanged = false;
        std::copy (h, h + kNumNodes, hears);
    }
    /** RT-38: the steps the resonator's answer reaches (RINGS, VOICE WET, VOICE BLEND and after them). An aligned input with
        cables waits if none of them comes from one; one with none keeps its own, so its line plays out exactly (A26); one
        whose line is empty takes its new class at once, having nothing to cross from (A35). A node no cable hears leaves
        its lines empty */
    void alignment() noexcept
    {
        const auto waits = alignedInputs (live);
        for (int a = 0; a < kNumAligned; ++a)
        {
            const int i = kAligned[a] - kFirstInput;
            if (! hears[ports[kAligned[a]].node] && lineUsed[a])
            {
                std::fill (alignLine[a].begin(), alignLine[a].end(), 0.0f);
                lineUsed[a] = false; drain[a] = 0;
            }
            if (live.source[i][0] < 0) continue;
            alignT[a] = waits[(size_t) a] ? 1.0f : 0.0f;
            if (drain[a] == 0) alignW[a] = alignT[a];
        }
    }
    void keepVoices (const Controls& c) noexcept
    {
        // DISSOLVE A runs where a cable hears it, on or fading; stopped, what it heard is erased in pieces (so no single
        // callback pays for it) and can never be replayed later; started again mid-erase, it finishes at once
        const bool aOn = hears[kNodeDissolve] && (eAT > 0.0f || eA > 0.0f);
        if (! hears[kNodeDissolve]) eA = eAT;
        if (! aOn) { if (aHeard) aHeard = ! dissolve.forgetSome (1024); }
        else if (aHeard && ! aRuns) dissolve.reset();
        aRuns = aOn;
        // DISSOLVE B likewise, its weight heard `late` samples later
        if (hears[kNodeDissolveB] && (eBT > 0.0f || eB > 0.0f)) bIn = late;
        else if (bIn > 0) bIn -= kControlInterval;
        const bool bOn = hears[kNodeDissolveB] && bIn > 0;
        if (! bOn) { if (bHeard) bHeard = ! after.forgetSome (1024); }
        else if (bHeard && ! bRuns) after.reset();
        bRuns = bOn;
        // REFERENCE: from its cleared state each time it starts
        if (! hears[kNodeReference]) eR = eRT;
        const bool rOn = hears[kNodeReference] && (eRT > 0.0f || eR > 0.0f);
        if (refRuns && ! rOn) clearReference();
        refRuns = rOn;
        // the resonator rests once no cable hears it and the last of it has been heard, and then starts empty
        if (hears[kNodeRings]) { ringsRunning = true; restIn = late; }
        else if (ringsRunning && (restIn -= kControlInterval) <= 0) { rings.reset(); ringsRunning = false; }
        ringsP.model = c.model;
        ringsP.stereo = c.stereo;
        ringsP.strum = c.strum == 1 || c.strum == 2 ? c.strum : 0;
    }

    /** A hit in STRIKE is a trigger (TriggerDetector): a rise of its source through 0.35 after it has been below 0.2, at least 80 ms after the one before. Upstream's pluck has one
        strength, so for it (kind 1, as auditioned) the signal after DEPTH must rise so and COUPLE is on or off. The other is as strong as the peak of
        the hit's first 4 ms, times DEPTH, times COUPLE. A negative DEPTH ducks and never plucks. */
    void hit (float depth, float source, int kind) noexcept
    {
        const float signal = kind == 2 ? source : depth * source, step = (float) kControlInterval / (float) fs;
        if (hitScan > 0.0f)
        {
            hitPeak = std::max (hitPeak, signal);
            if ((hitScan -= step) <= 0.0f && kind == 2 && depth > 0.0f && pt[kCouple] >= 0.01f) { ringsP.velocity = depth * hitPeak > 1.0f ? std::min (1.0f, pt[kCouple]) : std::min (1.0f, pt[kCouple] * depth * hitPeak); ++ringsP.hits; }      // the input hears at most 1 (C2.2, A69); within it, as always
        }
        if (! strikeHits.process (signal, step, ! (kind != 2 && pt[kCouple] < 0.01f))) return;
        if (strikeHeld) return;      // PR-4: PANIC's hold; the edge is consumed, never queued
        if (kind == 1) ++ringsP.hits;
        if (kind == 2) { hitScan = 0.004f; hitPeak = signal; }
    }

    /** Control rate: every modulation is computed here from the knobs, the radio followers and the room. */
    /** What a CV input's cables bring this interval: the sum of depth x source, clamped to -1 .. +1 (D2, D4); 0 unplugged */
    /** A program's CV (A72, OD-5): round (choice + COUPLE x s x 7) within 0..7, the step changing only a quarter step past
        half-way (hysteresis), so a cable resting near a boundary does not chatter. s exactly 0 (no cable): the choice */
    int stepped (int choice, float s, int& held) const noexcept
    {
        if (s == 0.0f) return held = choice;
        const float x = (float) choice + pt[kCouple] * s * 7.0f;
        if (std::abs (x - (float) held) >= 0.75f) held = std::clamp ((int) std::lround (x), 0, 7);
        return held;
    }
    float cvSum (int in) const noexcept
    {
        const PortIndex* const from = live.source[in - kFirstInput];
        float sum = 0.0f;
        for (int k = 0; k < kMaxFanIn && from[k] >= kFirstCvOut && from[k] < kFirstTrigOut; ++k) sum += validDepth (live.depthOf (in, k)) * cvNow[from[k] - kFirstCvOut];
        return std::clamp (sum, -1.0f, 1.0f);
    }
    void updateTargets (const Controls& c, bool advance = true) noexcept
    {
        for (int i = 0; i < kNumParams; ++i) pt[i] = clamp01 (c.p[i]);
        // Four of these knobs' inputs (A72, step 5), from what their cables brought by the last interval (16 samples), as
        // DRIFT's inputs are (C2.8): COUPLE first, its own input not scaled by COUPLE (OD-3); STATIC and MIX by L0; the
        // master's LEVEL attenuating only, the knob its ceiling (OD-4). No cable: each its knob, bit for bit
        auto held = [this] (int in) { return mod[(size_t) (in - kFirstInput)]; };
        pt[kCouple] = clamp01 (c.p[kCouple] + held (kResCoupleCvIn));
        pt[kStatic] = clamp01 (c.p[kStatic] + pt[kCouple] * held (kRadioStaticCvIn));
        pt[kMix] = clamp01 (c.p[kMix] + pt[kCouple] * held (kResMixCvIn));
        pt[kLevel] = clamp01 (c.p[kLevel]) * std::clamp (1.0f + pt[kCouple] * held (kMasterLevelCvIn), 0.0f, 1.0f);
        if (c.mic != 1) micHeld = false;
        micT = c.mic == 1 && micFed && ! micHeld ? 1.0f : 0.0f;
        // TUNE's input (A72, OD-2) moves the detune within the station's slot, by up to half a slot either way, and never
        // past its edges: the station stays the one chosen. No cable plugged in: the dial's own detune
        if (live.source[kRadioTuneCvIn - kFirstInput][0] < kFirstCvOut) detuneT = clamp01 (c.detune);
        else detuneT = clamp01 ((std::abs (std::clamp (c.tuneWithin + pt[kCouple] * held (kRadioTuneCvIn) * 0.5f, 0.0f, 1.0f) - 0.5f) * 2.0f - 0.4f) / 0.6f);
        for (int m = 0; m < 3; ++m) modeT[m] = (int) c.mode == m ? 1.0f : 0.0f;

        // ---- tuner static: only while the receiver reports a gap, and never for longer than 8 s (full for 4 s, then
        // fading), so a station that never arrives does not hiss for ever. PANIC mutes it until the gap has closed.
        // Each new request starts the clock again (and lifts a PANIC mute): hopping onward from a station that never
        // arrived must not find the static already spent.
        const bool retuned = c.request != lastRequest;
        const float gapIn = clamp01 (c.gap);
        if (gapIn < 0.01f || c.request != lastRequest) { gapSeconds = 0.0f; staticMuted = false; lastRequest = c.request; }
        else gapSeconds += (float) kControlInterval / (float) fs;
        staticT = staticMuted ? 0.0f : gapIn * pt[kStatic] * clamp01 (2.0f - gapSeconds * 0.25f);

        // ---- the patch: each input reads the output plugged into it, scaled by that cable's signed depth, or nothing.
        // The plan comes from another thread, so it is checked here, where it is adopted: one that is not valid leaves the
        // plan of before (A1). Every depth is checked too.
        // (KORUPT's three, LOCK, TRACKING and GLITCH, are its last sample's: docs/p2/ROUTING.md, A14)
        if (c.plan.valid()) next = c.plan;
        adopt();
        strikeHeld = c.strikeHeld;
        cvNow[kRadioLevelOut - kFirstCvOut] = radioLevel(); cvNow[kRadioActivityOut - kFirstCvOut] = radioActivity();
        cvNow[kRoomLevelOut - kFirstCvOut] = clamp01 (c.room.level); cvNow[kRoomActivityOut - kFirstCvOut] = clamp01 (c.room.activity);
        cvNow[kRoomBrightnessOut - kFirstCvOut] = clamp01 (c.room.brightness);
        cvNow[kLoopEnvOut - kFirstCvOut] = std::min (loopEnv, 1.0f);      // ENV: 1 is full scale, the original's 8 V (A72)
        // ---- the trigger outputs and the sample-and-hold (C4, C5; A67). HITS's events through STRIKE's detector; on an
        // event at TRIGGER IN, HOLD OUT takes SIGNAL IN's sum, clamped to -1 .. +1, and keeps it. Neither reset() nor
        // panic() touches them: PANIC keeps the value (C4.4), and a level held high is no new edge (C5.3)
        const float step = (float) kControlInterval / (float) fs;
        const float broadcast = broadcastActivity();      // not the HITS CV: the static is not broadcast, and fires no trigger (C5.2)
#ifdef WILDBAND_ENGINE_PROBE
        broadcastNow = broadcast;
#endif
        trigNow[kRadioHitsTrigOut - kFirstTrigOut] = radioHitsTrig.process (broadcast, step) ? 1.0f : 0.0f;
        trigNow[kRoomHitsTrigOut - kFirstTrigOut] = roomHitsTrig.process (cvNow[kRoomActivityOut - kFirstCvOut], step) ? 1.0f : 0.0f;
        if (advance)      // END> (A72, step 7; OD-17): an event when LOOP ended a gene or its splice in the interval before. Set before
        {                 // every reader: LOOP's own NEXT, MARK and PLAY hear it an interval after the end
            const uint32_t n = loop.ends();
            trigNow[kLoopEndTrigOut - kFirstTrigOut] = n != loopEndsSeen ? 1.0f : 0.0f;
            loopEndsSeen = n;
        }
        // ---- DRIFT A and B (C3; A68), from inputs formed of the previous interval's DRIFT and HOLD values (C2.8, C3.7): each
        // control as ROOM's nine, its knob + COUPLE x the smoothed, clamped sum of its cables (C2.2 to C2.4); IN, Signal B, as
        // SIGNAL IN, the clamped sum, unsmoothed (C3.3). Once a control interval only, not again when controls snap (C3.6)
        bool driftEvent[2] = {};
        for (int g = 0; g < 2 && advance; ++g)
        {
            {   // RESEED (A72, step 6; D20): a rise, 20 ms apart, gives this generator the next seed and restarts it from it, as a
                // restore does (C3.8). Its own event reaches it an interval late (trigNow is set below): no loop without a delay
                const int from = live.source[kDriftAReseedIn + g - kFirstInput][0];
                float x = from >= kFirstTrigOut && from < kFirstInput ? trigNow[from - kFirstTrigOut] : 0.0f;
#ifdef WILDBAND_ENGINE_PROBE
                if (reseedPush[g] >= 0.0f) x = reseedPush[g];
#endif
                if (reseedTrigger[g].process (x, step)) driftGen[g].restart (drift::reseeded (driftGen[g].seed));
            }
            const int base = kDriftAIn + g * kNumDriftInputs;
            float heard[kNumDriftInputs];
            for (int i = 0; i < kNumDriftInputs; ++i) heard[i] = cvSum (base + i);
            for (int i = 1; i < kNumDriftInputs; ++i) { auto& m = mod[(size_t) (base + i - kFirstInput)]; m += aMod * (heard[i] - m); }
            auto knob = [&] (int i) { const int p = 4 * g + i - 1; return std::clamp (c.dp[(size_t) p] + pt[kCouple] * mod[(size_t) (base + i - kFirstInput)], driftParamMin (p), 1.0f); };
            drift::Controls k;
            k.speed = knob (1); k.range = knob (2); k.offset = knob (3); k.mix = knob (4);
            const int s = live.source[base - kFirstInput][0];
            driftGen[g].process (k, heard[0], s >= kFirstCvOut && s < kFirstTrigOut, driftRate);
            driftEvent[g] = driftGen[g].event;
        }
        const int t = live.source[kShTriggerIn - kFirstInput][0];
        const bool shot = shTrigger.process (t >= kFirstTrigOut && t < kFirstInput ? trigNow[t - kFirstTrigOut] : 0.0f, step);
        if (shot) shHeld = cvSum (kShSignalIn);
        trigNow[kShTrigOut - kFirstTrigOut] = shot ? 1.0f : 0.0f;
        cvNow[kShHoldOut - kFirstCvOut] = shHeld;
        if (advance)
        {
            showDrift();
            trigNow[kDriftATrigOut - kFirstTrigOut] = driftEvent[0] ? 1.0f : 0.0f;
            trigNow[kDriftBTrigOut - kFirstTrigOut] = driftEvent[1] ? 1.0f : 0.0f;
            for (int i = 0; i < 2; ++i)      // RADIO's PREV and NEXT: counted, for the shell to act on (C6.2; A74). PANIC holds neither (PR-6)
            {
                const int from = live.source[(i == 0 ? kRadioPrevIn : kRadioNextIn) - kFirstInput][0];
                if (radioTrigger[i].process (from >= kFirstTrigOut && from < kFirstInput ? trigNow[from - kFirstTrigOut] : 0.0f, step)) radioSteps[i].fetch_add (1);
            }
        }
#ifdef WILDBAND_ENGINE_PROBE
        for (int o = 0; o < kNumTrigOuts; ++o) fired[o] += trigNow[o] > 0.0f;
#endif
        const float* const cv = cvNow;
        for (int in = kResPitchIn; in < kCvInputsEnd; ++in)
        {
            const PortIndex* const from = live.source[in - kFirstInput];
            auto cabled = [] (int s) { return s >= kFirstCvOut && s < kFirstTrigOut; };
            const bool plugged = cabled (from[0]), several = plugged && cabled (from[1]);
            auto& m = mod[(size_t) (in - kFirstInput)];
            // One cable: depth and source as they always were, so every value is today's to the bit (I1). Several (D2,
            // A66): one cable of depth 1 whose source is the sum of depth x source, clamped to -1 .. +1 (D4). DRIFT's A and
            // B reach 2 (A69), so one cable's depth x source is clamped there too (C2.2): an identity for every other source
            float depth = plugged ? validDepth (live.depthOf (in)) : 0.0f, source = plugged ? cv[from[0] - kFirstCvOut] : 0.0f;
            if (several)
            {
                float sum = 0.0f;
                for (int k = 0; k < kMaxFanIn && cabled (from[k]); ++k) sum += validDepth (live.depthOf (in, k)) * cv[from[k] - kFirstCvOut];
                depth = 1.0f;
                source = std::min (1.0f, std::max (-1.0f, sum));
            }
            if (const float reach = depth * source; reach > 1.0f || reach < -1.0f)
                m += aMod * (std::min (1.0f, std::max (-1.0f, reach)) - m);     // only DRIFT's A and B get here (A69)
            else
                m += aMod * (depth * source - m);     // signed; glides when a cable or its depth moves. This expression as it
                                                      // always was: rewritten, the compiler fuses it otherwise (A69: RT-01)
            if (in == kResExciteIn)
            {
                hit (depth, source, c.strum);      // several cables: hits on their clamped sum (D3)
                // How much the steady excitation backs off. P0 backed off whenever a cable was in STRIKE, even from a
                // source producing nothing, so a dead source dimmed the instrument. Now the back-off needs a source
                // that has actually been active lately: `strikeSeen` follows the source's recent peak (instant up,
                // about 2 s down) and counts as fully present from 0.1. A source that reads zero has no influence.
                const float seen = std::min (1.0f, several ? std::max (0.0f, source) : source);      // several: the sum's positive part (D3); at most 1 (A69)
                float presence;
                if (c.strikeResponse == 1)            // B, Fast: short memory, gentle knee - the steady excitation breathes back between hits
                {
                    strikeSeen = std::max (seen, strikeSeen * strikeReleaseFast);
                    if (strikeSeen < 1.0e-3f) strikeSeen = 0.0f;
                    strikeEase = strikeSeen;
                    presence = std::min (1.0f, strikeSeen * 3.0f);
                }
                else if (c.strikeResponse == 2)       // C, Organic: swells in, eases out, no hard edge
                {
                    strikeSeen = std::max (seen, strikeSeen * strikeReleaseOrganic);
                    if (strikeSeen < 1.0e-3f) strikeSeen = 0.0f;
                    const float target = std::min (1.0f, strikeSeen * 3.0f);
                    strikeEase += (target > strikeEase ? aEaseUp : aEaseDown) * (target - strikeEase);
                    if (strikeEase < 1.0e-4f && target == 0.0f) strikeEase = 0.0f;
                    presence = strikeEase * strikeEase * (3.0f - 2.0f * strikeEase);
                }
                else                                  // A, Held: the existing behaviour, unchanged
                {
                    strikeSeen = std::max (seen, strikeSeen * strikeRelease);
                    if (strikeSeen < 1.0e-3f) strikeSeen = 0.0f;
                    strikeEase = std::min (1.0f, strikeSeen);
                    presence = std::min (1.0f, strikeSeen * 10.0f);
                }
                strikePlugged += aMod * (std::max (0.0f, depth) * presence - strikePlugged);
            }
        }
        // A72's control inputs (OD-1): each the smoothed, clamped sum of its cables, once a control interval, as DRIFT's (C2.2
        // to C2.4). No cable: 0 exactly, so every control is its knob, bit for bit
        for (int in = kFirstAddedCvIn; in < kAddedCvInputsEnd && advance; ++in) { auto& m = mod[(size_t) (in - kFirstInput)]; m += aMod * (cvSum (in) - m); }
        auto cvIn = [this] (int in) { return mod[(size_t) (in - kFirstInput)]; };

        // ---- ROOM (docs/p1/ROOM.md): on and off fade over 20 ms; it starts from silence; CLEAR acts only while it runs.
        // Each of its nine is its knob plus what its input brings, COUPLE being the master depth of every cable (RM-15,
        // the patch field's rule), within 0..1
        float sp[kNumSpaceParams];
        for (int i = 0; i < kNumSpaceParams; ++i) sp[i] = clamp01 (c.sp[(size_t) i] + pt[kCouple] * cvIn (kFirstSpaceIn + i));
        // ---- the processors' switches (D3, D5): each crosses in 20 ms; a bypassed one passes its input
        for (int k = 0; k < 3; ++k) roomET[k] = c.spaceOn[(size_t) k] == 1 ? 1.0f : 0.0f;
        std::copy (sp, sp + kNumSpaceParams, roomSp.begin());
        eAT = c.dissolveA == 1 ? 1.0f : 0.0f;
        eBT = c.dissolveB == 1 ? 1.0f : 0.0f;
        eRT = c.reference == 1 ? 1.0f : 0.0f;
        // DISSOLVE A's and B's WET by L0; VOICE WET's LEVEL in its own units, 1 of its 0..4 a full-scale cable at COUPLE 1 (OD-8)
        wetAT = clamp01 (c.wetA + pt[kCouple] * cvIn (kDissolveWetCvIn)); wetBT = clamp01 (c.wetB + pt[kCouple] * cvIn (kDissolveBWetCvIn));
        levelT = std::isfinite (c.voiceLevel) ? std::min (4.0f, std::max (0.0f, c.voiceLevel + pt[kCouple] * cvIn (kVoiceWetLevelCvIn))) : 1.0f;
        // ---- KORUPT (docs/p1/KORUPT.md): on and off fade over 20 ms (KR-03); each time it is turned on it starts empty, its
        // knobs where they are (KR-04). The corrected version unless the audition asks for the original (KD1)
        // Its five knobs' inputs (A72, OD-1): L0, the knob plus COUPLE x the input, in the knob's units, before KORUPT's laws
        for (int i = 0; i < kNumKoruptParams; ++i) koruptTo[i] = clamp01 (c.kp[(size_t) i] + pt[kCouple] * cvIn (kKoruptLevelCvIn + i));
        koruptET = c.korupt == 1 ? 1.0f : 0.0f;
        auto& kp = korupt.params;
        kp.oscillatorProgram = stepped (choiceOr (0, c.kc[kKoruptOscProgram], koruptChoiceCounts[kKoruptOscProgram]), cvIn (kKoruptOscProgramCvIn), koruptStep[0]);
        kp.oscillatorRoot = choiceOr (0, c.kc[kKoruptOscRoot], koruptChoiceCounts[kKoruptOscRoot]);
        kp.subharmonicProgram = stepped (choiceOr (0, c.kc[kKoruptSubProgram], koruptChoiceCounts[kKoruptSubProgram]), cvIn (kKoruptSubProgramCvIn), koruptStep[1]);
        kp.subharmonicRoot = choiceOr (0, c.kc[kKoruptSubSource], koruptChoiceCounts[kKoruptSubSource]);
        kp.vibratoMode = c.kc[kKoruptMode] == 1;
        korupt.corrections = c.koruptOriginal ? korupt::Corrections {} : korupt::Corrections::all();
        koruptGain = c.koruptOriginal ? kKoruptOriginalTrim : 1.0f;
        // ---- LOOP (docs/p1/LOOP.md): a retune stops a capture in progress, which then plays (LD7). Each action counts once
        // per tick, in this order: CLEAR LOOP, CLEAR MARKERS (A74), CAPTURE, MARK, NEXT, PLAY. Its knobs snap where they are when it starts running
        // Its five knobs' inputs (A72, OD-1): L0, the knob plus COUPLE x the input, in the knob's units; SPEED's stop band is
        // where the sum lands, as the knob's (OD-7); SIZE's boundary has its hysteresis while a cable is plugged into its input (OD-6)
        for (int i = 0; i < kNumLoopParams; ++i) loopTo[i] = clamp01 (c.lp[(size_t) i] + pt[kCouple] * cvIn (kLoopLevelCvIn + i));
        loopSizeMoved = live.source[kLoopSizeCvIn - kFirstInput][0] >= kFirstCvOut;      // a cable; one just unplugged glides back as the knob
        loop.setOverdub (c.loopOverdub != 0);      // LD12: a setting; it starts, stops and clears nothing
        bool pressed[kNumLoopActions], any = retuned && loop.capturing();
        for (int a = 0; a < kNumLoopActions; ++a) { pressed[a] = c.la[(size_t) a] != lastLoopAction[a]; lastLoopAction[a] = c.la[(size_t) a]; any = any || pressed[a]; }
        loop::Edit edit;
        const bool editing = ! loop.busy() && loopEdits.peek (edit);      // the editor's (LOOP-EDITOR.md): one at a time
        if (any || editing)
        {
            if (! loopRuns) { std::copy (loopTo, loopTo + kNumLoopParams, loopNow); setLoopKnobs(); }
            if (retuned && loop.capturing()) loop.capture();
            if (editing) { if (! loop.edit (edit)) loopEditsRefused.fetch_add (1); loopEdits.pop(); }
            if (pressed[kLoopClear]) loop.clear();
            if (pressed[kLoopClearMarkers]) loop.clearMarkers();      // before CAPTURE: dropped while one runs; before MARK: a MARK with it stays
            if (pressed[kLoopCapture])
            {
                const bool replaces = ! loop.capturing() && ! (loop.overdub() && loop.capturedFrames() != 0);      // not a stop, and not a layer over the loop (LD12)
                if (replaces) { loopHasStatic = false; loopFolded = 0; }
                const bool completes = loop.state() == ::loop::State::capturing;      // a new loop's capture, not a layer's
                loop.capture();
                if (completes && loop.state() == ::loop::State::playing && loop.capturedFrames() != 0) sliceHeld = false;      // PR-2 (A70): it rearms the slice trigger
            }
            if (pressed[kLoopMark]) loop.mark();
            if (pressed[kLoopNext]) loop.next();
            if (pressed[kLoopPlay])      // a PLAY that starts LOOP (not on an empty one, not a stop) is counted: PR-4's restart
            {
                const bool was = loop.state() == ::loop::State::playing;
                loop.play();
                if (! was && loop.state() == ::loop::State::playing) { loopStarts.fetch_add (1, std::memory_order_relaxed); sliceHeld = false; }      // PR-2: rearms the slice trigger
            }
            loopRuns = loop.capturing() || loop.sounding();
        }
        // ---- LOOP's slice trigger (loop.play_in; MODULATION-DESIGN-REVIEW.md, section 7; D14 (B), A69): an event plays the
        // current splice from its start to the end of its gene. It reads every trigger output of this interval (LOOP's own END>
        // an end of the interval before: A72, step 7), once per rising edge, 20 ms apart at least (D11). PANIC holds it until the user's PLAY restarts LOOP or CAPTURE completes a new loop (PR-2, A70;
        // PR-3): an event while held is dropped, never queued. It counts in no PLAY: loopStarts is the user's (PR-4). Once a
        // control interval, not again when controls snap
        // ---- LOOP's MARK IN and NEXT IN (A72; OD-9, OD-10): after the user's actions, before the slice trigger, so a NEXT
        // and a slice event in one interval play the new splice. Each once per rising edge, 20 ms apart (D11). They start no
        // sound, so PANIC holds neither; CAPTURING and OVERDUBBING drop them (a NEXT from a cable never ends the user's
        // layer). A NEXT keeps a one-shot going, in the new splice (OD-9). Once a control interval, not again when controls snap
        auto heardAt = [this] (int in) { const int s = live.source[in - kFirstInput][0]; return s >= kFirstTrigOut && s < kFirstInput ? trigNow[s - kFirstTrigOut] : 0.0f; };
        if (advance)
        {
            float mx = heardAt (kLoopMarkIn), nx = heardAt (kLoopNextIn), ux = heardAt (kLoopClearMarkersIn);      // CLEAR MARKERS IN (A74), before them, under the same rules
#ifdef WILDBAND_ENGINE_PROBE
            if (markPush >= 0.0f) mx = markPush;
            if (nextPush >= 0.0f) nx = nextPush;
            if (unmarkPush >= 0.0f) ux = unmarkPush;
#endif
            const bool mark = loopMarkTrigger.process (mx, step), shift = loopNextTrigger.process (nx, step), unmark = loopUnmarkTrigger.process (ux, step);
            if ((mark || shift || unmark) && ! loop.capturing())
            {
                if (! loopRuns) { std::copy (loopTo, loopTo + kNumLoopParams, loopNow); setLoopKnobs(); }
                if (unmark) loop.clearMarkers();
                if (mark) loop.mark();
                if (shift) loop.next (false);
                loopRuns = loop.capturing() || loop.sounding();
            }
        }
        if (advance)
        {
            float x = heardAt (kLoopPlayIn);
#ifdef WILDBAND_ENGINE_PROBE
            if (slicePush >= 0.0f) x = slicePush;
#endif
            if (loopTrigger.process (x, step))
            {
#ifdef WILDBAND_ENGINE_PROBE
                ++sliceHeard;
                slicePassed += sliceHeld ? 0 : 1;
#endif
                if (! sliceHeld)
                {
                    if (! loopRuns) { std::copy (loopTo, loopTo + kNumLoopParams, loopNow); setLoopKnobs(); }
                    loop.trigger();
                    loopRuns = loop.capturing() || loop.sounding();
                }
            }
        }
        // ---- STRIKE IN (A72, OD-11): a pluck on each rising edge, of one strength (kStrikeTriggerVelocity), STRIKE's own 80 ms
        // apart. COUPLE scales no trigger input, this one included. PANIC's hold (D21, PR-6) consumes an edge, never queues it.
        // Once a control interval, not again when controls snap
        if (advance)
        {
            float x = heardAt (kResStrikeIn);
#ifdef WILDBAND_ENGINE_PROBE
            if (strikePush >= 0.0f) x = strikePush;
#endif
            if (strikeTrigger.process (x, step) && ! strikeHeld) { ringsP.velocity = kStrikeTriggerVelocity; ++ringsP.hits; }
        }
        // the mixer's LEVEL and PAN by L0, LEVEL in the knob's units, before its (x / 0.75)^2 (A72, step 5)
        for (int i = 0; i < 2 * kNumChannels; ++i) mixT[i] = clamp01 (c.mx[(size_t) i] + pt[kCouple] * cvIn (kMixerLevel1CvIn + i));
        // MUTE: its switch, or its gate (A74; OD-13, GD-1 to GD-4): depth x source, high from 0.5 until below 0.4, read once a
        // control interval, not scaled by COUPLE. It never writes the switch. It starts no sound, so PANIC holds nothing
        for (int ch = 0; ch < kNumChannels; ++ch)
        {
            if (advance) muteGate[ch] = cvSum (kMixerMute1In + ch) >= (muteGate[ch] ? 0.4f : 0.5f);
            muteT[ch] = c.mx[(size_t) (kMixMute1 + ch)] >= 0.5f || muteGate[ch] ? 0.0f : 1.0f;
        }
        hearing();
        alignment();
        // KORUPT's DSP runs where a cable hears it and it is on, or fading off; a cable never turns it on (A42, S1). Each
        // time it starts it starts empty
        if (! hears[kNodeKorupt]) koruptE = koruptET;
        const bool koruptOn = hears[kNodeKorupt] && (koruptET > 0.0f || koruptE > 0.0f);
        if (koruptOn && ! koruptRuns) { korupt.reset(); std::copy (koruptTo, koruptTo + kNumKoruptParams, koruptNow); koruptRuns = true; }
        if (! koruptOn && koruptRuns) { koruptRuns = false; korupt.reset(); }
        // ROOM's three likewise, on its one section: it starts from silence and is cleared once none of them runs. CLEAR
        // acts only while one runs
        bool roomWas = false, roomNow = false;
        for (int k = 0; k < 3; ++k)
        {
            roomWas = roomWas || roomRuns[k];
            if (! hears[kNodeFilter + k]) roomE[k] = roomET[k];
            roomRuns[k] = hears[kNodeFilter + k] && (roomET[k] > 0.0f || roomE[k] > 0.0f);      // ponytail: one resuming while another ran keeps its old state; a per-processor clear if that is ever heard
            roomNow = roomNow || roomRuns[k];
        }
        if (roomNow && ! roomWas) { roomSection.set (roomSp.data()); roomSection.snap(); }
        if (! roomNow && roomWas) roomSection.clear();
        if (roomNow) roomSection.set (roomSp.data());
        if (c.spaceClear != lastSpaceClear) { lastSpaceClear = c.spaceClear; if (roomNow) roomSection.startClear(); }
        // ROOM's CLEAR IN (A72; D20, OD-23): a rising edge is a press of CLEAR, 20 ms apart. It starts no sound, so PANIC holds
        // nothing here (PR-6). Once a control interval
        if (advance)
        {
            float x = heardAt (kSpaceClearIn);
#ifdef WILDBAND_ENGINE_PROBE
            if (clearPush >= 0.0f) x = clearPush;
#endif
            if (spaceClearTrigger.process (x, step) && roomNow) roomSection.startClear();
        }

        const float cpl = pt[kCouple], drift = pt[kDrift];

        rootHz = 440.0f * std::exp2 ((36.0f + 48.0f * pt[kPitch] - 69.0f) / 12.0f);     // C2 .. C6 (REFERENCE)
        const float cutoff = std::max (60.0f, std::min ((float) fs * 0.45f, 200.0f * std::exp2 (6.3f * pt[kTone] + 3.0f * cpl * cvIn (kResDampIn))));   // negative depth closes it
        dampT = 1.0f - std::exp (-2.0f * kPi * cutoff / (float) fs);
        // STRIKE input. Positive depth: while the source is active the steady excitation backs off (in proportion to
        // the depth) and the control signal strikes the resonators. Negative depth: the steady excitation stays and
        // the signal ducks it.
        const float strike = cpl * strikePlugged;
        exciteT = std::max (0.0f, 0.5f * ((1.0f - 0.7f * strike) + 5.0f * cpl * cvIn (kResExciteIn)));

        // ---- DISSOLVE borrows the panel. TIME <- PITCH (higher = shorter), DISSOLVE <- SHAPE, SPRAY <- DRIFT,
        // regeneration <- FEEDBACK, damping <- TONE, and the same six control inputs under the same names.
        dissolveP.time = 1.6f * std::exp2 (-5.7f * pt[kPitch] - cpl * cvIn (kResPitchIn));
        dissolveP.dissolve = clamp01 (pt[kShape] + 0.5f * cpl * cvIn (kResShapeIn));
        dissolveP.spray = clamp01 (drift + 0.5f * cpl * cvIn (kResDriftIn));
        dissolveP.regen = 0.95f * pt[kFeedback] + 0.3f * cpl * cvIn (kResFeedbackIn);
        dissolveP.damp = dampT;
        stagingT = c.staging == 0 ? 0.0f : 1.0f;
        dissolveP.drive = std::min (3.0f, 2.0f * exciteT);
        // ---- the resonator, as auditioned: PITCH = note, SHAPE = STRUCTURE, TONE = BRIGHTNESS, FEEDBACK = DAMPING (decay),
        // DRIFT = POSITION, under the same control inputs. Upstream interpolates these across each 24-sample block.
        // (pc: the smoothed knob values - upstream interpolates only within a block, so jumps must arrive smoothed)
        ringsP.note = 36.0f + 48.0f * pc[kPitch] + pc[kCouple] * cvIn (kResPitchIn);
        ringsP.structure = clamp01 (pc[kShape] + 0.35f * pc[kCouple] * cvIn (kResShapeIn));
        ringsP.brightness = clamp01 (pc[kTone] + 0.5f * pc[kCouple] * cvIn (kResDampIn));
        ringsP.damping = clamp01 (pc[kFeedback] + 0.3f * pc[kCouple] * cvIn (kResFeedbackIn));
        // (the decay FEEDBACK gives the modal model, about; at the stop none, and upstream holds)
        ringsP.damp = c.decay == 1 ? std::min (1.0f, 10.0f - 10.0f * ringsP.damping) * 8.33f * std::exp (-6.17f * ringsP.damping) : 0.0f;
        // DRIFT: a place, or a movement. Its cable moves the place, or makes the movement up to 4 times faster, or slower.
        const float driftIn = pc[kCouple] * cvIn (kResDriftIn), knob = pc[kDrift];
        const float pace = (0.3f + 2.2f * knob) * (driftIn >= 0.0f ? 1.0f + 3.0f * driftIn : 1.0f / (1.0f - 3.0f * driftIn)) * 2.0f * kPi * (float) kControlInterval / (float) fs;
        wander[0] += 0.13f * pace; if (wander[0] > 2.0f * kPi) wander[0] -= 2.0f * kPi;
        wander[1] += 0.083f * pace; if (wander[1] > 2.0f * kPi) wander[1] -= 2.0f * kPi;
        const float move = std::sin (wander[0] + 0.8f * std::sin (wander[1]));
        ringsP.position = clamp01 (c.drift == 1 ? 0.3f + 0.28f * knob * move : knob + 0.5f * pc[kCouple] * cvIn (kResDriftIn));
        ringsP.drive = std::min (3.0f, 2.0f * excite);
    }

    /** The overview: the frames captured since the last call, read back from the reel. A bin's first frame stores, later ones keep the larger. */
    void foldOverview() noexcept
    {
        const size_t used = loop.capturedFrames();
        for (; loopFolded < used; ++loopFolded) foldFrame (loopFolded);
    }
    void foldFrame (size_t frame) noexcept
    {
        const size_t cap = loop.capacityFrames(), bins = (size_t) kLoopBins;
        if (frame >= cap) return;
        float l, r;
        loop.reel().read (frame, l, r);
        const float peak = std::max (std::fabs (l), std::fabs (r));
        const size_t b = frame * bins / cap;
        auto& bin = loopOverview[b];
        const bool opens = frame == 0 || (frame - 1) * bins / cap != b;
        bin.store (opens ? peak : std::max (peak, bin.load (std::memory_order_relaxed)), std::memory_order_relaxed);
    }
    void publishLoopView() noexcept
    {
        LoopView& v = loopViewOut;
        const auto& s = loop.splices();
        v.state = (int) loop.state();
        v.count = s.count();
        v.current = s.current();
        v.revision = s.revision();
        for (int i = 0; i < s.count(); ++i) v.starts[i] = s.at (i)->start;
        v.starts[s.count()] = s.count() > 0 ? s.at (s.count() - 1)->end : 0;
        v.used = loop.capturedFrames();
        v.capacity = loop.capacityFrames();
        v.playhead = loop.playhead();
        v.ratio = loop.ratio();
        v.plain = loop.plain();
        v.voices = loop.grainVoices();
        loop.grainsView (v.grain, v.window);
        loopView.publish (v);
    }
    void setLoopKnobs() noexcept
    {
        loop.setSpeed (loopNow[kLoopSpeed]); loop.setSize (plainOrGrains (loopNow[kLoopSize])); loop.setDensity (loopNow[kLoopDensity]); loop.setScan (loopNow[kLoopScan]);
    }
    /** SIZE as LOOP is given it (A72, OD-6). No cable plugged into its input: the value itself, so N1's boundary is SIZE
        0.01, as ever. A cable: the plain loop is entered below 0.005 and left above 0.015; between, the value is held on the
        side of 0.01 the loop is on, so a cable resting near the boundary does not switch the two every interval */
    float plainOrGrains (float size) noexcept
    {
        if (! loopSizeMoved) { loopPlain = size < 0.01f; return size; }
        if (loopPlain && size > 0.015f) loopPlain = false;
        else if (! loopPlain && size < 0.005f) loopPlain = true;
        return loopPlain ? std::min (size, std::nextafter (0.01f, 0.0f)) : std::max (size, 0.01f);
    }

    void smooth() noexcept
    {
        if (gating)
        {
            gating = false;
            for (int i = 0; i < kNumInputs; ++i) if (gate[i] != gateT[i]) { glide (gate[i], gateT[i]); gating = true; }
        }
        for (int i = 0; i < kNumParams; ++i) pc[i] += aParam * (pt[i] - pc[i]);
        for (int i = 0; i < 2 * kNumChannels; ++i) mixNow[i] += aParam * (mixT[i] - mixNow[i]);      // LEVEL and PAN, 15 ms
        for (int ch = 0; ch < kNumChannels; ++ch) glide (muteW[ch], muteT[ch]);      // MUTE, 5 ms (none once there)
        for (int m = 0; m < 3; ++m) modeW[m] += aMode * (modeT[m] - modeW[m]);
        detune += aParam * (detuneT - detune);
        staticGain += aParam * (staticT - staticGain);
        damp += aParam * (dampT - damp);
        excite += aFast * (exciteT - excite);
        wetAW += aMode * (wetAT - wetAW); wetBW += aMode * (wetBT - wetBW); levelW += aMode * (levelT - levelW);
        glide20 (eB, eBT);
        if (aRuns || bRuns)
        {
            dissolveNow.dissolve += aParam * (dissolveP.dissolve - dissolveNow.dissolve);      // smoothed like every other control
            dissolveNow.spray += aParam * (dissolveP.spray - dissolveNow.spray);
            dissolveNow.regen += aParam * (dissolveP.regen - dissolveNow.regen);
            dissolveNow.drive += aParam * (dissolveP.drive - dissolveNow.drive);
            stagingW += aMode * (stagingT - stagingW);
            dissolveNow.time = dissolveP.time;                                                 // (glides inside Dissolve)
            dissolveNow.damp = damp;
        }
    }

    void snapControls (const Controls& c) noexcept
    {
        for (int i = 0; i < kNumParams; ++i) pc[i] = clamp01 (c.p[i]);      // first: what follows must not see the values of before
        lastSpaceClear = c.spaceClear;      // CLEAR: a press counts from here on, not the count a state or a host brings with it
        for (int a = 0; a < kNumLoopActions; ++a) lastLoopAction[a] = c.la[(size_t) a];      // LOOP's actions, likewise (LP-04)
        if (c.plan.valid()) live = next = c.plan;      // the first block's plan, at once: nothing is sounding to fade (RD10)
        updateTargets (c, false);      // DRIFT does not step here: once a control interval, PANIC or not (C3.9)
        for (int m = 0; m < 3; ++m) modeW[m] = modeT[m];
        std::copy (mixT, mixT + 2 * kNumChannels, mixNow); std::copy (muteT, muteT + kNumChannels, muteW); std::copy (alignT, alignT + kNumAligned, alignW);
        detune = detuneT; damp = dampT; excite = exciteT;
        dissolveNow = dissolveP;
        stagingW = stagingT;
        for (int k = 0; k < 3; ++k) roomE[k] = roomET[k];
        koruptE = koruptET; eA = eAT; eB = eBT; eR = eRT;
        wetAW = wetAT; wetBW = wetBT; levelW = levelT;
        std::copy (koruptTo, koruptTo + kNumKoruptParams, koruptNow);
        std::copy (loopTo, loopTo + kNumLoopParams, loopNow);
        for (auto& f : waiting) { f.dissolve = dissolveNow; f.staging = stagingW; f.level = pc[kLevel]; }      // DISSOLVE B starts where its controls are, not where they were built;
                                                                                                         // and the master's LEVEL, so a cable into MASTER IN is heard from the first sample (A45)
    }

    double fs = 48000;
    int refSize = 0, refW = 0, tick = 0;
    bool first = true;
    std::array<std::vector<float>, 2> refDelay;
    std::array<float, 2> svfA {}, svfB {}, refLp {};
    float pc[kNumParams] = {}, pt[kNumParams] = {}, modeW[3] = {}, modeT[3] = {};
    float mixNow[2 * kNumChannels] = {}, mixT[2 * kNumChannels] = {}, muteW[kNumChannels] = {}, muteT[kNumChannels] = {}, chanPeak[kNumChannels] = {};      // the mixer
    bool muteGate[kNumChannels] = {};      // each MUTE gate's state (A74)
    std::vector<float> alignLine[kNumAligned];      // RT-38: `late` stereo samples each, interleaved
    float alignW[kNumAligned] = {}, alignT[kNumAligned] = {};
    int alignAt = 0, drain[kNumAligned] = {};      // drain: samples the line of an input with nothing in it still holds
    bool lineUsed[kNumAligned] = {};
    float detune = 0, detuneT = 0, damp = 0.5f, dampT = 0.5f;
    float excite = 0, exciteT = 0, rootHz = 110;
    float ringPhase = 0, refLfo = 0, rFast = 0, rSlow = 0, bFast = 0, bSlow = 0;
    std::array<float, kNumInputs> mod {};   // smoothed value at each input (index 0, the audio input, unused)
    StaticSource tunerStatic;
    Dissolve dissolve, after;      // DISSOLVE A and DISSOLVE B, each its own state (A50)
    Dissolve::Params dissolveP, dissolveNow;
    bool aHeard = false, aRuns = false, bHeard = false, bRuns = false;
    float eA = 0, eAT = 0, eB = 0, eBT = 0, wetAW = 1, wetAT = 1, wetBW = 1, wetBT = 1, levelW = 1, levelT = 1;
    float hitScan = 0.0f, hitPeak = 0.0f, wander[2] = { 0.0f, 1.7f };
    TriggerDetector strikeHits;      // STRIKE's hits
    RingsPath rings;
    RingsPath::Params ringsP;
    RoomSection roomSection;      // ROOM (docs/p1/ROOM.md)
    float roomE[3] = {}, roomET[3] = {}, switchStep = 0;
    bool roomRuns[3] = {};
    std::array<float, kNumSpaceParams> roomSp {};
    bool hears[kNumNodes] = {};                            // the processors a cable hears (hearing())
    bool refRuns = false;
    float eR = 0, eRT = 0;
    RoutingPlan live {};      // the plan in use (RD10: the last valid one adopted)
    RoutingPlan next {};      // the newest valid plan, adopted once what it changes is silent
#ifdef WILDBAND_ENGINE_PROBE
    mutable float heardL[kNumInputs] {}, heardR[kNumInputs] {};
#endif
    float gate[kNumInputs], gateT[kNumInputs], gateStep = 0;
    bool gating = false;
    bool planChanged = false;      // adopt() took a plan whose cables differ: hearing() fades in what it makes heard again (RT-24f)
    bool loopRanBefore = false;    // LOOP ran at the last hearing(): its start fades in what it makes heard again (RT-24f, A57)
    int lastSpaceClear = 0;
    korupt::Channel korupt;       // KORUPT (docs/p1/KORUPT.md)
    float koruptE = 0, koruptET = 0;      // its switch: 1 on, 0 bypassed (A42, S1), fading 20 ms (KR-03)
    float koruptGain = 1.0f, koruptNow[kNumKoruptParams] = {}, koruptTo[kNumKoruptParams] = {};
    int koruptStep[2] = {};      // the programs' last steps under a CV (A72, OD-5): control state, kept through PANIC
    bool koruptRuns = false;      // its DSP: where it is heard, on or fading off
    loop::Loop loop;              // LOOP (docs/p1/LOOP.md)
    float loopNow[kNumLoopParams] = {}, loopTo[kNumLoopParams] = {};
    float loopEnv = 0.0f, aLoopAttack = 0.0f, aLoopRelease = 0.0f;      // ENV's follower (A72)
    uint32_t loopEndsSeen = 0;                                           // LOOP's ends() at the last interval: END> (A72)
    bool loopSizeMoved = false, loopPlain = true;      // a cable into SIZE, and the side of N1's boundary LOOP is on (A72, OD-6)
    int lastLoopAction[kNumLoopActions] = {};
    bool loopRuns = false, loopHasStatic = false, loopSnap = false;
    LoopEdits loopEdits;          // the editor's, from the UI thread
    LoopView loopViewOut;         // the snapshot being written
    size_t loopFolded = 0;        // frames in the overview
    bool ringsRunning = false;
    std::vector<Waiting> waiting;
    int late = 0, waitAt = 0, restIn = 0, bIn = 0;
    float stagingW = 1.0f, stagingT = 1.0f;
    float staticGain = 0, staticT = 0, gapSeconds = 0;
    int lastRequest = 0;
    bool staticMuted = false;
    bool micFed = false, micHeld = false;      // A18: a stream handed in this block; PANIC's hold
    float micW = 0.0f, micT = 0.0f, micL_ = 0.0f, micR_ = 0.0f;
    float strikePlugged = 0, strikeSeen = 0, strikeRelease = 0, aMod = 0;
    float strikeEase = 0, strikeReleaseFast = 0, strikeReleaseOrganic = 0, aEaseUp = 0, aEaseDown = 0;
    float aParam = 0, aMode = 0, aFast = 0, aFastRel = 0, aSlow = 0;
};

} // namespace wildband

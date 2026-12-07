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
#include <vector>
#ifdef WILDBAND_ENGINE_PROBE
#include <functional>
#endif

#include "Dissolve.h"
#include "Korupt.h"
#include "Loop.h"
#include "LoopEdit.h"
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
struct Dial { int station; float offCentre; };
inline Dial dial (float tune, int numStations) noexcept
{
    if (numStations <= 1) return { 0, 0.0f };
    const float pos = clamp01 (tune) * (float) numStations;
    const int i = std::min (numStations - 1, (int) pos);
    const float d = std::abs (pos - (float) i - 0.5f) * 2.0f;
    return { i, clamp01 ((d - 0.4f) / 0.6f) };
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

/** LOOP (docs/p1/LOOP.md): its five knobs, host parameters after KORUPT's (LI-05), saved by name; and its five actions,
    MIDI-learnable, never host parameters (automation must never capture) and never saved. Their order is fixed. */
enum LoopParam : int { kLoopLevel, kLoopSpeed, kLoopSize, kLoopDensity, kLoopScan, kNumLoopParams };
inline constexpr const char* loopParamIds[kNumLoopParams] = { "loop.level", "loop.speed", "loop.size", "loop.density", "loop.scan" };
inline constexpr const char* loopParamNames[kNumLoopParams] = { "LEVEL", "SPEED", "SIZE", "DENSITY", "SCAN" };      // on LOOP's panel; hosts show "LOOP " + these
inline constexpr float loopParamDefaults[kNumLoopParams] = { 1.0f, 0.75f, 0.0f, 0.3f, 0.0f };      // SPEED 0.75: unity forward (M2)
inline std::array<float, kNumLoopParams> loopDefaults() noexcept { std::array<float, kNumLoopParams> a {}; for (int i = 0; i < kNumLoopParams; ++i) a[(size_t) i] = loopParamDefaults[i]; return a; }
enum LoopAction : int { kLoopCapture, kLoopPlay, kLoopMark, kLoopNext, kLoopClear, kNumLoopActions };
inline constexpr const char* loopActionNames[kNumLoopActions] = { "CAPTURE", "PLAY", "MARK", "NEXT", "CLEAR" };
inline constexpr const char* loopActionIds[kNumLoopActions] = { "loop.capture", "loop.play", "loop.mark", "loop.next", "loop.clear" };      // MIDI targets, saved by name (LI-08)
/** The mixer (docs/p2/ROUTING.md, section 5): each channel's LEVEL, PAN and MUTE, host parameters after LOOP's (RT-11,
    version hint 6), MIDI-learnable, saved by name. MUTE is a switch, on from 0.5. Their order is fixed. */
enum MixerParam : int { kMixLevel1, kMixLevel2, kMixLevel3, kMixLevel4, kMixPan1, kMixPan2, kMixPan3, kMixPan4, kMixMute1, kMixMute2, kMixMute3, kMixMute4, kNumMixerParams };
constexpr int kNumChannels = 4;
inline constexpr const char* mixerParamIds[kNumMixerParams] = { "mixer.level_1", "mixer.level_2", "mixer.level_3", "mixer.level_4", "mixer.pan_1", "mixer.pan_2", "mixer.pan_3",
                                                                "mixer.pan_4", "mixer.mute_1", "mixer.mute_2", "mixer.mute_3", "mixer.mute_4" };
inline constexpr const char* mixerParamNames[kNumMixerParams] = { "LEVEL 1", "LEVEL 2", "LEVEL 3", "LEVEL 4", "PAN 1", "PAN 2", "PAN 3", "PAN 4", "MUTE 1", "MUTE 2", "MUTE 3", "MUTE 4" };   // hosts show "MIXER " + these
inline constexpr float mixerParamDefaults[kNumMixerParams] = { 0.75f, 0.75f, 0.75f, 0.75f, 0.5f, 0.5f, 0.5f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f };      // unity, centre, on (MX-01)
/** RD9: the mixer's channels the engine delays by `late`, to align them with the voice: those whose sources never passed
    through Rings (its resonator, or the voice after it). One that did is not delayed, nor one with nothing in it. Paths
    summed at an input are not aligned with each other (RD9). */
inline std::array<bool, kNumChannels> alignedChannels (const RoutingPlan& p) noexcept
{
    uint32_t after = (1u << kStepRings) | (1u << kStepVoiceWet);      // the steps that hear Rings's answer
    for (bool grew = true; grew;)
    {
        grew = false;
        p.forEachEdge ([&] (int from, int to, bool, int) { if (((after >> from) & 1u) != 0 && ((after >> to) & 1u) == 0) { after |= 1u << to; grew = true; } });
    }
    std::array<bool, kNumChannels> a {};
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        const int in = kMixerIn1 + ch, i = in - kFirstInput;
        bool any = false, heard = false;
        for (const auto s : p.source[i]) if (s >= 0) if (const int st = stepOf (s); st >= 0) { any = true; heard = heard || ((after >> st) & 1u) != 0; }      // -1 ends the list
        if (! any && normalOf (in) >= 0 && ! p.normalOff[i]) { any = true; heard = ((after >> normalOf (in)) & 1u) != 0; }
        a[(size_t) ch] = any && ! heard;
    }
    return a;
}
inline std::array<float, kNumMixerParams> mixerDefaults() noexcept { std::array<float, kNumMixerParams> a {}; for (int i = 0; i < kNumMixerParams; ++i) a[(size_t) i] = mixerParamDefaults[i]; return a; }

struct Controls
{
    float p[kNumParams] = {};
    Mode mode = Mode::Engine;
    float detune = 0.0f;   // Dial::offCentre
    float gap = 0.0f;      // Radio::tuneGap: 0 = the station is playing, 1 = the receiver is fetching the one just asked for
    int request = 0;       // Radio::request: changes with every station request, so each one gets its own static
    int model = 0;         // the resonator: 0 = modal, 1 = sympathetic strings, 2 = inharmonic string (RingsVoice::Model)
    // Selectable in every shell and saved (docs/p1/RINGS-R8.md):
    int dissolve = 0;      // where DISSOLVE is (kNumDissolves): 0 = nowhere, 1 = instead of the resonator, 2 = before it, 3 = after it, 4 = half of 2 and half of 3. Anything else counts as nowhere
    int decay = 0;         // FEEDBACK in the sympathetic strings, whose own decay upstream keeps near 10 s: 0 = as upstream, 1 = their output is damped with it
    int drift = 0;         // DRIFT in the resonator: 1 = movement around a fixed position, anything else = its position, which stays
    // What the instrument plays, not offered as a choice. The values here are what the gates were registered with:
    int stereo = 0;        // the modal model near DRIFT's centre, where upstream's right output is silent: 1 = step over it, anything else = as upstream
    int strum = 0;         // what a hit in STRIKE adds: 2 = a pluck beside the broadcast, which sounds as without it, as strong as the hit, its DEPTH and COUPLE; 0 = nothing; 1 = upstream's own pluck
    int staging = 1;       // DISSOLVE's loop after the resonator: 1 = saturating lower (kKneeAfter); 0 = as auditioned at R6, which the gates compare with
    static constexpr int kPlayedStereo = 1, kPlayedStrum = 2, kPlayedDissolve = 4, kPlayedStrikeResponse = 2;      // what the instrument plays, and where DISSOLVE is in a new one (docs/p1/OWNER-R7-AUDITION.md)
    int strikeResponse = 0;   // how the steady excitation backs off for hits (docs/p0/STRIKE-RESPONSE.md): 0 = Held, as the gates were registered, 1 = Fast, 2 = Organic, which is what is played
    EnvFrame room;         // EnvBus::read (the microphone, not ROOM)
    // ROOM, the filter, delay and reverb after the voice (docs/p1/ROOM.md): on/off is saved configuration, the nine are controls
    int space = 0;         // 1 = ROOM on; anything else, off: the engine's output is then exactly as without ROOM
    std::array<float, kNumSpaceParams> sp = spaceDefaults();
    int spaceClear = 0;    // changes with every press of CLEAR (ROOM only)
    // KORUPT, on the excitation before the resonator (docs/p1/KORUPT.md, KD2): on/off and the five choices are saved
    // configuration, the five knobs are controls. The original (as written) is an audition comparison, never saved (KR-08)
    int korupt = 0;        // 1 = KORUPT on; anything else, bypassed (A42, S1): with no cable into it, the output exactly as without KORUPT (KR-01)
    int mic = 0;           // MIC's audio input (docs/p2/ROUTING.md, A18): 1 = on, while the shell hands the engine a stream; anything else, off. Never saved
    int koruptVoice = 1;   // KORUPT's IN VOICE (docs/p2/ROUTING.md, section 12, S1): 0 = out of the voice; anything else, its MIXED in the voice
    int loopVoice = 1;     // LOOP's IN VOICE (docs/p2/ROUTING.md, section 3): 0 = its playback only at loop.audio_out; anything else, in the voice
    std::array<float, kNumKoruptParams> kp = koruptDefaults();
    std::array<int, kNumKoruptChoices> kc {};      // each within koruptChoiceCounts; anything else counts as 0
    bool koruptOriginal = false;
    // LOOP, on the excitation before KORUPT (docs/p1/LOOP.md): the five knobs are controls; each action is a counter that
    // changes with every press, applied at the next control tick (one of each per tick at most), never saved
    std::array<float, kNumLoopParams> lp = loopDefaults();
    std::array<int, kNumLoopActions> la {};
    std::array<float, kNumMixerParams> mx = mixerDefaults();      // the mixer (section 5): LEVEL, PAN, MUTE (on from 0.5)
    RoutingPlan plan = RoutingPlan::fromGraph (Graph::defaultPatch());
};

/** What the standalone's `labVoice` setting (before P1-R: 0 = original resonator, 1 = Dissolve, 2 = Dissolve into it, 3..5 = Rings) means now.
    The original resonator is gone by decision; what replaces it is the default model. */
struct SavedVoice { int model, dissolve; };
inline SavedVoice fromLabVoice (int v) noexcept { return v >= 3 && v <= 5 ? SavedVoice { v - 3, 0 } : v == 1 || v == 2 ? SavedVoice { 0, v } : SavedVoice { 0, 0 }; }

class Engine
{
public:
    static constexpr float kCeiling = 0.89f;   // about -1 dBFS; the output never exceeds it
    static constexpr int kControlInterval = 16;
    /** The wet level with DISSOLVE nowhere, instead of, before, after the resonator, and half and half: as auditioned and preferred (docs/p1/RINGS-R6.md). */
    static constexpr float kTrim[5] = { 1.0f, 1.39f, 1.16f, 1.43f, 1.58f };
    /** The one thing R8 changed of those levels (docs/p1/RINGS-R8.md): after the resonator, whose output is some 10 dB lower than a broadcast, DISSOLVE's loop
        saturates at a quarter, not at 1, so that what builds up there does not rely on the safety clip. Stations sound as they did. */
    static constexpr float kKneeAfter = 4.0f;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        refSize = (int) (fs * kRefDelaySeconds) + 4;
        for (auto& d : refDelay) d.assign ((size_t) refSize, 0.0f);
        aParam = onePoleCoeff (0.015, fs); aMode = onePoleCoeff (0.03, fs);
        aMod = onePoleCoeff (0.02, fs / kControlInterval);
        tunerStatic.prepare (fs);
        dissolve.prepare (fs);
        after.prepare (fs);
        rings.prepare (fs);
        roomSection.prepare (fs);
        spaceStep = (float) (1.0 / (kSpaceFadeSeconds * fs));
        korupt.prepare ((float) fs);
        koruptStep = (float) (1.0 / (kSpaceFadeSeconds * fs));
        gateStep = (float) (1.0 / (0.005 * fs));            // RD10: 5 ms
        loop.corrections = loop::Corrections::all();      // what the candidate plays (LD5)
        loop.prepare (fs);                                 // at the same rate it keeps the loop as it is; at another it empties (LD8)
        loopRuns = loop.capturing() || loop.sounding();
        late = rings.latency();
        waiting.assign ((size_t) late, {});
        for (auto& a : alignLine) a.assign ((size_t) (2 * std::max (late, 1)), 0.0f);      // RD9: the mixer's alignment lines
        alignAt = 0;
        std::fill (drain, drain + kNumChannels, 0);
        gapSeconds = 0.0f;
        staticMuted = false;
        strikeRelease = (float) std::exp (-1.0 / (2.0 * fs / kControlInterval));
        strikeReleaseFast = (float) std::exp (-1.0 / (0.25 * fs / kControlInterval));
        strikeReleaseOrganic = (float) std::exp (-1.0 / (1.5 * fs / kControlInterval));
        aEaseUp = onePoleCoeff (0.35, fs / kControlInterval);
        aEaseDown = onePoleCoeff (1.2, fs / kControlInterval);
        aFast = onePoleCoeff (0.002, fs); aFastRel = onePoleCoeff (0.06, fs); aSlow = onePoleCoeff (0.3, fs);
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
        loopRuns = false;
    }

    /** Clears all audio state; controls keep their values. Safe on the audio thread. */
    void reset() noexcept
    {
        staticGain = 0.0f;
        if (dissolveHeard || dissolveRunning) dissolve.reset();      // (1-2 MB: only if it has been used since it was last cleared)
        if (afterHeard || afterRunning) after.reset();
        dissolveHeard = afterHeard = false;
        rings.reset();
        ringsRunning = true;
        roomSection.clear();      // ROOM: exact silence at once (RM-09, RM-11); on or off is snapped at the next block
        spaceW = spaceT = 0.0f; spaceRunning = spaceInVoice = false;
        korupt.reset();           // KORUPT: empty, and silent on silence in the corrected version (KR-05)
        koruptE = koruptET = 0.0f; koruptV = koruptVT; koruptRuns = koruptInVoice = koruptNeeded = false;
        micW = micT = 0.0f;
        for (auto& h : cableHears) h = false;
        loopW = loopT;
        restIn = afterIn = late;
        hitSince = 1.0f; hitArmed = true; hitScan = hitPeak = 0.0f; wander[0] = 0.0f; wander[1] = 1.7f;
        std::fill (waiting.begin(), waiting.end(), Waiting {});
        for (auto& a : alignLine) std::fill (a.begin(), a.end(), 0.0f);      // A3
        std::fill (drain, drain + kNumChannels, 0);
        waitAt = 0;
        for (auto& d : refDelay) std::fill (d.begin(), d.end(), 0.0f);
        svfA = {}; svfB = {}; refLp = {};
        refW = 0; tick = 0; ringPhase = refLfo = 0.0f; rFast = rSlow = 0.0f;
        mod = {};
        strikeSeen = strikeEase = strikePlugged = 0.0f;
        wire = {};
        std::fill (cvNow, cvNow + kNumCvOuts, 0.0f);
        live = next;                                         // nothing to fade: the plan waited for is adopted
        for (auto& g : gate) g = 1.0f;
        for (auto& g : gateT) g = 1.0f;
        for (auto& g : placeG) g = 1.0f;
        for (auto& g : placeGT) g = 1.0f;
        gating = false;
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

            // The voice, as its modules and its own stages (docs/p2/ROUTING.md, section 2), in the plan's order. Each step
            // reads its inputs from the patch: its cables, or its normal. The default patch's order is the voice's, so with no
            // cable these are the P1 instrument's statements in its order, sample for sample (RT-01). ROOM's clock runs once
            // a sample, before and after, wherever its three are (RD15). The master comes last, where no patch reaches it.
            Frame f;
#ifdef WILDBAND_ENGINE_PROBE
            std::fill (heardL, heardL + kNumInputs, 0.0f); std::fill (heardR, heardR + kNumInputs, 0.0f);
#endif
            const bool room = spaceRunning;
            micW = micT > micW ? std::min (micT, micW + gateStep) : std::max (micT, micW - gateStep);      // 5 ms, on and off (A18)
            micL_ = micFed ? micW * sanitize (micL[s]) : 0.0f; micR_ = micFed ? micW * sanitize (micR != nullptr ? micR[s] : micL[s]) : 0.0f;
            if (room) roomSection.begin();
            for (const auto step : live.order) run (step, f, radioL[s], radioR[s], local[s]);
            if (room) roomSection.end();      // (after VOICE OUT, which may have cleared it: nothing of a clear is left for end())
            master (f, outL[s], outR[s]);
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

    /** Samples between input and output, in every voice and mode. Depends on the sample rate only. */
    int latency() const noexcept { return late; }
    /** What the resonator is told at this moment (tests, telemetry). */
    const RingsPath::Params& resonator() const noexcept { return ringsP; }
    float strikeBackoff() const noexcept { return strikePlugged; }                     // 0..1: how far the steady excitation is backed off (tests, LAB)
    size_t dissolveMemoryBytes() const noexcept { return dissolve.memoryBytes() + after.memoryBytes(); }
    size_t roomMemoryBytes() const noexcept { return roomSection.memoryBytes(); }
    bool koruptRunning() const noexcept { return koruptRuns; }      // tests
    bool loopRunning() const noexcept { return loopRuns; }          // tests
    bool roomRunning() const noexcept { return spaceRunning; }      // tests
    bool dissolveRunningNow() const noexcept { return dissolveRunning; }     // tests (DISSOLVE's instance before the resonator)
    bool resonatorRunning() const noexcept { return ringsRunning; }
    bool placeSuspended (int place) const noexcept { return live.placeOff[place]; }  // tests
    /** An audio output's last sample, left (0) or right (1) (tests). */
    float output (int port, int side) const noexcept
    {
        if (port >= 0 && port < kFirstCvOut) return side == 0 ? wire.l[port] : wire.r[port];
        return port >= kFirstCvOut && port < kFirstInput ? cvNow[port - kFirstCvOut] : 0.0f;
    }
    const loop::Loop& looper() const noexcept { return loop; }      // tests
#ifdef WILDBAND_ENGINE_PROBE
    /** Tests only, never compiled into the instrument (docs/p2/ROUTING.md, A16): each audio input as its module read it this
        sample, after RD10's gate (resonator.audio_in: the crossfaded excitation; 0 if nothing read it), and a call after
        each sample, so that a test reads inputs and outputs sample by sample at any block size. No sample changes. */
    float heard (int input, int side) const noexcept { return side == 0 ? heardL[input - kFirstInput] : heardR[input - kFirstInput]; }
    std::function<void (const Engine&)> eachSample;
    /** Tests only (A29, A30): what an input reads this sample, replaced after RD10's gate (a replay of a recorded input, or a
        gain in a loop for RT-07's positive control). Unset, it changes nothing */
    std::function<void (int input, float& l, float& r)> replace;
    /** Tests and the lab only (A31): the trim on KORUPT's patch outputs; at 1, the outputs untrimmed, to compare with */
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
    static float sanitize (float x) noexcept { return std::isfinite (x) ? std::min (4.0f, std::max (-4.0f, x)) : 0.0f; }
    float radioLevel() const noexcept { return clamp01 ((20.0f * std::log10 (rSlow + 1.0e-6f) + 50.0f) / 40.0f); } // -50 .. -10 dBFS
    float radioActivity() const noexcept { return clamp01 ((rFast - rSlow) / (rSlow + 0.01f)); }

    // ---- the patch's wires (A3, A9): each audio output's last sample, and the voice's points that are normals' sources, kept
    // from one sample to the next, so that a read one sample late finds that point and not a later stage
    struct Wire
    {
        float l[kFirstCvOut] {}, r[kFirstCvOut] {};
        float inL = 0, inR = 0, loopL = 0, loopR = 0, koruptL = 0, koruptR = 0, exL = 0, exR = 0, wetL = 0, wetR = 0, outL = 0, outR = 0;
    };
    Wire wire;
    float cvNow[kNumCvOuts] {};      // the control outputs: the radio's and the room's at the control rate, KORUPT's every sample
    void put (int output, float l, float r) noexcept
    {
#ifdef WILDBAND_ENGINE_PROBE
        if (shape) shape (output, l, r);
#endif
        wire.l[output] = l; wire.r[output] = r;
    }

    // ---- the voice's steps, one sample each (docs/p2/ROUTING.md, section 2). What one step leaves the next.
    struct Waiting { float xl, xr, dl, dr, refL, refR, mix, level, engine, dry, reference, alone, after, trim, staging; Dissolve::Params dissolve; };      // on its way to the mix
    struct Frame
    {
        float xl = 0, xr = 0, loc = 0;       // the excitation, as it goes through the voice; LOCAL's sample
        float dl = 0, dr = 0, exL = 0, exR = 0, refL = 0, refR = 0, rl = 0, rr = 0;
        Waiting now {};
        float wetL = 0, wetR = 0, vl = 0, vr = 0, pl = 0, pr = 0, l = 0, r = 0;
        float ll = 0, lr = 0;                // LOOP's playback, for its place
        bool loopHeard = false;
    };

    /** RADIO, with the TUNE "detune" ring modulator. While the receiver is fetching a station, synthesized static takes the
        broadcast's place HERE, at the radio input, so it is detuned, patched and resonated like one. (Nothing is added when
        there is no static, so STATIC at 0 leaves every sample as it was.) And its control (PRD P0-04): slow level and activity.
        It writes only its outputs, never the frame: the voice's excitation is VOICE IN's (RT-25, A48) */
    void radioNode (float inL, float inR) noexcept
    {
        float l = sanitize (inL), r = sanitize (inR);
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
        put (kRadioAudioOut, l, r);
    }
    void localNode (Frame& f, float in) noexcept { f.loc = sanitize (in); }
    /** The cables into resonator.audio_in, each cross-faded (A2), so plugging and pulling one never clicks. RADIO and LOCAL
        in P1's arithmetic, not sanitized again (A9); any other, sanitized, added only while it is heard */
    void voiceIn (Frame& f) noexcept
    {
        f.xl = srcW[kRadioAudioOut] * wire.l[kRadioAudioOut] + srcW[kLocalAudioOut] * wire.l[kLocalAudioOut];
        f.xr = srcW[kRadioAudioOut] * wire.r[kRadioAudioOut] + srcW[kLocalAudioOut] * wire.r[kLocalAudioOut];
        for (int o = kLocalAudioOut + 1; o < kFirstCvOut; ++o)
            if (srcW[o] != 0.0f) { f.xl += srcW[o] * sanitize (wire.l[o]); f.xr += srcW[o] * sanitize (wire.r[o]); }
#ifdef WILDBAND_ENGINE_PROBE
        if (replace) replace (kResAudioIn, f.xl, f.xr);
        heardL[kResAudioIn - kFirstInput] = f.xl; heardR[kResAudioIn - kFirstInput] = f.xr;
#endif
    }
    /** LOOP: by its normal it hears that excitation, never itself (LI-10). Its output, the playback times LEVEL. While it is
        EMPTY or STOPPED (its fade ended), none of this runs (LI-01) */
    void loopNode (Frame& f) noexcept
    {
        put (kLoopAudioOut, 0.0f, 0.0f);
        if (! loopRuns) return;
        for (int i = 0; i < kNumLoopParams; ++i) loopNow[i] += aParam * (loopTo[i] - loopNow[i]);
        setLoopKnobs();
        if (loop.capturing() && staticGain * srcW[0] > 1.0e-3f) loopHasStatic = true;      // LI-03
        float il, ir;
        read (kLoopAudioIn, wire.inL, wire.inR, il, ir);
        f.loopHeard = loop.sounding();
        loop.process (il, ir, f.ll, f.lr);
        if (loop.capturedFrames() > loopFolded) foldOverview();      // LOOP's editor: the overview, from the reel
        if (f.loopHeard) put (kLoopAudioOut, loopNow[kLoopLevel] * f.ll, loopNow[kLoopLevel] * f.lr);
        loopRuns = loop.capturing() || loop.sounding();
    }
    /** LOOP's place: its playback, times LEVEL, added to the excitation before KORUPT, so that everything after hears it.
        (The playback, not the output's product, so that the place is P1's arithmetic) */
    void voiceLoop (Frame& f) noexcept
    {
        loopW = loopT > loopW ? std::min (loopT, loopW + koruptStep) : std::max (loopT, loopW - koruptStep);      // IN VOICE: 20 ms
        if (! f.loopHeard || live.placeOff[kPlaceLoop] || loopW == 0.0f) return;
        const float g = placeG[kPlaceLoop] * loopW;
        const float level = g == 1.0f ? loopNow[kLoopLevel] : g * loopNow[kLoopLevel];
        f.xl += level * f.ll; f.xr += level * f.lr;
    }
    /** KORUPT. Its switch is a bypass (A42, S1): on, it processes what its input brings; off, MIXED is that input, in
        stereo and untouched (neither VINTAGE's trim nor A31's), SQUARE, OSC, SUB and its control outputs nothing, and its
        DSP does not run. The two cross in 20 ms (KR-03). It reads its input wherever it is needed: in the voice, or heard by
        a cable. A cable never turns it on. Mono in, the same out on both channels */
    void koruptNode (Frame&) noexcept
    {
        for (const int o : { kKoruptMixedOut, kKoruptSquareOut, kKoruptOscillatorOut, kKoruptSubharmonicOut }) put (o, 0.0f, 0.0f);
        for (const int o : { kKoruptLockOut, kKoruptTrackingOut, kKoruptGlitchOut }) cvNow[o - kFirstCvOut] = 0.0f;
        if (! koruptNeeded) return;
        koruptE = koruptET > koruptE ? std::min (koruptET, koruptE + koruptStep) : std::max (koruptET, koruptE - koruptStep);
        float il, ir;
        read (kKoruptAudioIn, wire.loopL, wire.loopR, il, ir);
        koruptIL = il; koruptIR = ir;
        if (! koruptRuns) { koruptY = 0.0f; put (kKoruptMixedOut, il, ir); return; }      // bypassed
        for (int i = 0; i < kNumKoruptParams; ++i) koruptNow[i] += aParam * (koruptTo[i] - koruptNow[i]);
        auto& kp = korupt.params;
        kp.level = koruptNow[kKoruptLevel]; kp.squareMix = koruptNow[kKoruptSquare]; kp.oscillatorMix = koruptNow[kKoruptOscillator];
        kp.subharmonicMix = koruptNow[kKoruptSubharmonic]; kp.rate = koruptNow[kKoruptRate];
        const auto out = korupt.process (0.5f * (il + ir));
        koruptY = koruptGain * out.mixed;
        const float t = koruptOutTrim, e = koruptE;                    // A31: through a cable only; the voice hears koruptY
        if (e == 1.0f)
        {
            put (kKoruptMixedOut, t * koruptY, t * koruptY);           // as the voice hears it; the three voices raw (RD13)
            put (kKoruptSquareOut, t * out.square, t * out.square);
            put (kKoruptOscillatorOut, t * out.oscillator, t * out.oscillator);
            put (kKoruptSubharmonicOut, t * out.subharmonic, t * out.subharmonic);
            cvNow[kKoruptLockOut - kFirstCvOut] = out.lock;               // read by the control inputs at the control rate
            cvNow[kKoruptTrackingOut - kFirstCvOut] = out.tracking;
            cvNow[kKoruptGlitchOut - kFirstCvOut] = out.glitch;
        }
        else      // crossing to or from the bypass
        {
            const float g = e * t, ty = t * koruptY;
            put (kKoruptMixedOut, il + e * (ty - il), ir + e * (ty - ir));
            put (kKoruptSquareOut, g * out.square, g * out.square);
            put (kKoruptOscillatorOut, g * out.oscillator, g * out.oscillator);
            put (kKoruptSubharmonicOut, g * out.subharmonic, g * out.subharmonic);
            cvNow[kKoruptLockOut - kFirstCvOut] = e * out.lock;
            cvNow[kKoruptTrackingOut - kFirstCvOut] = e * out.tracking;
            cvNow[kKoruptGlitchOut - kFirstCvOut] = e * out.glitch;
        }
        if (koruptE == 0.0f && koruptET == 0.0f) { koruptRuns = false; korupt.reset(); }     // off and faded: bypassed from here (KR-01)
    }
    /** KORUPT's place, its IN VOICE (A42, S1), fading in 20 ms: the voice goes on from KORUPT's MIXED, as the voice hears it
        (koruptY, no A31 trim), crossed with its input by its switch. Where its input is the voice's own (its normal), this is
        P1's arithmetic exactly (KR-01 to KR-03); where it is a cable's, the voice goes on from what that cable brings */
    void voiceKorupt (Frame& f) noexcept
    {
        if (! koruptInVoice) return;
        koruptV = koruptVT > koruptV ? std::min (koruptVT, koruptV + koruptStep) : std::max (koruptVT, koruptV - koruptStep);
        if (! live.placeOff[kPlaceKorupt])
        {
            const float v = placeG[kPlaceKorupt] == 1.0f ? koruptV : placeG[kPlaceKorupt] * koruptV;
            const int ki = kKoruptAudioIn - kFirstInput;
            if (live.source[ki][0] < 0 && ! live.normalOff[ki] && gate[ki] == 1.0f)      // its normal: its input is f.xl, f.xr
            {
                const float w = v == 1.0f ? koruptE : v * koruptE;
                if (w != 0.0f) { f.xl += w * (koruptY - f.xl); f.xr += w * (koruptY - f.xr); }
            }
            else if (v != 0.0f)
            {
                const float e = koruptE, y = koruptY;
                if (e == 1.0f) { f.xl += v * (y - f.xl); f.xr += v * (y - f.xr); }              // on: the normal's arithmetic
                else if (e == 0.0f && v == 1.0f) { f.xl = koruptIL; f.xr = koruptIR; }        // bypassed: what its input brings, exactly
                else
                {
                    const float yl = koruptIL + e * (y - koruptIL), yr = koruptIR + e * (y - koruptIR);
                    f.xl += v * (yl - f.xl); f.xr += v * (yr - f.xr);
                }
            }
        }
        if (koruptV == 0.0f && koruptVT == 0.0f) koruptInVoice = false;      // out of the voice and faded
    }
    /** DISSOLVE, a rolling granular delay, by its normal on the same excitation. Its output, the grains (RD3). Where it is
        nowhere, none of this runs */
    void dissolveNode (Frame& f) noexcept
    {
        f.dl = 0.0f; f.dr = 0.0f;
        if (dissolveRunning || afterRunning)
        {
            dissolveNow.dissolve += aParam * (dissolveP.dissolve - dissolveNow.dissolve);      // smoothed like every other control
            dissolveNow.spray += aParam * (dissolveP.spray - dissolveNow.spray);
            dissolveNow.regen += aParam * (dissolveP.regen - dissolveNow.regen);
            dissolveNow.drive += aParam * (dissolveP.drive - dissolveNow.drive);
            stagingW += aMode * (stagingT - stagingW);
            dissolveNow.time = dissolveP.time;                                                 // (glides inside Dissolve)
            dissolveNow.damp = damp;
        }
        if (dissolveRunning)
        {
            dissolveHeard = true;
            float il, ir;
            read (kDissolveAudioIn, wire.koruptL, wire.koruptR, il, ir);
            dissolve.process (il, ir, f.dl, f.dr, dissolveNow);
        }
    }
    /** DISSOLVE's place before the resonator: the grains, not the radio, excite it */
    void voiceDissolve (Frame& f) noexcept
    {
        f.exL = f.xl; f.exR = f.xr;
        if (dissolveRunning && ! live.placeOff[kPlaceDissolve])
        {
            float before = voiceW[2] + 0.5f * voiceW[4];
            if (placeG[kPlaceDissolve] != 1.0f) before *= placeG[kPlaceDissolve];
            f.exL = f.xl + before * (f.dl - f.xl);
            f.exR = f.xr + before * (f.dr - f.xr);
        }
    }
    /** REFERENCE: an ordinary resonant filter into a feedback delay, for A/B listening */
    void referenceNode (Frame& f) noexcept
    {
        refLfo += 2.0f * kPi * 0.3f / (float) fs;
        if (refLfo > 2.0f * kPi) refLfo -= 2.0f * kPi;
        const float fc = std::min ((float) fs * 0.2f, rootHz * std::exp2 (pc[kDrift] * std::sin (refLfo)));
        const float g = std::tan (kPi * fc / (float) fs), kq = 1.0f / (0.7f + 11.0f * pc[kShape]);
        const float a1 = 1.0f / (1.0f + g * (g + kq));
        const float in[2] = { f.xl, f.xr };
        float* out[2] = { &f.refL, &f.refR };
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
            *out[ch] = filtered + 0.6f * delayed;
        }
        refW = (refW + 1) % refSize;
    }
    /** RINGS: the resonator hears the signal now and answers `late` samples later */
    void ringsNode (Frame& f) noexcept
    {
        f.rl = 0.0f; f.rr = 0.0f;
        if (! ringsRunning) return;
        float il, ir;
        read (kRingsAudioIn, wire.exL, wire.exR, il, ir);
        rings.process (0.5f * (il + ir), f.rl, f.rr, ringsP);
    }
    /** Everything else waits for the resonator here, the controls of the mix included, so that dry, wet and what the hands
        and the host do to them stay together */
    void voiceWait (Frame& f) noexcept
    {
        float trim = 1.0f;
        for (int m = 1; m < 5; ++m) trim += voiceW[m] * (kTrim[m] - 1.0f);
        const float alone = live.placeOff[kPlaceDissolve] ? 0.0f : placeG[kPlaceDissolve] == 1.0f ? voiceW[1] : placeG[kPlaceDissolve] * voiceW[1];
        f.now = { f.xl, f.xr, f.dl, f.dr, f.refL, f.refR, pc[kMix], pc[kLevel], modeW[0], modeW[1], modeW[2], alone, voiceW[3] + 0.5f * voiceW[4], trim, stagingW, dissolveNow };
        if (late > 0)
        {
            std::swap (f.now, waiting[(size_t) waitAt]);
            if (++waitAt == late) waitAt = 0;
        }
    }
    /** After the resonator: what rings dissolves, and the voice's wet (ENGINE, REFERENCE), as ROOM hears it */
    void voiceAfter (Frame& f) noexcept
    {
        f.rl *= 0.5f; f.rr *= 0.5f;
        auto& now = f.now;
        if (afterRunning)
        {
            afterHeard = true;
            float al, ar;
            now.dissolve.drive = 1.0f;                                 // (STRIKE has acted on the resonator already)
            now.dissolve.knee = 1.0f + now.staging * (kKneeAfter - 1.0f);
            after.process (f.rl, f.rr, al, ar, now.dissolve);
            f.rl += now.after * (al - f.rl);
            f.rr += now.after * (ar - f.rr);
        }
        f.wetL = now.trim * ((1.0f - now.alone) * f.rl + now.alone * now.dl); f.wetR = now.trim * ((1.0f - now.alone) * f.rr + now.alone * now.dr);
        if (spaceRunning) { f.vl = now.engine * f.wetL + now.reference * now.refL; f.vr = now.engine * f.wetR + now.reference * now.refR; }
    }
    /** VOICE OUT: MIX, with ROOM's place (the voice through FILTER, DELAY and REVERB, before MIX; nothing in DRY). ROOM off:
        exactly the expressions of before ROOM (RM-01). LEVEL is the master's */
    void voiceOut (Frame& f) noexcept
    {
        const auto& now = f.now;
        if (spaceInVoice) spaceW = spaceT > spaceW ? std::min (spaceT, spaceW + spaceStep) : std::max (spaceT, spaceW - spaceStep);
        if (! spaceInVoice || live.placeOff[kPlaceRoom])
        {
            f.l = (now.dry * now.xl + (1.0f - now.dry) * (1.0f - now.mix) * now.xl + now.mix * (now.engine * f.wetL + now.reference * now.refL));
            f.r = (now.dry * now.xr + (1.0f - now.dry) * (1.0f - now.mix) * now.xr + now.mix * (now.engine * f.wetR + now.reference * now.refR));
        }
        else
        {
            const float w = placeG[kPlaceRoom] == 1.0f ? spaceW : placeG[kPlaceRoom] * spaceW;
            f.vl += w * (f.pl - f.vl); f.vr += w * (f.pr - f.vr);
            f.l = (now.dry * now.xl + (1.0f - now.dry) * (1.0f - now.mix) * now.xl + now.mix * f.vl);
            f.r = (now.dry * now.xr + (1.0f - now.dry) * (1.0f - now.mix) * now.xr + now.mix * f.vr);
        }
        if (spaceInVoice && spaceW == 0.0f && spaceT == 0.0f)      // off: its tails are gone (RM-02), unless a cable still hears it (A9)
        {
            spaceInVoice = false;
            if (! cableHears[kNodeFilter]) { spaceRunning = false; roomSection.clear(); }
        }
    }
    /** One step of the plan. Each step writes its outputs every sample, zeros where its module does not run (A3, A9) */
    void run (int step, Frame& f, float inL, float inR, float loc) noexcept
    {
        switch (step)
        {
            case kStepRadio:        radioNode (inL, inR); break;
            case kStepLocal:        localNode (f, loc); put (kLocalAudioOut, f.loc, f.loc); break;
            case kStepMic:          put (kRoomAudioOut, micL_, micR_); break;      // A18: only while MIC is on; nothing is normalled from it
            case kStepVoiceIn:      voiceIn (f); wire.inL = f.xl; wire.inR = f.xr; break;
            case kStepLoop:         loopNode (f); break;
            case kStepVoiceLoop:    voiceLoop (f); wire.loopL = f.xl; wire.loopR = f.xr; break;
            case kStepKorupt:       koruptNode (f); break;
            case kStepVoiceKorupt:  voiceKorupt (f); wire.koruptL = f.xl; wire.koruptR = f.xr; break;
            case kStepDissolve:     dissolveNode (f); put (kDissolveAudioOut, f.dl, f.dr); break;
            case kStepVoiceDissolve: voiceDissolve (f); wire.exL = f.exL; wire.exR = f.exR; break;
            case kStepReference:    referenceNode (f); break;
            case kStepRings:        ringsNode (f); put (kRingsOddOut, 0.5f * f.rl, 0.5f * f.rl); put (kRingsEvenOut, 0.5f * f.rr, 0.5f * f.rr); put (kRingsAudioOut, 0.5f * f.rl, 0.5f * f.rr); break;
            case kStepVoiceWet:     if (live.placeOff[kPlaceRings]) f.rl = f.rr = 0.0f;      // the wet hears nothing of the resonator (A9)
                                    else if (placeG[kPlaceRings] != 1.0f) { f.rl *= placeG[kPlaceRings]; f.rr *= placeG[kPlaceRings]; }
                                    voiceWait (f); voiceAfter (f); wire.wetL = f.vl; wire.wetR = f.vr; break;
            case kStepFilter:       roomStep (kFilterAudioIn, wire.wetL, wire.wetR, kFilterAudioOut); break;
            case kStepDelay:        roomStep (kDelayAudioIn, wire.l[kFilterAudioOut], wire.r[kFilterAudioOut], kDelayAudioOut); break;
            case kStepReverb:       roomStep (kReverbAudioIn, wire.l[kDelayAudioOut], wire.r[kDelayAudioOut], kReverbAudioOut); break;
            case kStepVoiceOut:     f.pl = wire.l[kReverbAudioOut]; f.pr = wire.r[kReverbAudioOut];
                                    voiceOut (f); wire.outL = f.l; wire.outR = f.r; put (kResAudioOut, f.l, f.r); break;
            case kStepMixer:        mixer(); break;
            default:                break;
        }
    }
    /** An input: the sum of its cables, each sanitized (RD7, RD12), or its normal, untouched; nothing if its normal is
        suspended (A1). A cable from a step that runs later in the plan reads that output's last sample: LOOP's late edges */
    void read (int input, float normalL, float normalR, float& l, float& r) const noexcept
    {
        const int i = input - kFirstInput;
        const int8_t* from = live.source[i];
        if (from[0] < 0) { if (live.normalOff[i]) l = r = 0.0f; else { l = normalL; r = normalR; } }
        else
        {
            l = sanitize (wire.l[from[0]]); r = sanitize (wire.r[from[0]]);
            for (int k = 1; k < kMaxFanIn && from[k] >= 0; ++k) { l += sanitize (wire.l[from[k]]); r += sanitize (wire.r[from[k]]); }
        }
        if (gate[i] != 1.0f) { l *= gate[i]; r *= gate[i]; }      // RD10: on its way out or in
#ifdef WILDBAND_ENGINE_PROBE
        if (replace) replace (input, l, r);
        heardL[i] = l; heardR[i] = r;
#endif
    }
    /** ROOM's FILTER, DELAY or REVERB, each on its own input, on ROOM's one clock (RD15) */
    void roomStep (int input, float normalL, float normalR, int output) noexcept
    {
        put (output, 0.0f, 0.0f);
        if (! spaceRunning) return;
        float l, r;
        read (input, normalL, normalR, l, r);
        if (output == kFilterAudioOut) roomSection.filter (l, r); else if (output == kDelayAudioOut) roomSection.delay (l, r); else roomSection.reverb (l, r);
        put (output, l, r);
    }
    /** The mixer (section 5): channel 1, the voice by its normal, and what is in the other three, each through LEVEL
        ((x / 0.75)²), PAN (a balance) and MUTE, then added. A channel with nothing in it adds nothing (it is skipped). At
        their defaults every gain is exactly 1, so channel 1 passes the voice bit for bit (MX-01, RT-01) */
    void channel (int ch, float& l, float& r) noexcept
    {
        const float x = mixNow[ch] / 0.75f, g = x * x * muteW[ch], p = mixNow[kNumChannels + ch];
        l *= g * std::min (1.0f, 2.0f * (1.0f - p));
        r *= g * std::min (1.0f, 2.0f * p);
        chanPeak[ch] = std::max (chanPeak[ch], std::max (std::abs (l), std::abs (r)));
    }
    /** RD9: a channel whose sources never passed through Rings is heard `late` samples later, as the voice is; a change of
        that (a cable moved upstream) crosses over in 5 ms. Exactly the line's sample, or exactly the input, once there */
    void align (int ch, float& l, float& r) noexcept
    {
        if (late <= 0) return;
        auto& line = alignLine[ch];
        const size_t at = 2 * (size_t) alignAt;
        const float dl = line[at], dr = line[at + 1];
        line[at] = l; line[at + 1] = r;
        glide (alignW[ch], alignT[ch]);
        const float w = alignW[ch];
        if (w > 0.0f) { l = (1.0f - w) * l + w * dl; r = (1.0f - w) * r + w * dr; }
    }
    void mixer() noexcept
    {
        float l, r;
        read (kMixerIn1, wire.outL, wire.outR, l, r);
        align (0, l, r);
        channel (0, l, r);
        for (int in = kMixerIn2; in <= kMixerIn4; ++in)
        {
            const int ch = in - kMixerIn1;
            if (live.source[in - kFirstInput][0] >= 0) { float a, b; read (in, 0.0f, 0.0f, a, b); align (ch, a, b); channel (ch, a, b); l += a; r += b; drain[ch] = late; }
            else if (drain[ch] > 0) { float a = 0.0f, b = 0.0f; align (ch, a, b); channel (ch, a, b); l += a; r += b; --drain[ch]; }      // pulled: its line plays out what it holds (A26), and is left empty
        }
        if (late > 0 && ++alignAt == late) alignAt = 0;
        put (kMixerMixOut, l, r);
    }
    /** The master (docs/p2/ROUTING.md, section 13, S7), after every step: MASTER IN, by its normal MIX OUT's own output
        whatever order the plan ran in (F19), then LEVEL (RD4), then the ceiling. GLUE's place is between LEVEL and the
        ceiling (S6), when it is built */
    void master (const Frame& f, float& outL, float& outR) noexcept
    {
        float l, r;
        read (kMasterAudioIn, wire.l[kMixerMixOut], wire.r[kMixerMixOut], l, r);
        const float level = 2.0f * f.now.level * f.now.level;
        l = level * l; r = level * r;
        outL = kCeiling * std::tanh (l / kCeiling);
        outR = kCeiling * std::tanh (r / kCeiling);
    }

    /** Control rate (so it does not depend on the host's blocks): what runs, and what is forgotten. Dissolve's history is
        temporary: once the voice is deselected and has faded out, what it heard is erased (in pieces, so no single callback
        pays for it), and it can never be replayed later. */
    /** RD10, at the control rate. The newest valid plan is the one to adopt. The audio inputs it changes (their sources, or
        their normal suspended or back; not resonator.audio_in, which has its own crossfade, A2) and the places it suspends or
        brings back fade out over 5 ms, still reading the plan in use; at their zero the new plan is adopted, and they fade
        in. A plan that changes none of them, or arrives while nothing waits, is adopted at once. A newer plan arriving
        during a fade replaces the one waited for: what it changes fades out, what it no longer changes fades back */
    void adopt() noexcept
    {
        bool silent = true;
        for (int i = 0; i < kNumInputs; ++i)
        {
            const int in = kFirstInput + i;
            const bool changed = in != kResAudioIn && ports[in].type == PortType::Audio
                              && (std::memcmp (live.source[i], next.source[i], sizeof (live.source[i])) != 0 || live.normalOff[i] != next.normalOff[i]);
            gateT[i] = changed ? 0.0f : 1.0f;
            silent = silent && (! changed || gate[i] == 0.0f);
        }
        for (int pl = 0; pl < kNumPlaces; ++pl)
        {
            const bool changed = live.placeOff[pl] != next.placeOff[pl];
            placeGT[pl] = changed ? 0.0f : 1.0f;
            silent = silent && (! changed || placeG[pl] == 0.0f);
        }
        if (silent)
        {
            live = next;
            for (auto& g : gateT) g = 1.0f;
            for (auto& g : placeGT) g = 1.0f;
        }
        gating = true;
    }
    void glide (float& g, float target) const noexcept { g = target > g ? std::min (target, g + gateStep) : std::max (target, g - gateStep); }
    /** Which modules a cable hears (A9): one whose output, audio or control, is cabled into a module that runs, back from the
        voice, the mixer and LOOP while it runs, through every module in the voice. ROOM's three are one module here, on one clock (RD15) */
    void hearing() noexcept
    {
        bool runs[kNumNodes] = {};
        runs[kNodeRadio] = runs[kNodeLocal] = runs[kNodeMic] = runs[kNodeVoice] = runs[kNodeMixer] = runs[kNodeMaster] = true;
        runs[kNodeLoop] = loopRuns;
        runs[kNodeKorupt] = (koruptVT > 0.0f && ! live.placeOff[kPlaceKorupt]) || koruptInVoice;     // in the voice, on or bypassed (A42, S1)
        runs[kNodeDissolve] = dissolveRunning;
        runs[kNodeRings] = ringsRunning;
        runs[kNodeFilter] = runs[kNodeDelay] = runs[kNodeReverb] = (spaceT > 0.0f && ! live.placeOff[kPlaceRoom]) || spaceInVoice;
        bool heard[kNumNodes] = {};
        for (bool more = true; more;)
        {
            more = false;
            for (int i = 0; i < kNumInputs; ++i)
            {
                const int to = ports[kFirstInput + i].node;
                if (! runs[to]) continue;
                for (int k = 0; k < kMaxFanIn && live.source[i][k] >= 0; ++k)
                {
                    int from = ports[live.source[i][k]].node;
                    if (from == kNodeDelay || from == kNodeReverb) from = kNodeFilter;
                    if (heard[from]) continue;
                    heard[from] = true;
                    if (! runs[from]) { runs[from] = true; if (from == kNodeFilter) runs[kNodeDelay] = runs[kNodeReverb] = true; more = true; }
                }
            }
        }
        std::copy (heard, heard + kNumNodes, cableHears);
    }
    /** Where DISSOLVE is in the voice. Its place before the resonator suspended (A1), as with no place there (A9): ALONE and
        BEFORE count as nowhere, HALF as AFTER (the instance after the resonator is not patchable, RD3) */
    int dissolvePlace (const Controls& c) const noexcept
    {
        if (! live.placeOff[kPlaceDissolve]) return c.dissolve;
        return c.dissolve == 3 || c.dissolve == 4 ? 3 : 0;
    }
    void keepVoices (const Controls& c) noexcept
    {
        const int place = dissolvePlace (c);
        const bool alone = place == 1, faded = voiceW[1] <= 1.0e-4f && voiceW[2] <= 1.0e-4f && voiceW[4] <= 1.0e-4f;
        const bool on = alone || place == 2 || place == 4 || cableHears[kNodeDissolve];      // in the voice, or heard by a cable (A9)
        if (! on && faded) { if (dissolveHeard) dissolveHeard = ! dissolve.forgetSome (1024); }
        else if (on && dissolveHeard && faded && ! dissolveRunning) dissolve.reset();      // re-selected mid-erase: finish at once
        dissolveRunning = on || ! faded;
        // the same for the one after the resonator, whose weight is heard `late` samples later
        const bool onAfter = place == 3 || place == 4;
        if (onAfter || voiceW[3] > 1.0e-4f || voiceW[4] > 1.0e-4f) afterIn = late;
        else if (afterIn > 0) afterIn -= kControlInterval;
        const bool heard = afterIn > 0;
        if (! heard) { if (afterHeard) afterHeard = ! after.forgetSome (1024); }
        else if (afterHeard && ! afterRunning) after.reset();
        afterRunning = heard;
        // the resonator rests while DISSOLVE stands in for it, or while its place is suspended and no cable hears it, once the
        // last of it has been heard, and then starts empty
        if ((! live.placeOff[kPlaceRings] && (! alone || voiceW[1] < 1.0f - 1.0e-4f)) || cableHears[kNodeRings]) { ringsRunning = true; restIn = late; }
        else if (ringsRunning && (restIn -= kControlInterval) <= 0) { rings.reset(); ringsRunning = false; }
        ringsP.model = c.model;
        ringsP.stereo = c.stereo;
        ringsP.strum = c.strum == 1 || c.strum == 2 ? c.strum : 0;
    }

    /** A hit in STRIKE is a rise of its source through 0.35 after it has been below 0.2, at least 80 ms after the one before. Upstream's pluck has one
        strength, so for it (kind 1, as auditioned) the signal after DEPTH must rise so and COUPLE is on or off. The other is as strong as the peak of
        the hit's first 4 ms, times DEPTH, times COUPLE. A negative DEPTH ducks and never plucks. */
    void hit (float depth, float source, int kind) noexcept
    {
        const float signal = kind == 2 ? source : depth * source, step = (float) kControlInterval / (float) fs;
        hitSince += step;
        if (hitScan > 0.0f)
        {
            hitPeak = std::max (hitPeak, signal);
            if ((hitScan -= step) <= 0.0f && kind == 2 && depth > 0.0f && pt[kCouple] >= 0.01f) { ringsP.velocity = std::min (1.0f, pt[kCouple] * depth * hitPeak); ++ringsP.hits; }
        }
        if (signal < 0.2f) hitArmed = true;
        if (! hitArmed || signal < 0.35f || hitSince < 0.08f || (kind != 2 && pt[kCouple] < 0.01f)) return;
        hitArmed = false;
        hitSince = 0.0f;
        if (kind == 1) ++ringsP.hits;
        if (kind == 2) { hitScan = 0.004f; hitPeak = signal; }
    }

    /** Control rate: every modulation is computed here from the knobs, the radio followers and the room. */
    void updateTargets (const Controls& c) noexcept
    {
        for (int i = 0; i < kNumParams; ++i) pt[i] = clamp01 (c.p[i]);
        if (c.mic != 1) micHeld = false;
        micT = c.mic == 1 && micFed && ! micHeld ? 1.0f : 0.0f;
        detuneT = clamp01 (c.detune);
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
        cvNow[kRadioLevelOut - kFirstCvOut] = radioLevel(); cvNow[kRadioActivityOut - kFirstCvOut] = radioActivity();
        cvNow[kRoomLevelOut - kFirstCvOut] = clamp01 (c.room.level); cvNow[kRoomActivityOut - kFirstCvOut] = clamp01 (c.room.activity);
        cvNow[kRoomBrightnessOut - kFirstCvOut] = clamp01 (c.room.brightness);
        const float* const cv = cvNow;
        for (int o = 0; o < kFirstCvOut; ++o) srcT[o] = live.has (kResAudioIn, o) ? 1.0f : 0.0f;
        for (int in = kResPitchIn; in < kCvInputsEnd; ++in)
        {
            const int from = live.sourceOf (in);
            const bool plugged = from >= kFirstCvOut && from < kFirstInput;
            auto& m = mod[(size_t) (in - kFirstInput)];
            const float depth = plugged ? validDepth (live.depthOf (in)) : 0.0f;
            m += aMod * (depth * (plugged ? cv[from - kFirstCvOut] : 0.0f) - m);     // signed; glides when a cable or its depth moves
            if (in == kResExciteIn)
            {
                hit (depth, plugged ? cv[from - kFirstCvOut] : 0.0f, c.strum);
                // How much the steady excitation backs off. P0 backed off whenever a cable was in STRIKE, even from a
                // source producing nothing, so a dead source dimmed the instrument. Now the back-off needs a source
                // that has actually been active lately: `strikeSeen` follows the source's recent peak (instant up,
                // about 2 s down) and counts as fully present from 0.1. A source that reads zero has no influence.
                const float source = plugged ? cv[from - kFirstCvOut] : 0.0f;
                float presence;
                if (c.strikeResponse == 1)            // B, Fast: short memory, gentle knee - the steady excitation breathes back between hits
                {
                    strikeSeen = std::max (source, strikeSeen * strikeReleaseFast);
                    if (strikeSeen < 1.0e-3f) strikeSeen = 0.0f;
                    strikeEase = strikeSeen;
                    presence = std::min (1.0f, strikeSeen * 3.0f);
                }
                else if (c.strikeResponse == 2)       // C, Organic: swells in, eases out, no hard edge
                {
                    strikeSeen = std::max (source, strikeSeen * strikeReleaseOrganic);
                    if (strikeSeen < 1.0e-3f) strikeSeen = 0.0f;
                    const float target = std::min (1.0f, strikeSeen * 3.0f);
                    strikeEase += (target > strikeEase ? aEaseUp : aEaseDown) * (target - strikeEase);
                    if (strikeEase < 1.0e-4f && target == 0.0f) strikeEase = 0.0f;
                    presence = strikeEase * strikeEase * (3.0f - 2.0f * strikeEase);
                }
                else                                  // A, Held: the existing behaviour, unchanged
                {
                    strikeSeen = std::max (source, strikeSeen * strikeRelease);
                    if (strikeSeen < 1.0e-3f) strikeSeen = 0.0f;
                    strikeEase = std::min (1.0f, strikeSeen);
                    presence = std::min (1.0f, strikeSeen * 10.0f);
                }
                strikePlugged += aMod * (std::max (0.0f, depth) * presence - strikePlugged);
            }
        }
        auto cvIn = [this] (int in) { return mod[(size_t) (in - kFirstInput)]; };

        // ---- ROOM (docs/p1/ROOM.md): on and off fade over 20 ms; it starts from silence; CLEAR acts only while it runs.
        // Each of its nine is its knob plus what its input brings, COUPLE being the master depth of every cable (RM-15,
        // the patch field's rule), within 0..1
        float sp[kNumSpaceParams];
        for (int i = 0; i < kNumSpaceParams; ++i) sp[i] = clamp01 (c.sp[(size_t) i] + pt[kCouple] * cvIn (kFirstSpaceIn + i));
        spaceT = c.space == 1 ? 1.0f : 0.0f;
        std::copy (sp, sp + kNumSpaceParams, roomSp.begin());
        // ---- KORUPT (docs/p1/KORUPT.md): on and off fade over 20 ms (KR-03); each time it is turned on it starts empty, its
        // knobs where they are (KR-04). The corrected version unless the audition asks for the original (KD1)
        for (int i = 0; i < kNumKoruptParams; ++i) koruptTo[i] = clamp01 (c.kp[(size_t) i]);
        koruptET = c.korupt == 1 ? 1.0f : 0.0f;
        koruptVT = c.koruptVoice == 0 ? 0.0f : 1.0f;
        auto& kp = korupt.params;
        kp.oscillatorProgram = choiceOr (0, c.kc[kKoruptOscProgram], koruptChoiceCounts[kKoruptOscProgram]);
        kp.oscillatorRoot = choiceOr (0, c.kc[kKoruptOscRoot], koruptChoiceCounts[kKoruptOscRoot]);
        kp.subharmonicProgram = choiceOr (0, c.kc[kKoruptSubProgram], koruptChoiceCounts[kKoruptSubProgram]);
        kp.subharmonicRoot = choiceOr (0, c.kc[kKoruptSubSource], koruptChoiceCounts[kKoruptSubSource]);
        kp.vibratoMode = c.kc[kKoruptMode] == 1;
        korupt.corrections = c.koruptOriginal ? korupt::Corrections {} : korupt::Corrections::all();
        koruptGain = c.koruptOriginal ? kKoruptOriginalTrim : 1.0f;
        // ---- LOOP (docs/p1/LOOP.md): a retune stops a capture in progress, which then plays (LD7). Each action counts once
        // per tick, in this order: CLEAR, CAPTURE, MARK, NEXT, PLAY. Its knobs snap where they are when it starts running
        for (int i = 0; i < kNumLoopParams; ++i) loopTo[i] = clamp01 (c.lp[(size_t) i]);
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
            if (pressed[kLoopCapture]) { if (! loop.capturing()) { loopHasStatic = false; loopFolded = 0; } loop.capture(); }
            if (pressed[kLoopMark]) loop.mark();
            if (pressed[kLoopNext]) loop.next();
            if (pressed[kLoopPlay]) loop.play();
            loopRuns = loop.capturing() || loop.sounding();
        }
        loopT = c.loopVoice == 0 ? 0.0f : 1.0f;
        for (int i = 0; i < 2 * kNumChannels; ++i) mixT[i] = clamp01 (c.mx[(size_t) i]);
        for (int ch = 0; ch < kNumChannels; ++ch) muteT[ch] = c.mx[(size_t) (kMixMute1 + ch)] >= 0.5f ? 0.0f : 1.0f;
        {      // RD9, for the plan in use; a channel with nothing in it keeps its own, so that its line plays out exactly (A26).
               // One whose line is empty (never filled, or drained: `drain` at 0) takes its new class at once, having nothing to cross from (A35)
            const auto a = alignedChannels (live);
            for (int ch = 0; ch < kNumChannels; ++ch)
                if (ch == 0 || live.source[kMixerIn1 + ch - kFirstInput][0] >= 0)
                {
                    alignT[ch] = a[(size_t) ch] ? 1.0f : 0.0f;
                    if (ch > 0 && drain[ch] == 0) alignW[ch] = alignT[ch];
                }
        }
        // a suspended place is out of the voice (A9), already faded by RD10; back, its module fades in again from nothing
        if (live.placeOff[kPlaceKorupt]) { koruptInVoice = false; koruptV = 0.0f; }
        if (live.placeOff[kPlaceRoom]) { spaceInVoice = false; spaceW = 0.0f; }
        hearing();
        // ROOM runs while in the voice or heard by a cable, from its reset (A9). KORUPT is needed there too, and its DSP runs
        // where it is needed and on, or fading off; a cable never turns it on (A42, S1). Each time it starts it starts empty
        const bool koruptPlaced = koruptVT > 0.0f && ! live.placeOff[kPlaceKorupt], roomPlaced = spaceT > 0.0f && ! live.placeOff[kPlaceRoom];
        if (koruptPlaced) koruptInVoice = true;
        koruptNeeded = koruptInVoice || cableHears[kNodeKorupt];
        if (! koruptNeeded) koruptE = koruptET;
        const bool koruptOn = koruptNeeded && (koruptET > 0.0f || koruptE > 0.0f);
        if (koruptOn && ! koruptRuns) { korupt.reset(); std::copy (koruptTo, koruptTo + kNumKoruptParams, koruptNow); koruptRuns = true; }
        if (! koruptOn && koruptRuns) { koruptRuns = false; korupt.reset(); }
        if ((roomPlaced || cableHears[kNodeFilter]) && ! spaceRunning) { roomSection.set (roomSp.data()); roomSection.snap(); spaceRunning = true; }
        if (roomPlaced) spaceInVoice = true;
        if (spaceRunning && ! spaceInVoice && ! cableHears[kNodeFilter]) { spaceRunning = false; roomSection.clear(); }
        if (spaceRunning) roomSection.set (roomSp.data());
        if (c.spaceClear != lastSpaceClear) { lastSpaceClear = c.spaceClear; if (spaceRunning) roomSection.startClear(); }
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
        for (int m = 1; m < 5; ++m) voiceT[m] = dissolvePlace (c) == m ? 1.0f : 0.0f;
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
        const size_t cap = loop.capacityFrames(), used = loop.capturedFrames(), bins = (size_t) kLoopBins;
        for (; loopFolded < used; ++loopFolded)
        {
            float l, r;
            loop.reel().read (loopFolded, l, r);
            const float peak = std::max (std::fabs (l), std::fabs (r));
            const size_t b = loopFolded * bins / cap;
            auto& bin = loopOverview[b];
            const bool opens = loopFolded == 0 || (loopFolded - 1) * bins / cap != b;
            bin.store (opens ? peak : std::max (peak, bin.load (std::memory_order_relaxed)), std::memory_order_relaxed);
        }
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
        loop.setSpeed (loopNow[kLoopSpeed]); loop.setSize (loopNow[kLoopSize]); loop.setDensity (loopNow[kLoopDensity]); loop.setScan (loopNow[kLoopScan]);
    }

    void smooth() noexcept
    {
        if (gating)
        {
            gating = false;
            for (int i = 0; i < kNumInputs; ++i) if (gate[i] != gateT[i]) { glide (gate[i], gateT[i]); gating = true; }
            for (int pl = 0; pl < kNumPlaces; ++pl) if (placeG[pl] != placeGT[pl]) { glide (placeG[pl], placeGT[pl]); gating = true; }
        }
        for (int i = 0; i < kNumParams; ++i) pc[i] += aParam * (pt[i] - pc[i]);
        for (int i = 0; i < 2 * kNumChannels; ++i) mixNow[i] += aParam * (mixT[i] - mixNow[i]);      // LEVEL and PAN, 15 ms
        for (int ch = 0; ch < kNumChannels; ++ch) glide (muteW[ch], muteT[ch]);      // MUTE, 5 ms (none once there)
        for (int m = 0; m < 3; ++m) modeW[m] += aMode * (modeT[m] - modeW[m]);
        for (int m = 0; m < kFirstCvOut; ++m) srcW[m] += aMode * (srcT[m] - srcW[m]);
        detune += aParam * (detuneT - detune);
        staticGain += aParam * (staticT - staticGain);
        for (int m = 1; m < 5; ++m) voiceW[m] += aMode * (voiceT[m] - voiceW[m]);
        damp += aParam * (dampT - damp);
        excite += aFast * (exciteT - excite);
    }

    void snapControls (const Controls& c) noexcept
    {
        for (int i = 0; i < kNumParams; ++i) pc[i] = clamp01 (c.p[i]);      // first: what follows must not see the values of before
        lastSpaceClear = c.spaceClear;      // CLEAR: a press counts from here on, not the count a state or a host brings with it
        for (int a = 0; a < kNumLoopActions; ++a) lastLoopAction[a] = c.la[(size_t) a];      // LOOP's actions, likewise (LP-04)
        if (c.plan.valid()) live = next = c.plan;      // the first block's plan, at once: nothing is sounding to fade (RD10)
        updateTargets (c);
        for (int m = 0; m < kFirstCvOut; ++m) srcW[m] = srcT[m];
        for (int m = 0; m < 3; ++m) modeW[m] = modeT[m];
        for (int m = 1; m < 5; ++m) voiceW[m] = voiceT[m];
        std::copy (mixT, mixT + 2 * kNumChannels, mixNow); std::copy (muteT, muteT + kNumChannels, muteW); std::copy (alignT, alignT + kNumChannels, alignW);
        detune = detuneT; damp = dampT; excite = exciteT;
        dissolveNow = dissolveP;
        stagingW = stagingT;
        spaceW = spaceT; loopW = loopT;
        koruptE = koruptET; koruptV = koruptVT;
        std::copy (koruptTo, koruptTo + kNumKoruptParams, koruptNow);
        std::copy (loopTo, loopTo + kNumLoopParams, loopNow);
        for (auto& f : waiting) { f.dissolve = dissolveNow; f.staging = stagingW; f.level = pc[kLevel]; }      // DISSOLVE after the resonator starts where its controls are, not where they were built;
                                                                                                         // and the master's LEVEL, so a cable into MASTER IN is heard from the first sample (A45)
    }

    double fs = 48000;
    int refSize = 0, refW = 0, tick = 0;
    bool first = true;
    std::array<std::vector<float>, 2> refDelay;
    std::array<float, 2> svfA {}, svfB {}, refLp {};
    float pc[kNumParams] = {}, pt[kNumParams] = {}, modeW[3] = {}, modeT[3] = {};
    float mixNow[2 * kNumChannels] = {}, mixT[2 * kNumChannels] = {}, muteW[kNumChannels] = {}, muteT[kNumChannels] = {}, chanPeak[kNumChannels] = {};      // the mixer
    std::vector<float> alignLine[kNumChannels];      // RD9: `late` stereo samples each, interleaved
    float alignW[kNumChannels] = {}, alignT[kNumChannels] = {};
    int alignAt = 0, drain[kNumChannels] = {};      // drain: samples the line of a channel with nothing in it still holds
    float detune = 0, detuneT = 0, damp = 0.5f, dampT = 0.5f;
    float excite = 0, exciteT = 0, rootHz = 110;
    float ringPhase = 0, refLfo = 0, rFast = 0, rSlow = 0;
    std::array<float, kNumInputs> mod {};   // smoothed value at each input (index 0, the audio input, unused)
    StaticSource tunerStatic;
    Dissolve dissolve, after;
    Dissolve::Params dissolveP, dissolveNow;
    bool dissolveHeard = false, dissolveRunning = false, afterHeard = false, afterRunning = false;
    float hitSince = 1.0f, hitScan = 0.0f, hitPeak = 0.0f, wander[2] = { 0.0f, 1.7f };
    bool hitArmed = true;
    RingsPath rings;
    RingsPath::Params ringsP;
    RoomSection roomSection;      // ROOM (docs/p1/ROOM.md)
    static constexpr double kSpaceFadeSeconds = 0.02;
    float spaceW = 0, spaceT = 0, spaceStep = 0;
    bool spaceRunning = false, spaceInVoice = false;      // likewise for ROOM
    std::array<float, kNumSpaceParams> roomSp {};
    bool cableHears[kNumNodes] = {};                       // the modules a cable hears (hearing())
    float loopW = 1.0f, loopT = 1.0f;                      // LOOP's IN VOICE
    RoutingPlan live = RoutingPlan::fromGraph (Graph::defaultPatch());      // the plan in use (RD10: the last valid one adopted)
    RoutingPlan next = live;                                                 // the newest valid plan, adopted once what it changes is silent
#ifdef WILDBAND_ENGINE_PROBE
    mutable float heardL[kNumInputs] {}, heardR[kNumInputs] {};
#endif
    float gate[kNumInputs], gateT[kNumInputs], placeG[kNumPlaces], placeGT[kNumPlaces], gateStep = 0;
    bool gating = false;
    int lastSpaceClear = 0;
    korupt::Channel korupt;       // KORUPT (docs/p1/KORUPT.md)
    float koruptE = 0, koruptET = 0;      // its switch: 1 on, 0 bypassed (A42, S1), fading 20 ms (KR-03)
    float koruptV = 1.0f, koruptVT = 1.0f;      // its IN VOICE (A42, S1), likewise
    float koruptStep = 0, koruptGain = 1.0f, koruptNow[kNumKoruptParams] = {}, koruptTo[kNumKoruptParams] = {};
    bool koruptRuns = false;      // its DSP: where it is needed, on or fading off
    bool koruptInVoice = false;   // its place on, or fading (A9)
    bool koruptNeeded = false;    // in the voice, or heard by a cable: it reads its input
    float koruptY = 0;            // KORUPT's MIXED this sample, VINTAGE's trim applied (as the voice hears it)
    float koruptIL = 0, koruptIR = 0;      // what its input brought this sample
    loop::Loop loop;              // LOOP (docs/p1/LOOP.md)
    float loopNow[kNumLoopParams] = {}, loopTo[kNumLoopParams] = {};
    int lastLoopAction[kNumLoopActions] = {};
    bool loopRuns = false, loopHasStatic = false, loopSnap = false;
    LoopEdits loopEdits;          // the editor's, from the UI thread
    LoopView loopViewOut;         // the snapshot being written
    size_t loopFolded = 0;        // frames in the overview
    bool ringsRunning = true;
    std::vector<Waiting> waiting;
    int late = 0, waitAt = 0, restIn = 0, afterIn = 0;
    float voiceW[5] = {}, voiceT[5] = {}, stagingW = 1.0f, stagingT = 1.0f;
    float staticGain = 0, staticT = 0, gapSeconds = 0;
    int lastRequest = 0;
    bool staticMuted = false;
    bool micFed = false, micHeld = false;      // A18: a stream handed in this block; PANIC's hold
    float micW = 0.0f, micT = 0.0f, micL_ = 0.0f, micR_ = 0.0f;
    float srcW[kFirstCvOut] = {}, srcT[kFirstCvOut] = {}, strikePlugged = 0, strikeSeen = 0, strikeRelease = 0, aMod = 0;
    float strikeEase = 0, strikeReleaseFast = 0, strikeReleaseOrganic = 0, aEaseUp = 0, aEaseDown = 0;
    float aParam = 0, aMode = 0, aFast = 0, aFastRel = 0, aSlow = 0;
};

} // namespace wildband

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// WILDBAND's patch graph. P0 modelled it on TALORA's routing layer (shortwavlabs/modulo, src/engine/Routing.h at
// 91cc748): typed ports with stable "module.port" ids, a fixed-capacity value-type Graph that validates every cable off
// the audio thread, outputs that fan out without limit, and an audio thread that only ever sees a plain-data
// RoutingPlan. PlanMailbox follows TALORA's plan hand-off; no TALORA file is included. TALORA is a private repository by
// the same author, who authorized reuse of its architectural concepts here (2026-11-27) and releases this file under
// AGPL-3.0-only. That authorization does not extend to TALORA's codebase.
// Since P2's routing (docs/p2/ROUTING.md, section 4 and A1) the rules are WILDBAND's own, no longer TALORA's rule for
// rule: up to four cables into an audio input, a cycle rule with LOOP's input as the one feedback point, and a module's
// processors as the nodes cycles are counted over. What differs and why: docs/p0/TALORA-REUSE.md. tests/TaloraParity.cpp
// compares this Graph with the real one where the rules still agree, when TALORA is on disk.
#pragma once

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace wildband
{

/** Audio, control (CV) and trigger ports (RT-27, A48). An output connects only to an input of its own type. A trigger, like
    a control, is read at the control rate; unlike one, it has no depth, its input takes one cable (D12), and it closes no loop. The
    first trigger ports (A67): HITS's trigger outputs, RADIO's and MIC's, and the sample-and-hold's (registryLaidOut). */
enum class PortType : uint8_t { Audio, CV, Trigger, Gate };      // Gate (A74): an input that acts for as long as a control cable's level is high
/** The cables an input takes: a gate's are control cables, depth and all (GD-1) */
constexpr PortType cableOf (PortType t) noexcept { return t == PortType::Gate ? PortType::CV : t; }

/** What a trigger input hears: a rise of its signal through 0.35 after it has been below 0.2, at least 80 ms after the
    previous one. STRIKE's hits have always been detected so, and STRIKE uses this. Called once a control interval, `step`
    seconds apart. A rise that is not `allowed` passes unheard and leaves it armed (STRIKE's COUPLE at 0) */
struct TriggerDetector
{
    bool armed = true;
    float since = 1.0f;      // seconds since the last trigger: none yet
    void reset() noexcept { armed = true; since = 1.0f; }
    bool process (float signal, float step, bool allowed = true) noexcept
    {
        since += step;
        if (signal < 0.2f) armed = true;
        if (! armed || signal < 0.35f || since < 0.08f || ! allowed) return false;
        armed = false;
        since = 0.0f;
        return true;
    }
};
/** What a trigger input does with what arrives (C5.3, C5.4, D11; A67): it acts once per rising edge through 0.5 (a level
    held high, or a fall, does nothing), and drops, never queues, an edge sooner than `interval` seconds after the last one
    it acted on. Called once a control interval, `step` seconds apart */
struct TriggerInput
{
    float interval;
    bool high = false;
    float since = 1.0f;      // seconds since the last one acted on: none yet
    void reset() noexcept { high = false; since = 1.0f; }
    bool process (float signal, float step) noexcept
    {
        since += step;
        const bool rise = signal >= 0.5f && ! high;
        high = signal >= 0.5f;
        if (! rise || since < interval) return false;
        since = 0.0f;
        return true;
    }
};
enum class PortDirection : uint8_t { Input, Output };

struct PortSpec
{
    static constexpr int kUnlimited = -1;
    const char* id;       // stable: what a saved patch stores. Never rename one.
    const char* label;
    int module;           // the panel's module
    PortDirection direction;
    PortType type;
    int maxConnections;   // audio and control inputs 4, summed (RD7; D2, A66), trigger inputs 1, outputs kUnlimited
    int node;             // the processor it belongs to, which cycles are counted over (ROOM has three)
    bool bipolar = false; // a CV output's range: -1 .. +1, or 0 .. 1 (D1, A66). Every output so far is unipolar
};

// kModRoom is the microphone (`room.*`, shown as MIC); kModSpace is ROOM, the filter, delay and reverb (`space.*`, docs/p1/ROOM.md).
// kModResonator is the voice (docs/p2/ROUTING.md, section 2), shown as VOICE; kModRings, the resonator alone, as RESONATOR
// (section 12, S2: names only, every ID kept); kModMaster, the master's input (section 13, S7). Appended, so the P1 modules keep their numbers
// Stage 2 (section 16, A51): DISSOLVE B, REFERENCE and VOICE WET, appended; kModResonator keeps VOICE BLEND's DRY and OUT and the panel's six control inputs
enum Module : int { kModRadio, kModLocal, kModRoom, kModResonator, kModSpace, kModLoop, kModKorupt, kModDissolve, kModRings, kModMixer, kModMaster,
                    kModDissolveB, kModReference, kModVoiceWet, kModSh,      // the sample-and-hold, appended (A67)
                    kModDrift, kModDriftA, kModDriftB, kNumModules };         // DRIFT (A68): its outputs, and each generator's inputs
inline constexpr const char* moduleNames[kNumModules] = { "RADIO", "LOCAL", "MIC", "VOICE", "ROOM", "LOOP", "KORUPT", "DISSOLVE", "RESONATOR", "MIXER", "MASTER",
                                                          "DISSOLVE B", "REFERENCE", "VOICE WET", "S&H", "DRIFT", "DRIFT A", "DRIFT B" };

/** The processors: each module once, ROOM's three apart (RD15). A module's audio inputs reach its audio outputs, so a
    cycle is counted over these, through cables (A1). The voice is one: its input reaches its output. MASTER has no output,
    so no cable into it closes a loop (S7) */
enum Node : int { kNodeRadio, kNodeLocal, kNodeMic, kNodeVoice, kNodeLoop, kNodeKorupt, kNodeDissolve, kNodeRings, kNodeFilter, kNodeDelay, kNodeReverb, kNodeMixer, kNodeMaster,
                  kNodeDissolveB, kNodeReference, kNodeVoiceWet, kNodeSh,      // the sample-and-hold: control only, no audio step
                  kNodeDrift, kNodeDriftA, kNodeDriftB,                        // DRIFT's outputs, and A's and B's inputs, apart: so A and B may read
                                                                               // their own outputs and each other's (C3.7). Control only
                  kNodeLoopOut,      // LOOP's ENV and END> (A72, step 7), apart from LOOP: so they may reach LOOP's own inputs, as the
                                     // original's CV and EOSG reach its knobs' CV, SHIFT and PLAY. Control only
                  kNodeRadioNav, kNumNodes };      // RADIO's NEXT and PREV (A74), apart from RADIO: so its own HITS may reach them (C5.6, TG-12). Control only

enum Port : int
{
    // outputs, audio first. CV here is unipolar 0..1, already bounded and smoothed by its source, unless its spec says bipolar.
    kRadioAudioOut, kLocalAudioOut,
    kRoomAudioOut, kResAudioOut, kLoopAudioOut, kKoruptMixedOut, kKoruptSquareOut, kKoruptOscillatorOut, kKoruptSubharmonicOut,
    kDissolveAudioOut, kRingsOddOut, kRingsEvenOut, kRingsAudioOut, kFilterAudioOut, kDelayAudioOut, kReverbAudioOut, kMixerMixOut,
    kDissolveBAudioOut, kReferenceAudioOut, kVoiceWetAudioOut,      // Stage 2 (A51)
    kRadioLevelOut, kRadioActivityOut, kRoomLevelOut, kRoomActivityOut, kRoomBrightnessOut,
    kKoruptLockOut, kKoruptTrackingOut, kKoruptGlitchOut,
    kShHoldOut,      // the sample-and-hold's HOLD OUT, bipolar (C4.1, A67)
    kDriftAOut, kDriftBOut, kDriftCOut,      // DRIFT's A, B and C, bipolar (C3.4, A68)
    kLoopEnvOut,      // LOOP's ENV, an envelope of its playback (A72, step 7; OD-17)
    // trigger outputs (D9, A67): an event is one control interval at 1 (C5.1)
    kRadioHitsTrigOut, kRoomHitsTrigOut, kShTrigOut,
    kDriftATrigOut, kDriftBTrigOut,          // DRIFT's events, one at each new segment (C5.2, D10, A68)
    kLoopEndTrigOut,      // LOOP's END>, one at each end of a gene or of the splice (A72, step 7; OD-17)
    // inputs, control first
    kResAudioIn, kResPitchIn, kResShapeIn, kResDampIn, kResExciteIn, kResDriftIn, kResFeedbackIn,
    // ROOM's nine, in SpaceParam's order (Room.h): a cable adds its depth times its source to the control
    kSpaceCutoffIn, kSpaceResonanceIn, kSpaceTimeIn, kSpaceRepeatsIn, kSpaceAgeIn, kSpaceDelayIn, kSpaceSizeIn, kSpaceDecayIn, kSpaceReverbIn,
    // the modules' audio inputs, in the order P1's voice heard them
    kLoopAudioIn, kKoruptAudioIn, kDissolveAudioIn, kRingsAudioIn, kFilterAudioIn, kDelayAudioIn, kReverbAudioIn,
    kMixerIn1, kMixerIn2, kMixerIn3, kMixerIn4,
    kMasterAudioIn,      // MASTER IN (section 13, S7), appended: the master hears only its cables (A51)
    kDissolveBAudioIn, kReferenceAudioIn, kVoiceWetEngineIn, kVoiceWetReferenceIn, kVoiceBlendWetIn,      // Stage 2 (A51), appended
    kShSignalIn, kShTriggerIn,      // the sample-and-hold's SIGNAL IN (CV) and TRIGGER IN (A67), appended
    kDriftAIn, kDriftASpeedIn, kDriftARangeIn, kDriftAOffsetIn, kDriftAMixIn,      // DRIFT A's IN and its four controls (C3.2, C3.3, A68), appended
    kDriftBIn, kDriftBSpeedIn, kDriftBRangeIn, kDriftBOffsetIn, kDriftBMixIn,      // and B's
    kLoopPlayIn,      // LOOP's slice trigger, PLAY (C7.1, D15, A69), appended
    kLoopNextIn, kLoopMarkIn,      // LOOP's NEXT and MARK trigger inputs (A72; OD-9, OD-10), appended
    kKoruptLevelCvIn, kKoruptSquareCvIn, kKoruptOscillatorCvIn, kKoruptSubharmonicCvIn, kKoruptRateCvIn,      // KORUPT's five knobs, L0 (A72, OD-1), appended
    kKoruptOscProgramCvIn, kKoruptSubProgramCvIn,      // and its two programs, stepped (OD-5)
    kLoopLevelCvIn, kLoopSpeedCvIn, kLoopSizeCvIn, kLoopDensityCvIn, kLoopScanCvIn,      // LOOP's five knobs, L0 (A72, OD-1, OD-6, OD-7), appended
    kRadioTuneCvIn, kRadioStaticCvIn, kResMixCvIn, kResCoupleCvIn,      // TUNE (within its slot, OD-2), STATIC, MIX, COUPLE (OD-3) (A72, step 5)
    kDissolveWetCvIn, kDissolveBWetCvIn, kVoiceWetLevelCvIn,            // DISSOLVE A's and B's WET, VOICE WET's LEVEL (native units, OD-8)
    kMixerLevel1CvIn, kMixerLevel2CvIn, kMixerLevel3CvIn, kMixerLevel4CvIn, kMixerPan1CvIn, kMixerPan2CvIn, kMixerPan3CvIn, kMixerPan4CvIn,
    kMasterLevelCvIn,      // the master's LEVEL, attenuating only (OD-4)
    kResStrikeIn, kSpaceClearIn,      // STRIKE's trigger input (OD-11) and ROOM's CLEAR IN (D20) (A72, step 6), appended
    kDriftAReseedIn, kDriftBReseedIn,      // DRIFT A's and B's RESEED (D20, after OD-21) (A72, step 6), appended
    kLoopClearMarkersIn,      // LOOP's CLEAR MARKERS trigger input (A74; LOOP.md, section 13), appended
    kMixerMute1In, kMixerMute2In, kMixerMute3In, kMixerMute4In,      // the mixer's MUTE gates (A74; OD-13, GD-1 to GD-4), appended
    kRadioNextIn, kRadioPrevIn,      // RADIO's NEXT and PREV trigger inputs (A74; C6.1), appended
    kNumPorts
};
constexpr int kFirstInput = kResAudioIn, kNumInputs = kNumPorts - kFirstInput;
constexpr int kResInputsEnd = kResFeedbackIn + 1, kFirstSpaceIn = kSpaceCutoffIn;      // the resonator's inputs end where ROOM's begin
constexpr int kFirstCvOut = kRadioLevelOut, kFirstTrigOut = kRadioHitsTrigOut, kNumCvOuts = kFirstTrigOut - kFirstCvOut, kNumTrigOuts = kFirstInput - kFirstTrigOut;
constexpr int kCvInputsEnd = kSpaceReverbIn + 1;                                        // the control inputs: kResPitchIn up to here
constexpr int kMaxFanIn = 4;                                                            // cables summed into one audio input (RD7)
constexpr int kNumDriftInputs = kDriftBIn - kDriftAIn;                                  // a generator's IN, SPEED, RANGE, OFFSET and MIX
constexpr int kFirstAddedCvIn = kKoruptLevelCvIn, kAddedCvInputsEnd = kMasterLevelCvIn + 1;      // A72's control inputs: each the
                                                                                        // smoothed, clamped sum of its cables, as DRIFT's (C2.2 to C2.4)

inline constexpr PortSpec ports[kNumPorts] = {
    { "radio.audio_out", "AUDIO", kModRadio, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeRadio },
    { "local.audio_out", "AUDIO", kModLocal, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeLocal },
    { "room.audio_out", "AUDIO", kModRoom, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeMic },
    { "resonator.audio_out", "OUT", kModResonator, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeVoice },
    { "loop.audio_out", "OUT", kModLoop, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeLoop },
    { "korupt.mixed_out", "MIXED", kModKorupt, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeKorupt },
    { "korupt.square_out", "SQUARE", kModKorupt, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeKorupt },
    { "korupt.oscillator_out", "OSC", kModKorupt, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeKorupt },
    { "korupt.subharmonic_out", "SUB", kModKorupt, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeKorupt },
    { "dissolve.audio_out", "OUT", kModDissolve, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeDissolve },
    { "rings.odd_out", "ODD", kModRings, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeRings },
    { "rings.even_out", "EVEN", kModRings, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeRings },
    { "rings.audio_out", "OUT", kModRings, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeRings },
    { "space.filter_out", "FILTER", kModSpace, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeFilter },
    { "space.delay_out", "DELAY", kModSpace, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeDelay },
    { "space.reverb_out", "REVERB", kModSpace, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeReverb },
    { "mixer.mix_out", "MIX", kModMixer, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeMixer },
    { "dissolve_b.audio_out", "OUT", kModDissolveB, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeDissolveB },
    { "reference.audio_out", "OUT", kModReference, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeReference },
    { "voice_wet.audio_out", "OUT", kModVoiceWet, PortDirection::Output, PortType::Audio, PortSpec::kUnlimited, kNodeVoiceWet },
    { "radio.level_out", "LEVEL", kModRadio, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeRadio },
    { "radio.activity_out", "HITS", kModRadio, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeRadio },
    { "room.level_out", "LEVEL", kModRoom, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeMic },
    { "room.activity_out", "HITS", kModRoom, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeMic },
    { "room.brightness_out", "BRIGHT", kModRoom, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeMic },
    { "korupt.lock_out", "LOCK", kModKorupt, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeKorupt },
    { "korupt.tracking_out", "TRACK", kModKorupt, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeKorupt },
    { "korupt.glitch_out", "GLITCH", kModKorupt, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeKorupt },
    { "sh.hold_out", "HOLD", kModSh, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeSh, true },
    { "drift.a_out", "A", kModDrift, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeDrift, true },
    { "drift.b_out", "B", kModDrift, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeDrift, true },
    { "drift.c_out", "C", kModDrift, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeDrift, true },
    { "loop.env_out", "ENV", kModLoop, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeLoopOut },
    { "radio.hits_trig_out", "HIT>", kModRadio, PortDirection::Output, PortType::Trigger, PortSpec::kUnlimited, kNodeRadio },
    { "room.hits_trig_out", "HIT>", kModRoom, PortDirection::Output, PortType::Trigger, PortSpec::kUnlimited, kNodeMic },
    { "sh.trig_out", "TRIG", kModSh, PortDirection::Output, PortType::Trigger, PortSpec::kUnlimited, kNodeSh },
    { "drift.a_trig_out", "A>", kModDrift, PortDirection::Output, PortType::Trigger, PortSpec::kUnlimited, kNodeDrift },
    { "drift.b_trig_out", "B>", kModDrift, PortDirection::Output, PortType::Trigger, PortSpec::kUnlimited, kNodeDrift },
    { "loop.end_trig_out", "END>", kModLoop, PortDirection::Output, PortType::Trigger, PortSpec::kUnlimited, kNodeLoopOut },
    { "resonator.audio_in", "IN", kModResonator, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeVoice },
    { "resonator.pitch_cv_in", "PITCH", kModResonator, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeVoice },
    { "resonator.shape_cv_in", "SHAPE", kModResonator, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeVoice },
    { "resonator.damp_cv_in", "TONE", kModResonator, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeVoice },
    { "resonator.excite_cv_in", "STRIKE", kModResonator, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeVoice },
    { "resonator.drift_cv_in", "DRIFT", kModResonator, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeVoice },
    { "resonator.feedback_cv_in", "FEEDBACK", kModResonator, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeVoice },
    { "space.cutoff_cv_in", "CUTOFF", kModSpace, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeFilter },
    { "space.resonance_cv_in", "RES", kModSpace, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeFilter },
    { "space.time_cv_in", "TIME", kModSpace, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDelay },
    { "space.repeats_cv_in", "REPEATS", kModSpace, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDelay },
    { "space.age_cv_in", "AGE", kModSpace, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDelay },
    { "space.delay_cv_in", "DELAY", kModSpace, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDelay },
    { "space.size_cv_in", "SIZE", kModSpace, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeReverb },
    { "space.decay_cv_in", "DECAY", kModSpace, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeReverb },
    { "space.reverb_cv_in", "REVERB", kModSpace, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeReverb },
    { "loop.audio_in", "IN", kModLoop, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeLoop },
    { "korupt.audio_in", "IN", kModKorupt, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeKorupt },
    { "dissolve.audio_in", "IN", kModDissolve, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeDissolve },
    { "rings.audio_in", "IN", kModRings, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeRings },
    { "space.filter_in", "FILTER", kModSpace, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeFilter },
    { "space.delay_in", "DELAY", kModSpace, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeDelay },
    { "space.reverb_in", "REVERB", kModSpace, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeReverb },
    { "mixer.in_1", "IN 1", kModMixer, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeMixer },
    { "mixer.in_2", "IN 2", kModMixer, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeMixer },
    { "mixer.in_3", "IN 3", kModMixer, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeMixer },
    { "mixer.in_4", "IN 4", kModMixer, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeMixer },
    { "master.audio_in", "IN", kModMaster, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeMaster },
    { "dissolve_b.audio_in", "IN", kModDissolveB, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeDissolveB },
    { "reference.audio_in", "IN", kModReference, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeReference },
    { "voice_wet.engine_in", "ENGINE", kModVoiceWet, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeVoiceWet },
    { "voice_wet.reference_in", "REF", kModVoiceWet, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeVoiceWet },
    { "resonator.wet_in", "WET", kModResonator, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeVoice },
    { "sh.signal_in", "SIGNAL", kModSh, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeSh },
    { "sh.trigger_in", "TRIG", kModSh, PortDirection::Input, PortType::Trigger, 1, kNodeSh },
    { "drift_a.in", "IN", kModDriftA, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDriftA },
    { "drift_a.speed_in", "SPEED", kModDriftA, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDriftA },
    { "drift_a.range_in", "RANGE", kModDriftA, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDriftA },
    { "drift_a.offset_in", "OFFSET", kModDriftA, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDriftA },
    { "drift_a.mix_in", "MIX", kModDriftA, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDriftA },
    { "drift_b.in", "IN", kModDriftB, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDriftB },
    { "drift_b.speed_in", "SPEED", kModDriftB, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDriftB },
    { "drift_b.range_in", "RANGE", kModDriftB, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDriftB },
    { "drift_b.offset_in", "OFFSET", kModDriftB, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDriftB },
    { "drift_b.mix_in", "MIX", kModDriftB, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDriftB },
    { "loop.play_in", "PLAY", kModLoop, PortDirection::Input, PortType::Trigger, 1, kNodeLoop },
    { "loop.next_in", "NEXT", kModLoop, PortDirection::Input, PortType::Trigger, 1, kNodeLoop },
    { "loop.mark_in", "MARK", kModLoop, PortDirection::Input, PortType::Trigger, 1, kNodeLoop },
    // KORUPT's CV inputs (A72; OD-1, OD-5): the knob plus COUPLE x the cables' sum, in the knob's units; the programs stepped
    { "korupt.level_cv_in", "LEVEL", kModKorupt, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeKorupt },
    { "korupt.square_cv_in", "SQUARE", kModKorupt, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeKorupt },
    { "korupt.oscillator_cv_in", "OSC", kModKorupt, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeKorupt },
    { "korupt.subharmonic_cv_in", "SUB", kModKorupt, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeKorupt },
    { "korupt.rate_cv_in", "RATE", kModKorupt, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeKorupt },
    { "korupt.osc_program_cv_in", "OSC PRG", kModKorupt, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeKorupt },
    { "korupt.sub_program_cv_in", "SUB PRG", kModKorupt, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeKorupt },
    // LOOP's CV inputs (A72; OD-1): the knob plus COUPLE x the cables' sum; SPEED keeps its stop band (OD-7), SIZE's plain-to-grain
    // boundary has a hysteresis while a cable moves it (OD-6)
    { "loop.level_cv_in", "LEVEL", kModLoop, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeLoop },
    { "loop.speed_cv_in", "SPEED", kModLoop, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeLoop },
    { "loop.size_cv_in", "SIZE", kModLoop, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeLoop },
    { "loop.density_cv_in", "DENSITY", kModLoop, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeLoop },
    { "loop.scan_cv_in", "SCAN", kModLoop, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeLoop },
    // A72, step 5 (OD-1 to OD-4, OD-8, OD-20): the rest of the continuous controls. TUNE moves the detune within the station's
    // slot and never changes the station (OD-2); COUPLE's own input is not scaled by COUPLE (OD-3); LEVEL only attenuates (OD-4)
    { "radio.tune_cv_in", "TUNE", kModRadio, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeRadio },
    { "radio.static_cv_in", "STATIC", kModRadio, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeRadio },
    { "resonator.mix_cv_in", "MIX", kModResonator, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeVoice },
    { "resonator.couple_cv_in", "COUPLE", kModResonator, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeVoice },
    { "dissolve.wet_cv_in", "WET", kModDissolve, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDissolve },
    { "dissolve_b.wet_cv_in", "WET", kModDissolveB, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeDissolveB },
    { "voice_wet.level_cv_in", "LEVEL", kModVoiceWet, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeVoiceWet },
    { "mixer.level_1_cv_in", "LEVEL 1", kModMixer, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeMixer },
    { "mixer.level_2_cv_in", "LEVEL 2", kModMixer, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeMixer },
    { "mixer.level_3_cv_in", "LEVEL 3", kModMixer, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeMixer },
    { "mixer.level_4_cv_in", "LEVEL 4", kModMixer, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeMixer },
    { "mixer.pan_1_cv_in", "PAN 1", kModMixer, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeMixer },
    { "mixer.pan_2_cv_in", "PAN 2", kModMixer, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeMixer },
    { "mixer.pan_3_cv_in", "PAN 3", kModMixer, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeMixer },
    { "mixer.pan_4_cv_in", "PAN 4", kModMixer, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeMixer },
    { "master.level_cv_in", "LEVEL", kModMaster, PortDirection::Input, PortType::CV, kMaxFanIn, kNodeMaster },
    // A72, step 6: STRIKE as a trigger, a pluck of one strength under STRIKE's PANIC hold (OD-11, D21); ROOM's CLEAR as a
    // trigger, a press of CLEAR (D20, OD-23). One cable each, from a trigger output
    { "resonator.strike_in", "STRIKE", kModResonator, PortDirection::Input, PortType::Trigger, 1, kNodeVoice },
    { "space.clear_in", "CLEAR", kModSpace, PortDirection::Input, PortType::Trigger, 1, kNodeDelay },
    // A72, step 6: a new seed for DRIFT A or B, which restarts from it (D20; its seeds saved by both shells first, OD-21)
    { "drift_a.reseed_in", "RESEED", kModDriftA, PortDirection::Input, PortType::Trigger, 1, kNodeDriftA },
    { "drift_b.reseed_in", "RESEED", kModDriftB, PortDirection::Input, PortType::Trigger, 1, kNodeDriftB },
    // CLEAR MARKERS (A74; LOOP.md, section 13): the recording one splice again. Its label is provisional
    { "loop.clear_markers_in", "CLR MRK", kModLoop, PortDirection::Input, PortType::Trigger, 1, kNodeLoop },
    // The MUTE gates (A74; CONTROL-COVERAGE-AUDIT.md, section 11): a CV's level, high from 0.5 until below 0.4, mutes the channel beside its switch
    { "mixer.mute_1_in", "MUTE 1", kModMixer, PortDirection::Input, PortType::Gate, 1, kNodeMixer },
    { "mixer.mute_2_in", "MUTE 2", kModMixer, PortDirection::Input, PortType::Gate, 1, kNodeMixer },
    { "mixer.mute_3_in", "MUTE 3", kModMixer, PortDirection::Input, PortType::Gate, 1, kNodeMixer },
    { "mixer.mute_4_in", "MUTE 4", kModMixer, PortDirection::Input, PortType::Gate, 1, kNodeMixer },
    // RADIO's NEXT and PREV (A74; MODULATION-DESIGN-REVIEW.md, section 6): an event moves the selection by one station, as the manual
    // control does. The engine only counts; never RECEIVE (C6.6)
    { "radio.next_in", "NEXT", kModRadio, PortDirection::Input, PortType::Trigger, 1, kNodeRadioNav },
    { "radio.prev_in", "PREV", kModRadio, PortDirection::Input, PortType::Trigger, 1, kNodeRadioNav } };

/** The layout every index above relies on: outputs before inputs; audio outputs, then control outputs, then trigger
    outputs; the resonator's and ROOM's control inputs together from PITCH to REVERB, then the sample-and-hold's two inputs, DRIFT's ten,
    LOOP's PLAY, NEXT and MARK, then the control inputs A72 appends (KORUPT's seven, LOOP's five, step 5's sixteen: kFirstAddedCvIn on),
    then its trigger inputs (STRIKE's, ROOM's CLEAR and DRIFT A's and B's RESEED, step 6; LOOP's CLEAR MARKERS, A74), the mixer's four MUTE gates (A74), and RADIO's NEXT and PREV (A74).
    Every port is of its section's type; an input takes four cables, a trigger or a gate input one (D12, GD-3) */
constexpr PortType laidOutType (int i) noexcept
{
    if (i < kFirstCvOut) return PortType::Audio;
    if (i < kFirstTrigOut) return PortType::CV;
    if (i < kFirstInput) return PortType::Trigger;
    if (i >= kMixerMute1In && i <= kMixerMute4In) return PortType::Gate;
    if (i == kShTriggerIn || i == kLoopPlayIn || i == kLoopNextIn || i == kLoopMarkIn || i >= kResStrikeIn) return PortType::Trigger;
    if (i >= kDriftAIn) return PortType::CV;
    return (i >= kResPitchIn && i < kCvInputsEnd) || i == kShSignalIn ? PortType::CV : PortType::Audio;
}
constexpr bool registryLaidOut() noexcept
{
    for (int i = 0; i < kNumPorts; ++i)
    {
        const auto& p = ports[i];
        const bool out = i < kFirstInput;
        if ((p.direction == PortDirection::Output) != out || p.type != laidOutType (i)) return false;
        if (p.maxConnections != (out ? PortSpec::kUnlimited : p.type == PortType::Trigger || p.type == PortType::Gate ? 1 : kMaxFanIn)) return false;
        if (p.bipolar && (! out || p.type != PortType::CV)) return false;
    }
    return true;
}
static_assert (registryLaidOut());

inline int findPort (const char* id) noexcept
{
    for (int i = 0; i < kNumPorts; ++i) if (std::strcmp (ports[i].id, id) == 0) return i;
    return -1;
}

/** A set of inputs, steps or nodes, one bit each (RT-26, A48): 128 bits since A72 (OD-19, RT-45), so a set of inputs
    holds 128. One type for every set, so none is left at 64 bits by mistake. ponytail: `unsigned __int128` is Clang's and
    GCC's on every macOS target, not MSVC's; a two-word struct replaces it if Windows becomes a target */
using Mask = unsigned __int128;
constexpr Mask maskBit (int i) noexcept { return Mask { 1 } << i; }
constexpr bool inMask (Mask m, int i) noexcept { return ((m >> i) & 1u) != 0; }
static_assert (kNumInputs <= 128);
/** A port's index in a cable and in a plan: 16 bits since A72 (OD-19, RT-45; 8 before) */
using PortIndex = int16_t;
static_assert (kNumPorts <= 32767);

// TALORA's ConnectError names; Reserved is absent (there are no reserved ports). WILDBAND's own, appended so the shared
// values keep their numbers: NoDepth, a depth given for a cable that cannot have one; Cycle, a cable that would close a
// loop anywhere but through LOOP's input (RD8, A1).
enum class ConnectError : uint8_t { None, UnknownPort, OutputToOutput, InputToInput, Reversed, TypeMismatch, FanIn, FanOut, SelfConnection, Duplicate, Full, NotConnected, NoDepth, Cycle };
inline const char* describe (ConnectError e) noexcept
{
    static constexpr const char* text[] = { "ok", "unknown port", "two outputs", "two inputs", "drag from an output to an input",
        "audio and control signals do not mix", "that input is full", "that output is full", "same module", "already connected", "no free cables", "not connected", "audio cables have no depth",
        "that would close a loop (only LOOP's input takes one)" };
    return text[(int) e];
}

/** A cable. `depth` is the attenuverter of a control cable: -1 .. +1, where +1 is the original behaviour, 0 is no
    influence and negative values reverse it. Audio cables always carry +1 (they have no depth). */
struct Connection { PortIndex from = -1, to = -1; float depth = 1.0f; };

inline float validDepth (float depth) noexcept { return std::isfinite (depth) ? std::min (1.0f, std::max (-1.0f, depth)) : 1.0f; }

/** The patch. A fixed-size value: copying or editing one never allocates. Edited on the message thread only.
    Its validity is a property of its set of cables, not of the order they were made in (A1): any order of the same
    cables gives the same verdicts, so a saved patch loads as it was. */
class Graph
{
public:
    static constexpr int kMaxConnections = 128;      // 64 before A72 (OD-19, RT-45)

    ConnectError check (int from, int to) const noexcept
    {
        if (from < 0 || from >= kNumPorts || to < 0 || to >= kNumPorts) return ConnectError::UnknownPort;
        const auto& a = ports[from];
        const auto& b = ports[to];
        const bool aOut = a.direction == PortDirection::Output, bOut = b.direction == PortDirection::Output;
        if (aOut && bOut) return ConnectError::OutputToOutput;
        if (! aOut && ! bOut) return ConnectError::InputToInput;
        if (! aOut) return ConnectError::Reversed;
        if (a.type != cableOf (b.type)) return ConnectError::TypeMismatch;
        if (a.node == b.node) return ConnectError::SelfConnection;
        if (contains (from, to)) return ConnectError::Duplicate;
        int fanIn = 0, fanOut = 0;
        for (int i = 0; i < count; ++i) { fanIn += conns[i].to == to; fanOut += conns[i].from == from; }
        if (b.maxConnections != PortSpec::kUnlimited && fanIn >= b.maxConnections) return ConnectError::FanIn;
        if (a.maxConnections != PortSpec::kUnlimited && fanOut >= a.maxConnections) return ConnectError::FanOut;
        if (count == kMaxConnections) return ConnectError::Full;
        if (b.type == PortType::Audio && to != kLoopAudioIn && reaches (b.node, a.node)) return ConnectError::Cycle;
        return ConnectError::None;
    }
    /** Whether audio leaving processor `from` arrives at processor `to` through the cables, LOOP's input apart (its cables
        are the one place a loop may close, read a sample late: RD8). Control cables close no loop: they are read at the
        control rate. */
    bool reaches (int from, int to) const noexcept
    {
        Mask seen = maskBit (from), todo = seen;
        while (todo != 0)
        {
            const int n = std::countr_zero (todo);
            todo &= ~maskBit (n);
            if (n == to) return true;
            for (int i = 0; i < count; ++i)
            {
                const auto& c = conns[i];
                if (c.to == kLoopAudioIn || ports[c.to].type != PortType::Audio || ports[c.from].node != n) continue;
                const Mask next = maskBit (ports[c.to].node);
                if ((seen & next) == 0) { seen |= next; todo |= next; }
            }
        }
        return false;
    }
    ConnectError connect (int from, int to, float depth = 1.0f) noexcept
    {
        const auto e = check (from, to);
        if (e == ConnectError::None) conns[count++] = { (PortIndex) from, (PortIndex) to, cableOf (ports[to].type) == PortType::CV ? validDepth (depth) : 1.0f };
        return e;
    }
    /** Sets a control cable's depth (clamped to -1 .. +1). Non-finite values and audio cables are refused. */
    ConnectError setDepth (int from, int to, float depth) noexcept
    {
        for (int i = 0; i < count; ++i)
            if (conns[i].from == from && conns[i].to == to)
            {
                if (cableOf (ports[to].type) != PortType::CV || ! std::isfinite (depth)) return ConnectError::NoDepth;
                conns[i].depth = validDepth (depth);
                return ConnectError::None;
            }
        return ConnectError::NotConnected;
    }
    /** Depth of the cable `from` -> `to`; +1 if there is none */
    float depthOf (int from, int to) const noexcept
    {
        for (int i = 0; i < count; ++i) if (conns[i].from == from && conns[i].to == to) return conns[i].depth;
        return 1.0f;
    }
    /** Depth of the cable into `input`; +1 if there is none. */
    float depthInto (int input) const noexcept
    {
        for (int i = 0; i < count; ++i) if (conns[i].to == input) return conns[i].depth;
        return 1.0f;
    }
    ConnectError disconnect (int from, int to) noexcept
    {
        for (int i = 0; i < count; ++i)
            if (conns[i].from == from && conns[i].to == to) { conns[i] = conns[--count]; return ConnectError::None; }
        return ConnectError::NotConnected;
    }
    void clear() noexcept { count = 0; }
    int size() const noexcept { return count; }
    const Connection& operator[] (int i) const noexcept { return conns[i]; }
    bool contains (int from, int to) const noexcept
    {
        for (int i = 0; i < count; ++i) if (conns[i].from == from && conns[i].to == to) return true;
        return false;
    }
    /** The first cable into `input`, or -1. An audio or control input takes up to four (cablesInto; D2, A66). */
    int cableInto (int input) const noexcept
    {
        for (int i = 0; i < count; ++i) if (conns[i].to == input) return conns[i].from;
        return -1;
    }
    int cablesInto (int input) const noexcept
    {
        int n = 0;
        for (int i = 0; i < count; ++i) n += conns[i].to == input;
        return n;
    }
    /** The same cables in the same order, depths bit for bit (a shell's change test: Instrument) */
    bool operator== (const Graph& o) const noexcept
    {
        if (count != o.count) return false;
        for (int i = 0; i < count; ++i)
            if (conns[i].from != o.conns[i].from || conns[i].to != o.conns[i].to || std::bit_cast<uint32_t> (conns[i].depth) != std::bit_cast<uint32_t> (o.conns[i].depth)) return false;
        return true;
    }

private:
    Connection conns[kMaxConnections];
    int count = 0;
};

/** The plan's steps: one per processor, ROOM's three apart (Stage 2, section 16, A51: every connection a cable, so the
    voice's own stages are gone; VOICE WET and VOICE BLEND are processors). The order below breaks ties between steps that
    are ready together. The master (LEVEL, the ceiling, the guard) is not a step: it always runs, last, whatever the plan. */
enum Step : int { kStepRadio, kStepLocal, kStepMic, kStepLoop, kStepKorupt, kStepDissolve, kStepReference, kStepRings, kStepDissolveB,
                  kStepVoiceWet, kStepFilter, kStepDelay, kStepReverb, kStepVoiceBlend, kStepMixer, kNumSteps };
static_assert (kNumSteps <= 64 && kNumNodes <= 64);      // each fits a Mask (RT-26)

/** The step that writes an audio output or reads an audio input; -1 for a control port, and for MASTER IN, which the
    master reads after every step (S7) */
inline int stepOf (int port) noexcept
{
    static constexpr int8_t byNode[kNumNodes] = { kStepRadio, kStepLocal, kStepMic, kStepVoiceBlend, kStepLoop, kStepKorupt, kStepDissolve, kStepRings,
                                                  kStepFilter, kStepDelay, kStepReverb, kStepMixer, -1, kStepDissolveB, kStepReference, kStepVoiceWet, -1, -1, -1, -1, -1, -1 };      // MASTER, the S&H, DRIFT, LOOP's ENV and END>, and RADIO's NEXT and PREV: no step
    if (port < 0 || port >= kNumPorts || ports[port].type != PortType::Audio) return -1;
    return byNode[ports[port].node];
}

/** What the audio thread runs, built from a valid Graph off the audio thread: plain data of fixed size.
    - each input's cables, up to four, each with its depth (+1 for audio). An audio input sums them; a control input hears
      the sum of depth times source, clamped to -1 .. +1 (D2, D4, A66). An input with no cable hears nothing (A51);
    - which of LOOP's input's cables are read one sample late: those from a step LOOP reaches (RT-07);
    - the order the steps run in: what a step's cables come from first, then the order of Step. */
struct RoutingPlan
{
    PortIndex source[kNumInputs][kMaxFanIn];   // the outputs plugged into each input, in the graph's order; -1 after the last
    float depth[kNumInputs][kMaxFanIn];      // each cable's depth, in `source`'s order; +1 for audio, and for no cable
    bool late[kMaxFanIn];                    // LOOP's input: its cables, in `source`'s order, read a sample late
    int8_t order[kNumSteps];

    RoutingPlan() noexcept
    {
        for (int i = 0; i < kNumInputs; ++i) { for (auto& s : source[i]) s = -1; for (auto& d : depth[i]) d = 1.0f; }
        for (auto& l : late) l = false;
        for (int s = 0; s < kNumSteps; ++s) order[s] = (int8_t) s;
    }
    int sourceOf (int input) const noexcept { return source[input - kFirstInput][0]; }
    float depthOf (int input, int k = 0) const noexcept { return depth[input - kFirstInput][k]; }
    bool has (int input, int output) const noexcept
    {
        for (const auto s : source[input - kFirstInput]) if (s == output) return true;
        return false;
    }

    static RoutingPlan fromGraph (const Graph& g) noexcept
    {
        RoutingPlan p;
        int fill[kNumInputs] = {};
        for (int i = 0; i < g.size(); ++i)
        {
            const int in = g[i].to - kFirstInput;
            if (fill[in] < kMaxFanIn) { p.depth[in][fill[in]] = g[i].depth; p.source[in][fill[in]++] = g[i].from; }
        }

        Mask next[kNumSteps] = {};      // what each step feeds, LOOP's input apart
        auto reaches = [&next] (int from, int to)
        {
            Mask seen = maskBit (from), todo = seen;
            while (todo != 0)
            {
                const int s = std::countr_zero (todo);
                todo &= ~maskBit (s);
                if (s == to) return true;
                const Mask fresh = next[s] & ~seen;
                seen |= fresh; todo |= fresh;
            }
            return false;
        };
        for (int i = 0; i < kNumInputs; ++i)                // cables close no loop but through LOOP's input (Graph::check)
        {
            const int to = stepOf (kFirstInput + i);
            if (to >= 0 && kFirstInput + i != kLoopAudioIn)
                for (const auto s : p.source[i]) if (s >= 0) next[stepOf (s)] |= maskBit (to);
        }
        // LOOP's input: a source LOOP reaches is read a sample late. (An edge into LOOP from a source it does not reach
        // gives LOOP no new path, so adding it as it is decided changes no later decision.)
        const int li = kLoopAudioIn - kFirstInput;
        for (int k = 0; k < kMaxFanIn; ++k)
        {
            const int from = stepOf (p.source[li][k]);
            if (from < 0) continue;
            p.late[k] = reaches (kStepLoop, from);
            if (! p.late[k]) next[from] |= maskBit (kStepLoop);
        }
        // the order: what a step depends on runs before it; among the steps that are ready, Step's order
        int waiting[kNumSteps] = {};
        for (int s = 0; s < kNumSteps; ++s) for (int t = 0; t < kNumSteps; ++t) waiting[t] += inMask (next[s], t) ? 1 : 0;
        Mask done = 0;
        for (int k = 0; k < kNumSteps; ++k)
        {
            int s = 0;
            while (s < kNumSteps && (inMask (done, s) || waiting[s] > 0)) ++s;
            if (s == kNumSteps) for (s = 0; inMask (done, s); ++s) {}      // cannot happen (no loop is left): keep it a permutation
            p.order[k] = (int8_t) s;
            done |= maskBit (s);
            for (int t = 0; t < kNumSteps; ++t) if (inMask (next[s], t)) --waiting[t];
        }
        return p;
    }

    /** Every audio edge the plan's steps depend on, its cables: f (from, to, late). LOOP's input's late edges included */
    template <class F> void forEachEdge (F&& f) const
    {
        for (int i = 0; i < kNumInputs; ++i)
        {
            const int in = kFirstInput + i, to = stepOf (in);
            if (to < 0) continue;
            for (int k = 0; k < kMaxFanIn && source[i][k] >= 0; ++k) f (stepOf (source[i][k]), to, in == kLoopAudioIn && late[k]);
        }
    }

    /** What the audio thread checks before it adopts a plan, which comes from another thread: the order is a permutation
        of the steps, and every source is an output of its input's type, a trigger or a gate input taking one. Depths are checked
        where they are used. */
    bool valid() const noexcept
    {
        Mask seen = 0;
        for (const auto s : order)
        {
            if (s < 0 || s >= kNumSteps || inMask (seen, s)) return false;
            seen |= maskBit (s);
        }
        for (int i = 0; i < kNumInputs; ++i)
        {
            const auto type = ports[kFirstInput + i].type;
            bool ended = false;
            for (int k = 0; k < kMaxFanIn; ++k)
            {
                const int s = source[i][k];
                if (s == -1) { ended = true; continue; }
                if (ended || s < 0 || s >= kFirstInput || ports[s].type != cableOf (type) || ((type == PortType::Trigger || type == PortType::Gate) && k > 0)) return false;
            }
        }
        return true;
    }
};

/** Hands the latest plan from one writer thread (the UI) to one reader thread (audio), whole: a reader never sees one
    cable's source with another plan's depth. Wait-free on both sides, no allocation. This is the standard three-slot
    "latest value" exchange (TALORA hands its plans over the same way); with depths the plan no longer fits in the
    single atomic word P0 used. A template since LOOP's editor (docs/p1/LOOP-EDITOR.md) hands its snapshot to the UI the
    same way, the audio thread writing. */
template <class T>
class Mailbox
{
public:
    /** Writer thread only. */
    void publish (const T& value) noexcept
    {
        slots[back] = value;
        back = middle.exchange (back | kFresh, std::memory_order_acq_rel) & kIndex;
    }
    /** Reader thread only: the most recently published value. */
    const T& read() noexcept
    {
        if ((middle.load (std::memory_order_relaxed) & kFresh) != 0)
            front = middle.exchange (front, std::memory_order_acq_rel) & kIndex;
        return slots[front];
    }

private:
    static constexpr int kIndex = 3, kFresh = 4;
    T slots[3] {};
    std::atomic<int> middle { 1 };
    int back = 0, front = 2;      // owned by the writer / by the reader
};
using PlanMailbox = Mailbox<RoutingPlan>;

// ---- persistence. Two strings, on purpose:
//   cables: "from|to;from|to;..."            exactly what P0 wrote, so the P0 build still reads a patch saved here
//   depths: "from|to|depth;from|to|depth;..." read only by builds that know about depths
// (P0 takes everything after the first '|' as the input's id, so a depth inside `cables` would make it drop every
// cable and then save the empty patch.) A patch with no `depths` loads at +1. Anything invalid is dropped or
// corrected; the result is always a valid Graph.
inline std::string savePatch (const Graph& g, bool withDepths = false)
{
    std::string text;
    for (int i = 0; i < g.size(); ++i)
    {
        char depth[32] = "";
        if (withDepths) std::snprintf (depth, sizeof (depth), "|%.4f", (double) g[i].depth);
        text += std::string (i ? ";" : "") + ports[g[i].from].id + "|" + ports[g[i].to].id + depth;
    }
    return text;
}

inline Graph loadPatch (const std::string& text)
{
    Graph g;
    for (size_t at = 0; at <= text.size();)
    {
        const size_t end = std::min (text.find (';', at), text.size());
        const std::string cable = text.substr (at, end - at);
        at = end + 1;
        const size_t bar1 = cable.find ('|'), bar2 = bar1 == std::string::npos ? bar1 : cable.find ('|', bar1 + 1);
        if (bar1 == std::string::npos) continue;
        const std::string from = cable.substr (0, bar1), to = cable.substr (bar1 + 1, bar2 == std::string::npos ? bar2 : bar2 - bar1 - 1);
        float depth = 1.0f;
        if (bar2 != std::string::npos)
        {
            char* parsed = nullptr;
            const double value = std::strtod (cable.c_str() + bar2 + 1, &parsed);
            if (parsed != cable.c_str() + bar2 + 1) depth = validDepth ((float) value);     // unreadable: keep +1
        }
        if (from == "off") continue;      // an older patch's disconnected normal (A42): Migrate.h reads it, where it has a meaning
        g.connect (findPort (from.c_str()), findPort (to.c_str()), depth);                  // every rule of connect() applies
    }
    return g;
}

/** Loads `cables` (topology) and then applies `depths` to the cables that exist in it. */
inline Graph loadPatch (const std::string& cables, const std::string& depths)
{
    Graph g = loadPatch (cables);
    const Graph wanted = loadPatch (depths);
    for (int i = 0; i < wanted.size(); ++i) g.setDepth (wanted[i].from, wanted[i].to, wanted[i].depth);   // ignored unless that cable is there
    return g;
}

} // namespace wildband

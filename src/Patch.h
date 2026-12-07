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
    a control, is read at the control rate: it has no depth, its input takes one cable, and it closes no loop. No module
    has a trigger port yet: the first (the sample-and-hold's) brings its section of the registry (registryLaidOut). */
enum class PortType : uint8_t { Audio, CV, Trigger };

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
enum class PortDirection : uint8_t { Input, Output };

struct PortSpec
{
    static constexpr int kUnlimited = -1;
    const char* id;       // stable: what a saved patch stores. Never rename one.
    const char* label;
    int module;           // the panel's module
    PortDirection direction;
    PortType type;
    int maxConnections;   // audio inputs 4 (summed, RD7), control inputs 1, outputs kUnlimited
    int node;             // the processor it belongs to, which cycles are counted over (ROOM has three)
};

// kModRoom is the microphone (`room.*`, shown as MIC); kModSpace is ROOM, the filter, delay and reverb (`space.*`, docs/p1/ROOM.md).
// kModResonator is the voice (docs/p2/ROUTING.md, section 2), shown as VOICE; kModRings, the resonator alone, as RESONATOR
// (section 12, S2: names only, every ID kept); kModMaster, the master's input (section 13, S7). Appended, so the P1 modules keep their numbers
enum Module : int { kModRadio, kModLocal, kModRoom, kModResonator, kModSpace, kModLoop, kModKorupt, kModDissolve, kModRings, kModMixer, kModMaster, kNumModules };
inline constexpr const char* moduleNames[kNumModules] = { "RADIO", "LOCAL", "MIC", "VOICE", "ROOM", "LOOP", "KORUPT", "DISSOLVE", "RESONATOR", "MIXER", "MASTER" };

/** The processors: each module once, ROOM's three apart (RD15). A module's audio inputs reach its audio outputs, so a
    cycle is counted over these, through cables (A1). The voice is one: its input reaches its output. MASTER has no output,
    so no cable into it closes a loop (S7) */
enum Node : int { kNodeRadio, kNodeLocal, kNodeMic, kNodeVoice, kNodeLoop, kNodeKorupt, kNodeDissolve, kNodeRings, kNodeFilter, kNodeDelay, kNodeReverb, kNodeMixer, kNodeMaster, kNumNodes };

enum Port : int
{
    // outputs, audio first. CV here is unipolar 0..1, already bounded and smoothed by its source.
    kRadioAudioOut, kLocalAudioOut,
    kRoomAudioOut, kResAudioOut, kLoopAudioOut, kKoruptMixedOut, kKoruptSquareOut, kKoruptOscillatorOut, kKoruptSubharmonicOut,
    kDissolveAudioOut, kRingsOddOut, kRingsEvenOut, kRingsAudioOut, kFilterAudioOut, kDelayAudioOut, kReverbAudioOut, kMixerMixOut,
    kRadioLevelOut, kRadioActivityOut, kRoomLevelOut, kRoomActivityOut, kRoomBrightnessOut,
    kKoruptLockOut, kKoruptTrackingOut, kKoruptGlitchOut,
    // inputs, control first
    kResAudioIn, kResPitchIn, kResShapeIn, kResDampIn, kResExciteIn, kResDriftIn, kResFeedbackIn,
    // ROOM's nine, in SpaceParam's order (Room.h): a cable adds its depth times its source to the control
    kSpaceCutoffIn, kSpaceResonanceIn, kSpaceTimeIn, kSpaceRepeatsIn, kSpaceAgeIn, kSpaceDelayIn, kSpaceSizeIn, kSpaceDecayIn, kSpaceReverbIn,
    // the modules' audio inputs, in the voice's order: the order their normals are resolved in (A1)
    kLoopAudioIn, kKoruptAudioIn, kDissolveAudioIn, kRingsAudioIn, kFilterAudioIn, kDelayAudioIn, kReverbAudioIn,
    kMixerIn1, kMixerIn2, kMixerIn3, kMixerIn4,
    kMasterAudioIn,      // MASTER IN (section 13, S7), appended: normalled to MIX OUT
    kNumPorts
};
constexpr int kFirstInput = kResAudioIn, kNumInputs = kNumPorts - kFirstInput;
constexpr int kResInputsEnd = kResFeedbackIn + 1, kFirstSpaceIn = kSpaceCutoffIn;      // the resonator's inputs end where ROOM's begin
constexpr int kFirstCvOut = kRadioLevelOut, kNumCvOuts = kFirstInput - kFirstCvOut;
constexpr int kCvInputsEnd = kSpaceReverbIn + 1;                                        // the control inputs: kResPitchIn up to here
constexpr int kMaxFanIn = 4;                                                            // cables summed into one audio input (RD7)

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
    { "radio.level_out", "LEVEL", kModRadio, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeRadio },
    { "radio.activity_out", "HITS", kModRadio, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeRadio },
    { "room.level_out", "LEVEL", kModRoom, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeMic },
    { "room.activity_out", "HITS", kModRoom, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeMic },
    { "room.brightness_out", "BRIGHT", kModRoom, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeMic },
    { "korupt.lock_out", "LOCK", kModKorupt, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeKorupt },
    { "korupt.tracking_out", "TRACK", kModKorupt, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeKorupt },
    { "korupt.glitch_out", "GLITCH", kModKorupt, PortDirection::Output, PortType::CV, PortSpec::kUnlimited, kNodeKorupt },
    { "resonator.audio_in", "IN", kModResonator, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeVoice },
    { "resonator.pitch_cv_in", "PITCH", kModResonator, PortDirection::Input, PortType::CV, 1, kNodeVoice },
    { "resonator.shape_cv_in", "SHAPE", kModResonator, PortDirection::Input, PortType::CV, 1, kNodeVoice },
    { "resonator.damp_cv_in", "TONE", kModResonator, PortDirection::Input, PortType::CV, 1, kNodeVoice },
    { "resonator.excite_cv_in", "STRIKE", kModResonator, PortDirection::Input, PortType::CV, 1, kNodeVoice },
    { "resonator.drift_cv_in", "DRIFT", kModResonator, PortDirection::Input, PortType::CV, 1, kNodeVoice },
    { "resonator.feedback_cv_in", "FEEDBACK", kModResonator, PortDirection::Input, PortType::CV, 1, kNodeVoice },
    { "space.cutoff_cv_in", "CUTOFF", kModSpace, PortDirection::Input, PortType::CV, 1, kNodeFilter },
    { "space.resonance_cv_in", "RES", kModSpace, PortDirection::Input, PortType::CV, 1, kNodeFilter },
    { "space.time_cv_in", "TIME", kModSpace, PortDirection::Input, PortType::CV, 1, kNodeDelay },
    { "space.repeats_cv_in", "REPEATS", kModSpace, PortDirection::Input, PortType::CV, 1, kNodeDelay },
    { "space.age_cv_in", "AGE", kModSpace, PortDirection::Input, PortType::CV, 1, kNodeDelay },
    { "space.delay_cv_in", "DELAY", kModSpace, PortDirection::Input, PortType::CV, 1, kNodeDelay },
    { "space.size_cv_in", "SIZE", kModSpace, PortDirection::Input, PortType::CV, 1, kNodeReverb },
    { "space.decay_cv_in", "DECAY", kModSpace, PortDirection::Input, PortType::CV, 1, kNodeReverb },
    { "space.reverb_cv_in", "REVERB", kModSpace, PortDirection::Input, PortType::CV, 1, kNodeReverb },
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
    { "master.audio_in", "IN", kModMaster, PortDirection::Input, PortType::Audio, kMaxFanIn, kNodeMaster } };

/** The layout every index above relies on: outputs before inputs, audio outputs before control outputs, and the control
    inputs together from the resonator's PITCH to ROOM's REVERB. Every port is of its section's type: a trigger port has no
    section yet, so none is accepted (RT-27). */
constexpr bool registryLaidOut() noexcept
{
    for (int i = 0; i < kNumPorts; ++i)
    {
        const auto& p = ports[i];
        const bool out = i < kFirstInput, cv = out ? i >= kFirstCvOut : i >= kResPitchIn && i < kCvInputsEnd;
        if ((p.direction == PortDirection::Output) != out || p.type != (cv ? PortType::CV : PortType::Audio)) return false;
        if (p.maxConnections != (out ? PortSpec::kUnlimited : cv ? 1 : kMaxFanIn)) return false;
    }
    return true;
}
static_assert (registryLaidOut());

inline int findPort (const char* id) noexcept
{
    for (int i = 0; i < kNumPorts; ++i) if (std::strcmp (ports[i].id, id) == 0) return i;
    return -1;
}

/** The audio inputs that have a normal (section 3, RD6): the voice's modules', the mixer's first (A42, S3) and MASTER IN (A45, S7) */
constexpr bool normalled (int input) noexcept
{
    return input == kLoopAudioIn || input == kKoruptAudioIn || input == kDissolveAudioIn || input == kRingsAudioIn || input == kFilterAudioIn
        || input == kDelayAudioIn || input == kReverbAudioIn || input == kMixerIn1 || input == kMasterAudioIn;
}
/** A set of inputs, steps or nodes, one bit each (RT-26, A48). Every shift is 64-bit: no member past bit 31 is lost */
using Mask = uint64_t;
constexpr Mask maskBit (int i) noexcept { return Mask { 1 } << i; }
constexpr bool inMask (Mask m, int i) noexcept { return ((m >> i) & 1u) != 0; }
static_assert (kNumInputs <= 64);
static_assert (kNumPorts <= 127);      // a port is an int8_t in a cable and a plan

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
struct Connection { int8_t from = -1, to = -1; float depth = 1.0f; };

inline float validDepth (float depth) noexcept { return std::isfinite (depth) ? std::min (1.0f, std::max (-1.0f, depth)) : 1.0f; }

/** The patch. A fixed-size value: copying or editing one never allocates. Edited on the message thread only.
    Its validity is a property of its set of cables, not of the order they were made in (A1): any order of the same
    cables gives the same verdicts, so a saved patch loads as it was. */
class Graph
{
public:
    static constexpr int kMaxConnections = 64;

    ConnectError check (int from, int to) const noexcept
    {
        if (from < 0 || from >= kNumPorts || to < 0 || to >= kNumPorts) return ConnectError::UnknownPort;
        const auto& a = ports[from];
        const auto& b = ports[to];
        const bool aOut = a.direction == PortDirection::Output, bOut = b.direction == PortDirection::Output;
        if (aOut && bOut) return ConnectError::OutputToOutput;
        if (! aOut && ! bOut) return ConnectError::InputToInput;
        if (! aOut) return ConnectError::Reversed;
        if (a.type != b.type) return ConnectError::TypeMismatch;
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
        if (e == ConnectError::None) conns[count++] = { (int8_t) from, (int8_t) to, ports[to].type == PortType::CV ? validDepth (depth) : 1.0f };
        return e;
    }
    /** Sets a control cable's depth (clamped to -1 .. +1). Non-finite values and audio cables are refused. */
    ConnectError setDepth (int from, int to, float depth) noexcept
    {
        for (int i = 0; i < count; ++i)
            if (conns[i].from == from && conns[i].to == to)
            {
                if (ports[to].type != PortType::CV || ! std::isfinite (depth)) return ConnectError::NoDepth;
                conns[i].depth = validDepth (depth);
                return ConnectError::None;
            }
        return ConnectError::NotConnected;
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
    /** S3 (docs/p2/ROUTING.md, section 12, A42): an input's normal, connected (as in the default patch) or disconnected by
        its gesture. Only an audio input with a normal has one to disconnect: setNormal refuses any other. */
    bool normalConnected (int input) const noexcept
    {
        const int i = input - kFirstInput;
        return i < 0 || i >= kNumInputs || ! inMask (normalsOff, i);
    }
    bool setNormal (int input, bool connected) noexcept
    {
        if (! normalled (input)) return false;
        const Mask bit = maskBit (input - kFirstInput);
        normalsOff = connected ? normalsOff & ~bit : normalsOff | bit;
        return true;
    }
    void clear() noexcept { count = 0; }
    int size() const noexcept { return count; }
    const Connection& operator[] (int i) const noexcept { return conns[i]; }
    bool contains (int from, int to) const noexcept
    {
        for (int i = 0; i < count; ++i) if (conns[i].from == from && conns[i].to == to) return true;
        return false;
    }
    /** The first cable into `input`, or -1. A control input takes one; an audio input up to four (cablesInto). */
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

    /** The instrument as it starts: every cable is real and can be pulled out. radio.level_out feeds two inputs. */
    static Graph defaultPatch() noexcept
    {
        Graph g;
        g.connect (kRadioAudioOut, kResAudioIn);
        g.connect (kRadioActivityOut, kResExciteIn);
        g.connect (kRadioLevelOut, kResDampIn);
        g.connect (kRadioLevelOut, kResDriftIn);
        g.connect (kRoomLevelOut, kResFeedbackIn);
        g.connect (kRoomActivityOut, kResPitchIn);
        g.connect (kRoomBrightnessOut, kResShapeIn);
        return g;
    }

private:
    Connection conns[kMaxConnections];
    int count = 0;
    Mask normalsOff = 0;      // one bit per input (index from kFirstInput): its normal disconnected
};

/** The plan's steps: each processor, and the voice's own stages between them (docs/p2/ROUTING.md, section 2), in the
    voice's order. The master (LEVEL, the ceiling, the guard) is not a step: it always runs, last, whatever the plan. */
enum Step : int { kStepRadio, kStepLocal, kStepMic, kStepVoiceIn, kStepLoop, kStepVoiceLoop, kStepKorupt, kStepVoiceKorupt,
                  kStepDissolve, kStepVoiceDissolve, kStepReference, kStepRings, kStepVoiceWet, kStepFilter, kStepDelay,
                  kStepReverb, kStepVoiceOut, kStepMixer, kNumSteps };
static_assert (kNumSteps <= 64 && kNumNodes <= 64);      // each fits a Mask (RT-26)

/** The step that writes an audio output or reads an audio input; -1 for a control port, and for MASTER IN, which the
    master reads after every step (S7) */
inline int stepOf (int port) noexcept
{
    static constexpr int8_t byNode[kNumNodes] = { kStepRadio, kStepLocal, kStepMic, -1, kStepLoop, kStepKorupt, kStepDissolve, kStepRings, kStepFilter, kStepDelay, kStepReverb, kStepMixer, -1 };
    if (port < 0 || port >= kNumPorts || ports[port].type != PortType::Audio) return -1;
    return ports[port].node == kNodeVoice ? (port == kResAudioIn ? kStepVoiceIn : kStepVoiceOut) : byNode[ports[port].node];
}

/** The step whose signal an audio input hears with no cable in it, its normal (section 3), or -1 */
inline int normalOf (int input) noexcept
{
    switch (input)
    {
        case kLoopAudioIn: return kStepVoiceIn;              // the excitation, from VOICE IN
        case kKoruptAudioIn: return kStepVoiceLoop;          // the excitation after LOOP
        case kDissolveAudioIn: return kStepVoiceKorupt;      // after KORUPT
        case kRingsAudioIn: return kStepVoiceDissolve;       // after DISSOLVE before the resonator
        case kFilterAudioIn: return kStepVoiceWet;           // the voice's wet, as ROOM hears it
        case kDelayAudioIn: return kStepFilter;
        case kReverbAudioIn: return kStepDelay;
        case kMixerIn1: return kStepVoiceOut;                // the voice (RD6)
        case kMasterAudioIn: return kStepMixer;              // MIX OUT (S7)
        default: return -1;
    }
}

/** A module's place in the voice: where the voice hears it, while its switch is on (RD2). Rings is always the voice's
    resonator. DISSOLVE's place is before the resonator or instead of it (its after-place is inside the voice, RD3). */
enum Place : int { kPlaceLoop, kPlaceKorupt, kPlaceDissolve, kPlaceRings, kPlaceRoom, kNumPlaces };
struct PlaceEdge { int8_t place, from, to; };
inline constexpr PlaceEdge placeEdges[] = {
    { kPlaceLoop, kStepLoop, kStepVoiceLoop }, { kPlaceKorupt, kStepKorupt, kStepVoiceKorupt },
    { kPlaceDissolve, kStepDissolve, kStepVoiceDissolve }, { kPlaceDissolve, kStepDissolve, kStepVoiceWet },
    { kPlaceRings, kStepRings, kStepVoiceWet }, { kPlaceRoom, kStepReverb, kStepVoiceOut } };
/** The voice's own path between its stages: always there */
inline constexpr int8_t voiceEdges[][2] = {
    { kStepVoiceIn, kStepVoiceLoop }, { kStepVoiceLoop, kStepVoiceKorupt }, { kStepVoiceKorupt, kStepVoiceDissolve }, { kStepVoiceKorupt, kStepReference },
    { kStepVoiceKorupt, kStepVoiceWet }, { kStepReference, kStepVoiceWet }, { kStepVoiceWet, kStepVoiceOut }, { kStepVoiceKorupt, kStepVoiceOut } };

/** What the audio thread runs, built from a valid Graph off the audio thread: plain data of fixed size.
    - each input's cables (up to four into an audio input, summed; one into a control input, with its depth);
    - the normals and places suspended because they would close a loop (A1: the voice's path, then the cables, then each
      normal, then each place, in the voice's order). The plan depends on the graph alone, not on the switches: a place
      is suspended whether its switch is on or not, so turning a switch on never closes a loop (A6);
    - which of LOOP's input's sources are read one sample late: those LOOP reaches (RT-07);
    - the order the steps run in: dependencies first, then the voice's order. */
struct RoutingPlan
{
    int8_t source[kNumInputs][kMaxFanIn];   // the outputs plugged into each input, in the graph's order; -1 after the last
    float depth[kNumInputs];                 // a control cable's depth; +1 for audio, and for no cable
    bool normalOff[kNumInputs];              // the input's normal is suspended
    bool placeOff[kNumPlaces];               // the module's place in the voice is suspended (the voice goes round it)
    bool late[kMaxFanIn + 1];                // LOOP's input: its cables (in `source`'s order), and last its normal, read a sample late
    int8_t order[kNumSteps];

    RoutingPlan() noexcept
    {
        for (int i = 0; i < kNumInputs; ++i) { for (auto& s : source[i]) s = -1; depth[i] = 1.0f; normalOff[i] = false; }
        for (auto& o : placeOff) o = false;
        for (auto& l : late) l = false;
        for (int s = 0; s < kNumSteps; ++s) order[s] = (int8_t) s;
    }
    int sourceOf (int input) const noexcept { return source[input - kFirstInput][0]; }
    float depthOf (int input) const noexcept { return depth[input - kFirstInput]; }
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
            if (fill[in] < kMaxFanIn) p.source[in][fill[in]++] = g[i].from;
        }
        for (int i = 0; i < kNumInputs; ++i) p.depth[i] = g.depthInto (kFirstInput + i);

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
        for (const auto& e : voiceEdges) next[e[0]] |= maskBit (e[1]);
        for (int i = 0; i < kNumInputs; ++i)                // cables close no loop but through LOOP's input (Graph::check)
        {
            const int to = stepOf (kFirstInput + i);
            if (to >= 0 && kFirstInput + i != kLoopAudioIn)
                for (const auto s : p.source[i]) if (s >= 0) next[stepOf (s)] |= maskBit (to);
        }
        for (int i = 0; i < kNumInputs; ++i)
        {
            const int in = kFirstInput + i, from = normalOf (in), to = stepOf (in);
            if (from >= 0 && ! g.normalConnected (in)) { p.normalOff[i] = true; continue; }     // disconnected by its gesture (A42, S3)
            if (from < 0 || to < 0 || p.source[i][0] >= 0 || in == kLoopAudioIn) continue;      // MASTER IN's is no step's: it closes nothing
            if (reaches (to, from)) p.normalOff[i] = true;
            else next[from] |= maskBit (to);
        }
        for (int place = 0; place < kNumPlaces; ++place)
        {
            bool closes = false;
            for (const auto& e : placeEdges) closes = closes || (e.place == place && reaches (e.to, e.from));
            p.placeOff[place] = closes;
            if (! closes) for (const auto& e : placeEdges) if (e.place == place) next[e.from] |= maskBit (e.to);
        }
        // LOOP's input: a source LOOP reaches is read a sample late. (An edge into LOOP from a source it does not reach
        // gives LOOP no new path, so adding it as it is decided changes no later decision.)
        const int li = kLoopAudioIn - kFirstInput;
        for (int k = 0; k <= kMaxFanIn; ++k)
        {
            const int from = k < kMaxFanIn ? stepOf (p.source[li][k]) : p.source[li][0] < 0 && ! p.normalOff[li] ? kStepVoiceIn : -1;
            if (from < 0) continue;
            p.late[k] = reaches (kStepLoop, from);
            if (! p.late[k]) next[from] |= maskBit (kStepLoop);
        }
        // the order: what a step depends on runs before it; among the steps that are ready, the voice's order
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

    /** Every audio edge the plan's steps depend on, as it is now: f (from, to, late, place), `place` -1 but for a place's.
        LOOP's input's late edges included; suspended normals and places not. */
    template <class F> void forEachEdge (F&& f) const
    {
        for (const auto& e : voiceEdges) f ((int) e[0], (int) e[1], false, -1);
        for (int i = 0; i < kNumInputs; ++i)
        {
            const int in = kFirstInput + i, to = stepOf (in);
            if (to < 0) continue;
            int k = 0;
            for (; k < kMaxFanIn && source[i][k] >= 0; ++k) f (stepOf (source[i][k]), to, in == kLoopAudioIn && late[k], -1);
            if (k == 0 && normalOf (in) >= 0 && ! normalOff[i]) f (normalOf (in), to, in == kLoopAudioIn && late[kMaxFanIn], -1);
        }
        for (const auto& e : placeEdges) if (! placeOff[e.place]) f ((int) e.from, (int) e.to, false, (int) e.place);
    }

    /** What the audio thread checks before it adopts a plan, which comes from another thread: the order is a permutation
        of the steps, and every source is an output of its input's type, a control input taking one. Depths are checked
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
                if (ended || s < 0 || s >= kFirstInput || ports[s].type != type || (type != PortType::Audio && k > 0)) return false;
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
    for (int in = kFirstInput; in < kNumPorts; ++in)      // a disconnected normal (A42, S3): `off|` names no port, so older builds drop it
        if (! g.normalConnected (in)) text += std::string (text.empty() ? "" : ";") + "off|" + ports[in].id;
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
        if (from == "off") { g.setNormal (findPort (to.c_str()), false); continue; }      // ignored unless that input has a normal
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

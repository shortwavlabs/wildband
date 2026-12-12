// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// WILDBAND's instrument core: everything the audio and MIDI threads touch - engine, radio receiver, controller maps,
// timing counters. No audio device and no window: the standalone app (Main.cpp) and the plugin (Plugin.cpp) are two
// shells around this one class. docs/p1/PLUGIN-ARCHITECTURE.md
#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include "Engine.h"
#include "Radio.h"

namespace wildband
{
/** A saved controller or note number, read strictly (docs/p1/MIDI-TARGETS.md, MT-7..MT-9): decimal digits as this build
    writes them (no sign, no leading zero), at most `highest`; -1 for anything else, never a guessed 0. A controller is
    never 120: CC 120 is PANIC (MT-8). */
inline int savedMidiNumber (const juce::String& text, int highest, bool controller = false)
{
    if (text.isEmpty() || text.length() > 3 || ! text.containsOnly ("0123456789")) return -1;
    const int n = text.getIntValue();
    return juce::String (n) == text && n <= highest && ! (controller && n == 120) ? n : -1;
}

struct Station { juce::String name, url; };
// Starting points only: public stream addresses of independent broadcasters. Nothing of theirs is bundled, and a
// public stream is not a licence to rebroadcast (docs/p0/RADIO-COMPATIBILITY.md).
const Station kDefaultStations[] = {
    { "SomaFM Groove Salad", "https://ice2.somafm.com/groovesalad-128-mp3" },
    { "KEXP Seattle", "https://kexp.streamguys1.com/kexp160.aac" },
    { "WFMU Freeform", "http://stream0.wfmu.org/freeform-128k" },
    { "BBC World Service", "http://stream.live.vc.bbcmedia.co.uk/bbc_world_service" },
    { "Radio Paradise", "https://stream.radioparadise.com/aac-128" },
    { "SomaFM SF 10-33", "https://ice2.somafm.com/sf1033-128-mp3" } };
constexpr int kNumStations = (int) std::size (kDefaultStations);

// ---------------------------------------------------------------------------------------------------------------------
/** Everything the audio and MIDI threads touch. The UI talks to it through atomics only. */
class Instrument final : public juce::AudioIODeviceCallback, public juce::MidiInputCallback
{
public:
    Instrument()
    {
        for (int i = 0; i < kNumParams; ++i) params[(size_t) i] = paramDefaults[i];
        params[kTune] = dialCentre (0, kNumStations);
        for (int i = 0; i < kNumSpaceParams; ++i) space[(size_t) i] = spaceParamDefaults[i];
        for (int i = 0; i < kNumKoruptParams; ++i) korupt[(size_t) i] = koruptParamDefaults[i];
        for (auto& k : koruptChoices) k = 0;
        for (int i = 0; i < kNumLoopParams; ++i) loopKnobs[(size_t) i] = loopParamDefaults[i];
        for (auto& a : loopActions) a = 0;
        for (int i = 0; i < kNumMixerParams; ++i) mixer[(size_t) i] = mixerParamDefaults[i];
        for (int i = 0; i < kNumDriftParams; ++i) driftKnobs[(size_t) i] = driftParamDefaults[i];
        for (auto& c : ccMap) c = -1;      // no controller is mapped until MIDI LEARN maps one: no guessed defaults
        for (auto& n : noteMap) n = -1;
        cables.publish ({ Legacy { legacyDefault() } });
    }

    // ---- shared state
    std::array<std::atomic<float>, kNumParams> params;
    std::atomic<int> mode { 0 };
    // The shell's patch (Migrate.h, HeldPatch), written by the message thread and read by the callback: an explicit patch
    // (Clear, New), or until the patch field (Stage 2, step 2c) an older one, the patch bay's cables and its old normals'
    // gestures with DISSOLVE's place, ROOM's switch and the two IN VOICE switches below. The engine plays the explicit
    // patch either means, derived in the callback on a change
    Mailbox<HeldPatch> cables;
    std::atomic<int> dropped { 0 };                         // cables that derivation could not keep (Migrate.h): reported, never silent
    std::atomic<int> model { 0 };                           // the resonator's model, Controls::model
    std::atomic<int> dissolve { Controls::kPlayedDissolve }, decay { 0 }, drift { 0 };      // selectable in every shell: see Controls
    std::atomic<bool> roomEnabled { false }, panic { false }, clear { false }, stallOnce { false };   // roomEnabled: the microphone (MIC). stallOnce: --measure positive control only
    // ROOM, the filter, delay and reverb (docs/p1/ROOM.md): on/off is saved configuration (off in a new or migrated
    // instrument), the nine are knobs; CLEAR counts presses (ROOM only, never saved)
    std::array<std::atomic<float>, kNumSpaceParams> space;
    std::atomic<int> spaceOn { 0 }, spaceClear { 0 };
    // KORUPT (docs/p1/KORUPT.md): on/off and its five choices are saved configuration (off in a new or migrated instrument),
    // the five are knobs. The original version is the audition's comparison: never saved, off at start-up and after a
    // restore, and PANIC turns it off (KR-08)
    std::array<std::atomic<float>, kNumKoruptParams> korupt;
    std::array<std::atomic<int>, kNumKoruptChoices> koruptChoices;
    std::atomic<int> koruptOn { 0 };
    std::atomic<bool> koruptOriginal { false };
    // LOOP (docs/p1/LOOP.md): the five are knobs; its six actions count presses (they only ever count up: the engine
    // takes a change as a press). Nothing of LOOP is saved but the five: a restore sets loopEmpty, and the callback empties it
    std::array<std::atomic<float>, kNumLoopParams> loopKnobs;
    std::array<std::atomic<int>, kNumLoopActions> loopActions;
    std::atomic<bool> loopEmpty { false };
    std::atomic<int> loopOverdub { 0 };      // LOOP's OVERDUB switch (LD12): a saved setting, not a host parameter, not an action
    // LOOP's IN VOICE (docs/p2/ROUTING.md, section 3): saved configuration, on in a new or migrated instrument (Controls::loopVoice)
    std::atomic<int> loopVoice { 1 };
    // KORUPT's IN VOICE (docs/p2/ROUTING.md, section 12, S1): saved configuration, on in a new or migrated instrument (Controls::koruptVoice)
    std::atomic<int> koruptVoice { 1 };
    // The mixer (section 5): each channel's LEVEL and PAN, knobs, and MUTE (0 or 1), saved; PANIC leaves them (IR5)
    std::array<std::atomic<float>, kNumMixerParams> mixer;
    // DRIFT A and B (C3.2, C3.8): their eight knobs, in their own ranges (MIX -1 .. +1); each generator's seed, saved. A restore
    // sets driftRestart, and the callback restarts both from their seeds (D6). Nothing else restarts them: not PANIC, not NEW
    std::array<std::atomic<float>, kNumDriftParams> driftKnobs;
    std::array<std::atomic<float>, 2> driftSeed { drift::kSeedA, drift::kSeedB };
    std::atomic<bool> driftRestart { false };
    /** After a callback (A72, D20): a seed RESEED changed becomes the saved seed, so both shells save it (no save is asked
        for: the standalone saves on quit and with any other change, a host whenever it takes the state). A restore wins: none
        is written while its restart waits, nor over a seed it has already written (the exchange compares with the seed the
        engine had before the callback). Left: a restore writing exactly the seed RESEED left, between this check and the
        exchange, is replaced by RESEED's next. Audio thread */
    static void keepReseeds (std::array<std::atomic<float>, 2>& saved, const std::array<float, 2>& before, const std::array<float, 2>& now, const std::atomic<bool>& restartWaiting) noexcept
    {
        for (size_t g = 0; g < 2; ++g)
            if (std::bit_cast<uint32_t> (now[g]) != std::bit_cast<uint32_t> (before[g]) && ! restartWaiting.load())
            {
                float expected = before[g];
                saved[g].compare_exchange_strong (expected, now[g]);
            }
    }
    // Station navigation can be mapped too. Targets from kNumParams up to kSpaceTarget are actions, not knobs: PREVIOUS,
    // NEXT, then one per station slot. A controller fires an action when it rises through half way; a mapped note fires
    // it on note-on (and then no longer sets PITCH). The UI thread performs the action (navSteps / presetRequest).
    // From kSpaceTarget, ROOM's nine knobs, then KORUPT's five, then LOOP's five: a controller moves them as it moves the ten.
    // Then LOOP's six actions (CAPTURE, PLAY, MARK, NEXT, CLEAR LOOP, CLEAR MARKERS), which the audio thread carries out (loopActions).
    // Then the mixer's twelve (MixerParam): a controller moves LEVEL and PAN as a knob, and MUTE is on from 64.
    // Then DRIFT's eight (DriftParam; A69): a controller sweeps each over its range (MIX -1 .. +1, the others 0 .. 1).
    // Then A72's six (step 6; OD-12, OD-15, OD-20, OD-23): MODEL, which a controller picks in thirds; ROOM's CLEAR, an action
    // as the panel's press; LOOP's OVERDUB, on from 64; then the patch's three settings, DISSOLVE A's and B's WET (0 .. 1) and
    // VOICE WET's LEVEL (0 .. 4), which the shell writes into the patch on the message thread (patchMoves)
    enum Action : int { kActionPrev = kNumParams, kActionNext, kActionPreset, kSpaceTarget = kActionPreset + kNumStations, kKoruptTarget = kSpaceTarget + kNumSpaceParams,
                        kLoopTarget = kKoruptTarget + kNumKoruptParams, kLoopActionTarget = kLoopTarget + kNumLoopParams, kMixerTarget = kLoopActionTarget + kNumLoopActions,
                        kDriftTarget = kMixerTarget + kNumMixerParams, kModelTarget = kDriftTarget + kNumDriftParams, kSpaceClearTarget, kOverdubTarget, kPatchTarget,
                        kNumTargets = kPatchTarget + 3 };
    static_assert (kNumTargets <= 127, "a target is kept in an int8_t (ccMap, noteMap)");
    /** A72's six by name, saved so (MT-1): MODEL by its parameter ID, the others by their control's ID. Never renamed */
    static constexpr const char* kAddedTargetIds[kNumTargets - kModelTarget] = { "model", "space.clear", "loop.overdub", "dissolve.wet", "dissolve_b.wet", "voice_wet.level" };
    static constexpr bool isAction (int target) noexcept { return (target >= kActionPrev && target < kSpaceTarget) || (target >= kLoopActionTarget && target < kMixerTarget) || target == kSpaceClearTarget; }
    /** A controller's last value for DISSOLVE A's WET, B's and VOICE WET's LEVEL, in their units, until the shell writes it into
        the patch (-1: none). MIDI thread -> message thread */
    std::array<std::atomic<float>, 3> patchMoves { -1.0f, -1.0f, -1.0f };
    std::array<std::atomic<int8_t>, 128> noteMap;           // note number -> Action, -1 = unmapped
    std::atomic<int> navSteps { 0 }, presetRequest { -1 };
    /** What RADIO's NEXT and PREV inputs have asked for since the last call, in stations (A74; C6.2). Message thread */
    int takeRadioSteps() noexcept { return engine.radioSteps[1].exchange (0) - engine.radioSteps[0].exchange (0); }
    std::array<std::atomic<int8_t>, 128> ccMap;             // controller number -> Param or Action, -1 = unmapped
    std::atomic<int> learnTarget { -1 }, midiEvents { 0 };
    std::atomic<bool> mapDirty { false };
    std::atomic<float> roomLevel { 0 }, roomActivity { 0 }, roomBrightness { 0 };
    std::atomic<double> sampleRate { 0 };
    std::atomic<int> blockSize { 0 };

    Radio radio;
    Engine engine;

    // ---- PANIC for the whole instrument (docs/p1/PANIC-INSTRUMENT.md). Each source it stops stays held until its own
    // gesture: LOCAL's button (IR4), ROOM's button, RECEIVE (in every format since 2026-12-04: docs/p1/STANDALONE-RECEIVE.md).
    enum LocalState : int { kLocalPlaying, kLocalHeld, kLocalRestart };
    std::atomic<int> localState { kLocalPlaying };
    std::atomic<bool> roomHeld { false }, panicPending { false };      // panicPending: the standalone's (its window turns MIC off)
    std::atomic<bool> strikePanic { false };     // PR-4: PANIC's request (requestPanic only), taken by the callback
    std::atomic<bool> strikeHeld { false };      // PR-4: the callback's: set by PANIC, cleared by a source's restart
    std::atomic<int> receiveGrants { 0 };        // ReceiverControl::grants: the shells publish it on every change, before PANIC
    bool localWasOn = true, roomWasOn = true;    // the audio thread's, for those restarts
    int playsSeen = 0, grantsSeen = 0;
    /** Any thread, the audio and MIDI threads included: atomics only. KORUPT's original version off and the holds first,
        the engine's flag last, so that no block can excite an engine just reset (the callback takes the flag before it
        reads the holds and KORUPT's version: KR-05). */
    void requestPanic() noexcept { koruptOriginal = false; localState = kLocalHeld; roomHeld = true; strikePanic = true; panic = true; }
    /** PR-4 (A67's review, 5): STRIKE held again, and nothing else. A shell's timer calls it when it applies a PANIC that revokes
        RECEIVE: a grant published after that PANIC's request and revoked by it may have released the hold meanwhile */
    void holdStrike() noexcept { strikePanic = true; }
    /** LOCAL's gesture: while PANIC holds LOCAL, it restarts from its initial state on the next block. */
    bool restartLocal() noexcept { int held = kLocalHeld; return localState.compare_exchange_strong (held, kLocalRestart); }
    bool localHeld() const noexcept { return localState.load() != kLocalPlaying; }
    // ---- callback timing (the instrument itself; host-time gaps are the dropout evidence, as AFTERIMAGE found
    // JUCE's xrun counter does not move on this macOS)
    struct Perf
    {
        static constexpr int kBins = 400;                   // 5 us each: 0 .. 2 ms, last bin = everything above
        std::array<std::atomic<uint32_t>, kBins> histogram;
        std::atomic<uint64_t> callbacks { 0 }, lateCallbacks { 0 };
        std::atomic<double> maxUs { 0 }, sumUs { 0 }, maxGapMs { 0 };
        void reset() { for (auto& b : histogram) b = 0; callbacks = 0; lateCallbacks = 0; maxUs = 0; sumUs = 0; maxGapMs = 0; }
        double percentileUs (double p) const
        {
            uint64_t total = 0, run = 0;
            for (auto& b : histogram) total += b.load();
            for (int i = 0; i < kBins; ++i) { run += histogram[(size_t) i].load(); if ((double) run >= p * (double) total) return (i + 1) * 5.0; }
            return kBins * 5.0;
        }
    } perf;

    // ---- audio device
    void audioDeviceAboutToStart (juce::AudioIODevice* device) override
    {
        const double fs = device->getCurrentSampleRate();
        engine.prepare (fs);
        local.prepare (fs);
        injected.prepare (fs);
        radio.setOutputRate (fs);
        sampleRate = fs;
        blockSize = device->getCurrentBufferSizeSamples();
        lastHostNs = 0;
        perf.reset();
    }
    void audioDeviceStopped() override { sampleRate = 0; }

    /** Message thread: the latest values from the WILDBAND Room helper. They go stale, and so neutral, by themselves. */
    void publishRoom (EnvFrame frame) { env.publish (kEnvMicrophone, frame, (int64_t) juce::Time::getMillisecondCounter()); }
    void withdrawRoom() { env.withdraw (kEnvMicrophone); }

    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const* out, int numOut, int n, const juce::AudioIODeviceCallbackContext& context) override
    {
        const auto t0 = juce::Time::getHighResolutionTicks();
        juce::ScopedNoDenormals noDenormals;
        if (clear.exchange (false)) engine.reset();      // a host's reset: every sound this instance holds, nothing else
        if (panic.exchange (false)) engine.panic();      // also silences tuner static for the rest of the current retune
        if (loopEmpty.exchange (false)) { engine.clearLoop(); engine.clearHold(); }      // a restore: LOOP empties (LI-06), before the counts below are read (LP-04); the S&H's value is 0 (C4.3)
        if (driftRestart.exchange (false)) engine.restartDrift (driftSeed[0].load(), driftSeed[1].load());      // a restore: DRIFT from its seeds (C3.8)
        const std::array<float, 2> seedsBefore { engine.driftSeed (0), engine.driftSeed (1) };
        if (localState.load() == kLocalRestart)          // LOCAL's gesture: from its initial state, as a new instance plays it
        {
            local.prepare (sampleRate.load());
            int restart = kLocalRestart;
            localState.compare_exchange_strong (restart, kLocalPlaying);     // unless a PANIC came meanwhile
        }
        const bool localOn = localState.load() == kLocalPlaying, roomOn = ! roomHeld.load();
        // PR-4 (D21): PANIC holds STRIKE's plucks until the user restarts a source: LOCAL or MIC (ROOM's helper), seen as its rise
        // (PANIC only makes them fall); RECEIVE, its grants (the shells' 30 Hz step publishes them; not the radio's state, which
        // passes through Connecting as a revocation ends); or PLAY, the gesture (button or MIDI) that restarts LOOP (IR8, PR-2):
        // the engine's count of PLAY presses that started LOOP, so PLAY on an empty LOOP restarts nothing (A67's review, 4).
        // PANIC's request is taken before the counts are read, so every gesture published before it is in the baseline: PANIC
        // outranks it, as it outranks every toggle in its block. One made after it but before this callback is absorbed too
        // (held longer: the user restarts again). Only this callback writes strikeHeld
        const bool panicked = strikePanic.exchange (false);
        const int plays = engine.loopStarts.load(), grants = receiveGrants.load();
        if (panicked) strikeHeld = true;
        else if ((localOn && ! localWasOn) || (roomOn && ! roomWasOn) || grants != grantsSeen || plays != playsSeen) strikeHeld = false;
        localWasOn = localOn; roomWasOn = roomOn; grantsSeen = grants; playsSeen = plays;

        Controls c;
        for (int i = 0; i < kNumParams; ++i) c.p[i] = params[(size_t) i].load (std::memory_order_relaxed);
        c.mode = (Mode) mode.load (std::memory_order_relaxed);
        const auto tuned = dial (c.p[kTune], kNumStations);
        c.detune = tuned.offCentre;
        c.tuneWithin = tuned.within;
        c.gap = radio.tuneGap.load (std::memory_order_relaxed);   // written by radio.read in the previous block
        c.request = radio.request();
        c.strikeResponse = Controls::kPlayedStrikeResponse;
        c.model = model.load (std::memory_order_relaxed);
        c.stereo = Controls::kPlayedStereo;
        c.strum = Controls::kPlayedStrum;
        c.decay = decay.load (std::memory_order_relaxed);
        c.drift = drift.load (std::memory_order_relaxed);
        for (int i = 0; i < kNumSpaceParams; ++i) c.sp[(size_t) i] = space[(size_t) i].load (std::memory_order_relaxed);
        c.spaceClear = spaceClear.load (std::memory_order_relaxed);
        c.korupt = koruptOn.load (std::memory_order_relaxed);
        for (int i = 0; i < kNumMixerParams; ++i) c.mx[(size_t) i] = mixer[(size_t) i].load (std::memory_order_relaxed);
        for (int i = 0; i < kNumDriftParams; ++i) c.dp[(size_t) i] = driftKnobs[(size_t) i].load (std::memory_order_relaxed);
        for (int i = 0; i < kNumKoruptParams; ++i) c.kp[(size_t) i] = korupt[(size_t) i].load (std::memory_order_relaxed);
        for (int i = 0; i < kNumKoruptChoices; ++i) c.kc[(size_t) i] = koruptChoices[(size_t) i].load (std::memory_order_relaxed);
        c.koruptOriginal = koruptOriginal.load();      // after the PANIC flag above (requestPanic)
        c.strikeHeld = strikeHeld.load();
        for (int i = 0; i < kNumLoopParams; ++i) c.lp[(size_t) i] = loopKnobs[(size_t) i].load (std::memory_order_relaxed);
        for (int a = 0; a < kNumLoopActions; ++a) c.la[(size_t) a] = loopActions[(size_t) a].load();      // after the PANIC and restore flags above
        c.loopOverdub = loopOverdub.load (std::memory_order_relaxed);
        HeldPatch now = cables.read();                      // whole or the previous whole, never a mixture
        if (! now.isExplicit)                               // an older form's four settings are the atomics (an explicit patch has its own)
        {
            now.legacy.dissolve = dissolve.load (std::memory_order_relaxed);
            now.legacy.space = spaceOn.load (std::memory_order_relaxed);
            now.legacy.koruptVoice = koruptVoice.load (std::memory_order_relaxed) == 0 ? 0 : 1;
            now.legacy.loopVoice = loopVoice.load (std::memory_order_relaxed) == 0 ? 0 : 1;
        }
        if (! derived || ! (now == heard))                  // migrate and fromGraph allocate nothing
        {
            heard = now;
            derived = true;
            patch = playedOf (now);
            plan = RoutingPlan::fromGraph (patch.graph);
            dropped = patch.dropped;
        }
        applySettings (patch, c);
        c.plan = plan;
        const auto nowMs = (int64_t) juce::Time::getMillisecondCounter();

        for (int at = 0; at < n; at += kScratch)
        {
            const int m = juce::jmin (kScratch, n - at);
            if (testInput) for (int i = 0; i < m; ++i) radioL[i] = radioR[i] = injected.next();
            else radio.read (radioL, radioR, m);
            for (int i = 0; i < m; ++i) localBuf[i] = localOn ? local.next() : 0.0f;
            c.room = roomOn ? env.read (nowMs) : EnvFrame {};
            float* l = numOut > 0 && out[0] != nullptr ? out[0] + at : spare;
            float* r = numOut > 1 && out[1] != nullptr ? out[1] + at : spare;
            engine.process (radioL, radioR, localBuf, l, r, m, c);
        }
        for (int ch = 2; ch < numOut; ++ch) if (out[ch] != nullptr) juce::FloatVectorOperations::clear (out[ch], n);
        keepReseeds (driftSeed, seedsBefore, { engine.driftSeed (0), engine.driftSeed (1) }, driftRestart);
        roomLevel = c.room.level; roomActivity = c.room.activity; roomBrightness = c.room.brightness;

        if (stallOnce.exchange (false))   // --measure positive control: overrun this callback by three periods, on purpose
            while (juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) < 3.0 * n / sampleRate.load()) {}
        const double us = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) * 1.0e6;
        perf.histogram[(size_t) juce::jlimit (0, Perf::kBins - 1, (int) (us / 5.0))].fetch_add (1, std::memory_order_relaxed);
        perf.callbacks.fetch_add (1, std::memory_order_relaxed);
        perf.sumUs = perf.sumUs.load (std::memory_order_relaxed) + us;
        if (us > perf.maxUs.load (std::memory_order_relaxed)) perf.maxUs = us;
        if (context.hostTimeNs != nullptr)
        {
            const uint64_t host = *context.hostTimeNs;
            if (lastHostNs != 0 && lastN > 0)
            {
                const double gapMs = (double) (host - lastHostNs) * 1.0e-6, expectedMs = 1000.0 * lastN / sampleRate.load (std::memory_order_relaxed);
                if (gapMs > perf.maxGapMs.load (std::memory_order_relaxed)) perf.maxGapMs = gapMs;
                if (gapMs > 1.5 * expectedMs) perf.lateCallbacks.fetch_add (1, std::memory_order_relaxed);
            }
            lastHostNs = host;
            lastN = n;
        }
    }

    // ---- for a plugin host, which owns the device: the same two steps without a juce::AudioIODevice
    void prepareForHost (double fs, int block)
    {
        engine.prepare (fs);
        local.prepare (fs);
        injected.prepare (fs);
        radio.setOutputRate (fs);
        sampleRate = fs;
        blockSize = block;
        lastHostNs = 0;
        perf.reset();
    }
    void renderForHost (float* const* out, int numOut, int n) { audioDeviceIOCallbackWithContext (nullptr, 0, out, numOut, n, {}); }

    // ---- MIDI (its own thread): controllers move knobs, notes set PITCH
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
    {
        if (m.isController() && m.getControllerNumber() == 120)      // PANIC; never learnt. Both shells take CC 120 before it
        {                                                               // reaches here (ReceiveMidi); this stays as a backstop.
            radio.hush();
            requestPanic();
            navSteps = 0;
            presetRequest = -1;
            panicPending = true;                                        // the standalone's window carries out its PANIC (RECEIVE revoked, MIC off)
            midiEvents.fetch_add (1);
            return;
        }
        if (m.isController())
        {
            const auto cc = (size_t) m.getControllerNumber();
            const int value = m.getControllerValue();
            if (const int target = learnTarget.exchange (-1); target >= 0)
            {
                unmap (target);
                ccMap[cc] = (int8_t) target;
                lastCc[cc] = 127;                                   // the move that taught it does not also fire it
                mapDirty = true;
            }
            const int target = ccMap[cc].load();
            if (isAction (target)) { if (value >= 64 && lastCc[cc] < 64) fire (target); }
            else if (target >= kSpaceTarget && target < kKoruptTarget) space[(size_t) (target - kSpaceTarget)] = (float) value / 127.0f;
            else if (target >= kKoruptTarget && target < kLoopTarget) korupt[(size_t) (target - kKoruptTarget)] = (float) value / 127.0f;
            else if (target >= kLoopTarget && target < kLoopActionTarget) loopKnobs[(size_t) (target - kLoopTarget)] = (float) value / 127.0f;
            else if (target >= kMixerTarget && target < kDriftTarget)
                mixer[(size_t) (target - kMixerTarget)] = target - kMixerTarget >= kMixMute1 ? (value >= 64 ? 1.0f : 0.0f) : (float) value / 127.0f;
            else if (target >= kDriftTarget && target < kModelTarget)
            {
                const int i = target - kDriftTarget;
                driftKnobs[(size_t) i] = driftParamMin (i) + (1.0f - driftParamMin (i)) * (float) value / 127.0f;
            }
            else if (target == kModelTarget) model = value * kNumModels / 128;          // thirds: 0-42, 43-85, 86-127
            else if (target == kOverdubTarget) loopOverdub = value >= 64 ? 1 : 0;
            else if (target >= kPatchTarget && target < kNumTargets) patchMoves[(size_t) (target - kPatchTarget)] = (target == kPatchTarget + 2 ? 4.0f : 1.0f) * (float) value / 127.0f;
            else if (target >= 0 && target < kNumParams) params[(size_t) target] = (float) value / 127.0f;
            lastCc[cc] = (uint8_t) value;
            midiEvents.fetch_add (1);
        }
        else if (m.isNoteOn())
        {
            const auto note = (size_t) m.getNoteNumber();
            if (const int target = learnTarget.load(); isAction (target))       // learning an action: a note may be its trigger
            {
                learnTarget = -1;
                unmap (target);
                noteMap[note] = (int8_t) target;
                mapDirty = true;
            }
            else if (const int action = noteMap[note].load(); action >= 0) fire (action);
            else params[kPitch] = clamp01 ((float) ((int) note - 36) / 48.0f);
            midiEvents.fetch_add (1);
        }
    }

    void unmap (int target) noexcept
    {
        for (auto& other : ccMap) if (other.load() == target) other = -1;
        for (auto& other : noteMap) if (other.load() == target) other = -1;
    }

private:
    void fire (int action) noexcept          // MIDI thread; the UI timer carries it out (LOOP's actions: the audio thread)
    {
        if (action == kActionPrev) navSteps.fetch_sub (1);
        else if (action == kActionNext) navSteps.fetch_add (1);
        else if (action >= kActionPreset && action < kSpaceTarget) presetRequest = action - kActionPreset;
        else if (action >= kLoopActionTarget && action < kMixerTarget) loopActions[(size_t) (action - kLoopActionTarget)].fetch_add (1);
        else if (action == kSpaceClearTarget) spaceClear.fetch_add (1);          // as the panel's CLEAR
    }
    std::array<uint8_t, 128> lastCc {};      // MIDI thread only
    static constexpr int kScratch = 2048;
    EnvBus env;
    TestSource local, injected;
    const bool testInput = std::getenv ("WILDBAND_TEST_INPUT") != nullptr;      // test aid, inert unless set: a fixed signal takes the radio's place (RP-15)
    float radioL[kScratch], radioR[kScratch], localBuf[kScratch], spare[kScratch];
    uint64_t lastHostNs = 0;
    int lastN = 0;
    HeldPatch heard;                                        // the callback's: the patch last derived, and what it means
    bool derived = false;
    PatchState patch;
    RoutingPlan plan;
};

} // namespace wildband

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// WILDBAND as a plugin (AU, VST3): docs/p1/PLUGIN-ARCHITECTURE.md. A thin juce::AudioProcessor around the same
// Instrument the standalone uses. The host owns the audio device, MIDI and state. An instrument: no audio input. No
// MIC (the standalone's microphone): this binary declares no microphone use and contains no capture path. ROOM, the
// filter, delay and reverb after the voice (docs/p1/ROOM.md), is here as in the standalone.
//
// The radio receiver touches the network only after an explicit RECEIVE - the editor's button, or a MIDI control the
// user mapped to it - and only while the host processes in real time. RECEIVE is runtime state: off at construction,
// never saved or restored, revoked by RECEIVE off, state restore, destruction and PANIC. docs/p1/PLUGIN-RECEIVE.md
#include <juce_audio_processors/juce_audio_processors.h>

#include "BuildIdentity.h"
#include "Instrument.h"
#include "InstrumentUI.h"
#include "ReceiverControl.h"

#if WILDBAND_HAS_KNOB
 #include <BinaryData.h>
#endif

namespace wildband
{

class WildbandProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    WildbandProcessor() : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    {
        // Host parameters mirror the instrument's knobs. Their IDs, and the order hosts see them in, are part of the
        // contract with saved projects and automation. AU hosts see them sorted by hashed ID (JUCE's AU wrapper), and
        // Logic addresses them by that index: the hosted order is frozen by tools/PluginCheck.cpp. Never rename,
        // remove or re-hint one; a parameter added later gets version hint 2 (or higher) so it sorts after these.
        // RECEIVE is deliberately NOT a host parameter: a parameter would be saved, restored and automatable.
        for (int i = 0; i < kNumParams; ++i)
        {
            const float initial = i == kTune ? dialCentre (0, kNumStations) : paramDefaults[i];
            addParameter (hostParams[(size_t) i] = new juce::AudioParameterFloat (juce::ParameterID { juce::String (paramNames[i]).toLowerCase(), 1 }, paramNames[i],
                                                                                  juce::NormalisableRange<float> (0.0f, 1.0f), initial));
        }
        // The resonator's model: version hint 2, so it comes after the ten above. Its indices are saved and automated: never reorder.
        juce::StringArray names;
        for (auto* n : modelNames) names.add (n);
        addParameter (hostModel = new juce::AudioParameterChoice (juce::ParameterID { "model", 2 }, "MODEL", names, 0));
        // ROOM's nine (docs/p1/ROOM.md, RM-14): version hint 3, so they come after MODEL. Never reorder, rename or re-hint one.
        for (int i = 0; i < kNumSpaceParams; ++i)
            addParameter (hostSpace[(size_t) i] = new juce::AudioParameterFloat (juce::ParameterID { spaceParamIds[i], 3 }, spaceParamNames[i],
                                                                                 juce::NormalisableRange<float> (0.0f, 1.0f), spaceParamDefaults[i]));
        // KORUPT's five (docs/p1/KORUPT.md, KR-06): version hint 4, so they come after ROOM's. Never reorder, rename or re-hint one.
        // Its on/off and choices are configuration (saved, not automated); its original version is never a parameter (KR-08).
        for (int i = 0; i < kNumKoruptParams; ++i)
            addParameter (hostKorupt[(size_t) i] = new juce::AudioParameterFloat (juce::ParameterID { koruptParamIds[i], 4 }, juce::String ("KORUPT ") + koruptParamNames[i],
                                                                                  juce::NormalisableRange<float> (0.0f, 1.0f), koruptParamDefaults[i]));
        // LOOP's five (docs/p1/LOOP.md, LI-05): version hint 5, so they come after KORUPT's. Never reorder, rename or re-hint one.
        // Its actions are never parameters: automation must never capture
        for (int i = 0; i < kNumLoopParams; ++i)
            addParameter (hostLoop[(size_t) i] = new juce::AudioParameterFloat (juce::ParameterID { loopParamIds[i], 5 }, juce::String ("LOOP ") + loopParamNames[i],
                                                                                juce::NormalisableRange<float> (0.0f, 1.0f), loopParamDefaults[i]));
        // The mixer's twelve (docs/p2/ROUTING.md, section 3, RT-11): version hint 6, so they come after LOOP's. LEVEL and PAN
        // are knobs, MUTE a switch. Never reorder, rename or re-hint one
        for (int i = 0; i < kNumMixerParams; ++i)
        {
            const juce::ParameterID id { mixerParamIds[i], 6 };
            const auto name = juce::String ("MIXER ") + mixerParamNames[i];
            if (i >= kMixMute1) addParameter (hostMixer[(size_t) i] = new juce::AudioParameterBool (id, name, mixerParamDefaults[i] >= 0.5f));
            else addParameter (hostMixer[(size_t) i] = new juce::AudioParameterFloat (id, name, juce::NormalisableRange<float> (0.0f, 1.0f), mixerParamDefaults[i]));
        }
        // DRIFT A's and B's eight (C3.2, A68): version hint 7, so they come after the mixer's. In the original's ranges, MIX
        // -1 .. +1. Never reorder, rename or re-hint one
        for (int i = 0; i < kNumDriftParams; ++i)
            addParameter (hostDrift[(size_t) i] = new juce::AudioParameterFloat (juce::ParameterID { driftParamIds[i], 7 }, juce::String ("DRIFT ") + driftParamNames[i],
                                                                                 juce::NormalisableRange<float> (driftParamMin (i), 1.0f), driftParamDefaults[i]));
        for (int i = 0; i < kNumStations; ++i) stations[(size_t) i] = kDefaultStations[i];
        // Test aid (inert unless set): WILDBAND_TEST_STATIONS="url1,url2,..." replaces the default stations, so a
        // local server can count connections. It changes only where a station request would go, never when.
        if (const char* test = std::getenv ("WILDBAND_TEST_STATIONS"))
        {
            const auto urls = juce::StringArray::fromTokens (test, ",", "");
            for (int i = 0; i < kNumStations && i < urls.size(); ++i) stations[(size_t) i] = { "test " + juce::String (i + 1), urls[i].trim() };
        }
        // Test aid (inert unless set): WILDBAND_TEST_RECEIVE_CC=<n> maps controller n to RECEIVE, as if the user had
        // used LEARN, so a headless harness can make the gesture. It maps; it does not activate.
        if (const char* cc = std::getenv ("WILDBAND_TEST_RECEIVE_CC")) mapping.restore (juce::String (cc).getIntValue(), -1);
        startTimerHz (30);
    }

    ~WildbandProcessor() override
    {
        stopTimer();
        revoke();       // RECEIVE off, stream cancelled now; Radio's destructor then joins its thread
    }

    // ---- RECEIVE. Any thread except the audio thread. An explicit setting supersedes MIDI toggles still pending.
    void setReceive (bool on)
    {
        const juce::ScopedLock sl (receiverLock);
        requests.discardToggles();
        control.setReceive (0, on);
        instrument.receiveGrants = control.grants();      // at once, so a PANIC after it outranks it (PR-4)
        if (! on) cancelLocked();
    }
    bool receiving() const { const juce::ScopedLock sl (receiverLock); return control.receiving (0); }
    void panic()
    {
        const juce::ScopedLock sl (receiverLock);     // one step for the timer, which counts hushes under this lock
        instrument.radio.hush();        // silent from now on, until this PANIC's own revocation has stopped the radio (docs/p1/PANIC-FIX.md)
        instrument.receiveGrants = control.grants();      // before PANIC: a RECEIVE made before it is outranked (PR-4)
        instrument.requestPanic();      // LOCAL and ROOM held, and the engine silences itself on the next audio block
        const int hushes = instrument.radio.hushCount();
        revoke();
        instrument.radio.unhush (hushes);
    }
    /** For the editor: what the receiver is doing, in one line. */
    juce::String receiverStatus() const
    {
        const juce::ScopedLock sl (receiverLock);
        if (! control.receiving (0)) return "RECEIVE off - no network";
        if (! connected) return "RECEIVE on - waiting for the host to play (no connection)";
        return juce::String (Radio::name (instrument.radio.state())) + "  " + (tuned >= 0 ? stations[(size_t) tuned].name : juce::String());
    }
    void armReceiveLearn() noexcept { mapping.armLearn(); }
    bool learningReceive() const noexcept { return mapping.learning(); }
    juce::String receiveMapping() const
    {
        const auto m = mapping.current();
        if (m.cc >= 0) return "CC " + juce::String (m.cc);
        if (m.note >= 0) return "note " + juce::String (m.note);
        return "no MIDI control";
    }

    // ---- for the editor (docs/p1/PLUGIN-UI.md). Any thread except the audio thread.
    juce::String stationName (int i) const { return stations[(size_t) juce::jlimit (0, kNumStations - 1, i)].name; }
    /** The station the receiver holds a connection to, or -1 (RECEIVE off, or the host not playing). */
    int tunedStation() const { const juce::ScopedLock sl (receiverLock); return connected ? tuned : -1; }
    juce::AudioParameterFloat& parameter (int i) { return *hostParams[(size_t) i]; }
    /** What the shell holds (Migrate.h, HeldPatch): a patch in its older form, with DISSOLVE's place, ROOM's switch and the
        two IN VOICE switches as they are now, or an explicit patch (Clear, New) */
    HeldPatch heldPatch() const
    {
        const juce::ScopedLock sl (patchLock);
        HeldPatch h = held;
        if (! h.isExplicit)
        {
            h.legacy.dissolve = instrument.dissolve.load();
            h.legacy.space = instrument.spaceOn.load() == 1 ? 1 : 0;
            h.legacy.koruptVoice = instrument.koruptVoice.load() == 0 ? 0 : 1;
            h.legacy.loopVoice = instrument.loopVoice.load() == 0 ? 0 : 1;
        }
        return h;
    }
    /** The older form, as an older build reads it (an explicit patch's is the silent one): the tools' checks of the older
        format. The patch field shows the patch played (playedOf) */
    Graph patch() const { return legacyPatch().cables; }
    Legacy legacyPatch() const { return olderOf (heldPatch()); }
    bool normalConnected (int input) const { return legacyPatch().normalConnected (input); }
    /** An older form's cables and normals' gestures, the four settings left as they are (the tools' setups). The engine plays
        it from its next block, and the host is told there is something to save. */
    void setPatch (const Legacy& p) { setPatch (HeldPatch { { p.cables, p.normalsOff } }, false); }
    /** A graph alone: every old normal connected, as a graph meant before Stage 2 (the tools' setups) */
    void setPatch (const Graph& g) { setPatch (Legacy { g }); }
    /** A patch loaded whole (a configuration, a demo patch), an older form's four settings with it. Loading authorizes
        nothing: RECEIVE and MIC keep their own gestures (EXPLICIT-PATCHING.md, section 9.2; RT-30) */
    void setPatch (const HeldPatch& h, bool withSettings = true)
    {
        if (withSettings && ! h.isExplicit)
        {
            instrument.dissolve = h.legacy.dissolve;
            instrument.spaceOn = h.legacy.space == 1 ? 1 : 0;
            instrument.koruptVoice = h.legacy.koruptVoice == 0 ? 0 : 1;
            instrument.loopVoice = h.legacy.loopVoice == 0 ? 0 : 1;
        }
        applyPatch (h);
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    }
    /** Clear, New or "WILDBAND" (EXPLICIT-PATCHING.md, section 4). The patch field's commands (step 2c) */
    void load (Factory f) { setPatch (factoryPatch (f)); }
    /** An edit from the editor (step 2c, A53): a cable, a depth or a module's switch, made to the patch the engine plays,
        which is then held explicit. The engine plays it from its next block, and the host is told */
    template <typename Change> void edit (Change&& change) { setPatch (editPatch (heldPatch(), std::forward<Change> (change)), false); }
    /** These change whenever the patch, or the MIDI map, is replaced by an edit or a restore: the editor follows them. */
    int patchVersion() const noexcept { return patchEdits.load(); }
    int midiMapVersion() const noexcept { return mapEdits.load(); }

    // ---- audio. prepare / release may come from any host thread: they only store atomics, which the timer reads.
    // (lastCallbackMs survives a prepare, so a host re-preparing a live plugin does not look like silence.)
    void prepareToPlay (double sampleRate, int samplesPerBlock) override
    {
        instrument.prepareForHost (sampleRate, samplesPerBlock);
        setLatencySamples (instrument.engine.latency());      // by sample rate only: no voice, mode or parameter moves it
        preparedOffline.store (isNonRealtime());
        prepared.store (true);
    }
    void releaseResources() override
    {
        releasedAtMs.store (juce::Time::getMillisecondCounterHiRes());
        prepared.store (false);
    }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override
    {
        return layouts.getMainInputChannelSet().isDisabled() && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    /** The host wants silence (it stopped, or moved): every sound this instance holds goes, at the next block and without a lock. RECEIVE,
        the stream and what the receiver has buffered are not touched: that is PANIC's and the player's business. */
    void reset() override { instrument.clear.store (true); }
    void processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override { buffer.clear(); }      // no input to pass on: silence, at any latency
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        const auto epoch = requests.beginBlock();   // first: whatever supersedes RECEIVE gestures from here on supersedes this block's
        for (int i = 0; i < kNumParams; ++i)        // host automation -> the instrument (MIDI learn writes the instrument too; see timerCallback)
        {
            const float v = hostParams[(size_t) i]->get();
            if (! juce::exactlyEqual (v, lastHost[(size_t) i].load (std::memory_order_relaxed)))
            {
                lastHost[(size_t) i].store (v, std::memory_order_relaxed);
                instrument.params[(size_t) i].store (v, std::memory_order_relaxed);
            }
        }
        if (const int m = hostModel->getIndex(); m != lastModel.load (std::memory_order_relaxed))      // as the knobs: a move by MIDI is not overwritten (A72)
        {
            lastModel.store (m, std::memory_order_relaxed);
            instrument.model.store (m, std::memory_order_relaxed);
        }
        for (int i = 0; i < kNumSpaceParams; ++i)
        {
            const float v = hostSpace[(size_t) i]->get();
            if (! juce::exactlyEqual (v, lastSpace[(size_t) i].load (std::memory_order_relaxed)))
            {
                lastSpace[(size_t) i].store (v, std::memory_order_relaxed);
                instrument.space[(size_t) i].store (v, std::memory_order_relaxed);
            }
        }
        for (int i = 0; i < kNumKoruptParams; ++i)
        {
            const float v = hostKorupt[(size_t) i]->get();
            if (! juce::exactlyEqual (v, lastKorupt[(size_t) i].load (std::memory_order_relaxed)))
            {
                lastKorupt[(size_t) i].store (v, std::memory_order_relaxed);
                instrument.korupt[(size_t) i].store (v, std::memory_order_relaxed);
            }
        }
        for (int i = 0; i < kNumLoopParams; ++i)
        {
            const float v = hostLoop[(size_t) i]->get();
            if (! juce::exactlyEqual (v, lastLoop[(size_t) i].load (std::memory_order_relaxed)))
            {
                lastLoop[(size_t) i].store (v, std::memory_order_relaxed);
                instrument.loopKnobs[(size_t) i].store (v, std::memory_order_relaxed);
            }
        }
        for (int i = 0; i < kNumMixerParams; ++i)      // the range is 0..1 (MUTE 0 or 1), so normalised = plain
        {
            const float v = hostMixer[(size_t) i]->getValue();
            if (! juce::exactlyEqual (v, lastMixer[(size_t) i].load (std::memory_order_relaxed)))
            {
                lastMixer[(size_t) i].store (v, std::memory_order_relaxed);
                instrument.mixer[(size_t) i].store (v, std::memory_order_relaxed);
            }
        }
        for (int i = 0; i < kNumDriftParams; ++i)      // DRIFT's eight: as the mixer's, so a move by MIDI is not overwritten (A69)
        {
            const float v = hostDrift[(size_t) i]->get();
            if (! juce::exactlyEqual (v, lastDrift[(size_t) i].load (std::memory_order_relaxed)))
            {
                lastDrift[(size_t) i].store (v, std::memory_order_relaxed);
                instrument.driftKnobs[(size_t) i].store (v, std::memory_order_relaxed);
            }
        }
        const bool offline = isNonRealtime();
        uint32_t toggles = 0;
        bool panicSeen = false;
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (receiveMidi (m, offline, toggles, panicSeen)) continue;   // RECEIVE learn / toggle and PANIC: requests only
            instrument.handleIncomingMidiMessage (nullptr, m);
        }
        requests.publishBlock (epoch, toggles, panicSeen);     // once per block: PANIC in a block outranks every toggle in it
        if (panicSeen)                  // CC 120: silent from this block's first sample, whenever the timer revokes. Hushed AFTER
        {                               // publishing, so a hush the timer counts always has its PANIC published (docs/p1/PANIC-FIX.md)
            instrument.radio.hush();
            instrument.requestPanic();
        }
        instrument.renderForHost (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples());
        offlineNow.store (offline, std::memory_order_relaxed);      // before the time below: whoever sees this block's time sees its flag too
        lastCallbackMs.store (juce::Time::getMillisecondCounterHiRes(), std::memory_order_release);
    }

    // ---- description
    const juce::String getName() const override { return "WILDBAND"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    // ---- state: settings only. No audio is ever stored (and there is none to store). The host parameters are the
    // record: they are what the host automated and what MIDI learn has been mirrored into (timerCallback). The RECEIVE
    // MIDI mapping is configuration and is saved; RECEIVE itself never is.
    void getStateInformation (juce::MemoryBlock& destination) override
    {
        juce::XmlElement xml ("WILDBAND");
        const HeldPatch now = heldPatch();       // RT-41: for an explicit patch, its older form and four settings are the silent ones
        const Legacy older = olderOf (now);
        xml.setAttribute ("version", 3);       // 2: with the model. 3: with the three choices below. An older build ignores what it does not know
        xml.setAttribute ("model", hostModel->getIndex());
        xml.setAttribute ("dissolvePlace", older.dissolve);
        xml.setAttribute ("feedbackMode", instrument.decay.load());
        xml.setAttribute ("driftMode", instrument.drift.load());
        for (int i = 0; i < kNumParams; ++i) xml.setAttribute (juce::String (paramNames[i]).toLowerCase(), (double) hostParams[(size_t) i]->get());
        // ROOM (RM-16): optional attributes of version 3, which an older build ignores
        xml.setAttribute ("space", older.space);
        for (int i = 0; i < kNumSpaceParams; ++i) xml.setAttribute (spaceParamIds[i], (double) hostSpace[(size_t) i]->get());
        // KORUPT (KR-07): optional attributes of version 3, which an older build ignores. Its original version is never saved (KR-08)
        xml.setAttribute ("korupt", instrument.koruptOn.load() == 1 ? 1 : 0);
        for (int i = 0; i < kNumKoruptParams; ++i) xml.setAttribute (koruptParamIds[i], (double) hostKorupt[(size_t) i]->get());
        for (int i = 0; i < kNumKoruptChoices; ++i) xml.setAttribute (koruptChoiceIds[i], choiceOr (0, instrument.koruptChoices[(size_t) i].load(), koruptChoiceCounts[i]));
        // LOOP (LI-06): its five, optional attributes of version 3. What it captured, its splices and its state are never saved (LP-13)
        for (int i = 0; i < kNumLoopParams; ++i) xml.setAttribute (loopParamIds[i], (double) hostLoop[(size_t) i]->get());
        xml.setAttribute ("loop.overdub", instrument.loopOverdub.load() == 1 ? 1 : 0);      // LD12: a setting, not a host parameter; an older build ignores it
        // P2 (docs/p2/ROUTING.md, section 3): LOOP's IN VOICE and the mixer's twelve, optional attributes, which an older build ignores
        xml.setAttribute ("loop.voice", older.loopVoice);
        xml.setAttribute ("korupt.voice", older.koruptVoice);      // A42, S1: likewise
        for (int i = 0; i < kNumMixerParams; ++i) xml.setAttribute (mixerParamIds[i], (double) hostMixer[(size_t) i]->getValue());
        // DRIFT (C3.8, A68): its eight, and each generator's seed (never its position: C8.2), optional attributes an older build ignores
        for (int i = 0; i < kNumDriftParams; ++i) xml.setAttribute (driftParamIds[i], (double) hostDrift[(size_t) i]->get());
        for (int g = 0; g < 2; ++g) xml.setAttribute (driftSeedIds[g], (double) instrument.driftSeed[(size_t) g].load());
        const auto m = mapping.current();
        xml.setAttribute ("receiveCc", m.cc);
        xml.setAttribute ("receiveNote", m.note);
        // optional attributes of version 3 (docs/p1/PLUGIN-UI.md): an older build ignores them
        xml.setAttribute ("patch", juce::String (saveLegacy (older.cables, older.normalsOff, true)));
        // Stage 2 (docs/p2/ROUTING.md, RT-41): the explicit patch, exactly, which older builds never read
        xml.setAttribute ("explicitPatch", juce::String (saveExplicit (playedOf (now), older)));
        // the MIDI map by name (docs/p1/MIDI-TARGETS.md): midiTargets for this build and later ones; midiMap in format 1
        // for older builds, with only the targets format 1 can name, so that none of them is ever read as another
        if (const auto map = midiTargetsText(); map.isNotEmpty()) xml.setAttribute ("midiTargets", map);
        if (const auto map = midiMapText(); map.isNotEmpty()) xml.setAttribute ("midiMap", map);
        copyXmlToBinary (xml, destination);
    }
    void setStateInformation (const void* data, int size) override
    {
        // Restoring a state always turns RECEIVE off, supersedes every MIDI toggle made so far (pending, or inside an
        // audio block in progress), and cancels any request, including one in flight. The RECEIVE mapping is replaced by
        // the state's; a state without mapping fields (saved before RECEIVE existed, or not a WILDBAND state) leaves no
        // mapping. Either way LEARN is cancelled. One step under receiverLock, and in this order: the mapping first, so
        // that a block beginning after the revocation can only match the restored mapping, never the replaced one.
        instrument.loopEmpty = true;      // LOOP: any restore gives EMPTY (LI-06), its own state or not; the callback empties it
        const auto xml = getXmlFromBinary (data, size);
        const bool ours = xml != nullptr && xml->hasTagName ("WILDBAND");
        {
            const juce::ScopedLock sl (receiverLock);
            mapping.restore (ours ? savedMidiNumber (xml->getStringAttribute ("receiveCc"), 127, true) : -1,       // MT-9: no guessed 0
                             ours ? savedMidiNumber (xml->getStringAttribute ("receiveNote"), 127) : -1);
            revoke();
        }
        if (! ours) return;
        // saved before Rings replaced the original resonator (1): the first model; before version 3: DISSOLVE nowhere, where it was, and FEEDBACK and DRIFT as they always were
        hostModel->setValueNotifyingHost (hostModel->convertTo0to1 ((float) choiceOr (0, xml->getIntAttribute ("model", 0), kNumModels)));
        instrument.dissolve = choiceOr (0, xml->getIntAttribute ("dissolvePlace", 0), kNumDissolves);
        instrument.decay = choiceOr (0, xml->getIntAttribute ("feedbackMode", 0), kNumModes);
        instrument.drift = choiceOr (0, xml->getIntAttribute ("driftMode", 0), kNumModes);
        for (int i = 0; i < kNumParams; ++i)
        {
            const auto id = juce::String (paramNames[i]).toLowerCase();
            if (! xml->hasAttribute (id)) continue;
            const float v = clamp01 ((float) xml->getDoubleAttribute (id));
            instrument.params[(size_t) i] = v;
            lastHost[(size_t) i] = v;
            hostParams[(size_t) i]->setValueNotifyingHost (v);   // range is 0..1, so normalised = plain
        }
        // ROOM (RM-16): a state without it, saved before it existed, is the instrument as it was: ROOM off, its nine at
        // their migration defaults, whatever this instance had before
        instrument.spaceOn = xml->getIntAttribute ("space", 0) == 1 ? 1 : 0;
        for (int i = 0; i < kNumSpaceParams; ++i)
        {
            const float v = xml->hasAttribute (spaceParamIds[i]) ? clamp01 ((float) xml->getDoubleAttribute (spaceParamIds[i], spaceParamDefaults[i])) : spaceParamDefaults[i];
            instrument.space[(size_t) i] = v;
            lastSpace[(size_t) i] = v;
            hostSpace[(size_t) i]->setValueNotifyingHost (v);
        }
        // KORUPT (KR-07, KR-08): the same. Without it, KORUPT off at upstream's defaults; a value this build does not write,
        // its default; the original version off whatever the state holds
        instrument.koruptOriginal = false;
        instrument.koruptOn = xml->getStringAttribute ("korupt") == "1" ? 1 : 0;
        for (int i = 0; i < kNumKoruptParams; ++i)
        {
            const float v = xml->hasAttribute (koruptParamIds[i]) ? clamp01 ((float) xml->getDoubleAttribute (koruptParamIds[i], koruptParamDefaults[i])) : koruptParamDefaults[i];
            instrument.korupt[(size_t) i] = v;
            lastKorupt[(size_t) i] = v;
            hostKorupt[(size_t) i]->setValueNotifyingHost (v);
        }
        for (int i = 0; i < kNumKoruptChoices; ++i) instrument.koruptChoices[(size_t) i] = std::max (0, savedMidiNumber (xml->getStringAttribute (koruptChoiceIds[i]), koruptChoiceCounts[i] - 1));
        // LOOP (LI-06): the same; without them (saved before LOOP), its defaults. OVERDUB (LD12) read strictly: off unless "1"
        instrument.loopOverdub = xml->getStringAttribute ("loop.overdub") == "1" ? 1 : 0;
        overdubSeen = instrument.loopOverdub.load();      // a restore is not a change to report
        for (int i = 0; i < kNumLoopParams; ++i)
        {
            const float v = xml->hasAttribute (loopParamIds[i]) ? clamp01 ((float) xml->getDoubleAttribute (loopParamIds[i], loopParamDefaults[i])) : loopParamDefaults[i];
            instrument.loopKnobs[(size_t) i] = v;
            lastLoop[(size_t) i] = v;
            hostLoop[(size_t) i]->setValueNotifyingHost (v);
        }
        // P2: IN VOICE read strictly, on for anything saved before it; the mixer's twelve, without them their defaults
        // (0.75, 0.5, off: RT-11), MUTE on only from 0.5
        instrument.loopVoice = xml->getStringAttribute ("loop.voice") == "0" ? 0 : 1;
        instrument.koruptVoice = xml->getStringAttribute ("korupt.voice") == "0" ? 0 : 1;      // KORUPT's (A42, S1), likewise
        for (int i = 0; i < kNumMixerParams; ++i)
        {
            float v = xml->hasAttribute (mixerParamIds[i]) ? clamp01 ((float) xml->getDoubleAttribute (mixerParamIds[i], mixerParamDefaults[i])) : mixerParamDefaults[i];
            if (i >= kMixMute1) v = v >= 0.5f ? 1.0f : 0.0f;
            instrument.mixer[(size_t) i] = v;
            lastMixer[(size_t) i] = v;
            hostMixer[(size_t) i]->setValueNotifyingHost (v);
        }
        // DRIFT: its eight, without them (or not finite) their defaults, inside their ranges; each seed, kept only from 0 up to 1,
        // otherwise its default. Then both generators restart from their seeds (C3.8, D6)
        for (int i = 0; i < kNumDriftParams; ++i)
        {
            const double d = xml->getDoubleAttribute (driftParamIds[i], driftParamDefaults[i]);
            const float v = std::isfinite (d) ? std::clamp ((float) d, driftParamMin (i), 1.0f) : driftParamDefaults[i];
            instrument.driftKnobs[(size_t) i] = v;
            lastDrift[(size_t) i] = v;
            hostDrift[(size_t) i]->setValueNotifyingHost (hostDrift[(size_t) i]->convertTo0to1 (v));
        }
        for (int g = 0; g < 2; ++g)
        {
            const double s = xml->getDoubleAttribute (driftSeedIds[g], -1.0);
            instrument.driftSeed[(size_t) g] = s >= 0.0 && s < 1.0 ? (float) s : (g == 0 ? drift::kSeedA : drift::kSeedB);
        }
        instrument.driftRestart = true;
        // a state without them (saved before they existed) is the instrument as it was: the default patch, no MIDI map
        // and RT-41: the explicit patch, unless an older build changed the older form beside it
        const bool hasPatch = xml->hasAttribute ("patch");
        const auto text = xml->getStringAttribute ("patch").toStdString(), explicitText = xml->getStringAttribute ("explicitPatch").toStdString();
        const Legacy older { hasPatch ? loadPatch (text) : legacyDefault(), hasPatch ? legacyNormalsOff (text) : 0, instrument.dissolve.load(),
                             instrument.spaceOn.load(), instrument.koruptVoice.load(), instrument.loopVoice.load() };
        applyPatch (restorePatch (xml->hasAttribute ("explicitPatch") ? &explicitText : nullptr, older, hasPatch));
        if (xml->hasAttribute ("midiTargets")) restoreMidiMap (xml->getStringAttribute ("midiTargets"), true);
        else restoreMidiMap (xml->getStringAttribute ("midiMap"), false);
        instrument.takeRadioSteps();      // NEXT's and PREV's events from before it move nothing of it (A74)
    }

    /** A choice that is configuration, not a parameter (DISSOLVE's place, FEEDBACK's and DRIFT's modes): saved with the project, not automated. From the editor. */
    void choose (std::atomic<int>& choice, int value)
    {
        choice.store (value);
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    }
    juce::AudioParameterChoice& modelParameter() { return *hostModel; }
    juce::AudioParameterFloat& spaceParameter (int i) { return *hostSpace[(size_t) i]; }
    /** ROOM on or off: configuration, saved with the project, not automated. From the editor. */
    void setSpace (bool on) { choose (instrument.spaceOn, on ? 1 : 0); }
    juce::AudioParameterFloat& koruptParameter (int i) { return *hostKorupt[(size_t) i]; }
    juce::AudioParameterFloat& loopParameter (int i) { return *hostLoop[(size_t) i]; }
    juce::RangedAudioParameter& mixerParameter (int i) { return *hostMixer[(size_t) i]; }
    juce::AudioParameterFloat& driftParameter (int i) { return *hostDrift[(size_t) i]; }
    /** LOOP's IN VOICE: configuration, saved with the project, not automated. From the editor. */
    void setLoopVoice (bool on) { choose (instrument.loopVoice, on ? 1 : 0); }
    /** KORUPT's IN VOICE (A42, S1), likewise. */
    void setKoruptVoice (bool on) { choose (instrument.koruptVoice, on ? 1 : 0); }
    /** MUTE pressed in the editor: a gesture the host can record. */
    void setMute (int ch, bool muted)
    {
        auto& m = *hostMixer[(size_t) (kMixMute1 + ch)];
        m.beginChangeGesture();
        m.setValueNotifyingHost (muted ? 1.0f : 0.0f);
        m.endChangeGesture();
    }
    /** KORUPT on or off, and its choices: configuration, saved with the project, not automated. From the editor. */
    void setKorupt (bool on) { choose (instrument.koruptOn, on ? 1 : 0); }
    /** CLEAR: ROOM's delay and reverb emptied (ROOM only). Never saved. */
    void clearSpace() noexcept { instrument.spaceClear.fetch_add (1); }
    Instrument instrument;      // public for the headless check
    int triggered = -1;         // the station under TUNE while a trigger's is the latest choice of it (C6.5, A74). Message thread; the editor's dial and buttons end it

private:
    void applyPatch (const HeldPatch& h)
    {
        const juce::ScopedLock sl (patchLock);       // one writer at a time for the patch's mailbox (the editor, a host's restore)
        held = h;
        if (! held.isExplicit) held.legacy = { h.legacy.cables, h.legacy.normalsOff };      // an older form's four settings are the instrument's atomics
        instrument.cables.publish (held);
        ++patchEdits;
    }
    // ---- saved MIDI targets (docs/p1/MIDI-TARGETS.md). A target is saved by its name, never by its position (MT-1).
    // Format 1, the `midiMap` of earlier builds, numbered them: these 18 names, frozen in that order (MT-2, MT-6).
    static constexpr const char* kFormat1[] = { "tune", "pitch", "shape", "tone", "couple", "drift", "feedback", "mix", "level", "static",
                                                "previous", "next", "station1", "station2", "station3", "station4", "station5", "station6" };
    static_assert (std::size (kFormat1) == 18, "format 1 is frozen: a new target gets a name, never a number");
    static juce::String targetName (int target)
    {
        if (target >= 0 && target < kNumParams) return juce::String (paramNames[target]).toLowerCase();
        if (target == Instrument::kActionPrev) return "previous";
        if (target == Instrument::kActionNext) return "next";
        if (target >= Instrument::kActionPreset && target < Instrument::kSpaceTarget) return "station" + juce::String (target - Instrument::kActionPreset + 1);
        if (target >= Instrument::kSpaceTarget && target < Instrument::kKoruptTarget) return spaceParamIds[target - Instrument::kSpaceTarget];
        if (target >= Instrument::kKoruptTarget && target < Instrument::kLoopTarget) return koruptParamIds[target - Instrument::kKoruptTarget];
        if (target >= Instrument::kLoopTarget && target < Instrument::kLoopActionTarget) return loopParamIds[target - Instrument::kLoopTarget];
        if (target >= Instrument::kLoopActionTarget && target < Instrument::kMixerTarget) return loopActionIds[target - Instrument::kLoopActionTarget];
        if (target >= Instrument::kMixerTarget && target < Instrument::kDriftTarget) return mixerParamIds[target - Instrument::kMixerTarget];
        if (target >= Instrument::kDriftTarget && target < Instrument::kModelTarget) return driftParamIds[target - Instrument::kDriftTarget];
        if (target >= Instrument::kModelTarget && target < Instrument::kNumTargets) return Instrument::kAddedTargetIds[target - Instrument::kModelTarget];
        return {};
    }
    static int targetNamed (const juce::String& name)
    {
        for (int t = 0; t < Instrument::kNumTargets; ++t) if (name.isNotEmpty() && targetName (t) == name) return t;
        return -1;      // unknown: a newer build's target, or nothing (MT-4)
    }
    /** The controller and note map, as "c21=tone n60=station4" (`named`), or in format 1 as "c21=3 n60=15" with only
        the targets format 1 can name: controller or note number, then its target. */
    juce::String mapText (bool named) const
    {
        juce::StringArray words;
        auto word = [&] (char kind, int n, int t)
        {
            const auto name = targetName (t);
            int number = -1;
            for (int k = 0; k < (int) std::size (kFormat1); ++k) if (name == kFormat1[k]) number = k;
            if (named ? name.isNotEmpty() : number >= 0) words.add (juce::String::charToString (kind) + juce::String (n) + "=" + (named ? name : juce::String (number)));
        };
        for (int n = 0; n < 128; ++n)
        {
            if (const int t = instrument.ccMap[(size_t) n].load(); t >= 0) word ('c', n, t);
            if (const int t = instrument.noteMap[(size_t) n].load(); t >= 0) word ('n', n, t);
        }
        return words.joinIntoString (" ");
    }
    juce::String midiMapText() const { return mapText (false); }
    juce::String midiTargetsText() const { return mapText (true); }
    void restoreMidiMap (const juce::String& text, bool named)
    {
        instrument.learnTarget = -1;
        for (auto& c : instrument.ccMap) c = -1;
        for (auto& n : instrument.noteMap) n = -1;
        for (const auto& word : juce::StringArray::fromTokens (text, " ", ""))
        {
            // MT-7, MT-8: "c" or "n", a strict number (never CC 120), "=", a target; a note maps only an action, as LEARN does
            const bool cc = word.startsWithChar ('c'), note = word.startsWithChar ('n');
            if (! word.contains ("=") || ! (cc || note)) continue;
            const int number = savedMidiNumber (word.substring (1).upToFirstOccurrenceOf ("=", false, false), 127, cc);
            const auto value = word.fromFirstOccurrenceOf ("=", false, false);
            const int index = savedMidiNumber (value, (int) std::size (kFormat1) - 1);
            const int target = named ? targetNamed (value) : index >= 0 ? targetNamed (kFormat1[index]) : -1;
            if (number < 0 || target < 0 || (note && ! Instrument::isAction (target))) continue;
            (cc ? instrument.ccMap : instrument.noteMap)[(size_t) number] = (int8_t) target;
        }
        ++mapEdits;
    }
    /** TUNE to a station's centre, as the host sees it (a station chosen by MIDI): the receiver follows TUNE as always. */
    void tuneToStation (int slot)
    {
        hostParams[kTune]->setValueNotifyingHost (dialCentre (((slot % kNumStations) + kNumStations) % kNumStations, kNumStations));
    }

    // ---- audio thread: RECEIVE learn, a mapped control's press, and PANIC (CC 120, All Sound Off). It only counts;
    // processBlock publishes the block's result once. While the host renders offline, the mapped control is consumed
    // but never counts and LEARN does not capture, so offline MIDI playback can neither grant RECEIVE now nor leave an
    // authorisation behind for a later real-time pass. PANIC counts offline too: it only ever takes RECEIVE away.
    bool receiveMidi (const juce::MidiMessage& m, bool offline, uint32_t& toggles, bool& panicSeen) noexcept
    {
        const int cc = m.isController() ? m.getControllerNumber() : -1;
        return receiveScan.scan (mapping, cc, cc >= 0 ? m.getControllerValue() : 0, m.isNoteOn() ? m.getNoteNumber() : -1,
                                 m.isNoteOff() ? m.getNoteNumber() : -1, offline, toggles, panicSeen);      // shared with the standalone (ReceiverControl.h)
    }

    void revoke()
    {
        const juce::ScopedLock sl (receiverLock);
        requests.discardToggles();      // toggles made before the revocation must not re-grant RECEIVE after it
        control.revokeAll();
        cancelLocked();
    }
    void cancelLocked()          // receiverLock held
    {
        if (connected) instrument.radio.resume ({});
        connected = false;
        tuned = -1;
    }

    /** Message thread, 30 Hz. Decides, under receiverLock, whether the receiver holds a connection; issues the station
        requests. Radio::tune / resume take Radio's own lock and are never called from processBlock. */
    void timerCallback() override
    {
        // a knob moved by MIDI learn (the instrument's own controller map) is mirrored into its host parameter, so the
        // host sees it and saves it - unless the host has moved that parameter itself since processBlock last looked
        for (int i = 0; i < kNumParams; ++i)
        {
            const float mine = instrument.params[(size_t) i].load(), host = hostParams[(size_t) i]->get();
            if (std::abs (mine - host) > 1.0e-5f && juce::exactlyEqual (host, lastHost[(size_t) i].load()))
            {
                lastHost[(size_t) i] = mine;
                hostParams[(size_t) i]->setValueNotifyingHost (mine);
            }
        }
        for (int i = 0; i < kNumSpaceParams; ++i)      // and ROOM's nine
        {
            const float mine = instrument.space[(size_t) i].load(), host = hostSpace[(size_t) i]->get();
            if (std::abs (mine - host) > 1.0e-5f && juce::exactlyEqual (host, lastSpace[(size_t) i].load()))
            {
                lastSpace[(size_t) i] = mine;
                hostSpace[(size_t) i]->setValueNotifyingHost (mine);
            }
        }
        for (int i = 0; i < kNumKoruptParams; ++i)      // and KORUPT's five
        {
            const float mine = instrument.korupt[(size_t) i].load(), host = hostKorupt[(size_t) i]->get();
            if (std::abs (mine - host) > 1.0e-5f && juce::exactlyEqual (host, lastKorupt[(size_t) i].load()))
            {
                lastKorupt[(size_t) i] = mine;
                hostKorupt[(size_t) i]->setValueNotifyingHost (mine);
            }
        }
        for (int i = 0; i < kNumLoopParams; ++i)      // and LOOP's five
        {
            const float mine = instrument.loopKnobs[(size_t) i].load(), host = hostLoop[(size_t) i]->get();
            if (std::abs (mine - host) > 1.0e-5f && juce::exactlyEqual (host, lastLoop[(size_t) i].load()))
            {
                lastLoop[(size_t) i] = mine;
                hostLoop[(size_t) i]->setValueNotifyingHost (mine);
            }
        }
        for (int i = 0; i < kNumMixerParams; ++i)      // and the mixer's twelve
        {
            const float mine = instrument.mixer[(size_t) i].load(), host = hostMixer[(size_t) i]->getValue();
            if (std::abs (mine - host) > 1.0e-5f && juce::exactlyEqual (host, lastMixer[(size_t) i].load()))
            {
                lastMixer[(size_t) i] = mine;
                hostMixer[(size_t) i]->setValueNotifyingHost (mine);
            }
        }
        for (int i = 0; i < kNumDriftParams; ++i)      // and DRIFT's eight (MIX is -1 .. +1: plain values, normalised for the host)
        {
            const float mine = instrument.driftKnobs[(size_t) i].load(), host = hostDrift[(size_t) i]->get();
            if (std::abs (mine - host) > 1.0e-5f && juce::exactlyEqual (host, lastDrift[(size_t) i].load()))
            {
                lastDrift[(size_t) i] = mine;
                hostDrift[(size_t) i]->setValueNotifyingHost (hostDrift[(size_t) i]->convertTo0to1 (mine));
            }
        }

        if (const int mine = instrument.model.load(); mine != hostModel->getIndex() && hostModel->getIndex() == lastModel.load())      // and MODEL (A72)
        {
            lastModel = mine;
            hostModel->setValueNotifyingHost (hostModel->convertTo0to1 ((float) mine));
        }
        // the patch's three settings a controller moved (A72, OD-20): written into the patch, as the editor's sliders write them
        for (size_t i = 0; i < 3; ++i)
            if (const float v = instrument.patchMoves[i].exchange (-1.0f); v >= 0.0f)
                edit ([i, v] (PatchState& st) { (i == 0 ? st.wetA : i == 1 ? st.wetB : st.voiceLevel) = v; });
        if (const int o = instrument.loopOverdub.load(); o != overdubSeen.load())      // OVERDUB moved by a controller: a setting in the state
        {
            overdubSeen = o;
            updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
        }
        // MIDI mapped to a station or to PREVIOUS / NEXT (Instrument::fire) moves TUNE; a learnt mapping is something to save
        const auto station = [this] { return dial (hostParams[kTune]->get(), kNumStations).station; };
        if (const int steps = instrument.navSteps.exchange (0); steps != 0) { tuneToStation (station() + steps); triggered = -1; }
        if (const int slot = instrument.presetRequest.exchange (-1); slot >= 0) { tuneToStation (slot); triggered = -1; }
        if (triggered != station()) triggered = -1;      // TUNE has been moved since: the user's, or the host's
        if (const int steps = instrument.takeRadioSteps(); steps != 0) { tuneToStation (station() + steps); triggered = station(); }      // NEXT's and PREV's cables (C6.2; A74)
        if (instrument.mapDirty.exchange (false))
        {
            ++mapEdits;
            updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
        }

        const juce::ScopedLock sl (receiverLock);
        // MIDI requests are taken under the same lock that restore, explicit on/off and PANIC hold, so a toggle can
        // never be applied after a revocation that came later. A PANIC is applied before any toggle that followed it.
        // Hushes are counted BEFORE take(): each one counted had its PANIC published first, so this take or an earlier
        // one consumed it, and its revocation has happened by the end of this step. Only those are acknowledged, never a
        // newer PANIC still waiting (tools/panic_interleavings.py).
        const int hushes = instrument.radio.hushCount();
        const bool wasOn = control.receiving (0) || control.receiving (1);
        if (ReceiveRequests::applyTo (control, requests.take()))
        {
            instrument.panic = true;
            if (wasOn) instrument.holdStrike();      // PR-4: a RECEIVE this PANIC revoked restarted nothing (PT-06)
            cancelLocked();
        }
        instrument.radio.unhush (hushes);
        instrument.receiveGrants = control.grants();      // PR-4: RECEIVE turned on releases STRIKE's PANIC hold

        ReceiverControl::HostSnapshot h;
        h.prepared = prepared.load();
        h.lastCallback = lastCallbackMs.load() / 1000.0;            // before the offline flag (processBlock writes them in the other order)
        h.offline = preparedOffline.load() || offlineNow.load();
        h.releasedAt = releasedAtMs.load() / 1000.0;
        control.updateHost (juce::Time::getMillisecondCounterHiRes() / 1000.0, h);

        const bool want = control.shouldConnect (0);
        if (! want) { if (connected) cancelLocked(); return; }

        const int wantedNow = dial (instrument.params[kTune].load(), kNumStations).station;
        const auto now = juce::Time::getMillisecondCounter();
        const double seconds = juce::Time::getMillisecondCounterHiRes() / 1000.0;      // the budget's: it does not wrap
        if (! connected)
        {
            // RECEIVE was just granted, or the host has come back: connect at once to the station under TUNE. Not a
            // retune, so it buffers without tuner static.
            tuned = wanted = wantedNow;
            wantedSince = now;
            connected = true;
            budget.spend (seconds);
            instrument.radio.resume (stations[(size_t) tuned].url);
            return;
        }
        if (wantedNow != wanted) { wanted = wantedNow; wantedSince = now; }
        if (wanted != tuned && now - wantedSince > 250 && (triggered < 0 || budget.allows (seconds)))    // TUNE moved to another station and rested: a deliberate retune, with static
        {
            tuned = wanted;
            budget.spend (seconds);
            instrument.radio.tune (stations[(size_t) tuned].url);
        }
    }

    // host threads / audio thread -> timer (atomics only)
    std::atomic<bool> prepared { false }, preparedOffline { false }, offlineNow { false };
    std::atomic<double> lastCallbackMs { -1.0 }, releasedAtMs { -1.0 };
    ReceiveRequests requests;                           // MIDI toggles and PANIC, published once per block (ReceiverControl.h)
    ReceiveMapping mapping;                             // the control mapped to RECEIVE, and LEARN (ReceiverControl.h)
    ReceiveMidi receiveScan;                            // audio thread only: RECEIVE's scan of each MIDI message (ReceiverControl.h)

    // receiver decision state: under receiverLock (never taken by the audio thread)
    juce::CriticalSection receiverLock;
    ReceiverControl control;
    bool connected = false;
    int wanted = -1, tuned = -1;
    juce::uint32 wantedSince = 0;
    RequestBudget budget;                               // what a station chosen by a trigger waits for (C6.5; A74)

    // the patch: edited by the editor (message thread), replaced by a restore (any host thread), played by the engine
    juce::CriticalSection patchLock;                    // never taken by the audio thread
    HeldPatch held { Legacy { legacyDefault() } };      // under patchLock; the instrument starts with the same patch
    std::atomic<int> patchEdits { 0 }, mapEdits { 0 };

    std::array<juce::AudioParameterFloat*, kNumParams> hostParams {};
    juce::AudioParameterChoice* hostModel = nullptr;
    std::array<juce::AudioParameterFloat*, kNumSpaceParams> hostSpace {};
    std::array<std::atomic<float>, kNumParams> lastHost {};
    std::array<std::atomic<float>, kNumSpaceParams> lastSpace {};
    std::array<juce::AudioParameterFloat*, kNumKoruptParams> hostKorupt {};
    std::array<std::atomic<float>, kNumKoruptParams> lastKorupt {};
    std::array<juce::AudioParameterFloat*, kNumLoopParams> hostLoop {};
    std::array<std::atomic<float>, kNumLoopParams> lastLoop {};
    std::array<juce::RangedAudioParameter*, kNumMixerParams> hostMixer {};
    std::array<std::atomic<float>, kNumMixerParams> lastMixer {};
    std::array<juce::AudioParameterFloat*, kNumDriftParams> hostDrift {};
    std::array<std::atomic<float>, kNumDriftParams> lastDrift {};
    std::atomic<int> lastModel { -1 };
    std::atomic<int> overdubSeen { 0 };      // what the host was last told of OVERDUB
    std::array<Station, kNumStations> stations;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WildbandProcessor)
};

// ---- the editor: the standalone's prototype interface (src/InstrumentUI.h, laid out as in Main.cpp), bound to this
// processor (docs/p1/PLUGIN-UI.md). Every control acts through the processor: the knobs, TUNE and MODEL through their host
// parameters, the dial and PREVIOUS / NEXT by moving TUNE, PANIC through panic(), RECEIVE as before. Nothing here asks
// the radio directly: the receiver follows TUNE in the processor's timer, under RECEIVE. Prototype, not the design (P4).
class WildbandEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int kWidth = 1290, kHeight = 1198 + ui::PatchBay::extraHeight();     // (A72: and the field's wrapped lines) the standalone's default window (LOOP's editor: LE-D1; the mixer, 84 more; UI-12's row, 28; DRIFT's row, 72: A69). 1260 wide
                                                            // since DRIFT's ten inputs (A68): each input socket's reach, 13.7 px, as accepted with 35 (13.7 at 980)

    explicit WildbandEditor (WildbandProcessor& p) : AudioProcessorEditor (p), owner (p)
    {
        setLookAndFeel (&look);
       #if WILDBAND_HAS_KNOB
        look.knobStrip = juce::ImageCache::getFromMemory (BinaryData::knob_png, BinaryData::knob_pngSize);
       #endif
        for (int i = 0; i < kNumParams; ++i)
        {
            auto& s = knobs[(size_t) i];
            s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setTitle (paramNames[i]);
            s.onDragStart = [this, i] { if (learn.getToggleState()) owner.instrument.learnTarget = i; };
            attachments[(size_t) i] = std::make_unique<juce::SliderParameterAttachment> (owner.parameter (i), s);      // gestures, automation, the host's view
            addAndMakeVisible (s);
            names[(size_t) i].setJustificationType (juce::Justification::centred);
            names[(size_t) i].setFont (juce::FontOptions (i == kTune ? 15.0f : 12.0f, juce::Font::bold));
            addAndMakeVisible (names[(size_t) i]);
        }
        knobs[kTune].getProperties().set ("rendered", true);

        static const char* modeNames[] = { "ENGINE", "DRY", "REFERENCE" };
        for (int m = 0; m < 3; ++m)
        {
            modes[(size_t) m].setButtonText (modeNames[m]);
            modes[(size_t) m].setClickingTogglesState (true);
            modes[(size_t) m].setRadioGroupId (1);
            modes[(size_t) m].setColour (juce::TextButton::buttonOnColourId, ui::kOrange);
            modes[(size_t) m].setColour (juce::TextButton::textColourOnId, ui::kBack);
            modes[(size_t) m].onClick = [this, m] { if (modes[(size_t) m].getToggleState()) owner.instrument.mode = m; };
            modes[(size_t) m].setComponentID (ui::kVoiceModeIDs[m]);
            modes[(size_t) m].setTooltip (juce::String (ui::kVoiceModeTips[m]) + " (not saved, not automatable)");
            addAndMakeVisible (modes[(size_t) m]);
        }
        voiceMode.setComponentID ("voiceMode");
        voiceMode.setText ("VOICE MODE", juce::dontSendNotification);
        voiceMode.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        voiceMode.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (voiceMode);
        voice.edit = [this] (std::function<void (PatchState&)> change) { editSettings (std::move (change)); };      // UI-12 (A56)
        for (int i = 0; i < 3; ++i) voice.values[(size_t) i].onDragStart = [this, i] { if (learn.getToggleState()) owner.instrument.learnTarget = Instrument::kPatchTarget + i; };      // A72
        addAndMakeVisible (voice);

        learn.setButtonText ("MIDI LEARN");
        learn.setTooltip ("Then touch a knob, < >, a station or a LOOP action, and move a control on your MIDI controller (the host sends this track's MIDI to WILDBAND)");
        learn.onClick = [this] { if (! learn.getToggleState()) owner.instrument.learnTarget = -1; };

        for (int i = 0; i < kNumModels; ++i) models.addItem (juce::String (modelNames[i]).toUpperCase(), i + 1);
        models.setTooltip (ui::kModelTip);
        modelAttachment = std::make_unique<juce::ComboBoxParameterAttachment> (owner.modelParameter(), models);
        modelLearn.action = [this] { if (learn.getToggleState()) { owner.instrument.learnTarget = Instrument::kModelTarget; flash ("Now move a control on your controller for MODEL."); } };      // A72
        models.addMouseListener (&modelLearn, true);
        auto offer = [this] (juce::ComboBox& box, const juce::String& what, const char* const* texts, int count, std::atomic<int>& choice, const juce::String& tip)
        {
            for (int i = 0; i < count; ++i) box.addItem (what + ": " + texts[i], i + 1);
            box.onChange = [this, &box, &choice] { owner.choose (choice, box.getSelectedId() - 1); };
            box.setTooltip (tip);
            addAndMakeVisible (box);
        };
        offer (feedbackModes, "FEEDBACK", feedbackModeNames, kNumModes, owner.instrument.decay, "In the sympathetic strings: they ring about 10 s wherever FEEDBACK is, as upstream; or FEEDBACK damps them. The damping is on their output: the strings' own decay is as it was");
        offer (driftModes, "DRIFT", driftModeNames, kNumModes, owner.instrument.drift, "In the resonator: a position that stays; or a movement around a fixed position, DRIFT being how wide and how fast");

        panicButton.setButtonText ("PANIC");
        panicButton.setTooltip ("Silences everything at once and turns RECEIVE off");
        panicButton.onClick = [this] { owner.panic(); };
        localButton.setButtonText ("LOCAL");
        localButton.setTooltip ("Restarts LOCAL after PANIC, from the beginning. PANIC holds it until then; nothing else restarts it");
        localButton.onClick = [this] { owner.instrument.restartLocal(); };
        for (int i = 0; i < 2; ++i)
        {
            nav[(size_t) i].setTooltip (i == 0 ? "Previous station (moves TUNE)" : "Next station (moves TUNE)");
            nav[(size_t) i].onClick = [this, i] { navigate (Instrument::kActionPrev + i, currentStation() + (i == 0 ? -1 : 1)); };
            addAndMakeVisible (nav[(size_t) i]);
        }
        for (int i = 0; i < kNumStations; ++i) dialView.stations[(size_t) i] = { owner.stationName (i), {} };
        dialView.onPick = [this] (int slot) { navigate (Instrument::kActionPreset + slot, slot); };

        receive.setButtonText ("RECEIVE");
        receive.setClickingTogglesState (true);
        receive.setColour (juce::TextButton::buttonOnColourId, ui::kOrange);
        receive.setColour (juce::TextButton::textColourOnId, ui::kBack);
        receive.setTooltip ("Connect to the station under TUNE. Off whenever the plug-in is opened, restored or panicked; never saved, never automated.");
        receive.onClick = [this] { owner.setReceive (receive.getToggleState()); };
        receiveLearn.setButtonText ("LEARN");
        receiveLearn.setTooltip ("Then press a button or move a control on your MIDI controller to make it toggle RECEIVE");
        receiveLearn.onClick = [this] { owner.armReceiveLearn(); };
        absent.setText ("Not in the plug-ins: MIC (microphone), AUDIO settings, station addresses (the standalone has them)", juce::dontSendNotification);
        absent.setFont (juce::FontOptions (11.0f));
        absent.setColour (juce::Label::textColourId, ui::kText.withAlpha (0.5f));
        absent.setJustificationType (juce::Justification::centredRight);

        // ROOM (RM-17): its knobs through their host parameters, as the ten; on/off and CLEAR through the processor
        for (int i = 0; i < kNumSpaceParams; ++i)
        {
            room.knobs[(size_t) i].onDragStart = [this, i] { if (learn.getToggleState()) owner.instrument.learnTarget = Instrument::kSpaceTarget + i; };
            spaceAttachments[(size_t) i] = std::make_unique<juce::SliderParameterAttachment> (owner.spaceParameter (i), room.knobs[(size_t) i]);
        }
        room.on.onClick = [this] { const int on = room.on.getToggleState() ? 1 : 0; editSettings ([on] (PatchState& s) { s.spaceOn = { on, on, on }; }); };
        room.clear.onClick = [this]
        {
            if (learn.getToggleState()) { owner.instrument.learnTarget = Instrument::kSpaceClearTarget; return flash ("Now press the button, pad or key on your controller for this."); }
            owner.clearSpace();
        };
        for (size_t k = 0; k < 3; ++k)      // FILTER, DELAY, REVERB, each on its own (UI-12 e)
            room.parts[k].onClick = [this, k] { const int on = room.parts[k].getToggleState() ? 1 : 0; editSettings ([k, on] (PatchState& s) { s.spaceOn[k] = on; }); };
        // KORUPT (KR-12): the same; ORIGINAL straight to the instrument, as it is never saved
        for (int i = 0; i < kNumKoruptParams; ++i)
        {
            korupt.knobs[(size_t) i].onDragStart = [this, i] { if (learn.getToggleState()) owner.instrument.learnTarget = Instrument::kKoruptTarget + i; };
            koruptAttachments[(size_t) i] = std::make_unique<juce::SliderParameterAttachment> (owner.koruptParameter (i), korupt.knobs[(size_t) i]);
        }
        korupt.on.onClick = [this] { owner.setKorupt (korupt.on.getToggleState()); };
        korupt.original.onClick = [this] { owner.instrument.koruptOriginal = korupt.original.getToggleState(); };
        for (int i = 0; i < kNumKoruptChoices; ++i)
            korupt.choices[(size_t) i].onChange = [this, i] { owner.choose (owner.instrument.koruptChoices[(size_t) i], korupt.choices[(size_t) i].getSelectedId() - 1); };
        // LOOP (LI-07): its knobs through their host parameters; an action is a press, straight to the instrument (never a
        // parameter), or in MIDI LEARN the action is armed instead, as < > and the stations are
        for (int i = 0; i < kNumLoopParams; ++i)
        {
            loop.knobs[(size_t) i].onDragStart = [this, i] { if (learn.getToggleState()) owner.instrument.learnTarget = Instrument::kLoopTarget + i; };
            loopAttachments[(size_t) i] = std::make_unique<juce::SliderParameterAttachment> (owner.loopParameter (i), loop.knobs[(size_t) i]);
        }
        loop.onOverdub = [this] (bool on)
        {
            if (learn.getToggleState()) { owner.instrument.learnTarget = Instrument::kOverdubTarget; loop.show (owner.instrument); return flash ("Now press the button or move a control on your controller for this."); }
            owner.choose (owner.instrument.loopOverdub, on ? 1 : 0);      // a setting in the state: the host is told it changed
        };      // a setting in the state: the host is told it changed
        loop.onAction = [this] (int a)
        {
            if (learn.getToggleState()) { owner.instrument.learnTarget = Instrument::kLoopActionTarget + a; return flash ("Now press the button, pad or key on your controller for this."); }
            owner.instrument.loopActions[(size_t) a].fetch_add (1);
        };
        // the mixer (docs/p2/ROUTING.md, section 5): LEVEL and PAN through their host parameters; MUTE a gesture on its own,
        // or in MIDI LEARN armed instead (and left as it was)
        for (int i = 0; i < 2 * kNumChannels; ++i)
        {
            mixer.knobs[(size_t) i].onDragStart = [this, i] { if (learn.getToggleState()) owner.instrument.learnTarget = Instrument::kMixerTarget + i; };
            mixerAttachments[(size_t) i] = std::make_unique<juce::SliderParameterAttachment> (owner.mixerParameter (i), mixer.knobs[(size_t) i]);
        }
        mixer.onMute = [this] (int ch)
        {
            if (learn.getToggleState())
            {
                mixer.showMute (ch, owner.mixerParameter (kMixMute1 + ch).getValue() >= 0.5f);
                owner.instrument.learnTarget = Instrument::kMixerTarget + (int) kMixMute1 + ch;
                return flash ("Now press the button or move a control on your controller for this.");
            }
            owner.setMute (ch, mixer.mutes[(size_t) ch].getToggleState());
        };
        for (int ch = 0; ch < kNumChannels; ++ch) mixer.showMute (ch, owner.mixerParameter (kMixMute1 + ch).getValue() >= 0.5f);      // as the host has them
        // DRIFT's eight (A69): through their host parameters; in MIDI LEARN a drag arms the knob
        for (int i = 0; i < kNumDriftParams; ++i)
        {
            drift.knobs[(size_t) i].onDragStart = [this, i] { if (learn.getToggleState()) owner.instrument.learnTarget = Instrument::kDriftTarget + i; };
            driftAttachments[(size_t) i] = std::make_unique<juce::SliderParameterAttachment> (owner.driftParameter (i), drift.knobs[(size_t) i]);
        }

        for (auto* c : std::initializer_list<juce::Component*> { &learn, &models, &panicButton, &localButton, &dialView, &status, &hint, &patch, &title, &receive, &receiveLearn, &receiveMapping, &absent, &loop, &korupt, &room, &mixer, &drift })
            addAndMakeVisible (c);
        title.setText ("WILDBAND  " WILDBAND_BUILD_SHORT, juce::dontSendNotification);
        title.setTooltip ("Build " WILDBAND_BUILD_COMMIT ". Prototype interface (docs/p1/PLUGIN-UI.md), not the instrument's design.");
        title.setFont (juce::FontOptions (17.0f, juce::Font::bold));      // with the build, visible in the host (the standalone's is 20)
        title.setColour (juce::Label::textColourId, ui::kOrange);
        status.setFont (juce::FontOptions (13.0f));
        hint.setFont (juce::FontOptions (12.0f));
        hint.setColour (juce::Label::textColourId, ui::kText.withAlpha (0.7f));
        receiveMapping.setFont (juce::FontOptions (12.0f));

        // the patch field (step 2c, A53): the patch played, its three commands and DISSOLVE's two switches beside it
        for (auto [button, id, text, tip] : { std::tuple<juce::TextButton*, const char*, const char*, const char*> {
                  &clearButton, "clear", "CLEAR", "Clear all cables: an empty patch, silent after the routing's 5 ms fade" },
                { &newButton, "new", "NEW", "A new patch: LOCAL through the resonator to the master. It needs neither RECEIVE nor the microphone" },
                { &wildbandButton, "wildband", "WILDBAND", "The factory patch: the instrument as it was before cables, now as cables" },
                { &dissolveA, "dissolveA", "DISSOLVE A", "DISSOLVE A on, or bypassed, wherever it is cabled. A setting of the patch" },
                { &dissolveB, "dissolveB", "DISSOLVE B", "DISSOLVE B on, or bypassed, wherever it is cabled. A setting of the patch" } })
        {
            button->setComponentID (id);
            button->setButtonText (text);
            button->setTooltip (tip);
            addAndMakeVisible (button);
        }
        clearButton.onClick = [this] { owner.load (Factory::Clear); showPatch(); };
        newButton.onClick = [this] { owner.load (Factory::New); showPatch(); };
        wildbandButton.onClick = [this] { owner.load (Factory::Wildband); showPatch(); };
        for (auto* b : { &dissolveA, &dissolveB })
        {
            b->setClickingTogglesState (true);
            b->setColour (juce::TextButton::buttonOnColourId, ui::kOrange);
            b->setColour (juce::TextButton::textColourOnId, ui::kBack);
        }
        dissolveA.onClick = [this] { const int on = dissolveA.getToggleState() ? 1 : 0; editSettings ([on] (PatchState& s) { s.dissolveA = on; }); };
        dissolveB.onClick = [this] { const int on = dissolveB.getToggleState() ? 1 : 0; editSettings ([on] (PatchState& s) { s.dissolveB = on; }); };
        patch.roomNeutral = true;
        patch.instrument = &owner.instrument;
        patch.graph = playedOf (owner.heldPatch()).graph;
        patchSeen = owner.patchVersion();
        mapSeen = owner.midiMapVersion();
        patch.valueOf = [this] (int port)
        {
            const float couple = owner.instrument.params[kCouple].load();
            switch (port)
            {
                case kRadioAudioOut:    return owner.instrument.radio.state() == Radio::State::Playing ? 0.3f + 0.7f * owner.instrument.engine.meterRadioLevel.load() : 0.0f;
                case kLocalAudioOut:    return 0.5f;
                case kRadioLevelOut:    return couple * owner.instrument.engine.meterRadioLevel.load();
                case kRadioActivityOut: return couple * owner.instrument.engine.meterRadioActivity.load();
                default:                return 0.0f;    // ROOM: nothing in the plug-in
            }
        };
        patch.onChange = [this] { editSettings ([g = patch.graph] (PatchState& s) { s.graph = g; }); };      // the field's cables, the rest as played
        patch.onSelect = [this] { showDepthFor (patch.selected); };
        patch.onMessage = [this] (const juce::String& m) { flash (m); };

        depth.setSliderStyle (juce::Slider::LinearHorizontal);
        depth.setRange (-100.0, 100.0, 1.0);
        depth.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 22);
        depth.setTextValueSuffix (" %");
        depth.setDoubleClickReturnValue (true, 0.0);
        depth.getProperties().set ("bipolar", true);
        depth.setTitle ("DEPTH");
        depth.setTooltip ("How strongly, and which way, the selected cable acts. Double-click for 0; +100 is the original behaviour.");
        depth.onValueChange = [this]
        {
            const int to = patch.selected, from = patch.selectedFrom;      // the selected cable: an input may take several (D2, A66)
            if (from < 0 || ! patch.graph.contains (from, to)) return;
            patch.graph.setDepth (from, to, (float) depth.getValue() / 100.0f);
            patch.onChange();
            patch.repaint();
        };
        addChildComponent (depth);
        addChildComponent (depthRoute);
        depthRoute.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        depthRoute.setJustificationType (juce::Justification::centredRight);

        setSize (kWidth, kHeight);
        startTimerHz (30);
        timerCallback();
    }

    ~WildbandEditor() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

private:
    void paint (juce::Graphics& g) override { g.fillAll (ui::kBack); }
    void resized() override
    {
        auto area = getLocalBounds().reduced (12);
        auto top = area.removeFromTop (30);
        title.setBounds (top.removeFromLeft (250));
        panicButton.setBounds (top.removeFromRight (70));
        top.removeFromRight (6);
        localButton.setBounds (top.removeFromRight (60));
        top.removeFromRight (6);
        models.setBounds (top.removeFromRight (190));
        status.setBounds (top.reduced (8, 0));

        area.removeFromTop (4);
        auto choices = area.removeFromTop (24);
        dissolveA.setBounds (choices.removeFromLeft (110));
        choices.removeFromLeft (4);
        dissolveB.setBounds (choices.removeFromLeft (110));
        choices.removeFromLeft (12);
        feedbackModes.setBounds (choices.removeFromLeft (250));
        choices.removeFromLeft (6);
        driftModes.setBounds (choices.removeFromLeft (170));
        area.removeFromTop (4);
        auto row = area.removeFromTop (190);
        auto tuneArea = row.removeFromLeft (190);
        names[kTune].setBounds (tuneArea.removeFromBottom (20));
        knobs[kTune].setBounds (tuneArea);
        const int w = row.getWidth() / (kNumParams - 1);
        auto small = row.withTrimmedTop (30).withTrimmedBottom (30);
        for (int i = 1; i < kNumParams; ++i)
        {
            auto cell = small.removeFromLeft (w);
            names[(size_t) i].setBounds (cell.removeFromBottom (34));
            knobs[(size_t) i].setBounds (cell);
        }

        area.removeFromTop (4);
        auto strip = area.removeFromTop (44);
        nav[0].setBounds (strip.removeFromLeft (52).reduced (0, 4));
        nav[1].setBounds (strip.removeFromRight (52).reduced (0, 4));
        dialView.setBounds (strip.reduced (4, 0));
        area.removeFromTop (6);
        auto receiveRow = area.removeFromTop (26);      // the standalone's station address row: in the plug-in, RECEIVE
        receive.setBounds (receiveRow.removeFromLeft (130));
        receiveRow.removeFromLeft (6);
        receiveLearn.setBounds (receiveRow.removeFromLeft (70));
        receiveRow.removeFromLeft (6);
        receiveMapping.setBounds (receiveRow.removeFromLeft (150));
        absent.setBounds (receiveRow);

        area.removeFromTop (8);
        auto buttons = area.removeFromTop (28);
        voiceMode.setBounds (buttons.removeFromLeft (90));
        buttons.removeFromLeft (6);
        for (auto& m : modes) { m.setBounds (buttons.removeFromLeft (110)); buttons.removeFromLeft (4); }
        buttons.removeFromLeft (20);
        learn.setBounds (buttons.removeFromLeft (115));
        area.removeFromTop (4);
        voice.setBounds (area.removeFromTop (24));      // UI-12's row (A56)

        area.removeFromTop (8);
        loop.setBounds (area.removeFromTop (ui::LoopPanel::kHeight));      // LOOP before KORUPT, as in the signal (LD3)
        area.removeFromTop (8);
        korupt.setBounds (area.removeFromTop (ui::KoruptPanel::kHeight));
        area.removeFromTop (8);
        room.setBounds (area.removeFromTop (110));
        area.removeFromTop (8);
        mixer.setBounds (area.removeFromTop (ui::MixerPanel::kHeight));
        area.removeFromTop (8);
        drift.setBounds (area.removeFromTop (ui::DriftPanel::kHeight));      // A69: DRIFT's eight, a row of their own

        area.removeFromTop (6);
        auto line = area.removeFromTop (26);
        for (auto* b : { &wildbandButton, &newButton, &clearButton }) { b->setBounds (line.removeFromRight (90).reduced (2, 1)); }
        line.removeFromRight (6);
        hint.setBounds (line);
        depthRoute.setBounds (line.removeFromLeft (250));
        depth.setBounds (line.reduced (4, 0));

        area.removeFromTop (8);
        patch.setBounds (area);
    }

    int currentStation() { return dial (owner.parameter (kTune).get(), kNumStations).station; }
    /** A station, by the dial or PREVIOUS / NEXT: TUNE moves to its centre, as a gesture the host can record. In MIDI LEARN the control is armed instead. */
    void navigate (int target, int slot)
    {
        if (learn.getToggleState()) { owner.instrument.learnTarget = target; return flash ("Now press the button, pad or key on your controller for this."); }
        owner.triggered = -1;      // the user's own choice never waits, even of the station a trigger's request waits for
        auto& tune = owner.parameter (kTune);
        tune.beginChangeGesture();
        tune.setValueNotifyingHost (dialCentre (((slot % kNumStations) + kNumStations) % kNumStations, kNumStations));
        tune.endChangeGesture();
    }

    void showDepthFor (int input)
    {
        const int from = input < 0 ? -1 : input == patch.selected && patch.graph.contains (patch.selectedFrom, input) ? patch.selectedFrom : patch.graph.cableInto (input);
        const bool control = from >= 0 && cableOf (ports[input].type) == PortType::CV;
        depth.setVisible (control);
        depthRoute.setVisible (control);
        hint.setVisible (! control);
        if (control)
        {
            depth.setValue (std::round (patch.graph.depthOf (from, input) * 100.0f), juce::dontSendNotification);
            depthRoute.setText (juce::String ("DEPTH  ") + moduleNames[ports[from].module] + " " + ports[from].label + " > " + ports[input].label, juce::dontSendNotification);
            depthRoute.setColour (juce::Label::textColourId, ui::moduleColour (ports[from].module));
        }
        else if (from >= 0) flash ("Audio cables have no depth. Select a round (control) cable.");
    }

    void flash (const juce::String& m) { hint.setText (m, juce::dontSendNotification); flashUntil = juce::Time::getMillisecondCounter() + 3000; }

    /** The field shows the patch the engine plays (UI-11 c), nothing selected */
    void showPatch()
    {
        patchSeen = owner.patchVersion();
        patch.graph = playedOf (owner.heldPatch()).graph;
        patch.select (-1, -1);
        showDepthFor (-1);
    }
    /** An edit by the field or a switch (UI-11 g): to the patch played, which is then held explicit. The field already shows it */
    template <typename Change> void editSettings (Change&& change) { owner.edit (std::forward<Change> (change)); patchSeen = owner.patchVersion(); }

    void timerCallback() override
    {
        auto& in = owner.instrument;
        for (int i = 0; i < kNumParams; ++i)
        {
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (in.ccMap[(size_t) n].load() == i) cc = n;
            const bool waiting = in.learnTarget.load() == i;
            waiting ? (void) knobs[(size_t) i].getProperties().set ("learn", true) : (void) knobs[(size_t) i].getProperties().remove ("learn");
            names[(size_t) i].setText (juce::String (paramNames[i]) + (i == kTune ? "" : "\n") + (waiting ? " move a control" : cc >= 0 ? " cc " + juce::String (cc) : ""), juce::dontSendNotification);
        }
        for (int i = 0; i < 2; ++i)
        {
            const int target = Instrument::kActionPrev + i;
            int cc = -1, note = -1;
            for (int n = 0; n < 128; ++n) { if (in.ccMap[(size_t) n].load() == target) cc = n; if (in.noteMap[(size_t) n].load() == target) note = n; }
            nav[(size_t) i].setButtonText (juce::String (i == 0 ? "<" : ">") + (in.learnTarget.load() == target ? " ?" : cc >= 0 ? " cc" + juce::String (cc) : note >= 0 ? " n" + juce::String (note) : ""));
        }
        for (int i = 0; i < kNumSpaceParams; ++i)
        {
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (in.ccMap[(size_t) n].load() == Instrument::kSpaceTarget + i) cc = n;
            room.label (i, cc, in.learnTarget.load() == Instrument::kSpaceTarget + i);
        }
        const PatchState played = playedOf (owner.heldPatch());      // the switches show the patch played: an edit, a load or a restore changes it
        room.show (played.spaceOn);
        voice.show (played);
        dissolveA.setToggleState (played.dissolveA == 1, juce::dontSendNotification);
        dissolveB.setToggleState (played.dissolveB == 1, juce::dontSendNotification);
        for (int i = 0; i < kNumKoruptParams; ++i)
        {
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (in.ccMap[(size_t) n].load() == Instrument::kKoruptTarget + i) cc = n;
            korupt.label (i, cc, in.learnTarget.load() == Instrument::kKoruptTarget + i);
        }
        korupt.show (in);      // a restored state, and PANIC (ORIGINAL), change it
        for (int i = 0; i < kNumLoopParams; ++i)
        {
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (in.ccMap[(size_t) n].load() == Instrument::kLoopTarget + i) cc = n;
            loop.label (i, cc, in.learnTarget.load() == Instrument::kLoopTarget + i);
        }
        for (int a = 0; a < kNumLoopActions; ++a)
        {
            const int target = Instrument::kLoopActionTarget + a;
            int cc = -1, note = -1;
            for (int n = 0; n < 128; ++n) { if (in.ccMap[(size_t) n].load() == target) cc = n; if (in.noteMap[(size_t) n].load() == target) note = n; }
            loop.labelAction (a, cc, note, in.learnTarget.load() == target);
        }
        loop.show (in);
        for (int i = 0; i < kNumMixerParams; ++i)
        {
            const int target = Instrument::kMixerTarget + i;
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (in.ccMap[(size_t) n].load() == target) cc = n;
            const bool waiting = in.learnTarget.load() == target;
            if (i < kMixMute1) mixer.label (i, cc, waiting);
            else { mixer.labelMute (i - kMixMute1, cc, waiting); mixer.showMute (i - kMixMute1, owner.mixerParameter (i).getValue() >= 0.5f); }
        }
        mixer.show (in);
        for (int i = 0; i < kNumDriftParams; ++i)
        {
            const int target = Instrument::kDriftTarget + i;
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (in.ccMap[(size_t) n].load() == target) cc = n;
            drift.label (i, cc, in.learnTarget.load() == target);
        }
        {   // A72's six
            auto mapped = [&in] (int target, bool notes) { int n = -1; for (int k = 0; k < 128; ++k) if ((notes ? in.noteMap : in.ccMap)[(size_t) k].load() == target) n = k; return n; };
            auto waiting = [&in] (int target) { return in.learnTarget.load() == target; };
            room.labelClear (mapped (Instrument::kSpaceClearTarget, false), mapped (Instrument::kSpaceClearTarget, true), waiting (Instrument::kSpaceClearTarget));
            loop.labelOverdub (mapped (Instrument::kOverdubTarget, false), waiting (Instrument::kOverdubTarget));
            for (int i = 0; i < 3; ++i) voice.label (i, mapped (Instrument::kPatchTarget + i, false), waiting (Instrument::kPatchTarget + i));
            const auto m = ui::learnt (mapped (Instrument::kModelTarget, false), -1, waiting (Instrument::kModelTarget));
            models.setTooltip (juce::String (ui::kModelTip) + " MIDI:" + (m.isEmpty() ? juce::String (" none (MIDI LEARN, then press here)") : m));
        }
        if (const int v = owner.midiMapVersion(); v != mapSeen) { mapSeen = v; learn.setToggleState (false, juce::dontSendNotification); }   // a mapping was learnt, or a state restored

        const int tuned = owner.tunedStation(), under = currentStation();
        const auto state = in.radio.state();
        dialView.tune = owner.parameter (kTune).get();
        dialView.tuned = tuned >= 0 ? tuned : under;
        dialView.state = tuned >= 0 ? state : Radio::State::Idle;
        dialView.repaint();

        juce::String text = owner.receiverStatus();
        if (tuned >= 0 && under != tuned) text = "TUNING  " + owner.stationName (under);
        if (in.engine.meterStatic.load() > 0.01f) text << "  |  static (synthesized)";
        if (tuned >= 0 && (state == Radio::State::Playing || state == Radio::State::Buffering)) text << "  |  buffer " << juce::String (in.radio.bufferedSeconds(), 1) << " s";
        if (const double fs = in.sampleRate.load(); fs > 0) text << "  |  " << juce::String (fs / 1000.0, 1) << " kHz / " << in.blockSize.load();
        if (in.engine.faults.load() > 0) text << "  |  ENGINE FAULTS " << in.engine.faults.load();
        status.setText (text, juce::dontSendNotification);
        status.setColour (juce::Label::textColourId, tuned >= 0 && state == Radio::State::Playing ? ui::kRadio : tuned >= 0 && state == Radio::State::Failed ? juce::Colours::orangered : ui::kText);

        receive.setToggleState (owner.receiving(), juce::dontSendNotification);       // MIDI, restore and PANIC change it too
        receiveMapping.setText (owner.learningReceive() ? "move a control..." : "RECEIVE: " + owner.receiveMapping(), juce::dontSendNotification);
        // a restored state changes these
        feedbackModes.setSelectedId (in.decay.load() + 1, juce::dontSendNotification);
        driftModes.setSelectedId (in.drift.load() + 1, juce::dontSendNotification);
        const int mode = in.mode.load();
        if (mode >= 0 && mode < 3 && ! modes[(size_t) mode].getToggleState()) modes[(size_t) mode].setToggleState (true, juce::dontSendNotification);

        if (owner.patchVersion() != patchSeen) showPatch();      // replaced by a restore or a load: show it, write nothing back
        patch.repaint();
        localButton.setEnabled (in.localHeld());

        if (juce::Time::getMillisecondCounter() > flashUntil)
        {
            juce::String h;
            if (learn.getToggleState()) h = "Touch a knob, < >, a station or a LOOP action, then move a control on your MIDI controller.";
            else if (patch.graph.cableInto (kMasterAudioIn) < 0) h = "Nothing reaches MASTER IN: silence. Press NEW or WILDBAND, or drag a cable into MASTER IN.";      // first: no other cable sounds without it (A53)
            else if (patch.graph.cableInto (kResAudioIn) < 0) h = "Nothing is patched into VOICE IN (MIX's dry side): drag a cable from an AUDIO output.";      // VOICE's socket, by its name on the field (A59)
            else if (patch.graph.cableInto (kResAudioIn) == kLocalAudioOut) h = in.localHeld() ? "PANIC holds LOCAL: press LOCAL to restart it." : "LOCAL is playing. It is not live radio.";
            else h = "Prototype interface. The ten knobs, MODEL, LOOP's, KORUPT's and ROOM's knobs are host parameters; MIC's sockets are neutral in the plug-in.";
            hint.setText (h, juce::dontSendNotification);
        }
    }

    WildbandProcessor& owner;
    ui::Look look;
    juce::TooltipWindow tooltips { this };
    std::array<juce::Slider, kNumParams> knobs;
    std::array<juce::Label, kNumParams> names;
    std::array<std::unique_ptr<juce::SliderParameterAttachment>, kNumParams> attachments;     // after the knobs: destroyed first
    ui::LoopPanel loop;
    std::array<std::unique_ptr<juce::SliderParameterAttachment>, kNumLoopParams> loopAttachments;        // after the panel: destroyed first
    ui::KoruptPanel korupt;
    std::array<std::unique_ptr<juce::SliderParameterAttachment>, kNumKoruptParams> koruptAttachments;    // after the panel: destroyed first
    ui::RoomPanel room;
    ui::VoiceRow voice;      // UI-12 (A56)
    juce::Label voiceMode;
    std::array<std::unique_ptr<juce::SliderParameterAttachment>, kNumSpaceParams> spaceAttachments;      // after the panel: destroyed first
    ui::MixerPanel mixer;
    std::array<std::unique_ptr<juce::SliderParameterAttachment>, 2 * kNumChannels> mixerAttachments;      // after the panel: destroyed first
    ui::DriftPanel drift;
    std::array<std::unique_ptr<juce::SliderParameterAttachment>, kNumDriftParams> driftAttachments;      // after the panel: destroyed first
    std::array<juce::TextButton, 3> modes;
    juce::ToggleButton learn;
    juce::TextButton panicButton, localButton, receive, receiveLearn;
    juce::TextButton clearButton, newButton, wildbandButton, dissolveA, dissolveB;      // the patch field's (step 2c, A53)
    ui::OnPress modelLearn;      // before the box: it outlives it
    juce::ComboBox models, feedbackModes, driftModes;
    std::unique_ptr<juce::ComboBoxParameterAttachment> modelAttachment;
    std::array<juce::TextButton, 2> nav;
    juce::Label title, status, hint, depthRoute, receiveMapping, absent;
    juce::Slider depth;
    ui::StationDial dialView;
    ui::PatchBay patch;
    int patchSeen = 0, mapSeen = 0;
    juce::uint32 flashUntil = 0;
};

juce::AudioProcessorEditor* WildbandProcessor::createEditor() { return new WildbandEditor (*this); }

} // namespace wildband

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new wildband::WildbandProcessor(); }

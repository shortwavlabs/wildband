// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// WILDBAND as a plugin (AU, VST3): docs/p1/PLUGIN-ARCHITECTURE.md. A thin juce::AudioProcessor around the same
// Instrument the standalone uses. The host owns the audio device, MIDI and state. An instrument: no audio input. No
// ROOM, no patch bay state. This binary declares no microphone use and contains no capture path.
//
// The radio receiver touches the network only after an explicit RECEIVE - the editor's button, or a MIDI control the
// user mapped to it - and only while the host processes in real time. RECEIVE is runtime state: off at construction,
// never saved or restored, revoked by RECEIVE off, state restore, destruction and PANIC. docs/p1/PLUGIN-RECEIVE.md
#include <juce_audio_processors/juce_audio_processors.h>

#include "BuildIdentity.h"
#include "Instrument.h"
#include "ReceiverControl.h"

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
        if (! on) cancelLocked();
    }
    bool receiving() const { const juce::ScopedLock sl (receiverLock); return control.receiving (0); }
    void panic()
    {
        const juce::ScopedLock sl (receiverLock);     // one step for the timer, which counts hushes under this lock
        instrument.radio.hush();        // silent from now on, until this PANIC's own revocation has stopped the radio (docs/p1/PANIC-FIX.md)
        instrument.panic = true;        // the engine silences itself on the next audio block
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
    /** The patch the engine plays: a copy. */
    Graph patch() const { const juce::ScopedLock sl (patchLock); return graph; }
    /** The editor's patch bay: the engine plays `g` from its next block, and the host is told there is something to save. */
    void setPatch (const Graph& g)
    {
        applyPatch (g);
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    }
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
        instrument.model.store (hostModel->getIndex(), std::memory_order_relaxed);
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
            instrument.panic = true;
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
        xml.setAttribute ("version", 3);       // 2: with the model. 3: with the three choices below. An older build ignores what it does not know
        xml.setAttribute ("model", hostModel->getIndex());
        xml.setAttribute ("dissolvePlace", instrument.dissolve.load());
        xml.setAttribute ("feedbackMode", instrument.decay.load());
        xml.setAttribute ("driftMode", instrument.drift.load());
        for (int i = 0; i < kNumParams; ++i) xml.setAttribute (juce::String (paramNames[i]).toLowerCase(), (double) hostParams[(size_t) i]->get());
        const auto m = mapping.current();
        xml.setAttribute ("receiveCc", m.cc);
        xml.setAttribute ("receiveNote", m.note);
        // optional attributes of version 3 (docs/p1/PLUGIN-UI.md): an older build ignores them
        xml.setAttribute ("patch", juce::String (savePatch (patch(), true)));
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
        const auto xml = getXmlFromBinary (data, size);
        const bool ours = xml != nullptr && xml->hasTagName ("WILDBAND");
        {
            const juce::ScopedLock sl (receiverLock);
            mapping.restore (ours ? xml->getIntAttribute ("receiveCc", -1) : -1, ours ? xml->getIntAttribute ("receiveNote", -1) : -1);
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
        // a state without them (saved before they existed) is the instrument as it was: the default patch, no MIDI map
        applyPatch (xml->hasAttribute ("patch") ? loadPatch (xml->getStringAttribute ("patch").toStdString()) : Graph::defaultPatch());
        restoreMidiMap (xml->getStringAttribute ("midiMap"));
    }

    /** A choice that is configuration, not a parameter (DISSOLVE's place, FEEDBACK's and DRIFT's modes): saved with the project, not automated. From the editor. */
    void choose (std::atomic<int>& choice, int value)
    {
        choice.store (value);
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    }
    juce::AudioParameterChoice& modelParameter() { return *hostModel; }
    Instrument instrument;      // public for the headless check

private:
    void applyPatch (const Graph& g)
    {
        const juce::ScopedLock sl (patchLock);       // one writer at a time for the plan's mailbox (the editor, a host's restore)
        graph = g;
        instrument.plans.publish (RoutingPlan::fromGraph (graph));
        ++patchEdits;
    }
    /** The instrument's controller and note map, as "c21=3 n60=14": controller or note number, then its target. */
    juce::String midiMapText() const
    {
        juce::StringArray words;
        for (int n = 0; n < 128; ++n)
        {
            if (const int t = instrument.ccMap[(size_t) n].load(); t >= 0) words.add ("c" + juce::String (n) + "=" + juce::String (t));
            if (const int t = instrument.noteMap[(size_t) n].load(); t >= 0) words.add ("n" + juce::String (n) + "=" + juce::String (t));
        }
        return words.joinIntoString (" ");
    }
    void restoreMidiMap (const juce::String& text)
    {
        instrument.learnTarget = -1;
        for (auto& c : instrument.ccMap) c = -1;
        for (auto& n : instrument.noteMap) n = -1;
        for (const auto& word : juce::StringArray::fromTokens (text, " ", ""))
        {
            const int number = word.substring (1).upToFirstOccurrenceOf ("=", false, false).getIntValue(), target = word.fromFirstOccurrenceOf ("=", false, false).getIntValue();
            if (number < 0 || number > 127 || target < 0 || target >= Instrument::kNumTargets || ! word.contains ("=")) continue;
            if (word.startsWithChar ('c')) instrument.ccMap[(size_t) number] = (int8_t) target;
            else if (word.startsWithChar ('n')) instrument.noteMap[(size_t) number] = (int8_t) target;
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
        const int cc = m.isController() ? m.getControllerNumber() : -1, value = cc >= 0 ? m.getControllerValue() : 0;
        const int previous = cc >= 0 ? std::exchange (lastCc[(size_t) cc], (juce::uint8) value) : 0;   // every controller, mapped or not
        if (cc == 120) { panicSeen = true; return true; }
        if (! offline && (cc >= 0 || m.isNoteOn()) && mapping.captureLearn (cc, m.isNoteOn() ? m.getNoteNumber() : -1))
        {
            if (cc >= 0) lastCc[(size_t) cc] = 127;     // the message that taught it does not also toggle it
            return true;
        }
        if (cc >= 0 && cc == mapping.cc())
        {
            if (! offline && value >= 64 && previous < 64) ++toggles;
            return true;
        }
        if (m.isNoteOn() && m.getNoteNumber() == mapping.note()) { if (! offline) ++toggles; return true; }
        if (m.isNoteOff() && m.getNoteNumber() == mapping.note()) return true;
        return false;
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

        // MIDI mapped to a station or to PREVIOUS / NEXT (Instrument::fire) moves TUNE; a learnt mapping is something to save
        if (const int steps = instrument.navSteps.exchange (0); steps != 0) tuneToStation (dial (hostParams[kTune]->get(), kNumStations).station + steps);
        if (const int slot = instrument.presetRequest.exchange (-1); slot >= 0) tuneToStation (slot);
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
        if (ReceiveRequests::applyTo (control, requests.take()))
        {
            instrument.panic = true;
            cancelLocked();
        }
        instrument.radio.unhush (hushes);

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
        if (! connected)
        {
            // RECEIVE was just granted, or the host has come back: connect at once to the station under TUNE. Not a
            // retune, so it buffers without tuner static.
            tuned = wanted = wantedNow;
            wantedSince = now;
            connected = true;
            instrument.radio.resume (stations[(size_t) tuned].url);
            return;
        }
        if (wantedNow != wanted) { wanted = wantedNow; wantedSince = now; }
        if (wanted != tuned && now - wantedSince > 250)    // TUNE moved to another station and rested: a deliberate retune, with static
        {
            tuned = wanted;
            instrument.radio.tune (stations[(size_t) tuned].url);
        }
    }

    // host threads / audio thread -> timer (atomics only)
    std::atomic<bool> prepared { false }, preparedOffline { false }, offlineNow { false };
    std::atomic<double> lastCallbackMs { -1.0 }, releasedAtMs { -1.0 };
    ReceiveRequests requests;                           // MIDI toggles and PANIC, published once per block (ReceiverControl.h)
    ReceiveMapping mapping;                             // the control mapped to RECEIVE, and LEARN (ReceiverControl.h)
    std::array<juce::uint8, 128> lastCc {};             // audio thread only: each controller's last value, so a new mapping never inherits another control's

    // receiver decision state: under receiverLock (never taken by the audio thread)
    juce::CriticalSection receiverLock;
    ReceiverControl control;
    bool connected = false;
    int wanted = -1, tuned = -1;
    juce::uint32 wantedSince = 0;

    // the patch: edited by the editor (message thread), replaced by a restore (any host thread), played by the engine
    juce::CriticalSection patchLock;                    // never taken by the audio thread
    Graph graph = Graph::defaultPatch();                // under patchLock; the instrument starts with the same plan
    std::atomic<int> patchEdits { 0 }, mapEdits { 0 };

    std::array<juce::AudioParameterFloat*, kNumParams> hostParams {};
    juce::AudioParameterChoice* hostModel = nullptr;
    std::array<std::atomic<float>, kNumParams> lastHost {};
    std::array<Station, kNumStations> stations;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WildbandProcessor)
};

// ---- temporary editor: RECEIVE, its MIDI mapping, PANIC and a status line. Not the instrument's design.
class WildbandEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit WildbandEditor (WildbandProcessor& p) : AudioProcessorEditor (p), owner (p)
    {
        receive.setButtonText ("RECEIVE");
        receive.setClickingTogglesState (true);
        receive.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffF59E0B));
        receive.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        receive.setTooltip ("Connect to the station under TUNE. Off whenever the plugin is opened, restored or panicked.");
        receive.onClick = [this] { owner.setReceive (receive.getToggleState()); };
        learn.setButtonText ("LEARN");
        learn.setTooltip ("Then press a button or move a control on your MIDI controller to make it toggle RECEIVE.");
        learn.onClick = [this] { owner.armReceiveLearn(); };
        panicButton.setButtonText ("PANIC");
        panicButton.onClick = [this] { owner.panic(); };
        for (int i = 0; i < kNumModels; ++i) models.addItem (juce::String (modelNames[i]).toUpperCase(), i + 1);
        models.setTooltip ("The resonator's model");
        modelAttachment = std::make_unique<juce::ComboBoxParameterAttachment> (owner.modelParameter(), models);
        auto offer = [this] (juce::ComboBox& box, const juce::String& what, const char* const* texts, int count, std::atomic<int>& choice, const juce::String& tip)
        {
            for (int i = 0; i < count; ++i) box.addItem (what + ": " + texts[i], i + 1);
            box.onChange = [this, &box, &choice] { owner.choose (choice, box.getSelectedId() - 1); };
            box.setTooltip (tip);
            addAndMakeVisible (box);
        };
        offer (places, "DISSOLVE", dissolveNames, kNumDissolves, owner.instrument.dissolve, "Where DISSOLVE is (PITCH = time, SHAPE = echo to cloud, DRIFT = spray, FEEDBACK = regeneration, TONE = damping)");
        offer (feedbackModes, "FEEDBACK", feedbackModeNames, kNumModes, owner.instrument.decay, "In the sympathetic strings: they ring about 10 s wherever FEEDBACK is, as upstream; or FEEDBACK damps them. The damping is on their output: the strings' own decay is as it was");
        offer (driftModes, "DRIFT", driftModeNames, kNumModes, owner.instrument.drift, "In the resonator: a position that stays; or a movement around a fixed position, DRIFT being how wide and how fast");
        for (auto* c : std::initializer_list<juce::Component*> { &receive, &learn, &panicButton, &status, &mapping, &note, &models })
            addAndMakeVisible (c);
        note.setText ("Temporary panel. The ten sliders are in the host's parameter view.\nBuild " WILDBAND_BUILD_COMMIT, juce::dontSendNotification);
        note.setColour (juce::Label::textColourId, juce::Colours::grey);
        setSize (460, 216);
        startTimerHz (10);
        timerCallback();
    }

private:
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0C0A09)); }
    void resized() override
    {
        auto area = getLocalBounds().reduced (12);
        auto row = area.removeFromTop (36);
        receive.setBounds (row.removeFromLeft (130));
        row.removeFromLeft (8);
        learn.setBounds (row.removeFromLeft (80));
        row.removeFromLeft (8);
        mapping.setBounds (row.removeFromLeft (120));
        panicButton.setBounds (row.removeFromRight (80));
        area.removeFromTop (10);
        auto line = area.removeFromTop (24);
        models.setBounds (line.removeFromRight (190));
        status.setBounds (line);
        area.removeFromTop (6);
        places.setBounds (area.removeFromTop (24));
        area.removeFromTop (6);
        line = area.removeFromTop (24);
        driftModes.setBounds (line.removeFromRight (180));
        line.removeFromRight (6);
        feedbackModes.setBounds (line);
        note.setBounds (area.removeFromTop (40));
    }
    void timerCallback() override
    {
        receive.setToggleState (owner.receiving(), juce::dontSendNotification);   // MIDI, restore and PANIC change it too
        places.setSelectedId (owner.instrument.dissolve.load() + 1, juce::dontSendNotification);      // and a restored state changes these
        feedbackModes.setSelectedId (owner.instrument.decay.load() + 1, juce::dontSendNotification);
        driftModes.setSelectedId (owner.instrument.drift.load() + 1, juce::dontSendNotification);
        status.setText (owner.receiverStatus(), juce::dontSendNotification);
        mapping.setText (owner.learningReceive() ? "move a control..." : owner.receiveMapping(), juce::dontSendNotification);
    }

    WildbandProcessor& owner;
    juce::TextButton receive, learn, panicButton;
    juce::Label status, mapping, note;
    juce::ComboBox models, places, feedbackModes, driftModes;
    std::unique_ptr<juce::ComboBoxParameterAttachment> modelAttachment;
};

juce::AudioProcessorEditor* WildbandProcessor::createEditor() { return new WildbandEditor (*this); }

} // namespace wildband

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new wildband::WildbandProcessor(); }

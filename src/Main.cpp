// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// WILDBAND P0 standalone app: audio callback, MIDI, placeholder performance UI and patch bay.
// The UI is deliberately plain (docs/UI-AND-BLENDER-DIRECTION.md: interaction first). `--measure=FILE` runs the
// CoreAudio timing sweep used for docs/p0/EVIDENCE-LOG.md and quits.
#include <juce_audio_utils/juce_audio_utils.h>

#include <csignal>
#include <unistd.h>

#include "AudioIO.h"
#include "BuildIdentity.h"
#include "Engine.h"
#include "Instrument.h"
#include "InstrumentUI.h"
#include "MicPermission.h"
#include "Radio.h"
#include "StandaloneReceiver.h"

#if WILDBAND_HAS_KNOB
 #include <BinaryData.h>
#endif

namespace
{
using namespace wildband;
using namespace wildband::ui;

bool roomAtStart = false;   // --room (test aid)
bool receiveAtStart = false; // --receive (test aid): RECEIVE on at start-up, for --measure, --log and --nav-test. An explicit grant by whoever launches it, never a setting
juce::String statusLogPath; // --log=FILE (test aid): one status line every 5 s
// Settings profile. This build keeps its settings in "WILDBAND-<profile>.settings", NOT in the "WILDBAND.settings" file
// the four earlier audition builds share, so playing with one can no longer change what another one starts with.
// --profile=NAME picks another profile (e.g. one per comparison). A new profile starts as a copy of the shared file.
// An audition build that must not touch the owner's working profile is built with its own name (-DWILDBAND_PROFILE=...).
#ifndef WILDBAND_PROFILE
 #define WILDBAND_PROFILE "integration"
#endif
juce::String settingsProfile = WILDBAND_PROFILE;
constexpr int kDefaultWidth = 1290, kMinWidth = 1130;      // A68: with DRIFT's ten inputs, a socket's reach as accepted with 35 (13.7 px default, 11.9 at the smallest); A69, LOOP's PLAY, 46 inputs: 13.76 and 12.02
constexpr int kDefaultHeight = 1198 + ui::PatchBay::extraHeight(), kMinHeight = 1158 + ui::PatchBay::extraHeight(), kMaxHeight = 1272 + ui::PatchBay::extraHeight();     // A72: and the field's wrapped lines. Of the window's content (LOOP's editor: LE-D1; the mixer, 84 more; UI-12's row, 28; DRIFT's row, 72: A69)
bool navTest = false;       // --nav-test (test aid): NEXT at 12 s, five quick NEXTs at 22 s, PREVIOUS at 32 s
bool switchTest = false;    // --switch-test (test aid): move the output to the built-in speakers and back while playing


// ---------------------------------------------------------------------------------------------------------------------
class MainComponent final : public juce::Component, private juce::Timer
{
public:
    MainComponent (const juce::String& measureFile, bool muted, int station, const juce::String& output) : measurePath (measureFile), transient (muted || measureFile.isNotEmpty())
    {
        outputOverride = output.startsWith ("snapshot:") ? juce::String() : output;
        snapshotPath = output.startsWith ("snapshot:") ? output.fromFirstOccurrenceOf (":", false, false) : juce::String();
        juce::PropertiesFile::Options options;
        options.applicationName = "WILDBAND-" + settingsProfile;
        options.filenameSuffix = "settings";
        options.osxLibrarySubFolder = "Application Support";
        {
            const auto mine = options.getDefaultFile(), working = mine.getSiblingFile ("WILDBAND-integration.settings"), shared = mine.getSiblingFile ("WILDBAND.settings");
            if (! mine.existsAsFile() && working.existsAsFile()) working.copyFileTo (mine);       // first run: start from the owner's existing setup; those files themselves are never written
            else if (! mine.existsAsFile() && shared.existsAsFile()) shared.copyFileTo (mine);
        }
        settings.setStorageParameters (options);
        setLookAndFeel (&look);
       #if WILDBAND_HAS_KNOB
        look.knobStrip = juce::ImageCache::getFromMemory (BinaryData::knob_png, BinaryData::knob_pngSize);
       #endif

        loadSettings();
        if (transient) instrument.params[kLevel] = 0.0f;      // --mute / --measure: everything runs, nothing is heard
        if (station >= 0 && station < kNumStations)           // --station=N (test aid): start on slot N
        {
            instrument.params[kTune] = dialCentre (station, kNumStations);
            wanted = tuned = station;
            receiver.select (stations[(size_t) tuned].url);
            urlEditor.setText (stations[(size_t) tuned].url, false);
        }
        if (receiveAtStart) receiver.setReceive (true);
        for (int i = 0; i < kNumParams; ++i)
        {
            auto& s = knobs[(size_t) i];
            s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setRange (0.0, 1.0);
            s.setDoubleClickReturnValue (true, i == kTune ? (double) dialCentre (0, kNumStations) : (double) paramDefaults[i]);
            s.setValue (instrument.params[(size_t) i].load(), juce::dontSendNotification);
            s.onValueChange = [this, i] { instrument.params[(size_t) i] = (float) knobs[(size_t) i].getValue(); };
            s.onDragStart = [this, i] { if (learn.getToggleState()) instrument.learnTarget = i; };
            s.setTitle (paramNames[i]);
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
            modes[(size_t) m].setColour (juce::TextButton::buttonOnColourId, kOrange);
            modes[(size_t) m].setColour (juce::TextButton::textColourOnId, kBack);
            modes[(size_t) m].onClick = [this, m] { if (modes[(size_t) m].getToggleState()) instrument.mode = m; };
            modes[(size_t) m].setComponentID (kVoiceModeIDs[m]);
            modes[(size_t) m].setTooltip (kVoiceModeTips[m]);
            addAndMakeVisible (modes[(size_t) m]);
        }
        modes[0].setToggleState (true, juce::dontSendNotification);
        voiceMode.setComponentID ("voiceMode");
        voiceMode.setText ("VOICE MODE", juce::dontSendNotification);
        voiceMode.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        voiceMode.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (voiceMode);
        voice.edit = [this] (std::function<void (PatchState&)> change) { edit (std::move (change)); };      // UI-12 (A56)
        for (int i = 0; i < 3; ++i) voice.values[(size_t) i].onDragStart = [this, i] { if (learn.getToggleState()) instrument.learnTarget = Instrument::kPatchTarget + i; };      // A72
        addAndMakeVisible (voice);

        roomButton.setButtonText ("MIC (microphone)");
        // ROOM (docs/p1/ROOM.md, RM-17): the filter, delay and reverb after the voice; not the microphone above
        for (int i = 0; i < kNumSpaceParams; ++i)
        {
            auto& k = room.knobs[(size_t) i];
            k.setRange (0.0, 1.0);
            k.setDoubleClickReturnValue (true, (double) spaceParamDefaults[i]);
            k.setValue (instrument.space[(size_t) i].load(), juce::dontSendNotification);
            k.onValueChange = [this, i] { instrument.space[(size_t) i] = (float) room.knobs[(size_t) i].getValue(); settingsDirty = true; };
            k.onDragStart = [this, i] { if (learn.getToggleState()) instrument.learnTarget = Instrument::kSpaceTarget + i; };
        }
        room.on.onClick = [this] { const int on = room.on.getToggleState() ? 1 : 0; edit ([on] (PatchState& s) { s.spaceOn = { on, on, on }; }); room.repaint(); };   // the patch's (step 2c, A53)
        room.clear.onClick = [this]
        {
            if (learn.getToggleState()) { instrument.learnTarget = Instrument::kSpaceClearTarget; return flash ("Now press the button, pad or key on your controller for this."); }
            instrument.spaceClear.fetch_add (1);
        };
        for (size_t k = 0; k < 3; ++k)      // FILTER, DELAY, REVERB, each on its own (UI-12 e)
            room.parts[k].onClick = [this, k] { const int on = room.parts[k].getToggleState() ? 1 : 0; edit ([k, on] (PatchState& s) { s.spaceOn[k] = on; }); };
        // KORUPT (docs/p1/KORUPT.md, KR-12): the same panel as the plug-ins', bound to the instrument. ORIGINAL is never saved
        for (int i = 0; i < kNumKoruptParams; ++i)
        {
            auto& k = korupt.knobs[(size_t) i];
            k.setRange (0.0, 1.0);
            k.setDoubleClickReturnValue (true, (double) koruptParamDefaults[i]);
            k.setValue (instrument.korupt[(size_t) i].load(), juce::dontSendNotification);
            k.onValueChange = [this, i] { instrument.korupt[(size_t) i] = (float) korupt.knobs[(size_t) i].getValue(); settingsDirty = true; };
            k.onDragStart = [this, i] { if (learn.getToggleState()) instrument.learnTarget = Instrument::kKoruptTarget + i; };
        }
        korupt.on.onClick = [this] { instrument.koruptOn = korupt.on.getToggleState() ? 1 : 0; settingsDirty = true; korupt.repaint(); };
        korupt.original.onClick = [this] { instrument.koruptOriginal = korupt.original.getToggleState(); };
        for (int i = 0; i < kNumKoruptChoices; ++i)
            korupt.choices[(size_t) i].onChange = [this, i] { instrument.koruptChoices[(size_t) i] = korupt.choices[(size_t) i].getSelectedId() - 1; settingsDirty = true; };
        korupt.show (instrument);
        // LOOP (docs/p1/LOOP.md, LI-07): the same panel as the plug-ins', bound to the instrument. An action is a press, or in
        // MIDI LEARN it is armed instead; nothing of LOOP but its five knobs is ever saved
        for (int i = 0; i < kNumLoopParams; ++i)
        {
            auto& k = loop.knobs[(size_t) i];
            k.setRange (0.0, 1.0);
            k.setDoubleClickReturnValue (true, (double) loopParamDefaults[i]);
            k.setValue (instrument.loopKnobs[(size_t) i].load(), juce::dontSendNotification);
            k.onValueChange = [this, i] { instrument.loopKnobs[(size_t) i] = (float) loop.knobs[(size_t) i].getValue(); settingsDirty = true; };
            k.onDragStart = [this, i] { if (learn.getToggleState()) instrument.learnTarget = Instrument::kLoopTarget + i; };
        }
        loop.onOverdub = [this] (bool on)
        {
            if (learn.getToggleState()) { instrument.learnTarget = Instrument::kOverdubTarget; loop.show (instrument); return flash ("Now press the button or move a control on your controller for this."); }
            instrument.loopOverdub = on ? 1 : 0;
            settingsDirty = true;
        };
        loop.onAction = [this] (int a)
        {
            if (learn.getToggleState()) { instrument.learnTarget = Instrument::kLoopActionTarget + a; return flash ("Now press the button or pad on your controller for this."); }
            instrument.loopActions[(size_t) a].fetch_add (1);
        };
        // the mixer (docs/p2/ROUTING.md, section 5): the same panel as the plug-ins', bound to the instrument; MUTE in MIDI
        // LEARN is armed instead (and left as it was)
        for (int i = 0; i < 2 * kNumChannels; ++i)
        {
            auto& k = mixer.knobs[(size_t) i];
            k.setRange (0.0, 1.0);
            k.setDoubleClickReturnValue (true, (double) mixerParamDefaults[i]);
            k.setValue (instrument.mixer[(size_t) i].load(), juce::dontSendNotification);
            k.onValueChange = [this, i] { instrument.mixer[(size_t) i] = (float) mixer.knobs[(size_t) i].getValue(); settingsDirty = true; };
            k.onDragStart = [this, i] { if (learn.getToggleState()) instrument.learnTarget = Instrument::kMixerTarget + i; };
        }
        mixer.onMute = [this] (int ch)
        {
            auto& m = instrument.mixer[(size_t) (kMixMute1 + ch)];
            if (learn.getToggleState())
            {
                mixer.showMute (ch, m.load() >= 0.5f);
                instrument.learnTarget = Instrument::kMixerTarget + (int) kMixMute1 + ch;
                return flash ("Now press the button or move a control on your controller for this.");
            }
            m = mixer.mutes[(size_t) ch].getToggleState() ? 1.0f : 0.0f;
            settingsDirty = true;
        };
        for (int ch = 0; ch < kNumChannels; ++ch) mixer.showMute (ch, instrument.mixer[(size_t) (kMixMute1 + ch)].load() >= 0.5f);      // as loaded
        // DRIFT's eight (A69): the plug-ins' panel, bound to the instrument
        for (int i = 0; i < kNumDriftParams; ++i)
        {
            auto& k = drift.knobs[(size_t) i];
            k.setValue (instrument.driftKnobs[(size_t) i].load(), juce::dontSendNotification);
            k.onValueChange = [this, i] { instrument.driftKnobs[(size_t) i] = (float) drift.knobs[(size_t) i].getValue(); settingsDirty = true; };
            k.onDragStart = [this, i] { if (learn.getToggleState()) instrument.learnTarget = Instrument::kDriftTarget + i; };
        }
        roomButton.onClick = [this] { setRoom (roomButton.getToggleState()); };
        learn.setButtonText ("MIDI LEARN");
        learn.onClick = [this] { if (! learn.getToggleState()) instrument.learnTarget = -1; };
        audioButton.setButtonText ("AUDIO...");
        audioButton.onClick = [this] { showAudioSettings(); };
        for (int i = 0; i < kNumModels; ++i) models.addItem (juce::String (modelNames[i]).toUpperCase(), i + 1);      // (names provisional)
        models.setTooltip (kModelTip);
        modelLearn.action = [this] { if (learn.getToggleState()) { instrument.learnTarget = Instrument::kModelTarget; flash ("Now move a control on your controller for MODEL."); } };      // A72
        models.addMouseListener (&modelLearn, true);
        models.setSelectedId (instrument.model.load() + 1, juce::dontSendNotification);
        models.onChange = [this] { instrument.model = models.getSelectedId() - 1; settingsDirty = true; };
        addAndMakeVisible (models);
        auto offer = [this] (juce::ComboBox& box, const juce::String& what, const char* const* texts, int count, std::atomic<int>& value, const juce::String& tip)      // temporary controls (docs/p1/RINGS-R8.md)
        {
            for (int k = 0; k < count; ++k) box.addItem (what + ": " + texts[k], k + 1);
            box.setSelectedId (value.load() + 1, juce::dontSendNotification);
            box.onChange = [this, &box, &value] { value = box.getSelectedId() - 1; settingsDirty = true; };
            box.setTooltip (tip);
            addAndMakeVisible (box);
        };
        offer (feedbackModes, "FEEDBACK", feedbackModeNames, kNumModes, instrument.decay, "In the sympathetic strings: they ring about 10 s wherever FEEDBACK is, as upstream; or FEEDBACK damps them. The damping is on their output: the strings' own decay is as it was");
        offer (driftModes, "DRIFT", driftModeNames, kNumModes, instrument.drift, "In the resonator: a position that stays; or a movement around a fixed position, DRIFT being how wide and how fast");
        panicButton.setButtonText ("PANIC");
        panicButton.setTooltip ("Silences everything at once and turns RECEIVE off: the radio until RECEIVE, LOCAL until LOCAL is pressed, MIC until it is turned on again. ROOM stays on, emptied");
        panicButton.onClick = [this] { panic(); };
        localButton.setButtonText ("LOCAL");
        localButton.setTooltip ("Restarts LOCAL after PANIC, from the beginning. PANIC holds it until then; nothing else restarts it");
        localButton.onClick = [this] { instrument.restartLocal(); };
        for (int i = 0; i < 2; ++i)
        {
            nav[(size_t) i].setTooltip (i == 0 ? "Previous station" : "Next station");
            nav[(size_t) i].onClick = [this, i] { navigate (Instrument::kActionPrev + i, ((tuned + (i == 0 ? -1 : 1)) % kNumStations + kNumStations) % kNumStations); };
            addAndMakeVisible (nav[(size_t) i]);
        }
        dialView.onPick = [this] (int slot) { navigate (Instrument::kActionPreset + slot, slot); };
        receiveButton.setButtonText ("RECEIVE");      // docs/p1/STANDALONE-RECEIVE.md: as in the plug-ins
        receiveButton.setClickingTogglesState (true);
        receiveButton.setColour (juce::TextButton::buttonOnColourId, kOrange);
        receiveButton.setColour (juce::TextButton::textColourOnId, kBack);
        receiveButton.setTooltip ("Connect to the selected station. Off whenever WILDBAND opens and after PANIC; never saved. Choosing a station never connects by itself");
        receiveButton.onClick = [this] { receiver.setReceive (receiveButton.getToggleState()); };
        receiveLearn.setButtonText ("LEARN");
        receiveLearn.setTooltip ("Then press a button or move a control on your MIDI controller to make it toggle RECEIVE");
        receiveLearn.onClick = [this] { receiver.armLearn(); };
        receiveMapping.setFont (juce::FontOptions (12.0f));
        setUrl.setButtonText ("SET");
        setUrl.onClick = [this] { applyUrl(); };
        urlEditor.onReturnKey = [this] { applyUrl(); };
        urlEditor.setTextToShowWhenEmpty ("stream address (http/https, MP3 or AAC)", kText.withAlpha (0.4f));
        for (auto* c : std::initializer_list<juce::Component*> { &roomButton, &learn, &audioButton, &panicButton, &localButton, &receiveButton, &receiveLearn, &receiveMapping, &setUrl, &urlEditor, &dialView, &status, &hint, &patch, &title, &loop, &korupt, &room, &mixer, &drift })
            addAndMakeVisible (c);
        title.setText ("WILDBAND  P0", juce::dontSendNotification);
        title.setTooltip ("Build " WILDBAND_BUILD_COMMIT "\nSettings profile: " + settingsProfile + "  (WILDBAND-" + settingsProfile + ".settings)");
        title.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        title.setColour (juce::Label::textColourId, kOrange);
        status.setFont (juce::FontOptions (13.0f));
        hint.setFont (juce::FontOptions (12.0f));
        hint.setColour (juce::Label::textColourId, kText.withAlpha (0.7f));

        patch.valueOf = [this] (int port)
        {
            const float couple = instrument.params[kCouple].load();
            switch (port)
            {
                case kRadioAudioOut:     return instrument.radio.state() == Radio::State::Playing ? 0.3f + 0.7f * instrument.engine.meterRadioLevel.load() : 0.0f;
                case kLocalAudioOut:     return 0.5f;
                case kRadioLevelOut:     return couple * instrument.engine.meterRadioLevel.load();
                case kRadioActivityOut:  return couple * instrument.engine.meterRadioActivity.load();
                case kRoomLevelOut:      return couple * instrument.roomLevel.load();
                case kRoomActivityOut:   return couple * instrument.roomActivity.load();
                case kRoomBrightnessOut: return couple * instrument.roomBrightness.load();
                default:                 return 0.0f;
            }
        };
        patch.onChange = [this] { edit ([g = patch.graph] (PatchState& s) { s.graph = g; }); };      // the field's cables, the rest as played (step 2c, A53)
        patch.onSelect = [this] { showDepthFor (patch.selected); };

        depth.setSliderStyle (juce::Slider::LinearHorizontal);
        depth.setRange (-100.0, 100.0, 1.0);
        depth.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 22);
        depth.setTextValueSuffix (" %");
        depth.setDoubleClickReturnValue (true, 0.0);          // centre: no influence
        depth.getProperties().set ("bipolar", true);
        depth.setTitle ("DEPTH");
        depth.setTooltip ("How strongly, and which way, the selected cable acts. Double-click for 0; +100 is the original behaviour.");
        depth.onValueChange = [this]
        {
            const int to = patch.selected, from = patch.selectedFrom;      // the selected cable: an input may take several (D2, A66)
            if (from < 0 || ! patch.graph.contains (from, to)) return;
            patch.graph.setDepth (from, to, (float) depth.getValue() / 100.0f);      // validated and clamped by Graph
            patch.onChange();
            patch.repaint();
        };
        addChildComponent (depth);
        addChildComponent (depthRoute);
        depthRoute.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        depthRoute.setJustificationType (juce::Justification::centredRight);
        patch.onMessage = [this] (const juce::String& m) { flash (m); };
        patch.instrument = &instrument;
        instrument.cables.publish (held);      // as loaded
        patch.graph = playedOf (heldNow()).graph;
        // the patch field's three commands and DISSOLVE's two switches, as in the plug-ins (step 2c, A53)
        for (auto [button, id, text, tip] : { std::tuple<juce::TextButton*, const char*, const char*, const char*> {
                  &clearButton, "clear", "CLEAR", "Clear all cables: an empty patch, silent after the routing's 5 ms fade" },
                { &newButton, "new", "NEW", "A new patch: LOCAL through the resonator to the master. It needs neither RECEIVE nor MIC" },
                { &wildbandButton, "wildband", "WILDBAND", "The factory patch: the instrument as it was before cables, now as cables" },
                { &dissolveA, "dissolveA", "DISSOLVE A", "DISSOLVE A on, or bypassed, wherever it is cabled. A setting of the patch" },
                { &dissolveB, "dissolveB", "DISSOLVE B", "DISSOLVE B on, or bypassed, wherever it is cabled. A setting of the patch" } })
        {
            button->setComponentID (id);
            button->setButtonText (text);
            button->setTooltip (tip);
            addAndMakeVisible (button);
        }
        clearButton.onClick = [this] { load (Factory::Clear); };
        newButton.onClick = [this] { load (Factory::New); };
        wildbandButton.onClick = [this] { load (Factory::Wildband); };
        for (auto* b : { &dissolveA, &dissolveB })
        {
            b->setClickingTogglesState (true);
            b->setColour (juce::TextButton::buttonOnColourId, kOrange);
            b->setColour (juce::TextButton::textColourOnId, kBack);
        }
        dissolveA.onClick = [this] { const int on = dissolveA.getToggleState() ? 1 : 0; edit ([on] (PatchState& s) { s.dissolveA = on; }); };
        dissolveB.onClick = [this] { const int on = dissolveB.getToggleState() ? 1 : 0; edit ([on] (PatchState& s) { s.dissolveB = on; }); };
        showSwitches();

        openMidiInputs();
        midiList = juce::MidiDeviceListConnection::make ([this] { openMidiInputs(); });

        setSize (kDefaultWidth, kDefaultHeight);
        startTimerHz (30);
    }

    void openAudio()
    {
        // Output only, always. This app declares no microphone use, so macOS never asks on its behalf; any input left
        // in a saved setup is dropped anyway.
        auto saved = settings.getUserSettings()->getXmlValue ("audio");
        if (saved != nullptr) { saved->removeAttribute ("audioInputDeviceName"); saved->removeAttribute ("audioDeviceInChans"); }
        juce::AudioDeviceManager::AudioDeviceSetup preferred;
        preferred.outputDeviceName = outputOverride;
        devices.initialise (0, 2, outputOverride.isEmpty() ? saved.get() : nullptr, true, {}, outputOverride.isEmpty() ? nullptr : &preferred);
        devices.addAudioCallback (&instrument);
        if (measurePath.isNotEmpty()) beginMeasure();
    }

    ~MainComponent() override
    {
        stopTimer();
        saveSettings();
        stopRoomHelper();
        devices.removeAudioCallback (&instrument);
        devices.removeMidiInputDeviceCallback ({}, &receiver);
        devices.closeAudioDevice();
        setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& g) override { g.fillAll (kBack); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (12);
        auto top = area.removeFromTop (30);
        title.setBounds (top.removeFromLeft (170));
        panicButton.setBounds (top.removeFromRight (70));
        top.removeFromRight (6);
        localButton.setBounds (top.removeFromRight (60));
        top.removeFromRight (6);
        audioButton.setBounds (top.removeFromRight (80));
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
        auto urlRow = area.removeFromTop (26);
        receiveButton.setBounds (urlRow.removeFromLeft (110));
        urlRow.removeFromLeft (6);
        receiveLearn.setBounds (urlRow.removeFromLeft (64));
        urlRow.removeFromLeft (6);
        receiveMapping.setBounds (urlRow.removeFromLeft (150));
        setUrl.setBounds (urlRow.removeFromRight (60));
        urlRow.removeFromRight (6);
        urlEditor.setBounds (urlRow);

        area.removeFromTop (8);
        auto buttons = area.removeFromTop (28);
        voiceMode.setBounds (buttons.removeFromLeft (90));
        buttons.removeFromLeft (6);
        for (auto& m : modes) { m.setBounds (buttons.removeFromLeft (110)); buttons.removeFromLeft (4); }
        buttons.removeFromLeft (20);
        roomButton.setBounds (buttons.removeFromLeft (165));
        learn.setBounds (buttons.removeFromLeft (115));
        area.removeFromTop (4);
        voice.setBounds (area.removeFromTop (24));      // UI-12's row (A56)

        area.removeFromTop (8);
        loop.setBounds (area.removeFromTop (LoopPanel::kHeight));      // LOOP before KORUPT, as in the signal (LD3)
        area.removeFromTop (8);
        korupt.setBounds (area.removeFromTop (KoruptPanel::kHeight));
        area.removeFromTop (8);
        room.setBounds (area.removeFromTop (110));
        area.removeFromTop (8);
        mixer.setBounds (area.removeFromTop (MixerPanel::kHeight));
        area.removeFromTop (8);
        drift.setBounds (area.removeFromTop (DriftPanel::kHeight));      // A69: DRIFT's eight, a row of their own

        area.removeFromTop (6);
        auto line = area.removeFromTop (26);            // the hint, or the DEPTH strip in its place while a cable is selected: a row of its own, beside the cables
        for (auto* b : { &wildbandButton, &newButton, &clearButton }) { b->setBounds (line.removeFromRight (90).reduced (2, 1)); }
        line.removeFromRight (6);
        hint.setBounds (line);
        depthRoute.setBounds (line.removeFromLeft (250));
        depth.setBounds (line.reduced (4, 0));

        area.removeFromTop (8);
        patch.setBounds (area);
    }

private:
    // ---- periodic UI work: follow MIDI, drive the tuner, show state. Nothing here touches the audio thread.
    void timerCallback() override
    {
        if (instrument.panicPending.exchange (false)) panic();      // CC 120, on the MIDI thread: before any station request
        localButton.setEnabled (instrument.localHeld());
        pollRoom();
        if (++ticks == 4 && snapshotPath.isNotEmpty())   // --snapshot=FILE (test aid): draw the UI to a PNG and quit; audio is never opened
        {
            juce::FileOutputStream out { juce::File (snapshotPath) };
            out.setPosition (0);
            out.truncate();
            juce::PNGImageFormat().writeImageToStream (createComponentSnapshot (getLocalBounds(), true, 2.0f), out);
            patch.graph.setDepth (patch.graph.cableInto (kResFeedbackIn), kResFeedbackIn, -0.35f);   // and once more with a cable selected and inverted
            patch.graph.setDepth (patch.graph.cableInto (kResDriftIn), kResDriftIn, 0.5f);
            patch.select (kResFeedbackIn);
            juce::FileOutputStream out3 { juce::File (snapshotPath).getSiblingFile (juce::File (snapshotPath).getFileNameWithoutExtension() + "-depth.png") };
            out3.setPosition (0);
            out3.truncate();
            juce::PNGImageFormat().writeImageToStream (createComponentSnapshot (getLocalBounds(), true, 2.0f), out3);
            AudioSettings dialog (*this);                    // and the audio settings dialog, beside it
            dialog.setLookAndFeel (&look);
            juce::FileOutputStream out2 { juce::File (snapshotPath).getSiblingFile (juce::File (snapshotPath).getFileNameWithoutExtension() + "-audio.png") };
            out2.setPosition (0);
            out2.truncate();
            juce::PNGImageFormat().writeImageToStream (dialog.createComponentSnapshot (dialog.getLocalBounds(), true, 2.0f), out2);
            dialog.setLookAndFeel (nullptr);
            juce::JUCEApplication::quit();
            return;
        }
        if (ticks == 8) openAudio();            // a quarter of a second after the window appears
        if (ticks == 150 && roomAtStart) { roomButton.setToggleState (true, juce::dontSendNotification); setRoom (true); }   // --room (test aid): press ROOM after 5 s
        if (roomAtStart && measurePath.isEmpty() && statusLogPath.isEmpty() && instrument.roomEnabled.load() && roomListeningSince != 0 && juce::Time::getMillisecondCounter() - roomListeningSince > 10000)
        {
            roomAtStart = false;                                                 // ...and switch it off again 10 s after it starts listening
            roomButton.setToggleState (false, juce::dontSendNotification);
            setRoom (false);
            roomMessage = "MIC switched off by the --room test.";
        }

        for (int i = 0; i < kNumParams; ++i)
        {
            auto& s = knobs[(size_t) i];
            const float v = instrument.params[(size_t) i].load();
            if (! s.isMouseButtonDown() && std::abs ((float) s.getValue() - v) > 1.0e-4f) { s.setValue (v, juce::dontSendNotification); settingsDirty = true; }
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == i) cc = n;
            const bool waiting = instrument.learnTarget.load() == i;
            waiting ? (void) s.getProperties().set ("learn", true) : (void) s.getProperties().remove ("learn");
            names[(size_t) i].setText (juce::String (paramNames[i]) + (i == kTune ? "" : "\n") + (waiting ? " move a control" : cc >= 0 ? " cc " + juce::String (cc) : ""), juce::dontSendNotification);
        }

        for (int i = 0; i < kNumSpaceParams; ++i)      // ROOM's nine: MIDI moves them too
        {
            auto& k = room.knobs[(size_t) i];
            const float v = instrument.space[(size_t) i].load();
            if (! k.isMouseButtonDown() && std::abs ((float) k.getValue() - v) > 1.0e-4f) { k.setValue (v, juce::dontSendNotification); settingsDirty = true; }
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == Instrument::kSpaceTarget + i) cc = n;
            room.label (i, cc, instrument.learnTarget.load() == Instrument::kSpaceTarget + i);
        }
        for (int i = 0; i < kNumKoruptParams; ++i)      // KORUPT's five: MIDI moves them too
        {
            auto& k = korupt.knobs[(size_t) i];
            const float v = instrument.korupt[(size_t) i].load();
            if (! k.isMouseButtonDown() && std::abs ((float) k.getValue() - v) > 1.0e-4f) { k.setValue (v, juce::dontSendNotification); settingsDirty = true; }
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == Instrument::kKoruptTarget + i) cc = n;
            korupt.label (i, cc, instrument.learnTarget.load() == Instrument::kKoruptTarget + i);
        }
        korupt.show (instrument);      // settings, and PANIC (ORIGINAL), change it
        showSwitches();
        for (int i = 0; i < kNumLoopParams; ++i)      // LOOP's five: MIDI moves them too
        {
            auto& k = loop.knobs[(size_t) i];
            const float v = instrument.loopKnobs[(size_t) i].load();
            if (! k.isMouseButtonDown() && std::abs ((float) k.getValue() - v) > 1.0e-4f) { k.setValue (v, juce::dontSendNotification); settingsDirty = true; }
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == Instrument::kLoopTarget + i) cc = n;
            loop.label (i, cc, instrument.learnTarget.load() == Instrument::kLoopTarget + i);
        }
        for (int a = 0; a < kNumLoopActions; ++a)
        {
            const int target = Instrument::kLoopActionTarget + a;
            int cc = -1, note = -1;
            for (int n = 0; n < 128; ++n) { if (instrument.ccMap[(size_t) n].load() == target) cc = n; if (instrument.noteMap[(size_t) n].load() == target) note = n; }
            loop.labelAction (a, cc, note, instrument.learnTarget.load() == target);
        }
        loop.show (instrument);
        for (int i = 0; i < kNumMixerParams; ++i)      // the mixer's twelve: MIDI moves them too
        {
            const int target = Instrument::kMixerTarget + i;
            const float v = instrument.mixer[(size_t) i].load();
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == target) cc = n;
            const bool waiting = instrument.learnTarget.load() == target;
            if (i < kMixMute1)
            {
                auto& k = mixer.knobs[(size_t) i];
                if (! k.isMouseButtonDown() && std::abs ((float) k.getValue() - v) > 1.0e-4f) { k.setValue (v, juce::dontSendNotification); settingsDirty = true; }
                mixer.label (i, cc, waiting);
            }
            else
            {
                if (mixer.mutes[(size_t) (i - kMixMute1)].getToggleState() != (v >= 0.5f)) settingsDirty = true;
                mixer.showMute (i - kMixMute1, v >= 0.5f);
                mixer.labelMute (i - kMixMute1, cc, waiting);
            }
        }
        mixer.show (instrument);
        for (int i = 0; i < kNumDriftParams; ++i)      // DRIFT's eight: MIDI moves them too
        {
            const int target = Instrument::kDriftTarget + i;
            const float v = instrument.driftKnobs[(size_t) i].load();
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == target) cc = n;
            auto& k = drift.knobs[(size_t) i];
            if (! k.isMouseButtonDown() && std::abs ((float) k.getValue() - v) > 1.0e-4f) { k.setValue (v, juce::dontSendNotification); settingsDirty = true; }
            drift.label (i, cc, instrument.learnTarget.load() == target);
        }
        {   // A72's six: MODEL and OVERDUB a controller moved, shown and saved; the patch's three written into the patch; the labels
            auto mapped = [this] (int target, bool notes) { int n = -1; for (int k = 0; k < 128; ++k) if ((notes ? instrument.noteMap : instrument.ccMap)[(size_t) k].load() == target) n = k; return n; };
            auto waiting = [this] (int target) { return instrument.learnTarget.load() == target; };
            if (const int m = instrument.model.load(); models.getSelectedId() != m + 1) { models.setSelectedId (m + 1, juce::dontSendNotification); settingsDirty = true; }
            if (const int o = instrument.loopOverdub.load(); o != overdubSeen) { overdubSeen = o; settingsDirty = true; }
            for (size_t i = 0; i < 3; ++i)
                if (const float v = instrument.patchMoves[i].exchange (-1.0f); v >= 0.0f)
                    edit ([i, v] (PatchState& st) { (i == 0 ? st.wetA : i == 1 ? st.wetB : st.voiceLevel) = v; });
            room.labelClear (mapped (Instrument::kSpaceClearTarget, false), mapped (Instrument::kSpaceClearTarget, true), waiting (Instrument::kSpaceClearTarget));
            loop.labelOverdub (mapped (Instrument::kOverdubTarget, false), waiting (Instrument::kOverdubTarget));
            for (int i = 0; i < 3; ++i) voice.label (i, mapped (Instrument::kPatchTarget + i, false), waiting (Instrument::kPatchTarget + i));
            const auto m = learnt (mapped (Instrument::kModelTarget, false), -1, waiting (Instrument::kModelTarget));
            models.setTooltip (juce::String (kModelTip) + " MIDI:" + (m.isEmpty() ? juce::String (" none (MIDI LEARN, then press here)") : m));
        }

        // TUNE: the knob lands in a station's arc; once it has rested there for a moment, that station is fetched.
        const auto d = dial (instrument.params[kTune].load(), kNumStations);
        const auto now = juce::Time::getMillisecondCounter();
        if (d.station != wanted) { wanted = d.station; wantedSince = now; }
        if (wanted != tuned && now - wantedSince > 250) { tuned = wanted; receiver.select (stations[(size_t) tuned].url); urlEditor.setText (stations[(size_t) tuned].url, false); settingsDirty = true; }

        // PREVIOUS / NEXT / presets from MIDI (the buttons and the dial strip call selectStation directly)
        if (const int steps = instrument.navSteps.exchange (0); steps != 0) selectStation (((tuned + steps) % kNumStations + kNumStations) % kNumStations);
        if (const int slot = instrument.presetRequest.exchange (-1); slot >= 0) selectStation (slot);
        if (const int steps = instrument.takeRadioSteps(); steps != 0) selectStation (((tuned + steps) % kNumStations + kNumStations) % kNumStations, true);      // and from NEXT's and PREV's cables (A74)
        receiver.step (instrument.sampleRate.load() > 0.0);      // RECEIVE: MIDI presses and PANIC, then connect or not (never without RECEIVE)
        const bool receiving = receiver.receiving();
        receiveButton.setToggleState (receiving, juce::dontSendNotification);       // MIDI and PANIC change it too
        receiveMapping.setText (receiver.learning() ? "move a control..." : "RECEIVE: " + receiver.mappingText(), juce::dontSendNotification);
        if (receiver.mappingText() != savedMapping) { savedMapping = receiver.mappingText(); settingsDirty = true; }
        for (int i = 0; i < 2; ++i)
        {
            const int target = Instrument::kActionPrev + i;
            int cc = -1, note = -1;
            for (int n = 0; n < 128; ++n) { if (instrument.ccMap[(size_t) n].load() == target) cc = n; if (instrument.noteMap[(size_t) n].load() == target) note = n; }
            nav[(size_t) i].setButtonText (juce::String (i == 0 ? "<" : ">") + (instrument.learnTarget.load() == target ? " ?" : cc >= 0 ? " cc" + juce::String (cc) : note >= 0 ? " n" + juce::String (note) : ""));
        }

        const auto state = instrument.radio.state();
        dialView.stations = stations;
        dialView.tune = instrument.params[kTune].load();
        dialView.tuned = tuned;
        dialView.state = state;
        dialView.repaint();
        patch.repaint();

        juce::String text = juce::String (! receiving ? "RECEIVE OFF" : wanted != tuned ? "TUNING" : Radio::name (state)) + "  " + stations[(size_t) (wanted != tuned ? wanted : tuned)].name;
        if (instrument.engine.meterStatic.load() > 0.01f) text << "  |  static (synthesized)";
        if (state == Radio::State::Playing || state == Radio::State::Buffering) text << "  |  " << instrument.radio.detail().upToFirstOccurrenceOf (" - ", false, false) << "  |  buffer " << juce::String (instrument.radio.bufferedSeconds(), 1) << " s";
        else if (instrument.radio.detail().isNotEmpty()) text << "  |  " << instrument.radio.detail();
        if (d.offCentre > 0.0f) text << "  |  off-centre " << juce::roundToInt (d.offCentre * 100.0f) << " %";
        if (const double fs = instrument.sampleRate.load(); fs > 0) text << "  |  " << juce::String (fs / 1000.0, 1) << " kHz / " << instrument.blockSize.load();
        else text << "  |  NO AUDIO DEVICE";
        if (instrument.engine.faults.load() > 0) text << "  |  ENGINE FAULTS " << instrument.engine.faults.load();
        status.setText (text, juce::dontSendNotification);
        status.setColour (juce::Label::textColourId, state == Radio::State::Playing ? kRadio : state == Radio::State::Failed ? juce::Colours::orangered : kText);

        if (now > flashUntil)
        {
            juce::String h;
            if (learn.getToggleState()) h = "Touch a knob on screen, then move a control on your controller.";
            else if (patch.graph.cableInto (kMasterAudioIn) < 0) h = "Nothing reaches MASTER IN: silence. Press NEW or WILDBAND, or drag a cable into MASTER IN.";      // first: no other cable sounds without it (A53)
            else if (patch.graph.cableInto (kResAudioIn) < 0) h = "Nothing is patched into VOICE IN (MIX's dry side): drag a cable from an AUDIO output.";      // VOICE's socket, by its name on the field (A59)
            else if (patch.graph.cableInto (kResAudioIn) == kRadioAudioOut && ! receiving) h = "RECEIVE is off: press RECEIVE to hear the station. LOCAL and everything else play without it.";
            else if (patch.graph.cableInto (kResAudioIn) == kLocalAudioOut) h = instrument.localHeld() ? "PANIC holds LOCAL: press LOCAL to restart it." : "LOCAL is playing. It is not live radio.";
            else if (roomMessage.isNotEmpty()) h = roomMessage;
            else h = "MIDI: " + juce::String (midiInputs) + " input(s), " + juce::String (instrument.midiEvents.load()) + " events";
            hint.setText (h, juce::dontSendNotification);
        }

        if (instrument.mapDirty.exchange (false)) { settingsDirty = true; learn.setToggleState (false, juce::dontSendNotification); }
        if (settingsDirty && now - lastSave > 2000) saveSettings();
        if (measurePath.isNotEmpty() && ticks > 8) stepMeasure();
        if (navTest)
        {
            if (ticks == 360 || ticks == 960) instrument.navSteps.fetch_add (ticks == 360 ? 1 : -1);            // exactly what a mapped MIDI button does
            if (ticks >= 660 && ticks < 670 && ticks % 2 == 0) instrument.navSteps.fetch_add (1);                // five presses in a third of a second
        }
        if (statusLogPath.isNotEmpty() && (ticks % 150 == 0 || (navTest && ticks % 6 == 0 && instrument.radio.state() != Radio::State::Playing)))
        {
            auto* device = devices.getCurrentAudioDevice();
            juce::File (statusLogPath).appendText (juce::String (ticks / 30.0, 1) + " s | " + (device != nullptr ? device->getName() : juce::String ("no device")) + " | " + Radio::name (instrument.radio.state())
                + " | buffer " + juce::String (instrument.radio.bufferedSeconds(), 1) + " s | underruns " + juce::String (instrument.radio.underruns.load()) + " | reconnects " + juce::String (instrument.radio.reconnects.load())
                + " | callbacks " + juce::String ((juce::int64) instrument.perf.callbacks.load()) + " | late " + juce::String ((juce::int64) instrument.perf.lateCallbacks.load()) + " | max gap ms " + juce::String (instrument.perf.maxGapMs.load(), 1)
                + " | faults " + juce::String (instrument.engine.faults.load())
                + " | " + stations[(size_t) tuned].name + " | gap " + juce::String (instrument.radio.tuneGap.load(), 2) + " | static " + juce::String (instrument.engine.meterStatic.load(), 2) + " | connects " + juce::String (instrument.radio.connects.load()) + " | ROOM " + (instrument.roomEnabled.load() ? "on" : "off") + " | " + roomMessage.upToFirstOccurrenceOf (".", false, false) + "\n");
        }
        if (switchTest && (ticks == 450 || ticks == 900))          // at 15 s and 30 s: the same call the AUDIO dialog makes
        {
            auto setup = devices.getAudioDeviceSetup();
            const auto before = setup.outputDeviceName;
            if (ticks == 450) switchBack = before;
            setup.outputDeviceName = ticks == 450 ? juce::String ("MacBook Pro Speakers") : switchBack;
            const auto error = devices.setAudioDeviceSetup (setup, true);
            if (statusLogPath.isNotEmpty()) juce::File (statusLogPath).appendText ("-- output " + before + " -> " + setup.outputDeviceName + (error.isEmpty() ? " ok" : " FAILED: " + error) + "\n");
        }
    }

    /** Shows the DEPTH strip for the cable into `input` (a control input), or hides it. */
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
            depthRoute.setColour (juce::Label::textColourId, moduleColour (ports[from].module));
        }
        else if (from >= 0) flash ("Audio cables have no depth. Select a round (control) cable.");
    }

    /** NEXT / PREVIOUS / a preset: jump straight to a station. The knob follows; the request goes out at once (the
        receiver itself coalesces a quick run of them into the last one). In MIDI LEARN the control is armed instead. */
    void selectStation (int slot, bool triggered = false)
    {
        instrument.params[kTune] = dialCentre (slot, kNumStations);
        wanted = tuned = slot;
        receiver.select (stations[(size_t) slot].url, triggered);
        urlEditor.setText (stations[(size_t) slot].url, false);
        settingsDirty = true;
    }
    void navigate (int target, int slot)
    {
        if (learn.getToggleState()) { instrument.learnTarget = target; return flash ("Now press the button or pad on your controller for this."); }
        selectStation (slot);
    }

    /** PANIC (docs/p1/PANIC-INSTRUMENT.md, IR7; STANDALONE-RECEIVE.md, SR-07): everything silent, each source held until
        its own gesture; RECEIVE revoked; MIC off. */
    void panic()
    {
        receiver.panic();
        roomButton.setToggleState (false, juce::dontSendNotification);
        setRoom (false);
    }
    void flash (const juce::String& m) { hint.setText (m, juce::dontSendNotification); flashUntil = juce::Time::getMillisecondCounter() + 3000; }

    /** The patch held, an older form's four settings from the instrument's atomics */
    HeldPatch heldNow() const
    {
        HeldPatch now = held;
        if (! now.isExplicit) now.legacy = { now.legacy.cables, now.legacy.normalsOff, instrument.dissolve.load(), instrument.spaceOn.load() == 1 ? 1 : 0,
                                             instrument.koruptVoice.load() == 0 ? 0 : 1, instrument.loopVoice.load() == 0 ? 0 : 1 };
        return now;
    }
    /** An edit by the field or a switch (step 2c, A53): to the patch played, which is then held explicit. The field already shows it */
    template <typename Change> void edit (Change&& change)
    {
        held = editPatch (heldNow(), std::forward<Change> (change));
        instrument.cables.publish (held);
        settingsDirty = true;
        showSwitches();
    }
    /** Clear, New or "WILDBAND" (EXPLICIT-PATCHING.md, section 4): "WILDBAND" in its older form, its four settings the atomics' */
    void load (Factory f)
    {
        held = factoryPatch (f);
        if (! held.isExplicit)
        {
            instrument.dissolve = held.legacy.dissolve;
            instrument.spaceOn = held.legacy.space == 1 ? 1 : 0;
            instrument.koruptVoice = held.legacy.koruptVoice == 0 ? 0 : 1;
            instrument.loopVoice = held.legacy.loopVoice == 0 ? 0 : 1;
        }
        instrument.cables.publish (held);
        settingsDirty = true;
        patch.graph = playedOf (heldNow()).graph;
        patch.select (-1, -1);
        showDepthFor (-1);
        showSwitches();
    }
    /** ROOM's and DISSOLVE's switches show the patch played */
    void showSwitches()
    {
        const PatchState played = playedOf (heldNow());
        room.show (played.spaceOn);
        voice.show (played);
        dissolveA.setToggleState (played.dissolveA == 1, juce::dontSendNotification);
        dissolveB.setToggleState (played.dissolveB == 1, juce::dontSendNotification);
    }

    void applyUrl()
    {
        const auto url = urlEditor.getText().trim();
        if (! (url.startsWithIgnoreCase ("http://") || url.startsWithIgnoreCase ("https://"))) return flash ("A stream address starts with http:// or https://");
        stations[(size_t) tuned] = { juce::URL (url).getDomain(), url };
        receiver.select (url);
        settingsDirty = true;
    }

    // ---- ROOM. The microphone belongs to a separate helper app ("WILDBAND Room", src/RoomHelper.mm) with its own
    // macOS permission; this app never touches an input. The button starts and stops that helper, and the audio output
    // is not involved either way. The helper reports three control values over loopback UDP.
    void setRoom (bool on)
    {
        stopRoomHelper();
        instrument.roomEnabled = false;
        instrument.withdrawRoom();
        roomMessage.clear();
        roomDevice.clear();
        if (! on) return;
        instrument.roomHeld = false;        // ROOM's own gesture ends PANIC's hold on it

        const auto helper = juce::File::getSpecialLocation (juce::File::currentApplicationFile).getSiblingFile ("WILDBAND Room.app");   // beside this app, not inside it
        roomSocket = std::make_unique<juce::DatagramSocket>();
        if (! helper.exists() || ! roomSocket->bindToPort (0, "127.0.0.1"))
        {
            roomSocket.reset();
            roomButton.setToggleState (false, juce::dontSendNotification);
            roomMessage = "MIC is unavailable (WILDBAND Room.app must sit beside WILDBAND.app). Playback is unaffected.";
            return;
        }
        // Started through LaunchServices ("open"), not as a child process, so that macOS holds the helper - not this
        // app - responsible for the microphone. Not in the background ("-g"): macOS then denies without asking (observed).
        juce::ChildProcess().start (juce::StringArray { "/usr/bin/open", "-n", "-a", helper.getFullPathName(), "--args",
                                                        "--port", juce::String (roomSocket->getBoundPort()), "--parent", juce::String (getpid()),
                                                        "--device", roomInputUid() }, 0);
        roomStarted = roomHeard = juce::Time::getMillisecondCounter();
        roomMessage = "Starting MIC...";
    }

    void stopRoomHelper()
    {
        if (roomPid > 0) ::kill (roomPid, SIGTERM);      // capture stops with the process
        roomPid = 0;
        roomSocket.reset();
    }

    void roomOff (const juce::String& why)
    {
        stopRoomHelper();
        instrument.roomEnabled = false;
        instrument.withdrawRoom();
        roomButton.setToggleState (false, juce::dontSendNotification);
        roomDevice.clear();
        roomMessage = why;
    }

    /** Timer: read what the helper has sent. ponytail: polled at 30 Hz on the message thread, so room values reach the
        engine up to ~35 ms late; move to a socket thread if claps feel late. */
    void pollRoom()
    {
        if (roomSocket == nullptr) return;
        const auto now = juce::Time::getMillisecondCounter();
        char data[512];
        while (roomSocket != nullptr && roomSocket->waitUntilReady (true, 0) == 1)
        {
            const int n = roomSocket->read (data, (int) sizeof (data) - 1, false);
            if (n <= 0) break;
            const auto words = juce::StringArray::fromTokens (juce::String::fromUTF8 (data, n), " ", "");
            roomHeard = now;
            if (words[0] == "room" && words.size() >= 4)
            {
                instrument.publishRoom ({ words[1].getFloatValue(), words[2].getFloatValue(), words[3].getFloatValue() });   // clamped by EnvBus
                if (roomDevice.isNotEmpty())
                    roomMessage = "MIC is listening on " + roomDevice + " (never played or stored).  level " + words[1].substring (0, 4) + "  hits " + words[2].substring (0, 4) + "  bright " + words[3].substring (0, 4) + "  (" + words[4] + " dBFS" + (words[5] == "0" ? ", NO AUDIO ARRIVING" : "") + ")";
            }
            else if (words[0] == "asking")
            {
                roomPid = words[1].getIntValue();
                roomMessage = "macOS is asking whether WILDBAND Room may use the microphone. The radio keeps playing either way.";
            }
            else if (words[0] == "listening")
            {
                roomPid = words[1].getIntValue();
                instrument.roomEnabled = true;
                roomListeningSince = now;
                juce::Process::makeForegroundProcess();      // the helper was launched in front; take the keyboard back
                roomDevice = words.joinIntoString (" ", 2);
                roomMessage = "MIC is listening on " + roomDevice + " (never played or stored).";
            }
            else if (words[0] == "denied")
            {
                juce::Process::makeForegroundProcess();
                roomOff ("Microphone access is off, so MIC stays neutral. To allow it: System Settings > Privacy & Security > Microphone > WILDBAND Room.");
            }
            else if (words[0] == "error")
                roomOff ("MIC could not open the microphone (" + words.joinIntoString (" ", 1) + "). Playback is unaffected.");
        }
        // no word from the helper: it never started, or it has gone (a pending macOS prompt keeps it silent, so only
        // give up once it had begun listening, or if it never even reported in)
        if (roomSocket != nullptr && ((instrument.roomEnabled.load() && now - roomHeard > 3000) || (roomPid == 0 && now - roomStarted > 8000)))
            roomOff ("MIC stopped (the WILDBAND Room helper is not running). Playback is unaffected.");
    }

    void openMidiInputs()
    {
        const auto inputs = juce::MidiInput::getAvailableDevices();
        for (const auto& d : inputs) devices.setMidiInputDeviceEnabled (d.identifier, true);
        devices.removeMidiInputDeviceCallback ({}, &receiver);
        devices.addMidiInputDeviceCallback ({}, &receiver);      // RECEIVE's control and CC 120 first; the rest goes to the instrument
        midiInputs = inputs.size();
    }

    /** The input MIC listens to (saved as "roomInput", RM-17): the saved choice if it is connected; otherwise the interface being played through, if
        it has inputs; otherwise the system default input (an empty UID). */
    juce::String roomInputUid()
    {
        const auto saved = settings.getUserSettings()->getValue ("roomInput", "auto");
        const auto all = audioDevices();
        if (saved == "default") return {};
        for (const auto& d : all) if (saved == juce::String (d.uid) && d.inputChannels > 0) return saved;
        if (auto* output = devices.getCurrentAudioDevice())
            for (const auto& d : all) if (output->getName() == juce::String (d.name) && d.inputChannels > 0) return d.uid;
        return {};
    }

    /** Audio settings dialog: the output device (JUCE's selector) and, below it, which input MIC listens to. */
    struct AudioSettings final : juce::Component
    {
        AudioSettings (MainComponent& m) : owner (m), selector (m.devices, 0, 0, 2, 2, false, false, true, false)
        {
            addAndMakeVisible (selector);
            addAndMakeVisible (label);
            addAndMakeVisible (input);
            addAndMakeVisible (note);
            label.setText ("MIC input", juce::dontSendNotification);
            note.setText ("Used only while MIC is on. It is analysed, never played or recorded.", juce::dontSendNotification);
            note.setFont (juce::FontOptions (12.0f));
            const auto current = owner.roomInputUid();
            input.addItem ("System default input", 1);
            uids.add ({});
            for (const auto& d : audioDevices())
                if (d.inputChannels > 0)
                {
                    uids.add (d.uid);
                    input.addItem (juce::String (d.name) + "  (" + juce::String (d.inputChannels) + " in)", uids.size());
                    if (current == juce::String (d.uid)) input.setSelectedId (uids.size(), juce::dontSendNotification);
                }
            if (input.getSelectedId() == 0) input.setSelectedId (1, juce::dontSendNotification);
            input.onChange = [this]
            {
                const auto uid = uids[input.getSelectedId() - 1];
                owner.settings.getUserSettings()->setValue ("roomInput", uid.isEmpty() ? juce::String ("default") : uid);
                owner.settingsDirty = true;
                if (owner.roomButton.getToggleState()) owner.setRoom (true);      // restart the helper on the new input; the output is untouched
            };
            setSize (480, 440);
        }
        void paint (juce::Graphics& g) override { g.fillAll (kPanel); }
        void resized() override
        {
            auto area = getLocalBounds().reduced (10);
            note.setBounds (area.removeFromBottom (22));
            auto row = area.removeFromBottom (28);
            label.setBounds (row.removeFromLeft (110));
            input.setBounds (row);
            area.removeFromBottom (8);
            selector.setBounds (area);
        }
        MainComponent& owner;
        juce::AudioDeviceSelectorComponent selector;
        juce::Label label, note;
        juce::ComboBox input;
        juce::StringArray uids;
    };

    void showAudioSettings()
    {
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (new AudioSettings (*this));
        o.dialogTitle = "Audio settings";
        o.dialogBackgroundColour = kPanel;
        o.launchAsync();
    }

    // ---- settings: knob positions, stations, patch, controller map, output device. No audio, no observations.
    void loadSettings()
    {
        auto& p = *settings.getUserSettings();
        for (int i = 0; i < kNumStations; ++i)
            stations[(size_t) i] = { p.getValue ("station" + juce::String (i) + "name", kDefaultStations[i].name), p.getValue ("station" + juce::String (i) + "url", kDefaultStations[i].url) };
        for (int i = 0; i < kNumParams; ++i)
        {
            instrument.params[(size_t) i] = clamp01 ((float) p.getDoubleValue (juce::String ("param") + paramNames[i], instrument.params[(size_t) i].load()));
            if (p.containsKey (juce::String ("cc") + paramNames[i]))
            {
                for (auto& c : instrument.ccMap) if (c.load() == i) c = -1;
                if (const int cc = savedMidiNumber (p.getValue (juce::String ("cc") + paramNames[i]), 127, true); cc >= 0) instrument.ccMap[(size_t) cc] = (int8_t) i;     // MT-9
            }
        }
        // ROOM (RM-16): `space` and its nine as `param` and `cc` keys by name, as the ten. Absent (older settings): off, at the migration defaults
        instrument.spaceOn = p.getIntValue ("space", 0) == 1 ? 1 : 0;
        for (int i = 0; i < kNumSpaceParams; ++i)
        {
            instrument.space[(size_t) i] = clamp01 ((float) p.getDoubleValue (juce::String ("param") + spaceParamNames[i], spaceParamDefaults[i]));
            if (const int cc = savedMidiNumber (p.getValue (juce::String ("cc") + spaceParamNames[i]), 127, true); cc >= 0) instrument.ccMap[(size_t) cc] = (int8_t) (Instrument::kSpaceTarget + i);
        }
        // KORUPT (KR-07, KR-09): `korupt`, its five as `param` and `cc` + their IDs (its LEVEL is not the instrument's), its five
        // choices by ID, read strictly. Absent (older settings): off, at upstream's defaults. Its original version is never saved
        instrument.koruptOn = p.getValue ("korupt") == "1" ? 1 : 0;
        for (int i = 0; i < kNumKoruptParams; ++i)
        {
            instrument.korupt[(size_t) i] = clamp01 ((float) p.getDoubleValue (juce::String ("param") + koruptParamIds[i], koruptParamDefaults[i]));
            if (const int cc = savedMidiNumber (p.getValue (juce::String ("cc") + koruptParamIds[i]), 127, true); cc >= 0) instrument.ccMap[(size_t) cc] = (int8_t) (Instrument::kKoruptTarget + i);
        }
        for (int i = 0; i < kNumKoruptChoices; ++i) instrument.koruptChoices[(size_t) i] = std::max (0, savedMidiNumber (p.getValue (koruptChoiceIds[i]), koruptChoiceCounts[i] - 1));
        instrument.koruptOriginal = false;
        // LOOP (LI-06, LI-08): its five as `param` and `cc` + their IDs; its actions' controllers and notes as `cc` and `note` + their
        // IDs, read strictly. Absent (older settings): its defaults, nothing mapped. What it captured is never saved: it starts EMPTY
        instrument.loopOverdub = p.getValue ("loopOverdub") == "1" ? 1 : 0;      // LD12: off unless "1"
        overdubSeen = instrument.loopOverdub.load();
        for (int i = 0; i < kNumLoopParams; ++i)
        {
            instrument.loopKnobs[(size_t) i] = clamp01 ((float) p.getDoubleValue (juce::String ("param") + loopParamIds[i], loopParamDefaults[i]));
            if (const int cc = savedMidiNumber (p.getValue (juce::String ("cc") + loopParamIds[i]), 127, true); cc >= 0) instrument.ccMap[(size_t) cc] = (int8_t) (Instrument::kLoopTarget + i);
        }
        for (int a = 0; a < kNumLoopActions; ++a)
        {
            if (const int cc = savedMidiNumber (p.getValue (juce::String ("cc") + loopActionIds[a]), 127, true); cc >= 0) instrument.ccMap[(size_t) cc] = (int8_t) (Instrument::kLoopActionTarget + a);
            if (const int note = savedMidiNumber (p.getValue (juce::String ("note") + loopActionIds[a]), 127); note >= 0) instrument.noteMap[(size_t) note] = (int8_t) (Instrument::kLoopActionTarget + a);
        }
        // P2 (docs/p2/ROUTING.md, section 3): LOOP's IN VOICE, read strictly, on for anything saved before it; the mixer's twelve as
        // `param` and `cc` + their IDs, absent (older settings) at their defaults, MUTE on only from 0.5
        instrument.loopVoice = p.getValue ("loop.voice") == "0" ? 0 : 1;
        instrument.koruptVoice = p.getValue ("korupt.voice") == "0" ? 0 : 1;      // KORUPT's (A42, S1), likewise
        for (int i = 0; i < kNumMixerParams; ++i)
        {
            const float v = clamp01 ((float) p.getDoubleValue (juce::String ("param") + mixerParamIds[i], mixerParamDefaults[i]));
            instrument.mixer[(size_t) i] = i >= kMixMute1 ? (v >= 0.5f ? 1.0f : 0.0f) : v;
            if (const int cc = savedMidiNumber (p.getValue (juce::String ("cc") + mixerParamIds[i]), 127, true); cc >= 0) instrument.ccMap[(size_t) cc] = (int8_t) (Instrument::kMixerTarget + i);
        }
        // DRIFT's eight (A69), as the mixer's: `param` and `cc` + their IDs, absent (older settings) or not finite at their defaults,
        // inside their ranges
        for (int i = 0; i < kNumDriftParams; ++i)
        {
            const double d = p.getDoubleValue (juce::String ("param") + driftParamIds[i], driftParamDefaults[i]);
            instrument.driftKnobs[(size_t) i] = std::isfinite (d) ? std::clamp ((float) d, driftParamMin (i), 1.0f) : driftParamDefaults[i];
            if (const int cc = savedMidiNumber (p.getValue (juce::String ("cc") + driftParamIds[i]), 127, true); cc >= 0) instrument.ccMap[(size_t) cc] = (int8_t) (Instrument::kDriftTarget + i);
        }
        for (int g = 0; g < 2; ++g)      // DRIFT's seeds (OD-21, A72), as the plug-ins' state: outside 0 .. 1 or absent, the default; then both restart from them (C3.8)
        {
            const double d = p.getDoubleValue (driftSeedIds[g], -1.0);
            instrument.driftSeed[(size_t) g] = d >= 0.0 && d < 1.0 ? (float) d : (g == 0 ? drift::kSeedA : drift::kSeedB);
        }
        instrument.driftRestart = true;
        for (int target = Instrument::kModelTarget; target < Instrument::kNumTargets; ++target)      // A72's six: `cc` (and an action's `note`) + their names
        {
            const juce::String id = Instrument::kAddedTargetIds[target - Instrument::kModelTarget];
            if (const int cc = savedMidiNumber (p.getValue ("cc" + id), 127, true); cc >= 0) instrument.ccMap[(size_t) cc] = (int8_t) target;
            if (const int note = savedMidiNumber (p.getValue ("note" + id), 127); note >= 0 && Instrument::isAction (target)) instrument.noteMap[(size_t) note] = (int8_t) target;
        }
        for (int target = kNumParams; target < Instrument::kSpaceTarget; ++target)
        {
            if (const int cc = savedMidiNumber (p.getValue ("ccAction" + juce::String (target - kNumParams)), 127, true); cc >= 0) instrument.ccMap[(size_t) cc] = (int8_t) target;
            if (const int note = savedMidiNumber (p.getValue ("noteAction" + juce::String (target - kNumParams)), 127); note >= 0) instrument.noteMap[(size_t) note] = (int8_t) target;
        }
        // Settings from before P1-R name the model and DISSOLVE's place in labVoice, which is left as it is, so that an older build still reads it. A file with
        // nothing in it is a new instrument. FEEDBACK's and DRIFT's modes absent: as they always were. the LAB's keys (STRIKE's response among them) were comparisons: not read, and left as they are (docs/p1/RINGS-R8.md)
        const auto before = fromLabVoice (p.getIntValue ("labVoice", 0));
        const bool fresh = p.getAllProperties().size() == 0;
        instrument.model = choiceOr (0, p.getIntValue ("model", before.model), kNumModels);
        instrument.dissolve = choiceOr (0, p.getIntValue ("dissolve", fresh ? Controls::kPlayedDissolve : before.dissolve), kNumDissolves);
        instrument.decay = choiceOr (0, p.getIntValue ("feedbackMode", 0), kNumModes);
        instrument.drift = choiceOr (0, p.getIntValue ("driftMode", 0), kNumModes);
        instrument.params[kLevel] = juce::jmin (instrument.params[kLevel].load(), paramDefaults[kLevel]);   // never start loud
        // "cables" stays in P0's format so both builds can share one settings file; depths live under their own key
        Legacy older { legacyDefault() };
        if (p.containsKey ("cables"))      // and its disconnected normals, `off|` (A42), which Migrate.h reads
        {
            older.cables = loadPatch (p.getValue ("cables").toStdString(), p.getValue ("cableDepths").toStdString());
            older.normalsOff = legacyNormalsOff (p.getValue ("cables").toStdString());
        }
        {   // RT-41 (docs/p2/ROUTING.md): the explicit patch, unless an older build changed the older form beside it
            older = { older.cables, older.normalsOff, instrument.dissolve.load(), instrument.spaceOn.load(), instrument.koruptVoice.load(), instrument.loopVoice.load() };
            const auto explicitText = p.getValue ("explicitPatch").toStdString();
            held = restorePatch (p.containsKey ("explicitPatch") ? &explicitText : nullptr, older, p.containsKey ("cables"));
            if (! held.isExplicit) held.legacy = { held.legacy.cables, held.legacy.normalsOff };      // its four settings are the atomics, read above
        }
        wanted = tuned = dial (instrument.params[kTune].load(), kNumStations).station;
        receiver.select (stations[(size_t) tuned].url);          // selected, not connected: RECEIVE is off at start-up whatever is saved (SR-02)
        urlEditor.setText (stations[(size_t) tuned].url, false);
        receiver.restoreMapping (savedMidiNumber (p.getValue ("receiveCc"), 127, true), savedMidiNumber (p.getValue ("receiveNote"), 127));      // MT-7..MT-9, as the plug-ins
        savedMapping = receiver.mappingText();
    }

    void saveSettings()
    {
        if (transient) return;                                        // a muted or measurement run leaves the owner's settings alone
        auto& p = *settings.getUserSettings();
        const HeldPatch now = heldNow();      // RT-41: for an explicit patch, its older form and four settings are the silent ones
        const Legacy older = olderOf (now);
        for (int i = 0; i < kNumStations; ++i) { p.setValue ("station" + juce::String (i) + "name", stations[(size_t) i].name); p.setValue ("station" + juce::String (i) + "url", stations[(size_t) i].url); }
        for (int i = 0; i < kNumParams; ++i)
        {
            p.setValue (juce::String ("param") + paramNames[i], (double) instrument.params[(size_t) i].load());
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == i) cc = n;
            p.setValue (juce::String ("cc") + paramNames[i], cc);
        }
        p.setValue ("space", older.space);
        for (int i = 0; i < kNumSpaceParams; ++i)
        {
            p.setValue (juce::String ("param") + spaceParamNames[i], (double) instrument.space[(size_t) i].load());
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == Instrument::kSpaceTarget + i) cc = n;
            p.setValue (juce::String ("cc") + spaceParamNames[i], cc);
        }
        p.setValue ("korupt", instrument.koruptOn.load() == 1 ? 1 : 0);
        for (int i = 0; i < kNumKoruptParams; ++i)
        {
            p.setValue (juce::String ("param") + koruptParamIds[i], (double) instrument.korupt[(size_t) i].load());
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == Instrument::kKoruptTarget + i) cc = n;
            p.setValue (juce::String ("cc") + koruptParamIds[i], cc);
        }
        for (int i = 0; i < kNumKoruptChoices; ++i) p.setValue (koruptChoiceIds[i], choiceOr (0, instrument.koruptChoices[(size_t) i].load(), koruptChoiceCounts[i]));
        p.setValue ("loopOverdub", instrument.loopOverdub.load() == 1 ? 1 : 0);
        for (int i = 0; i < kNumLoopParams; ++i)
        {
            p.setValue (juce::String ("param") + loopParamIds[i], (double) instrument.loopKnobs[(size_t) i].load());
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == Instrument::kLoopTarget + i) cc = n;
            p.setValue (juce::String ("cc") + loopParamIds[i], cc);
        }
        for (int a = 0; a < kNumLoopActions; ++a)
        {
            int cc = -1, note = -1;
            for (int n = 0; n < 128; ++n) { if (instrument.ccMap[(size_t) n].load() == Instrument::kLoopActionTarget + a) cc = n; if (instrument.noteMap[(size_t) n].load() == Instrument::kLoopActionTarget + a) note = n; }
            p.setValue (juce::String ("cc") + loopActionIds[a], cc);
            p.setValue (juce::String ("note") + loopActionIds[a], note);
        }
        p.setValue ("loop.voice", older.loopVoice);
        p.setValue ("korupt.voice", older.koruptVoice);
        for (int i = 0; i < kNumMixerParams; ++i)
        {
            p.setValue (juce::String ("param") + mixerParamIds[i], (double) instrument.mixer[(size_t) i].load());
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == Instrument::kMixerTarget + i) cc = n;
            p.setValue (juce::String ("cc") + mixerParamIds[i], cc);
        }
        for (int i = 0; i < kNumDriftParams; ++i)
        {
            p.setValue (juce::String ("param") + driftParamIds[i], (double) instrument.driftKnobs[(size_t) i].load());
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == Instrument::kDriftTarget + i) cc = n;
            p.setValue (juce::String ("cc") + driftParamIds[i], cc);
        }
        for (int g = 0; g < 2; ++g) p.setValue (driftSeedIds[g], (double) instrument.driftSeed[(size_t) g].load());
        for (int target = Instrument::kModelTarget; target < Instrument::kNumTargets; ++target)
        {
            int cc = -1, note = -1;
            for (int n = 0; n < 128; ++n) { if (instrument.ccMap[(size_t) n].load() == target) cc = n; if (instrument.noteMap[(size_t) n].load() == target) note = n; }
            const juce::String id = Instrument::kAddedTargetIds[target - Instrument::kModelTarget];
            p.setValue ("cc" + id, cc);
            if (Instrument::isAction (target)) p.setValue ("note" + id, note);
        }
        for (int target = kNumParams; target < Instrument::kSpaceTarget; ++target)
        {
            int cc = -1, note = -1;
            for (int n = 0; n < 128; ++n) { if (instrument.ccMap[(size_t) n].load() == target) cc = n; if (instrument.noteMap[(size_t) n].load() == target) note = n; }
            p.setValue ("ccAction" + juce::String (target - kNumParams), cc);
            p.setValue ("noteAction" + juce::String (target - kNumParams), note);
        }
        const auto mapped = receiver.mapping.current();      // RECEIVE's control: configuration. RECEIVE itself is never saved
        p.setValue ("receiveCc", mapped.cc);
        p.setValue ("receiveNote", mapped.note);
        p.setValue ("model", instrument.model.load());
        p.setValue ("dissolve", older.dissolve);
        p.setValue ("feedbackMode", instrument.decay.load());
        p.setValue ("driftMode", instrument.drift.load());
        p.setValue ("cables", juce::String (saveLegacy (older.cables, older.normalsOff)));
        p.setValue ("cableDepths", juce::String (saveLegacy (older.cables, older.normalsOff, true)));
        p.setValue ("explicitPatch", juce::String (saveExplicit (playedOf (now), older)));      // RT-41: exactly, which older builds never read
        if (auto xml = devices.createStateXml()) p.setValue ("audio", xml.get());
        p.saveIfNeeded();
        settingsDirty = false;
        lastSave = juce::Time::getMillisecondCounter();
    }

    // ---- --measure: real CoreAudio callback timing at several rates and buffer sizes, engine working hard
    struct MeasureStep { double rate; int buffer, model, dissolve; bool switching; bool space = false, korupt = false, loop = false, dp8 = false; };      // korupt: on at its defaults; loop: LOOP playing a 2 s capture at its knobs at 1 (LP-14)      // switching: to the next model every second, so that a tail rings all the time (two engines); space: ROOM on at its heaviest, which is its defaults (RQ-11, RoomSectionTests --cost)
    void beginMeasure()
    {
        instrument.params[kFeedback] = 0.85f; instrument.params[kDrift] = 0.7f; instrument.params[kCouple] = 0.8f;
        for (double rate : { 44100.0, 48000.0, 96000.0 }) for (int buffer : { 32, 64, 128, 512 }) measureSteps.add ({ rate, buffer, 1, 0, false });
        for (double rate : { 48000.0, 96000.0 })      // RP-16
        {
            for (int model = 0; model < kNumModels; ++model) for (int dissolve : { 0, 4 }) measureSteps.add ({ rate, 32, model, dissolve, false });
            for (int dissolve : { 0, 4 }) measureSteps.add ({ rate, 32, 0, dissolve, true });
            for (int model = 0; model < kNumModels; ++model) measureSteps.add ({ rate, 32, model, 4, false, true });      // RM-13 (docs/p1/ROOM.md): ROOM on at its heaviest, against the same rows without it
            measureSteps.add ({ rate, 32, 0, 4, true, true });
            for (int model = 0; model < kNumModels; ++model) measureSteps.add ({ rate, 32, model, 4, false, false, false, true });      // LP-14 (docs/p1/LOOP.md): LOOP at DENSITY 1, against the same rows without it
            measureSteps.add ({ rate, 32, 0, 4, true, true, true, true });      // everything at once: two engines, ROOM at its heaviest, KORUPT and LOOP
            measureSteps.add ({ rate, 32, 0, 4, true, true, true, true, true });      // RT-13 (docs/p2/ROUTING.md): the same through DP-8, every module running
        }
        auto* device = devices.getCurrentAudioDevice();
        measureLog << "Device: " << (device != nullptr ? device->getName() : "none") << ", " << juce::SystemStats::getOperatingSystemName() << ", " << juce::SystemStats::getDeviceDescription()
                   << ", " << juce::Time::getCurrentTime().toISO8601 (true) << "\n\n"
                   << "| model | DISSOLVE | ROOM | rate | buffer (asked/got) | period ms | callbacks | mean us | p99.9 us | max us | max % of period | late callbacks | max host-time gap ms | radio underruns | reconnects | engine faults | radio LIVE % of window | mean radio level 0..1 | MIC on % of window | mean MIC level 0..1 | KORUPT | LOOP playing % of window | patch |\n|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        measureOriginal = devices.getAudioDeviceSetup();
        measureIndex = -1;
        measureNext = juce::Time::getMillisecondCounter() + 6000;      // let the stream start first
    }
    void stepMeasure()
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (measureIndex >= 0 && measureIndex < measureSteps.size() && measureSteps.getReference (measureIndex).switching) instrument.model = (int) (now / 1000) % kNumModels;
        if (! measureSettling)      // what the engine was actually fed during the window, sampled 30 times a second
        {
            ++measureTicks;
            measureLive += instrument.radio.state() == Radio::State::Playing;
            measureRadioLevel += instrument.engine.meterRadioLevel.load();
            measureRoom += instrument.roomEnabled.load();
            measureRoomLevel += instrument.roomLevel.load();
            measureLoop += instrument.engine.loopState.load() == (int) ::loop::State::playing;
        }
        if (measureSettling && measureIndex >= 0 && measureIndex < measureSteps.size() && measureSteps.getReference (measureIndex).loop)
        {   // LP-14: a rate change empties LOOP, so each row captures 2 s of the excitation while it settles, then plays it through the window
            const int left = (int) (measureNext - now);
            if ((measureLoopPresses == 0 && left < 3500) || (measureLoopPresses == 1 && left < 1500)) { instrument.loopActions[kLoopCapture].fetch_add (1); ++measureLoopPresses; }
        }
        if (now < measureNext) return;
        if (measureStalling)
        {
            measureLog << "\nPositive control (one callback deliberately held for three buffer periods at the last setting): late callbacks counted = "
                       << (juce::int64) instrument.perf.lateCallbacks.load() << ", max host-time gap " << juce::String (instrument.perf.maxGapMs.load(), 2) << " ms. "
                       << (instrument.perf.lateCallbacks.load() > 0 ? "The late-callback counter responds to an overrun." : "The late-callback counter did NOT respond: the zeros above are NOT evidence of no dropouts.") << "\n";
            devices.setAudioDeviceSetup (measureOriginal, true);         // put the interface back as it was found
            juce::File (measurePath).replaceWithText (measureLog);
            measurePath.clear();
            juce::JUCEApplication::quit();
            return;
        }
        if (measureSettling) { measureTicks = measureLive = measureRoom = measureLoop = 0; measureRadioLevel = measureRoomLevel = 0; instrument.perf.reset(); underruns0 = instrument.radio.underruns.load(); reconnects0 = instrument.radio.reconnects.load(); measureSettling = false; measureNext = now + 20000; return; }
        if (measureIndex >= 0)
        {
            const auto& step = measureSteps.getReference (measureIndex);
            const auto& perf = instrument.perf;
            const double fs = instrument.sampleRate.load(), period = fs > 0 ? 1000.0 * instrument.blockSize.load() / fs : 0, n = (double) juce::jmax<uint64_t> (1, perf.callbacks.load());
            measureLog << "| " << (step.switching ? "switched every second" : modelNames[step.model]) << " | " << dissolveNames[step.dissolve] << " | " << (step.space ? "on, its heaviest (defaults)" : "off") << " | " << step.rate << " (" << fs << ") | " << step.buffer << " / " << instrument.blockSize.load() << " | " << juce::String (period, 3) << " | " << (juce::int64) perf.callbacks.load()
                       << " | " << juce::String (perf.sumUs.load() / n, 1) << " | " << juce::roundToInt (perf.percentileUs (0.999)) << " | " << juce::roundToInt (perf.maxUs.load())
                       << " | " << juce::String (period > 0 ? perf.maxUs.load() / (period * 10.0) : 0.0, 1) << " | " << (juce::int64) perf.lateCallbacks.load() << " | " << juce::String (perf.maxGapMs.load(), 2)
                       << " | " << instrument.radio.underruns.load() - underruns0 << " | " << instrument.radio.reconnects.load() - reconnects0 << " | " << instrument.engine.faults.load()
                       << " | " << juce::roundToInt (100.0 * measureLive / juce::jmax (1, measureTicks)) << " | " << juce::String (measureRadioLevel / juce::jmax (1, measureTicks), 2)
                       << " | " << juce::roundToInt (100.0 * measureRoom / juce::jmax (1, measureTicks)) << " | " << juce::String (measureRoomLevel / juce::jmax (1, measureTicks), 2)
                       << " | " << (step.korupt ? "on" : "off") << " | " << juce::roundToInt (100.0 * measureLoop / juce::jmax (1, measureTicks)) << " | " << (step.dp8 ? "DP-8" : "as set") << " |\n";
        }
        if (++measureIndex >= measureSteps.size())
        {
            instrument.perf.reset();
            instrument.stallOnce = true;
            measureStalling = true;
            measureNext = now + 2000;
            return;
        }
        auto setup = devices.getAudioDeviceSetup();
        setup.sampleRate = measureSteps.getReference (measureIndex).rate;
        setup.bufferSize = measureSteps.getReference (measureIndex).buffer;
        instrument.model = measureSteps.getReference (measureIndex).model;
        instrument.dissolve = measureSteps.getReference (measureIndex).dissolve;
        {   // ROOM at its heaviest: every control at its end (the stops, the longest delay, the largest room, full resonance)
            const bool heavy = measureSteps.getReference (measureIndex).space;
            for (int i = 0; i < kNumSpaceParams; ++i) instrument.space[(size_t) i] = spaceParamDefaults[i];      // the costliest offline (RoomSectionTests --cost)
            instrument.spaceOn = heavy ? 1 : 0;
        }
        {   // KORUPT and LOOP as the row says, whatever the owner's settings hold (LP-14): LOOP's knobs at 1, or EMPTY
            const auto& step = measureSteps.getReference (measureIndex);
            instrument.koruptOn = step.korupt ? 1 : 0;
            for (int i = 0; i < kNumKoruptParams; ++i) instrument.korupt[(size_t) i] = koruptParamDefaults[i];
            for (int i = 0; i < kNumLoopParams; ++i) instrument.loopKnobs[(size_t) i] = step.loop ? 1.0f : loopParamDefaults[i];
            if (instrument.engine.loopState.load() != (int) ::loop::State::empty) instrument.loopActions[kLoopClear].fetch_add (1);
            measureLoopPresses = 0;
            // RT-13: DP-8 (tests/fixtures/patches/DP-8.patch: the radio into KORUPT, DISSOLVE, ROOM and LOOP, each into the
            // mixer, channel 1 on), or the patch as set
            HeldPatch g = held;
            if (step.dp8)
            {
                g = { Legacy { legacyDefault() } };
                const Graph cables = loadPatch ("radio.audio_out|korupt.audio_in;radio.audio_out|dissolve.audio_in;radio.audio_out|space.filter_in;radio.audio_out|loop.audio_in;"
                                                "korupt.mixed_out|mixer.in_2;dissolve.audio_out|mixer.in_3;loop.audio_out|mixer.in_4;space.reverb_out|mixer.in_4");
                for (int i = 0; i < cables.size(); ++i) g.legacy.cables.connect (cables[i].from, cables[i].to);
            }
            instrument.cables.publish (g);
            for (int i = 0; i < kNumMixerParams; ++i) instrument.mixer[(size_t) i] = mixerParamDefaults[i];
        }
        devices.setAudioDeviceSetup (setup, true);
        measureSettling = true;
        measureNext = now + 5000;                                       // the stream restarts at the new rate; let it settle
    }

    Instrument instrument;
    StandaloneReceiver receiver { instrument };      // after the instrument: destroyed (RECEIVE revoked) before it
    juce::AudioDeviceManager devices;
    juce::ApplicationProperties settings;
    juce::MidiDeviceListConnection midiList;
    Look look;
    juce::TooltipWindow tooltips { this };

    std::array<juce::Slider, kNumParams> knobs;
    std::array<juce::Label, kNumParams> names;
    std::array<juce::TextButton, 3> modes;
    juce::ToggleButton roomButton, learn;
    juce::TextButton audioButton, panicButton, localButton, setUrl, receiveButton, receiveLearn;
    juce::Label receiveMapping;
    juce::String savedMapping;
    juce::TextButton clearButton, newButton, wildbandButton, dissolveA, dissolveB;      // the patch field's (step 2c, A53)
    OnPress modelLearn;      // before the box: it outlives it
    juce::ComboBox models, feedbackModes, driftModes;
    std::array<juce::TextButton, 2> nav;
    juce::TextEditor urlEditor;
    juce::Label title, status, hint, depthRoute;
    juce::Slider depth;
    StationDial dialView;
    LoopPanel loop;
    KoruptPanel korupt;
    RoomPanel room;
    VoiceRow voice;      // UI-12 (A56)
    juce::Label voiceMode;
    MixerPanel mixer;
    DriftPanel drift;      // A69
    PatchBay patch;
    HeldPatch held { Legacy { legacyDefault() } };      // the message thread's (Migrate.h): an older form's four settings are the instrument's atomics

    std::array<Station, kNumStations> stations;
    int wanted = 0, tuned = 0, midiInputs = 0;
    juce::uint32 wantedSince = 0, flashUntil = 0, lastSave = 0;
    bool settingsDirty = false;
    int overdubSeen = 0;      // OVERDUB as last saved or loaded: a controller's change marks the settings (A72)
    int ticks = 0;
    juce::String roomMessage, roomDevice, outputOverride, snapshotPath, switchBack;
    std::unique_ptr<juce::DatagramSocket> roomSocket;
    int roomPid = 0;
    juce::uint32 roomStarted = 0, roomHeard = 0, roomListeningSince = 0;

    juce::String measurePath, measureLog;
    const bool transient;
    juce::Array<MeasureStep> measureSteps;
    juce::AudioDeviceManager::AudioDeviceSetup measureOriginal;
    int measureIndex = -1, underruns0 = 0, reconnects0 = 0;
    bool measureSettling = false, measureStalling = false;
    int measureTicks = 0, measureLive = 0, measureRoom = 0, measureLoop = 0, measureLoopPresses = 0;
    double measureRadioLevel = 0, measureRoomLevel = 0;
    juce::uint32 measureNext = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

class App final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "WILDBAND"; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise (const juce::String& commandLine) override
    {
        for (const auto& arg : juce::StringArray::fromTokens (commandLine, true))
            if (arg.startsWith ("--probe="))       // diagnostic: which CoreAudio operation makes macOS ask for the microphone
            {
                probeMicrophoneTrigger (arg.fromFirstOccurrenceOf ("=", false, false).unquoted().toStdString(), []
                {
                    const auto a = microphoneAccess();
                    return a == MicAccess::Granted ? "granted" : a == MicAccess::Denied ? "denied" : "undetermined";
                });
                return quit();
            }

        roomAtStart = commandLine.contains ("--room");
        for (const auto& arg : juce::StringArray::fromTokens (commandLine, true))
            if (arg.startsWith ("--profile=")) settingsProfile = juce::File::createLegalFileName (arg.fromFirstOccurrenceOf ("=", false, false).unquoted()).replaceCharacter (' ', '-');
        switchTest = commandLine.contains ("--switch-test");
        navTest = commandLine.contains ("--nav-test");
        receiveAtStart = commandLine.contains ("--receive");
        for (const auto& arg : juce::StringArray::fromTokens (commandLine, true))
            if (arg.startsWith ("--log=")) statusLogPath = arg.fromFirstOccurrenceOf ("=", false, false).unquoted();
        juce::String measure;
        for (const auto& arg : juce::StringArray::fromTokens (commandLine, true))
            if (arg.startsWith ("--measure=")) measure = arg.fromFirstOccurrenceOf ("=", false, false).unquoted();
        int station = -1;
        for (const auto& arg : juce::StringArray::fromTokens (commandLine, true))
            if (arg.startsWith ("--station=")) station = arg.fromFirstOccurrenceOf ("=", false, false).getIntValue();
        juce::String output;                                  // --output=NAME (test aid): use this output device, ignore the saved one
        for (const auto& arg : juce::StringArray::fromTokens (commandLine, true))
            if (arg.startsWith ("--output=")) output = arg.fromFirstOccurrenceOf ("=", false, false).unquoted();
            else if (arg.startsWith ("--snapshot=")) output = "snapshot:" + arg.fromFirstOccurrenceOf ("=", false, false).unquoted();
        window = std::make_unique<Window> (measure, commandLine.contains ("--mute") || output.startsWith ("snapshot:"), station, output);
    }
    void shutdown() override { window = nullptr; }
    void systemRequestedQuit() override { quit(); }

private:
    struct Window final : juce::DocumentWindow
    {
        Window (const juce::String& measure, bool muted, int station, const juce::String& output) : DocumentWindow ("WILDBAND   build " WILDBAND_BUILD_SHORT, kBack, DocumentWindow::closeButton | DocumentWindow::minimiseButton)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent (measure, muted, station, output), true);
            setResizable (true, false);
            setResizeLimits (kMinWidth, kMinHeight, 1600, kMaxHeight);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<Window> window;
};
} // namespace

START_JUCE_APPLICATION (App)

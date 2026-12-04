// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// RP-12, the standalone: settings saved before Rings became the resonator (tests/fixtures/pre-rings-state/standalone.settings) load with every field.
// The real MainComponent, never shown and muted (so it never saves), on a settings profile of its own that is written and removed here.
//   wildband_settings_check /path/standalone.settings          (built with -fno-access-control: it reads the app's own members)
#include <juce_audio_utils/juce_audio_utils.h>
#undef START_JUCE_APPLICATION
#define START_JUCE_APPLICATION(X)
#include "../src/Main.cpp"

#include <cstdio>

using namespace wildband;
static int fails = 0, n = 0;
static void check (bool ok, const juce::String& s) { ++n; fails += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", s.toRawUTF8()); }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File fixture (argc > 1 ? juce::String (argv[1]) : juce::String());
    if (! fixture.existsAsFile()) { std::printf ("usage: wildband_settings_check /path/standalone.settings\n"); return 2; }
    setenv ("WILDBAND_TEST_INPUT", "1", 1);      // an injected signal in the radio's place
    settingsProfile = "rp12-check";
    juce::PropertiesFile::Options o;          // as MainComponent's
    o.applicationName = "WILDBAND-" + settingsProfile; o.filenameSuffix = "settings"; o.osxLibrarySubFolder = "Application Support";
    const auto path = o.getDefaultFile();
    struct Case { const char* name; int lab, model, dissolve; };
    for (const auto& k : { Case { "as saved (LAB voice 4, Rings sympathetic)", -1, 1, 0 }, Case { "LAB voice 0, the original resonator", 0, 0, 0 }, Case { "LAB voice 2, Dissolve into it", 2, 0, 2 }, Case { "LAB voice 5", 5, 2, 0 } })
    {
        auto text = fixture.loadFileAsString();
        if (k.lab >= 0) text = text.replace ("name=\"labVoice\" val=\"4\"", "name=\"labVoice\" val=\"" + juce::String (k.lab) + "\"");
        if (path.existsAsFile()) { check (false, "the check's own profile exists already: " + path.getFullPathName()); return 1; }
        path.replaceWithText (text);
        {
            MainComponent m ({}, true, -1, {});
            m.stopTimer();
            m.instrument.radio.resume ({});
            const juce::String who = juce::String (k.name) + ": ";
            check (m.instrument.model.load() == k.model && m.instrument.dissolve.load() == k.dissolve && m.models.getSelectedId() == k.model + 1,
                   who + "model " + juce::String (m.instrument.model.load()) + ", DISSOLVE " + juce::String (m.instrument.dissolve.load()) + ", selector " + juce::String (m.models.getSelectedId() - 1));
            if (k.lab < 0)
            {
                for (int i = 0; i < kNumParams; ++i)
                    if (i != kLevel) check (std::abs (m.instrument.params[(size_t) i].load() - (float) (i + 1) / 11.0f) < 1.0e-4f, who + paramNames[i] + " " + juce::String (m.instrument.params[(size_t) i].load(), 4));
                check (m.instrument.ccMap[21].load() == kFeedback && m.instrument.ccMap[22].load() == kDrift && m.instrument.ccMap[23].load() == kShape, who + "CC 21, 22, 23 on FEEDBACK, DRIFT, SHAPE");
                check (m.instrument.ccMap[30].load() == Instrument::kActionNext && m.instrument.noteMap[40].load() == Instrument::kActionPreset + 2, who + "CC 30 is NEXT, note 40 is preset 3");
                check (m.patch.graph.size() == 7, who + juce::String (m.patch.graph.size()) + " cables");
                juce::String depths;
                for (int in = kFirstInput; in < kResInputsEnd; ++in) if (ports[in].type == PortType::CV) depths << juce::roundToInt (100.0f * m.patch.graph.depthInto (in)) << " ";
                check (depths.trim() == "75 50 25 -50 0 -100", who + "depths (PITCH, SHAPE, TONE, STRIKE, DRIFT, FEEDBACK) " + depths.trim());
                for (int i = 0; i < kNumStations; ++i) check (m.stations[(size_t) i].url == "http://127.0.0.1:8765/" + juce::String (i + 1), who + "station " + juce::String (i + 1));
            }
        }
        path.deleteFile();
    }
    // MT-7..MT-9, MC-10: the standalone's saved MIDI numbers are read strictly (docs/p1/MIDI-TARGETS.md)
    {
        auto line = [] (const juce::String& key, const juce::String& value) { return "  <VALUE name=\"" + key + "\" val=\"" + value + "\"/>\n"; };
        juce::String text ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\n<PROPERTIES>\n");
        text << line (juce::String ("cc") + paramNames[kTune], "abc") << line (juce::String ("cc") + paramNames[kPitch], "")
             << line (juce::String ("cc") + paramNames[kShape], "07") << line (juce::String ("cc") + paramNames[kTone], "128")
             << line (juce::String ("cc") + paramNames[kCouple], "120") << line (juce::String ("cc") + paramNames[kMix], "5x")
             << line (juce::String ("cc") + paramNames[kDrift], "23") << line (juce::String ("cc") + paramNames[kLevel], "0")
             << line ("ccAction0", "x") << line ("noteAction0", "-5") << line ("ccAction1", "31") << line ("noteAction2", "0")
             << line ("noteAction3", "00") << line ("ccAction4", "4294967319") << "</PROPERTIES>\n";
        path.replaceWithText (text);
        {
            MainComponent m ({}, true, -1, {});
            m.stopTimer();
            m.instrument.radio.resume ({});
            juce::StringArray w;
            for (int n = 0; n < 128; ++n)
            {
                if (const int t = m.instrument.ccMap[(size_t) n].load(); t >= 0) w.add ("c" + juce::String (n) + "=" + juce::String (t));
                if (const int t = m.instrument.noteMap[(size_t) n].load(); t >= 0) w.add ("n" + juce::String (n) + "=" + juce::String (t));
            }
            const juce::String expected = "c0=" + juce::String ((int) kLevel) + " n0=" + juce::String ((int) Instrument::kActionPreset)
                                        + " c23=" + juce::String ((int) kDrift) + " c31=" + juce::String ((int) Instrument::kActionNext);
            check (w.joinIntoString (" ") == expected, "MC-10 the standalone's settings: malformed, out-of-range and CC 120 values map nothing; CC 0 and note 0 still map when saved: "
                                                       + w.joinIntoString (" ") + " (expected " + expected + ")");
        }
        path.deleteFile();
    }
    // R8: the choices every shell offers. What opens with nothing saved, with R7's file, with choices saved, with nonsense (docs/p1/RINGS-R8.md)
    const juce::File r7 = fixture.getParentDirectory().getSiblingFile ("r7-settings").getChildFile ("standalone.settings");
    check (r7.existsAsFile(), "R7's settings are there: " + r7.getFullPathName());
    const juce::String empty ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\n<PROPERTIES/>\n");
    auto with = [] (juce::String text, std::initializer_list<std::pair<const char*, int>> values)
    {
        for (const auto& [key, value] : values)
        {
            const auto line = juce::String ("  <VALUE name=\"") + key + "\" val=\"" + juce::String (value) + "\"/>\n";
            if (text.contains ("<PROPERTIES/>")) text = text.replace ("<PROPERTIES/>", "<PROPERTIES>\n</PROPERTIES>");
            text = text.replace ("</PROPERTIES>", line + "</PROPERTIES>");
        }
        return text;
    };
    const auto old = fixture.loadFileAsString();
    struct Choice { const char* name; juce::String text; int model, dissolve, decay, drift; };
    const Choice choices[] = { { "nothing saved, a new instrument", empty, 0, 4, 0, 0 },
                               { "saved before Rings", old, 1, 0, 0, 0 },
                               { "saved by R7 (its LAB choices were comparisons and are left behind)", r7.loadFileAsString(), 2, 3, 0, 0 },
                               { "saved by R8", with (old, { { "model", 0 }, { "dissolve", 2 }, { "feedbackMode", 1 }, { "driftMode", 1 } }), 0, 2, 1, 1 },
                               { "saved by R8, DISSOLVE off", with (old, { { "dissolve", 0 } }), 1, 0, 0, 0 },
                               { "nonsense", with (old, { { "model", 9 }, { "dissolve", -3 }, { "feedbackMode", 2 }, { "driftMode", -1 } }), 0, 0, 0, 0 } };
    for (const auto& k : choices)
    {
        path.replaceWithText (k.text);
        {
            MainComponent m ({}, true, -1, {});
            m.stopTimer();
            m.instrument.radio.resume ({});
            const auto& i = m.instrument;
            const juce::String who = juce::String (k.name) + ": ";
            check (i.model.load() == k.model && i.dissolve.load() == k.dissolve && i.decay.load() == k.decay && i.drift.load() == k.drift, who + "model " + juce::String (i.model.load()) + ", DISSOLVE " + juce::String (i.dissolve.load()) + ", FEEDBACK " + juce::String (i.decay.load()) + ", DRIFT " + juce::String (i.drift.load()));
            check (m.places.getSelectedId() == k.dissolve + 1 && m.feedbackModes.getSelectedId() == k.decay + 1 && m.driftModes.getSelectedId() == k.drift + 1, who + "the selectors show it");
            {   // RM-16: settings from before ROOM open with it off and its nine at their migration defaults
                int wrong = i.spaceOn.load() != 0 || m.room.on.getToggleState();
                for (int q = 0; q < kNumSpaceParams; ++q) wrong += ! juce::exactlyEqual (i.space[(size_t) q].load(), spaceParamDefaults[q]) || std::abs (m.room.knobs[(size_t) q].getValue() - spaceParamDefaults[q]) > 1.0e-6;
                check (wrong == 0, who + "RM-16 ROOM off, its nine at their defaults, as its panel shows (" + juce::String (wrong) + " wrong)");
            }
            {   // cross-format: the standalone plays the engine's own samples, with the centre, the loop and STRIKE's response that are played, whatever a LAB had saved
                auto& instrument = m.instrument;
                instrument.prepareForHost (48000.0, 256);
                instrument.params[kLevel] = 0.5f; instrument.params[kCouple] = 0.8f;
                instrument.plans.publish (RoutingPlan::fromGraph (Graph::defaultPatch()));
                Engine engine, held;
                engine.prepare (48000.0); held.prepare (48000.0);
                TestSource source, local;
                source.prepare (48000.0); local.prepare (48000.0);
                Controls c;
                for (int q = 0; q < kNumParams; ++q) c.p[q] = instrument.params[(size_t) q].load();
                c.detune = dial (c.p[kTune], kNumStations).offCentre;
                c.model = k.model; c.dissolve = k.dissolve; c.decay = k.decay; c.drift = k.drift;
                c.stereo = Controls::kPlayedStereo; c.strum = Controls::kPlayedStrum; c.strikeResponse = Controls::kPlayedStrikeResponse;
                auto other = c;
                other.strikeResponse = 0;
                std::vector<float> x (256), y (256), l (256), r (256), hl (256), hr (256), ol (256), orr (256);
                size_t differ = 0, control = 0;
                for (int b = 0; b < 750; ++b)
                {
                    for (auto& v : x) v = source.next();
                    for (auto& v : y) v = local.next();
                    const juce::ScopedNoDenormals mode;      // as the shells do
                    engine.process (x.data(), x.data(), y.data(), l.data(), r.data(), 256, c);
                    held.process (x.data(), x.data(), y.data(), hl.data(), hr.data(), 256, other);
                    float* out[2] = { ol.data(), orr.data() };
                    instrument.renderForHost (out, 2, 256);
                    for (size_t q = 0; q < 256; ++q) { differ += ol[q] != l[q] || orr[q] != r[q]; control += hl[q] != l[q]; }
                }
                check (differ == 0 && control > 10000, who + "it plays the engine's own samples, STRIKE's response Organic, the centre and DISSOLVE's loop as played (" + juce::String ((int) differ) + " differ in 4 s; Held would in " + juce::String ((int) control) + ")");
            }
        }
        path.deleteFile();
    }
    {   // operated, saved and loaded again
        path.replaceWithText (empty);
        for (int round = 0; round < 2; ++round)
        {
            MainComponent m ({}, true, -1, {});
            m.stopTimer();
            m.instrument.radio.resume ({});
            if (round == 0)
            {
                m.places.setSelectedId (4, juce::sendNotificationSync); m.feedbackModes.setSelectedId (2, juce::sendNotificationSync); m.driftModes.setSelectedId (2, juce::sendNotificationSync);
                check (m.settingsDirty, "operating a selector marks the settings for saving");
                {
                    MainComponent::AudioSettings dialog (m);      // RM-17: the audio settings name the microphone MIC, never ROOM
                    check (dialog.label.getText() == "MIC input" && ! dialog.note.getText().contains ("ROOM") && dialog.note.getText().contains ("MIC"),
                           "RM-17 the audio settings call the microphone's input MIC: \"" + dialog.label.getText() + "\", \"" + dialog.note.getText() + "\"");
                }
                m.settingsDirty = false;      // ROOM (RM-16): its switch and a knob operated, a controller mapped to SIZE
                m.room.on.setToggleState (true, juce::dontSendNotification);
                m.room.on.onClick();
                m.room.knobs[kTime].setValue (0.9, juce::sendNotificationSync);
                m.instrument.ccMap[44] = (int8_t) (Instrument::kSpaceTarget + kSize);
                check (m.settingsDirty && m.instrument.spaceOn.load() == 1 && juce::exactlyEqual (m.instrument.space[kTime].load(), 0.9f), "RM-16 ROOM's switch and knobs act on the instrument and mark the settings for saving");
                const_cast<bool&> (m.transient) = false;
                m.saveSettings();
                const_cast<bool&> (m.transient) = true;
            }
            check (m.instrument.dissolve.load() == 3 && m.instrument.decay.load() == 1 && m.instrument.drift.load() == 1, round == 0 ? "the selectors act on the instrument" : "and are there again when it opens");
            if (round == 1)
                check (m.instrument.spaceOn.load() == 1 && m.room.on.getToggleState() && juce::exactlyEqual (m.instrument.space[kTime].load(), 0.9f) && std::abs (m.room.knobs[kTime].getValue() - 0.9) < 1.0e-6
                       && m.instrument.ccMap[44].load() == Instrument::kSpaceTarget + kSize, "RM-16 and ROOM on, TIME at 0.9 and CC 44 on SIZE are there again, as its panel shows");
        }
        path.deleteFile();
    }
    std::printf ("%d checks, %d failed\n", n, fails);
    return fails;
}

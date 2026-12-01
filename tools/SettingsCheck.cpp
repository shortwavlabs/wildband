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
    settingsProfile = "rp12-check";
    juce::PropertiesFile::Options o;          // as MainComponent's
    o.applicationName = "WILDBAND-" + settingsProfile; o.filenameSuffix = "settings"; o.osxLibrarySubFolder = "Application Support";
    const auto path = o.getDefaultFile();
    if (argc > 2 && juce::String (argv[2]).startsWith ("save="))      // how tests/fixtures/r7-settings was made, by R7's build: the fixture loaded, R7's LAB choices made, and the app's own saveSettings()
    {
        if (path.existsAsFile()) { std::printf ("the check's own profile exists already\n"); return 1; }
        path.replaceWithText (fixture.loadFileAsString());
        {
            MainComponent m ({}, true, -1, {});
            m.stopTimer();
            m.instrument.radio.resume ({});
            m.instrument.model = 2; m.instrument.dissolve = 3; m.instrument.staging = 0; m.instrument.strum = 1; m.instrument.stereo = 3; m.instrument.decay = 1; m.instrument.drift = 2;
            const_cast<bool&> (m.transient) = false;
            m.saveSettings();
            const_cast<bool&> (m.transient) = true;
            m.settings.getUserSettings()->removeValue ("audio");      // this machine's devices are nobody's business
            m.settings.getUserSettings()->saveIfNeeded();
            path.copyFileTo (juce::File (juce::String (argv[2]).substring (5)));
        }
        path.deleteFile();
        return 0;
    }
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
                check (m.instrument.strikeResponse.load() == 1, who + "STRIKE response B");
                check (m.patch.graph.size() == 7, who + juce::String (m.patch.graph.size()) + " cables");
                juce::String depths;
                for (int in = kFirstInput; in < kNumPorts; ++in) if (ports[in].type == PortType::CV) depths << juce::roundToInt (100.0f * m.patch.graph.depthInto (in)) << " ";
                check (depths.trim() == "75 50 25 -50 0 -100", who + "depths (PITCH, SHAPE, TONE, STRIKE, DRIFT, FEEDBACK) " + depths.trim());
                for (int i = 0; i < kNumStations; ++i) check (m.stations[(size_t) i].url == "http://127.0.0.1:8765/" + juce::String (i + 1), who + "station " + juce::String (i + 1));
            }
        }
        path.deleteFile();
    }
    // R7's LAB: what is usual where nothing was saved, the saved choice where one was, and nothing out of range
    struct Lab { const char* name; const char* extra; int staging, strum, stereo, decay, drift; };
    for (const auto& k : { Lab { "LAB, nothing saved", "", 1, 1, 1, 0, 0 }, Lab { "LAB, saved", "saved", 0, 1, 2, 1, 0 }, Lab { "LAB, nonsense", "nonsense", 0, 2, 3, 1, 2 } })
    {
        auto text = fixture.loadFileAsString();
        const juce::String e (k.extra);
        static const char* const keys[] = { "labStaging", "labStrum", "labStereo", "labDecay", "labDrift" };
        static const int saved[] = { 0, 1, 2, 1, 0 };
        for (int i = 0; i < 5 && e.isNotEmpty(); ++i)
            text = text.replace ("</PROPERTIES>", juce::String ("  <VALUE name=\"") + keys[i] + "\" val=\"" + (e == "saved" ? juce::String (saved[i]) : juce::String (i == 0 ? "-9" : "99")) + "\"/>\n</PROPERTIES>");
        path.replaceWithText (text);
        {
            MainComponent m ({}, true, -1, {});
            m.stopTimer();
            m.instrument.radio.resume ({});
            const auto& i = m.instrument;
            check (i.staging.load() == k.staging && i.strum.load() == k.strum && i.stereo.load() == k.stereo && i.decay.load() == k.decay && i.drift.load() == k.drift,
                   juce::String (k.name) + ": levels " + juce::String (i.staging.load()) + ", hits " + juce::String (i.strum.load()) + ", centre " + juce::String (i.stereo.load()) + ", FEEDBACK " + juce::String (i.decay.load()) + ", DRIFT " + juce::String (i.drift.load()));
        }
        path.deleteFile();
    }
    std::printf ("%d checks, %d failed\n", n, fails);
    return fails;
}

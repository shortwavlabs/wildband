// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// RP-12, the standalone: settings saved before Rings became the resonator (tests/fixtures/pre-rings-state/standalone.settings) load with every field.
// SRT-01 to SRT-08 (docs/p1/STANDALONE-RECEIVE.md): RECEIVE in the standalone, against a listener on 127.0.0.1 that sees each connection.
// KR-07 to KR-09 (docs/p1/KORUPT.md): KORUPT's settings, migration, the original never saved, and its MIDI targets.
// LI-06, LI-08, LP-13 (docs/p1/LOOP.md): LOOP's knobs and MIDI targets in the settings, and no audio in them.
// The real MainComponent, never shown and muted (so it never saves), on a settings profile of its own that is written and removed here.
//   wildband_settings_check /path/standalone.settings          (built with -fno-access-control: it reads the app's own members)
#include <juce_audio_utils/juce_audio_utils.h>
#undef START_JUCE_APPLICATION
#define START_JUCE_APPLICATION(X)
#include "../src/Main.cpp"
#include "../tests/DemoPatches.h"

#include <cstdio>

using namespace wildband;
static int fails = 0, n = 0;
static void check (bool ok, const juce::String& s) { ++n; fails += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", s.toRawUTF8()); }

#if __has_include("../src/StandaloneReceiver.h")
 #define SRT_RECEIVER 1      // the change is built; without it, only the cases the old standalone can be asked run (its negative control)
#else
 #define SRT_RECEIVER 0
#endif

/** Stations at 127.0.0.1: every connection made to them is counted, with the path it asks for. A connection is held
    open (nothing is ever sent back), so the receiver waits on it rather than retrying. */
struct Listener final : juce::Thread
{
    juce::StreamingSocket socket;
    std::vector<std::unique_ptr<juce::StreamingSocket>> held;
    juce::CriticalSection lock;
    juce::StringArray paths;
    Listener() : Thread ("SRT listener") { socket.createListener (0, "127.0.0.1"); startThread(); }
    ~Listener() override { signalThreadShouldExit(); stopThread (3000); socket.close(); }
    int port() const { return socket.getBoundPort(); }
    int count() const { const juce::ScopedLock sl (lock); return paths.size(); }
    juce::String last() const { const juce::ScopedLock sl (lock); return paths.isEmpty() ? juce::String() : paths[paths.size() - 1]; }
    void clear() { const juce::ScopedLock sl (lock); paths.clear(); }
    void run() override
    {
        while (! threadShouldExit())
        {
            if (socket.waitUntilReady (true, 50) != 1) continue;
            std::unique_ptr<juce::StreamingSocket> c (socket.waitForNextConnection());
            if (c == nullptr) continue;
            juce::String path ("?");
            char buffer[1024] = {};
            if (c->waitUntilReady (true, 1000) == 1 && c->read (buffer, (int) sizeof (buffer) - 1, false) > 0)
                path = juce::String (buffer).upToFirstOccurrenceOf ("\r", false, false).fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false);
            { const juce::ScopedLock sl (lock); paths.add (path); }
            held.push_back (std::move (c));
        }
        held.clear();
    }
};

/** The standalone's own 30 Hz work, as its timer does it (the audio device is never opened: `ticks` is past the
    moment that opens it), with the message loop running in between. */
static void pumpFor (MainComponent& m, double seconds)
{
    const double until = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0;
    do { m.timerCallback(); juce::MessageManager::getInstance()->runDispatchLoopUntil (33); } while (juce::Time::getMillisecondCounterHiRes() < until);
}
/** Waits up to `seconds` for a connection; true if one came. */
static bool connectionWithin (MainComponent& m, Listener& l, double seconds)
{
    const double until = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0;
    do { pumpFor (m, 0.05); if (l.count() > 0) return true; } while (juce::Time::getMillisecondCounterHiRes() < until);
    return false;
}
#if SRT_RECEIVER
static void pressReceive (MainComponent& m, bool on) { m.receiveButton.setToggleState (on, juce::dontSendNotification); m.receiveButton.onClick(); }
#endif

static void standaloneReceive (const juce::File& path, const juce::File& fixture)
{
    std::printf ("SRT, RECEIVE in the standalone (docs/p1/STANDALONE-RECEIVE.md)%s\n", SRT_RECEIVER ? "" : ": the build before the change, only what it can be asked");
    Listener listener;
    const juce::String base = "http://127.0.0.1:" + juce::String (listener.port()) + "/";
    check (listener.port() > 0, "the listener is open on 127.0.0.1:" + juce::String (listener.port()));
    auto line = [] (const juce::String& key, const juce::String& value) { return "  <VALUE name=\"" + key + "\" val=\"" + value + "\"/>\n"; };
    juce::String ours;
    for (int i = 0; i < kNumStations; ++i) ours << line ("station" + juce::String (i) + "name", "test " + juce::String (i + 1)) << line ("station" + juce::String (i) + "url", base + juce::String (i + 1));
    auto settings = [&] (const juce::String& extra) { return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\n<PROPERTIES>\n" + ours + extra + "</PROPERTIES>\n"; };
    auto open = [&] (const juce::String& text)
    {
        path.replaceWithText (text);
        auto m = std::make_unique<MainComponent> (juce::String(), true, -1, juce::String());
        m->stopTimer();
        m->ticks = 100;                                       // past the tick that opens the audio device
        m->instrument.prepareForHost (48000.0, 256);          // the receiver treats this as audio running
        return m;
    };

    // SRT-01: start-up. Nothing saved but the stations; the fixtures of earlier builds; a file that holds a "receive" key
    const auto r7 = fixture.getParentDirectory().getSiblingFile ("r7-settings").getChildFile ("standalone.settings");
    struct Start { const char* name; juce::String text; };
    const Start starts[] = { { "nothing saved but the stations", settings ({}) },
                             { "saved before Rings", fixture.loadFileAsString().replace ("http://127.0.0.1:8765/", base) },
                             { "saved by R7", r7.loadFileAsString().replace ("http://127.0.0.1:8765/", base) },
                             { "a \"receive\" key saved as 1", settings (line ("receive", "1") + line ("RECEIVE", "1")) } };
    for (const auto& k : starts)
    {
        listener.clear();
        auto m = open (k.text);
        pumpFor (*m, 1.5);
        const int made = listener.count();
       #if SRT_RECEIVER
        check (made == 0 && ! m->receiver.receiving(), "SRT-01 start-up, " + juce::String (k.name) + ": RECEIVE off, " + juce::String (made) + " connections in 1.5 s with audio running");
        pressReceive (*m, true);
        check (connectionWithin (*m, listener, 1.0), "SRT-01 positive control: RECEIVE on, a connection within 1 s (" + listener.last() + ")");
       #else
        check (made == 0, "SRT-01 start-up, " + juce::String (k.name) + ": " + juce::String (made) + " connections in 1.5 s (" + listener.last() + ")");
       #endif
        m.reset();
    }

    // SRT-03: station navigation with RECEIVE off; the selection follows every gesture
    {
        listener.clear();
        auto m = open (settings (line ("paramTUNE", juce::String (dialCentre (0, kNumStations)))));
        pumpFor (*m, 0.3);
        juce::StringArray seen;
        auto after = [&] (const char* what, int expected)
        {
            pumpFor (*m, 0.5);
            seen.add (juce::String (what) + " -> " + juce::String (m->tuned + 1) + (m->tuned == expected ? "" : " (expected " + juce::String (expected + 1) + ")"));
            return m->tuned == expected;
        };
        int right = 0;
        m->nav[1].onClick();                                                    right += after ("NEXT", 1);
        m->nav[0].onClick();                                                    right += after ("PREVIOUS", 0);
        m->dialView.onPick (3);                                                 right += after ("the dial, station 4", 3);
        m->instrument.navSteps.fetch_add (1);                                   right += after ("NEXT by MIDI", 4);
        m->instrument.presetRequest = 2;                                        right += after ("preset 3 by MIDI", 2);
        m->instrument.params[kTune] = dialCentre (5, kNumStations);             right += after ("TUNE moved to station 6 and rested", 5);
        m->urlEditor.setText (base + "9", false); m->applyUrl();               right += after ("a new address for station 6", 5);
        pumpFor (*m, 1.0);
        const int made = listener.count();
        check (right == 7, "SRT-03 the selection follows each gesture: " + seen.joinIntoString (", "));
        check (made == 0, "SRT-03 with RECEIVE off: " + juce::String (made) + " connections over those seven gestures (" + listener.last() + ")");
       #if SRT_RECEIVER
        // SRT-04: RECEIVE on connects, to the station selected (its new address)
        listener.clear();
        pressReceive (*m, true);
        const bool came = connectionWithin (*m, listener, 1.0);
        check (came && listener.last() == "/9" && m->receiver.receiving(), "SRT-04 RECEIVE on: a connection within 1 s, to " + listener.last() + " (the selected station's address is /9)");
        // SRT-05: RECEIVE off disconnects at once; nothing more
        pressReceive (*m, false);
        pumpFor (*m, 0.1);
        const bool idle = m->instrument.radio.state() == Radio::State::Idle;
        pumpFor (*m, 0.3);
        listener.clear();
        pumpFor (*m, 1.5);
        check (idle && ! m->receiver.receiving() && listener.count() == 0, juce::String ("SRT-05 RECEIVE off: the receiver ") + (idle ? "idle" : "NOT idle") + " within 0.1 s; " + juce::String (listener.count()) + " connections over the next 1.5 s");
        // a station chosen while RECEIVE is on retunes to it (unchanged)
        pressReceive (*m, true);
        connectionWithin (*m, listener, 1.0);
        listener.clear();
        m->dialView.onPick (1);
        check (connectionWithin (*m, listener, 1.5) && listener.last() == "/2", "SRT-04 while on, a station picked on the dial is tuned to: " + listener.last());
       #endif
        m.reset();
    }
   #if SRT_RECEIVER
    // SRT-02: the RECEIVE mapping is configuration: saved and restored; RECEIVE itself is not
    {
        listener.clear();
        auto m = open (settings (line ("receiveCc", "30")));
        const auto mapped = m->receiver.mapping.current();
        pumpFor (*m, 1.5);
        check (mapped.cc == 30 && ! m->receiver.receiving() && listener.count() == 0, "SRT-02 a saved mapping (CC 30) is restored, RECEIVE off, " + juce::String (listener.count()) + " connections");
        m.reset();
        auto strict = open (settings (line ("receiveCc", "120") + line ("receiveNote", "07")));
        const auto none = strict->receiver.mapping.current();
        check (none.cc < 0 && none.note < 0, "SRT-02 read strictly: CC 120 and \"07\" map nothing (MT-7 to MT-9)");
        strict.reset();
    }
    // SRT-06: PANIC, by its button and by CC 120, revokes RECEIVE; station gestures do not bring it back; RECEIVE does
    for (const bool midi : { false, true })
    {
        const juce::String how = midi ? "CC 120" : "the PANIC button";
        listener.clear();
        auto m = open (settings ({}));
        pressReceive (*m, true);
        const bool on = connectionWithin (*m, listener, 1.0);
        if (midi) m->receiver.handleIncomingMidiMessage (nullptr, juce::MidiMessage::allSoundOff (1));
        else m->panicButton.onClick();
        pumpFor (*m, 0.1);
        const bool idle = m->instrument.radio.state() == Radio::State::Idle, off = ! m->receiver.receiving() && ! m->receiveButton.getToggleState();
        pumpFor (*m, 0.3);
        listener.clear();
        m->nav[1].onClick(); pumpFor (*m, 0.4);
        m->dialView.onPick (4); pumpFor (*m, 0.4);
        m->instrument.params[kTune] = dialCentre (2, kNumStations); pumpFor (*m, 0.7);
        check (on && idle && off && listener.count() == 0 && ! m->receiver.receiving(), "SRT-06 " + how + " while receiving: RECEIVE " + (off ? "off" : "STILL ON") + ", the receiver " + (idle ? "idle" : "NOT idle")
                                                                                         + " within 0.1 s; then NEXT, a dial pick and TUNE moved: " + juce::String (listener.count()) + " connections");
        pressReceive (*m, true);
        check (connectionWithin (*m, listener, 1.0) && listener.last() == "/3", "SRT-06 " + how + ": then RECEIVE on connects, to the station selected since (" + listener.last() + ")");
        m.reset();
    }
    // SRT-07: RECEIVE's LEARN and its control; ordinary MIDI connects nothing
    {
        listener.clear();
        auto m = open (settings ({}));
        auto midi = [&] (const juce::MidiMessage& e) { m->receiver.handleIncomingMidiMessage (nullptr, e); pumpFor (*m, 0.1); };
        m->receiveLearn.onClick();
        midi (juce::MidiMessage::controllerEvent (1, 30, 127));
        const bool learnt = m->receiver.mapping.cc() == 30 && ! m->receiver.receiving();
        midi (juce::MidiMessage::controllerEvent (1, 30, 0));
        pumpFor (*m, 0.5);
        check (learnt && listener.count() == 0, "SRT-07 LEARN then CC 30: mapped; the teaching message toggles nothing (" + juce::String (listener.count()) + " connections)");
        midi (juce::MidiMessage::controllerEvent (1, 30, 127));
        const bool pressedOn = m->receiver.receiving() && m->receiveButton.getToggleState();
        check (pressedOn && connectionWithin (*m, listener, 1.0), "SRT-07 CC 30 rising through 64: RECEIVE on, and a connection");
        midi (juce::MidiMessage::controllerEvent (1, 30, 0));
        midi (juce::MidiMessage::controllerEvent (1, 30, 127));
        pumpFor (*m, 0.1);
        const bool pressedOff = ! m->receiver.receiving() && m->instrument.radio.state() == Radio::State::Idle;
        pumpFor (*m, 0.3);
        listener.clear();
        m->instrument.ccMap[31] = (int8_t) Instrument::kActionNext;
        const int before = m->tuned;
        for (int k = 0; k < 3; ++k) { midi (juce::MidiMessage::noteOn (1, 48 + k, (juce::uint8) 100)); midi (juce::MidiMessage::noteOff (1, 48 + k)); midi (juce::MidiMessage::controllerEvent (1, 7, 20 * k)); }
        midi (juce::MidiMessage::controllerEvent (1, 31, 0)); midi (juce::MidiMessage::controllerEvent (1, 31, 127));
        pumpFor (*m, 1.0);
        check (pressedOff && m->tuned == (before + 1) % kNumStations && listener.count() == 0, "SRT-07 pressed again: RECEIVE off, idle; then notes, CC 7 and CC 31 (mapped to NEXT, which moved the selection to "
                                                                                              + juce::String (m->tuned + 1) + "): " + juce::String (listener.count()) + " connections");
        m.reset();
    }
   #endif
    // SRT-08: LOCAL and the other modules play with RECEIVE off and no radio
    {
        listener.clear();
        auto m = open (settings ({}));
        auto& i = m->instrument;
        i.plans.publish (RoutingPlan::fromGraph ([] { Graph g = Graph::defaultPatch(); g.disconnect (kRadioAudioOut, kResAudioIn); g.connect (kLocalAudioOut, kResAudioIn); return g; }()));
        i.params[kLevel] = 0.7f;
        i.spaceOn = 1;
        std::vector<float> l (256), r (256);
        double e = 0;
        for (int b = 0; b < 375; ++b)       // 2 s
        {
            float* out[2] = { l.data(), r.data() };
            const juce::ScopedNoDenormals mode;
            i.renderForHost (out, 2, 256);
            if (b >= 188) for (size_t q = 0; q < 256; ++q) e += (double) l[q] * l[q] + (double) r[q] * r[q];
            if (b % 12 == 0) pumpFor (*m, 0.0);
        }
        const double db = 10.0 * std::log10 (e / (2.0 * 187 * 256) + 1e-30);
        pumpFor (*m, 0.5);
        check (db > -50.0 && listener.count() == 0, "SRT-08 LOCAL into IN, ROOM on, RECEIVE off: the output at " + juce::String (db, 1) + " dB RMS; " + juce::String (listener.count()) + " connections");
        m.reset();
    }
    path.deleteFile();
}

static std::vector<float> pattern;      // LP-13: captured frames, as the reel holds them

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
    // UI-09 without a window (docs/p2/ROUTING.md, section 12.3; development evidence before the hands-off run): the standalone's
    // patch field's own mouse handlers, called as a window would call them - a double-click on IN 1, twice; the dashed normal
    // dragged from IN 1 to IN 2; another dragged off DELAY's input and dropped back on it - and KORUPT's buttons as a click
    // leaves them; the standalone's plan following. wildband_editor_check delivers real events through a window (UI-09 proper).
    {
        path.replaceWithText ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\n<PROPERTIES/>\n");
        MainComponent m ({}, true, -1, {});
        m.stopTimer();
        m.instrument.radio.resume ({});
        auto& bay = m.patch;
        auto& field = static_cast<juce::Component&> (bay);
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        const auto event = [&] (juce::Point<float> at, juce::Point<float> down, int clicks, bool dragged)
        { return juce::MouseEvent (source, at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &bay, &bay, now, down, now, clicks, dragged); };
        const auto planned = [&]
        {
            const auto want = RoutingPlan::fromGraph (bay.graph), got = m.instrument.plans.read();
            for (int i = 0; i < kNumInputs; ++i) if (std::memcmp (got.source[i], want.source[i], sizeof (want.source[i])) != 0 || ! juce::exactlyEqual (got.depth[i], want.depth[i])) return false;
            return true;
        };
        const auto twice = [&] (juce::Point<float> at)
        {
            field.mouseDown (event (at, at, 1, false));
            field.mouseUp (event (at, at, 1, false));
            field.mouseDown (event (at, at, 2, false));
            field.mouseDoubleClick (event (at, at, 2, false));
            field.mouseUp (event (at, at, 2, false));
        };
        const auto stroke = [&] (juce::Point<float> a, juce::Point<float> b)
        {
            field.mouseDown (event (a, a, 1, false));
            for (int i = 1; i <= 12; ++i) field.mouseDrag (event (a + (b - a) * ((float) i / 12.0f), a, 1, true));
            field.mouseUp (event (b, a, 1, true));
        };
        const auto in1 = bay.socket (kMixerIn1), in2 = bay.socket (kMixerIn2), delay = bay.socket (kDelayAudioIn);
        const bool before = bay.graph.normalConnected (kMixerIn1) && planned();
        twice (in1);
        const bool off = ! bay.graph.normalConnected (kMixerIn1) && bay.graph.normalConnected (kDelayAudioIn) && planned();
        twice (in1);
        const bool back = bay.graph.normalConnected (kMixerIn1) && planned();
        check (before && off && back, "UI-09 (development, no window) a double-click on IN 1 disconnects its normal, another connects it again; the standalone's plan follows ("
                                          + juce::String ((int) before) + juce::String ((int) off) + juce::String ((int) back) + ")");
        stroke (in1, in2);
        const bool moved = ! bay.graph.normalConnected (kMixerIn1) && bay.graph.cableInto (kMixerIn2) == kResAudioOut && bay.graph.cableInto (kMixerIn1) < 0 && planned();
        check (moved, "UI-09 (development, no window) the dashed normal dragged from IN 1 to IN 2: VOICE OUT cabled into IN 2, channel 1's normal disconnected, the plan following ("
                          + juce::String (savePatch (bay.graph, true)) + ")");
        stroke (delay, delay + juce::Point<float> (40.0f, 30.0f));
        const bool lifted = ! bay.graph.normalConnected (kDelayAudioIn) && planned();
        field.mouseDown (event (delay, delay, 1, false));      // a crossed normal is not picked up: a drag from it starts nothing
        field.mouseUp (event (delay, delay, 1, false));
        stroke (bay.socket (kFilterAudioOut), delay);
        const bool cabled = bay.graph.cableInto (kDelayAudioIn) == kFilterAudioOut && ! bay.graph.normalConnected (kDelayAudioIn) && planned();
        check (lifted && cabled, "UI-09 (development, no window) DELAY's dashed normal dropped in space: disconnected and crossed; then FILTER cabled into DELAY by hand, the normal still disconnected ("
                                     + juce::String ((int) lifted) + juce::String ((int) cabled) + ")");
        const bool wasIn = m.instrument.koruptVoice.load() != 0, wasOn = m.instrument.koruptOn.load() == 1;
        m.korupt.inVoice.setToggleState (! m.korupt.inVoice.getToggleState(), juce::dontSendNotification);      // what a click on a toggling button does, then its onClick
        if (m.korupt.inVoice.onClick) m.korupt.inVoice.onClick();
        m.korupt.on.setToggleState (! m.korupt.on.getToggleState(), juce::dontSendNotification);
        if (m.korupt.on.onClick) m.korupt.on.onClick();
        check ((m.instrument.koruptVoice.load() != 0) == ! wasIn && (m.instrument.koruptOn.load() == 1) == ! wasOn,
               "UI-09 (development, no window) KORUPT's IN VOICE and switch, as a click leaves them, move the standalone's instrument");
        // UI-10 without a window (docs/p2/ROUTING.md, section 13.3, A45; development evidence before the hands-off run), on
        // the same field: MASTER's socket on the field and named, its normal dashed from MIX; a double-click on it, twice; a
        // stroke from REVERB OUT into it; the standalone's plan following. By its ID, so that it compiles before the port exists
        {
            const int kMaster = findPort ("master.audio_in");
            const bool port = kMaster >= 0;
            const bool named = port && std::string (moduleNames[ports[kMaster].module]) == "MASTER" && std::string (ports[kMaster].label) == "IN"
                            && bay.socketAt (bay.socket (kMaster)) == kMaster && field.getLocalBounds().toFloat().contains (bay.socket (kMaster));
            const bool dashed = port && normalled (kMaster) && bay.normalSocket (kMaster) == kMixerMixOut && bay.graph.normalConnected (kMaster) && bay.graph.cableInto (kMaster) < 0;
            check (named && dashed, "UI-10 (development, no window) MASTER's socket on the field, named MASTER and IN, its normal dashed from MIX ("
                                        + juce::String ((int) named) + juce::String ((int) dashed) + ")");
            const auto shot = [&] (const char* name)      // WILDBAND_SHOTS=FOLDER: the field as drawn, for a look (development)
            {
                if (const char* d = std::getenv ("WILDBAND_SHOTS"))
                {
                    juce::FileOutputStream o { juce::File (juce::String (d)).getChildFile (name) };
                    o.setPosition (0); o.truncate();
                    juce::PNGImageFormat().writeImageToStream (field.createComponentSnapshot (field.getLocalBounds(), true, 2.0f), o);
                }
            };
            shot ("ui10-normal.png");
            bool off = false, back = false, cabled = false;
            if (port)
            {
                twice (bay.socket (kMaster));
                off = ! bay.graph.normalConnected (kMaster) && planned();
                twice (bay.socket (kMaster));
                back = bay.graph.normalConnected (kMaster) && planned();
                stroke (bay.socket (kReverbAudioOut), bay.socket (kMaster));
                cabled = bay.graph.cableInto (kMaster) == kReverbAudioOut && planned();
                shot ("ui10-cabled.png");
            }
            check (off && back && cabled, "UI-10 (development, no window) a double-click on MASTER IN disconnects its normal, another connects it again; a stroke from REVERB OUT cables it in; the standalone's plan follows ("
                                              + juce::String ((int) off) + juce::String ((int) back) + juce::String ((int) cabled) + ")");
        }
    }

    // RT-24j (docs/p2/ROUTING.md, section 13.3, A45): a cable into MASTER IN and, apart, its normal disconnected, in the
    // standalone's settings, opened again the same
    {
        const int kMaster = findPort ("master.audio_in");
        Graph cabled = Graph::defaultPatch(), off = Graph::defaultPatch();
        const bool made = cabled.connect (kReverbAudioOut, kMaster) == ConnectError::None && off.setNormal (kMaster, false);
        int same = 0;
        juce::String saved;
        for (const auto* g : { &cabled, &off })
        {
            path.replaceWithText ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\n<PROPERTIES/>\n");
            {
                MainComponent m ({}, true, -1, {});
                m.stopTimer();
                m.instrument.radio.resume ({});
                m.patch.graph = *g;
                m.patch.onChange();
                m.settingsDirty = true;
                const_cast<bool&> (m.transient) = false;
                m.saveSettings();
                const_cast<bool&> (m.transient) = true;
            }
            MainComponent m ({}, true, -1, {});
            m.stopTimer();
            m.instrument.radio.resume ({});
            const auto want = RoutingPlan::fromGraph (*g), got = m.instrument.plans.read();
            bool ok = juce::String (savePatch (m.patch.graph, true)) == juce::String (savePatch (*g, true));
            for (int i = 0; i < kNumInputs; ++i) ok = ok && std::memcmp (got.source[i], want.source[i], sizeof (want.source[i])) == 0 && got.normalOff[i] == want.normalOff[i];
            same += ok;
            saved += (saved.isEmpty() ? "" : " / ") + juce::String (savePatch (m.patch.graph, true));
        }
        check (made && same == 2, "RT-24j the standalone's settings: a cable from REVERB OUT into MASTER IN and, apart, its normal disconnected, opened again the same, the plan included ("
                                      + juce::String (same) + " of 2; " + saved + ")");
    }

    // RT-10 (docs/p2/ROUTING.md): every demo patch in the standalone: its cables, mixer and IN VOICE saved, opened again exactly
    {
        int exact = 0, plays = 0;
        juce::String which, heardAs;
        for (int n = 1; n <= wildband::kNumDemoPatches; ++n)
        {
            const auto d = loadDemoPatch (WILDBAND_FIXTURES "/patches", n);
            juce::String first;
            path.replaceWithText ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\n<PROPERTIES/>\n");      // a new instrument: with no file, the app would start from the owner's own settings
            {
                MainComponent m ({}, true, -1, {});
                m.stopTimer();
                m.instrument.radio.resume ({});
                m.patch.graph = d.graph;
                m.patch.onChange();
                for (int i = 0; i < kNumMixerParams; ++i) m.instrument.mixer[(size_t) i] = d.mx[(size_t) i];
                m.instrument.loopVoice = d.loopVoice;
                m.instrument.koruptOn = d.korupt;
                m.instrument.koruptVoice = d.koruptVoice;
                m.settingsDirty = true;
                const_cast<bool&> (m.transient) = false;
                m.saveSettings();
                const_cast<bool&> (m.transient) = true;
                first = path.loadFileAsString();
            }
            bool same = d.ok && first.isNotEmpty();
            {
                MainComponent m ({}, true, -1, {});
                m.stopTimer();
                m.instrument.radio.resume ({});
                const auto want = RoutingPlan::fromGraph (d.graph), got = m.instrument.plans.read();
                for (int i = 0; i < kNumInputs; ++i) same = same && std::memcmp (got.source[i], want.source[i], sizeof (want.source[i])) == 0 && juce::exactlyEqual (got.depth[i], want.depth[i]);
                same = same && juce::String (savePatch (m.patch.graph, true)) == juce::String (savePatch (d.graph, true)) && m.instrument.loopVoice.load() == d.loopVoice && m.loop.inVoice.getToggleState() == (d.loopVoice != 0)
                            && m.instrument.koruptOn.load() == d.korupt && m.instrument.koruptVoice.load() == d.koruptVoice && m.korupt.inVoice.getToggleState() == (d.koruptVoice != 0);
                for (int i = 0; i < kNumMixerParams; ++i) same = same && juce::exactlyEqual (m.instrument.mixer[(size_t) i].load(), d.mx[(size_t) i]);
                for (int ch = 0; ch < kNumChannels; ++ch) same = same && m.mixer.mutes[(size_t) ch].getToggleState() == (d.mx[(size_t) (kMixMute1 + ch)] >= 0.5f);
                m.settingsDirty = true;
                const_cast<bool&> (m.transient) = false;
                m.saveSettings();
                const_cast<bool&> (m.transient) = true;
                same = same && path.loadFileAsString() == first;
                // RT-15: the reopened standalone plays it, the test input in the radio's place; LOOP captures 1 s from 0.25 s, then plays
                auto& in = m.instrument;
                in.params[kLevel] = paramDefaults[kLevel];      // this check's window is transient, which sets LEVEL to 0 (nothing heard); offline here, LEVEL as a new instrument has it
                in.prepareForHost (48000.0, 256);
                std::vector<float> l (256), r (256);
                float* out[2] = { l.data(), r.data() };
                float peak = 0, seen[kNumChannels] = {};
                for (int bl = 0; bl < 563; ++bl)
                {
                    if (bl == 47 || bl == 234) m.loop.actions[kLoopCapture].onClick();
                    in.renderForHost (out, 2, 256);
                    for (int i = 0; i < 256; ++i) peak = std::max ({ peak, std::abs (l[(size_t) i]), std::abs (r[(size_t) i]) });
                    if (bl > 375) for (int ch = 0; ch < kNumChannels; ++ch) seen[ch] = std::max (seen[ch], in.engine.meterChannel[(size_t) ch].load());
                }
                std::string why;
                plays += playsAsPatched (d, peak, seen, why);
                heardAs << " " << juce::String (why);
            }
            path.deleteFile();
            exact += same;
            if (! same) which << " " << d.name;
        }
        check (exact == wildband::kNumDemoPatches, "RT-10 the " + juce::String (wildband::kNumDemoPatches) + " demo patches (cables, mixer, IN VOICE) saved and opened again in the standalone: the plan, the patch, the mixer and IN VOICE as the panels show, and the file saved again unchanged ("
                            + juce::String (exact) + " of " + juce::String (wildband::kNumDemoPatches) + which + ")");
        check (plays == wildband::kNumDemoPatches, "RT-15 the " + juce::String (wildband::kNumDemoPatches) + " demo patches, opened from the saved settings, play in the standalone (the test input in the radio's place, LOOP captured with the panel's CAPTURE and playing): sound, and the mixer's meters read where the patch sends sound to an unmuted channel and nothing elsewhere ("
                            + juce::String (plays) + " of " + juce::String (wildband::kNumDemoPatches) + ";" + heardAs + ")");
    }
    // RT-10 (docs/p2/ROUTING.md): a settings file in p1-loop's form, which is what this build writes less the keys P2 added
    // (IN VOICE, and the mixer's twelve values and their CCs): all that p1-loop's writer lacks (saveSettings, git diff 9c655b7).
    // It opens with the mixer at its defaults, LOOP in the voice and everything else as saved; saved again, it is the same file
    // plus those keys at their defaults; and it plays (the instrument as RT-01 has it)
    {
        auto strip = [] (const juce::String& text, int& removed) {
            auto x = juce::XmlDocument::parse (text);
            removed = 0;
            if (x == nullptr) return juce::String();
            juce::StringArray added { "loop.voice", "korupt.voice" };      // korupt.voice: A42, S1
            for (int i = 0; i < kNumMixerParams; ++i) { added.add (juce::String ("param") + mixerParamIds[i]); added.add (juce::String ("cc") + mixerParamIds[i]); }
            for (auto* v = x->getFirstChildElement(); v != nullptr;)
            {
                auto* next = v->getNextElement();
                if (added.contains (v->getStringAttribute ("name"))) { x->removeChildElement (v, true); ++removed; }
                v = next;
            }
            return x->toString();
        };
        auto save = [&] (MainComponent& m) { m.settingsDirty = true; const_cast<bool&> (m.transient) = false; m.saveSettings(); const_cast<bool&> (m.transient) = true; return path.loadFileAsString(); };
        juce::String full, patched;
        path.replaceWithText ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\n<PROPERTIES/>\n");      // a new instrument: with no file, the app would start from the owner's own settings
        {
            MainComponent m ({}, true, -1, {});
            m.stopTimer();
            m.instrument.radio.resume ({});
            patched = juce::String (savePatch (m.patch.graph, true));
            m.instrument.params[kTone] = 0.8f;
            m.instrument.mixer[kMixLevel2] = 0.6f;
            m.instrument.mixer[kMixMute1] = 1.0f;
            m.instrument.loopVoice = 0;
            m.instrument.koruptVoice = 0;
            full = save (m);
        }
        int removed = 0, again = 0;
        const auto old = strip (full, removed);
        path.replaceWithText (old);
        bool opens = removed == 2 + 2 * kNumMixerParams, same = false;
        juce::String seen;
        float peak = 0;
        bool finite = true;
        {
            MainComponent m ({}, true, -1, {});
            m.stopTimer();
            m.instrument.radio.resume ({});
            opens = opens && m.instrument.loopVoice.load() == 1 && m.loop.inVoice.getToggleState() && m.instrument.koruptVoice.load() == 1 && m.korupt.inVoice.getToggleState() && std::abs (m.instrument.params[kTone].load() - 0.8f) < 1.0e-6f
                    && juce::String (savePatch (m.patch.graph, true)) == patched;
            for (int i = 0; i < kNumMixerParams; ++i) opens = opens && juce::exactlyEqual (m.instrument.mixer[(size_t) i].load(), mixerParamDefaults[i]);
            seen << "IN VOICE " << m.instrument.loopVoice.load() << (m.loop.inVoice.getToggleState() ? " (shown on)" : " (shown off)") << ", TONE " << juce::String (m.instrument.params[kTone].load(), 4)
                 << ", LEVEL 2 " << juce::String (m.instrument.mixer[kMixLevel2].load(), 3) << ", MUTE 1 " << juce::String (m.instrument.mixer[kMixMute1].load(), 1)
                 << (juce::String (savePatch (m.patch.graph, true)) == patched ? ", the patch as saved" : ", another patch")
                 << (patched == juce::String (savePatch (Graph::defaultPatch(), true)) ? " (the default patch)" : " (not the default patch)");
            const auto resaved = save (m);
            same = strip (resaved, again) == old && again == 2 + 2 * kNumMixerParams;
            auto rx = juce::XmlDocument::parse (resaved);
            for (auto* v = rx != nullptr ? rx->getFirstChildElement() : nullptr; v != nullptr; v = v->getNextElement())
            {
                const auto name = v->getStringAttribute ("name");
                if (name == "loop.voice" || name == "korupt.voice") same = same && v->getIntAttribute ("val") == 1;
                for (int i = 0; i < kNumMixerParams; ++i)
                {
                    if (name == juce::String ("param") + mixerParamIds[i]) same = same && std::abs (v->getDoubleAttribute ("val") - mixerParamDefaults[i]) < 1.0e-6;
                    if (name == juce::String ("cc") + mixerParamIds[i]) same = same && v->getIntAttribute ("val") == -1;
                }
            }
            auto& in = m.instrument;
            in.params[kLevel] = paramDefaults[kLevel];      // the check's window is transient, which sets LEVEL to 0
            in.prepareForHost (48000.0, 256);
            std::vector<float> l (256), r (256);
            float* out[2] = { l.data(), r.data() };
            for (int bl = 0; bl < 563; ++bl)
            {
                in.renderForHost (out, 2, 256);
                for (int i = 0; i < 256; ++i) { finite = finite && std::isfinite (l[(size_t) i]) && std::isfinite (r[(size_t) i]); peak = std::max ({ peak, std::abs (l[(size_t) i]), std::abs (r[(size_t) i]) }); }
            }
        }
        path.deleteFile();
        check (opens, "RT-10 a settings file in p1-loop's form (" + juce::String (removed) + " keys fewer: LOOP's and KORUPT's IN VOICE and the mixer's): the mixer at its defaults, LOOP and KORUPT in the voice, TONE 0.8 and the patch as saved (" + seen + ")");
        check (same, "RT-10 saved again: the same file, plus both IN VOICE on and the mixer's twelve at their defaults, unmapped");
        check (finite && peak > 1.0e-3f, "RT-10 and it plays 3 s, the test input in the radio's place: every sample finite, peak " + juce::String (peak, 4));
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
            {   // KR-07, KR-08: settings from before KORUPT open with it off, at upstream's defaults, every choice the first, the original off
                int wrong = i.koruptOn.load() != 0 || m.korupt.on.getToggleState() || i.koruptOriginal.load() || m.korupt.original.getToggleState();
                for (int q = 0; q < kNumKoruptParams; ++q) wrong += ! juce::exactlyEqual (i.korupt[(size_t) q].load(), koruptParamDefaults[q]) || std::abs (m.korupt.knobs[(size_t) q].getValue() - koruptParamDefaults[q]) > 1.0e-6;
                for (int q = 0; q < kNumKoruptChoices; ++q) wrong += i.koruptChoices[(size_t) q].load() != 0 || m.korupt.choices[(size_t) q].getSelectedId() != 1;
                check (wrong == 0, who + "KR-07 KORUPT off, its five at their defaults, every choice the first, the original off, as its panel shows (" + juce::String (wrong) + " wrong)");
            }
            {   // LI-06: settings from before LOOP open with its five at their defaults, and LOOP EMPTY
                int wrong = 0;
                for (int q = 0; q < kNumLoopParams; ++q) wrong += ! juce::exactlyEqual (i.loopKnobs[(size_t) q].load(), loopParamDefaults[q]) || std::abs (m.loop.knobs[(size_t) q].getValue() - loopParamDefaults[q]) > 1.0e-6;
                check (wrong == 0 && i.engine.loopState.load() == (int) loop::State::empty, who + "LI-06 LOOP's five at their defaults, as its panel shows, and LOOP EMPTY (" + juce::String (wrong) + " wrong)");
            }
            {   // RT-11 (docs/p2/ROUTING.md): settings from before the mixer open with its twelve at their defaults and IN VOICE on
                int wrong = i.loopVoice.load() != 1 || ! m.loop.inVoice.getToggleState();
                for (int q = 0; q < kNumMixerParams; ++q) wrong += ! juce::exactlyEqual (i.mixer[(size_t) q].load(), mixerParamDefaults[q]);
                for (int q = 0; q < 2 * kNumChannels; ++q) wrong += std::abs (m.mixer.knobs[(size_t) q].getValue() - mixerParamDefaults[q]) > 1.0e-6;
                for (int q = 0; q < kNumChannels; ++q) wrong += m.mixer.mutes[(size_t) q].getToggleState();
                check (wrong == 0, who + "RT-11 the mixer's twelve at their defaults and IN VOICE on, as the panels show (" + juce::String (wrong) + " wrong)");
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
                check (m.korupt.original.getButtonText() == "VINTAGE", "KV-1 (docs/p1/KORUPT.md, section 10) KORUPT's version switch reads VINTAGE (\"" + m.korupt.original.getButtonText() + "\")");
                m.settingsDirty = false;      // KORUPT (KR-07 to KR-09): on, RATE, two choices, a controller on SQUARE, and VINTAGE (the original), which is never saved
                m.korupt.on.setToggleState (true, juce::dontSendNotification);
                m.korupt.on.onClick();
                m.korupt.knobs[kKoruptRate].setValue (0.9, juce::sendNotificationSync);
                m.korupt.choices[kKoruptOscProgram].setSelectedId (4, juce::sendNotificationSync);
                m.korupt.choices[kKoruptMode].setSelectedId (2, juce::sendNotificationSync);
                m.korupt.original.setToggleState (true, juce::dontSendNotification);
                m.korupt.original.onClick();
                m.instrument.ccMap[45] = (int8_t) (Instrument::kKoruptTarget + kKoruptSquare);
                {   // LOOP (LI-06, LI-08, LP-13): SPEED operated, controllers on SCAN and CAPTURE, a note on PLAY; a capture made by the panel's CAPTURE, never saved
                    const bool was = m.settingsDirty;
                    m.settingsDirty = false;
                    m.loop.knobs[kLoopSpeed].setValue (0.9, juce::sendNotificationSync);
                    check (m.settingsDirty && juce::exactlyEqual (m.instrument.loopKnobs[kLoopSpeed].load(), 0.9f), "LI-06 a LOOP knob acts on the instrument and marks the settings for saving");
                    m.settingsDirty = was;
                    m.loop.knobs[kLoopSpeed].setValue (0.75, juce::sendNotificationSync);      // unity, for the capture below
                    m.instrument.ccMap[46] = (int8_t) (Instrument::kLoopTarget + kLoopScan);
                    m.instrument.ccMap[47] = (int8_t) (Instrument::kLoopActionTarget + kLoopCapture);
                    m.instrument.noteMap[73] = (int8_t) (Instrument::kLoopActionTarget + kLoopPlay);
                    auto& in = m.instrument;
                    in.prepareForHost (48000.0, 256);
                    std::vector<float> l (256), r (256);
                    float* out[2] = { l.data(), r.data() };
                    auto render = [&] (int blocks) { for (int b = 0; b < blocks; ++b) in.renderForHost (out, 2, 256); };
                    render (2);
                    m.loop.actions[kLoopCapture].onClick();
                    render (100);
                    m.loop.actions[kLoopCapture].onClick();
                    render (2);
                    m.timerCallback();
                    const auto& reel = in.engine.looper().reel();
                    const size_t frames = in.engine.looper().capturedFrames();
                    pattern.clear();
                    for (size_t q = frames / 2; q < frames / 2 + 8; ++q) { float a = 0, c = 0; reel.read (q, a, c); pattern.push_back (a); pattern.push_back (c); }
                    check (frames > 20000 && in.engine.loopState.load() == (int) loop::State::playing && m.loop.status.getText().startsWith ("PLAYING"),
                           "LP-13 the panel's CAPTURE, twice: " + juce::String ((int) frames) + " frames captured, PLAYING, as its status shows (\"" + m.loop.status.getText() + "\")");
                }
                {   // RT-11: the mixer's LEVEL 2 and MUTE 3 operated, a controller on PAN 4, IN VOICE off
                    const bool was = m.settingsDirty;
                    m.settingsDirty = false;
                    m.mixer.knobs[kMixLevel2].setValue (0.4, juce::sendNotificationSync);
                    m.mixer.mutes[2].setToggleState (true, juce::dontSendNotification);
                    m.mixer.onMute (2);
                    m.loop.inVoice.setToggleState (false, juce::dontSendNotification);
                    m.loop.inVoice.onClick();
                    m.instrument.ccMap[48] = (int8_t) (Instrument::kMixerTarget + kMixPan4);
                    check (m.settingsDirty && juce::exactlyEqual (m.instrument.mixer[kMixLevel2].load(), 0.4f) && juce::exactlyEqual (m.instrument.mixer[kMixMute3].load(), 1.0f) && m.instrument.loopVoice.load() == 0,
                           "RT-11 the mixer's LEVEL and MUTE and LOOP's IN VOICE act on the instrument and mark the settings for saving");
                    m.settingsDirty = m.settingsDirty || was;
                }
                check (m.settingsDirty && m.instrument.koruptOn.load() == 1 && juce::exactlyEqual (m.instrument.korupt[kKoruptRate].load(), 0.9f) && m.instrument.koruptChoices[kKoruptOscProgram].load() == 3
                       && m.instrument.koruptChoices[kKoruptMode].load() == 1 && m.instrument.koruptOriginal.load(), "KR-07 KORUPT's switch, knobs and choices act on the instrument and mark the settings for saving; VINTAGE acts");
                const_cast<bool&> (m.transient) = false;
                m.saveSettings();
                const_cast<bool&> (m.transient) = true;
                const auto saved = path.loadFileAsString();
                check (saved.contains ("name=\"korupt\" val=\"1\"") && saved.contains ("name=\"paramkorupt.rate\"") && saved.contains ("name=\"cckorupt.square\" val=\"45\"")
                       && saved.contains ("name=\"korupt.oscProgram\" val=\"3\"") && saved.contains ("name=\"korupt.mode\" val=\"1\"") && ! saved.containsIgnoreCase ("original") && ! saved.containsIgnoreCase ("vintage"),
                       "KR-07, KR-09 the settings name KORUPT, its knobs and their controllers by ID, and its choices; KR-08 nothing names the original (VINTAGE)");
                check (saved.contains ("name=\"paramloop.speed\" val=\"0.75\"") && saved.contains ("name=\"ccloop.scan\" val=\"46\"") && saved.contains ("name=\"ccloop.capture\" val=\"47\"")
                       && saved.contains ("name=\"noteloop.play\" val=\"73\""), "LI-06, LI-08 the settings name LOOP's knobs, their controllers and its actions' controllers and notes by ID");
                check (saved.contains ("name=\"parammixer.level_2\" val=\"0.4") && saved.contains ("name=\"parammixer.mute_3\" val=\"1") && saved.contains ("name=\"ccmixer.pan_4\" val=\"48\"")
                       && saved.contains ("name=\"loop.voice\" val=\"0\""), "RT-11 the settings name the mixer's twelve and their controllers by ID, and LOOP's IN VOICE");
                juce::MemoryBlock bytes;
                path.loadFileAsData (bytes);
                const auto* data = static_cast<const char*> (bytes.getData());
                const auto* want = reinterpret_cast<const char*> (pattern.data());
                const bool found = pattern.empty() || std::search (data, data + bytes.getSize(), want, want + pattern.size() * sizeof (float)) != data + bytes.getSize();
                check (! found && ! saved.containsIgnoreCase ("reel") && ! saved.containsIgnoreCase ("splice"), "LP-13 the settings file (" + juce::String ((int) bytes.getSize()) + " bytes) holds none of the captured frames, and nothing of LOOP's state");
            }
            check (m.instrument.dissolve.load() == 3 && m.instrument.decay.load() == 1 && m.instrument.drift.load() == 1, round == 0 ? "the selectors act on the instrument" : "and are there again when it opens");
            if (round == 1)
                check (m.instrument.spaceOn.load() == 1 && m.room.on.getToggleState() && juce::exactlyEqual (m.instrument.space[kTime].load(), 0.9f) && std::abs (m.room.knobs[kTime].getValue() - 0.9) < 1.0e-6
                       && m.instrument.ccMap[44].load() == Instrument::kSpaceTarget + kSize, "RM-16 and ROOM on, TIME at 0.9 and CC 44 on SIZE are there again, as its panel shows");
            if (round == 1)
                check (m.instrument.koruptOn.load() == 1 && m.korupt.on.getToggleState() && juce::exactlyEqual (m.instrument.korupt[kKoruptRate].load(), 0.9f) && std::abs (m.korupt.knobs[kKoruptRate].getValue() - 0.9) < 1.0e-6
                       && m.instrument.koruptChoices[kKoruptOscProgram].load() == 3 && m.korupt.choices[kKoruptOscProgram].getSelectedId() == 4 && m.instrument.koruptChoices[kKoruptMode].load() == 1
                       && m.korupt.choices[kKoruptMode].getSelectedId() == 2 && m.instrument.ccMap[45].load() == Instrument::kKoruptTarget + kKoruptSquare
                       && ! m.instrument.koruptOriginal.load() && ! m.korupt.original.getToggleState(),
                       "KR-07, KR-09 and KORUPT on, RATE at 0.9, OSC x4, VIBRATO and CC 45 on SQUARE are there again, as its panel shows; KR-08 VINTAGE (the original) is off");
            if (round == 1)
                check (juce::exactlyEqual (m.instrument.loopKnobs[kLoopSpeed].load(), 0.75f) && std::abs (m.loop.knobs[kLoopSpeed].getValue() - 0.75) < 1.0e-6 && m.instrument.ccMap[46].load() == Instrument::kLoopTarget + kLoopScan
                       && m.instrument.ccMap[47].load() == Instrument::kLoopActionTarget + kLoopCapture && m.instrument.noteMap[73].load() == Instrument::kLoopActionTarget + kLoopPlay
                       && m.instrument.engine.loopState.load() == (int) loop::State::empty,
                       "LI-06, LI-08 and LOOP's SPEED, CC 46 on SCAN, CC 47 on CAPTURE and note 73 on PLAY are there again; the loop is not (EMPTY)");
            if (round == 1)
                check (juce::exactlyEqual (m.instrument.mixer[kMixLevel2].load(), 0.4f) && std::abs (m.mixer.knobs[kMixLevel2].getValue() - 0.4) < 1.0e-6 && juce::exactlyEqual (m.instrument.mixer[kMixMute3].load(), 1.0f)
                       && m.mixer.mutes[2].getToggleState() && m.instrument.ccMap[48].load() == Instrument::kMixerTarget + kMixPan4 && m.instrument.loopVoice.load() == 0 && ! m.loop.inVoice.getToggleState(),
                       "RT-11 and the mixer's LEVEL 2 at 0.4, MUTE 3 on, CC 48 on PAN 4 and IN VOICE off are there again, as the panels show");
        }
        path.deleteFile();
    }
    {   // KR-07: nonsense reads as KORUPT off and defaults, never a guess
        juce::String text = empty.replace ("<PROPERTIES/>", "<PROPERTIES>\n</PROPERTIES>");
        for (const auto& [key, value] : { std::pair<const char*, const char*> { "korupt", "2" }, { "paramkorupt.level", "-3" }, { "paramkorupt.rate", "nan" }, { "korupt.oscProgram", "8" },
                                          { "korupt.oscRoot", "01" }, { "korupt.subProgram", "x" }, { "korupt.mode", "-1" }, { "cckorupt.rate", "120" }, { "cckorupt.sub", "7" },
                                          { "paramloop.level", "-3" }, { "paramloop.speed", "nan" }, { "ccloop.capture", "120" }, { "ccloop.play", "07" }, { "noteloop.level", "60" }, { "noteloop.mark", "x" },
                                          { "parammixer.level_1", "-3" }, { "parammixer.pan_2", "nan" }, { "parammixer.mute_1", "0.4" }, { "ccmixer.level_3", "07" }, { "loop.voice", "2" } })
            text = text.replace ("</PROPERTIES>", juce::String ("  <VALUE name=\"") + key + "\" val=\"" + value + "\"/>\n</PROPERTIES>");
        path.replaceWithText (text);
        {
            MainComponent m ({}, true, -1, {});
            m.stopTimer();
            m.instrument.radio.resume ({});
            const auto& i = m.instrument;
            int wrong = i.koruptOn.load() != 0 || ! juce::exactlyEqual (i.korupt[kKoruptLevel].load(), 0.0f) || ! std::isfinite (i.korupt[kKoruptRate].load())
                        || i.korupt[kKoruptRate].load() < 0.0f || i.korupt[kKoruptRate].load() > 1.0f;
            for (int q = 0; q < kNumKoruptChoices; ++q) wrong += i.koruptChoices[(size_t) q].load() != 0;
            for (int q = 0; q < 128; ++q) wrong += i.ccMap[(size_t) q].load() >= Instrument::kKoruptTarget;
            wrong += ! juce::exactlyEqual (i.loopKnobs[kLoopLevel].load(), 0.0f) || ! std::isfinite (i.loopKnobs[kLoopSpeed].load()) || i.loopKnobs[kLoopSpeed].load() < 0.0f || i.loopKnobs[kLoopSpeed].load() > 1.0f;
            for (int q = 0; q < 128; ++q) wrong += i.noteMap[(size_t) q].load() >= 0;
            wrong += ! juce::exactlyEqual (i.mixer[kMixLevel1].load(), 0.0f) || ! std::isfinite (i.mixer[kMixPan2].load()) || i.mixer[kMixPan2].load() < 0.0f || i.mixer[kMixPan2].load() > 1.0f
                     || ! juce::exactlyEqual (i.mixer[kMixMute1].load(), 0.0f) || i.loopVoice.load() != 1;
            check (wrong == 0, "KR-07, LI-06, LI-08, RT-11 nonsense settings (korupt 2, level -3, rate nan, choices 8, 01, x, -1, CC 120 on RATE and on CAPTURE, \"07\", a note on a LOOP knob, a name that is no ID): KORUPT off, inside 0..1, every choice the first, nothing mapped ("
                                   + juce::String (wrong) + " wrong)");
        }
        path.deleteFile();
    }
    standaloneReceive (path, fixture);
    std::printf ("%d checks, %d failed\n", n, fails);
    return fails;
}

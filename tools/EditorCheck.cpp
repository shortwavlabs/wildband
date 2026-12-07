// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// The plug-ins' editor (docs/p1/PLUGIN-UI.md, UI-01..UI-07; UI-08, routing by mouse: docs/p2/ROUTING.md, A33; UI-09, normals and KORUPT's IN VOICE: section 12; UI-10, MASTER IN: section 13): the real WildbandProcessor and its editor, in this process,
// in a real window, driven by mouse events through the window's peer as the DEPTH check does. It writes screenshots of
// what the editor renders. UI-06 plays the processor in real time on an audio thread of its own against the counting
// test server, so run it through tools/run_editor_check.sh.
//   wildband_editor_check FOLDER          screenshots go there      (built with -fno-access-control: it reads the editor's members)
#include "../src/Plugin.cpp"
#include "LoopEditorCheck.h"

#include <chrono>
#include <cstdio>
#include <set>
#include <thread>

using namespace wildband;
static int fails = 0, checks = 0;
static void check (bool ok, const juce::String& s) { ++checks; fails += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", s.toRawUTF8()); std::fflush (stdout); }
static void note (const juce::String& s) { std::printf ("  ....  %s\n", s.toRawUTF8()); std::fflush (stdout); }
static void pump (int ms = 60) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static juce::File shots;

struct Win final : juce::DocumentWindow
{
    explicit Win (juce::Component& c, int x) : DocumentWindow ("WILDBAND editor check", juce::Colours::black, 0)
    {
        setUsingNativeTitleBar (true);
        setContentNonOwned (&c, true);
        setTopLeftPosition (x, 60);
        setVisible (true);
        juce::Process::makeForegroundProcess();         // as the DEPTH check: in front and on top, so the window takes the events
        setAlwaysOnTop (true);
        toFront (true);
    }
    void closeButtonPressed() override {}
};
struct Mouse
{
    juce::Component& main; juce::ComponentPeer* peer;
    void send (juce::Point<float> p, int mods) { auto q = peer->getComponent().getLocalPoint (&main, p); juce::ModifierKeys::currentModifiers = juce::ModifierKeys (mods); peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, q, juce::ModifierKeys (mods), juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis()); pump (15); }
    void move (juce::Point<float> p) { send (p, 0); }
    void down (juce::Point<float> p) { move (p); send (p, juce::ModifierKeys::leftButtonModifier); }
    void drag (juce::Point<float> p) { send (p, juce::ModifierKeys::leftButtonModifier); }
    void up (juce::Point<float> p) { send (p, 0); }
    void click (juce::Point<float> p) { down (p); up (p); pump (520); }       // beyond the double-click time
    void stroke (juce::Point<float> a, juce::Point<float> b, int steps = 12) { down (a); for (int i = 1; i <= steps; ++i) drag (a + (b - a) * ((float) i / (float) steps)); up (b); pump (120); }
    juce::Point<float> at (juce::Component& c, juce::Point<float> local = { -1, -1 }) { return main.getLocalPoint (&c, local.x < 0 ? c.getLocalBounds().toFloat().getCentre() : local); }
};
static void snap (juce::Component& c, const juce::String& name)
{
    if (shots == juce::File()) return;
    juce::FileOutputStream o { shots.getChildFile (name) };
    o.setPosition (0);
    o.truncate();
    juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f), o);
}
/** How many distinct colours a rendering of the editor holds (a blank or failed rendering has one or two). */
static int colours (juce::Component& c)
{
    const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    std::set<juce::uint32> seen;
    for (int y = 0; y < image.getHeight(); y += 3) for (int x = 0; x < image.getWidth(); x += 3) seen.insert (image.getPixelAt (x, y).getARGB());
    return (int) seen.size();
}
static juce::String patchText (const Graph& g) { return juce::String (savePatch (g, true)); }
struct Gestures final : juce::AudioProcessorParameter::Listener
{
    int begun = 0, ended = 0;
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool starting) override { (starting ? begun : ended)++; }
};
struct Heard final : juce::AudioProcessorListener
{
    int state = 0;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& d) override { state += d.nonParameterStateChanged; }
};
/** A host calling the processor back in real time on its own thread (UI-06). */
struct Player
{
    WildbandProcessor& p;
    std::atomic<bool> running { true };
    std::thread audio;
    explicit Player (WildbandProcessor& q) : p (q)
    {
        p.prepareToPlay (48000.0, 512);
        audio = std::thread ([this]
        {
            juce::AudioBuffer<float> b (2, 512);
            juce::MidiBuffer none;
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            for (int64_t k = 0; running.load(); ++k)
            {
                b.clear();
                p.processBlock (b, none);
                const double due = t0 + 1000.0 * (double) (k + 1) * 512 / 48000.0;
                while (juce::Time::getMillisecondCounterHiRes() < due) std::this_thread::sleep_for (std::chrono::microseconds (200));
            }
        });
    }
    ~Player() { running = false; audio.join(); p.releaseResources(); }
};
static int opens (const juce::File& log, double since)
{
    int n = 0;
    for (const auto& line : juce::StringArray::fromLines (log.loadFileAsString()))
        if (line.startsWith ("open ") && line.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false).getDoubleValue() >= since) ++n;
    return n;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 1) shots = juce::File (juce::String (argv[1])), shots.createDirectory();
    const juce::File serverLog (juce::String (std::getenv ("WILDBAND_TEST_LOG") != nullptr ? std::getenv ("WILDBAND_TEST_LOG") : ""));
    std::printf ("the plug-ins' editor (docs/p1/PLUGIN-UI.md), build " WILDBAND_BUILD_COMMIT "\n");
    juce::Process::makeForegroundProcess();

    WildbandProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> made (p.createEditor());
    auto* e = dynamic_cast<WildbandEditor*> (made.get());
    if (e == nullptr) { check (false, "the editor is the prototype interface (WildbandEditor)"); return 1; }
    Win w (*e, 40);
    pump (600);
    Mouse mouse { *e, w.getPeer() };

    // ---- UI-01: size, every control there, nothing on top of anything, and rendered
    std::printf ("UI-01 the interface\n");
    check (e->getWidth() == 980 && e->getHeight() == 1098, "the editor is " + juce::String (e->getWidth()) + " x " + juce::String (e->getHeight()) + " (980 x 1098, the standalone's, with LOOP's editor and the mixer: LE-D1, P2)");
    std::vector<std::pair<juce::String, juce::Component*>> controls = {
        { "title", &e->title }, { "status", &e->status }, { "MODEL", &e->models }, { "PANIC", &e->panicButton }, { "LOCAL", &e->localButton }, { "DISSOLVE", &e->places }, { "FEEDBACK mode", &e->feedbackModes },
        { "DRIFT mode", &e->driftModes }, { "<", &e->nav[0] }, { "dial", &e->dialView }, { ">", &e->nav[1] }, { "RECEIVE", &e->receive }, { "RECEIVE LEARN", &e->receiveLearn },
        { "RECEIVE mapping", &e->receiveMapping }, { "absent note", &e->absent }, { "ENGINE", &e->modes[0] }, { "DRY", &e->modes[1] }, { "REFERENCE", &e->modes[2] },
        { "MIDI LEARN", &e->learn }, { "hint", &e->hint }, { "patch bay", &e->patch } };
    for (int i = 0; i < kNumParams; ++i) { controls.push_back ({ juce::String (paramNames[i]) + " knob", &e->knobs[(size_t) i] }); controls.push_back ({ juce::String (paramNames[i]) + " name", &e->names[(size_t) i] }); }
    controls.push_back ({ "ROOM section", &e->room });      // RQ-14 (docs/p1/ROOM.md, RM-17): its switch, CLEAR and nine knobs, inside its own section
    controls.push_back ({ "ROOM on", &e->room.on });
    controls.push_back ({ "ROOM CLEAR", &e->room.clear });
    for (int i = 0; i < kNumSpaceParams; ++i) { controls.push_back ({ juce::String (spaceParamNames[i]) + " knob", &e->room.knobs[(size_t) i] }); controls.push_back ({ juce::String (spaceParamNames[i]) + " name", &e->room.names[(size_t) i] }); }
    controls.push_back ({ "KORUPT section", &e->korupt });      // KR-12 (docs/p1/KORUPT.md): its switch, ORIGINAL, five knobs and five choices, inside its own section
    controls.push_back ({ "KORUPT on", &e->korupt.on });
    controls.push_back ({ "KORUPT ORIGINAL", &e->korupt.original });
    for (int i = 0; i < kNumKoruptParams; ++i) { controls.push_back ({ juce::String ("KORUPT ") + koruptParamNames[i] + " knob", &e->korupt.knobs[(size_t) i] }); controls.push_back ({ juce::String ("KORUPT ") + koruptParamNames[i] + " name", &e->korupt.names[(size_t) i] }); }
    for (int i = 0; i < kNumKoruptChoices; ++i) controls.push_back ({ juce::String ("KORUPT ") + koruptChoiceTitles[i], &e->korupt.choices[(size_t) i] });
    controls.push_back ({ "LOOP section", &e->loop });      // LI-07 (docs/p1/LOOP.md): its five actions, five knobs and status, inside its own section
    for (int a = 0; a < kNumLoopActions; ++a) controls.push_back ({ juce::String ("LOOP ") + loopActionNames[a], &e->loop.actions[(size_t) a] });
    for (int i = 0; i < kNumLoopParams; ++i) { controls.push_back ({ juce::String ("LOOP ") + loopParamNames[i] + " knob", &e->loop.knobs[(size_t) i] }); controls.push_back ({ juce::String ("LOOP ") + loopParamNames[i] + " name", &e->loop.names[(size_t) i] }); }
    controls.push_back ({ "LOOP status", &e->loop.status });
    controls.push_back ({ "LOOP IN VOICE", &e->loop.inVoice });
    controls.push_back ({ "mixer section", &e->mixer });      // P2 (docs/p2/ROUTING.md, section 5): four channels' LEVEL, PAN and MUTE
    for (int i = 0; i < 2 * kNumChannels; ++i) { controls.push_back ({ juce::String ("mixer ") + mixerParamNames[i] + " knob", &e->mixer.knobs[(size_t) i] }); controls.push_back ({ juce::String ("mixer ") + mixerParamNames[i] + " name", &e->mixer.names[(size_t) i] }); }
    for (int ch = 0; ch < kNumChannels; ++ch) controls.push_back ({ juce::String ("mixer ") + mixerParamNames[kMixMute1 + ch], &e->mixer.mutes[(size_t) ch] });
    auto area = [&] (juce::Component* c) { return e->getLocalArea (c->getParentComponent(), c->getBounds()); };     // in the editor's coordinates
    int missing = 0, outside = 0, overlaps = 0;
    juce::String which;
    for (size_t i = 0; i < controls.size(); ++i)
    {
        auto* c = controls[i].second;
        if (! c->isShowing() || c->getBounds().isEmpty()) { ++missing; which << controls[i].first << " (missing) "; }
        if (! e->getLocalBounds().contains (area (c)) || (c->getParentComponent() != e && ! c->getParentComponent()->getLocalBounds().contains (c->getBounds()))) { ++outside; which << controls[i].first << " (outside) "; }
        for (size_t j = i + 1; j < controls.size(); ++j)
            if (! c->isParentOf (controls[j].second) && ! controls[j].second->isParentOf (c) && area (c).intersects (area (controls[j].second))) { ++overlaps; which << controls[i].first << "/" << controls[j].first << " "; }
    }
    check (missing == 0 && outside == 0 && overlaps == 0, juce::String ((int) controls.size()) + " controls: " + juce::String (missing) + " missing, " + juce::String (outside) + " outside, " + juce::String (overlaps) + " overlapping " + which);
    const int seen = colours (*e);
    check (seen > 200, "rendered: " + juce::String (seen) + " distinct colours in the editor's own rendering (a blank one has one or two)");
    snap (*e, "1-editor.png");

    // ---- UI-02: each kind of control, by mouse, acting through the processor
    std::printf ("UI-02 by mouse\n");
    {
        // A real mouse moved over this window during a stroke interleaves its own (button up) events with these, and the
        // stroke falls apart into separate presses: such an attempt is repeated, at most three times, and reported.
        float before = 0;
        int attempts = 0;
        Gestures g;
        for (; attempts < 3; ++attempts)
        {
            g = {};
            p.parameter (kTone).setValueNotifyingHost (0.6f);
            pump (200);
            p.parameter (kTone).addListener (&g);
            before = p.parameter (kTone).get();
            mouse.stroke (mouse.at (e->knobs[kTone]), mouse.at (e->knobs[kTone]) + juce::Point<float> (0, -60));
            p.parameter (kTone).removeListener (&g);
            if (g.begun == 1 && g.ended == 1) break;
            note ("knob stroke attempt " + juce::String (attempts + 1) + " disturbed (" + juce::String (g.begun) + " gestures): repeated");
        }
        check (std::abs (p.parameter (kTone).get() - before) > 0.05f && g.begun == 1 && g.ended == 1, "a knob (TONE) moves its host parameter, " + juce::String (before, 3) + " to " + juce::String (p.parameter (kTone).get(), 3) + ", as one gesture (" + juce::String (g.begun) + "/" + juce::String (g.ended) + "; attempt " + juce::String (attempts + 1) + ")");
    }
    {
        const auto cell = juce::Point<float> (e->dialView.getWidth() * (3.5f / kNumStations), e->dialView.getHeight() * 0.5f);
        mouse.click (mouse.at (e->dialView, cell));
        const float t3 = p.parameter (kTune).get();
        mouse.click (mouse.at (e->nav[1]));
        const float t4 = p.parameter (kTune).get();
        mouse.click (mouse.at (e->nav[0]));
        mouse.click (mouse.at (e->nav[0]));
        check (std::abs (t3 - dialCentre (3, kNumStations)) < 1.0e-6f && std::abs (t4 - dialCentre (4, kNumStations)) < 1.0e-6f && std::abs (p.parameter (kTune).get() - dialCentre (2, kNumStations)) < 1.0e-6f,
               "the dial strip's fourth station, then >, then < twice, move TUNE (" + juce::String (t3, 4) + ", " + juce::String (t4, 4) + ", " + juce::String (p.parameter (kTune).get(), 4) + ")");
    }
    {
        mouse.click (mouse.at (e->modes[1]));
        const int dry = p.instrument.mode.load();
        mouse.click (mouse.at (e->modes[2]));
        const int reference = p.instrument.mode.load();
        mouse.click (mouse.at (e->modes[0]));
        check (dry == 1 && reference == 2 && p.instrument.mode.load() == 0, "ENGINE / DRY / REFERENCE set the engine's mode (" + juce::String (dry) + ", " + juce::String (reference) + ", " + juce::String (p.instrument.mode.load()) + ")");
    }
    {
        e->models.setSelectedId (3, juce::sendNotificationSync);      // what the menu does (JUCE's menus need the app in front: see the DEPTH check)
        e->places.setSelectedId (2, juce::sendNotificationSync);
        e->feedbackModes.setSelectedId (2, juce::sendNotificationSync);
        e->driftModes.setSelectedId (2, juce::sendNotificationSync);
        check (p.modelParameter().getIndex() == 2 && p.instrument.dissolve.load() == 1 && p.instrument.decay.load() == 1 && p.instrument.drift.load() == 1, "MODEL is its host parameter; the three choices are the processor's (selected as the menus do)");
        e->models.setSelectedId (1, juce::sendNotificationSync);
    }
    {   // RQ-14 (docs/p1/ROOM.md, RM-17): ROOM on, a ROOM knob and CLEAR by mouse, through the processor
        Heard heard;
        p.addListener (&heard);
        mouse.click (mouse.at (e->room.on));
        const bool on = p.instrument.spaceOn.load() == 1 && e->room.on.getToggleState() && heard.state >= 1;
        float before = 0;
        int attempts = 0;
        Gestures g;
        for (; attempts < 3; ++attempts)
        {
            g = {};
            p.spaceParameter (kDecay).setValueNotifyingHost (0.45f);
            pump (200);
            p.spaceParameter (kDecay).addListener (&g);
            before = p.spaceParameter (kDecay).get();
            mouse.stroke (mouse.at (e->room.knobs[kDecay]), mouse.at (e->room.knobs[kDecay]) + juce::Point<float> (0, -60));
            p.spaceParameter (kDecay).removeListener (&g);
            if (g.begun == 1 && g.ended == 1) break;
            note ("ROOM knob stroke attempt " + juce::String (attempts + 1) + " disturbed (" + juce::String (g.begun) + " gestures): repeated");
        }
        const int clears = p.instrument.spaceClear.load();
        mouse.click (mouse.at (e->room.clear));
        const bool cleared = p.instrument.spaceClear.load() == clears + 1 && p.instrument.spaceOn.load() == 1;
        snap (*e, "1b-room-on.png");
        mouse.click (mouse.at (e->room.on));
        p.removeListener (&heard);
        check (on && std::abs (p.spaceParameter (kDecay).get() - before) > 0.05f && g.begun == 1 && g.ended == 1 && cleared && p.instrument.spaceOn.load() == 0,
               "ROOM on by mouse (the host told there is something to save), DECAY's knob moves its host parameter " + juce::String (before, 3) + " to " + juce::String (p.spaceParameter (kDecay).get(), 3)
               + " as one gesture, CLEAR asks ROOM once and leaves it on, ROOM off again (" + juce::String ((int) on) + ", " + juce::String (g.begun) + "/" + juce::String (g.ended) + ", " + juce::String ((int) cleared) + "; attempt " + juce::String (attempts + 1) + ")");
    }
    check (e->korupt.original.getButtonText() == "VINTAGE", "KV-1 (docs/p1/KORUPT.md, section 10) KORUPT's version switch reads VINTAGE (\"" + e->korupt.original.getButtonText() + "\")");
    {   // KR-12 (docs/p1/KORUPT.md): KORUPT on, VINTAGE (the original as written) and a knob by mouse, a choice as its menu does, through the processor
        Heard heard;
        p.addListener (&heard);
        mouse.click (mouse.at (e->korupt.on));
        const bool on = p.instrument.koruptOn.load() == 1 && e->korupt.on.getToggleState() && heard.state >= 1;
        mouse.click (mouse.at (e->korupt.original));
        const bool original = p.instrument.koruptOriginal.load() && e->korupt.original.getToggleState();
        const float before = p.koruptParameter (kKoruptRate).get();
        mouse.stroke (mouse.at (e->korupt.knobs[kKoruptRate]), mouse.at (e->korupt.knobs[kKoruptRate]) + juce::Point<float> (0, -60));
        const float after = p.koruptParameter (kKoruptRate).get();
        e->korupt.choices[kKoruptSubProgram].setSelectedId (3, juce::sendNotificationSync);
        const bool chosen = p.instrument.koruptChoices[kKoruptSubProgram].load() == 2;
        snap (*e, "1c-korupt-on.png");
        p.panic();
        pump (200);
        const bool panicked = ! p.instrument.koruptOriginal.load() && ! e->korupt.original.getToggleState() && p.instrument.koruptOn.load() == 1;
        e->korupt.choices[kKoruptSubProgram].setSelectedId (1, juce::sendNotificationSync);
        p.koruptParameter (kKoruptRate).setValueNotifyingHost (koruptParamDefaults[kKoruptRate]);
        mouse.click (mouse.at (e->korupt.on));
        p.removeListener (&heard);
        check (on && original && std::abs (after - before) > 0.05f && chosen && panicked && p.instrument.koruptOn.load() == 0,
               "KR-12 KORUPT on by mouse (the host told), VINTAGE on, RATE's knob moves its host parameter " + juce::String (before, 3) + " to " + juce::String (after, 3)
               + ", SUB /4 chosen; PANIC turns VINTAGE off, as the panel shows, and leaves KORUPT on; KORUPT off again (" + juce::String ((int) on) + juce::String ((int) original) + juce::String ((int) chosen) + juce::String ((int) panicked) + ")");
    }
    {   // LI-07 (docs/p1/LOOP.md): the five actions and a knob by mouse, through the processor; in MIDI LEARN an action is armed, not pressed; the status is shown
        auto counts = [&] { juce::String s; for (auto& a : p.instrument.loopActions) s << a.load() << " "; return s; };
        const bool empty = e->loop.status.getText().startsWith ("EMPTY");
        int pressed = 0;
        for (int a = 0; a < kNumLoopActions; ++a)
        {
            const int before = p.instrument.loopActions[(size_t) a].load();
            mouse.click (mouse.at (e->loop.actions[(size_t) a]));
            pressed += p.instrument.loopActions[(size_t) a].load() == before + 1;
        }
        const float before = p.loopParameter (kLoopSpeed).get();
        mouse.stroke (mouse.at (e->loop.knobs[kLoopSpeed]), mouse.at (e->loop.knobs[kLoopSpeed]) + juce::Point<float> (0, -60));
        const float after = p.loopParameter (kLoopSpeed).get();
        mouse.click (mouse.at (e->learn));
        const auto was = counts();
        mouse.click (mouse.at (e->loop.actions[kLoopCapture]));
        const bool armed = p.instrument.learnTarget.load() == Instrument::kLoopActionTarget + kLoopCapture && counts() == was && e->loop.actions[kLoopCapture].getButtonText().endsWith ("?");
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::controllerEvent (1, 31, 64), 0);
        juce::AudioBuffer<float> b (2, 512);
        p.prepareToPlay (48000.0, 512);
        p.processBlock (b, m);
        pump (300);
        const bool learnt = p.instrument.ccMap[31].load() == Instrument::kLoopActionTarget + kLoopCapture && ! e->learn.getToggleState() && e->loop.actions[kLoopCapture].getButtonText().contains ("cc31");
        snap (*e, "1d-loop.png");
        p.loopParameter (kLoopSpeed).setValueNotifyingHost (loopParamDefaults[kLoopSpeed]);
        p.instrument.unmap (Instrument::kLoopActionTarget + kLoopCapture);
        check (empty && pressed == kNumLoopActions && std::abs (after - before) > 0.05f && armed && learnt,
               "LI-07 LOOP's status says EMPTY; CAPTURE, PLAY, MARK, NEXT and CLEAR by mouse each press once (" + juce::String (pressed) + "); SPEED's knob moves its host parameter " + juce::String (before, 3) + " to " + juce::String (after, 3)
               + "; in MIDI LEARN, CAPTURE is armed, not pressed, then CC 31 is mapped to it and shown (\"" + e->loop.actions[kLoopCapture].getButtonText() + "\")");
    }
    {   // LE-07 (docs/p1/LOOP-EDITOR.md): LOOP's waveform by mouse, the processor's own callbacks between the gestures
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer none;
        p.prepareToPlay (48000.0, 512);
        const auto failed = loopEditorByMouse (mouse, *e, e->loop, p.instrument,
                                               [&] (double s) { for (int i = 0; i <= (int) (s * 48000.0 / 512.0); ++i) { b.clear(); p.processBlock (b, none); } },
                                               [&] (const char* name) { snap (*e, name); });
        check (failed.isEmpty(), "LE-07 LOOP's waveform by mouse: a double-click adds a marker, a click selects a splice, a drag moves a marker, an alt-click removes it" + (failed.isEmpty() ? juce::String() : " (" + failed + ")"));
    }
    {
        mouse.click (mouse.at (e->learn));
        const bool on = e->learn.getToggleState();
        mouse.down (mouse.at (e->knobs[kPitch]));
        mouse.up (mouse.at (e->knobs[kPitch]));
        const int armed = p.instrument.learnTarget.load();
        juce::MidiBuffer m;                                         // what the host sends from the track
        m.addEvent (juce::MidiMessage::controllerEvent (1, 30, 64), 0);
        juce::AudioBuffer<float> b (2, 512);
        p.prepareToPlay (48000.0, 512);
        p.processBlock (b, m);
        pump (300);
        check (on && armed == kPitch && p.instrument.ccMap[30].load() == kPitch && ! e->learn.getToggleState() && e->names[kPitch].getText().contains ("cc 30"),
               "MIDI LEARN, then a touch on PITCH, then CC 30 from the host: mapped, shown (\"" + e->names[kPitch].getText().replace ("\n", " ") + "\"), LEARN off again");
        snap (*e, "2-learnt.png");
    }
    {
        const auto from = e->patch.socket (kRadioActivityOut), to = e->patch.socket (kResShapeIn);
        mouse.stroke (mouse.at (e->patch, from), mouse.at (e->patch, to), 16);
        const bool patched = p.patch().cableInto (kResShapeIn) == kRadioActivityOut && patchText (p.patch()) == patchText (e->patch.graph);
        const bool strip = e->depth.isVisible() && e->patch.selected == kResShapeIn;
        const auto track = e->depth.getBounds().toFloat();
        mouse.stroke (mouse.at (*e, track.getCentre()), mouse.at (*e, { track.getX() + track.getWidth() * 0.25f, track.getCentreY() }), 10);
        const float d = p.patch().depthInto (kResShapeIn);
        check (patched && strip && d < -0.2f && juce::exactlyEqual (d, e->patch.graph.depthInto (kResShapeIn)), "a cable dragged from RADIO HITS to SHAPE is the processor's patch; its DEPTH, dragged, is too (" + juce::String (juce::roundToInt (d * 100.0f)) + " %)");
        snap (*e, "3-cable-and-depth.png");
    }
    {
        mouse.click (mouse.at (e->receive));
        const bool on = p.receiving();
        const int hushes = p.instrument.radio.hushCount();
        mouse.click (mouse.at (e->panicButton));
        pump (120);
        check (on && ! p.receiving() && p.instrument.radio.hushCount() == hushes + 1 && ! e->receive.getToggleState(), "RECEIVE by mouse; then PANIC by mouse is the processor's PANIC (the radio hushed, RECEIVE off, shown)");
        mouse.click (mouse.at (e->receiveLearn));
        check (p.learningReceive(), "RECEIVE's LEARN arms its MIDI mapping");
        p.mapping.restore (-1, -1);
    }
    {   // LOCAL's button (docs/p1/PANIC-INSTRUMENT.md, IR4): the PANIC above holds LOCAL and enables it; pressed, LOCAL restarts
        // on the next block and the button greys out again. Added with #48's qualification, after its implementation.
        pump (150);
        const bool held = p.instrument.localHeld() && e->localButton.isEnabled();
        mouse.click (mouse.at (e->localButton));
        const bool asked = p.instrument.localState.load() == Instrument::kLocalRestart;
        juce::MidiBuffer none;
        juce::AudioBuffer<float> b (2, 512);
        p.processBlock (b, none);
        pump (150);
        check (held && asked && ! p.instrument.localHeld() && ! e->localButton.isEnabled(),
               "PANIC by mouse holds LOCAL and enables its button; LOCAL by mouse restarts it on the next block, and the button greys out (held " + juce::String ((int) held) + ", asked " + juce::String ((int) asked) + ")");
        snap (*e, "2b-local.png");
    }

    // ---- UI-08 (docs/p2/ROUTING.md, A33): routing by mouse. The mixer's LEVEL, PAN and MUTE; audio cables made, summed,
    // moved and pulled out, module outputs straight into the mixer's channels, the engine hearing them; saved and opened in
    // a second instance; PANIC arriving (CC 120, from the host) while a cable lifted from its input is being dragged. What it
    // found (the patch, the mixer, LOCAL playing) it leaves as it was.
    std::printf ("UI-08 routing by mouse\n");
    {
        const Graph found = p.patch();
        std::array<float, kNumMixerParams> mixerFound {};
        for (int i = 0; i < kNumMixerParams; ++i) mixerFound[(size_t) i] = p.mixerParameter (i).getValue();
        p.setPatch (Graph::defaultPatch());
        pump (200);
        const auto socket = [&] (int port) { return mouse.at (e->patch, e->patch.socket (port)); };
        const auto plays = [&] { return patchText (p.patch()) == patchText (e->patch.graph); };
        const auto into = [] (Graph g, int to) { int n = 0; for (int from; (from = g.cableInto (to)) >= 0; ++n) g.disconnect (from, to); return n; };
        juce::String knobs;
        bool turned = true;
        for (const int i : { (int) kMixLevel2, (int) kMixPan3 })
        {
            auto& prm = p.mixerParameter (i);
            Gestures g;
            prm.addListener (&g);
            const float before = prm.getValue();
            mouse.stroke (mouse.at (e->mixer.knobs[(size_t) i]), mouse.at (e->mixer.knobs[(size_t) i]) + juce::Point<float> (0, -40));
            prm.removeListener (&g);
            turned = turned && std::abs (prm.getValue() - before) > 0.05f && g.begun == 1 && g.ended == 1;
            knobs << mixerParamIds[i] << " " << juce::String (before, 2) << " to " << juce::String (prm.getValue(), 2) << " (" << g.begun << "/" << g.ended << ") ";
        }
        check (turned, "the mixer's LEVEL and PAN by mouse move their host parameters, each as one gesture: " + knobs.trim());
        mouse.click (mouse.at (e->mixer.mutes[1]));
        const bool on = p.mixerParameter (kMixMute2).getValue() >= 0.5f && e->mixer.mutes[1].getToggleState();
        mouse.click (mouse.at (e->mixer.mutes[1]));
        const bool off = p.mixerParameter (kMixMute2).getValue() < 0.5f && ! e->mixer.mutes[1].getToggleState();
        check (on && off, "MUTE 2 by mouse: on, then off, its host parameter and its button together");

        mouse.stroke (socket (kKoruptSubharmonicOut), socket (kMixerIn2), 16);
        const bool sub = p.patch().cableInto (kMixerIn2) == kKoruptSubharmonicOut && plays();
        mouse.stroke (socket (kLocalAudioOut), socket (kMixerIn3), 16);
        const auto a = socket (kDissolveAudioOut), b = socket (kMixerIn3);      // shift: a second cable summed into the input
        const int shifted = juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier;
        mouse.move (a);
        for (int i = 0; i <= 16; ++i) mouse.send (a + (b - a) * ((float) i / 16.0f), shifted);
        mouse.send (b, juce::ModifierKeys::shiftModifier);
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
        pump (120);
        const bool summed = into (p.patch(), kMixerIn3) == 2 && p.patch().cableInto (kMixerIn2) == kKoruptSubharmonicOut && plays();
        check (sub && summed, "audio cables by mouse, from module outputs straight into the mixer: KORUPT SUB into channel 2, LOCAL and, with shift, DISSOLVE summed into channel 3; the processor's patch (" + patchText (p.patch()) + ")");

        p.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer none;
        for (int k = 0; k < 100; ++k) p.processBlock (buf, none);      // about 1 s
        const float m3 = p.instrument.engine.meterChannel[2].load();
        check (m3 > 0.001f, "the engine hears them: channel 3's meter " + juce::String (m3, 4) + " (LOCAL and DISSOLVE)");

        mouse.stroke (socket (kMixerIn2), socket (kMixerIn4), 16);      // the cable picked up by its input end
        const bool moved = p.patch().cableInto (kMixerIn2) < 0 && p.patch().cableInto (kMixerIn4) == kKoruptSubharmonicOut && plays();
        mouse.stroke (socket (kMixerIn4), mouse.at (e->patch, { e->patch.getWidth() * 0.5f, e->patch.getHeight() * 0.5f }), 16);
        const bool pulled = p.patch().cableInto (kMixerIn4) < 0 && into (p.patch(), kMixerIn3) == 2 && plays();
        check (moved && pulled, "a cable moved by mouse from channel 2 to channel 4, then dropped in space: pulled out, the others kept (" + patchText (p.patch()) + ")");

        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        WildbandProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> qe (q.createEditor());
        pump (300);
        auto* qd = dynamic_cast<WildbandEditor*> (qe.get());
        bool same = qd != nullptr && patchText (q.patch()) == patchText (p.patch()) && patchText (qd->patch.graph) == patchText (p.patch());
        for (int i = 0; i < kNumMixerParams; ++i) same = same && std::abs (q.mixerParameter (i).getValue() - p.mixerParameter (i).getValue()) < 1.0e-6f;
        for (int ch = 0; qd != nullptr && ch < kNumChannels; ++ch) same = same && qd->mixer.mutes[(size_t) ch].getToggleState() == (p.mixerParameter (kMixMute1 + ch).getValue() >= 0.5f);
        qe.reset();
        check (same, "saved and opened in a second instance: its engine's patch, its patch bay, its mixer's parameters and MUTE buttons as this one's");

        float sound = 0.0f;
        for (int k = 0; k < 10; ++k) { p.processBlock (buf, none); sound = std::max (sound, buf.getMagnitude (0, buf.getNumSamples())); }
        const auto before = patchText (p.patch());
        std::array<float, kNumMixerParams> mx {};
        for (int i = 0; i < kNumMixerParams; ++i) mx[(size_t) i] = p.mixerParameter (i).getValue();
        const int hushes = p.instrument.radio.hushCount(), lifted = p.patch().cableInto (kMixerIn3);
        const auto from = socket (kMixerIn3), to = socket (kMixerIn2);
        mouse.down (from);
        for (int i = 1; i <= 8; ++i) mouse.drag (from + (to - from) * ((float) i / 16.0f));      // lifted: the engine's plan changes now
        const bool inFlight = p.patch().cableInto (kMixerIn3) >= 0 && into (p.patch(), kMixerIn3) == 1;
        juce::MidiBuffer cc;
        cc.addEvent (juce::MidiMessage::allSoundOff (1), 0);
        p.processBlock (buf, cc);                                       // the next block: the plan's fade and PANIC together
        for (int k = 0; k < 3; ++k) p.processBlock (buf, none);       // 32 ms after PANIC
        pump (100);
        for (int i = 9; i <= 16; ++i) mouse.drag (from + (to - from) * ((float) i / 16.0f));
        mouse.up (to);
        pump (150);
        float loudest = 0.0f;
        for (int k = 0; k < 20; ++k) { p.processBlock (buf, none); loudest = std::max (loudest, buf.getMagnitude (0, buf.getNumSamples())); }
        Graph expected = loadPatch (before.toStdString());
        expected.disconnect (lifted, kMixerIn3);
        expected.connect (lifted, kMixerIn2, 1.0f);
        bool kept = patchText (p.patch()) == patchText (expected) && plays();
        for (int i = 0; i < kNumMixerParams; ++i) kept = kept && juce::exactlyEqual (p.mixerParameter (i).getValue(), mx[(size_t) i]);
        check (sound > 0.001f && inFlight && kept && p.instrument.radio.hushCount() > hushes && juce::exactlyEqual (loudest, 0.0f),
               "PANIC (CC 120) while a cable lifted from channel 3 is dragged to channel 2: sound before (" + juce::String (sound, 4) + "); the drag completes as patched, "
               "the patch and the mixer otherwise unchanged; exact silence after it (loudest " + juce::String (loudest) + ")");
        p.setPatch (found);
        for (int i = 0; i < kNumMixerParams; ++i) p.mixerParameter (i).setValueNotifyingHost (mixerFound[(size_t) i]);
        pump (200);
        mouse.click (mouse.at (e->localButton));      // PANIC held LOCAL: restarted, as found
        p.processBlock (buf, none);
        pump (200);
        check (patchText (p.patch()) == patchText (found) && patchText (e->patch.graph) == patchText (found) && ! p.instrument.localHeld(), "left as found: the patch, the mixer and LOCAL playing");
        snap (*e, "7-routing.png");
    }

    // ---- UI-09 (docs/p2/ROUTING.md, section 12.3; A42, S1 to S3): the patch field's normals by mouse - one disconnected by a
    // double-click, the engine's plan following it; the dashed normal moved from IN 1 to IN 2 - KORUPT's IN VOICE and its
    // switch by mouse, all saved and opened in a second instance. What it found it leaves as it was.
    std::printf ("UI-09 normals and KORUPT's IN VOICE by mouse\n");
    {
        const Graph found = p.patch();
        const bool onFound = p.instrument.koruptOn.load() == 1, voiceFound = p.instrument.koruptVoice.load() != 0;
        p.setPatch (Graph::defaultPatch());
        pump (200);
        const auto socket = [&] (int port) { return mouse.at (e->patch, e->patch.socket (port)); };
        const auto plays = [&] { return patchText (p.patch()) == patchText (e->patch.graph); };
        const auto planned = [&]       // the engine's plan is the patch's (as StateCheck's samePlan)
        {
            const auto want = RoutingPlan::fromGraph (p.patch());
            const auto got = p.instrument.plans.read();
            for (int i = 0; i < kNumInputs; ++i)
                if (std::memcmp (got.source[i], want.source[i], sizeof (want.source[i])) != 0 || ! juce::exactlyEqual (got.depth[i], want.depth[i])) return false;
            return true;
        };
        const auto twice = [&] (juce::Point<float> at) { mouse.down (at); mouse.up (at); mouse.down (at); mouse.up (at); pump (520); };

        const bool before = p.patch().normalConnected (kMixerIn1) && planned();
        twice (socket (kMixerIn1));
        const bool off = ! p.patch().normalConnected (kMixerIn1) && p.patch().normalConnected (kDelayAudioIn) && plays() && planned();
        twice (socket (kMixerIn1));
        const bool back = p.patch().normalConnected (kMixerIn1) && plays() && planned();
        check (before && off && back, "channel 1's normal disconnected by a double-click, and connected again by another: the processor's patch, its patch bay and the engine's plan follow ("
                                          + juce::String ((int) before) + juce::String ((int) off) + juce::String ((int) back) + ")");

        mouse.stroke (socket (kMixerIn1), socket (kMixerIn2), 16);      // the dashed line picked up by its input end
        const bool moved = ! p.patch().normalConnected (kMixerIn1) && p.patch().cableInto (kMixerIn2) == kResAudioOut && p.patch().cableInto (kMixerIn1) < 0 && plays() && planned();
        check (moved, "the dashed normal moved by mouse from IN 1 to IN 2: VOICE OUT cabled into IN 2, channel 1's normal disconnected, the engine's plan following (" + patchText (p.patch()) + ")");
        snap (*e, "8-normals.png");

        Heard heard;
        p.addListener (&heard);
        const bool wasOn = p.instrument.koruptOn.load() == 1, wasIn = p.instrument.koruptVoice.load() != 0;
        mouse.click (mouse.at (e->korupt.inVoice));
        const bool voiceOff = (p.instrument.koruptVoice.load() != 0) == ! wasIn && e->korupt.inVoice.getToggleState() == ! wasIn;
        mouse.click (mouse.at (e->korupt.on));
        const bool switched = (p.instrument.koruptOn.load() == 1) == ! wasOn && e->korupt.on.getToggleState() == ! wasOn;
        p.removeListener (&heard);
        check (voiceOff && switched && heard.state >= 2, "KORUPT's IN VOICE and its switch by mouse: each moves the instrument and its button together, the host told there is something to save ("
                                                            + juce::String ((int) voiceOff) + juce::String ((int) switched) + ", " + juce::String (heard.state) + ")");

        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        WildbandProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> qe (q.createEditor());
        pump (300);
        auto* qd = dynamic_cast<WildbandEditor*> (qe.get());
        const bool same = qd != nullptr && patchText (q.patch()) == patchText (p.patch()) && patchText (qd->patch.graph) == patchText (p.patch()) && ! q.patch().normalConnected (kMixerIn1)
                          && q.instrument.koruptOn.load() == p.instrument.koruptOn.load() && q.instrument.koruptVoice.load() == p.instrument.koruptVoice.load()
                          && qd->korupt.on.getToggleState() == e->korupt.on.getToggleState() && qd->korupt.inVoice.getToggleState() == e->korupt.inVoice.getToggleState();
        qe.reset();
        check (same, "saved and opened in a second instance: its patch (channel 1's normal disconnected, VOICE OUT into IN 2), its patch bay, KORUPT's switch and IN VOICE and their buttons as this one's");

        // ---- UI-10 (docs/p2/ROUTING.md, section 13.3; A45, S7): MASTER IN by mouse, on the same field - its socket named, its
        // normal dashed from MIX; disconnected by a double-click and connected by another; REVERB OUT cabled into it by a
        // stroke; the engine's plan following each (its normal too). Left as found with the rest, below.
        std::printf ("UI-10 MASTER IN by mouse (A45)\n");
        {
            const auto normalPlanned = [&] { return p.instrument.plans.read().normalOff[kMasterAudioIn - kFirstInput] == ! p.patch().normalConnected (kMasterAudioIn); };
            const bool named = std::string (moduleNames[ports[kMasterAudioIn].module]) == "MASTER" && std::string (ports[kMasterAudioIn].label) == "IN"
                               && e->patch.socketAt (e->patch.socket (kMasterAudioIn)) == kMasterAudioIn && e->patch.getLocalBounds().toFloat().contains (e->patch.socket (kMasterAudioIn))
                               && e->patch.normalSocket (kMasterAudioIn) == kMixerMixOut && p.patch().normalConnected (kMasterAudioIn) && p.patch().cableInto (kMasterAudioIn) < 0;
            twice (socket (kMasterAudioIn));
            const bool off = ! p.patch().normalConnected (kMasterAudioIn) && plays() && planned() && normalPlanned();
            twice (socket (kMasterAudioIn));
            const bool back = p.patch().normalConnected (kMasterAudioIn) && plays() && planned() && normalPlanned();
            mouse.stroke (socket (kReverbAudioOut), socket (kMasterAudioIn), 16);
            const bool cabled = p.patch().cableInto (kMasterAudioIn) == kReverbAudioOut && plays() && planned();
            snap (*e, "9-master-in.png");
            check (named && off && back && cabled, "UI-10 MASTER's socket named on the field, its normal dashed from MIX; a double-click disconnects it, another connects it; a stroke cables REVERB OUT into it; "
                                                   "the processor's patch, its patch bay and the engine's plan follow each (" + juce::String ((int) named) + juce::String ((int) off) + juce::String ((int) back)
                                                   + juce::String ((int) cabled) + ")");
        }

        p.setPatch (found);
        p.setKorupt (onFound);
        p.setKoruptVoice (voiceFound);
        pump (200);
        check (patchText (p.patch()) == patchText (found) && patchText (e->patch.graph) == patchText (found) && (p.instrument.koruptOn.load() == 1) == onFound
                   && (p.instrument.koruptVoice.load() != 0) == voiceFound && e->korupt.on.getToggleState() == onFound && e->korupt.inVoice.getToggleState() == voiceFound,
               "left as found: the patch, KORUPT's switch and IN VOICE, and their buttons");
    }

    // ---- UI-03: the host's side
    std::printf ("UI-03 the host's side\n");
    {
        p.parameter (kDrift).setValueNotifyingHost (0.9f);
        pump (300);
        check (std::abs (e->knobs[kDrift].getValue() - 0.9) < 1.0e-4, "DRIFT set by the host: its knob follows (" + juce::String (e->knobs[kDrift].getValue(), 3) + ")");
        WildbandProcessor q;
        Graph g = Graph::defaultPatch();
        g.disconnect (kRadioLevelOut, kResDriftIn);
        q.setPatch (g);
        q.instrument.dissolve = 3;
        juce::MemoryBlock mb;
        q.getStateInformation (mb);
        Heard heard;
        p.addListener (&heard);
        p.setStateInformation (mb.getData(), (int) mb.getSize());
        pump (400);
        p.removeListener (&heard);
        check (patchText (e->patch.graph) == patchText (g) && e->places.getSelectedId() == 4 && heard.state == 0, "a restored state shows its patch and choices, and nothing is written back (" + juce::String (heard.state) + " notifications)");
    }

    // ---- UI-04: closed and opened again
    std::printf ("UI-04 closed and opened again\n");
    {
        const auto patchBefore = patchText (p.patch());
        const double drift = p.parameter (kDrift).get();
        w.clearContentComponent();
        made.reset();
        bool same = true;
        for (int k = 0; k < 5; ++k)
        {
            made.reset (p.createEditor());
            w.setContentNonOwned (made.get(), true);
            pump (250);
            auto* again = dynamic_cast<WildbandEditor*> (made.get());
            same = same && again != nullptr && patchText (again->patch.graph) == patchBefore && std::abs (again->knobs[kDrift].getValue() - drift) < 1.0e-4 && again->places.getSelectedId() == 4;
            w.clearContentComponent();
            made.reset();
            pump (100);
        }
        check (same, "five times closed and opened again: no crash, each shows the same knobs, patch and choices");
        made.reset (p.createEditor());
        w.setContentNonOwned (made.get(), true);
        e = dynamic_cast<WildbandEditor*> (made.get());
        pump (300);
    }

    // ---- UI-05: two instances, each its own
    std::printf ("UI-05 two instances\n");
    {
        WildbandProcessor other;
        std::unique_ptr<juce::AudioProcessorEditor> otherMade (other.createEditor());
        auto* f = dynamic_cast<WildbandEditor*> (otherMade.get());
        Win w2 (*f, 1060);
        pump (500);
        Mouse mouse2 { *f, w2.getPeer() };
        const auto knobsBefore = p.parameter (kShape).get();
        mouse2.stroke (mouse2.at (f->knobs[kShape]), mouse2.at (f->knobs[kShape]) + juce::Point<float> (0, -60));
        mouse2.stroke (mouse2.at (f->patch, f->patch.socket (kLocalAudioOut)), mouse2.at (f->patch, f->patch.socket (kResAudioIn)), 16);
        mouse2.click (mouse2.at (f->modes[1]));
        mouse2.click (mouse2.at (f->receive));
        const bool otherActed = std::abs (other.parameter (kShape).get() - paramDefaults[kShape]) > 0.05f && other.patch().cableInto (kResAudioIn) == kLocalAudioOut && other.instrument.mode.load() == 1 && other.receiving();
        const bool firstUntouched = juce::exactlyEqual (p.parameter (kShape).get(), knobsBefore) && p.patch().cableInto (kResAudioIn) == kRadioAudioOut && p.instrument.mode.load() == 0 && ! p.receiving() && other.instrument.ccMap[30].load() < 0;
        check (otherActed && firstUntouched, "the second instance's knob, cable, DRY and RECEIVE act on it alone; the first's MIDI map is its own");
        snap (*f, "4-second-instance.png");
        other.setReceive (false);
        mouse2.click (mouse2.at (f->modes[0]));
        w2.clearContentComponent();
    }

    // ---- UI-06: tuning from the editor opens no connection while RECEIVE is off (the counting test server)
    std::printf ("UI-06 no connection without RECEIVE\n");
    if (! serverLog.existsAsFile()) check (false, "UI-06 INCONCLUSIVE: no server log (run through tools/run_editor_check.sh)");
    else
    {
        WildbandProcessor live;
        std::unique_ptr<juce::AudioProcessorEditor> liveMade (live.createEditor());
        auto* l = dynamic_cast<WildbandEditor*> (liveMade.get());
        Win w3 (*l, 80);
        pump (300);
        Mouse m3 { *l, w3.getPeer() };
        {
            Player play (live);
            pump (1500);                                              // the host is playing: RECEIVE alone is missing
            const double t0 = (double) juce::Time::currentTimeMillis() / 1000.0;
            const int c0 = live.instrument.radio.connects.load();
            for (int slot : { 1, 3, 0 }) m3.click (m3.at (l->dialView, { l->dialView.getWidth() * ((float) slot + 0.5f) / kNumStations, l->dialView.getHeight() * 0.5f }));
            m3.click (m3.at (l->nav[1]));
            m3.click (m3.at (l->nav[0]));
            m3.stroke (m3.at (l->knobs[kTune]), m3.at (l->knobs[kTune]) + juce::Point<float> (0, -80), 16);
            pump (1500);
            const int none = opens (serverLog, t0), radioNone = live.instrument.radio.connects.load() - c0;
            check (none == 0 && radioNone == 0, "RECEIVE off, the host playing: three station clicks, < >, and TUNE dragged open " + juce::String (none) + " connections at the server (" + juce::String (radioNone) + " attempts)");
            const double t1 = (double) juce::Time::currentTimeMillis() / 1000.0;
            m3.click (m3.at (l->dialView, { l->dialView.getWidth() * 0.5f / kNumStations, l->dialView.getHeight() * 0.5f }));
            m3.click (m3.at (l->receive));
            bool liveNow = false;
            for (int k = 0; k < 80 && ! liveNow; ++k) { pump (100); liveNow = live.instrument.radio.state() == Radio::State::Playing; }
            pump (600);
            check (opens (serverLog, t1) >= 1 && liveNow, "control: RECEIVE on connects (" + juce::String (opens (serverLog, t1)) + " opened), and the station plays");
            snap (*l, "5-receiving.png");
            live.setReceive (false);
            pump (300);
        }
        w3.clearContentComponent();
    }

    w.clearContentComponent();
    made.reset();
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails == 0 ? 0 : 1;
}

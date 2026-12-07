// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// The plug-ins' editor (docs/p1/PLUGIN-UI.md, UI-01..UI-06): the real WildbandProcessor and its editor, in this process,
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

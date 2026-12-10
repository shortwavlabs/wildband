// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// Per-cable DEPTH, operated (docs/p0/DEPTH-INTERACTION.md): the real MainComponent in a real window, driven by mouse
// events through its native peer, so hit testing, z-order, capture and drags are the app's own. Muted; no radio, no
// audio device, no settings written. The window comes to the front for about half a minute: JUCE ignores events for a
// window that another one covers, and the first check proves that events arrive at all.
//   wildband_depth_check [folder for screenshots]      (built with -fno-access-control: it reads the app's own members)
#include <juce_audio_utils/juce_audio_utils.h>
#undef START_JUCE_APPLICATION
#define START_JUCE_APPLICATION(X)
#include "../src/Main.cpp"
#include "LoopEditorCheck.h"

#include <cstdio>
#include <cstdlib>

using namespace wildband;
static int fails = 0, n = 0;
static void check (bool ok, const juce::String& s) { ++n; fails += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", s.toRawUTF8()); }
static void note (const juce::String& s) { std::printf ("  ....  %s\n", s.toRawUTF8()); }
struct Win final : juce::DocumentWindow { Win (MainComponent* m) : DocumentWindow ("WILDBAND depth check", juce::Colours::black, 7) { setUsingNativeTitleBar (true); setContentOwned (m, true); setResizable (true, false); centreWithSize (getWidth(), getHeight()); setVisible (true); } void closeButtonPressed() override {} };
static void pump (int ms = 60) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
struct Mouse
{
    juce::Component& main; juce::ComponentPeer* peer;
    void send (juce::Point<float> p, int mods) { auto q = peer->getComponent().getLocalPoint (&main, p); juce::ModifierKeys::currentModifiers = juce::ModifierKeys (mods); peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, q, juce::ModifierKeys (mods), juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis()); pump (15); }
    void move (juce::Point<float> p) { send (p, 0); }
    void down (juce::Point<float> p) { move (p); send (p, juce::ModifierKeys::leftButtonModifier); }
    void drag (juce::Point<float> p) { send (p, juce::ModifierKeys::leftButtonModifier); }
    void up (juce::Point<float> p) { send (p, 0); }
    void click (juce::Point<float> p) { down (p); up (p); pump (520); }       // beyond the double-click time
    void dbl (juce::Point<float> p) { down (p); up (p); down (p); up (p); pump (520); }
    void stroke (juce::Point<float> a, juce::Point<float> b, int steps = 12) { down (a); for (int i = 1; i <= steps; ++i) drag (a + (b - a) * ((float) i / (float) steps)); up (b); }
};
static juce::String what (juce::Component* c, MainComponent& m) { if (c == &m.patch) return "patch bay"; if (c == &m.depth) return "DEPTH slider"; if (c == &m.depthRoute) return "DEPTH route label"; if (c == &m.hint) return "hint label"; if (c == &m) return "background"; for (auto* p = c; p != nullptr; p = p->getParentComponent()) if (p == &m.depth) return "DEPTH value box"; return c == nullptr ? juce::String ("nothing") : juce::String ("other: ") + c->getName(); }
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    settingsProfile = "integration";
    auto* m = new MainComponent ({}, true, -1, {});      // muted: never saves settings
    m->stopTimer();                                       // no radio, no audio device; the DEPTH control does not depend on the timer
    m->instrument.radio.resume ({});
    Win w (m);
    juce::Process::makeForegroundProcess(); w.setAlwaysOnTop (true); w.toFront (true);
    pump (500);
    Mouse mouse { *m, w.getPeer() };
    auto reset = [&] { m->load (Factory::Wildband); m->patch.select (-1, -1);      /* A53: "WILDBAND", its cables as played */ m->hint.setVisible (true); pump (30); };
    auto inMain = [&] (juce::Point<float> p) { return m->getLocalPoint (&m->patch, p); };
    auto depths = [&] { juce::String s; for (int i = kFirstInput; i < kNumPorts; ++i) if (m->patch.graph.cableInto (i) >= 0) s << juce::String (ports[i].label) << "=" << juce::roundToInt (m->patch.graph.depthInto (i) * 100) << " "; return s; };
    auto cablePoint = [&] (int to) -> juce::Point<float> { const auto a = m->patch.socket (m->patch.graph.cableInto (to)), b = m->patch.socket (to); const auto path = PatchBay::cable (a, b); for (float t = 0.2f; t < 0.9f; t += 0.02f) { const auto p = path.getPointAlongPath (path.getLength() * t); const int c = m->patch.cableAt (p); if (c >= 0 && m->patch.graph[c].to == to && m->patch.graph[c].from == m->patch.graph.cableInto (to) && m->patch.socketAt (p) < 0) return p; } return { -1, -1 }; };      // cableAt: the cable's index since 353ac46 (A55)
    auto snap = [&] (const char* name) { if (argc > 1) { juce::FileOutputStream o { juce::File (juce::String (argv[1])).getChildFile (name) }; o.setPosition (0); o.truncate(); juce::PNGImageFormat().writeImageToStream (m->createComponentSnapshot (m->getLocalBounds(), true, 2.0f), o); } };
    std::printf ("window content %d x %d, patch bay %s\n", m->getWidth(), m->getHeight(), m->patch.getBounds().toString().toRawUTF8());
    // CONTROL: events are delivered at all - a mode button and a knob respond
    { mouse.click (m->modes[1].getBounds().toFloat().getCentre()); const bool dry = m->modes[1].getToggleState(); mouse.click (m->modes[0].getBounds().toFloat().getCentre()); const auto k = m->knobs[kTone].getBounds().toFloat().getCentre(); const double v0 = m->knobs[kTone].getValue(); mouse.stroke (k, k + juce::Point<float> (0, -60)); const bool knob = std::abs (m->knobs[kTone].getValue() - v0) > 0.05; if (! dry || ! knob) { std::printf ("CONTROL FAILED: events are not delivered (button %d, knob %d) - inconclusive\n", dry, knob); return 99; } std::printf ("control: a button and a knob respond to the harness's mouse\n"); }
    reset(); snap ("1-nothing-selected.png");
    std::printf ("1. selecting each control cable with the mouse\n");
    for (int to = kFirstInput; to < kNumPorts; ++to)
    {
        if (m->patch.graph.cableInto (to) < 0 || ports[to].type != PortType::CV) continue;
        reset();
        const auto p = cablePoint (to);
        if (p.x < 0) { check (false, juce::String (ports[to].label) + ": no point of this cable can be hit"); continue; }
        mouse.click (inMain (p));
        check (m->patch.selected == to && m->depth.isVisible() && m->depthRoute.isVisible() && ! m->hint.isVisible(), juce::String ("click the cable into ") + ports[to].label + ": selected, strip visible: \"" + m->depthRoute.getText() + "\" at " + juce::String (m->depth.getValue()) + " %");
    }
    std::printf ("2. the box on the cable (the badge)\n");
    reset();
    const int to = kResDampIn;      // RADIO LEVEL > TONE
    mouse.click (inMain (cablePoint (to)));
    const auto a = m->patch.socket (m->patch.graph.cableInto (to)), b = m->patch.socket (to);
    const auto path = PatchBay::cable (a, b);
    const auto badge = path.getPointAlongPath (path.getLength() * 0.55f);
    snap ("2-cable-selected.png");
    note ("badge centre is over: " + what (m->getComponentAt (inMain (badge).toInt()), *m) + "; badge size 46 x 16");
    juce::String before = depths();
    mouse.click (inMain (badge));
    note ("after clicking the badge: selected " + juce::String (m->patch.selected == to ? "the same cable" : m->patch.selected < 0 ? "NOTHING (deselected)" : "ANOTHER cable (" + juce::String (ports[m->patch.selected].label) + ")"));
    note ("clicking the badge: " + juce::String (depths() == before ? "changes nothing" : "changes a depth"));
    m->patch.select (to);
    mouse.stroke (inMain (badge), inMain (badge + juce::Point<float> (-60, 0)));
    note ("dragging the badge sideways: " + juce::String (depths() == before ? "changes nothing" : "changes a depth"));
    m->patch.select (to);
    mouse.stroke (inMain (badge), inMain (badge + juce::Point<float> (0, -40)));
    note ("dragging the badge up: " + juce::String (depths() == before ? "changes nothing" : "changes a depth"));
    m->patch.select (to); mouse.dbl (inMain (badge));
    note ("double-clicking the badge: " + juce::String (depths() == before ? "changes nothing" : "changes a depth"));
    {   // where other cables cross under the selected cable's badge, pressing the badge must not select one of them
        m->patch.graph = Graph();      // the owner's saved patch (2026-11-30)
        for (auto c : std::initializer_list<std::pair<int, int>> { { kRadioActivityOut, kResExciteIn }, { kRadioAudioOut, kResAudioIn }, { kRadioActivityOut, kResPitchIn }, { kRadioLevelOut, kResDriftIn }, { kRadioLevelOut, kResFeedbackIn }, { kRadioLevelOut, kResDampIn }, { kRadioActivityOut, kResShapeIn } }) m->patch.graph.connect (c.first, c.second);
        m->patch.onChange();
        int wrong = 0; juce::String where;
        for (int i = kFirstInput; i < kNumPorts; ++i)
        {
            if (m->patch.graph.cableInto (i) < 0 || ports[i].type != PortType::CV) continue;
            m->patch.select (i);
            const auto p2 = PatchBay::cable (m->patch.socket (m->patch.graph.cableInto (i)), m->patch.socket (i));
            mouse.click (inMain (p2.getPointAlongPath (p2.getLength() * 0.55f)));
            if (m->patch.selected != i) { ++wrong; where << " " << ports[i].label << "->" << (m->patch.selected < 0 ? "none" : ports[m->patch.selected].label); }
        }
        check (wrong == 0, "pressing a selected cable's badge keeps that cable selected (" + juce::String (wrong) + " of 6 selected another:" + where + ")");
    }
    std::printf ("3. the DEPTH strip\n");
    reset(); mouse.click (inMain (cablePoint (to)));
    const auto layout = m->look.getSliderLayout (m->depth);
    const auto track = layout.sliderBounds.toFloat() + m->depth.getPosition().toFloat();
    note ("strip: route label " + m->depthRoute.getBounds().toString() + ", slider " + m->depth.getBounds().toString() + ", of which track " + juce::String (layout.sliderBounds.getWidth()) + " px for 200 steps, value box " + layout.textBoxBounds.toString());
    note ("distance from the badge to the slider: " + juce::String (juce::roundToInt (inMain (badge).getDistanceFrom (track.getCentre()))) + " px; from the click on the cable: " + juce::String (juce::roundToInt (inMain (cablePoint (to)).getDistanceFrom (track.getCentre()))) + " px");
    note ("route text width " + juce::String (juce::roundToInt (juce::GlyphArrangement::getStringWidth (m->depthRoute.getFont(), m->depthRoute.getText()))) + " px in a " + juce::String (m->depthRoute.getWidth()) + " px label");
    for (auto p : { track.getCentre(), track.getRelativePoint (1.0f, 0.5f) - juce::Point<float> (3, 0), track.getRelativePoint (0.0f, 0.5f) + juce::Point<float> (3, 0) }) note ("hit test at " + p.toInt().toString() + ": " + what (m->getComponentAt (p.toInt()), *m));
    auto xFor = [&] (double v) { return m->depth.getX() + m->depth.getPositionOfValue (v); };
    const float y = track.getCentreY();
    auto expect = [&] (double v, const juce::String& how) { const float g = m->patch.graph.depthInto (to), d = playedOf (m->instrument.cables.read()).graph.depthInto (to);      /* A51: the patch handed to the audio thread (A53: an edit holds it explicit) */ check (std::abs (g * 100 - v) < 6.0 && std::abs (g - d) < 1.0e-6f, how + ": graph " + juce::String (g * 100, 0) + " %, published to the audio thread " + juce::String (d * 100, 0) + " % (aimed at " + juce::String (v, 0) + ")"); };
    mouse.stroke ({ xFor (100), y }, { xFor (50), y }); expect (50, "drag the thumb from +100 to +50");
    mouse.stroke ({ xFor (50), y }, { xFor (0), y }); expect (0, "drag on to 0"); snap ("3-depth-zero.png");
    mouse.stroke ({ xFor (0), y }, { xFor (-75), y }); expect (-75, "drag on to -75"); snap ("4-depth-negative.png");
    check (depths().contains ("TONE=-") , "all depths now: " + depths());
    { juce::String others; bool ok = true; for (int i = kFirstInput; i < kNumPorts; ++i) if (i != to && m->patch.graph.cableInto (i) >= 0) ok = ok && std::abs (m->patch.graph.depthInto (i) - 1.0f) < 1.0e-6f; check (ok, "every other cable still at +100 %"); }
    mouse.click ({ xFor (30), y }); expect (30, "a click on the track jumps there");
    mouse.dbl ({ xFor (30), y }); expect (0, "a double-click on the slider returns to 0");
    if (auto* box = m->depth.getChildComponent (0)) { const auto c = m->getLocalPoint (box, box->getLocalBounds().toFloat().getCentre()); note ("value box hit test: " + what (m->getComponentAt (c.toInt()), *m)); mouse.click (c); auto* l = dynamic_cast<juce::Label*> (box); check (l != nullptr && l->isBeingEdited(), "one click on the value box opens it for typing"); if (l != nullptr && l->getCurrentTextEditor() != nullptr) { l->getCurrentTextEditor()->setText ("-40"); l->hideEditor (false); pump (60); } expect (-40, "typing -40"); }
    std::printf ("4. deselecting and switching\n");
    mouse.click (inMain ({ 4.0f, 100.0f })); check (m->patch.selected < 0 && ! m->depth.isVisible() && m->hint.isVisible(), "a click on empty space deselects and hides the strip");
    mouse.click (inMain (cablePoint (kResDriftIn))); check (m->patch.selected == kResDriftIn && juce::roundToInt (m->depth.getValue()) == 100, "another cable shows its own value (" + juce::String (m->depth.getValue()) + " %)");
    mouse.click (inMain (cablePoint (to))); check (m->patch.selected == to && juce::roundToInt (m->depth.getValue()) == -40, "back to the first: its value is kept (" + juce::String (m->depth.getValue()) + " %)");
    mouse.click (inMain (m->patch.socket (kResDriftIn))); check (m->patch.selected == kResDriftIn, "clicking an occupied input socket selects its cable");
    mouse.click (inMain (cablePoint (kResAudioIn))); note ("selecting the audio cable: strip " + juce::String (m->depth.isVisible() ? "visible" : "hidden") + ", hint \"" + m->hint.getText() + "\"");
    std::printf ("4b. cables from either end, in the window (docs/p2/ROUTING.md, sections 16.12 and 16.13, PG-11)\n");
    {
        reset();
        auto& g = m->patch.graph;
        auto fanOut = [&] (int o) { int k = 0; for (int c = 0; c < g.size(); ++c) k += g[c].from == o; return k; };
        auto at = [&] (int port) { return inMain (m->patch.socket (port)); };
        int in = -1, out = -1, out2 = -1;      // a free audio input, and two free outputs it takes
        for (int i = kFirstInput; i < kNumPorts && in < 0; ++i)
        {
            if (ports[i].type != PortType::Audio || g.cableInto (i) >= 0) continue;
            out = out2 = -1;
            for (int o = 0; o < kFirstInput && out2 < 0; ++o) if (fanOut (o) == 0 && g.check (o, i) == ConnectError::None) (out < 0 ? out : out2) = o;
            if (out2 >= 0) in = i;
        }
        if (in < 0) check (false, "INCONCLUSIVE: WILDBAND's patch has no free audio input with two free outputs");
        else
        {
            const Graph before = g;
            const auto space = inMain ({ 4.0f, 100.0f });
            const juce::String names = juce::String (ports[out].id) + ", " + ports[out2].id + " and " + ports[in].id;
            mouse.stroke (at (in), at (out)); pump (30);
            check (g.contains (out, in) && g.size() == before.size() + 1 && m->patch.selected == in && m->patch.selectedFrom == out, "a drag from a free input to an output makes the cable, and selects it (" + names + ")");
            const Graph made = g;
            mouse.stroke (at (out), at (out2)); pump (30);
            const bool fresh = g == made;      // G2 (section 16.13): selected because it was just made, not clicked: the drag is a new cable, and an output refuses it
            mouse.click (at (out)); pump (30);
            const bool clicked = m->patch.selected == in && m->patch.selectedFrom == out && m->patch.gestures.armed (out, in) == out;
            mouse.stroke (at (out), at (out2)); pump (30);
            check (fresh && clicked && g.contains (out2, in) && ! g.contains (out, in) && g.size() == before.size() + 1 && m->patch.selectedFrom == out2,
                   "a drag from the new cable's output to another output changes nothing until the cable is clicked (G2); clicked, that drag moves its output end there");
            const Graph held = g;
            mouse.down (at (in));
            for (int i = 1; i <= 8; ++i) mouse.drag (at (in) + (space - at (in)) * ((float) i / 8.0f));
            const bool carried = m->patch.gestures.carrying() && g == held;
            const bool byWindow = w.getPeer()->handleKeyPress (juce::KeyPress::escapeKey, 0);
            if (! byWindow) m->patch.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
            mouse.up (space); pump (30);
            check (carried && g == held, juce::String ("Escape while the cable's input end is carried: the patch is not changed during the drag, and the release in empty space removes nothing (the key ")
                                             + (byWindow ? "through the window)" : "given to the field directly: the window did not have the keyboard)"));
            mouse.stroke (at (out2), space); pump (30);
            check (g == before && m->patch.selected < 0, "a drag of its output end into empty space pulls the cable out (it stays the one clicked through its move): the patch is WILDBAND's again, cable for cable");
        }
    }
    std::printf ("5. at other window sizes\n");
    for (auto size : { juce::Point<int> (860, kMinHeight), juce::Point<int> (980, kDefaultHeight), juce::Point<int> (1600, 1000) })
    {
        w.setContentComponentSize (size.x, size.y); pump (100); reset(); m->patch.select (to);
        const auto l2 = m->look.getSliderLayout (m->depth);
        note (juce::String (m->getWidth()) + " x " + juce::String (m->getHeight()) + ": track " + juce::String (l2.sliderBounds.getWidth()) + " px, value box " + juce::String (l2.textBoxBounds.getWidth()) + " px, route label " + juce::String (m->depthRoute.getWidth()) + " px");
        check (l2.sliderBounds.getWidth() >= 200, "   the DEPTH track is at least 200 px (one per step)");
        check (m->depthRoute.getWidth() >= juce::roundToInt (juce::GlyphArrangement::getStringWidth (m->depthRoute.getFont(), "DEPTH  RADIO LEVEL > FEEDBACK")), "   the longest route name fits its label");
        snap (size.x == 860 ? "5-minimum-window.png" : size.x == 980 ? "6-default-window.png" : "7-large-window.png");
        mouse.stroke ({ m->depth.getX() + m->depth.getPositionOfValue (100), (float) m->depth.getBounds().getCentreY() }, { m->depth.getX() + m->depth.getPositionOfValue (-100), (float) m->depth.getBounds().getCentreY() });
        check (std::abs (m->patch.graph.depthInto (to) + 1.0f) < 0.12f, "   drag end to end reaches " + juce::String (m->patch.graph.depthInto (to) * 100, 0) + " %");
    }
    std::printf ("6. the selectors (docs/p1/RINGS-R8.md), with the mouse\n");
    w.setContentComponentSize (980, kDefaultHeight); pump (200);
    // Opens a menu by clicking what opens it, then clicks its row-th entry (headers and separators count). JUCE closes a menu
    // when the process leaves the foreground, so the menu is held by a SafePointer and checked before every event: a menu
    // that closes by itself mid-pick makes the run inconclusive (exit 99), never a pass or a product failure.
    auto inconclusive = [] (const char* why) { std::printf ("INCONCLUSIVE: %s (foreground %d) - run again hands off\n", why, (int) juce::Process::isForegroundProcess()); std::fflush (stdout); std::exit (99); };
    auto pick = [&] (juce::Component& opener, int row)
    {
        mouse.down (opener.getBounds().toFloat().getCentre()); mouse.up (opener.getBounds().toFloat().getCentre());
        pump (400);
        juce::Component::SafePointer<juce::Component> menu;
        for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i) if (auto* c = juce::Desktop::getInstance().getComponent (i); c != &w && c->isVisible() && c->getPeer() != nullptr) menu = c;
        if (menu == nullptr && ! juce::Process::isForegroundProcess()) inconclusive ("no menu opened while the process was in the background");
        if (menu == nullptr || row >= menu->getNumChildComponents()) return false;
        const auto at = menu->getChildComponent (row)->getBounds().toFloat().getCentre();
        auto send = [&] (juce::Point<float> p, int mods, int ms)      // one event, then a pump that may close the menu
        {
            if (menu == nullptr || menu->getPeer() == nullptr) inconclusive ("the menu closed before its entry was clicked");
            Mouse { *menu, menu->getPeer() }.send (p, mods); pump (ms);
        };
        send (at - juce::Point<float> (6, 0), 0, 120); send (at, 0, 120); send (at, juce::ModifierKeys::leftButtonModifier, 60); send (at, 0, 400);
        return true;
    };
    snap ("8-selectors.png");
    // DISSOLVE's five places from its menu: withdrawn with the selector (UI-11 b; docs/p2/ROUTING.md, section 16.6, A53)
    check (pick (m->feedbackModes, 1) && m->instrument.decay.load() == 1 && pick (m->feedbackModes, 0) && m->instrument.decay.load() == 0, "FEEDBACK: damps the strings, and back");
    check (pick (m->driftModes, 1) && m->instrument.drift.load() == 1 && pick (m->driftModes, 0) && m->instrument.drift.load() == 0, "DRIFT: a movement, and back");
    check (pick (m->models, 2) && m->instrument.model.load() == 2 && pick (m->models, 0) && m->instrument.model.load() == 0, "the model: the third, and back to the first");
    std::printf ("7. LOOP's waveform editor (docs/p1/LOOP-EDITOR.md, LE-07), the instrument's callbacks run here (no audio device)\n");
    {
        float l[512], r[512];
        float* outs[2] = { l, r };
        m->instrument.prepareForHost (48000.0, 512);
        const auto failed = loopEditorByMouse (mouse, *m, m->loop, m->instrument,
                                               [&] (double s) { for (int i = 0; i <= (int) (s * 48000.0 / 512.0); ++i) m->instrument.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, {}); },
                                               [&] (const char* name) { snap (name); });
        check (failed.isEmpty(), "LE-07 LOOP's waveform by mouse: a double-click adds a marker, a click selects a splice, a drag moves a marker, an alt-click removes it" + (failed.isEmpty() ? juce::String() : " (" + failed + ")"));
    }
    std::printf ("%d checks, %d failed\n", n, fails);
    return fails;
}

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
#include "NativeInput.h"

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
    void strokeWith (int mods, juce::Point<float> a, juce::Point<float> b, int steps = 12) { move (a); send (a, mods | juce::ModifierKeys::leftButtonModifier); for (int i = 1; i <= steps; ++i) send (a + (b - a) * ((float) i / (float) steps), mods | juce::ModifierKeys::leftButtonModifier); send (b, mods); }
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
    auto cablePoint = [&] (int to) -> juce::Point<float> { const auto a = m->patch.socket (m->patch.graph.cableInto (to)), b = m->patch.socket (to); const auto path = PatchBay::cable (a, b); for (float t = 0.2f; t < 0.9f; t += 0.02f) { const auto p = path.getPointAlongPath (path.getLength() * t); const auto h = m->patch.hit (p); const int c = h.cable; if (h.socket < 0 && c >= 0 && m->patch.graph[c].to == to && m->patch.graph[c].from == m->patch.graph.cableInto (to)) return p; } return { -1, -1 }; };      // by the field's whole hit test: a plug comes before a cable (A61)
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
    // A cable's plug, as the hand sees it: the cable's path from 16 px along from its socket (A61: the plug is drawn from 15
    // to 32 px), at the first point there outside every socket's hit (a socket comes first); else at 22 px
    auto plugPoint = [&] (int from, int to, int end) -> juce::Point<float> {
        const auto path = PatchBay::cable (m->patch.socket (from), m->patch.socket (to));
        auto at = [&] (float d) { return path.getPointAlongPath (end == from ? d : path.getLength() - d); };
        for (float d = 16.0f; d <= 30.0f; d += 1.0f) if (m->patch.socketAt (at (d)) < 0) return at (d);
        return at (22.0f); };
    // Empty space in the field: left of every socket (no cable reaches there), halfway between the rows, at any window size
    auto spaceIn = [&] { return inMain ({ 1.0f, 0.5f * (m->patch.socket (PatchBay::kRow[kFirstInput - 1]).y + m->patch.socket (PatchBay::kRow[kFirstInput]).y) }); };      // the height's half with one line each (A72)
    // What a press at `p` (the field's coordinates) lands on, by the field's own hit test, for the notes
    auto landed = [&] (juce::Point<float> p) { const auto h = m->patch.hit (p); return h.socket >= 0 ? juce::String ("socket ") + ports[h.socket].id : h.cable < 0 ? juce::String ("nothing")
                                                 : (h.end >= 0 ? "plug at " + juce::String (ports[h.end].id) + " of " : juce::String ("the cable ")) + ports[m->patch.graph[h.cable].from].id + ">" + ports[m->patch.graph[h.cable].to].id; };
    std::printf ("4b. cables from either end, in the window (docs/p2/ROUTING.md, sections 16.12 to 16.14, PG-11; A61)\n");
    {
        reset();
        auto& g = m->patch.graph;
        auto fanOut = [&] (int o) { int k = 0; for (int c = 0; c < g.size(); ++c) k += g[c].from == o; return k; };
        auto at = [&] (int port) { return inMain (m->patch.socket (port)); };
        auto plugAt = [&] (int from, int to, int end) { return inMain (plugPoint (from, to, end)); };
        int in = -1, in2 = -1, out = -1, out2 = -1;      // two free audio inputs, and two free outputs each takes
        for (int i = kFirstInput; i < kNumPorts && in2 < 0; ++i)
        {
            if (ports[i].type != PortType::Audio || g.cableInto (i) >= 0) continue;
            if (in >= 0) { if (g.check (out, i) == ConnectError::None) in2 = i; continue; }
            out = out2 = -1;
            for (int o = 0; o < kFirstInput && out2 < 0; ++o) if (fanOut (o) == 0 && g.check (o, i) == ConnectError::None) (out < 0 ? out : out2) = o;
            if (out2 >= 0) in = i;
        }
        if (in2 < 0) check (false, "INCONCLUSIVE: WILDBAND's patch has no two free audio inputs with two free outputs");
        else
        {
            const Graph before = g;
            const auto space = spaceIn();
            note (juce::String ("the sockets: ") + ports[out].id + ", " + ports[out2].id + ", " + ports[in].id + " and " + ports[in2].id);
            mouse.stroke (at (in), at (out)); pump (30);
            check (g.contains (out, in) && g.size() == before.size() + 1 && m->patch.selected == in && m->patch.selectedFrom == out, "a drag from a free input's socket to a free output makes the cable, and selects it");
            const Graph one = g;
            mouse.stroke (at (out), at (out2)); pump (30);
            const bool refusedNew = g == one;      // an occupied output's socket starts a new cable, and an output refuses it
            mouse.stroke (at (out), at (in2)); pump (30);
            check (refusedNew && g.contains (out, in) && g.contains (out, in2) && g.size() == before.size() + 2,
                   "a drag from the occupied output's socket is a new cable: onto another output, refused and nothing moves; onto a free input, a second cable from that output, the first kept");
            note ("the plug of the cable just made, at its output, is the " + landed (plugPoint (out, in2, out)));
            mouse.stroke (plugAt (out, in2, out), at (out2)); pump (30);
            check (g.contains (out2, in2) && ! g.contains (out, in2) && g.contains (out, in) && g.size() == before.size() + 2 && m->patch.selectedFrom == out2 && m->patch.selected == in2,
                   "a drag from that cable's plug at the output (selected, and on top of the two there), with no click, moves its output end to another output; the first cable is left alone");
            const Graph moved = g;
            mouse.stroke (plugAt (out2, in2, in2), at (out)); pump (30);
            check (g == moved, "its plug at the input, dropped on an output: refused, and the cable stays where it was");
            mouse.down (plugAt (out2, in2, in2));
            for (int i = 1; i <= 8; ++i) mouse.drag (plugAt (out2, in2, in2) + (space - plugAt (out2, in2, in2)) * ((float) i / 8.0f));
            const bool carried = m->patch.gestures.carrying() && g == moved;
            native::escape (w.getPeer()->getNativeHandle()); pump (15);
            mouse.up (space); pump (30);
            check (carried && g == moved, "Escape while the cable is carried by its plug at the input: the patch is not changed during the drag, and the release in empty space removes nothing (the key as AppKit delivers it, A63)");
            mouse.strokeWith (juce::ModifierKeys::shiftModifier, plugAt (out2, in2, in2), at (out)); pump (30);
            check (g.contains (out, in2) && g.contains (out2, in2) && g.cablesInto (in2) == 2 && g.size() == moved.size() + 1,
                   "Shift-drag from that plug: a new cable into the same input from another output (summed), the first kept");
            mouse.stroke (plugAt (out2, in2, out2), space); pump (30);
            mouse.stroke (plugAt (out, in2, in2), space); pump (30);
            mouse.stroke (plugAt (out, in, out), space); pump (30);
            check (g == before && m->patch.selected < 0, "each dragged by a plug into empty space is pulled out, and only it: the patch is WILDBAND's again, cable for cable");
        }
    }
    std::printf ("4c. every cable of WILDBAND from each end, nothing selected, at three window sizes (A61: the owner's report after p2-routing-5)\n");
    for (auto size : { juce::Point<int> (kMinWidth, kMinHeight), juce::Point<int> (kDefaultWidth, kDefaultHeight), juce::Point<int> (1600, kMaxHeight) })      // the smallest, the first and the largest the window takes (A69: 1272)
    {
        w.setContentComponentSize (size.x, size.y); pump (100);
        auto& pb = m->patch;
        const auto space = spaceIn();
        reset();
        const Graph wild = pb.graph;
        note (juce::String (size.x) + " x " + juce::String (size.y) + ": patch bay " + juce::String (pb.getWidth()) + " x " + juce::String (pb.getHeight()) + ", " + juce::String (wild.size()) + " cables");
        for (const bool atInput : { true, false })
        {
            int shortest = 99, total = 0; juce::String which;
            for (int c = 0; c < wild.size(); ++c)
            {
                const auto path = PatchBay::cable (pb.socket (wild[c].from), pb.socket (wild[c].to));
                const int end = atInput ? wild[c].to : wild[c].from;
                int n = 0;
                for (float d = 15.0f; d <= 32.0f; d += 1.0f) { const auto h = pb.hit (path.getPointAlongPath (atInput ? path.getLength() - d : d)); n += h.cable == c && h.end == end; }
                total += n;
                if (n < shortest) { shortest = n; which = juce::String (ports[wild[c].from].id) + ">" + ports[wild[c].to].id; }
            }
            note (juce::String ("of the 18 px of each plug drawn at ") + (atInput ? "inputs" : "outputs") + ", a press finds that plug on " + juce::String (total / wild.size()) + " px on average; the fewest, " + juce::String (shortest) + " px (" + which + ")");
        }
        const char* names[4] = { "the input's socket", "the plug at its input", "the output's socket", "the plug at its output" };
        for (int k = 0; k < 4; ++k)
        {
            int good = 0;
            juce::String bad;
            for (int c = 0; c < wild.size(); ++c)
            {
                const auto cab = wild[c];
                const int port = k < 2 ? cab.to : cab.from;
                const auto press = k == 0 ? pb.socket (cab.to) : k == 1 ? plugPoint (cab.from, cab.to, cab.to) : k == 2 ? pb.socket (cab.from) : plugPoint (cab.from, cab.to, cab.from);
                int shared = 0;
                for (int d = 0; d < wild.size(); ++d) shared += wild[d].from == port || wild[d].to == port;
                reset();
                const auto on = landed (press);
                mouse.stroke (inMain (press), space); pump (20);
                int gone = -1, missing = 0;
                for (int d = 0; d < wild.size(); ++d) if (! pb.graph.contains (wild[d].from, wild[d].to)) { gone = d; ++missing; }
                const bool ok = k == 2 ? pb.graph == wild                                                                     // an output's socket: a new cable, dropped in space
                                       : missing == 1 && pb.graph.size() == wild.size() - 1 && (wild[gone].from == port || wild[gone].to == port) && (shared > 1 || gone == c);
                good += ok;
                if (! ok && bad.length() < 600) bad << " " << ports[cab.from].id << ">" << ports[cab.to].id << " [on " << on << "]" << (missing == 0 ? " (nothing)" : missing == 1 ? juce::String (" (pulled ") + ports[wild[gone].from].id + ">" + ports[wild[gone].to].id + ")" : " (other)");
            }
            check (good == wild.size(), juce::String ("   ") + names[k] + " dragged into empty space: " + (k == 2 ? "a new cable, nothing changes" : "pulls out one cable there, the one pressed when it is alone there")
                                        + " (" + juce::String (good) + " of " + juce::String (wild.size()) + ")" + bad);
        }
        int fan = -1;      // an output with several cables: which one its plug carries
        for (int o = 0; o < kFirstInput && fan < 0; ++o) { int k = 0; for (int d = 0; d < wild.size(); ++d) k += wild[d].from == o; if (k > 1) fan = o; }
        if (fan >= 0)
        {
            int first = -1, top = -1;
            for (int d = 0; d < wild.size(); ++d) if (wild[d].from == fan) { if (first < 0) first = d; top = d; }
            reset();
            mouse.stroke (inMain (plugPoint (wild[top].from, wild[top].to, fan)), space); pump (20);
            const bool topGone = ! pb.graph.contains (wild[top].from, wild[top].to) && pb.graph.size() == wild.size() - 1;
            reset();
            pb.select (wild[first].from, wild[first].to); pump (20);      // as a click on that cable selects it
            mouse.stroke (inMain (plugPoint (wild[top].from, wild[top].to, fan)), space); pump (20);
            const bool selectedGone = ! pb.graph.contains (wild[first].from, wild[first].to) && pb.graph.size() == wild.size() - 1;
            check (topGone && selectedGone, juce::String ("   ") + ports[fan].id + "'s plugs, where they overlap: nothing selected, the drag carries the cable on top (to " + ports[wild[top].to].id + "); with another of them selected (to "
                                           + ports[wild[first].to].id + "), that one");
        }
    }
    w.setContentComponentSize (kDefaultWidth, kDefaultHeight); pump (100);
    reset();
    std::printf ("4d. Shift, Escape and DEPTH by AppKit events through the window, from NEW (A63: the owner's audition of p2-routing-6)\n");
    {
        void* view = w.getPeer()->getNativeHandle();
        auto& pb = m->patch;
        auto& g = pb.graph;
        auto at = [&] (int port) { return inMain (pb.socket (port)); };
        auto plugAt = [&] (int from, int to, int end) { return inMain (plugPoint (from, to, end)); };
        auto send = [&] (native::Mouse what, juce::Point<float> p, bool shift) { const auto q = w.getPeer()->getComponent().getLocalPoint (m, p); native::mouse (view, what, q.x, q.y, shift); pump (15); };
        // A drag as the hand makes it: the press (step 0), 12 moves, the release (step 13). Shift is down over steps [shiftFrom, shiftTo),
        // pressed and let go as a keyboard does (a flags-changed event); Escape, if asked, after the 9th move.
        bool focusAway = false;      // another control takes the keyboard during the drag
        auto stroke = [&] (juce::Point<float> a, juce::Point<float> b, int shiftFrom = -1, int shiftTo = 99, bool escape = false)
        {
            bool held = false;
            auto shiftAt = [&] (int i) { const bool want = shiftFrom >= 0 && i >= shiftFrom && i < shiftTo; if (want != held) { native::shift (view, want); held = want; pump (15); } return want; };
            send (native::move, a, false);
            send (native::down, a, shiftAt (0));
            for (int i = 1; i <= 12; ++i)
            {
                send (native::drag, a + (b - a) * ((float) i / 12.0f), shiftAt (i));
                if (focusAway && i == 5) m->modes[0].grabKeyboardFocus();
                if (escape && i == 9) { native::escape (view, held); pump (15); }
            }
            send (native::up, b, shiftAt (13));
            if (held) { native::shift (view, false); pump (15); }
            pump (520);
        };
        auto fresh = [&] { m->load (Factory::New); pb.select (-1, -1); pump (30); };
        fresh();
        stroke (at (kLocalAudioOut), at (kMixerIn2));
        const bool reached = g.contains (kLocalAudioOut, kMixerIn2), keys = native::keyTarget (view);
        note (juce::String ("control: a drag by AppKit events ") + (reached ? "makes LOCAL > MIXER IN 2 (G1)" : "makes nothing") + "; the window " + (keys ? "is" : "is NOT") + " where keys go");
        if (! reached) check (false, "INCONCLUSIVE: AppKit's mouse events do not reach the field");
        else
        {
            stroke (at (kResAudioOut), at (kMixerIn2));
            check (g.contains (kResAudioOut, kMixerIn2) && ! g.contains (kLocalAudioOut, kMixerIn2), "G3: from RESONATOR OUT's socket onto MIXER IN 2, no Shift: the resonator replaces LOCAL there");
            const Graph g3 = g;
            stroke (at (kLocalAudioOut), at (kMixerIn2), 0);
            check (g.contains (kResAudioOut, kMixerIn2) && g.contains (kLocalAudioOut, kMixerIn2) && g.size() == g3.size() + 1,
                   "G3: Shift held before the press, from LOCAL OUT's socket onto MIXER IN 2: LOCAL is added beside the resonator, both kept");
            stroke (at (kLoopAudioOut), at (kMixerIn2), 6);
            check (g.cablesInto (kMixerIn2) == 3 && g.contains (kLoopAudioOut, kMixerIn2) && g.contains (kLocalAudioOut, kMixerIn2), "Shift pressed during the drag (after 6 of 12 steps), from LOOP OUT: a third summed, the two kept");
            stroke (at (kMixerIn2), at (kKoruptMixedOut), 0);
            check (g.cablesInto (kMixerIn2) == 4 && g.contains (kKoruptMixedOut, kMixerIn2), "Shift from MIXER IN 2's own socket up to KORUPT MIXED: a fourth summed, the three kept");
            const Graph four = g;
            stroke (at (kRadioAudioOut), at (kMixerIn2), 0);
            check (g == four, "a fifth with Shift: refused (an audio input sums four), the four kept");
            stroke (at (kLocalAudioOut), at (kResExciteIn), 0);
            check (g == four, "Shift from an audio output onto STRIKE (a control input): refused, nothing changed");
            stroke (at (kLocalAudioOut), at (kMixerIn3));
            check (g.contains (kLocalAudioOut, kMixerIn3) && g.size() == four.size() + 1, "afterwards, no Shift: an ordinary cable from LOCAL OUT to MIXER IN 3 (fan-out), Shift's state not left behind");
            const Graph in3 = g;
            stroke (at (kResAudioOut), at (kMixerIn3), 0, 12);
            check (g.cablesInto (kMixerIn3) == 2 && g.contains (kLocalAudioOut, kMixerIn3) && g.contains (kResAudioOut, kMixerIn3) && g.size() == in3.size() + 1,
                   "Shift held from before the press and let go just before the button, from RESONATOR OUT onto MIXER IN 3: summed beside LOCAL, as with Shift held");
            const Graph two = g;
            stroke (at (kMixerIn3), at (kLoopAudioOut), 3);
            check (g.cablesInto (kMixerIn3) == 3 && g.contains (kLoopAudioOut, kMixerIn3) && g.contains (kLocalAudioOut, kMixerIn3) && g.contains (kResAudioOut, kMixerIn3) && g.size() == two.size() + 1,
                   "from MIXER IN 3's own socket (taken), Shift pressed after 3 moves (its cable already picked up), up to LOOP OUT: a third source summed, the two kept");
            const Graph e1 = g;
            stroke (at (kLocalAudioOut), at (kMixerIn4), 0, 99, true);
            check (g == e1, "Escape with Shift held, during a Shift-drag from LOCAL OUT's socket, released on MIXER IN 4: no cable made");
            const Graph e0 = g;
            mouse.click (m->modes[0].getBounds().toFloat().getCentre());
            const auto* before = juce::Component::getCurrentlyFocusedComponent();
            stroke (plugAt (kLocalAudioOut, kResAudioIn, kResAudioIn), spaceIn(), -1, 99, true);
            const auto* during = juce::Component::getCurrentlyFocusedComponent();
            check (g == e0, juce::String ("Escape while LOCAL > RESONATOR IN is carried by its plug into empty space, focus on ") + what ((juce::Component*) before, *m)
                            + " before the press: the release removes nothing (focus after the press: " + what ((juce::Component*) during, *m) + ")");
            stroke (at (kLocalAudioOut), at (kMixerIn4), -1, 99, true);
            check (g == e0, "Escape during a new cable from LOCAL OUT's socket, released on MIXER IN 4: no cable made");
            check (! pb.gestures.carrying() && ! pb.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)), "Escape with no gesture: not taken by the field (left to the window or the host)");
            struct Escapes final : juce::KeyListener { int n = 0; bool keyPressed (const juce::KeyPress& k, juce::Component*) override { n += k.getKeyCode() == juce::KeyPress::escapeKey; return false; } } escapes;
            m->modes[0].addKeyListener (&escapes);
            focusAway = true;
            stroke (at (kLocalAudioOut), at (kMixerIn4), -1, 99, true);
            focusAway = false;
            check (g == e0 && escapes.n == 0, "Escape during the same drag with the keyboard taken by a button after the press: the drag is cancelled, no cable made, and the button never sees the key ("
                                             + juce::String (escapes.n) + " Escape reached it)");
            m->modes[0].grabKeyboardFocus();
            pump (30);
            native::escape (view); pump (30);
            check (escapes.n == 1, "Escape with no gesture, the keyboard on that button: the key reaches the button, the field takes nothing (" + juce::String (escapes.n) + ")");
            m->modes[0].removeKeyListener (&escapes);

            fresh();
            stroke (at (kRadioActivityOut), at (kResExciteIn));
            check (g.contains (kRadioActivityOut, kResExciteIn) && pb.selected == kResExciteIn && m->depth.isShowing() && m->depthRoute.isShowing(),
                   "G7: a drag from RADIO HITS's socket to STRIKE makes the cable, selected, and its DEPTH strip is shown at once (\"" + m->depthRoute.getText() + "\", "
                   + (m->depth.isShowing() ? "showing" : "not showing") + ")");
            const auto layout = m->look.getSliderLayout (m->depth);
            const float y = (layout.sliderBounds.toFloat() + m->depth.getPosition().toFloat()).getCentreY();
            auto xFor = [&] (double v) { return (float) m->depth.getX() + (float) m->depth.getPositionOfValue (v); };
            auto near = [&] (int to, float v) { return std::abs (g.depthInto (to) - v) < 0.03f; };
            stroke ({ xFor (100), y }, { xFor (-50), y });
            check (near (kResExciteIn, -0.5f), "its DEPTH dragged by the mouse to -50 % (" + juce::String (juce::roundToInt (g.depthInto (kResExciteIn) * 100)) + " %)");
            stroke (at (kRadioLevelOut), at (kResShapeIn));
            stroke ({ xFor (100), y }, { xFor (30), y });
            check (pb.selected == kResShapeIn && near (kResShapeIn, 0.3f) && near (kResExciteIn, -0.5f), "a second control cable, RADIO LEVEL > SHAPE, set to +30 %: each keeps its own");
            mouse.click (inMain (cablePoint (kResExciteIn)));
            check (pb.selected == kResExciteIn && m->depth.isShowing() && juce::roundToInt (m->depth.getValue()) == -50, "a click on HITS > STRIKE selects it again: the strip shows -50 %");
            stroke (plugAt (kRadioActivityOut, kResExciteIn, kRadioActivityOut), at (kRadioLevelOut));
            check (g.contains (kRadioLevelOut, kResExciteIn) && ! g.contains (kRadioActivityOut, kResExciteIn) && near (kResExciteIn, -0.5f) && near (kResShapeIn, 0.3f)
                   && pb.selected == kResExciteIn && m->depth.isShowing() && juce::roundToInt (m->depth.getValue()) == -50,
                   "G7: its plug at RADIO HITS dragged onto RADIO LEVEL: the cable comes from LEVEL with its -50 %, selected, the strip showing it");
            const Graph moved = g;
            stroke (plugAt (kRadioLevelOut, kResExciteIn, kRadioLevelOut), at (kRadioActivityOut), -1, 99, true);
            check (g == moved && near (kResExciteIn, -0.5f), "the same plug carried back to HITS, Escape before the release: still from LEVEL, at -50 %");
            check (std::abs (playedOf (m->instrument.cables.read()).graph.depthInto (kResExciteIn) + 0.5f) < 0.03f, "the patch handed to the engine has the -50 %");
        }
        reset();
    }
    {   // A66 (D2): an input may take several control cables; DEPTH acts on the one selected and shows its own value
        std::printf ("4e. two control cables into SHAPE (D2, A66)\n");
        reset();
        auto& g = m->patch.graph;
        const int in = kResShapeIn, first = g.cableInto (in), second = first == kRadioLevelOut ? kRoomLevelOut : kRadioLevelOut;
        const bool two = first >= 0 && g.connect (second, in) == ConnectError::None;
        m->patch.onChange(); pump (30);
        m->patch.select (second, in); pump (30);
        m->depth.setValue (-50.0, juce::sendNotificationSync); pump (30);
        const float d2 = g.depthOf (second, in), d1 = g.depthOf (first, in);
        const float handed = playedOf (m->instrument.cables.read()).graph.depthOf (second, in);
        check (two && std::abs (d2 + 0.5f) < 1.0e-6f && std::abs (d1 - 1.0f) < 1.0e-6f && std::abs (handed + 0.5f) < 1.0e-6f,
               "the second cable selected, DEPTH to -50: it is at " + juce::String (juce::roundToInt (d2 * 100)) + " %, the first kept at " + juce::String (juce::roundToInt (d1 * 100)) + " %, and the engine is handed the -50 %");
        m->patch.select (first, in); pump (30);
        const int shownFirst = juce::roundToInt (m->depth.getValue());
        m->patch.select (second, in); pump (30);
        const int shownSecond = juce::roundToInt (m->depth.getValue());
        check (two && shownFirst == 100 && shownSecond == -50, "each selected in turn, the strip shows its own value (" + juce::String (shownFirst) + " %, then " + juce::String (shownSecond) + " %)");
        reset();
    }
    {   // A72's wrapped field (the owner's review of A72, A73): the accepted patching contract between its lines, at their ends
        // and between them, by AppKit events, at the smallest window and the default. A socket's reach is the field's own hit
        // test's, found by stepping out from the socket; at least A69's smallest accepted, 12.02 px
        std::printf ("4f. the wrapped field (A72): between its lines, at their ends and between them, by AppKit events (A73)\n");
        void* view = w.getPeer()->getNativeHandle();
        auto& pb = m->patch;
        auto& g = pb.graph;
        auto send = [&] (native::Mouse what, juce::Point<float> p, bool shift) { const auto q = w.getPeer()->getComponent().getLocalPoint (m, p); native::mouse (view, what, q.x, q.y, shift); pump (15); };
        auto stroke = [&] (juce::Point<float> a, juce::Point<float> b, bool shift = false, bool escape = false)      // the field's coordinates
        {
            a = inMain (a); b = inMain (b);
            if (shift) { native::shift (view, true); pump (15); }
            send (native::move, a, false);
            send (native::down, a, shift);
            for (int i = 1; i <= 12; ++i) { send (native::drag, a + (b - a) * ((float) i / 12.0f), shift); if (escape && i == 9) { native::escape (view, shift); pump (15); } }
            send (native::up, b, shift);
            if (shift) { native::shift (view, false); pump (15); }
            pump (520);
        };
        auto clickMain = [&] (juce::Point<float> a) { send (native::move, a, false); send (native::down, a, false); send (native::up, a, false); pump (520); };
        const int per = PatchBay::perLineOf (false), lines = PatchBay::linesOf (false);
        auto inputAt = [&] (int index) { return PatchBay::kRow[kFirstInput + index]; };
        auto lineOf = [&] (int in) { return (PatchBay::placeOf (in) - kFirstInput) / per; };
        auto played = [&] { return playedOf (m->instrument.cables.read()).graph; };
        auto reachOf = [&] (int port, juce::Point<float> d) { float r = 0; while (r < 40.0f && pb.socketAt (pb.socket (port) + d * (r + 0.05f)) == port) r += 0.05f; return r; };
        auto empty = [&] { pb.graph = Graph(); pb.onChange(); pb.select (-1, -1); pump (30); };
        auto outputFor = [&] (int in) { const Graph e; for (int i = 0; i < kFirstInput; ++i) if (e.check (PatchBay::kRow[i], in) == ConnectError::None) return PatchBay::kRow[i]; return -1; };
        auto id = [] (int port) { return juce::String (ports[port].id); };
        const juce::Point<float> up (0, -1), down (0, 1), left (-1, 0), right (1, 0);
        if (lines < 2) check (false, "INCONCLUSIVE: the inputs are on one line; nothing wraps");
        for (auto size : { juce::Point<int> (kMinWidth, kMinHeight), juce::Point<int> (kDefaultWidth, kDefaultHeight) })
        {
            if (lines < 2) break;
            w.setContentComponentSize (size.x, size.y); pump (200);
            const juce::String sz = "   " + juce::String (m->getWidth()) + " x " + juce::String (m->getHeight()) + ": ";
            const float band = 0.5f * (pb.socket (inputAt (0)).y + pb.socket (inputAt (per)).y);      // between the input lines
            note (sz + "field " + juce::String (pb.getWidth()) + " x " + juce::String (pb.getHeight()) + "; inputs on " + juce::String (lines) + " lines of " + juce::String (per) + ", at y "
                  + juce::String (pb.socket (inputAt (0)).y, 0) + " and " + juce::String (pb.socket (inputAt (per)).y, 0) + "; outputs at y " + juce::String (pb.socket (PatchBay::kRow[0]).y, 0));
            // (a) the first and the last input of each line: pressed and released inside the reach, toward their neighbours,
            // the other line and the field's edges; and, the control, pressed just outside it, into the band between the lines
            std::vector<int> ends;
            for (int l = 0; l < lines; ++l) { ends.push_back (inputAt (l * per)); ends.push_back (inputAt (std::min ((l + 1) * per, kNumInputs) - 1)); }
            float least = 99.0f;
            int pressed = 0, released = 0, outside = 0;
            juce::String bad;
            for (const int in : ends)
            {
                const int o = outputFor (in);
                float r = 99.0f;
                for (auto d : { up, down, left, right }) r = std::min (r, reachOf (in, d));
                least = std::min (least, r);
                for (auto d : { up, down, left, right })
                {
                    empty();
                    stroke (pb.socket (in) + d * (r - 1.0f), pb.socket (o));
                    const bool ok = g.size() == 1 && g.contains (o, in);
                    pressed += ok;
                    if (! ok) bad << " pressed by " << id (in) << ": " << juce::String (savePatch (g, true));
                }
                const auto toward = lineOf (in) == 0 ? down : up;      // into the band between the input lines
                empty();
                stroke (pb.socket (o), pb.socket (in) + toward * (r - 1.0f));
                const bool ok = g.size() == 1 && g.contains (o, in);
                released += ok;
                if (! ok) bad << " released by " << id (in) << ": " << juce::String (savePatch (g, true));
                empty();
                const auto off = pb.socket (in) + toward * (r + 1.5f);
                stroke (off, pb.socket (o));
                outside += pb.socketAt (off) < 0 && g.size() == 0;
            }
            const int k = (int) ends.size();
            check (least >= 12.02f, sz + "a socket's reach at the lines' ends, by the field's hit test: " + juce::String (least, 2) + " px at least (A69's smallest accepted, 12.02)");
            check (pressed == 4 * k && released == k, sz + "the first and the last input of each line, pressed 1 px inside the reach toward each side and dragged to an output: that cable ("
                                                      + juce::String (pressed) + " of " + juce::String (4 * k) + "); a cable released 1 px inside the reach, toward the other line ("
                                                      + juce::String (released) + " of " + juce::String (k) + ")" + bad);
            check (outside == k, sz + "control: pressed 1.5 px outside the reach, into the band between the lines, and dragged to the same output: no cable (" + juce::String (outside) + " of " + juce::String (k) + ")");
            // (b) the contract between the lines: two control inputs one above the other (U on line 1, L on line 2), and others
            int U = -1, L = -1, U2 = -1, L2 = -1, audio2 = -1;
            for (int i = 0; i + per < kNumInputs && U < 0; ++i)
                if (ports[inputAt (i)].type == PortType::CV && ports[inputAt (i + per)].type == PortType::CV) { U = inputAt (i); L = inputAt (i + per); }
            for (int i = 0; i < kNumInputs; ++i)
            {
                const int in = inputAt (i);
                if (ports[in].type == PortType::CV && lineOf (in) == 0 && in != U && U2 < 0) U2 = in;
                if (ports[in].type == PortType::CV && lineOf (in) == 1 && in != L && L2 < 0) L2 = in;
                if (ports[in].type == PortType::Audio && lineOf (in) == 1 && audio2 < 0) audio2 = in;
            }
            if (U < 0 || U2 < 0 || L2 < 0 || audio2 < 0) { check (false, sz + "INCONCLUSIVE: no two control inputs one above the other"); continue; }
            const int cv = kDriftAOut, cv2 = kDriftBOut, cv3 = kDriftCOut;
            note (sz + "U " + id (U) + " and L " + id (L) + " one above the other; U2 " + id (U2) + ", L2 " + id (L2) + ", an audio input on line 2 " + id (audio2));
            m->load (Factory::New); pb.select (-1, -1); pump (30);
            const Graph base = g;
            stroke (pb.socket (cv), pb.socket (U));
            stroke (pb.socket (L), pb.socket (cv));
            const bool fan = g.contains (cv, U) && g.contains (cv, L) && g.size() == base.size() + 2;
            check (fan, sz + "from DRIFT A's socket onto U (line 1), and from L's socket (line 2) onto DRIFT A: both made, one output fanned out to both lines");
            clickMain (inMain (pb.socket (L)));
            const bool selected = pb.selected == L && pb.selectedFrom == cv && m->depth.isShowing();
            // a hand's click at each end lands 1 px inside the track (the first run clicked the end's own pixel: at the smallest window
            // the right end's is the value box's, A73; noted below, not part of the wrap)
            auto stripAt = [&] (double v, float inside) { return juce::Point<float> ((float) m->depth.getX() + (float) m->depth.getPositionOfValue (v) + inside, (float) m->depth.getBounds().getCentreY()); };
            note (sz + "the DEPTH track's own end pixels: the left one is on the " + what (m->getComponentAt (stripAt (-100.0, 0.0f).toInt()), *m) + ", the right one on the "
                  + what (m->getComponentAt (stripAt (100.0, 0.0f).toInt()), *m));
            auto strip = [&] (double v, float inside) { clickMain (stripAt (v, inside)); return g.depthOf (cv, L); };
            const float zero = strip (0.0, 0.0f), minus = strip (-100.0, 1.0f), plus = strip (100.0, -1.0f);
            const bool handed = std::abs (played().depthOf (cv, L) - g.depthOf (cv, L)) < 1.0e-6f;
            check (fan && selected && std::abs (zero) <= 0.02f && std::abs (minus + 1.0f) <= 0.02f && std::abs (plus - 1.0f) <= 0.02f && handed && std::abs (g.depthOf (cv, U) - 1.0f) < 1.0e-6f,
                   sz + "L's cable selected by its socket; its DEPTH clicked at the middle, the left end and the right end: " + juce::String (juce::roundToInt (zero * 100)) + ", "
                   + juce::String (juce::roundToInt (minus * 100)) + ", " + juce::String (juce::roundToInt (plus * 100)) + " %; the engine handed the last; U's cable kept at 100 %");
            {   // the badge of a line-2 cable is drawn on its path at 0.55, which may lie across line 1's sockets: by the field's
                // hit test, over every control output into every line-2 control input, and then by a press on one
                int pairs = 0, lost = 0, centres = 0, firstFrom = -1, firstTo = -1, moved = 0, movedFrom = -1, movedTo = -1;
                PatchBay probe;
                probe.setSize (pb.getWidth(), pb.getHeight());
                for (int o = 0; o < kFirstInput; ++o)
                    for (int k2 = per; k2 < kNumInputs; ++k2)
                    {
                        const int in = inputAt (k2);
                        if (ports[o].type != PortType::CV || ports[in].type != PortType::CV) continue;
                        probe.graph = Graph();
                        if (probe.graph.connect (o, in, 0.5f) != ConnectError::None) continue;
                        ++pairs;
                        const auto b = probe.badge (o, in);
                        bool all = true;
                        for (auto q : { b.getCentre(), b.reduced (3.0f).getTopLeft(), b.reduced (3.0f).getTopRight(), b.reduced (3.0f).getBottomLeft(), b.reduced (3.0f).getBottomRight() })
                            all = all && probe.hit (q).socket < 0 && probe.badgeAt (q) == 0;      // the press finds the badge, not a socket
                        const bool centre = probe.hit (b.getCentre()).socket >= 0;
                        centres += centre;
                        if (! all) ++lost;
                        if ((centre && (firstFrom < 0 || probe.hit (probe.badge (firstFrom, firstTo).getCentre()).socket < 0)) || (! all && firstFrom < 0)) { firstFrom = o; firstTo = in; }
                        const auto path = PatchBay::cable (probe.socket (o), probe.socket (in));      // A73: a badge moved off 0.55, clear of the sockets
                        if (b.getCentre().getDistanceFrom (path.getPointAlongPath (path.getLength() * 0.55f)) > 1.0f && moved++ == 0) { movedFrom = o; movedTo = in; }
                    }
                if (firstFrom < 0 && movedFrom >= 0) { firstFrom = movedFrom; firstTo = movedTo; }      // none lost: press a moved one
                {   // A73: A72's placement (0.55 of the cable) and this one, for each input line, by two measures: a point of the box
                    // (its centre and four points 3 px inside its corners) on a socket, which takes the press (A61); the box meeting
                    // a socket's reach, which hides part of its ring. Notes, not checks: the check is the one below
                    const float r = probe.socketReach();
                    const auto onSocket = [&] (juce::Rectangle<float> b, bool now)
                    {
                        const auto c = b.reduced (3.0f);
                        for (auto q : { b.getCentre(), c.getTopLeft(), c.getTopRight(), c.getBottomLeft(), c.getBottomRight() })
                            if (probe.socketAt (q) >= 0 || (now && probe.badgeAt (q) != 0)) return true;
                        return false;
                    };
                    const auto meets = [&] (juce::Rectangle<float> b)
                    {
                        for (int i = 0; i < kNumPorts; ++i) { const auto s2 = probe.socket (i); if (s2.getDistanceFrom (b.getConstrainedPoint (s2)) < r) return true; }
                        return false;
                    };
                    for (int row = 0; row < 2; ++row)
                    {
                        int n = 0, pointThen = 0, meetThen = 0, pointNow = 0, meetNow = 0, movedNow = 0;
                        for (int o = 0; o < kFirstInput; ++o)
                            for (int k = row == 0 ? 0 : per; k < (row == 0 ? per : kNumInputs); ++k)
                            {
                                const int in = inputAt (k);
                                if (ports[o].type != PortType::CV || ports[in].type != PortType::CV) continue;
                                probe.graph = Graph();
                                if (probe.graph.connect (o, in, 0.5f) != ConnectError::None) continue;
                                ++n;
                                const auto path = PatchBay::cable (probe.socket (o), probe.socket (in));
                                const auto then = juce::Rectangle<float> (46.0f, 16.0f).withCentre (path.getPointAlongPath (path.getLength() * 0.55f));
                                const auto now = probe.badge (o, in);
                                movedNow += now.getCentre().getDistanceFrom (then.getCentre()) > 1.0f;
                                pointThen += onSocket (then, false); pointNow += onSocket (now, true);
                                meetThen += meets (then); meetNow += meets (now);
                            }
                        note (sz + "line-" + juce::String (row + 1) + " control cables, " + juce::String (n) + " pairs. A72's badge (0.55): " + juce::String (pointThen)
                              + " with a point on a socket, " + juce::String (meetThen) + " meeting a socket's reach. Now: " + juce::String (pointNow) + " and "
                              + juce::String (meetNow) + "; " + juce::String (movedNow) + " moved");
                    }
                }
                juce::String pressedOne = "none to press";
                bool kept = true;
                if (firstFrom >= 0)
                {
                    // A73: its cable at 50 % (so its badge stays drawn) and another cable selected; a press on the badge must
                    // select the badge's cable (A61: "a badge belongs to its own cable"). The first run pressed the badge of
                    // the cable already selected, which a press on the socket beneath also leaves selected: it showed nothing
                    empty();
                    g.connect (firstFrom, firstTo, 0.5f); pb.onChange(); pump (5);      // its badge exists once its cable does
                    const int under = pb.hit (pb.badge (firstFrom, firstTo).getCentre()).socket;
                    const int other = U2 != under && U2 != firstTo ? U2 : U;
                    g.connect (cv, other); pb.onChange(); pb.select (cv, other); pump (30);
                    const Graph had = g;
                    snap (size.x == kMinWidth ? "4f-badge-smallest.png" : "4f-badge-default.png");
                    clickMain (inMain (pb.badge (firstFrom, firstTo).getCentre()));
                    kept = pb.selected == firstTo && pb.selectedFrom == firstFrom && g == had;
                    pressedOne = id (firstFrom) + ">" + id (firstTo) + "'s badge (drawn over " + (under >= 0 ? id (under) : juce::String ("no socket"))
                                 + "), pressed at its centre while the cable into " + id (other) + " is selected: "
                                 + (kept ? "its cable selected" : (pb.selected < 0 ? juce::String ("nothing selected") : "the cable into " + id (pb.selected) + " selected") + (g == had ? "" : ", the patch changed"));
                }
                check (lost == 0 && kept, sz + "every badge of a line-2 control cable is pressable where it is drawn (a press there selects its cable, A61): "
                                          + juce::String (pairs - lost) + " of " + juce::String (pairs) + " output and input pairs whole (its centre and four points 3 px inside its corners find it, not a socket); "
                                          + juce::String (centres) + " with the centre on a line-1 socket; " + juce::String (moved) + " moved off 0.55 of the cable; " + pressedOne);
                m->load (Factory::New); pb.select (-1, -1); pump (30);
                stroke (pb.socket (cv), pb.socket (U));
                stroke (pb.socket (L), pb.socket (cv));
            }
            // where both plugs are, at DRIFT A: with U's cable selected, the drag carries U's
            const auto both = plugPoint (cv, L, cv);
            pb.select (cv, U); pump (30);
            const auto hu = pb.hit (both);
            pb.select (cv, L); pump (30);
            const auto hl = pb.hit (both);
            const bool overlap = hu.cable >= 0 && hl.cable >= 0 && g[hu.cable].to == U && g[hl.cable].to == L;
            pb.select (cv, U); pump (30);
            stroke (both, pb.socket (cv2));
            check (overlap && g.contains (cv2, U) && g.contains (cv, L) && ! g.contains (cv, U),
                   sz + "where the plugs of DRIFT A's two cables overlap (" + juce::String (overlap ? "both found there" : "NOT both there") + "), U's selected: the drag carries U's to DRIFT B, L's stays");
            stroke (plugPoint (cv, L, L), pb.socket (U2));
            check (g.contains (cv, U2) && ! g.contains (cv, L), sz + "L's cable carried by its plug at L (line 2) onto U2 (line 1): it moves there");
            stroke (plugPoint (cv, U2, cv), pb.socket (cv3));
            check (g.contains (cv3, U2) && ! g.contains (cv, U2), sz + "the same cable carried by its plug at DRIFT A onto DRIFT C: it comes from DRIFT C");
            Graph held = g;
            stroke (plugPoint (cv3, U2, U2), pb.socket (audio2));
            const bool plugRefused = g == held;
            stroke (pb.socket (kLocalAudioOut), pb.socket (L));
            check (plugRefused && g == held, sz + "refused, and nothing lost: that plug dropped on " + id (audio2) + " (audio, line 2), and LOCAL OUT dragged onto L (control, line 2)");
            stroke (pb.socket (cv), pb.socket (L2), false, true);
            check (g == held, sz + "Escape during a drag from DRIFT A onto L2 (line 2): no cable made");
            stroke (pb.socket (cv), pb.socket (L2));
            stroke (pb.socket (cv2), pb.socket (L2), true);
            check (g.cablesInto (L2) == 2 && g.contains (cv, L2) && g.contains (cv2, L2), sz + "DRIFT A onto L2, then DRIFT B onto it with Shift: two cables into one line-2 input");
            held = g;
            stroke (plugPoint (cv3, U2, U2), { 1.0f, band });
            Graph less = held;
            less.disconnect (cv3, U2);
            check (g == less, sz + "the cable into U2 carried by its plug into the band between the lines: pulled out, and only it");
            check (played() == g, sz + "after all of it, the patch the engine plays is the field's");
        }
        w.setContentComponentSize (kDefaultWidth, kDefaultHeight); pump (100);
        reset();
    }
    std::printf ("5. at other window sizes\n");
    for (auto size : { juce::Point<int> (kMinWidth, kMinHeight), juce::Point<int> (kDefaultWidth, kDefaultHeight), juce::Point<int> (1600, 1000) })
    {
        w.setContentComponentSize (size.x, size.y); pump (100); reset(); m->patch.select (to);
        const auto l2 = m->look.getSliderLayout (m->depth);
        note (juce::String (m->getWidth()) + " x " + juce::String (m->getHeight()) + ": track " + juce::String (l2.sliderBounds.getWidth()) + " px, value box " + juce::String (l2.textBoxBounds.getWidth()) + " px, route label " + juce::String (m->depthRoute.getWidth()) + " px");
        check (l2.sliderBounds.getWidth() >= 200, "   the DEPTH track is at least 200 px (one per step)");
        check (m->depthRoute.getWidth() >= juce::roundToInt (juce::GlyphArrangement::getStringWidth (m->depthRoute.getFont(), "DEPTH  RADIO LEVEL > FEEDBACK")), "   the longest route name fits its label");
        snap (size.x == kMinWidth ? "5-minimum-window.png" : size.x == kDefaultWidth ? "6-default-window.png" : "7-large-window.png");
        mouse.stroke ({ m->depth.getX() + m->depth.getPositionOfValue (100), (float) m->depth.getBounds().getCentreY() }, { m->depth.getX() + m->depth.getPositionOfValue (-100), (float) m->depth.getBounds().getCentreY() });
        check (std::abs (m->patch.graph.depthInto (to) + 1.0f) < 0.12f, "   drag end to end reaches " + juce::String (m->patch.graph.depthInto (to) * 100, 0) + " %");
    }
    std::printf ("6. the selectors (docs/p1/RINGS-R8.md), with the mouse\n");
    w.setContentComponentSize (kDefaultWidth, kDefaultHeight); pump (200);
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

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// What the plugin offers besides its parameters - DISSOLVE's place, FEEDBACK's mode, DRIFT's mode (docs/p1/RINGS-R8.md) - in this process: defaults,
// state version 3, states of versions 1 and 2, nonsense, the editor's selectors, and that each choice is what is heard (RP-12, RP-15);
// the patch and the MIDI map, and saved MIDI targets by name (docs/p1/MIDI-TARGETS.md); ROOM's and KORUPT's parameters, state and MIDI targets
// (docs/p1/ROOM.md; docs/p1/KORUPT.md, KR-06 to KR-09); LOOP's (docs/p1/LOOP.md: LI-05, LI-06, LI-08, LP-13). No host, no network.
//   wildband_state_check          (built with -fno-access-control: it operates the editor's own members)
#include "../src/Plugin.cpp"
#include "../tests/DemoPatches.h"

#include <cstdio>
#include <cstdlib>
#include <optional>

using namespace wildband;
static int failures = 0, checks = 0;
static void check (bool ok, const juce::String& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.toRawUTF8()); }

static juce::MemoryBlock stateOf (int version, std::initializer_list<std::pair<const char*, int>> fields)
{
    juce::XmlElement xml ("WILDBAND");
    xml.setAttribute ("version", version);
    for (int i = 0; i < kNumParams; ++i) xml.setAttribute (juce::String (paramNames[i]).toLowerCase(), i == kTune ? (double) dialCentre (0, kNumStations) : (double) paramDefaults[i]);
    for (const auto& [name, value] : fields) xml.setAttribute (name, value);
    juce::MemoryBlock mb;
    juce::AudioProcessor::copyXmlToBinary (xml, mb);
    return mb;
}
static juce::String choices (WildbandProcessor& p) { return juce::String (p.instrument.dissolve.load()) + "/" + juce::String (p.instrument.decay.load()) + "/" + juce::String (p.instrument.drift.load()); }

/** How many of two seconds' samples the plugin and an engine given these choices differ in, with the same injected audio. */
static size_t differ (WildbandProcessor& p, int model, int place, int decay, int drift)
{
    p.setRateAndBufferSizeDetails (48000.0, 256);
    p.prepareToPlay (48000.0, 256);
    Engine engine;
    engine.prepare (48000.0);
    TestSource source;
    source.prepare (48000.0);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = i == kTune ? dialCentre (0, kNumStations) : paramDefaults[i];
    c.model = model; c.decay = decay; c.drift = drift; c.stereo = Controls::kPlayedStereo; c.strum = Controls::kPlayedStrum; c.strikeResponse = Controls::kPlayedStrikeResponse;
    apply (legacyInstrument (place), c);      // A51: the default patch with DISSOLVE at `place`, as the plug-in migrates it (Instrument)
    c.detune = dial (c.p[kTune], kNumStations).offCentre;
    juce::AudioBuffer<float> buffer (2, 256);
    juce::MidiBuffer midi;
    std::vector<float> x (256), none (256), l (256), r (256);
    size_t wrong = 0;
    for (int b = 0; b < 375; ++b)
    {
        for (auto& v : x) v = source.next();
        { const juce::ScopedNoDenormals mode; engine.process (x.data(), x.data(), none.data(), l.data(), r.data(), 256, c); }      // as the shells do (Instrument): flush-to-zero, or the reference differs by rounding where something has decayed
        p.processBlock (buffer, midi);
        for (int i = 0; i < 256; ++i) wrong += ! juce::exactlyEqual (buffer.getSample (0, i), l[(size_t) i]) || ! juce::exactlyEqual (buffer.getSample (1, i), r[(size_t) i]);
    }
    return wrong;
}
struct Listener final : juce::AudioProcessorListener
{
    int state = 0;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& d) override { state += d.nonParameterStateChanged; }
};

// ---- UI-11's harness (docs/p2/ROUTING.md, sections 16.5 and 16.6, A53): the plug-in editor's patch field, driven in process
// by synthesized mouse events. The mouse itself, through a real window, is the owner's window's.
static void pumpFor (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static juce::MouseEvent mouseAt (juce::Component& c, juce::Point<float> at, juce::ModifierKeys mods, int clicks, bool dragged, juce::Point<float> down)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, mods, juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
             juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, &c, &c, now, down, now, clicks, dragged };
}
/** A press at `a`, a drag through to `b` and a release there, as the mouse sends them */
static void dragOn (juce::Component& c, juce::Point<float> a, juce::Point<float> b, juce::ModifierKeys mods = {})
{
    const auto held = mods.withFlags (juce::ModifierKeys::leftButtonModifier);
    c.mouseDown (mouseAt (c, a, held, 1, false, a));
    for (int s = 1; s <= 8; ++s) c.mouseDrag (mouseAt (c, a + (b - a) * ((float) s / 8.0f), held, 1, true, a));
    c.mouseUp (mouseAt (c, b, mods, 1, true, a));
}
static void doubleClickOn (juce::Component& c, juce::Point<float> at)
{
    const juce::ModifierKeys held (juce::ModifierKeys::leftButtonModifier);
    c.mouseDown (mouseAt (c, at, held, 1, false, at));
    c.mouseUp (mouseAt (c, at, {}, 1, false, at));
    c.mouseDown (mouseAt (c, at, held, 2, false, at));
    c.mouseDoubleClick (mouseAt (c, at, held, 2, false, at));
    c.mouseUp (mouseAt (c, at, {}, 2, false, at));
}
static juce::Component* findByID (juce::Component& root, const juce::String& id)
{
    if (root.getComponentID() == id) return &root;
    for (auto* c : root.getChildren()) if (auto* found = findByID (*c, id)) return found;
    return nullptr;
}
/** Shown in the editor: it and every parent up to the editor visible (the editor is on no screen here) */
static bool shownIn (const juce::Component& root, const juce::Component* c)
{
    for (; c != nullptr && c != &root; c = c->getParentComponent()) if (! c->isVisible()) return false;
    return c == &root;
}
/** Every shown button with this text, and every shown selector with an item starting with this text */
static int shownWithText (juce::Component& root, juce::Component& c, const juce::String& text)
{
    int n = 0;
    if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getButtonText() == text && shownIn (root, b)) ++n;
    if (auto* box = dynamic_cast<juce::ComboBox*> (&c); box != nullptr && shownIn (root, box))
        for (int i = 0; i < box->getNumItems(); ++i) n += box->getItemText (i).startsWith (text);
    for (auto* child : c.getChildren()) n += shownWithText (root, *child, text);
    return n;
}
/** The same cables, in any order, depths bit for bit (a graph holds no two cables with the same ends) */
static bool sameCables (const Graph& a, const Graph& b)
{
    if (a.size() != b.size()) return false;
    for (int i = 0; i < a.size(); ++i)
    {
        bool found = false;
        for (int j = 0; j < b.size() && ! found; ++j)
            found = a[i].from == b[j].from && a[i].to == b[j].to && std::bit_cast<uint32_t> (a[i].depth) == std::bit_cast<uint32_t> (b[j].depth);
        if (! found) return false;
    }
    return true;
}
static bool sameState (const PatchState& a, const PatchState& b) { PatchState x = a; x.graph = b.graph; return sameCables (a.graph, b.graph) && samePatch (x, b); }
static juce::String describeCables (const Graph& g)
{
    juce::String s;
    for (int i = 0; i < g.size(); ++i) s << (i == 0 ? "" : ", ") << ports[g[i].from].id << ">" << ports[g[i].to].id;
    return s;
}
/** What the engine is handed: the published patch, an older form's four settings from the atomics (as Instrument reads them) */
static PatchState enginePlays (WildbandProcessor& p)
{
    HeldPatch h = p.instrument.cables.read();
    if (! h.isExplicit)
    {
        h.legacy.dissolve = p.instrument.dissolve.load();
        h.legacy.space = p.instrument.spaceOn.load();
        h.legacy.koruptVoice = p.instrument.koruptVoice.load() == 0 ? 0 : 1;
        h.legacy.loopVoice = p.instrument.loopVoice.load() == 0 ? 0 : 1;
    }
    return playedOf (h);
}
/** A point on the cable from `from` to `to`, as the field draws it, beyond the field's reach (10 px) of every other cable and
    of every socket's (at most 22 px); or none. (No cable here is a control cable away from its default depth: no badge.) */
static std::optional<juce::Point<float>> clearPointOn (const ui::PatchBay& field, const Graph& g, int from, int to)
{
    const auto path = ui::PatchBay::cable (field.socket (from), field.socket (to));
    for (int k = 0; k <= 90; ++k)
    {
        const float t = 0.5f + (k % 2 == 0 ? 1.0f : -1.0f) * 0.01f * (float) ((k + 1) / 2);      // from the middle outwards, 5 % to 95 %
        const auto at = path.getPointAlongPath (path.getLength() * t);
        bool clear = true;
        for (int i = 0; i < g.size() && clear; ++i)
        {
            if (g[i].from == from && g[i].to == to) continue;
            juce::Point<float> nearest;
            ui::PatchBay::cable (field.socket (g[i].from), field.socket (g[i].to)).getNearestPoint (at, nearest);
            clear = nearest.getDistanceFrom (at) > 12.0f;
        }
        for (int port = 0; port < kNumPorts && clear; ++port) clear = field.socket (port).getDistanceFrom (at) > 24.0f;
        if (clear) return at;
    }
    return std::nullopt;
}
struct Heard { float peak = 0.0f; int64_t nonZero = 0; };
static Heard listen (WildbandProcessor& p, int blocks)
{
    Heard h;
    juce::AudioBuffer<float> b (2, 256);
    juce::MidiBuffer m;
    for (int k = 0; k < blocks; ++k)
    {
        b.clear();
        p.processBlock (b, m);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 256; ++i) { const float v = b.getSample (ch, i); h.nonZero += v != 0.0f; h.peak = std::max (h.peak, std::abs (v)); }
    }
    return h;
}
/** The plug-in, prepared as a host prepares it, with its editor open */
struct OpenEditor
{
    WildbandProcessor p;
    Listener listener;
    std::unique_ptr<juce::AudioProcessorEditor> e;
    WildbandEditor& editor;
    ui::PatchBay& field;
    OpenEditor() : e (p.createEditor()), editor (dynamic_cast<WildbandEditor&> (*e)), field (editor.patch)
    {
        p.setRateAndBufferSizeDetails (48000.0, 256);
        p.prepareToPlay (48000.0, 256);
        p.addListener (&listener);
    }
    ~OpenEditor() { p.removeListener (&listener); e.reset(); }
    /** The editor's timer, as it runs */
    void settle() { pumpFor (40); editor.timerCallback(); }
    /** A button pressed, as a click sends it */
    void press (juce::Button& b) { b.triggerClick(); settle(); }
    PatchState played() const { return playedOf (p.heldPatch()); }
    /** The field draws the patch the engine plays, and the engine is handed the patch held */
    bool showsPlayed() { return sameCables (field.graph, played().graph) && sameState (enginePlays (p), played()); }
};

int main()
{
    setenv ("WILDBAND_TEST_INPUT", "1", 1);
    juce::ScopedJuceInitialiser_GUI init;
    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    std::printf ("the plugin's choices: DISSOLVE's place / FEEDBACK's mode / DRIFT's mode\n");
    {
        WildbandProcessor p;
        check (choices (p) == "4/0/0", "a new instance: half and half, as upstream, a position (" + choices (p) + ")");
        check (p.getParameters().size() == kNumParams + 1 + kNumSpaceParams + kNumKoruptParams + kNumLoopParams + kNumMixerParams + kNumDriftParams, "they are not host parameters: " + juce::String (p.getParameters().size()) + " of those (the ten, MODEL, ROOM's nine, KORUPT's five, LOOP's five, the mixer's twelve, DRIFT's eight)");
    }
    struct Old { const char* name; juce::MemoryBlock state; const char* want; int model; };
    const Old olds[] = { { "version 1, before Rings", stateOf (1, {}), "0/0/0", 0 }, { "version 2, with the model", stateOf (2, { { "model", 2 } }), "0/0/0", 2 },
                         { "version 3", stateOf (3, { { "model", 1 }, { "dissolvePlace", 3 }, { "feedbackMode", 1 }, { "driftMode", 1 } }), "3/1/1", 1 },
                         { "nonsense", stateOf (3, { { "model", -4 }, { "dissolvePlace", 5 }, { "feedbackMode", -1 }, { "driftMode", 7 } }), "0/0/0", 0 } };
    for (const auto& k : olds)
    {
        WildbandProcessor p;
        p.instrument.dissolve = 1; p.instrument.decay = 1; p.instrument.drift = 1;
        p.setStateInformation (k.state.getData(), (int) k.state.getSize());
        check (choices (p) == k.want && p.modelParameter().getIndex() == k.model, juce::String (k.name) + " opens as " + choices (p) + ", model " + juce::String (p.modelParameter().getIndex()) + " (" + k.want + ", " + juce::String (k.model) + ")");
    }
    int wrong = 0;
    for (int place = 0; place < kNumDissolves; ++place) for (int decay = 0; decay < kNumModes; ++decay) for (int drift = 0; drift < kNumModes; ++drift)
    {
        WildbandProcessor p, q;
        p.instrument.dissolve = place; p.instrument.decay = decay; p.instrument.drift = drift;
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        wrong += choices (q) != choices (p);
        const auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        wrong += xml == nullptr || xml->getIntAttribute ("version") != 3;
    }
    check (wrong == 0, "state version 3 carries every combination (" + juce::String (wrong) + " wrong)");
    {
        size_t most = 0;
        for (int model = 0; model < kNumModels; ++model) for (int place = 0; place < kNumDissolves; ++place) for (int decay = 0; decay < kNumModes; ++decay) for (int drift = 0; drift < kNumModes; ++drift)
        {
            WildbandProcessor p;
            const auto s = stateOf (3, { { "model", model }, { "dissolvePlace", place }, { "feedbackMode", decay }, { "driftMode", drift } });
            p.setStateInformation (s.getData(), (int) s.getSize());
            most = std::max (most, differ (p, model, place, decay, drift));
        }
        check (most == 0, "RP-15 each of the 60 combinations, with the model, is what is heard: the engine's own samples (" + juce::String ((int) most) + " differ at most)");
        WildbandProcessor p, q, r;
        const auto s = stateOf (3, { { "model", 1 }, { "dissolvePlace", 0 } });
        for (auto* w : { &p, &q, &r }) w->setStateInformation (s.getData(), (int) s.getSize());
        check (differ (p, 1, 3, 0, 0) > 10000 && differ (q, 1, 0, 1, 0) > 10000 && differ (r, 1, 0, 0, 1) > 10000, "(control: another choice of any of the three is heard)");
    }
    {
        WildbandProcessor p;
        Listener listener;
        p.addListener (&listener);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto& editor = dynamic_cast<WildbandEditor&> (*e);
        // Restated to two selectors by A53 (docs/p2/ROUTING.md, section 16.6): DISSOLVE's place has none in the editor (UI-11 b);
        // the place a state restores is still checked here, in the instrument
        check (editor.feedbackModes.getSelectedId() == 1 && editor.driftModes.getSelectedId() == 1, "the editor shows FEEDBACK's and DRIFT's");
        editor.feedbackModes.setSelectedId (2, juce::sendNotificationSync);
        editor.driftModes.setSelectedId (2, juce::sendNotificationSync);
        check (choices (p) == "4/1/1", "its two selectors act (" + choices (p) + ")");
        check (listener.state == 2, "and tell the host that there is something to save (" + juce::String (listener.state) + " times)");
        const auto s = stateOf (3, { { "dissolvePlace", 3 } });
        p.setStateInformation (s.getData(), (int) s.getSize());
        pump (400);
        check (editor.feedbackModes.getSelectedId() == 1 && editor.driftModes.getSelectedId() == 1 && choices (p) == "3/0/0", "a state restored under it is shown, and nothing is written back (" + choices (p) + ")");
        check (listener.state == 2, "nor is the host told of it");
        p.removeListener (&listener);
    }
    // ---- the patch and the MIDI map, saved with the plug-in's state (docs/p1/PLUGIN-UI.md, PU-01..PU-08): optional
    // attributes of version 3, so an older build ignores them and a state without them is the instrument as it was
    std::printf ("the plug-in's patch and MIDI map\n");
    auto patchText = [] (const Graph& g) { return juce::String (savePatch (g, true)); };
    auto mapText = [] (WildbandProcessor& p) { juce::String s; for (int n = 0; n < 128; ++n) { if (p.instrument.ccMap[(size_t) n].load() >= 0) s << "c" << n << "=" << p.instrument.ccMap[(size_t) n].load() << " "; if (p.instrument.noteMap[(size_t) n].load() >= 0) s << "n" << n << "=" << p.instrument.noteMap[(size_t) n].load() << " "; } return s.trim(); };
    // Stage 2 (A51): the engine is handed the shell's older patch and plays what it means (Instrument, Migrate.h); the plan
    // is the patch's when what it is handed is the patch, its old normals' gestures included
    auto samePlan = [] (WildbandProcessor& p, const Legacy& g) { return p.instrument.cables.read() == HeldPatch { g }; };
    auto block = [] (WildbandProcessor& p, juce::MidiBuffer m) { if (p.instrument.sampleRate.load() <= 0) p.prepareToPlay (48000.0, 256); juce::AudioBuffer<float> b (2, 256); p.processBlock (b, m); };   // prepared first, as a host does
    Graph mine = legacyDefault();
    mine.disconnect (kRoomBrightnessOut, kResShapeIn);
    mine.setDepth (kRadioLevelOut, kResDampIn, -0.4f);
    mine.connect (kRadioActivityOut, kResShapeIn, 0.25f);
    {
        WildbandProcessor p;
        check (patchText (p.patch()) == patchText (legacyDefault()) && samePlan (p, { legacyDefault() }) && mapText (p).isEmpty(), "PU-01 a new instance plays the default patch, with no MIDI map");
    }
    {
        WildbandProcessor p;
        Listener listener;
        p.addListener (&listener);
        p.setPatch (mine);
        check (patchText (p.patch()) == patchText (mine) && samePlan (p, { mine }), "PU-03 a patch set by the editor is what the engine plays");
        check (listener.state == 1, "PU-04 and the host is told there is something to save (" + juce::String (listener.state) + ")");
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        WildbandProcessor q;
        Listener heard;
        q.addListener (&heard);
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        check (patchText (q.patch()) == patchText (mine) && samePlan (q, { mine }), "PU-03 the patch, its depths included, comes back with the state (" + patchText (q.patch()) + ")");
        check (heard.state == 0, "PU-04 a restore tells the host nothing (" + juce::String (heard.state) + ")");
        const auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        check (xml != nullptr && xml->getIntAttribute ("version") == 3 && xml->hasAttribute ("patch"), "PU-08 still version 3, the patch an optional attribute");
        const auto old = stateOf (3, { { "model", 1 } });       // as 9a78854 writes it: no patch, no map
        q.instrument.ccMap[5] = (int8_t) kTone;
        q.setStateInformation (old.getData(), (int) old.getSize());
        check (patchText (q.patch()) == patchText (legacyDefault()) && samePlan (q, { legacyDefault() }) && mapText (q).isEmpty(), "PU-02 a state without them (9a78854's) restores the default patch and no MIDI map, whatever was there");
        p.removeListener (&listener);
        q.removeListener (&heard);
    }
    {
        WildbandProcessor p;
        Listener listener;
        p.addListener (&listener);
        juce::MidiBuffer m;
        p.instrument.learnTarget = kTone;
        m.addEvent (juce::MidiMessage::controllerEvent (1, 21, 10), 0);
        block (p, m);
        m.clear();
        p.instrument.learnTarget = Instrument::kActionNext;
        m.addEvent (juce::MidiMessage::controllerEvent (1, 22, 10), 0);
        block (p, m);
        m.clear();
        p.instrument.learnTarget = Instrument::kActionPreset + 3;
        m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        block (p, m);
        pump (200);
        const auto learnt = mapText (p);
        check (learnt == "c21=" + juce::String ((int) kTone) + " c22=" + juce::String ((int) Instrument::kActionNext) + " n60=" + juce::String ((int) Instrument::kActionPreset + 3), "PU-05 MIDI learn in the plug-in: TONE on CC 21, NEXT on CC 22, the fourth station on note 60 (" + learnt + ")");
        check (listener.state >= 1, "PU-06 a learnt mapping tells the host there is something to save (" + juce::String (listener.state) + ")");
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        WildbandProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        check (mapText (q) == learnt, "PU-05 the MIDI map comes back with the state (" + mapText (q) + ")");
        // PU-07: what a mapped NEXT or station does, in the plug-in: TUNE moves, as the host can see; the radio is never asked directly
        const int connects = q.instrument.radio.connects.load(), asked = q.instrument.radio.request();
        auto* tune = dynamic_cast<juce::AudioParameterFloat*> (q.getParameters()[kTune]);
        m.clear();
        m.addEvent (juce::MidiMessage::controllerEvent (1, 22, 0), 0);
        m.addEvent (juce::MidiMessage::controllerEvent (1, 22, 127), 1);
        block (q, m);
        pump (200);
        const float afterNext = tune->get();
        m.clear();
        m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        block (q, m);
        pump (200);
        check (std::abs (afterNext - dialCentre (1, kNumStations)) < 1.0e-6f && std::abs (tune->get() - dialCentre (3, kNumStations)) < 1.0e-6f,
               "PU-07 a mapped NEXT moves TUNE to the next station, a mapped station to that one (" + juce::String (afterNext, 4) + ", " + juce::String (tune->get(), 4) + ")");
        check (q.instrument.radio.connects.load() == connects && q.instrument.radio.request() == asked, "PU-07 and the radio is not asked: with RECEIVE off, nothing connects");
        juce::MemoryBlock full;
        q.setPatch (mine);
        q.getStateInformation (full);
        std::printf ("  note  PU-08 with a patch and a map, the state is %d bytes (A52: reported; the bound and the largest configurations are section 16.5's, below)\n", (int) full.getSize());
        p.removeListener (&listener);
    }
    // ---- saved MIDI targets by name (docs/p1/MIDI-TARGETS.md, MC-01..MC-03, MC-05, MC-06; MC-04 hosts an older bundle in
    // wildband_plugin_check). Registered before the change, and written against what a host reaches (the state) and the
    // instrument's maps, so the same source checks the original code. The expected targets are worked out here from the
    // names, independently of the plug-in's own table.
    std::printf ("saved MIDI targets by name\n");
    {
        static const char* format1[18] = { "tune", "pitch", "shape", "tone", "couple", "drift", "feedback", "mix", "level", "static",
                                           "previous", "next", "station1", "station2", "station3", "station4", "station5", "station6" };
        auto targetOf = [] (const juce::String& name)
        {
            for (int i = 0; i < kNumParams; ++i) if (name == juce::String (paramNames[i]).toLowerCase()) return i;
            if (name == "previous") return (int) Instrument::kActionPrev;
            if (name == "next") return (int) Instrument::kActionNext;
            if (name.startsWith ("station")) { const int k = name.substring (7).getIntValue(); if (k >= 1 && k <= kNumStations) return (int) Instrument::kActionPreset + k - 1; }
            return -1;
        };
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        auto withMap = [&] (const juce::String& attribute, const juce::String& text, const juce::String& other = {}, const juce::String& otherText = {})
        {
            WildbandProcessor blank;
            auto x = xmlOf (blank);
            x->setAttribute (attribute, text);
            if (other.isNotEmpty()) x->setAttribute (other, otherText);
            return x;
        };
        // every target by a controller (20 + its format-1 number), and the actions also by a note (60 + it)
        juce::StringArray named, numbered;
        for (int k = 0; k < 18; ++k) { named.add ("c" + juce::String (20 + k) + "=" + format1[k]); numbered.add ("c" + juce::String (20 + k) + "=" + juce::String (k)); }
        for (int k = 10; k < 18; ++k) { named.add ("n" + juce::String (60 + k) + "=" + format1[k]); numbered.add ("n" + juce::String (60 + k) + "=" + juce::String (k)); }
        auto expectAll = [&] (WildbandProcessor& p)
        {
            int wrong = 0;
            for (int k = 0; k < 18; ++k) wrong += p.instrument.ccMap[(size_t) (20 + k)].load() != targetOf (format1[k]);
            for (int k = 10; k < 18; ++k) wrong += p.instrument.noteMap[(size_t) (60 + k)].load() != targetOf (format1[k]);
            int stray = 0;
            for (int n = 0; n < 128; ++n) { stray += (n < 20 || n >= 38) && p.instrument.ccMap[(size_t) n].load() >= 0; stray += (n < 70 || n >= 78) && p.instrument.noteMap[(size_t) n].load() >= 0; }
            return wrong + stray;
        };
        {
            WildbandProcessor p;
            for (int k = 0; k < 18; ++k) p.instrument.ccMap[(size_t) (20 + k)] = (int8_t) targetOf (format1[k]);
            for (int k = 10; k < 18; ++k) p.instrument.noteMap[(size_t) (60 + k)] = (int8_t) targetOf (format1[k]);
            const auto x = xmlOf (p);
            WildbandProcessor q;
            restoreXml (q, *x);
            check (expectAll (q) == 0, "MC-01 every target (ten knobs, PREVIOUS, NEXT, six stations; the actions by note too) comes back with the state (" + juce::String (expectAll (q)) + " wrong)");
            check (x->getStringAttribute ("midiTargets") == named.joinIntoString (" "), "MC-03 the state names them: midiTargets=\"" + x->getStringAttribute ("midiTargets").substring (0, 60) + "...\"");
            // 46a5101 writes controllers and notes in one pass over 0..127: c20..c37, then n70..n77
            check (x->getStringAttribute ("midiMap") == numbered.joinIntoString (" "), "MC-03 and midiMap is format 1, word for word as 46a5101 writes it: \"" + x->getStringAttribute ("midiMap").substring (0, 60) + "...\"");
        }
        {
            WildbandProcessor p;
            restoreXml (p, *withMap ("midiMap", numbered.joinIntoString (" ")));
            check (expectAll (p) == 0, "MC-02 a format-1 state as 46a5101 writes it: each of the 18 numbers restores to the target of the same name (" + juce::String (expectAll (p)) + " wrong)");
        }
        {
            WildbandProcessor p;
            restoreXml (p, *withMap ("midiTargets", "c30=glue c31 c999=tone c32=next c33= c34=7 x35=pitch", "midiMap", "c32=0 c36=1"));
            int others = 0;
            for (int n = 0; n < 128; ++n) others += (n != 32 && p.instrument.ccMap[(size_t) n].load() >= 0) + (p.instrument.noteMap[(size_t) n].load() >= 0);
            check (p.instrument.ccMap[32].load() == (int) Instrument::kActionNext && others == 0,
                   "MC-05 midiTargets wins over midiMap; an unknown name (glue), a number and malformed words are skipped: CC 32 is NEXT and nothing else is mapped (CC 32: " + juce::String (p.instrument.ccMap[32].load()) + ", " + juce::String (others) + " others)");
        }
        {
            WildbandProcessor p;
            restoreXml (p, *withMap ("midiTargets", named.joinIntoString (" ")));
            WildbandProcessor blank;
            restoreXml (p, *xmlOf (blank));
            int left = 0;
            for (int n = 0; n < 128; ++n) left += (p.instrument.ccMap[(size_t) n].load() >= 0) + (p.instrument.noteMap[(size_t) n].load() >= 0);
            check (left == 0, "MC-06 restoring a state without a map leaves none (" + juce::String (left) + " left)");
        }
        // ---- strict parsing (MT-7..MT-9, MC-07..MC-09): what is mapped, listed as "c25=9 n62=10"
        auto mapped = [] (WildbandProcessor& p)
        {
            juce::StringArray w;
            for (int n = 0; n < 128; ++n)
            {
                if (const int t = p.instrument.ccMap[(size_t) n].load(); t >= 0) w.add ("c" + juce::String (n) + "=" + juce::String (t));
                if (const int t = p.instrument.noteMap[(size_t) n].load(); t >= 0) w.add ("n" + juce::String (n) + "=" + juce::String (t));
            }
            return w.joinIntoString (" ");
        };
        {
            WildbandProcessor p;
            restoreXml (p, *withMap ("midiTargets", "cx=tone c=pitch cc21=shape c21x=couple c+22=drift c-1=feedback c023=mix c128=level n128=next n61=tone c25=static n62=previous"));
            const auto expected = "c25=" + juce::String (targetOf ("static")) + " n62=" + juce::String (targetOf ("previous"));
            check (mapped (p) == expected, "MC-07 malformed words in midiTargets are skipped, the valid ones read: " + mapped (p) + " (expected " + expected + ")");
            WildbandProcessor q;
            restoreXml (q, *withMap ("midiMap", "cx=3 c=4 cc21=5 c21x=6 c026=5 c27=03 c28=4294967299 c29=18 c30=-1 c128=1 n63=3 c31=7"));
            const auto expected1 = "c31=" + juce::String (targetOf ("mix"));
            check (mapped (q) == expected1, "MC-07 and in midiMap (format 1): " + mapped (q) + " (expected " + expected1 + ")");
        }
        {
            WildbandProcessor p;
            restoreXml (p, *withMap ("midiTargets", "c120=tone c121=pitch n120=next"));
            const auto expected = "n120=" + juce::String (targetOf ("next")) + " c121=" + juce::String (targetOf ("pitch"));
            check (mapped (p) == expected, "MC-08 CC 120 (PANIC) is never restored as a mapping; CC 121 and note 120 are: " + mapped (p) + " (expected " + expected + ")");
            WildbandProcessor q;
            restoreXml (q, *withMap ("midiMap", "c120=3 c121=1"));
            const auto expected1 = "c121=" + juce::String (targetOf ("pitch"));
            check (mapped (q) == expected1, "MC-08 and in midiMap: " + mapped (q) + " (expected " + expected1 + ")");
        }
        {
            auto receive = [&] (const juce::String& cc, const juce::String& note)
            {
                WildbandProcessor p;
                restoreXml (p, *withMap ("receiveCc", cc, "receiveNote", note));
                const auto x = xmlOf (p);
                return x->getStringAttribute ("receiveCc") + "/" + x->getStringAttribute ("receiveNote");
            };
            for (const auto& [cc, note] : { std::pair<const char*, const char*> { "x", "y" }, { "", "" }, { "07", "060" } })
                check (receive (cc, note) == "-1/-1", juce::String ("MC-09 RECEIVE's saved controller and note \"") + cc + "\", \"" + note + "\" restore no mapping: " + receive (cc, note));
            check (receive ("120", "-1") == "-1/-1", "MC-09 RECEIVE on CC 120 restores no mapping: " + receive ("120", "-1"));
            check (receive ("64", "60") == "64/60", "MC-09 and a valid pair restores: " + receive ("64", "60"));
        }
    }
    // ---- ROOM (docs/p1/ROOM.md): its nine host parameters (RM-14), its state (RM-16) and its MIDI targets (RM-15): RQ-12, RQ-13
    std::printf ("ROOM's parameters, state and MIDI targets\n");
    {
        auto room = [] (WildbandProcessor& p) { juce::String s (p.instrument.spaceOn.load()); for (int i = 0; i < kNumSpaceParams; ++i) s << " " << juce::String (p.instrument.space[(size_t) i].load(), 3); return s; };
        auto hosted = [] (WildbandProcessor& p) { juce::String s; for (int i = 0; i < kNumSpaceParams; ++i) s << " " << juce::String (p.spaceParameter (i).get(), 3); return s; };
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        auto moved = [] (int i) { return 0.05f + 0.1f * (float) i; };
        auto configure = [&] (WildbandProcessor& p) { p.setSpace (true); for (int i = 0; i < kNumSpaceParams; ++i) p.spaceParameter (i).setValueNotifyingHost (moved (i)); };
        juce::String defaults, configured;
        for (int i = 0; i < kNumSpaceParams; ++i) { defaults << " " << juce::String (spaceParamDefaults[i], 3); configured << " " << juce::String (moved (i), 3); }
        {
            WildbandProcessor p;
            int wrong = 0;
            for (int i = 0; i < kNumSpaceParams; ++i)
            {
                auto* q = dynamic_cast<juce::AudioParameterFloat*> (p.getParameters()[kNumParams + 1 + i]);
                wrong += q == nullptr || q->getParameterID() != spaceParamIds[i] || q->getVersionHint() != 3 || q->getName (64) != spaceParamNames[i] || ! juce::exactlyEqual (q->get(), spaceParamDefaults[i]);
            }
            check (wrong == 0, "RM-14 the nine after MODEL, in order: IDs space.*, version hint 3, their names and defaults (" + juce::String (wrong) + " wrong)");
            check (room (p) == "0" + defaults && hosted (p) == defaults, "RM-16 a new instance: ROOM off, the nine at their defaults (" + room (p) + ")");
        }
        {
            WildbandProcessor p, q;
            configure (p);
            const auto x = xmlOf (p);
            restoreXml (q, *x);
            check (room (q) == "1" + configured && hosted (q) == configured, "RM-16 ROOM on and its nine come back with the state, in the host's parameters too (" + room (q) + ")");
            check (x->getIntAttribute ("version") == 3 && x->getIntAttribute ("space", -1) == 1 && x->hasAttribute ("space.cutoff") && x->hasAttribute ("space.reverb"), "RM-16 still version 3: space and the nine by ID are attributes");
        }
        {
            WildbandProcessor p;
            configure (p);
            const auto old = stateOf (3, { { "model", 1 } });      // as 46a5101 writes it: no ROOM
            p.setStateInformation (old.getData(), (int) old.getSize());
            check (room (p) == "0" + defaults && hosted (p) == defaults, "RM-16 a state without ROOM (46a5101's), restored into an instance with ROOM on and its knobs moved: off, the nine at their defaults (" + room (p) + ")");
        }
        {
            WildbandProcessor p, blank;
            configure (p);
            auto x = xmlOf (blank);
            x->setAttribute ("space", 7);
            x->setAttribute ("space.cutoff", -3.0);
            x->setAttribute ("space.decay", 5.0);
            x->setAttribute ("space.age", "nan");
            x->setAttribute ("space.size", "inf");
            restoreXml (p, *x);
            const bool ok = p.instrument.spaceOn.load() == 0 && juce::exactlyEqual (p.instrument.space[kCutoff].load(), 0.0f) && juce::exactlyEqual (p.instrument.space[kDecay].load(), 1.0f)
                         && std::isfinite (p.instrument.space[kAge].load()) && p.instrument.space[kAge].load() >= 0.0f && p.instrument.space[kAge].load() <= 1.0f && juce::exactlyEqual (p.instrument.space[kSize].load(), 1.0f);
            check (ok, "RM-16 nonsense (space 7, cutoff -3, decay 5, age nan, size inf) restores ROOM off and every control inside 0..1 (" + room (p) + ")");
        }
        {
            WildbandProcessor p;
            juce::MidiBuffer m;
            p.instrument.learnTarget = Instrument::kSpaceTarget + kAge;
            m.addEvent (juce::MidiMessage::controllerEvent (1, 40, 10), 0);
            block (p, m);
            pump (200);
            const auto x = xmlOf (p);
            check (p.instrument.ccMap[40].load() == Instrument::kSpaceTarget + kAge && x->getStringAttribute ("midiTargets") == "c40=space.age" && ! x->hasAttribute ("midiMap"),
                   "RM-15 MIDI learn on AGE: CC 40, saved by its ID, and not in format 1 (midiTargets=\"" + x->getStringAttribute ("midiTargets") + "\", midiMap=\"" + x->getStringAttribute ("midiMap") + "\")");
            WildbandProcessor q;
            restoreXml (q, *x);
            m.clear();
            m.addEvent (juce::MidiMessage::controllerEvent (1, 40, 127), 0);
            block (q, m);
            pump (200);
            check (q.instrument.ccMap[40].load() == Instrument::kSpaceTarget + kAge && juce::exactlyEqual (q.instrument.space[kAge].load(), 1.0f) && juce::exactlyEqual (q.spaceParameter (kAge).get(), 1.0f),
                   "RM-15 it comes back with the state; CC 40 at 127 moves AGE to 1, and its host parameter follows (" + juce::String (q.spaceParameter (kAge).get(), 3) + ")");
            WildbandProcessor r, blank;
            auto y = xmlOf (blank);
            y->setAttribute ("midiTargets", "n61=space.age c41=space.reverb c42=space.nothing c43=SPACE.AGE");
            restoreXml (r, *y);
            int others = 0;
            for (int n = 0; n < 128; ++n) others += (n != 41 && r.instrument.ccMap[(size_t) n].load() >= 0) + (r.instrument.noteMap[(size_t) n].load() >= 0);
            check (r.instrument.ccMap[41].load() == Instrument::kSpaceTarget + kReverb && others == 0, "RM-15 a ROOM knob by note, an unknown space.* name and another spelling are skipped: CC 41 is REVERB and nothing else (" + juce::String (others) + " others)");
        }
    }
    // ---- KORUPT (docs/p1/KORUPT.md): its five host parameters (KR-06), its state (KR-07, KR-08) and its MIDI targets (KR-09)
    std::printf ("KORUPT's parameters, state and MIDI targets\n");
    {
        auto korupt = [] (WildbandProcessor& p)
        {
            juce::String s (p.instrument.koruptOn.load());
            for (int i = 0; i < kNumKoruptParams; ++i) s << " " << juce::String (p.instrument.korupt[(size_t) i].load(), 3);
            s << " |";
            for (int i = 0; i < kNumKoruptChoices; ++i) s << " " << p.instrument.koruptChoices[(size_t) i].load();
            return s;
        };
        auto hosted = [] (WildbandProcessor& p) { juce::String s; for (int i = 0; i < kNumKoruptParams; ++i) s << " " << juce::String (p.koruptParameter (i).get(), 3); return s; };
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        auto moved = [] (int i) { return 0.15f + 0.15f * (float) i; };
        const int picked[kNumKoruptChoices] = { 7, 2, 5, 1, 1 };      // the last of each, but the subharmonic's
        auto configure = [&] (WildbandProcessor& p)
        {
            p.setKorupt (true);
            for (int i = 0; i < kNumKoruptParams; ++i) p.koruptParameter (i).setValueNotifyingHost (moved (i));
            for (int i = 0; i < kNumKoruptChoices; ++i) p.choose (p.instrument.koruptChoices[(size_t) i], picked[i]);
            p.instrument.koruptOriginal = true;
        };
        juce::String defaults = "0", configured = "1";
        for (int i = 0; i < kNumKoruptParams; ++i) { defaults << " " << juce::String (koruptParamDefaults[i], 3); configured << " " << juce::String (moved (i), 3); }
        const juce::String hostDefaults = defaults.fromFirstOccurrenceOf (" ", true, false), hostConfigured = configured.fromFirstOccurrenceOf (" ", true, false);
        defaults << " | 0 0 0 0 0";
        configured << " |";
        for (int c : picked) configured << " " << c;
        {
            WildbandProcessor p;
            int wrong = 0;
            for (int i = 0; i < kNumKoruptParams; ++i)
            {
                auto* q = dynamic_cast<juce::AudioParameterFloat*> (p.getParameters()[kNumParams + 1 + kNumSpaceParams + i]);
                wrong += q == nullptr || q->getParameterID() != koruptParamIds[i] || q->getVersionHint() != 4 || q->getName (64) != juce::String ("KORUPT ") + koruptParamNames[i]
                         || ! juce::exactlyEqual (q->get(), koruptParamDefaults[i]);
            }
            check (wrong == 0, "KR-06 the five after ROOM's nine, in order: IDs korupt.*, version hint 4, their names and upstream's defaults (" + juce::String (wrong) + " wrong)");
            check (korupt (p) == defaults && hosted (p) == hostDefaults && ! p.instrument.koruptOriginal.load(), "KR-07 a new instance: KORUPT off, the five at their defaults, every choice the first, the original off (" + korupt (p) + ")");
        }
        {
            WildbandProcessor p, q;
            configure (p);
            q.instrument.koruptOriginal = true;
            const auto x = xmlOf (p);
            restoreXml (q, *x);
            check (korupt (q) == configured && hosted (q) == hostConfigured, "KR-07 KORUPT on, its five and its choices come back with the state, in the host's parameters too (" + korupt (q) + ")");
            bool namesOriginal = false;
            for (int a = 0; a < x->getNumAttributes(); ++a) namesOriginal = namesOriginal || x->getAttributeName (a).containsIgnoreCase ("original");
            check (x->getIntAttribute ("version") == 3 && x->getStringAttribute ("korupt") == "1" && x->hasAttribute ("korupt.level") && x->hasAttribute ("korupt.rate") && x->getStringAttribute ("korupt.oscProgram") == "7"
                   && x->getStringAttribute ("korupt.mode") == "1", "KR-07 still version 3: korupt, the five and the five choices by ID are attributes");
            check (! namesOriginal && ! q.instrument.koruptOriginal.load(), "KR-08 the original version is not saved, and a restore turns it off (it was on in the instance restored into)");
        }
        {
            WildbandProcessor p;
            configure (p);
            const auto old = stateOf (3, { { "model", 1 }, { "space", 1 } });      // as the build before KORUPT writes it
            p.setStateInformation (old.getData(), (int) old.getSize());
            check (korupt (p) == defaults && hosted (p) == hostDefaults && ! p.instrument.koruptOriginal.load(),
                   "KR-07 a state without KORUPT, restored into an instance with KORUPT on and everything moved: off, at the defaults, the original off (" + korupt (p) + ")");
        }
        {
            WildbandProcessor p, blank;
            configure (p);
            auto x = xmlOf (blank);
            x->setAttribute ("korupt", "1.0");
            x->setAttribute ("korupt.level", -3.0);
            x->setAttribute ("korupt.square", 5.0);
            x->setAttribute ("korupt.oscillator", "nan");
            x->setAttribute ("korupt.subharmonic", "inf");
            const char* bad[kNumKoruptChoices] = { "8", "-1", "02", "1x", "" };
            for (int i = 0; i < kNumKoruptChoices; ++i) x->setAttribute (koruptChoiceIds[i], bad[i]);
            restoreXml (p, *x);
            bool inside = true;
            for (auto& v : p.instrument.korupt) inside = inside && std::isfinite (v.load()) && v.load() >= 0.0f && v.load() <= 1.0f;
            check (p.instrument.koruptOn.load() == 0 && inside && juce::exactlyEqual (p.instrument.korupt[kKoruptLevel].load(), 0.0f) && juce::exactlyEqual (p.instrument.korupt[kKoruptSquare].load(), 1.0f)
                   && korupt (p).endsWith ("| 0 0 0 0 0"), "KR-07 nonsense (korupt \"1.0\", level -3, square 5, nan, inf; choices 8, -1, 02, 1x, empty) restores KORUPT off, every knob inside 0..1 and every choice the first (" + korupt (p) + ")");
        }
        {
            WildbandProcessor p;
            juce::MidiBuffer m;
            p.instrument.learnTarget = Instrument::kKoruptTarget + kKoruptRate;
            m.addEvent (juce::MidiMessage::controllerEvent (1, 50, 10), 0);
            block (p, m);
            pump (200);
            const auto x = xmlOf (p);
            check (p.instrument.ccMap[50].load() == Instrument::kKoruptTarget + kKoruptRate && x->getStringAttribute ("midiTargets") == "c50=korupt.rate" && ! x->hasAttribute ("midiMap"),
                   "KR-09 MIDI learn on KORUPT's RATE: CC 50, saved by its ID, and not in format 1 (midiTargets=\"" + x->getStringAttribute ("midiTargets") + "\")");
            WildbandProcessor q;
            restoreXml (q, *x);
            m.clear();
            m.addEvent (juce::MidiMessage::controllerEvent (1, 50, 127), 0);
            block (q, m);
            pump (200);
            check (q.instrument.ccMap[50].load() == Instrument::kKoruptTarget + kKoruptRate && juce::exactlyEqual (q.instrument.korupt[kKoruptRate].load(), 1.0f) && juce::exactlyEqual (q.koruptParameter (kKoruptRate).get(), 1.0f),
                   "KR-09 it comes back with the state; CC 50 at 127 moves RATE to 1, and its host parameter follows (" + juce::String (q.koruptParameter (kKoruptRate).get(), 3) + ")");
            // every target that existed before KORUPT keeps its name and its number
            static constexpr const char* before[] = { "tune", "pitch", "shape", "tone", "couple", "drift", "feedback", "mix", "level", "static", "previous", "next",
                                                      "station1", "station2", "station3", "station4", "station5", "station6", "space.cutoff", "space.resonance", "space.time",
                                                      "space.repeats", "space.age", "space.delay", "space.size", "space.decay", "space.reverb" };
            int changed = Instrument::kKoruptTarget != (int) std::size (before);
            for (int t = 0; t < (int) std::size (before); ++t) changed += WildbandProcessor::targetName (t) != before[t];
            for (int i = 0; i < kNumKoruptParams; ++i) changed += WildbandProcessor::targetName (Instrument::kKoruptTarget + i) != koruptParamIds[i];
            check (changed == 0, "KR-09 the 27 targets of before keep their names and numbers; KORUPT's five follow them as korupt.* (" + juce::String (changed) + " changed)");
        }
    }
    // ---- LOOP (docs/p1/LOOP.md): its five host parameters (LI-05), its state (LI-06, LP-13) and its MIDI targets (LI-08)
    std::printf ("LOOP's parameters, state and MIDI targets\n");
    {
        auto knobs = [] (WildbandProcessor& p) { juce::String s; for (int i = 0; i < kNumLoopParams; ++i) s << " " << juce::String (p.instrument.loopKnobs[(size_t) i].load(), 3); return s; };
        auto hosted = [] (WildbandProcessor& p) { juce::String s; for (int i = 0; i < kNumLoopParams; ++i) s << " " << juce::String (p.loopParameter (i).get(), 3); return s; };
        auto koruptKnobs = [] (WildbandProcessor& p) { juce::String s; for (int i = 0; i < kNumKoruptParams; ++i) s << " " << juce::String (p.instrument.korupt[(size_t) i].load(), 3); return s; };
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        auto moved = [] (int i) { return 0.1f + 0.2f * (float) i; };
        auto configure = [&] (WildbandProcessor& p) { for (int i = 0; i < kNumLoopParams; ++i) p.loopParameter (i).setValueNotifyingHost (moved (i)); };
        auto press = [&] (WildbandProcessor& p, LoopAction a) { p.instrument.loopActions[(size_t) a].fetch_add (1); block (p, {}); };      // as the panel does
        auto blocks = [&] (WildbandProcessor& p, int n) { for (int b = 0; b < n; ++b) block (p, {}); };
        auto state = [] (WildbandProcessor& p) { return (loop::State) p.instrument.engine.loopState.load(); };
        juce::String defaults, configured;
        for (int i = 0; i < kNumLoopParams; ++i) { defaults << " " << juce::String (loopParamDefaults[i], 3); configured << " " << juce::String (moved (i), 3); }
        {
            WildbandProcessor p;
            int wrong = 0;
            for (int i = 0; i < kNumLoopParams; ++i)
            {
                auto* q = dynamic_cast<juce::AudioParameterFloat*> (p.getParameters()[kNumParams + 1 + kNumSpaceParams + kNumKoruptParams + i]);
                wrong += q == nullptr || q->getParameterID() != loopParamIds[i] || q->getVersionHint() != 5 || q->getName (64) != juce::String ("LOOP ") + loopParamNames[i]
                         || ! juce::exactlyEqual (q->get(), loopParamDefaults[i]);
            }
            check (wrong == 0, "LI-05 the five after KORUPT's five, in order: IDs loop.*, version hint 5, named LOOP *, at their defaults (" + juce::String (wrong) + " wrong)");
            check (knobs (p) == defaults && hosted (p) == defaults, "LI-06 a new instance: the five at their defaults (" + knobs (p) + ")");
        }
        {
            WildbandProcessor p, q;
            configure (p);
            const auto x = xmlOf (p);
            restoreXml (q, *x);
            check (knobs (q) == configured && hosted (q) == configured, "LI-06 the five come back with the state, in the host's parameters too (" + knobs (q) + ")");
            check (x->getIntAttribute ("version") == 3 && x->hasAttribute ("loop.level") && x->hasAttribute ("loop.scan"), "LI-06 still version 3: the five by ID are attributes");
            const auto old = stateOf (3, { { "model", 1 }, { "korupt", 1 } });      // as the build before LOOP (p1-korupt-2) writes it
            q.setStateInformation (old.getData(), (int) old.getSize());
            check (knobs (q) == defaults && hosted (q) == defaults, "LI-06 a state without LOOP, restored into an instance with the five moved: at their defaults (" + knobs (q) + ")");
            WildbandProcessor r, blank;
            configure (r);
            auto y = xmlOf (blank);
            y->setAttribute ("loop.level", -3.0);
            y->setAttribute ("loop.speed", 5.0);
            y->setAttribute ("loop.size", "nan");
            y->setAttribute ("loop.density", "inf");
            restoreXml (r, *y);
            bool inside = true;
            for (auto& v : r.instrument.loopKnobs) inside = inside && std::isfinite (v.load()) && v.load() >= 0.0f && v.load() <= 1.0f;
            check (inside && juce::exactlyEqual (r.instrument.loopKnobs[kLoopLevel].load(), 0.0f) && juce::exactlyEqual (r.instrument.loopKnobs[kLoopSpeed].load(), 1.0f),
                   "LI-06 nonsense (level -3, speed 5, nan, inf) restores every knob inside 0..1 (" + knobs (r) + ")");
        }
        {   // LI-06: a restore gives EMPTY, whatever LOOP was doing, and the host's prepare at the same rate after it changes nothing of that
            int empties = 0;
            for (const loop::State from : { loop::State::capturing, loop::State::playing, loop::State::stopped })
            {
                for (const bool ours : { true, false })
                {
                    WildbandProcessor p;
                    blocks (p, 2);                            // the first block's counts are not presses (LP-04)
                    press (p, kLoopCapture);
                    blocks (p, 40);
                    if (from != loop::State::capturing) press (p, kLoopCapture);
                    if (from == loop::State::stopped) { press (p, kLoopPlay); blocks (p, 4); }
                    blocks (p, 2);
                    const bool there = state (p) == from;
                    juce::MemoryBlock mb;
                    if (ours) p.getStateInformation (mb);
                    else mb.append ("not a state", 11);
                    p.setStateInformation (mb.getData(), (int) mb.getSize());
                    p.prepareToPlay (48000.0, 256);
                    blocks (p, 4);
                    empties += there && state (p) == loop::State::empty && p.instrument.engine.looper().capturedFrames() == 0 && ! p.instrument.engine.loopEmptied.load();
                }
            }
            check (empties == 6, "LI-06 a restore (its own state, or one that is not WILDBAND's) then a prepare at the same rate: capturing, playing and STOPPED all give EMPTY (" + juce::String (empties) + " of 6)");
        }
        {   // LI-12 (LD12): OVERDUB, a saved setting and not a host parameter; a restore still gives EMPTY (LI-06, LP-13)
            WildbandProcessor p, q, r;
            const bool off = p.instrument.loopOverdub.load() == 0 && xmlOf (p)->getIntAttribute ("loop.overdub", -1) == 0;
            p.instrument.loopOverdub = 1;
            const auto x = xmlOf (p);
            restoreXml (q, *x);
            check (off && x->getIntAttribute ("version") == 3 && x->getIntAttribute ("loop.overdub", -1) == 1 && q.instrument.loopOverdub.load() == 1,
                   "LI-12 OVERDUB is off in a new instance and written so; on, it comes back with the state (the attribute loop.overdub, still version 3)");
            const auto older = stateOf (3, { { "model", 1 }, { "korupt", 1 } });      // as a build before OVERDUB writes it
            q.setStateInformation (older.getData(), (int) older.getSize());
            auto y = xmlOf (p);
            y->setAttribute ("loop.overdub", "7");
            r.instrument.loopOverdub = 1;
            restoreXml (r, *y);
            check (q.instrument.loopOverdub.load() == 0 && r.instrument.loopOverdub.load() == 0, "LI-12 a state without OVERDUB, or with nonsense for it, restored into an instance with it on: off");
            WildbandProcessor s;
            blocks (s, 2);
            press (s, kLoopCapture);
            blocks (s, 40);
            press (s, kLoopCapture);
            blocks (s, 4);
            s.instrument.loopOverdub = 1;
            press (s, kLoopCapture);
            blocks (s, 4);
            const bool layering = state (s) == loop::State::overdubbing;
            juce::MemoryBlock mb;
            s.getStateInformation (mb);
            s.setStateInformation (mb.getData(), (int) mb.getSize());
            s.prepareToPlay (48000.0, 256);
            blocks (s, 4);
            check (layering && state (s) == loop::State::empty && s.instrument.engine.looper().capturedFrames() == 0 && s.instrument.loopOverdub.load() == 1,
                   "LI-12 a restore during a layer gives EMPTY, as any restore does (LI-06): the setting comes back, no audio does");
        }
        {   // LP-13 (docs/p2/ROUTING.md, section 16.5, A52): no captured audio, splice or LOOP state in the state, checked directly.
            // (a) A43's property in process: the same bytes before LOOP captures, while it captures and while it plays. (b) A run of
            // the captured frames, as the reel holds them (32-bit floats), searched for byte for byte. (c) The state taken while it
            // plays, restored: EMPTY. (d) No attribute named for a reel, a splice or a position. Each with its negative control
            WildbandProcessor p;
            configure (p);
            blocks (p, 2);
            juce::MemoryBlock before, capturing, playing;
            p.getStateInformation (before);
            press (p, kLoopCapture);
            blocks (p, 100);
            p.getStateInformation (capturing);
            press (p, kLoopCapture);
            blocks (p, 20);
            p.getStateInformation (playing);
            const bool plays = state (p) == loop::State::playing;
            const auto& reel = p.instrument.engine.looper().reel();
            const size_t frames = p.instrument.engine.looper().capturedFrames();
            std::vector<float> run;
            for (size_t i = frames / 2; i < frames / 2 + 8; ++i) { float l = 0, r = 0; reel.read (i, l, r); run.push_back (l); run.push_back (r); }
            bool loud = false;
            for (float v : run) loud = loud || std::abs (v) > 1.0e-4f;
            auto same = [&before] (const juce::MemoryBlock& mb) { return mb == before; };                                        // (a)
            auto holds = [&run] (const juce::MemoryBlock& mb)                                                                     // (b)
            {
                const auto* bytes = static_cast<const char*> (mb.getData());
                const auto* want = reinterpret_cast<const char*> (run.data());
                return std::search (bytes, bytes + mb.getSize(), want, want + run.size() * sizeof (float)) != bytes + mb.getSize();
            };
            auto named = [] (const juce::MemoryBlock& mb)                                                                         // (d)
            {
                juce::String bad;
                const auto x = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
                if (x == nullptr) return juce::String ("(unreadable)");
                for (int i = 0; i < x->getNumAttributes(); ++i)
                    for (const char* w : { "reel", "splice", "position", "frame", "capture", "marker", "playhead", "audio" })
                        if (x->getAttributeName (i).toLowerCase().contains (w)) bad << " " << x->getAttributeName (i);
                return bad;
            };
            check (loud && frames > 20000 && same (capturing) && same (playing), "LP-13a with " + juce::String ((int) frames) + " frames captured, the state is byte for byte the same before LOOP captures, while it captures and while it plays ("
                                                                                + juce::String ((int) before.getSize()) + " bytes)");
            check (! holds (capturing) && ! holds (playing), "LP-13b a run of 8 captured frames, as the reel holds them, is not found in the state, captured or playing");
            check (named (playing).isEmpty(), "LP-13d no attribute is named for a reel, a splice, a position, a frame, a capture, a marker, a playhead or audio" + named (playing));
            // the negative controls, each through its check's own predicate
            juce::MemoryBlock raw (playing);
            raw.append (run.data(), run.size() * sizeof (float));
            auto x = juce::AudioProcessor::getXmlFromBinary (playing.getData(), (int) playing.getSize());
            juce::String asText;
            for (float v : run) asText << juce::String (v, 9) << " ";
            x->setAttribute ("loop.data", asText);
            juce::MemoryBlock textual;
            juce::AudioProcessor::copyXmlToBinary (*x, textual);
            x->removeAttribute ("loop.data");
            x->setAttribute ("loop.reel", 1);
            juce::MemoryBlock reelNamed;
            juce::AudioProcessor::copyXmlToBinary (*x, reelNamed);
            check (holds (raw) && ! same (textual) && ! holds (textual) && named (reelNamed).isNotEmpty(),
                   "LP-13 controls: the run appended raw, (b) finds it; the run as text in an attribute, (a) finds the difference and (b) does not, which is why (a) is needed; an attribute loop.reel, (d) finds it");
            p.setStateInformation (playing.getData(), (int) playing.getSize());
            p.prepareToPlay (48000.0, 256);
            blocks (p, 4);
            check (plays && state (p) == loop::State::empty && p.instrument.engine.looper().capturedFrames() == 0,
                   "LP-13c the state taken while LOOP plays, restored into the instance that plays it: EMPTY, no frame held (control: it played until then)");
            p.loopParameter (kLoopSize).setValueNotifyingHost (0.95f);
            juce::MemoryBlock knob;
            p.getStateInformation (knob);
            check (! same (knob), "LP-13 control: a LOOP knob moved between the snapshots, (a) finds the difference");
        }
        {   // LE-08: the editor's markers are not saved. The state after an add and a move is byte for byte the state before them; a restore gives EMPTY
            WildbandProcessor p;
            configure (p);
            blocks (p, 2);
            press (p, kLoopCapture);
            blocks (p, 100);
            press (p, kLoopCapture);
            blocks (p, 2);
            juce::MemoryBlock before, after;
            p.getStateInformation (before);
            auto& engine = p.instrument.engine;
            const size_t frames = engine.looper().capturedFrames();
            engine.editLoop ({ loop::Edit::add, frames / 2, 0, engine.loopView.read().revision });
            blocks (p, 4);
            const size_t at = engine.looper().splices().count() == 2 ? engine.looper().splices().at (1)->start : 0;
            engine.editLoop ({ loop::Edit::move, at, frames / 3, engine.loopView.read().revision });
            blocks (p, 4);
            const bool edited = engine.looper().splices().count() == 2 && engine.looper().splices().at (1)->start == frames / 3;
            p.getStateInformation (after);
            WildbandProcessor q;
            q.setStateInformation (after.getData(), (int) after.getSize());
            q.prepareToPlay (48000.0, 256);
            blocks (q, 4);
            check (edited && after == before && state (q) == loop::State::empty && q.instrument.engine.looper().capturedFrames() == 0,
                   "LE-08 after an add and a move by the editor, the state is the one before them (" + juce::String ((int) after.getSize()) + " bytes), and a restore gives EMPTY");
        }
        {   // LI-08: each action learnable by a controller or a note, saved by its ID, restored and acting; LOOP's knobs too
            WildbandProcessor p;
            juce::MidiBuffer m;
            for (int a = 0; a < kNumLoopActions; ++a)
            {
                p.instrument.learnTarget = Instrument::kLoopActionTarget + a;
                m.clear();
                if (a == kLoopPlay) m.addEvent (juce::MidiMessage::noteOn (1, 72, (juce::uint8) 100), 0);
                else m.addEvent (juce::MidiMessage::controllerEvent (1, 60 + a, 10), 0);
                block (p, m);
            }
            p.instrument.learnTarget = Instrument::kLoopTarget + kLoopSize;
            m.clear();
            m.addEvent (juce::MidiMessage::controllerEvent (1, 70, 10), 0);
            block (p, m);
            pump (200);
            const auto x = xmlOf (p);
            const juce::String want = "c60=loop.capture c62=loop.mark c63=loop.next c64=loop.clear c65=loop.clear_markers c70=loop.size n72=loop.play";
            check (x->getStringAttribute ("midiTargets") == want && ! x->hasAttribute ("midiMap"),
                   "LI-08 MIDI learn on the six actions (PLAY by a note) and on SIZE: saved by their IDs, not in format 1 (midiTargets=\"" + x->getStringAttribute ("midiTargets") + "\")");
            WildbandProcessor q;
            restoreXml (q, *x);
            bool back = q.instrument.noteMap[72].load() == Instrument::kLoopActionTarget + kLoopPlay && q.instrument.ccMap[70].load() == Instrument::kLoopTarget + kLoopSize;
            for (int a = 0; a < kNumLoopActions; ++a) if (a != kLoopPlay) back = back && q.instrument.ccMap[(size_t) (60 + a)].load() == Instrument::kLoopActionTarget + a;
            check (back, "LI-08 they come back with the state");
            const auto before = koruptKnobs (q);
            blocks (q, 2);
            m.clear();
            m.addEvent (juce::MidiMessage::controllerEvent (1, 60, 0), 0);
            m.addEvent (juce::MidiMessage::controllerEvent (1, 60, 127), 1);
            m.addEvent (juce::MidiMessage::controllerEvent (1, 70, 127), 2);
            block (q, m);
            blocks (q, 2);
            pump (200);
            check (state (q) == loop::State::capturing && juce::exactlyEqual (q.instrument.loopKnobs[kLoopSize].load(), 1.0f) && juce::exactlyEqual (q.loopParameter (kLoopSize).get(), 1.0f) && koruptKnobs (q) == before,
                   "LI-08 a mapped CAPTURE captures; CC 70 at 127 moves SIZE to 1, its host parameter follows, and KORUPT's five are untouched (" + koruptKnobs (q) + ")");
            m.clear();
            m.addEvent (juce::MidiMessage::controllerEvent (1, 60, 0), 0);
            m.addEvent (juce::MidiMessage::controllerEvent (1, 60, 127), 1);
            block (q, m);
            blocks (q, 2);
            const bool plays = state (q) == loop::State::playing;
            m.clear();
            m.addEvent (juce::MidiMessage::noteOn (1, 72, (juce::uint8) 100), 0);
            block (q, m);
            blocks (q, 4);
            check (plays && state (q) == loop::State::stopped, "LI-08 a mapped CAPTURE ends the capture, which plays; the note mapped to PLAY stops it");
            WildbandProcessor r, blank;
            auto y = xmlOf (blank);
            y->setAttribute ("midiTargets", "n61=loop.level n62=loop.capture c63=loop.nothing c64=LOOP.MARK");
            restoreXml (r, *y);
            int others = 0;
            for (int n = 0; n < 128; ++n) others += r.instrument.ccMap[(size_t) n].load() >= 0 || (n != 62 && r.instrument.noteMap[(size_t) n].load() >= 0);
            check (r.instrument.noteMap[62].load() == Instrument::kLoopActionTarget + kLoopCapture && others == 0,
                   "LI-08 a note on a LOOP knob, an unknown loop.* name and another spelling are skipped; a note on CAPTURE is restored (" + juce::String (others) + " others)");
            // every target of before keeps its name and its number; LOOP's knobs, then its actions, follow
            int changed = Instrument::kLoopTarget != 32 || Instrument::kLoopActionTarget != 37 || Instrument::kMixerTarget != 43;      // P2: the mixer's twelve follow (43 since A74's CLEAR MARKERS: no saved state has a number of these, MT-1)
            for (int t = Instrument::kKoruptTarget; t < Instrument::kKoruptTarget + kNumKoruptParams; ++t) changed += WildbandProcessor::targetName (t) != koruptParamIds[t - Instrument::kKoruptTarget];
            for (int i = 0; i < kNumLoopParams; ++i) changed += WildbandProcessor::targetName (Instrument::kLoopTarget + i) != loopParamIds[i];
            for (int a = 0; a < kNumLoopActions; ++a) changed += WildbandProcessor::targetName (Instrument::kLoopActionTarget + a) != loopActionIds[a] || ! Instrument::isAction (Instrument::kLoopActionTarget + a);
            for (int i = 0; i < kNumLoopParams; ++i) changed += Instrument::isAction (Instrument::kLoopTarget + i);
            check (changed == 0, "LI-08 the 32 targets of before keep their numbers; LOOP's five knobs (32 to 36) and six actions (37 to 42, actions) follow as loop.* (" + juce::String (changed) + " changed)");
        }
    }
    // ---- the mixer (docs/p2/ROUTING.md, section 5; RT-11): its twelve host parameters, its state and its MIDI targets; LOOP's IN VOICE
    std::printf ("The mixer's parameters, state and MIDI targets; LOOP's IN VOICE\n");
    {
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        auto values = [] (WildbandProcessor& p) { juce::String s; for (int i = 0; i < kNumMixerParams; ++i) s << " " << juce::String (p.instrument.mixer[(size_t) i].load(), 3); return s; };
        auto hosted = [] (WildbandProcessor& p) { juce::String s; for (int i = 0; i < kNumMixerParams; ++i) s << " " << juce::String (p.mixerParameter (i).getValue(), 3); return s; };
        auto moved = [] (int i) { return i >= kMixMute1 ? (i % 2 == 0 ? 1.0f : 0.0f) : 0.05f + 0.1f * (float) i; };
        juce::String defaults, configured;
        for (int i = 0; i < kNumMixerParams; ++i) { defaults << " " << juce::String (mixerParamDefaults[i], 3); configured << " " << juce::String (moved (i), 3); }
        const int first = kNumParams + 1 + kNumSpaceParams + kNumKoruptParams + kNumLoopParams;
        {
            WildbandProcessor p;
            int wrong = 0;
            for (int i = 0; i < kNumMixerParams; ++i)
            {
                auto* q = dynamic_cast<juce::RangedAudioParameter*> (p.getParameters()[first + i]);
                const bool isBool = dynamic_cast<juce::AudioParameterBool*> (q) != nullptr;
                wrong += q == nullptr || q->getParameterID() != mixerParamIds[i] || q->getVersionHint() != 6 || q->getName (64) != juce::String ("MIXER ") + mixerParamNames[i]
                         || isBool != (i >= kMixMute1) || ! juce::exactlyEqual (q->getValue(), mixerParamDefaults[i]);
            }
            check (wrong == 0, "RT-11 the twelve after LOOP's five, in order: IDs mixer.*, version hint 6, named MIXER *, MUTE a switch, at their defaults (" + juce::String (wrong) + " wrong)");
            check (values (p) == defaults && hosted (p) == defaults && p.instrument.loopVoice.load() == 1, "RT-11 a new instance: the twelve at their defaults, IN VOICE on (" + values (p) + ")");
        }
        {
            WildbandProcessor p, q;
            for (int i = 0; i < kNumMixerParams; ++i) p.mixerParameter (i).setValueNotifyingHost (moved (i));
            p.setLoopVoice (false);
            const auto x = xmlOf (p);
            restoreXml (q, *x);
            check (values (q) == configured && hosted (q) == configured && q.instrument.loopVoice.load() == 0 && x->getStringAttribute ("loop.voice") == "0",
                   "RT-11 the twelve and IN VOICE off come back with the state, in the host's parameters too (" + values (q) + ")");
            const auto old = stateOf (3, { { "model", 1 } });      // as a build before the mixer writes it
            q.setStateInformation (old.getData(), (int) old.getSize());
            check (values (q) == defaults && hosted (q) == defaults && q.instrument.loopVoice.load() == 1, "RT-11 a state without them: their defaults, IN VOICE on (" + values (q) + ")");
            WildbandProcessor r, blank;
            auto y = xmlOf (blank);
            y->setAttribute ("mixer.level_1", -3.0);
            y->setAttribute ("mixer.pan_2", 5.0);
            y->setAttribute ("mixer.level_3", "nan");
            y->setAttribute ("mixer.mute_1", 0.4);
            y->setAttribute ("mixer.mute_2", 0.6);
            y->setAttribute ("loop.voice", "2");
            restoreXml (r, *y);
            bool inside = true;
            for (auto& v : r.instrument.mixer) inside = inside && std::isfinite (v.load()) && v.load() >= 0.0f && v.load() <= 1.0f;
            check (inside && juce::exactlyEqual (r.instrument.mixer[kMixLevel1].load(), 0.0f) && juce::exactlyEqual (r.instrument.mixer[kMixPan2].load(), 1.0f)
                       && juce::exactlyEqual (r.instrument.mixer[kMixMute1].load(), 0.0f) && juce::exactlyEqual (r.instrument.mixer[kMixMute2].load(), 1.0f) && r.instrument.loopVoice.load() == 1,
                   "RT-11 nonsense (level -3, pan 5, nan, MUTE 0.4 and 0.6, IN VOICE 2) restores inside 0..1, MUTE snapped, IN VOICE on (" + values (r) + ")");
        }
        {   // MIDI: LEVEL by a controller, MUTE by a controller (on from 64), saved by their IDs, restored and acting
            WildbandProcessor p;
            juce::MidiBuffer m;
            p.instrument.learnTarget = Instrument::kMixerTarget + kMixLevel2;
            m.addEvent (juce::MidiMessage::controllerEvent (1, 80, 10), 0);
            block (p, m);
            p.instrument.learnTarget = Instrument::kMixerTarget + kMixMute3;
            m.clear();
            m.addEvent (juce::MidiMessage::controllerEvent (1, 81, 10), 0);
            block (p, m);
            pump (200);
            const auto x = xmlOf (p);
            check (x->getStringAttribute ("midiTargets").contains ("c80=mixer.level_2") && x->getStringAttribute ("midiTargets").contains ("c81=mixer.mute_3"),
                   "RT-11 MIDI learn on a LEVEL and a MUTE: saved by their IDs (midiTargets=\"" + x->getStringAttribute ("midiTargets") + "\")");
            WildbandProcessor q;
            restoreXml (q, *x);
            m.clear();
            m.addEvent (juce::MidiMessage::controllerEvent (1, 80, 127), 0);
            m.addEvent (juce::MidiMessage::controllerEvent (1, 81, 64), 1);
            block (q, m);
            pump (200);
            const bool on = juce::exactlyEqual (q.instrument.mixer[kMixLevel2].load(), 1.0f) && juce::exactlyEqual (q.mixerParameter (kMixLevel2).getValue(), 1.0f)
                            && juce::exactlyEqual (q.instrument.mixer[kMixMute3].load(), 1.0f) && juce::exactlyEqual (q.mixerParameter (kMixMute3).getValue(), 1.0f);
            m.clear();
            m.addEvent (juce::MidiMessage::controllerEvent (1, 81, 63), 0);
            block (q, m);
            pump (200);
            check (on && juce::exactlyEqual (q.instrument.mixer[kMixMute3].load(), 0.0f), "RT-11 restored, CC 80 at 127 moves LEVEL 2 to 1 and its host parameter follows; CC 81 mutes from 64, unmutes below");
            int changed = Instrument::kMixerTarget + kNumMixerParams != 55;      // DRIFT's eight follow (A69); one further since A74's CLEAR MARKERS
            for (int i = 0; i < kNumMixerParams; ++i) changed += WildbandProcessor::targetName (Instrument::kMixerTarget + i) != mixerParamIds[i] || Instrument::isAction (Instrument::kMixerTarget + i);
            check (changed == 0, "RT-11 the mixer's twelve are MIDI targets 43 to 54, named mixer.*, not actions (" + juce::String (changed) + " changed)");
        }
        {   // GT-03 in the plug-in (A74; GD-4): a MUTE gate held high silences its channel, and its switch does not move: not the
            // control, the host parameter, nor the saved state; the switch by its controller meanwhile is kept as the user set it
            WildbandProcessor p;
            PatchState s;
            s.graph.connect (kLocalAudioOut, kMixerIn1); s.graph.connect (kMixerMixOut, kMasterAudioIn);
            const auto quiet = [&] (int n) { float peak = 0.0f; for (int b = 0; b < n; ++b) { juce::AudioBuffer<float> a (2, 256); juce::MidiBuffer none; p.processBlock (a, none); if (b >= n / 2) peak = std::max (peak, a.getMagnitude (0, 256)); } return peak; };
            p.prepareToPlay (48000.0, 256);
            p.driftParameter (kDriftARange).setValueNotifyingHost (0.0f);
            p.driftParameter (kDriftAOffset).setValueNotifyingHost (1.0f);      // A: a steady level near 1
            p.setPatch (HeldPatch { {}, s, true });
            pump (100);
            const float open = quiet (400);
            s.graph.connect (kDriftAOut, kMixerMute1In);
            p.setPatch (HeldPatch { {}, s, true });
            pump (100);
            const float shut = quiet (400), level = p.instrument.engine.output (kDriftAOut, 0);
            pump (200);
            const auto x = xmlOf (p);
            const bool still = juce::exactlyEqual (p.instrument.mixer[kMixMute1].load(), 0.0f) && juce::exactlyEqual (p.mixerParameter (kMixMute1).getValue(), 0.0f) && x->getDoubleAttribute ("mixer.mute_1", -1.0) == 0.0;
            p.instrument.learnTarget = Instrument::kMixerTarget + kMixMute1;
            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::controllerEvent (1, 82, 10), 0);
            block (p, m);
            m.clear();
            m.addEvent (juce::MidiMessage::controllerEvent (1, 82, 127), 0);
            block (p, m);
            pump (200);
            const bool on = juce::exactlyEqual (p.mixerParameter (kMixMute1).getValue(), 1.0f);
            WildbandProcessor q;
            restoreXml (q, *xmlOf (p));
            check (open > 0.01f && juce::exactlyEqual (shut, 0.0f) && level >= 0.5f && still && on && juce::exactlyEqual (q.instrument.mixer[kMixMute1].load(), 1.0f) && q.heldPatch().state.graph.contains (kDriftAOut, kMixerMute1In),
                   "GT-03 a MUTE gate held high (DRIFT A at " + juce::String (level, 2) + "): the channel silent (peak " + juce::String (open, 3) + " before), its switch, host parameter and saved value still off; "
                   "a controller then turns the switch on as ever; both restored, the gate's cable by its ID");
        }
    }
    // ---- TG-06, TG-10 (C6.2, C6.3, C6.6; A74): RADIO's NEXT and PREV inputs in the plug-in, RECEIVE off. DRIFT A's events,
    // SPEED full; the events the engine counted are read before the timer takes them. With RECEIVE on: PanicCheck.cpp
    std::printf ("RADIO's NEXT and PREV inputs\n");
    {
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto count = [&] (WildbandProcessor& p, int way, int least) { for (int b = 0; b < 6000 && p.instrument.engine.radioSteps[way].load() < least; ++b) { juce::MidiBuffer none; block (p, none); } return p.instrument.engine.radioSteps[way].load(); };
        for (const int way : { 1, 0 })
        {
            WildbandProcessor p;
            p.prepareToPlay (48000.0, 256);
            p.driftParameter (kDriftASpeed).setValueNotifyingHost (1.0f);
            PatchState s;
            s.graph.connect (kDriftATrigOut, way == 1 ? kRadioNextIn : kRadioPrevIn);
            p.setPatch (HeldPatch { {}, s, true });
            auto* tune = dynamic_cast<juce::AudioParameterFloat*> (p.getParameters()[kTune]);
            tune->setValueNotifyingHost (dialCentre (0, kNumStations));
            pump (100);
            const int connects = p.instrument.radio.connects.load(), asked = p.instrument.radio.request();
            const auto before = xmlOf (p);
            const int steps = count (p, way, 8);      // past the list's end
            const int other = p.instrument.engine.radioSteps[1 - way].load();
            pump (200);
            const int expected = ((way == 1 ? steps : -steps) % kNumStations + kNumStations) % kNumStations;
            auto after = xmlOf (p);
            const bool moved = after->getStringAttribute ("tune") != before->getStringAttribute ("tune");
            after->setAttribute ("tune", before->getStringAttribute ("tune"));
            check (steps == 8 && other == 0 && juce::exactlyEqual (tune->get(), dialCentre (expected, kNumStations)) && moved && after->isEquivalentTo (before.get(), true),
                   juce::String (way == 1 ? "TG-06 8 events into NEXT" : "TG-06 8 events into PREV") + " from station 1: TUNE at station " + juce::String (dial (tune->get(), kNumStations).station + 1) + " (" + juce::String (expected + 1)
                   + "), its centre, as a mapped control leaves it (PU-07), around the list's end; nothing else of the saved state changed");
            check (p.instrument.radio.connects.load() == connects && p.instrument.radio.request() == asked && ! p.receiving() && p.instrument.radio.state() == Radio::State::Idle,
                   "TG-10 and the radio is not asked: RECEIVE stays off, no request, no connection");
            // an event counted before a restore moves nothing after it
            juce::MemoryBlock saved;
            tune->setValueNotifyingHost (dialCentre (3, kNumStations));
            pump (100);
            p.getStateInformation (saved);
            const int pending = count (p, way, 1);
            p.setStateInformation (saved.getData(), (int) saved.getSize());
            pump (100);
            check (pending == 1 && dial (tune->get(), kNumStations).station == 3, "TG-06 an event counted just before a restore does not move the restored TUNE (station " + juce::String (dial (tune->get(), kNumStations).station + 1) + ", saved at 4)");
        }
    }
    // ---- DQ-13 (C3.2, C3.8, D6; A68): DRIFT A's and B's eight knobs, host parameters after the mixer's; their seeds, saved;
    // a restore restarts each generator from its seed. Nothing else does
    std::printf ("DQ-13 DRIFT's parameters, seeds and state (A68)\n");
    {
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        auto values = [] (WildbandProcessor& p) { juce::String s; for (int i = 0; i < kNumDriftParams; ++i) s << " " << juce::String (p.instrument.driftKnobs[(size_t) i].load(), 3); return s; };
        auto hosted = [] (WildbandProcessor& p) { juce::String s; for (int i = 0; i < kNumDriftParams; ++i) s << " " << juce::String (p.driftParameter (i).get(), 3); return s; };
        auto moved = [] (int i) { return i % 4 == 3 ? (i < 4 ? -0.6f : 0.3f) : 0.1f + 0.1f * (float) i; };
        auto block = [] (WildbandProcessor& p) { if (p.instrument.sampleRate.load() <= 0) p.prepareToPlay (48000.0, 256); juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer m; p.processBlock (b, m); };
        juce::String defaults, configured;
        for (int i = 0; i < kNumDriftParams; ++i) { defaults << " " << juce::String (driftParamDefaults[i], 3); configured << " " << juce::String (moved (i), 3); }
        const int first = kNumParams + 1 + kNumSpaceParams + kNumKoruptParams + kNumLoopParams + kNumMixerParams;
        {
            WildbandProcessor p;
            int wrong = p.getParameters().size() != first + kNumDriftParams;
            for (int i = 0; i < kNumDriftParams && wrong == 0; ++i)
            {
                auto* q = dynamic_cast<juce::AudioParameterFloat*> (p.getParameters()[first + i]);
                wrong += q == nullptr || q->getParameterID() != driftParamIds[i] || q->getVersionHint() != 7 || q->getName (64) != juce::String ("DRIFT ") + driftParamNames[i]
                         || ! juce::exactlyEqual (q->range.start, driftParamMin (i)) || ! juce::exactlyEqual (q->range.end, 1.0f) || ! juce::exactlyEqual (q->get(), driftParamDefaults[i]);
            }
            check (wrong == 0, "DQ-13 the eight after the mixer's twelve, in order, last: IDs drift_a.* and drift_b.*, version hint 7, named DRIFT A SPEED and so on, MIX -1 to +1 and the others 0 to 1, "
                               "at the original's defaults (" + juce::String (wrong) + " wrong)");
            check (values (p) == defaults && hosted (p) == defaults && juce::exactlyEqual (p.instrument.driftSeed[0].load(), drift::kSeedA) && juce::exactlyEqual (p.instrument.driftSeed[1].load(), drift::kSeedB),
                   "DQ-13 a new instance: the eight at their defaults, seeds A and B (" + values (p) + ")");
        }
        {
            WildbandProcessor p, q;
            for (int i = 0; i < kNumDriftParams; ++i) p.driftParameter (i).setValueNotifyingHost (p.driftParameter (i).convertTo0to1 (moved (i)));
            block (p);
            auto x = xmlOf (p);
            const bool written = std::abs (x->getDoubleAttribute ("drift_a.seed", -1.0) - drift::kSeedA) < 1.0e-6 && std::abs (x->getDoubleAttribute ("drift_b.seed", -1.0) - drift::kSeedB) < 1.0e-6;
            x->setAttribute ("drift_a.seed", 0.25);
            x->setAttribute ("drift_b.seed", 0.625);
            restoreXml (q, *x);
            const auto y = xmlOf (q);
            check (written && values (q) == configured && hosted (q) == configured && juce::exactlyEqual (q.instrument.driftSeed[0].load(), 0.25f) && juce::exactlyEqual (q.instrument.driftSeed[1].load(), 0.625f)
                       && std::abs (y->getDoubleAttribute ("drift_a.seed") - 0.25) < 1.0e-9 && std::abs (y->getDoubleAttribute ("drift_b.seed") - 0.625) < 1.0e-9,
                   "DQ-13 the eight and both seeds are saved (drift_a.seed, drift_b.seed) and come back with the state, in the host's parameters too, and are saved again (" + values (q) + ")");
            {   // OD-21 (A72): any float seed (a reseed makes them so) comes back bit for bit, and is saved again so
                WildbandProcessor r, t;
                r.instrument.driftSeed[0] = std::nextafter (0.3f, 1.0f);
                r.instrument.driftSeed[1] = std::nextafter (0.9921875f, 0.0f);
                restoreXml (t, *xmlOf (r));
                const auto z = xmlOf (t);
                check (juce::exactlyEqual (t.instrument.driftSeed[0].load(), std::nextafter (0.3f, 1.0f)) && juce::exactlyEqual (t.instrument.driftSeed[1].load(), std::nextafter (0.9921875f, 0.0f))
                           && z->getStringAttribute ("drift_a.seed") == xmlOf (r)->getStringAttribute ("drift_a.seed"),
                       "OD-21 DRIFT's seeds at any float come back from the state bit for bit (" + z->getStringAttribute ("drift_a.seed") + ", " + z->getStringAttribute ("drift_b.seed") + ") and are saved again the same");
            }
            // the restore restarts both generators from those seeds: after one block (16 control intervals), A and B are fresh
            // generators' from 0.25 and 0.625 with the knobs restored; restored a second time, the same again (C3.8)
            auto fresh = [&] (int g, float seed)
            {
                drift::Generator d (seed);
                drift::Controls k { moved (4 * g), moved (4 * g + 1), moved (4 * g + 2), moved (4 * g + 3) };
                for (int i = 0; i < 16; ++i) d.process (k, 0.0f, false, 3000.0f);
                return d.out;
            };
            auto outs = [] (WildbandProcessor& w) { return std::make_pair (w.instrument.engine.output (kDriftAOut, 0), w.instrument.engine.output (kDriftBOut, 0)); };
            block (q);
            const auto once = outs (q);
            for (int i = 0; i < 40; ++i) block (q);
            const auto later = outs (q);
            restoreXml (q, *x);
            block (q);
            const auto again = outs (q);
            check (juce::exactlyEqual (once.first, fresh (0, 0.25f)) && juce::exactlyEqual (once.second, fresh (1, 0.625f)) && once != later && again == once,
                   "DQ-13 a restore restarts A and B from the seeds it gives (C3.8, D6): one block on, they are fresh generators' from 0.25 and 0.625 (" + juce::String (once.first, 4) + ", "
                   + juce::String (once.second, 4) + "); 40 blocks later they have moved on; restored again, the same values come back");
            q.instrument.panic = true;
            block (q);
            const auto afterPanic = outs (q);
            WildbandProcessor r;
            restoreXml (r, *x);
            for (int i = 0; i < 2; ++i) block (r);
            check (afterPanic == outs (r), "DQ-13 PANIC restarts nothing: the block after it, A and B are where a restored instance without PANIC is (C3.9)");
            const auto old = stateOf (3, { { "model", 1 } });      // as a build before DRIFT writes it
            q.setStateInformation (old.getData(), (int) old.getSize());
            check (values (q) == defaults && hosted (q) == defaults && juce::exactlyEqual (q.instrument.driftSeed[0].load(), drift::kSeedA) && juce::exactlyEqual (q.instrument.driftSeed[1].load(), drift::kSeedB),
                   "DQ-13 a state without them (saved before DRIFT): the eight at their defaults, seeds A and B (" + values (q) + ")");
            WildbandProcessor n, blank;
            auto z = xmlOf (blank);
            z->setAttribute ("drift_a.speed", 7.0);
            z->setAttribute ("drift_a.mix", -9.0);
            z->setAttribute ("drift_b.range", "nan");
            z->setAttribute ("drift_a.seed", "nan");
            z->setAttribute ("drift_b.seed", 3.5);
            restoreXml (n, *z);
            check (juce::exactlyEqual (n.instrument.driftKnobs[kDriftASpeed].load(), 1.0f) && juce::exactlyEqual (n.instrument.driftKnobs[kDriftAMix].load(), -1.0f)
                       && juce::exactlyEqual (n.instrument.driftKnobs[kDriftBRange].load(), driftParamDefaults[kDriftBRange])
                       && juce::exactlyEqual (n.instrument.driftSeed[0].load(), drift::kSeedA) && juce::exactlyEqual (n.instrument.driftSeed[1].load(), drift::kSeedB),
                   "DQ-13 nonsense (SPEED 7, MIX -9, RANGE nan, seeds nan and 3.5) restores inside each range, nan at its default, a seed outside 0 .. 1 at its default (" + values (n) + ")");
        }
        {   // A67's review, 3, in the plug-in: HOLD OUT sampled from DRIFT A at its events keeps its value through NEW, CLEAR,
            // "WILDBAND" (their cables gone) and PANIC; a restore makes it 0 (C4.3, C4.6)
            WildbandProcessor p;
            auto hold = [&p] { return p.instrument.engine.output (kShHoldOut, 0); };
            PatchState s = playedOf (factoryPatch (Factory::New));
            s.graph.connect (kDriftATrigOut, kShTriggerIn);
            s.graph.connect (kDriftAOut, kShSignalIn);
            p.setPatch (HeldPatch { {}, s, true });
            p.driftParameter (kDriftASpeed).setValueNotifyingHost (1.0f);      // 6 Hz: a segment every 167 ms
            int n = 0;
            while (n < 400 && juce::exactlyEqual (hold(), 0.0f)) { block (p); ++n; }
            for (int i = 0; i < 4; ++i) block (p);
            const float held = hold();
            juce::String path;
            bool kept = ! juce::exactlyEqual (held, 0.0f);
            for (const auto f : { Factory::New, Factory::Clear, Factory::Wildband })
            {
                p.load (f);
                for (int i = 0; i < 40; ++i) block (p);
                kept = kept && juce::exactlyEqual (hold(), held);
                path << " " << juce::String (hold(), 4);
            }
            p.instrument.panic = true;
            for (int i = 0; i < 40; ++i) block (p);
            kept = kept && juce::exactlyEqual (hold(), held);
            auto x = xmlOf (p);
            restoreXml (p, *x);
            block (p);
            check (kept && juce::exactlyEqual (hold(), 0.0f), "A67's review, 3, in the plug-in: HOLD OUT, sampled from DRIFT A (" + juce::String (held, 4) + "), is kept through NEW, CLEAR, \"WILDBAND\" and PANIC ("
                   + path.trim() + "), and a restore makes it 0 (" + juce::String (hold(), 4) + ")");
        }
    }
    // ---- DQ-18 (the owner, A68's review; A69): DRIFT's eight are MIDI targets, after the mixer's, saved by their IDs; a
    // controller sweeps each over its range (MIX -1 .. +1), and the host parameter follows
    std::printf ("DQ-18 DRIFT's eight as MIDI targets (A69)\n");
    {
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        int changed = Instrument::kDriftTarget != 55 || Instrument::kModelTarget != 63;      // A72 appends after them (one further since A74, as above)
        for (int i = 0; i < kNumDriftParams; ++i) changed += WildbandProcessor::targetName (Instrument::kDriftTarget + i) != driftParamIds[i] || Instrument::isAction (Instrument::kDriftTarget + i);
        for (int t = 0; t < Instrument::kDriftTarget; ++t) changed += WildbandProcessor::targetName (t).startsWith ("drift_");
        check (changed == 0, "DQ-18 DRIFT's eight are MIDI targets 55 to 62, after the mixer's, named drift_a.* and drift_b.*, not actions; no target before has their names (" + juce::String (changed) + " changed)");
        WildbandProcessor p;
        juce::MidiBuffer m;
        p.instrument.learnTarget = Instrument::kDriftTarget + kDriftAMix;
        m.addEvent (juce::MidiMessage::controllerEvent (1, 82, 10), 0);
        block (p, m);
        p.instrument.learnTarget = Instrument::kDriftTarget + kDriftBSpeed;
        m.clear();
        m.addEvent (juce::MidiMessage::controllerEvent (1, 83, 10), 0);
        block (p, m);
        pump (200);
        const auto x = xmlOf (p);
        const juce::String targets = x->getStringAttribute ("midiTargets");
        WildbandProcessor q;
        restoreXml (q, *x);
        auto sendCc = [&] (int cc, int value) { juce::MidiBuffer n; n.addEvent (juce::MidiMessage::controllerEvent (1, cc, value), 0); block (q, n); pump (200); block (q, juce::MidiBuffer {}); };
        juce::String path;
        bool swept = true;
        for (const int v : { 0, 127, 64 })
        {
            sendCc (82, v);
            sendCc (83, v);
            const float mix = q.instrument.driftKnobs[kDriftAMix].load(), speed = q.instrument.driftKnobs[kDriftBSpeed].load();
            const float wantMix = -1.0f + 2.0f * (float) v / 127.0f, wantSpeed = (float) v / 127.0f;
            swept = swept && std::abs (mix - wantMix) < 1.0e-5f && std::abs (speed - wantSpeed) < 1.0e-5f
                    && std::abs (q.driftParameter (kDriftAMix).get() - mix) < 1.0e-4f && std::abs (q.driftParameter (kDriftBSpeed).get() - speed) < 1.0e-4f;
            path << " " << v << ": MIX " << juce::String (mix, 3) << " (host " << juce::String (q.driftParameter (kDriftAMix).get(), 3) << "), SPEED " << juce::String (speed, 3)
                 << " (host " << juce::String (q.driftParameter (kDriftBSpeed).get(), 3) << ");";
        }
        check (targets.contains ("c82=drift_a.mix") && targets.contains ("c83=drift_b.speed") && swept,
               "DQ-18 MIDI learn on A MIX and B SPEED: saved by their IDs (midiTargets=\"" + targets + "\"); restored, CC 82 sweeps MIX -1 .. +1 and CC 83 SPEED 0 .. 1, "
               "each host parameter following, and not undone by the next block:" + path);
        // the block straight after the controller's, before the message thread has passed its value to the host parameter:
        // the instrument keeps the controller's value (the processor takes a host parameter only when it has moved, as the mixer's)
        WildbandProcessor r;
        restoreXml (r, *x);
        block (r, juce::MidiBuffer {});
        pump (200);
        juce::MidiBuffer n;
        n.addEvent (juce::MidiMessage::controllerEvent (1, 82, 127), 0);
        block (r, n);
        const float moved = r.instrument.driftKnobs[kDriftAMix].load();
        block (r, juce::MidiBuffer {});
        const float kept = r.instrument.driftKnobs[kDriftAMix].load();
        check (juce::exactlyEqual (moved, 1.0f) && juce::exactlyEqual (kept, 1.0f),
               "DQ-18 CC 82 at 127 moves A MIX to +1, and the next block, before the host parameter has followed, keeps it there (" + juce::String (moved, 3) + ", then " + juce::String (kept, 3) + ")");
    }
    // ---- MD-32 (A72, step 6; OD-12, OD-15, OD-20, OD-23): six MIDI targets appended after DRIFT's eight, saved by name; MODEL
    // in thirds, its host parameter following; ROOM's CLEAR an action (a note learns it); OVERDUB on from 64; the patch's three
    // settings written into the patch by the processor's timer, in order, PANIC or not
    std::printf ("MD-32 A72's six MIDI targets (step 6)\n");
    {
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        const char* const want[] = { "model", "space.clear", "loop.overdub", "dissolve.wet", "dissolve_b.wet", "voice_wet.level" };
        int changed = Instrument::kModelTarget != 63 || Instrument::kNumTargets != 69 || Instrument::kDriftTarget != 55;
        for (int i = 0; i < 6; ++i) changed += WildbandProcessor::targetName (Instrument::kModelTarget + i) != want[i] || Instrument::isAction (Instrument::kModelTarget + i) != (i == 1);
        for (int i = 0; i < kNumDriftParams; ++i) changed += WildbandProcessor::targetName (Instrument::kDriftTarget + i) != driftParamIds[i];
        for (int t = 0; t < Instrument::kNumTargets; ++t) for (int u = t + 1; u < Instrument::kNumTargets; ++u) changed += WildbandProcessor::targetName (t) == WildbandProcessor::targetName (u);
        check (changed == 0, "MD-32 the six are MIDI targets 63 to 68, after DRIFT's (55 to 62), named model, space.clear, loop.overdub, dissolve.wet, "
                             "dissolve_b.wet and voice_wet.level; only space.clear is an action; no two targets share a name (" + juce::String (changed) + " wrong)");
        WildbandProcessor p;
        auto learnOn = [&] (WildbandProcessor& x, int target, const juce::MidiMessage& m) { x.instrument.learnTarget = target; juce::MidiBuffer b; b.addEvent (m, 0); block (x, b); };
        learnOn (p, Instrument::kModelTarget, juce::MidiMessage::controllerEvent (1, 84, 10));
        learnOn (p, Instrument::kOverdubTarget, juce::MidiMessage::controllerEvent (1, 85, 10));
        learnOn (p, Instrument::kPatchTarget, juce::MidiMessage::controllerEvent (1, 86, 10));
        learnOn (p, Instrument::kPatchTarget + 2, juce::MidiMessage::controllerEvent (1, 87, 10));
        learnOn (p, Instrument::kSpaceClearTarget, juce::MidiMessage::noteOn (1, 61, (juce::uint8) 100));
        pump (200);
        const auto x = xmlOf (p);
        const juce::String targets = x->getStringAttribute ("midiTargets");
        WildbandProcessor q;
        restoreXml (q, *x);
        pump (200);
        auto send = [&] (const juce::MidiMessage& m) { juce::MidiBuffer n; n.addEvent (m, 0); block (q, n); };
        auto settle = [&] { pump (200); block (q, juce::MidiBuffer {}); };
        juce::String path;
        bool models = true;
        for (const auto& [v, m] : { std::pair<int, int> { 0, 0 }, { 42, 0 }, { 43, 1 }, { 85, 1 }, { 86, 2 }, { 127, 2 }, { 0, 0 } })
        {
            send (juce::MidiMessage::controllerEvent (1, 84, v));
            settle();
            models = models && q.instrument.model.load() == m && q.modelParameter().getIndex() == m;
            path << " " << v << ": " << q.instrument.model.load() << " (host " << q.modelParameter().getIndex() << ");";
        }
        check (targets.contains ("c84=model") && targets.contains ("c85=loop.overdub") && targets.contains ("c86=dissolve.wet") && targets.contains ("c87=voice_wet.level")
               && targets.contains ("n61=space.clear") && models,
               "MD-32 LEARN on MODEL, OVERDUB, DISSOLVE A WET, VOICE WET LEVEL and (by a note) ROOM's CLEAR: saved by name (midiTargets=\"" + targets + "\"); restored, CC 84 "
               "picks MODEL in thirds, its host parameter following:" + path);
        send (juce::MidiMessage::controllerEvent (1, 84, 127));
        const int moved = q.instrument.model.load();
        block (q, juce::MidiBuffer {});
        const int kept = q.instrument.model.load();
        check (moved == 2 && kept == 2, "MD-32 CC 84 at 127 sets MODEL 3, and the next block, before its host parameter has followed, keeps it (" + juce::String (moved) + ", then " + juce::String (kept) + ")");
        send (juce::MidiMessage::controllerEvent (1, 85, 64));
        const int on = q.instrument.loopOverdub.load();
        send (juce::MidiMessage::controllerEvent (1, 85, 63));
        const int off = q.instrument.loopOverdub.load();
        const int clears = q.instrument.spaceClear.load();
        send (juce::MidiMessage::noteOn (1, 61, (juce::uint8) 100));
        const int pressed = q.instrument.spaceClear.load() - clears;
        check (on == 1 && off == 0 && pressed == 1, "MD-32 CC 85 at 64 turns OVERDUB on and at 63 off (" + juce::String (on) + ", " + juce::String (off) + "); note 61 presses ROOM's CLEAR once ("
                                                    + juce::String (pressed) + ")");
        const float wetB = playedOf (q.heldPatch()).wetB;
        send (juce::MidiMessage::controllerEvent (1, 86, 127));
        send (juce::MidiMessage::controllerEvent (1, 87, 64));
        settle();
        const PatchState s = playedOf (q.heldPatch());
        const float wantLevel = 4.0f * 64.0f / 127.0f;
        check (juce::exactlyEqual (s.wetA, 1.0f) && std::abs (s.voiceLevel - wantLevel) < 1.0e-6f && juce::exactlyEqual (s.wetB, wetB) && q.heldPatch().isExplicit,
               "MD-32 CC 86 at 127 sets DISSOLVE A's WET to 1 and CC 87 at 64 VOICE WET's LEVEL to " + juce::String (wantLevel, 4) + " (its 0 .. 4) in the patch played, now held explicit ("
               + juce::String (s.wetA, 4) + ", " + juce::String (s.voiceLevel, 4) + "; B's WET untouched)");
        // a setting, as a knob is: PANIC holds the sources and resets no setting, so a move made before it is written, in order
        send (juce::MidiMessage::controllerEvent (1, 86, 0));
        send (juce::MidiMessage::controllerEvent (1, 120, 0));
        settle();
        const float after = playedOf (q.heldPatch()).wetA;
        check (juce::exactlyEqual (after, 0.0f), "MD-32 a move of DISSOLVE A's WET to 0, then PANIC (CC 120) before the timer: the move is still written, as a knob's is (" + juce::String (after, 4) + ")");
    }
    // ---- MD-39 (A72, step 6; D20, OD-21): a seed RESEED changed is the one the state saves, and a restore wins over a reseed
    std::printf ("MD-39 DRIFT's reseeded seeds, saved (A72, step 6)\n");
    {
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        auto bits = [] (float a, float b) { return std::bit_cast<uint32_t> (a) == std::bit_cast<uint32_t> (b); };
        {   // the exchange alone: written when nothing else wrote; not while a restore's restart waits; not over a restore's seed
            std::array<std::atomic<float>, 2> saved { 0.1f, 0.2f };
            std::atomic<bool> waiting { false };
            Instrument::keepReseeds (saved, { 0.1f, 0.2f }, { 0.7f, 0.2f }, waiting);
            const bool written = bits (saved[0].load(), 0.7f) && bits (saved[1].load(), 0.2f);
            waiting = true;
            Instrument::keepReseeds (saved, { 0.7f, 0.2f }, { 0.3f, 0.2f }, waiting);
            const bool held = bits (saved[0].load(), 0.7f);
            waiting = false;
            saved[0] = 0.25f;      // a restore wrote it during the callback, its restart not yet asked for
            Instrument::keepReseeds (saved, { 0.7f, 0.2f }, { 0.3f, 0.2f }, waiting);
            check (written && held && bits (saved[0].load(), 0.25f), "MD-39 a seed RESEED changed is written to the saved seed; not while a restore's restart waits; not over a seed a restore wrote");
        }
        // a processor with A's event cabled into A's RESEED, SPEED high: three seconds reseed A; the state holds the engine's seed, bit for bit
        WildbandProcessor p;
        p.edit ([] (PatchState& s) { s.graph.connect (kDriftATrigOut, kDriftAReseedIn); });
        p.driftParameter (kDriftASpeed).setValueNotifyingHost (p.driftParameter (kDriftASpeed).convertTo0to1 (0.9f));
        for (int b = 0; b < 3 * 48000 / 256; ++b) block (p, juce::MidiBuffer {});
        const float engineSeed = p.instrument.engine.driftSeed (0), savedSeed = p.instrument.driftSeed[0].load();
        const auto x = xmlOf (p);
        WildbandProcessor q;
        restoreXml (q, *x);
        block (q, juce::MidiBuffer {});
        const bool round = bits (q.instrument.driftSeed[0].load(), engineSeed) && bits (q.instrument.engine.driftSeed (0), engineSeed);
        check (! bits (engineSeed, drift::kSeedA) && bits (savedSeed, engineSeed) && bits (p.instrument.driftSeed[1].load(), drift::kSeedB) && round,
               "MD-39 A's event into its RESEED, 3 s: the saved seed is the engine's (" + juce::String (savedSeed, 9) + ", not " + juce::String (drift::kSeedA, 6) + "), B's untouched; restored, both bit for bit");
        // a restore over a reseeding instance: the restore's seeds stand, and A restarts from them
        x->setAttribute ("drift_a.seed", 0.25);
        x->setAttribute ("drift_b.seed", 0.625);
        restoreXml (p, *x);
        block (p, juce::MidiBuffer {});
        check (bits (p.instrument.driftSeed[0].load(), 0.25f) && bits (p.instrument.engine.driftSeed (0), 0.25f) && bits (p.instrument.driftSeed[1].load(), 0.625f),
               "MD-39 a restore into an instance that was reseeding: its seeds stand (" + juce::String (p.instrument.driftSeed[0].load(), 6) + ", " + juce::String (p.instrument.driftSeed[1].load(), 6)
               + ") and the next block restarts A from 0.25");
    }
    // ---- RT-20e (docs/p2/ROUTING.md, section 12, S1 and S3): disconnected normals and KORUPT's IN VOICE in the plug-in's state
    std::printf ("RT-20e normals and KORUPT's IN VOICE in the plug-in's state (A42)\n");
    {
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        Legacy g { legacyDefault() };      // A51: the shell's older patch, its gestures a mask (Migrate.h)
        g.cables.connect (kLocalAudioOut, kMixerIn2);
        g.normalsOff = maskBit (kMixerIn1 - kFirstInput) | maskBit (kDelayAudioIn - kFirstInput);
        WildbandProcessor p, q;
        p.setPatch (g);
        p.setKoruptVoice (false);
        pump (50);
        const auto x = xmlOf (p);
        restoreXml (q, *x);
        pump (50);
        check (x != nullptr && x->getStringAttribute ("patch").contains ("off|mixer.in_1") && x->getStringAttribute ("patch").contains ("off|space.delay_in")
                   && ! q.normalConnected (kMixerIn1) && ! q.normalConnected (kDelayAudioIn) && q.normalConnected (kReverbAudioIn)
                   && juce::String (savePatch (q.patch(), true)) == juce::String (savePatch (g.cables, true)) && samePlan (q, g)
                   && q.instrument.koruptVoice.load() == 0 && x->getStringAttribute ("korupt.voice") == "0",
               "RT-20e channel 1's and DELAY's normals disconnected and KORUPT's IN VOICE off come back with the state, the plan the engine plays included (patch=\""
                   + (x != nullptr ? x->getStringAttribute ("patch") : juce::String()) + "\")");
        WildbandProcessor r, blank;
        const auto old = stateOf (3, { { "model", 1 } });      // as a build before A42 writes it
        r.setStateInformation (old.getData(), (int) old.getSize());
        auto y = xmlOf (blank);
        y->setAttribute ("korupt.voice", "2");
        WildbandProcessor s;
        restoreXml (s, *y);
        bool every = true;
        for (int in = kFirstInput; in < kNumPorts; ++in) every = every && r.normalConnected (in);
        check (every && r.instrument.koruptVoice.load() == 1 && s.instrument.koruptVoice.load() == 1,
               "RT-20e a state from before A42: every normal connected, KORUPT in the voice; IN VOICE \"2\" reads on");
    }

    // ---- RT-24j (docs/p2/ROUTING.md, section 13.3, A45): a cable into MASTER IN and, apart, its normal disconnected, in the
    // plug-in's state. By its ID, so that it compiles, and fails, before the port exists
    std::printf ("RT-24j MASTER IN in the plug-in's state (A45)\n");
    {
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        const int kMaster = findPort ("master.audio_in");
        Legacy cabled { legacyDefault() }, off { legacyDefault() };      // A51: the shell's older patch, its gestures a mask
        off.normalsOff = maskBit (kMaster - kFirstInput);
        const bool made = cabled.cables.connect (kReverbAudioOut, kMaster) == ConnectError::None && hadNormal (kMaster);
        int back = 0;
        juce::String saved;
        for (const auto* g : { &cabled, &off })
        {
            WildbandProcessor p, q;
            p.setPatch (*g);
            pump (50);
            const auto x = xmlOf (p);
            if (x == nullptr) continue;
            restoreXml (q, *x);
            pump (50);
            const bool normals = q.instrument.cables.read().legacy.normalsOff == g->normalsOff;      // A51: the engine is handed the gestures
            back += juce::String (savePatch (q.patch(), true)) == juce::String (savePatch (g->cables, true)) && samePlan (q, *g) && normals;
            saved += (saved.isEmpty() ? "" : " / ") + x->getStringAttribute ("patch");
        }
        check (made && back == 2 && saved.contains ("space.reverb_out|master.audio_in") && saved.contains ("off|master.audio_in"),
               "RT-24j a cable from REVERB OUT into MASTER IN and, apart, its normal disconnected come back with the plug-in's state, the plan the engine plays included ("
                   + juce::String (back) + " of 2; patch=\"" + saved + "\")");
    }

    // ---- RT-10 (docs/p2/ROUTING.md): every demo patch, as its fixture says, saved and restored in the plug-in
    std::printf ("RT-10 the demo patches in the plug-in's state\n");
    {
        int exact = 0, plays = 0;
        juce::String which, heardAs;
        for (int n = 1; n <= wildband::kNumDemoPatches; ++n)
        {
            const auto d = loadDemoPatch (WILDBAND_FIXTURES "/patches", n);
            WildbandProcessor p, q;
            p.setPatch (d.legacy);
            for (int i = 0; i < kNumMixerParams; ++i) p.mixerParameter (i).setValueNotifyingHost (d.mx[(size_t) i]);
            p.setLoopVoice (d.legacy.loopVoice != 0);
            p.setKorupt (d.korupt != 0);
            p.setKoruptVoice (d.legacy.koruptVoice != 0);
            pump (50);
            juce::MemoryBlock a, b;
            p.getStateInformation (a);
            q.setStateInformation (a.getData(), (int) a.getSize());
            pump (50);
            q.getStateInformation (b);
            bool same = d.ok && a == b && juce::String (savePatch (q.patch(), true)) == juce::String (savePatch (d.legacy.cables, true)) && samePlan (q, { d.legacy.cables, d.legacy.normalsOff }) && q.instrument.loopVoice.load() == d.legacy.loopVoice
                        && q.instrument.koruptOn.load() == d.korupt && q.instrument.koruptVoice.load() == d.legacy.koruptVoice;
            for (int i = 0; i < kNumMixerParams; ++i) same = same && juce::exactlyEqual (q.instrument.mixer[(size_t) i].load(), d.mx[(size_t) i]) && juce::exactlyEqual (q.mixerParameter (i).getValue(), d.mx[(size_t) i]);
            exact += same;
            if (! same) which << " " << d.name;
            // RT-15: the restored instance plays it, the test input in the radio's place; LOOP captures 1 s from 0.25 s, then plays
            q.prepareToPlay (48000.0, 256);
            float peak = 0, seen[kNumChannels] = {};
            for (int bl = 0; bl < 563; ++bl)
            {
                if (bl == 47 || bl == 234) q.instrument.loopActions[kLoopCapture].fetch_add (1);
                juce::AudioBuffer<float> buf (2, 256);
                buf.clear();
                juce::MidiBuffer none;
                q.processBlock (buf, none);
                peak = std::max (peak, buf.getMagnitude (0, 256));
                if (bl > 375) for (int ch = 0; ch < kNumChannels; ++ch) seen[ch] = std::max (seen[ch], q.instrument.engine.meterChannel[(size_t) ch].load());
            }
            std::string why;
            plays += playsAsPatched (d, peak, seen, why);
            heardAs << " " << juce::String (why);
        }
        check (exact == wildband::kNumDemoPatches, "RT-10 the " + juce::String (wildband::kNumDemoPatches) + " demo patches (cables, mixer, IN VOICE) saved and restored: the patch the engine plays, the mixer, its host parameters and the state's bytes exactly as saved ("
                            + juce::String (exact) + " of " + juce::String (wildband::kNumDemoPatches) + which + ")");
        check (plays == wildband::kNumDemoPatches, "RT-15 the " + juce::String (wildband::kNumDemoPatches) + " demo patches, restored from their states, play in the plug-in (the test input in the radio's place, LOOP captured and playing): sound, and the mixer's meters read where the patch sends sound to an unmuted channel and nothing elsewhere ("
                            + juce::String (plays) + " of " + juce::String (wildband::kNumDemoPatches) + ";" + heardAs + ")");
    }

    // ---- RT-41 (docs/p2/ROUTING.md, section 16.1; EXPLICIT-PATCHING.md, sections 5 and 9.3), the plug-in's part: new to new
    // exactly, the older form written beside it. The sealed builds opening it: tools/PluginCheck.cpp
    std::printf ("RT-41 the explicit patch in the plug-in's state (A51)\n");
    {
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        PatchState odd = newPatch();
        odd.graph.connect (kRadioLevelOut, kResDampIn, 0.123456789f);
        odd.dissolveA = 1; odd.reference = 0; odd.wetA = 0.37f; odd.wetB = 1.0f / 3.0f; odd.voiceLevel = 1.39f; odd.spaceOn = { 1, 0, 1 };
        const std::pair<const char*, HeldPatch> held[] = { { "Clear", { {}, PatchState {}, true } }, { "New", { {}, newPatch(), true } },
                                                           { "one off every grid", { {}, odd, true } },
                                                           { "\"WILDBAND\"", { Legacy { legacyDefault(), 0, Controls::kPlayedDissolve } } } };
        const juce::String silentText (saveLegacy (silentLegacy().cables, silentLegacy().normalsOff, true));
        for (const auto& [name, h] : held)
        {
            WildbandProcessor p, q, r;
            p.setPatch (h);
            pump (50);
            const auto x = xmlOf (p);
            if (x == nullptr) { check (false, juce::String ("RT-41 ") + name + ": the state reads"); continue; }
            restoreXml (q, *x);
            pump (50);
            const auto y = xmlOf (q);
            const HeldPatch back = q.heldPatch();
            const juce::String older = h.isExplicit ? silentText : juce::String (saveLegacy (h.legacy.cables, h.legacy.normalsOff, true));
            check (back.isExplicit == h.isExplicit && samePatch (playedOf (back), playedOf (h)) && y != nullptr && y->isEquivalentTo (x.get(), false)
                       && x->getStringAttribute ("patch") == older && x->hasAttribute ("explicitPatch"),
                   juce::String ("RT-41 ") + name + " saved and restored in the plug-in: the patch the engine plays exactly, the state re-saved the same; "
                       + (h.isExplicit ? "its older form the silent one" : "its older form its own") + " (patch=\"" + x->getStringAttribute ("patch") + "\")");
        }
    }

    // ---- PU-08 (b, c) and RT-42 (docs/p2/ROUTING.md, section 16.5, A52): the largest configurations with every MIDI target
    // mapped, restored exactly and bounded by the state's structure; and which representation a state restores
    std::printf ("PU-08 the largest configurations, and RT-42 the two representations' precedence, in the plug-in's state (A52)\n");
    {
        auto bytesOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return mb; };
        auto xmlOf = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
        auto restoreXml = [] (WildbandProcessor& p, const juce::XmlElement& x) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        // the patch the engine plays, read as Instrument reads it: the published patch, an older form's four switches from the atomics
        auto engineHeld = [] (WildbandProcessor& p)
        {
            HeldPatch h = p.instrument.cables.read();
            if (! h.isExplicit)
            {
                h.legacy.dissolve = p.instrument.dissolve.load();
                h.legacy.space = p.instrument.spaceOn.load();
                h.legacy.koruptVoice = p.instrument.koruptVoice.load() == 0 ? 0 : 1;
                h.legacy.loopVoice = p.instrument.loopVoice.load() == 0 ? 0 : 1;
            }
            return h;
        };
        auto mapAll = [] (WildbandProcessor& p)      // every target once, by the highest numbers (CC 120 refused), an action by a note as LEARN maps it
        {
            int cc = 127, note = 127;
            for (int t = 0; t < Instrument::kNumTargets; ++t)
            {
                if (Instrument::isAction (t)) { p.instrument.noteMap[(size_t) note--] = (int8_t) t; continue; }
                if (cc == 120) --cc;
                p.instrument.ccMap[(size_t) cc--] = (int8_t) t;
            }
        };
        Mask normals = 0;
        for (int in = kFirstInput; in < kNumPorts; ++in) if (hadNormal (in)) normals |= maskBit (in - kFirstInput);
        PatchState big;
        big.graph = fullGraph (false);
        big.dissolveA = 1; big.dissolveB = 1; big.reference = 0; big.wetA = 1.0f / 3.0f; big.wetB = 0.123456789f; big.voiceLevel = 1.39f; big.spaceOn = { 1, 1, 1 };
        const Legacy allOff { fullGraph (true, maskBit (kResAudioIn - kFirstInput)), normals, 4, 1, 1, 1 };      // no VOICE IN cable: both attributes at the graph's limit (128 since A72)
        Mask fixedNormals = 0;      // the old normals whose source is one output (VOICE WET, FILTER, DELAY, the resonator, the mixer): left empty, so they connect
        for (const int in : { kFilterAudioIn, kDelayAudioIn, kReverbAudioIn, kMixerIn1, kMasterAudioIn }) fixedNormals |= maskBit (in - kFirstInput);
        const Legacy overflowing { fullGraph (true, fixedNormals), 0, 3, 0, 1, 1 };                              // every old normal connected: more than the graph's limit once migrated
        const std::pair<const char*, HeldPatch> configs[] = { { "an explicit patch of 128 cables", { {}, big, true } },
                                                              { "a legacy patch of 128 cables, every normal disconnected", HeldPatch { allOff } },
                                                              { "a legacy patch that migrates past 128", HeldPatch { overflowing } } };
        int longest = 0;      // E (section 16.5): two of the registry's longest IDs, two bars, 15 characters of depth and a separator; 66 at A52
        for (const auto& spec : ports) longest = std::max (longest, (int) std::strlen (spec.id));
        const int E = 2 * longest + 18;
        for (const auto& [name, h] : configs)
        {
            WildbandProcessor p, q;
            p.setPatch (h);
            mapAll (p);
            pump (20);
            const auto s0 = bytesOf (p);
            q.setStateInformation (s0.getData(), (int) s0.getSize());
            pump (20);
            const auto s1 = bytesOf (q);
            const PatchState played = playedOf (engineHeld (q));
            juce::String wrong;
            if (! (q.heldPatch() == h)) wrong << " the held patch;";
            if (! samePatch (played, playedOf (h))) wrong << " the patch played;";
            if (mapText (q) != mapText (p) || mapText (p).isEmpty()) wrong << " the map;";
            if (! (s1 == s0)) wrong << " the re-save;";
            juce::MemoryBlock cycled (s0);
            for (int c = 0; c < 3; ++c) { WildbandProcessor t; t.setStateInformation (cycled.getData(), (int) cycled.getSize()); pump (5); cycled = bytesOf (t); }
            for (int bl = 0; bl < 120; ++bl) { if (bl == 10 || bl == 70) q.instrument.loopActions[kLoopCapture].fetch_add (1); block (q, {}); }
            const auto afterAudio = bytesOf (q);
            const auto x = juce::AudioProcessor::getXmlFromBinary (s0.getData(), (int) s0.getSize());
            const int legacyCables = x == nullptr ? -1 : loadPatch (x->getStringAttribute ("patch").toStdString()).size();
            if (! (cycled == s0)) wrong << " 3 cycles;";
            if (! (afterAudio == s0)) wrong << " after audio;";
            p.setPatch (HeldPatch { {}, PatchState {}, true });
            const auto clear = bytesOf (p);
            const int bound = (int) clear.getSize() + 2 * Graph::kMaxConnections * E + 9 * 16;      // two attributes at the graph's limit (A72: 128 each)
            std::printf ("  note  PU-08 %s: %d bytes (`patch` %d cables, `explicitPatch` %d, %d dropped in migration); the same instance holding Clear %d bytes, the bound %d\n",
                         name, (int) s0.getSize(), legacyCables, played.graph.size(), playedOf (h).dropped, (int) clear.getSize(), bound);
            const bool largest = h.isExplicit ? played.graph.size() == Graph::kMaxConnections
                                              : h.legacy.normalsOff != 0 ? legacyCables == Graph::kMaxConnections && played.graph.size() == Graph::kMaxConnections
                                                                         : played.graph.size() == Graph::kMaxConnections && playedOf (h).dropped > 0;
            if (! largest) wrong << " not the largest;";
            if ((int) s0.getSize() > bound) wrong << " past the bound;";
            check (wrong.isEmpty(), juce::String ("PU-08 ") + name + ", every MIDI target mapped: restored exactly (the held patch, the patch the engine plays, the map), re-saved byte for byte, the same bytes after 3 cycles and after audio with LOOP; "
                                        + juce::String ((int) s0.getSize()) + " bytes, within " + juce::String (bound) + (wrong.isEmpty() ? juce::String() : " (not:" + wrong + ")"));
        }

        // RT-42 (d, e), the shells' part: a state of this architecture with no `patch` attribute, or with representations that do not read
        const HeldPatch clearH { {}, PatchState {}, true }, newH { {}, newPatch(), true }, wildbandH { Legacy { legacyDefault(), 0, Controls::kPlayedDissolve } };
        auto stateWith = [&] (const HeldPatch& h, const std::function<void (juce::XmlElement&)>& change) { WildbandProcessor p; p.setPatch (h); pump (5); auto x = xmlOf (p); change (*x); return x; };
        auto isDefault = [] (const HeldPatch& r) { return ! r.isExplicit && r.legacy.cables == legacyDefault(); };
        struct Case { const char* name; std::unique_ptr<juce::XmlElement> x; PatchState want; bool wildbandOlder; };
        std::vector<Case> cases;
        auto noPatch = [] (juce::XmlElement& x) { x.removeAttribute ("patch"); };
        cases.push_back ({ "Clear, no `patch`", stateWith (clearH, noPatch), PatchState {}, false });
        cases.push_back ({ "New, no `patch`", stateWith (newH, noPatch), newPatch(), false });
        cases.push_back ({ "\"WILDBAND\", no `patch`", stateWith (wildbandH, noPatch), wildbandPatch(), false });
        cases.push_back ({ "Clear, `explicitPatch` not reading, no `patch`", stateWith (clearH, [] (juce::XmlElement& x) { x.removeAttribute ("patch"); x.setAttribute ("explicitPatch", "dissolveA=0;garbage"); }), PatchState {}, false });
        cases.push_back ({ "New, `explicitPatch` empty, no `patch`", stateWith (newH, [] (juce::XmlElement& x) { x.removeAttribute ("patch"); x.setAttribute ("explicitPatch", ""); }), PatchState {}, false });
        cases.push_back ({ "Clear, its `off|` entries dropped", stateWith (clearH, [] (juce::XmlElement& x) { x.setAttribute ("patch", ""); }), PatchState {}, false });
        const auto rest = [] (juce::XmlElement& x) { x.setAttribute ("patch", "zz|yy;;|;radio.audio_out|nowhere;off|nowhere"); };
        cases.push_back ({ "New, `patch` garbage", stateWith (newH, rest), {}, false });
        cases.push_back ({ "\"WILDBAND\", `explicitPatch` garbage", stateWith (wildbandH, [] (juce::XmlElement& x) { x.setAttribute ("explicitPatch", "#;=|"); }), wildbandPatch(), true });
        cases.push_back ({ "New, unknown ports in `explicitPatch`", stateWith (newH, [] (juce::XmlElement& x) { x.setAttribute ("explicitPatch", "nowhere.audio_out|mixer.in_2|1;" + x.getStringAttribute ("explicitPatch")); }), newPatch(), false });
        juce::String absent, unreadable, unstable, fallback;
        for (size_t k = 0; k < cases.size(); ++k)
        {
            auto& c = cases[k];
            WildbandProcessor a, b;
            restoreXml (a, *c.x);
            restoreXml (b, *c.x);
            pump (5);
            const HeldPatch ra = a.heldPatch(), rb = b.heldPatch();
            if (! (ra == rb) || ! (bytesOf (a) == bytesOf (b))) unstable << " " << c.name << ";";
            if (isDefault (ra) && ! c.wildbandOlder) fallback << " " << c.name << ";";
            const bool right = k == 6 || samePatch (playedOf (engineHeld (a)), c.want);      // case 6: any result, the same every time
            if (! right) (k < 3 ? absent : unreadable) << " " << c.name << ";";
        }
        check (absent.isEmpty(), "RT-42d a state with `explicitPatch` that reads and no `patch` attribute restores the explicit patch, as no older form exists to have been edited: Clear, New and \"WILDBAND\" play exactly as saved"
                                    + (absent.isEmpty() ? juce::String() : " (not:" + absent + ")"));
        check (unreadable.isEmpty(), "RT-42d/e `explicitPatch` not reading with no `patch` restores Clear; Clear with its `off|` entries dropped restores Clear; \"WILDBAND\" with `explicitPatch` garbage its older form; New with unknown ports New"
                                        + (unreadable.isEmpty() ? juce::String() : " (not:" + unreadable + ")"));
        check (unstable.isEmpty() && fallback.isEmpty(), "RT-42d " + juce::String ((int) cases.size()) + " such states, each restored into two instances: the same held patch and the same bytes, and never the default instrument unless the older form is \"WILDBAND\""
                                                            + (unstable.isEmpty() ? juce::String() : " (unstable:" + unstable + ")") + (fallback.isEmpty() ? juce::String() : " (the default:" + fallback + ")"));
    }

    // ---- RT-30 (docs/p2/ROUTING.md, section 16.5, A52, revised from section 16.1): restoring a state never authorizes or turns
    // on RECEIVE or MIC, and a restored state turns RECEIVE off (PLUGIN-RECEIVE.md). (a) Each load with RECEIVE unauthorized and
    // MIC off: both stay off, and the radio is never asked. (b) With both on: a factory or demo patch leaves both on; a saved or
    // legacy-format state turns RECEIVE off and leaves MIC, which the plug-in does not have, as it was
    std::printf ("RT-30 loading authorizes nothing: RECEIVE and MIC never turned on, RECEIVE off after a restore (A52)\n");
    {
        juce::MemoryBlock saved, legacy;
        {
            WildbandProcessor s;
            s.setPatch (HeldPatch { loadDemoPatch (WILDBAND_FIXTURES "/patches", 8).legacy });
            pump (50);
            s.getStateInformation (saved);
            auto x = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize());
            x->removeAttribute ("explicitPatch");      // as a build before Stage 2 wrote it: read by migration
            juce::AudioProcessor::copyXmlToBinary (*x, legacy);
        }
        std::vector<std::pair<juce::String, std::function<void (WildbandProcessor&)>>> loads {
            { "Clear", [] (WildbandProcessor& p) { p.load (Factory::Clear); } },
            { "New", [] (WildbandProcessor& p) { p.load (Factory::New); } },
            { "\"WILDBAND\"", [] (WildbandProcessor& p) { p.load (Factory::Wildband); } } };
        for (int k = 1; k <= kNumDemoPatches; ++k)
            loads.push_back ({ "DP-" + juce::String (k), [k] (WildbandProcessor& p) { p.setPatch (HeldPatch { loadDemoPatch (WILDBAND_FIXTURES "/patches", k).legacy }); } });
        loads.push_back ({ "a saved state (DP-8's)", [&saved] (WildbandProcessor& p) { p.setStateInformation (saved.getData(), (int) saved.getSize()); } });
        loads.push_back ({ "a legacy-format state (DP-8's, no explicitPatch)", [&legacy] (WildbandProcessor& p) { p.setStateInformation (legacy.getData(), (int) legacy.getSize()); } });
        for (const bool on : { false, true })
        {
            juce::String moved;
            for (const auto& [name, load] : loads)
            {
                WildbandProcessor p;
                p.setReceive (on);
                p.instrument.roomEnabled = on;
                const int connects = p.instrument.radio.connects.load(), asked = p.instrument.radio.request();
                load (p);
                pump (20);
                const bool restored = name.startsWith ("a saved") || name.startsWith ("a legacy");
                const bool asBefore = on || (p.instrument.radio.connects.load() == connects && p.instrument.radio.request() == asked);
                if (p.receiving() != (on && ! restored) || p.instrument.roomEnabled.load() != on || ! asBefore) moved += " " + name;
            }
            check (moved.isEmpty(), on ? juce::String ("RT-30b with RECEIVE and MIC on: Clear, New, \"WILDBAND\" and the 14 demo patches leave both on; a saved and a legacy-format state turn RECEIVE off and leave MIC on; nothing turns either on")
                                         + (moved.isEmpty() ? "" : " (not after:" + moved + ")")
                                       : juce::String ("RT-30a with RECEIVE unauthorized and MIC off: Clear, New, \"WILDBAND\", the 14 demo patches, a saved and a legacy-format state leave both off, and the radio is not asked (its connections and requests unchanged)")
                                         + (moved.isEmpty() ? "" : " (not after:" + moved + ")"));
        }
    }

    // ---- UI-11 (docs/p2/ROUTING.md, section 16.5; step 2c's design, section 16.6, A53): the patch field in the plug-in's
    // editor, driven by synthesized mouse events. (a) what it draws; (b) no normal, no IN VOICE, no DISSOLVE place; (c) the
    // cables drawn are the patch the engine plays, both ways; (d) every cable removable by mouse; (e) CLEAR, NEW and
    // "WILDBAND"; (f) the graph's refusals; (g) the switches edit the patch played, and an edit holds it explicit
    std::printf ("UI-11 the patch field, in the plug-in's editor (step 2c, A53)\n");
    {
        const PatchState wildbandBase = playedOf (factoryPatch (Factory::Wildband));
        juce::String unmatched;      // (c): after every load, edit and command below
        auto note = [&unmatched] (OpenEditor& o, const juce::String& step) { if (! o.showsPlayed()) unmatched << " " << step << ";"; };
        auto plus = [] (PatchState s, int from, int to, float depth = 1.0f) { s.graph.connect (from, to, depth); return s; };
        auto minus = [] (PatchState s, int from, int to) { s.graph.disconnect (from, to); return s; };
        auto isExplicitAs = [] (OpenEditor& o, const PatchState& want) { return o.p.heldPatch().isExplicit && sameState (o.played(), want); };
        const juce::ModifierKeys shift (juce::ModifierKeys::shiftModifier);
        {
            OpenEditor o;
            o.p.load (Factory::Clear);
            o.settle();
            note (o, "Clear loaded");
            auto& f = o.field;
            bool reachable = ui::PatchBay::everySocketOnce();
            int triggers = 0;
            for (int port = 0; port < kNumPorts; ++port)
            {
                reachable = reachable && f.getLocalBounds().toFloat().contains (f.socket (port)) && f.socketAt (f.socket (port)) == port;
                triggers += ports[port].type == PortType::Trigger;
            }
            const auto image = f.createComponentSnapshot (f.getLocalBounds(), true, 1.0f);
            auto panel = [&image] (juce::Point<float> c) { return image.getPixelAt (juce::roundToInt (c.x + 10.0f), juce::roundToInt (c.y + 10.0f)).getARGB() == ui::kPanel.getARGB(); };
            const bool shapes = ! panel (f.socket (kResAudioIn)) && ! panel (f.socket (kMixerIn1)) && panel (f.socket (kResPitchIn)) && panel (f.socket (kSpaceCutoffIn));
            std::printf ("  note  UI-11a the field %d x %d: outputs on %d line(s) of %d, inputs on %d of %d (A72's provisional wrap: 46 a line at most)\n",
                         f.getWidth(), f.getHeight(), f.linesOf (true), f.perLineOf (true), f.linesOf (false), f.perLineOf (false));
            // A72: PG-11's plug on every line of the wrapped field. A cable from the first compatible output into the first and
            // the last input of each line: 16 to 30 px along it from the input, the field reports that cable's input end, and no socket
            juce::String plugs;
            int lineEnds = 0;
            for (int line = 0; line < ui::PatchBay::linesOf (false); ++line)
                for (const int at : { kFirstInput + line * ui::PatchBay::perLineOf (false), std::min<int> (kNumPorts, kFirstInput + (line + 1) * ui::PatchBay::perLineOf (false)) - 1 })
                {
                    const int in = ui::PatchBay::kRow[at];
                    ui::PatchBay g;
                    g.setSize (f.getWidth(), f.getHeight());
                    for (int out = 0; out < kFirstInput && g.graph.size() == 0; ++out) g.graph.connect (ui::PatchBay::kRow[out], in);
                    bool found = false;
                    if (g.graph.size() == 1)
                    {
                        const auto path = ui::PatchBay::cable (g.socket (g.graph[0].from), g.socket (in));
                        for (float d = 16.0f; d <= 30.0f && ! found; d += 1.0f)
                        {
                            const auto h = g.hit (path.getPointAlongPath (path.getLength() - d));
                            found = h.socket < 0 && h.cable == 0 && h.end == in;
                        }
                    }
                    ++lineEnds;
                    if (! found) plugs << " " << ports[in].id;
                }
            check (plugs.isEmpty() && lineEnds == 2 * ui::PatchBay::linesOf (false), "UI-11a, PG-11 the plug of a cable into the first and the last input of each of the field's "
                                                     + juce::String (ui::PatchBay::linesOf (false)) + " input line(s), 16 to 30 px from its socket: that cable's end, no socket (A72; by the field's own hit test)"
                                                     + (plugs.isEmpty() ? juce::String() : " (not:" + plugs + ")"));
            check (reachable && triggers == 17 && shapes, "UI-11a every port of the registry has its socket on the field, reachable by the mouse (" + juce::String (kNumPorts)
                                                     + "); audio sockets drawn square, control round; the seventeen trigger ports among them (A67, A68: DRIFT's two, A69: LOOP's PLAY, A72: its NEXT and MARK, "
                                                       "STRIKE IN, CLEAR IN, DRIFT's two RESEEDs and LOOP's END>, A74: its CLEAR MARKERS, RADIO's NEXT and PREV)");
            // (b) between the rows, with no cable, the field is bare: no normal (dashed, dotted or crossed), no IN THE VOICE line
            int marks = 0;
            const int top = (int) f.socket (ui::PatchBay::kRow[kFirstInput - 1]).y + 18, bottom = (int) f.socket (ui::PatchBay::kRow[kFirstInput]).y - 14;      // 68 and the height less 64 with one line each (A72)
            const int rows = bottom - top;
            for (int y = top; y < bottom; ++y)
                for (int x = 2; x < image.getWidth() - 2; ++x) marks += image.getPixelAt (x, y).getARGB() != ui::kPanel.getARGB();
            const int told = o.listener.state;
            doubleClickOn (o.field, f.socket (kMasterAudioIn));      // the old normals' gesture
            doubleClickOn (o.field, f.socket (kMixerIn1));
            o.settle();
            note (o, "double-clicks on MASTER IN and MIXER IN 1");
            const bool untouched = o.p.heldPatch() == factoryPatch (Factory::Clear) && o.listener.state == told;
            const int inVoice = shownWithText (o.editor, o.editor, "IN VOICE"), place = shownWithText (o.editor, o.editor, "DISSOLVE:");
            OpenEditor n;
            n.p.load (Factory::New);
            n.settle();
            const auto drawn = n.field.createComponentSnapshot (n.field.getLocalBounds(), true, 1.0f);
            if (const auto dir = juce::SystemStats::getEnvironmentVariable ("WILDBAND_FIELD_PNG", {}); dir.isNotEmpty())      // test aid (A72): the field, Clear and New, as images
                for (const auto& [name, im] : { std::pair<const char*, const juce::Image*> { "field-clear.png", &image }, { "field-new.png", &drawn } })
                    if (juce::FileOutputStream out (juce::File (dir).getChildFile (name)); out.openedOk()) { out.setPosition (0); out.truncate(); juce::PNGImageFormat().writeImageToStream (*im, out); }
            int cablePixels = 0;
            for (int y = 68; y < drawn.getHeight() - 64; ++y)
                for (int x = 2; x < drawn.getWidth() - 2; ++x) cablePixels += drawn.getPixelAt (x, y).getARGB() != ui::kPanel.getARGB();
            check (rows > 40 && marks == 0 && untouched && inVoice == 0 && place == 0 && cablePixels > 0,
                   "UI-11b Clear: between the rows, " + juce::String (rows) + " pixels high, nothing drawn (" + juce::String (marks) + " pixels); a double-click on an input that had a normal changes nothing ("
                   + (untouched ? "unchanged" : "changed") + "); no IN VOICE switch (" + juce::String (inVoice) + ") and no DISSOLVE place (" + juce::String (place) + ") shown"
                   + " (control: New's cables drawn there, " + juce::String (cablePixels) + " pixels)");
        }
        {
            OpenEditor o;
            auto* clear = dynamic_cast<juce::Button*> (findByID (o.editor, "clear"));
            auto* fresh = dynamic_cast<juce::Button*> (findByID (o.editor, "new"));
            auto* factory = dynamic_cast<juce::Button*> (findByID (o.editor, "wildband"));
            const bool there = clear != nullptr && fresh != nullptr && factory != nullptr && shownIn (o.editor, clear) && shownIn (o.editor, fresh) && shownIn (o.editor, factory);
            check (there, "UI-11e CLEAR, NEW and \"WILDBAND\" are buttons shown in the editor (component IDs clear, new, wildband)");
            auto pressIt = [&o] (juce::Button* b) { if (b != nullptr) o.press (*b); else o.settle(); };      // a missing button: nothing pressed
            pressIt (fresh);
            note (o, "NEW");
            const auto sounds = listen (o.p, 188);
            check (fresh != nullptr && o.p.heldPatch() == factoryPatch (Factory::New) && sounds.peak > 1.0e-3f && ! o.p.receiving() && ! o.p.instrument.roomEnabled.load(),
                   "UI-11e NEW, from \"WILDBAND\" (a new instance's): the New patch held; over 1 s it sounds (peak " + juce::String (sounds.peak, 4) + ") with LOCAL, RECEIVE and MIC off");
            const int told = o.listener.state;
            pressIt (clear);
            note (o, "CLEAR");
            listen (o.p, 10);                       // RD10's fade, 5 ms, and the control rate: 53 ms
            const auto after = listen (o.p, 188);
            check (clear != nullptr && o.p.heldPatch() == factoryPatch (Factory::Clear) && o.field.graph.size() == 0 && after.nonZero == 0 && o.listener.state > told,
                   "UI-11e CLEAR, after NEW: an empty graph, and from 53 ms on, for 1 s, exact zeros at the master (" + juce::String ((juce::int64) after.nonZero) + " samples not); the host told");
            o.p.load (Factory::New);                // so that the button, and nothing before it, gives "WILDBAND"
            o.settle();
            pressIt (factory);
            note (o, "\"WILDBAND\"");
            const auto h = o.p.heldPatch();
            check (factory != nullptr && ! h.isExplicit && h == factoryPatch (Factory::Wildband) && sameState (o.played(), wildbandPatch()), "UI-11e \"WILDBAND\", after New: RT-32's patch, held in its older form");
            juce::String fixed;
            for (const auto& [name, command] : { std::pair<const char*, juce::Button*> { "clear", clear }, { "new", fresh }, { "wildband", factory } })
            {
                pressIt (command);
                const PatchState before = o.played();
                dragOn (o.field, o.field.socket (kLocalAudioOut), o.field.socket (kMixerIn2));      // after NEW LOCAL OUT has cables: a plain drag from its socket is a new cable all the same (A61, as G2)
                o.settle();
                note (o, juce::String ("LOCAL OUT > MIXER IN 2 after ") + name);
                if (command == nullptr || ! isExplicitAs (o, plus (before, kLocalAudioOut, kMixerIn2)))
                    fixed << " " << name << (command == nullptr ? " (no button)" : " (" + describeCables (o.played().graph) + ")") << ";";
            }
            check (fixed.isEmpty(), "UI-11e each stays editable: after each command, a cable dragged from LOCAL OUT's socket to MIXER IN 2 is added, and nothing else changes (A61, as G2)" + (fixed.isEmpty() ? juce::String() : " (not after:" + fixed + ")"));
            {   // PG-11 in the plug-in's editor (section 16.14, A61): an output's socket starts cables; a plug carries its cable, with no click first
                pressIt (fresh);
                const PatchState before = o.played();
                const auto space = juce::Point<float> (4.0f, 100.0f);
                // a point of the plug, 16 to 30 px from its end, outside every socket's reach, where a press finds this cable's plug at
                // that end (A68, the owner's disposition 1: a fixed 22 px fell inside the neighbouring socket's reach). None: the plug is
                // not accessible, and the check fails
                auto plugPoint = [&] (int from, int to, int end) -> std::optional<juce::Point<float>>
                {
                    const auto path = ui::PatchBay::cable (o.field.socket (from), o.field.socket (to));
                    for (float d = 16.0f; d <= 30.0f; d += 1.0f)
                    {
                        const auto q = path.getPointAlongPath (end == from ? d : path.getLength() - d);
                        const auto h = o.field.hit (q);
                        if (h.socket < 0 && h.cable >= 0 && h.cable == o.field.indexOf (from, to) && h.end == end) return q;
                    }
                    return std::nullopt;
                };
                dragOn (o.field, o.field.socket (kLocalAudioOut), o.field.socket (kMixerIn2));
                o.settle();
                const bool second = isExplicitAs (o, plus (before, kLocalAudioOut, kMixerIn2)) && o.field.selected == kMixerIn2 && o.field.selectedFrom == kLocalAudioOut;      // made, and selected for DEPTH
                dragOn (o.field, o.field.socket (kLocalAudioOut), o.field.socket (kMixerIn3));
                o.settle();
                const PatchState fanned = o.played();
                const bool third = fanned.graph.contains (kLocalAudioOut, kMixerIn3) && fanned.graph.contains (kLocalAudioOut, kMixerIn2) && fanned.graph.size() == before.graph.size() + 2;
                dragOn (o.field, o.field.socket (kLocalAudioOut), space);
                o.settle();
                const bool kept = sameState (o.played(), fanned);                                // a new cable dropped in space: nothing is pulled out
                dragOn (o.field, o.field.socket (kMixerIn3), o.field.socket (kMixerIn3));        // a click on MIXER IN 3's socket selects its cable
                dragOn (o.field, o.field.socket (kLocalAudioOut), space);
                o.settle();
                const bool stillKept = sameState (o.played(), fanned);                           // and the output's socket still starts a new cable (G2's click withdrawn)
                const auto at3 = plugPoint (kLocalAudioOut, kMixerIn3, kLocalAudioOut);
                if (at3) dragOn (o.field, *at3, space);      // MIXER IN 3's cable, by its plug at LOCAL OUT (selected, and on top of the four there)
                o.settle();
                const bool pulledOut = ! o.played().graph.contains (kLocalAudioOut, kMixerIn3) && o.played().graph.size() == fanned.graph.size() - 1;
                const auto at2 = plugPoint (kLocalAudioOut, kMixerIn2, kMixerIn2);
                if (at2) dragOn (o.field, *at2, o.field.socket (kMixerIn4));      // MIXER IN 2's cable, by its plug at the input
                o.settle();
                const bool movedIn = o.played().graph.contains (kLocalAudioOut, kMixerIn4) && ! o.played().graph.contains (kLocalAudioOut, kMixerIn2);
                const PatchState pulled = o.played();
                check (fresh != nullptr && at3 && at2 && second && third && kept && stillKept && pulledOut && movedIn && ! pulled.graph.contains (kLocalAudioOut, kMixerIn3) && pulled.graph.contains (kLocalAudioOut, kMixerIn4) && pulled.graph.size() == before.graph.size() + 1,
                       "PG-11 the plug-in's editor, after NEW: two drags from LOCAL OUT's socket, which has cables, add two cables; the same drag into space removes nothing, a click on a cable first or not; a drag from the plug at LOCAL OUT of MIXER IN 3's cable (selected, and on top) into space pulls it out, and one from MIXER IN 2's cable's plug at its input moves it to MIXER IN 4 (A61)"
                       + juce::String (" (made, fanned, kept, still kept, pulled out, moved in: ") + juce::String ((int) second) + juce::String ((int) third) + juce::String ((int) kept)
                       + juce::String ((int) stillKept) + juce::String ((int) pulledOut) + juce::String ((int) movedIn) + "; a plug point clear of every socket at LOCAL OUT and at MIXER IN 2: "
                       + juce::String ((int) at3.has_value()) + juce::String ((int) at2.has_value()) + ")" + (movedIn ? juce::String() : ": " + describeCables (pulled.graph)));
            }
        }
        {
            OpenEditor o;
            o.p.load (Factory::Wildband);
            o.settle();
            note (o, "\"WILDBAND\" loaded");
            const int told = o.listener.state;
            const auto at = clearPointOn (o.field, wildbandBase.graph, kLoopAudioOut, kKoruptAudioIn);
            if (at) doubleClickOn (o.field, *at);
            o.settle();
            note (o, "a double-click on LOOP OUT > KORUPT IN");
            check (at.has_value() && isExplicitAs (o, minus (wildbandBase, kLoopAudioOut, kKoruptAudioIn)) && o.listener.state > told,
                   "UI-11d \"WILDBAND\": a double-click on LOOP OUT > KORUPT IN removes that cable and only it, RADIO OUT > KORUPT IN staying on the same input; the patch held explicit; the host told"
                   + juce::String (at ? "" : " (no point on that cable clear of the others)"));
            auto xmlOfP = [] (WildbandProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); };
            WildbandProcessor silent;
            silent.load (Factory::Clear);
            const auto a = xmlOfP (o.p), b = xmlOfP (silent);
            bool older = a != nullptr && b != nullptr && a->hasAttribute ("explicitPatch");
            for (const char* name : { "patch", "dissolvePlace", "space", "loop.voice", "korupt.voice" }) older = older && a->getStringAttribute (name) == b->getStringAttribute (name);
            check (older, "UI-11d, RT-10 C and D: \"WILDBAND\" once edited is saved with the silent older form, as Clear is (`patch` and the four settings), beside `explicitPatch`");
        }
        {
            OpenEditor o;
            o.p.load (Factory::New);
            o.settle();
            note (o, "New loaded");
            // space: the first point up from the field's centre on no socket, badge, plug or cable (the centre itself until A72's step 6,
            // whose two inputs moved a socket onto it)
            juce::Point<float> space ((float) o.field.getWidth() * 0.5f, (float) o.field.getHeight() * 0.5f);
            while (space.y > 0.0f && (o.field.hit (space).socket >= 0 || o.field.hit (space).cable >= 0)) space.y -= 1.0f;
            dragOn (o.field, o.field.socket (kResAudioIn), space);
            o.settle();
            note (o, "RESONATOR IN's cable dropped in space");
            check (o.field.socketAt (space) < 0 && isExplicitAs (o, minus (newPatch(), kLocalAudioOut, kResAudioIn)),
                   "UI-11d New: RESONATOR IN's cable dragged off its input and dropped in space is removed, and only it (" + describeCables (o.played().graph) + ")");
        }
        {
            OpenEditor o;
            o.p.load (Factory::New);
            o.settle();
            const auto before = listen (o.p, 188);
            const auto at = clearPointOn (o.field, newPatch().graph, kMixerMixOut, kMasterAudioIn);
            if (at) doubleClickOn (o.field, *at);
            o.settle();
            note (o, "a double-click on MIX OUT > MASTER IN");
            listen (o.p, 10);
            const auto after = listen (o.p, 188);
            check (at.has_value() && isExplicitAs (o, minus (newPatch(), kMixerMixOut, kMasterAudioIn)) && before.peak > 1.0e-3f && after.nonZero == 0,
                   "UI-11d New: a double-click on MIX OUT > MASTER IN removes it and adds nothing; from 53 ms on, for 1 s, the master hears exact zeros (RT-28; peak before "
                   + juce::String (before.peak, 4) + ", " + juce::String ((juce::int64) after.nonZero) + " samples not zero after)");
        }
        {
            juce::String refusals;
            struct Try { const char* name; int from, to; bool shift; };
            for (const auto& t : { Try { "a loop, MIX OUT > RESONATOR IN", kMixerMixOut, kResAudioIn, false }, Try { "a duplicate with Shift, LOCAL OUT > RESONATOR IN", kLocalAudioOut, kResAudioIn, true } })
            {
                OpenEditor o;
                o.p.load (Factory::New);
                o.settle();
                dragOn (o.field, o.field.socket (t.from), o.field.socket (t.to), t.shift ? shift : juce::ModifierKeys());
                o.settle();
                note (o, t.name);
                if (! sameState (o.played(), newPatch())) refusals << " " << t.name << ";";
            }
            {
                OpenEditor o;
                o.p.load (Factory::New);
                o.settle();
                for (const int from : { kLocalAudioOut, kRadioAudioOut, kLoopAudioOut, kKoruptMixedOut }) { dragOn (o.field, o.field.socket (from), o.field.socket (kMixerIn1), shift); o.settle(); }
                note (o, "four more into MIXER IN 1 with Shift");
                if (! isExplicitAs (o, plus (plus (plus (newPatch(), kLocalAudioOut, kMixerIn1), kRadioAudioOut, kMixerIn1), kLoopAudioOut, kMixerIn1))) refusals << " a fifth audio cable with Shift;";
            }
            {
                OpenEditor o;
                o.p.load (Factory::New);
                o.settle();
                dragOn (o.field, o.field.socket (kRadioAudioOut), o.field.socket (kMixerIn1));
                o.settle();
                note (o, "RADIO OUT onto MIXER IN 1 without Shift");
                if (! isExplicitAs (o, plus (minus (newPatch(), kResAudioOut, kMixerIn1), kRadioAudioOut, kMixerIn1))) refusals << " the replacement without Shift;";
            }
            check (refusals.isEmpty(), "UI-11f on New, the field refuses what the graph refuses, leaving the patch as it was: a loop, a duplicate, a fifth audio cable into one input; without Shift, a taken input's cable is replaced"
                                    + (refusals.isEmpty() ? juce::String() : " (not:" + refusals + ")"));
        }
        {
            juce::String switches;
            for (const bool wildband : { true, false })
            {
                const PatchState base = wildband ? wildbandBase : newPatch();
                const juce::String name = wildband ? "\"WILDBAND\"" : "New";
                const Factory loadIt = wildband ? Factory::Wildband : Factory::New;
                {
                    OpenEditor o;
                    o.p.load (loadIt);
                    o.settle();
                    o.press (o.editor.room.on);
                    note (o, name + " ROOM pressed");
                    PatchState on = base;
                    on.spaceOn = { 1, 1, 1 };      // both start with ROOM's three processors bypassed
                    if (! isExplicitAs (o, on) || ! o.editor.room.on.getToggleState()) switches << " " << name << ", ROOM on;";
                    o.press (o.editor.room.on);
                    note (o, name + " ROOM pressed again");
                    if (! isExplicitAs (o, base) || o.editor.room.on.getToggleState()) switches << " " << name << ", ROOM off;";
                }
                for (const bool a : { true, false })
                {
                    const juce::String id = a ? "dissolveA" : "dissolveB";
                    OpenEditor o;
                    o.p.load (loadIt);
                    o.settle();
                    auto* b = dynamic_cast<juce::Button*> (findByID (o.editor, id));
                    if (b == nullptr || ! shownIn (o.editor, b)) { switches << " " << name << ", " << id << " (no switch);"; continue; }
                    const int was = a ? base.dissolveA : base.dissolveB;
                    const bool shown = b->getToggleState() == (was == 1);
                    o.press (*b);
                    note (o, name + " " + id + " pressed");
                    PatchState want = base;
                    (a ? want.dissolveA : want.dissolveB) = was == 1 ? 0 : 1;
                    if (! shown || ! isExplicitAs (o, want) || b->getToggleState() != (was != 1)) switches << " " << name << ", " << id << ";";
                }
            }
            check (switches.isEmpty(), "UI-11g on \"WILDBAND\" and on New, each switch edits the patch played, changes only its own setting, holds the patch explicit and shows it: ROOM (its three processors' on/bypass together), DISSOLVE A, DISSOLVE B"
                                    + (switches.isEmpty() ? juce::String() : " (not:" + switches + ")"));
        }
        {
            OpenEditor o;
            o.p.load (Factory::New);
            o.settle();
            dragOn (o.field, o.field.socket (kRadioLevelOut), o.field.socket (kResShapeIn));
            o.settle();
            note (o, "RADIO LEVEL > RESONATOR SHAPE");
            const bool added = isExplicitAs (o, plus (newPatch(), kRadioLevelOut, kResShapeIn));
            o.editor.depth.setValue (-40.0, juce::sendNotificationSync);
            o.settle();
            note (o, "its DEPTH at -40 %");
            check (added && isExplicitAs (o, plus (newPatch(), kRadioLevelOut, kResShapeIn, -0.4f)),
                   "UI-11c on New, a control cable dragged from RADIO LEVEL to RESONATOR SHAPE, then its DEPTH set to -40 %: the patch played has it, at -40 % (" + describeCables (o.played().graph) + ")");
            juce::MemoryBlock saved;
            {
                WildbandProcessor s;
                s.setPatch (HeldPatch { loadDemoPatch (WILDBAND_FIXTURES "/patches", 8).legacy });
                pumpFor (20);
                s.getStateInformation (saved);
            }
            const int told = o.listener.state;
            o.p.setStateInformation (saved.getData(), (int) saved.getSize());
            o.settle();
            note (o, "DP-8's state restored under the editor");
            check (o.showsPlayed() && o.listener.state == told && ! o.p.heldPatch().isExplicit, "UI-11c a state restored under the editor (DP-8's) is drawn as the engine plays it, and nothing is written back");
        }
        check (unmatched.isEmpty(), "UI-11c after every load, edit and command above, the field's cables are exactly those of the patch the engine plays, which is the patch held"
                                    + (unmatched.isEmpty() ? juce::String() : " (not after:" + unmatched + ")"));
        {   // the hint under the field (a defect found at step 2c's desk-check, A53): it describes the patch played. NEW sounds
            // from LOCAL into RINGS, so it must not say that nothing is patched; Clear reaches nothing, so it must say so
            OpenEditor o;
            juce::String said;
            int wrong = 0;
            for (auto [b, name] : { std::pair<juce::Button*, const char*> { &o.editor.newButton, "NEW" }, { &o.editor.clearButton, "CLEAR" }, { &o.editor.wildbandButton, "WILDBAND" } })
            {
                o.press (*b);
                const auto h = o.editor.hint.getText();
                const juce::String n (name);
                wrong += n == "NEW" ? ! (h.contains ("LOCAL") && ! h.contains ("Nothing"))
                       : n == "CLEAR" ? ! h.contains ("MASTER IN")
                       : h.contains ("Nothing");
                said << " " << n << ": \"" << h << "\";";
            }
            check (wrong == 0, "UI-11e the hint under the field says what the patch plays: after NEW, LOCAL (not \"nothing patched\"); after CLEAR, that nothing reaches MASTER IN; after \"WILDBAND\", not \"nothing\" (" + juce::String (wrong) + " wrong:" + said + ")");
        }
    }
    // UI-12, the development controls (A56, docs/p2/ROUTING.md section 16.9): DISSOLVE A's and B's wet, VOICE WET's LEVEL,
    // REFERENCE's switch and FILTER's, DELAY's and REVERB's switches, each the patch's own setting, shown as played
    std::printf ("UI-12 the development controls, in the plug-in's editor (A56)\n");
    {
        auto isExplicitAs = [] (OpenEditor& o, const PatchState& want) { return o.p.heldPatch().isExplicit && sameState (o.played(), want); };
        auto slider = [] (OpenEditor& o, const char* id) { return dynamic_cast<juce::Slider*> (findByID (o.editor, id)); };
        auto button = [] (OpenEditor& o, const char* id) { return dynamic_cast<juce::Button*> (findByID (o.editor, id)); };
        const char* const sliders[] = { "dissolveAWet", "dissolveBWet", "voiceLevel" };
        const char* const switches[] = { "reference", "filterOn", "delayOn", "reverbOn" };
        // every control showing the patch played's value exactly; what is not, named
        auto shows = [&] (OpenEditor& o) {
            const PatchState s = o.played();
            juce::String wrong;
            const float values[] = { s.wetA, s.wetB, s.voiceLevel };
            const int ons[] = { s.reference, s.spaceOn[0], s.spaceOn[1], s.spaceOn[2] };
            for (int i = 0; i < 3; ++i)
                if (auto* x = slider (o, sliders[i]); x == nullptr || x->getValue() != (double) values[i])
                    wrong << " " << sliders[i] << " " << (x == nullptr ? juce::String ("missing") : juce::String (x->getValue(), 6)) << " for " << juce::String (values[i], 6) << ";";
            for (int i = 0; i < 4; ++i)
                if (auto* x = button (o, switches[i]); x == nullptr || x->getToggleState() != (ons[i] == 1)) wrong << " " << switches[i] << (x == nullptr ? " missing" : "") << ";";
            return wrong;
        };
        {
            OpenEditor o;
            o.press (o.editor.wildbandButton);
            juce::String missing;
            for (auto* id : sliders) if (auto* x = slider (o, id); x == nullptr || ! shownIn (o.editor, x)) missing << " " << id;
            for (auto* id : switches) if (auto* x = button (o, id); x == nullptr || ! shownIn (o.editor, x)) missing << " " << id;
            check (missing.isEmpty(), "UI-12a DISSOLVE A's and B's wet, VOICE WET's LEVEL, REFERENCE's switch and FILTER's, DELAY's and REVERB's switches are shown in the editor"
                                      + (missing.isEmpty() ? juce::String() : " (not:" + missing + ")"));
        }
        {   // (b) after every load, command and restore, as played; a restore under the editor writes nothing back and tells nothing
            OpenEditor o;
            juce::String wrong;
            auto after = [&] (const juce::String& step) { o.settle(); if (const auto w = shows (o); w.isNotEmpty()) wrong << " after " << step << ":" << w; };
            o.press (o.editor.wildbandButton); after ("WILDBAND");
            o.press (o.editor.newButton); after ("NEW");
            o.press (o.editor.clearButton); after ("CLEAR");
            o.p.setPatch (HeldPatch { Legacy { legacyDefault(), 0, 4, 1, 1, 1 } }); after ("an older form, DISSOLVE half and half, ROOM on (wet 0.5, LEVEL 1.58)");
            o.p.setPatch (HeldPatch { Legacy { legacyDefault(), 0, 1, 0, 1, 1 } }); after ("an older form, DISSOLVE instead (LEVEL 1.39)");
            juce::MemoryBlock saved;
            {
                WildbandProcessor s;
                s.setPatch (HeldPatch { Legacy { legacyDefault(), 0, 3, 1, 1, 1 } });
                pumpFor (20);
                s.getStateInformation (saved);
            }
            const auto held = o.p.heldPatch();
            const int told = o.listener.state;
            o.p.setStateInformation (saved.getData(), (int) saved.getSize());
            after ("a state restored under the editor (DISSOLVE after, ROOM on: LEVEL 1.43)");
            const bool quiet = o.listener.state == told && ! o.p.heldPatch().isExplicit && ! (o.p.heldPatch() == held);
            check (wrong.isEmpty() && quiet, "UI-12b each shows the patch played's value exactly after WILDBAND, NEW, CLEAR, two older forms (0.5, 1.58, 1.39) and a state restored under the editor, "
                                             "which writes nothing back and tells the host nothing" + (wrong.isEmpty() ? juce::String() : " (not:" + wrong + ")") + (quiet ? "" : " (the restore wrote or told)"));
        }
        {   // (c) and (d): each edit changes only its own setting, holds the patch explicit, tells the host and reaches the engine; a
            // wet or LEVEL moved changes no cable
            juce::String wrong, moved;
            const PatchState wild = playedOf (factoryPatch (Factory::Wildband));
            for (int i = 0; i < 7; ++i)
            {
                OpenEditor o;
                o.press (o.editor.wildbandButton);
                const int told = o.listener.state;
                PatchState want = wild;
                juce::String id;
                if (i < 3)
                {
                    id = sliders[i];
                    auto* x = slider (o, sliders[i]);
                    if (x == nullptr) { wrong << " " << id << " missing;"; moved << " " << id << " missing;"; continue; }
                    const double steps[] = { 0.25, 0.75, 1.39 };
                    for (int k = 1; k <= 20; ++k) x->setValue (steps[i] * k / 20.0, juce::sendNotificationSync);      // dragged there
                    o.settle();
                    (i == 0 ? want.wetA : i == 1 ? want.wetB : want.voiceLevel) = (float) steps[i];
                    if (! sameCables (o.played().graph, wild.graph) || ! sameCables (enginePlays (o.p).graph, wild.graph)) moved << " " << id << ";";
                }
                else
                {
                    id = switches[i - 3];
                    auto* x = button (o, switches[i - 3]);
                    if (x == nullptr) { wrong << " " << id << " missing;"; continue; }
                    o.press (*x);
                    int& v = i == 3 ? want.reference : want.spaceOn[(size_t) (i - 4)];
                    v = v == 1 ? 0 : 1;
                }
                if (! (isExplicitAs (o, want) && o.listener.state > told && o.showsPlayed() && shows (o).isEmpty())) wrong << " " << id << ";";
            }
            check (wrong.isEmpty(), "UI-12c on \"WILDBAND\", each control changes only its own setting in the patch played, holds the patch explicit, tells the host, reaches the engine and shows it"
                                    + (wrong.isEmpty() ? juce::String() : " (not:" + wrong + ")"));
            check (moved.isEmpty(), "UI-12d a wet or LEVEL dragged (20 moves) leaves the cables played and handed to the engine as they were, so no cable fades"
                                    + (moved.isEmpty() ? juce::String() : " (not:" + moved + ")"));
        }
        {   // (e) ROOM: on when all three are, off when none, mixed otherwise; pressed when all three are on it bypasses them,
            // otherwise it turns all three on; the three act on their own
            OpenEditor o;
            o.press (o.editor.wildbandButton);
            juce::String wrong;
            auto state = [&] (std::array<int, 3> want, const char* step) {
                const auto got = o.played().spaceOn;
                const bool all = want == std::array<int, 3> { 1, 1, 1 }, none = want == std::array<int, 3> { 0, 0, 0 };
                const bool mixedShown = o.editor.room.on.getButtonText().containsIgnoreCase ("mixed");
                if (got != want || o.editor.room.on.getToggleState() != all || mixedShown != (! all && ! none) || ! o.p.heldPatch().isExplicit || ! shows (o).isEmpty())
                    wrong << " " << step << " (" << got[0] << got[1] << got[2] << ", ROOM " << (o.editor.room.on.getToggleState() ? "on" : "off") << ", \"" << o.editor.room.on.getButtonText() << "\");";
            };
            auto* filter = button (o, "filterOn");
            auto* delay = button (o, "delayOn");
            auto* reverb = button (o, "reverbOn");
            if (filter != nullptr && delay != nullptr && reverb != nullptr)
            {
                o.press (*filter); state ({ 1, 0, 0 }, "FILTER pressed");
                o.press (o.editor.room.on); state ({ 1, 1, 1 }, "then ROOM");
                o.press (o.editor.room.on); state ({ 0, 0, 0 }, "ROOM again");
                o.press (*delay); state ({ 0, 1, 0 }, "DELAY");
                o.press (*reverb); state ({ 0, 1, 1 }, "REVERB");
                o.press (*filter); state ({ 1, 1, 1 }, "FILTER");
                o.press (*delay); state ({ 1, 0, 1 }, "DELAY again");
            }
            else wrong << " the three switches missing";
            check (wrong.isEmpty(), "UI-12e ROOM shows on when FILTER, DELAY and REVERB are all on, off when none is, mixed otherwise; pressed when all are on it bypasses them, otherwise it turns all on; "
                                    "the three act on their own" + (wrong.isEmpty() ? juce::String() : " (not:" + wrong + ")"));
        }
        {   // (f) MODE is labelled as VOICE's; (g) no host parameter added
            OpenEditor o;
            auto* label = dynamic_cast<juce::Label*> (findByID (o.editor, "voiceMode"));
            int told = 0;
            for (auto& m : o.editor.modes) told += m.getTooltip().contains ("VOICE WET and VOICE BLEND");
            check (label != nullptr && shownIn (o.editor, label) && label->getText().contains ("VOICE") && told == 3,
                   "UI-12f MODE (ENGINE, DRY, REFERENCE) is labelled as VOICE's, and each of its buttons says it acts on VOICE WET and VOICE BLEND only (" + juce::String (told) + " of 3)");
            check (o.p.getParameters().size() == kNumParams + 1 + kNumSpaceParams + kNumKoruptParams + kNumLoopParams + kNumMixerParams + kNumDriftParams,
                   "UI-12g no host parameter added: " + juce::String (o.p.getParameters().size()) + " (the 42 of before, and DRIFT's eight, A68)");
        }
    }
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures;
}

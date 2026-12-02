// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// What the plugin offers besides its parameters - DISSOLVE's place, FEEDBACK's mode, DRIFT's mode (docs/p1/RINGS-R8.md) - in this process: defaults,
// state version 3, states of versions 1 and 2, nonsense, the editor's selectors, and that each choice is what is heard (RP-12, RP-15). No host, no network.
//   wildband_state_check          (built with -fno-access-control: it operates the editor's own members)
#include "../src/Plugin.cpp"

#include <cstdio>
#include <cstdlib>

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
    c.model = model; c.dissolve = place; c.decay = decay; c.drift = drift; c.stereo = Controls::kPlayedStereo; c.strum = Controls::kPlayedStrum; c.strikeResponse = Controls::kPlayedStrikeResponse;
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

int main()
{
    setenv ("WILDBAND_TEST_INPUT", "1", 1);
    juce::ScopedJuceInitialiser_GUI init;
    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    std::printf ("the plugin's choices: DISSOLVE's place / FEEDBACK's mode / DRIFT's mode\n");
    {
        WildbandProcessor p;
        check (choices (p) == "4/0/0", "a new instance: half and half, as upstream, a position (" + choices (p) + ")");
        check (p.getParameters().size() == kNumParams + 1, "they are not host parameters: " + juce::String (p.getParameters().size()) + " of those, as before");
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
        check (editor.places.getSelectedId() == 5 && editor.feedbackModes.getSelectedId() == 1 && editor.driftModes.getSelectedId() == 1, "the editor shows them");
        editor.places.setSelectedId (2, juce::sendNotificationSync);
        editor.feedbackModes.setSelectedId (2, juce::sendNotificationSync);
        editor.driftModes.setSelectedId (2, juce::sendNotificationSync);
        check (choices (p) == "1/1/1", "its selectors act (" + choices (p) + ")");
        check (listener.state == 3, "and tell the host that there is something to save (" + juce::String (listener.state) + " times)");
        const auto s = stateOf (3, { { "dissolvePlace", 3 } });
        p.setStateInformation (s.getData(), (int) s.getSize());
        pump (400);
        check (editor.places.getSelectedId() == 4 && editor.feedbackModes.getSelectedId() == 1 && editor.driftModes.getSelectedId() == 1 && choices (p) == "3/0/0", "a state restored under it is shown, and nothing is written back (" + choices (p) + ")");
        check (listener.state == 3, "nor is the host told of it");
        p.removeListener (&listener);
    }
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures;
}

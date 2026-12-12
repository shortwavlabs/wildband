// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// Headless check of the BUILT plugin bundles (docs/p1/PLUGIN-ARCHITECTURE.md, PA-04 and PA-06). Not a DAW: it loads the
// real AU and VST3 binaries through JUCE's plugin-hosting code and drives them directly. It says nothing about how
// Logic, Live or any other host behaves.
//
//   wildband_plugin_check vst3=/path/WILDBAND.vst3 au=/path/WILDBAND.component
//        Both bundles are named, or the check refuses (exit 2; A66). au=installed names the installed AU (aumu/Wldb/SwLb)
//        deliberately; a built one is loaded as built, under aumu/Wldt/SwLb. In editor mode (editor=1), a run whose posted
//        gestures the physical mouse or keyboard crossed is INCONCLUSIVE (exit 3, D19): rerun it untouched
//   wildband_plugin_check vst3=... lifecycle=/path/server.log fixtures=<dir> [control=1]
//        RECEIVE checks RX-10..RX-25 (docs/p1/PLUGIN-RECEIVE.md) against tools/stream_test_server.py started with
//        --log, with WILDBAND_TEST_STATIONS pointing at it. control=1 runs only the RX-11 scenario and expects
//        connections (the positive control, for a build without RECEIVE). Run through tools/run_plugin_lifecycle_check.sh.
//   wildband_plugin_check vst3=<this build> older=<an older build's VST3>
//        MC-04 (docs/p1/MIDI-TARGETS.md): the older build restores this build's state with every MIDI target mapped,
//        and writes back the same map; RQ-12 and RM-16 (docs/p1/ROOM.md); KR-13 (docs/p1/KORUPT.md, section 9): a state
//        with KORUPT on. Against a build that has KORUPT (p1-korupt-2), LI-09 (docs/p1/LOOP.md) in place of these; au= and
//        olderau= add the AUs. Against a P2 build from before A42 (p2-routing, p2-routing-2), RT-20e in their place
//   wildband_plugin_check vst3=<older build> dumpstate=<dir>
//        writes that build's VST3 state and the installed AU's state (how tests/fixtures/pre-receive-state was made);
//        showstate=<dir> loads such states and prints every knob;
//        with distinct=1, after setting the ten knobs to 1/11 .. 10/11 and MODEL to its last (tests/fixtures/pre-rings-state, state-2)
//
// The RECEIVE gesture is a MIDI controller: this harness sets WILDBAND_TEST_RECEIVE_CC (unless already set) before
// loading a plugin, which maps that controller to RECEIVE inside the plugin, as LEARN would. The mapping never
// activates anything by itself; a press of the controller (127 then 0) toggles RECEIVE.
#include <juce_audio_utils/juce_audio_utils.h>
#include <AudioToolbox/AudioToolbox.h>

#include "../src/Engine.h"
#include "../tests/DemoPatches.h"
#include "../src/InstrumentUI.h"
#include "NativeInput.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <tuple>
#include <vector>

int captureWindow (juce::Component&, const juce::String&);      // tools/WindowCapture.mm

namespace
{
int failures = 0, checks = 0;
int interrupted = 0;      // A66 (D19): hosted gesture runs crossed by the physical mouse or keyboard: inconclusive
int receiveCc = 102;
/** The RECEIVE gesture: the mapped controller pressed and let go, at the start of a block. */
juce::MidiBuffer press()
{
    juce::MidiBuffer m;
    m.addEvent (juce::MidiMessage::controllerEvent (1, receiveCc, 127), 0);
    m.addEvent (juce::MidiMessage::controllerEvent (1, receiveCc, 0), 1);
    return m;
}
/** What Engine::latency() is at this rate, and at most 0.5 ms at 48 kHz, 2.5 ms elsewhere. */
bool latencyOk (juce::AudioProcessor& p, double fs)
{
    const int got = p.getLatencySamples(), want = fs == 44100.0 ? 102 : fs == 48000.0 ? 24 : fs == 88200.0 ? 191 : fs == 96000.0 ? 208 : 416;
    return got == want && got / fs <= (fs == 48000.0 ? 0.0005 : 0.0025);
}
void check (bool ok, const juce::String& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.toRawUTF8()); }

bool builtAu = false;
/** Makes a BUILT audio unit available to this process only, under the subtype Wldt, so the installed one is neither needed nor touched. */
bool registerBuiltAu (const juce::String& bundlePath, OSType subtype = 'Wldt')
{
    const auto url = CFURLCreateWithFileSystemPath (nullptr, bundlePath.toCFString(), kCFURLPOSIXPathStyle, true);
    const auto bundle = CFBundleCreate (nullptr, url);
    const auto factory = bundle != nullptr ? (AudioComponentFactoryFunction) CFBundleGetFunctionPointerForName (bundle, CFSTR ("WILDBANDAUFactory")) : nullptr;
    const AudioComponentDescription d { kAudioUnitType_MusicDevice, subtype, 'SwLb', 0, 0 };
    builtAu = builtAu || subtype == 'Wldt';
    return factory != nullptr && AudioComponentRegister (&d, CFSTR ("Shortwav Labs: WILDBAND (as built)"), 1, factory) != nullptr;
}

std::unique_ptr<juce::AudioPluginInstance> load (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& id, double fs, int block)
{
    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* f : fm.getFormats()) if (f->getName() == format) f->findAllTypesForFile (found, id);
    if (found.isEmpty()) return nullptr;
    juce::String error;
    auto p = fm.createPluginInstance (*found[0], fs, block, error);
    if (p == nullptr) std::printf ("  load %s failed: %s\n", format.toRawUTF8(), error.toRawUTF8());
    return p;
}

const char* const kFrozenVst3Ids = "3571704,106677056,109399969,3565938,792909760,95852457,1955982213,108124,102865796,1255001710";
const char* const kFrozenAuIds = "108124,3565938,3571704,95852457,102865796,106677056,109399969,792909760,1255001710,1955982213";
const char* const kFrozenVst3Defaults = "0.0833 0.3300 0.4000 0.6000 0.4000 0.2000 0.5500 0.7000 0.5000 0.5000";
const char* const kFrozenAuDefaults = "0.7000 0.6000 0.0833 0.2000 0.5000 0.3300 0.4000 0.4000 0.5000 0.5500";
const char* const kFrozenAuKorupt = "KORUPT LEVEL,KORUPT RATE,KORUPT SQUARE,KORUPT SUB,KORUPT OSC";      // KORUPT's five as JUCE orders them for the AU (KR-06), frozen from the first KORUPT build
const char* const kFrozenAuMixer = "MIXER LEVEL 1,MIXER LEVEL 2,MIXER LEVEL 3,MIXER LEVEL 4,MIXER MUTE 1,MIXER MUTE 2,MIXER MUTE 3,MIXER MUTE 4,MIXER PAN 1,MIXER PAN 2,MIXER PAN 3,MIXER PAN 4";      // the mixer's twelve as JUCE orders them for the AU (RT-11), observed in the first mixer build (2026-12-06) and frozen: never change it
const char* const kFrozenAuDrift = "DRIFT A RANGE,DRIFT A SPEED,DRIFT B OFFSET,DRIFT A OFFSET,DRIFT A MIX,DRIFT B MIX,DRIFT B RANGE,DRIFT B SPEED";      // DRIFT's eight as JUCE orders them for the AU (A68), observed in the first DRIFT build (2026-12-10) and frozen: never change it
const char* const kFrozenAuLoop = "LOOP DENSITY,LOOP SCAN,LOOP SIZE,LOOP LEVEL,LOOP SPEED";      // LOOP's five as JUCE orders them for the AU (LI-05), frozen from the first LOOP build, as observed
const char* const kFrozenAuRoom = "SIZE,TIME,CUTOFF,RESONANCE,REVERB,AGE,DECAY,DELAY,REPEATS";      // ROOM's nine as JUCE orders them for the AU (RM-14: by hashed ID), frozen from the first ROOM build

/** RP-11, RP-15: with the test input (inert unless set), the plugin plays the engine's samples, for automation of every parameter, MODEL included, at block boundaries. */
void sameSamples (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& id)
{
    setenv ("WILDBAND_TEST_INPUT", "1", 1);
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        const int block = 256, blocks = (int) (fs * 6.0 / block);
        std::vector<float> first;
        for (int pass = 0; pass < 2; ++pass)          // the automation recorded, and replayed
        {
            auto p = load (fm, format, id, fs, block);
            if (p == nullptr) { check (false, "RP-15 loads"); return; }
            p->setRateAndBufferSizeDetails (fs, block);
            p->prepareToPlay (fs, block);
            juce::AudioProcessorParameter* knob[wildband::kNumParams] = {}, *model = nullptr;
            for (auto* q : p->getParameters())
            {
                for (int i = 0; i < wildband::kNumParams; ++i) if (q->getName (16) == wildband::paramNames[i]) knob[i] = q;
                if (q->getName (16) == "MODEL") model = q;
            }
            wildband::Engine engine;
            engine.prepare (fs);
            wildband::TestSource source;
            source.prepare (fs);
            wildband::Controls c;
            c.stereo = wildband::Controls::kPlayedStereo; c.strum = wildband::Controls::kPlayedStrum; c.strikeResponse = wildband::Controls::kPlayedStrikeResponse;
            wildband::apply (wildband::wildbandPatch(), c);      // what a new instrument opens with: the default patch, DISSOLVE half and half, migrated (A51)
            for (int i = 0; i < wildband::kNumParams; ++i) c.p[i] = knob[i]->getValue();
            std::mt19937 rng (55);
            juce::AudioBuffer<float> buffer (2, block);
            juce::MidiBuffer midi;
            std::vector<float> x ((size_t) block), local ((size_t) block), l ((size_t) block), r ((size_t) block), out;
            size_t differ = 0;
            float peak = 0;
            for (int b = 0; b < blocks; ++b)
            {
                if (b > 4 && b % 12 == 0)
                {
                    const int which = (int) (rng() % 13);
                    if (which >= 10) { const int m = (int) (rng() % 3); if (model != nullptr) model->setValue ((float) m / 2.0f); c.model = m; }
                    else { const float v = (float) (rng() % 17) / 16.0f; knob[which]->setValue (v); c.p[which] = v; }
                }
                c.detune = wildband::dial (c.p[wildband::kTune], 6).offCentre;
                for (auto& v : x) v = source.next();
                { const juce::ScopedNoDenormals mode; engine.process (x.data(), x.data(), local.data(), l.data(), r.data(), block, c); }      // as the shells do (Instrument): flush-to-zero, or the reference differs by rounding where something has decayed
                buffer.clear();
                p->processBlock (buffer, midi);
                for (int i = 0; i < block; ++i) { differ += ! juce::exactlyEqual (buffer.getSample (0, i), l[(size_t) i]) || ! juce::exactlyEqual (buffer.getSample (1, i), r[(size_t) i]); peak = std::max (peak, std::abs (l[(size_t) i])); out.push_back (buffer.getSample (0, i)); }
            }
            const juce::String at = juce::String (fs / 1000.0, 1) + " kHz: ";
            if (pass == 0) { first = out; check (differ == 0 && peak > 0.01f, "RP-15 " + at + "6 s of injected audio with every parameter and MODEL automated: the engine's own samples (" + juce::String ((int) differ) + " differ, peak " + juce::String (peak, 3) + ")"); }
            else check (out == first, "RP-11 " + at + "the same automation replayed in a second instance gives the same samples");
        }
    }
    unsetenv ("WILDBAND_TEST_INPUT");
}

/** How many of 1.5 s of samples the plugin (loaded with the test input set) and an engine with this model and place of DISSOLVE differ in. */
size_t differFrom (juce::AudioPluginInstance& p, int model, int place)
{
    p.releaseResources();          // (JUCE's hosting does not prepare again what is prepared)
    p.setRateAndBufferSizeDetails (48000.0, 256);
    p.prepareToPlay (48000.0, 256);
    wildband::Engine engine;
    engine.prepare (48000.0);
    wildband::TestSource source;
    source.prepare (48000.0);
    wildband::Controls c;
    for (auto* q : p.getParameters()) for (int i = 0; i < wildband::kNumParams; ++i) if (q->getName (16) == wildband::paramNames[i]) c.p[i] = q->getValue();
    wildband::apply (wildband::legacyInstrument (place), c);      // A51: the default patch, DISSOLVE at `place`, as the plug-in migrates it
    c.model = model; c.stereo = wildband::Controls::kPlayedStereo; c.strum = wildband::Controls::kPlayedStrum; c.strikeResponse = wildband::Controls::kPlayedStrikeResponse;
    c.detune = wildband::dial (c.p[wildband::kTune], 6).offCentre;
    juce::AudioBuffer<float> buffer (2, 256);
    juce::MidiBuffer midi;
    std::vector<float> x (256), none (256), l (256), r (256);
    size_t differ = 0;
    for (int b = 0; b < 281; ++b)
    {
        for (auto& v : x) v = source.next();
        { const juce::ScopedNoDenormals mode; engine.process (x.data(), x.data(), none.data(), l.data(), r.data(), 256, c); }
        buffer.clear();
        p.processBlock (buffer, midi);
        for (int i = 0; i < 256; ++i) differ += ! juce::exactlyEqual (buffer.getSample (0, i), l[(size_t) i]) || ! juce::exactlyEqual (buffer.getSample (1, i), r[(size_t) i]);
    }
    return differ;
}

/** RP-12: the states 7cb9a55 saved (version 1), and R7's build (version 2), load with their ten knobs, with the first model where none was saved, and with DISSOLVE nowhere,
    which is where it was; a state of today's carries its place. What is loaded is judged by what is heard. */
void legacyState (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& id, const juce::MemoryBlock& state, const juce::MemoryBlock& second)
{
    setenv ("WILDBAND_TEST_INPUT", "1", 1);
    for (int version : { 1, 2 })
    {
        const auto& saved = version == 1 ? state : second;
        auto old = load (fm, format, id, 48000.0, 256);
        if (old == nullptr || saved.isEmpty()) { check (false, "RP-12 the state of version " + juce::String (version) + " is there and the plugin loads"); continue; }
        old->setStateInformation (saved.getData(), (int) saved.getSize());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        int knobs = 0;
        for (auto* q : old->getParameters()) for (int i = 0; i < wildband::kNumParams; ++i) knobs += q->getName (16) == wildband::paramNames[i] && std::abs (q->getValue() - (float) (i + 1) / 11.0f) < 1.0e-4f;
        const auto differs = differFrom (*old, version == 1 ? 0 : 2, 0);
        check (knobs == 10 && differs == 0, "RP-12 a state of version " + juce::String (version) + ": its ten knobs, " + (version == 1 ? "the first model" : "its model") + ", DISSOLVE nowhere: the engine's own samples (" + juce::String ((int) differs) + " differ)");
        auto now = load (fm, format, id, 48000.0, 256);
        juce::MemoryBlock mb;
        now->getStateInformation (mb);
        old->setStateInformation (mb.getData(), (int) mb.getSize());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        const auto after = differFrom (*old, 0, wildband::Controls::kPlayedDissolve);
        check (after == 0, "RP-12 and a new instance's state restored over it brings DISSOLVE half and half (" + juce::String ((int) after) + " samples differ)");
    }
    unsetenv ("WILDBAND_TEST_INPUT");
    auto p = load (fm, format, id, 48000.0, 512);
    if (p == nullptr || state.isEmpty()) { check (false, "RP-12 the pre-Rings state is there and the plugin loads"); return; }
    juce::AudioProcessorParameter* model = nullptr;
    for (auto* q : p->getParameters()) if (q->getName (16) == "MODEL") model = q;
    if (model != nullptr) model->setValue (1.0f);
    p->setStateInformation (state.getData(), (int) state.getSize());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    for (int i = 0; i < wildband::kNumParams; ++i)
        for (auto* q : p->getParameters())
            if (q->getName (16) == wildband::paramNames[i]) check (std::abs (q->getValue() - (float) (i + 1) / 11.0f) < 1.0e-4f, "RP-12 " + juce::String (wildband::paramNames[i]) + " from the state saved before Rings: " + juce::String (q->getValue(), 4));
    check (model != nullptr && model->getValue() == 0.0f, "RP-12 a state without a model loads the first one" + (model == nullptr ? juce::String (" (no MODEL)") : juce::String()));
    if (model == nullptr) return;
    model->setValue (0.5f);                                    // and a state with one keeps it
    juce::MemoryBlock now;
    p->getStateInformation (now);
    auto q = load (fm, format, id, 48000.0, 512);
    q->setStateInformation (now.getData(), (int) now.getSize());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    for (auto* m : q->getParameters()) if (m->getName (16) == "MODEL") check (m->getValue() == 0.5f, "RP-12 the state carries the model (" + juce::String (m->getValue(), 2) + ")");
}

std::unique_ptr<juce::XmlElement> stateOf (const juce::String& format, const juce::MemoryBlock& hosted);
juce::MemoryBlock withState (const juce::String& format, const juce::MemoryBlock& hosted, const juce::XmlElement& x);
void exercise (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& id)
{
    std::printf ("%s\n", format.toRawUTF8());
    auto p = load (fm, format, id, 48000.0, 512);
    check (p != nullptr, "loads");
    if (p == nullptr) return;

    // PA-04: the instrument contract
    check (p->getTotalNumInputChannels() == 0 && p->getTotalNumOutputChannels() == 2, "no audio input, stereo output (" + juce::String (p->getTotalNumInputChannels()) + " in, " + juce::String (p->getTotalNumOutputChannels()) + " out)");
    check (p->acceptsMidi(), "accepts MIDI");
    check (p->getPluginDescription().isInstrument, "described as an instrument");
    juce::StringArray names;
    for (int i = 0; i < std::min (10, p->getParameters().size()); ++i) names.add (p->getParameters()[i]->getName (32));
    // The order a host sees is part of the contract with saved projects. VST3: declaration order. AU: JUCE sorts by
    // hashed parameter ID (then by version hint), and Logic addresses AU parameters by that index - so this order is
    // frozen here, and any parameter added later must carry a version hint above 1 so that it lands after these.
    const auto expected = format == "VST3" ? juce::String ("TUNE,PITCH,SHAPE,TONE,COUPLE,DRIFT,FEEDBACK,MIX,LEVEL,STATIC") : juce::String ("MIX,TONE,TUNE,DRIFT,LEVEL,PITCH,SHAPE,COUPLE,STATIC,FEEDBACK");
    check (names.joinIntoString (",") == expected, "the 10 parameters in the frozen hosted order: " + names.joinIntoString (", "));
    // RP-11: their IDs and defaults as the last build before Rings (7cb9a55) has them, and `model` after them
    {
        juce::StringArray ids;
        juce::String defaults;
        for (int i = 0; i < std::min (10, p->getParameters().size()); ++i)
        {
            if (auto* h = dynamic_cast<juce::HostedAudioProcessorParameter*> (p->getParameters()[i])) ids.add (h->getParameterID());
            defaults << juce::String (p->getParameters()[i]->getDefaultValue(), 4) << " ";
        }
        std::printf ("        ids %s\n        defaults %s\n", ids.joinIntoString (",").toRawUTF8(), defaults.toRawUTF8());
        check (ids.joinIntoString (",") == (format == "VST3" ? kFrozenVst3Ids : kFrozenAuIds), "RP-11 the ten parameter IDs are those of 7cb9a55");
        check (defaults.trim() == (format == "VST3" ? kFrozenVst3Defaults : kFrozenAuDefaults), "RP-11 the ten defaults are those of 7cb9a55");
        auto* m = p->getParameters().size() > 10 ? p->getParameters()[10] : nullptr;
        check (m != nullptr && m->getName (16) == "MODEL" && m->getNumSteps() == 3 && m->getDefaultValue() == 0.0f, "RP-11 MODEL is the eleventh: three steps, the first by default"
               + (m == nullptr ? juce::String() : " (" + m->getName (16) + ", " + juce::String (m->getNumSteps()) + " steps)"));
    }
    // RM-14 (docs/p1/ROOM.md): ROOM's nine are the 12th to the 20th. VST3: in their declared order. AU: in JUCE's order
    // (version hint 3, then hashed ID), frozen here as the ten's are, since Logic addresses AU parameters by index
    {
        juce::StringArray roomNames, ids;
        int wrong = 0;
        for (int i = 11; i < std::min (11 + wildband::kNumSpaceParams, p->getParameters().size()); ++i)
        {
            auto* q = p->getParameters()[i];
            roomNames.add (q->getName (32));
            if (auto* h = dynamic_cast<juce::HostedAudioProcessorParameter*> (q)) ids.add (h->getParameterID());
            int k = -1;
            for (int j = 0; j < wildband::kNumSpaceParams; ++j) if (roomNames[roomNames.size() - 1] == wildband::spaceParamNames[j]) k = j;
            wrong += k < 0 || std::abs (q->getDefaultValue() - wildband::spaceParamDefaults[k]) > 1.0e-4f || q->getNumSteps() != juce::AudioProcessor::getDefaultNumParameterSteps();
        }
        std::printf ("        ROOM %s\n        ROOM ids %s\n", roomNames.joinIntoString (",").toRawUTF8(), ids.joinIntoString (",").toRawUTF8());
        const auto order = format == "VST3" ? juce::String ("CUTOFF,RESONANCE,TIME,REPEATS,AGE,DELAY,SIZE,DECAY,REVERB") : juce::String (kFrozenAuRoom);
        check (roomNames.joinIntoString (",") == order && wrong == 0, "RM-14 ROOM's nine are the 12th to the 20th, in the " + juce::String (format == "VST3" ? "declared" : "frozen AU") + " order, with their defaults: " + roomNames.joinIntoString (", ") + " (" + juce::String (wrong) + " wrong)");
    }
    // KR-06 (docs/p1/KORUPT.md): KORUPT's five are the 21st to the 25th, after ROOM's: version hint 4. VST3: declared order.
    // AU: JUCE's order, frozen here from the first KORUPT build, as ROOM's and the ten's are
    {
        juce::StringArray koruptNames;
        int wrong = 0;
        const int first = 11 + wildband::kNumSpaceParams;
        for (int i = first; i < std::min (first + wildband::kNumKoruptParams, p->getParameters().size()); ++i)
        {
            auto* q = p->getParameters()[i];
            koruptNames.add (q->getName (32));
            int k = -1;
            for (int j = 0; j < wildband::kNumKoruptParams; ++j) if (koruptNames[koruptNames.size() - 1] == juce::String ("KORUPT ") + wildband::koruptParamNames[j]) k = j;
            wrong += k < 0 || std::abs (q->getDefaultValue() - wildband::koruptParamDefaults[k]) > 1.0e-4f || q->getNumSteps() != juce::AudioProcessor::getDefaultNumParameterSteps();
        }
        std::printf ("        KORUPT %s\n", koruptNames.joinIntoString (",").toRawUTF8());
        const auto order = format == "VST3" ? juce::String ("KORUPT LEVEL,KORUPT SQUARE,KORUPT OSC,KORUPT SUB,KORUPT RATE") : juce::String (kFrozenAuKorupt);
        check (koruptNames.joinIntoString (",") == order && wrong == 0, "KR-06 KORUPT's five are the 21st to the 25th, in the " + juce::String (format == "VST3" ? "declared" : "frozen AU") + " order, with their defaults: "
               + koruptNames.joinIntoString (", ") + " (" + juce::String (wrong) + " wrong)");
    }
    // LI-05 (docs/p1/LOOP.md): LOOP's five are the 26th to the 30th, after KORUPT's: version hint 5. VST3: declared order.
    // AU: JUCE's order, frozen here from the first LOOP build (kFrozenAuLoop), as KORUPT's is
    {
        juce::StringArray loopNames;
        int wrong = 0;
        const int first = 11 + wildband::kNumSpaceParams + wildband::kNumKoruptParams;
        for (int i = first; i < std::min (first + wildband::kNumLoopParams, p->getParameters().size()); ++i)
        {
            auto* q = p->getParameters()[i];
            loopNames.add (q->getName (32));
            int k = -1;
            for (int j = 0; j < wildband::kNumLoopParams; ++j) if (loopNames[loopNames.size() - 1] == juce::String ("LOOP ") + wildband::loopParamNames[j]) k = j;
            wrong += k < 0 || std::abs (q->getDefaultValue() - wildband::loopParamDefaults[k]) > 1.0e-4f || q->getNumSteps() != juce::AudioProcessor::getDefaultNumParameterSteps();
        }
        std::printf ("        LOOP %s\n", loopNames.joinIntoString (",").toRawUTF8());
        const auto order = format == "VST3" ? juce::String ("LOOP LEVEL,LOOP SPEED,LOOP SIZE,LOOP DENSITY,LOOP SCAN") : juce::String (kFrozenAuLoop);
        check (loopNames.joinIntoString (",") == order && wrong == 0, "LI-05 LOOP's five are the 26th to the 30th, in the " + juce::String (format == "VST3" ? "declared" : "frozen AU") + " order, with their defaults: "
               + loopNames.joinIntoString (", ") + " (" + juce::String (wrong) + " wrong)");
    }
    // RT-11 (docs/p2/ROUTING.md, section 3): the mixer's twelve are the 31st to the 42nd, after LOOP's: version hint 6. VST3:
    // declared order. AU: JUCE's order, frozen here from the first mixer build (kFrozenAuMixer), as LOOP's is. LEVEL and PAN
    // knobs at 0.75 and 0.5, MUTE a switch, off
    {
        juce::StringArray mixerNames;
        int wrong = 0;
        const int first = 11 + wildband::kNumSpaceParams + wildband::kNumKoruptParams + wildband::kNumLoopParams;
        for (int i = first; i < std::min (first + wildband::kNumMixerParams, p->getParameters().size()); ++i)
        {
            auto* q = p->getParameters()[i];
            mixerNames.add (q->getName (32));
            int k = -1;
            for (int j = 0; j < wildband::kNumMixerParams; ++j) if (mixerNames[mixerNames.size() - 1] == juce::String ("MIXER ") + wildband::mixerParamNames[j]) k = j;
            const int steps = k >= wildband::kMixMute1 ? 2 : juce::AudioProcessor::getDefaultNumParameterSteps();
            wrong += k < 0 || std::abs (q->getDefaultValue() - wildband::mixerParamDefaults[k]) > 1.0e-4f || q->getNumSteps() != steps;
        }
        std::printf ("        MIXER %s\n", mixerNames.joinIntoString (",").toRawUTF8());
        juce::StringArray declared;
        for (int j = 0; j < wildband::kNumMixerParams; ++j) declared.add (juce::String ("MIXER ") + wildband::mixerParamNames[j]);
        const auto order = format == "VST3" ? declared.joinIntoString (",") : juce::String (kFrozenAuMixer);
        check (mixerNames.joinIntoString (",") == order && wrong == 0, "RT-11 the mixer's twelve are the 31st to the 42nd, in the " + juce::String (format == "VST3" ? "declared" : "frozen AU") + " order, with their defaults and steps: "
               + mixerNames.joinIntoString (", ") + " (" + juce::String (wrong) + " wrong)");
    }
    // DQ-13 (A68): DRIFT's eight are the 43rd to the 50th, after the mixer's: version hint 7. VST3: declared order. AU: JUCE's,
    // frozen (kFrozenAuDrift). MIX -1 .. +1, the others 0 .. 1, at the original's defaults
    {
        juce::StringArray driftNames;
        int wrong = 0;
        const int first = 11 + wildband::kNumSpaceParams + wildband::kNumKoruptParams + wildband::kNumLoopParams + wildband::kNumMixerParams;
        for (int i = first; i < std::min (first + wildband::kNumDriftParams, p->getParameters().size()); ++i)
        {
            auto* q = dynamic_cast<juce::RangedAudioParameter*> (p->getParameters()[i]);
            driftNames.add (p->getParameters()[i]->getName (32));
            int k = -1;
            for (int j = 0; j < wildband::kNumDriftParams; ++j) if (driftNames[driftNames.size() - 1] == juce::String ("DRIFT ") + wildband::driftParamNames[j]) k = j;
            wrong += k < 0 || (q != nullptr && std::abs (q->convertFrom0to1 (q->getDefaultValue()) - wildband::driftParamDefaults[k]) > 1.0e-4f);
        }
        std::printf ("        DRIFT %s\n", driftNames.joinIntoString (",").toRawUTF8());
        juce::StringArray declared;
        for (int j = 0; j < wildband::kNumDriftParams; ++j) declared.add (juce::String ("DRIFT ") + wildband::driftParamNames[j]);
        const auto order = format == "VST3" ? declared.joinIntoString (",") : juce::String (kFrozenAuDrift);
        check (driftNames.joinIntoString (",") == order && wrong == 0, "DQ-13 DRIFT's eight are the 43rd to the 50th, in the " + juce::String (format == "VST3" ? "declared" : "frozen AU") + " order, at their defaults: "
               + driftNames.joinIntoString (", ") + " (" + juce::String (wrong) + " wrong)");
    }
    const int extra = p->getParameters().size() - 11 - wildband::kNumSpaceParams - wildband::kNumKoruptParams - wildband::kNumLoopParams - wildband::kNumMixerParams - wildband::kNumDriftParams;
    if (format == "VST3")   // JUCE adds a bypass parameter and, because VST3 has no MIDI CC events, hidden parameters that carry CCs (so MIDI learn works)
        check (extra == 1 + 16 * 130 || extra >= 1, juce::String (extra) + " further parameters added by JUCE's VST3 wrapper (bypass and MIDI CC emulation)");
    else
        check (extra == 0, juce::String (extra) + " further parameters");

    // PA-06 (a): in real time for 6 s, so the station really connects: static while it does, then the broadcast
    {
        p->setRateAndBufferSizeDetails (48000.0, 512);
        p->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi = press();          // RECEIVE: without it the plugin never connects
        float early = 0, late = 0;
        bool finite = true;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int b = 0; b < (int) (6.0 * 48000 / 512); ++b)
        {
            buffer.clear();
            p->processBlock (buffer, midi);
            midi.clear();
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) { const float v = buffer.getSample (c, i); finite = finite && std::isfinite (v); (b * 512 < 48000 * 3 ? early : late) = std::max (b * 512 < 48000 * 3 ? early : late, std::abs (v)); }
            const double due = t0 + 1000.0 * (b + 1) * 512 / 48000.0;
            while (juce::Time::getMillisecondCounterHiRes() < due) juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
        }
        check (finite && early > 0.0f && late > 0.0f && std::max (early, late) <= 0.891f, "6 s in real time at 48 kHz: sound in the first half (static and/or broadcast, peak " + juce::String (early, 3) + ") and in the second (peak " + juce::String (late, 3) + "), under the ceiling");
    }

    // RP-05: the latency the host is told: the engine's (wildband_rings_tests measures it), by sample rate and by nothing else
    for (double fs : { 48000.0, 44100.0, 88200.0, 96000.0, 192000.0, 48000.0 })
        for (int block : { 32, 1024 })
        {
            p->releaseResources();
            p->setRateAndBufferSizeDetails (fs, block);
            p->prepareToPlay (fs, block);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
            check (latencyOk (*p, fs), "RP-05 at " + juce::String (fs / 1000.0, 1) + " kHz, blocks of " + juce::String (block) + ", the host is told " + juce::String (p->getLatencySamples()) + " samples");
        }

    // PA-06 (b): faster than real time at three rates, with automation and MIDI (no new audio arrives this fast)
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        p->releaseResources();
        p->setRateAndBufferSizeDetails (fs, 256);
        p->prepareToPlay (fs, 256);
        juce::AudioBuffer<float> buffer (2, 256);
        juce::MidiBuffer midi;
        float peak = 0;
        bool finite = true;
        const int blocks = (int) (fs * 3 / 256);
        for (int b = 0; b < blocks; ++b)
        {
            midi.clear();
            if (b % 40 == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 48 + (b / 40) % 24, (juce::uint8) 100), 10);
            if (b % 25 == 0) p->getParameters()[(b / 25) % 10]->setValue ((float) ((b * 37) % 100) / 100.0f);   // automation, including LEVEL and FEEDBACK
            buffer.clear();
            p->processBlock (buffer, midi);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) { const float v = buffer.getSample (c, i); finite = finite && std::isfinite (v); peak = std::max (peak, std::abs (v)); }
            if (b % 64 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (1);      // the station follows TUNE on the message thread
        }
        check (latencyOk (*p, fs), "RP-05 after 3 s of automation of every parameter at " + juce::String (fs / 1000.0, 1) + " kHz the reported latency has not moved (" + juce::String (p->getLatencySamples()) + " samples)");
        check (finite && peak <= 0.891f, "rendered 3 s faster than real time at " + juce::String (fs / 1000.0, 1) + " kHz with automation and MIDI: finite, peak " + juce::String (peak, 3) + " (ceiling 0.89)");
    }

    // PA-06: state round-trips and holds no audio
    for (auto* q : p->getParameters()) q->setValue (0.25f);
    p->getParameters()[3]->setValue (0.8f);
    if (p->getParameters().size() > 10) p->getParameters()[10]->setValue (0.5f);      // MODEL has three places: 0.25 is none of them
    juce::MemoryBlock state;
    p->getStateInformation (state);
    auto other = load (fm, format, id, 48000.0, 512);
    if (other != nullptr)
    {
        other->setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (int i = 0; i < 11 + wildband::kNumSpaceParams && i < p->getParameters().size(); ++i) same = same && std::abs (other->getParameters()[i]->getValue() - p->getParameters()[i]->getValue()) < 1.0e-4f;
        check (same, "state restores every parameter in a second instance");
    }
    p->releaseResources();
    // PA-06's "no audio in the state", by its property (docs/p2/ROUTING.md, A43; it was a bound of 2048 bytes, which the
    // settings outgrew): the state as the host stores it - the plug-in's XML in each format's container - is byte for byte
    // the same before and after 3 s played with CC 60, mapped to LOOP's capture, pressed twice (RT-15's sequence). LP-13 searches
    // the captured frames themselves in the plug-in's own state (StateCheck).
    auto q = load (fm, format, id, 48000.0, 512);
    if (q == nullptr) { check (false, "PA-06 a second instance loads"); return; }
    juce::MemoryBlock s0, before, after;
    q->getStateInformation (s0);
    auto x = stateOf (format, s0);
    if (x != nullptr)
    {
        wildband::Graph g = wildband::legacyDefault();      // LOCAL into the resonator: sound without the station
        g.disconnect (wildband::kRadioAudioOut, wildband::kResAudioIn);
        g.connect (wildband::kLocalAudioOut, wildband::kResAudioIn);
        x->setAttribute ("patch", juce::String (savePatch (g, true)));
        x->setAttribute ("midiTargets", "c60=loop.capture");
        const auto in = withState (format, s0, *x);
        q->setStateInformation (in.getData(), (int) in.getSize());
    }
    q->prepareToPlay (48000.0, 512);
    q->getStateInformation (before);
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    float peak = 0;
    for (int b = 0; b < (int) std::ceil (3.0 * 48000.0 / 512); ++b)
    {
        buffer.clear();
        midi.clear();
        if (b == 23 || b == 117) midi.addEvent (juce::MidiMessage::controllerEvent (1, 60, 127), 0);
        if (b == 24 || b == 118) midi.addEvent (juce::MidiMessage::controllerEvent (1, 60, 0), 0);
        q->processBlock (buffer, midi);
        peak = std::max (peak, buffer.getMagnitude (0, 512));
    }
    q->getStateInformation (after);
    q->releaseResources();
    check (x != nullptr && peak > 1.0e-3f && before == after,
           "PA-06 state as the host stores it is " + juce::String ((int) after.getSize()) + " bytes, byte for byte the same before and after 3 s played (peak "
               + juce::String (peak, 3) + "; the bytes " + (before == after ? "the same" : "differ") + ") with LOCAL into the resonator and CC 60, LOOP's capture, pressed twice (RT-15's sequence): no audio in it (A43)");
}
// ---- receiver lifecycle, counted at the server ----------------------------------------------------------------------
juce::File serverLog;
struct Conn { int opens = 0, closes = 0; double firstOpen = -1, lastClose = -1; };
Conn connections (double since)      // connections the server logged since `since` (epoch seconds)
{
    Conn c;
    for (const auto& line : juce::StringArray::fromLines (serverLog.loadFileAsString()))
    {
        const auto w = juce::StringArray::fromTokens (line, " ", "");
        if (w.size() < 3) continue;
        const double t = w[1].getDoubleValue();
        if (t < since) continue;
        if (w[0] == "open") { ++c.opens; if (c.firstOpen < 0) c.firstOpen = t; }
        if (w[0] == "close") { ++c.closes; c.lastClose = t; }
    }
    return c;
}
double epoch() { return (double) juce::Time::currentTimeMillis() / 1000.0; }
void pump (double seconds) { const double until = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0; while (juce::Time::getMillisecondCounterHiRes() < until) juce::MessageManager::getInstance()->runDispatchLoopUntil (5); }

/** Renders `seconds` of audio from every instance in turn; `paced` = in real time (pumping the message loop meanwhile),
    else as fast as possible. `first[i]` is MIDI for instance i's first block. Returns the peak of the last third. */
float render (std::vector<juce::AudioPluginInstance*> ps, double seconds, bool paced, std::vector<juce::MidiBuffer> first = {}, double fs = 48000.0)
{
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer none;
    float peak = 0;
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    const int blocks = (int) (seconds * fs / 512);
    for (int b = 0; b < blocks; ++b)
    {
        for (size_t i = 0; i < ps.size(); ++i)
        {
            buffer.clear();
            auto& midi = b == 0 && i < first.size() ? first[i] : none;
            ps[i]->processBlock (buffer, midi);
            none.clear();
            if (b > blocks * 2 / 3) peak = std::max (peak, buffer.getMagnitude (0, 512));
        }
        if (paced) { const double due = t0 + 1000.0 * (b + 1) * 512 / fs; while (juce::Time::getMillisecondCounterHiRes() < due) juce::MessageManager::getInstance()->runDispatchLoopUntil (1); }
        else if (b % 64 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
    }
    return peak;
}
float render (juce::AudioPluginInstance& p, double seconds, bool paced, juce::MidiBuffer first = {}) { return render ({ &p }, seconds, paced, { first }); }

void setOffline (juce::AudioPluginInstance& p, const juce::String& format, bool offline = true)
{
    p.setNonRealtime (offline);           // reaches a VST3 as its offline process mode...
    if (format == "AudioUnit")            // ...but JUCE's AU hosting does not forward it, so set the AU's own property as Logic does for a bounce
        if (auto* client = p.getAudioUnitClient()) if (auto au = client->getAudioUnitHandle()) { const UInt32 v = offline ? 1 : 0; AudioUnitSetProperty (au, kAudioUnitProperty_OfflineRender, kAudioUnitScope_Global, 0, &v, sizeof (v)); }
}
/** One 512-sample block with this MIDI, and no message-loop pumping: the plugin's timer cannot run in between. */
void oneBlock (juce::AudioPluginInstance& p, juce::MidiBuffer midi)
{
    juce::AudioBuffer<float> buffer (2, 512);
    buffer.clear();
    p.processBlock (buffer, midi);
}
juce::MidiBuffer panicMidi() { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::allSoundOff (1), 0); return m; }
juce::File fixtures;        // states saved by the PR #17 build (no RECEIVE mapping fields): tests/fixtures/pre-receive-state
juce::MemoryBlock fixture (const juce::String& format)
{
    juce::MemoryBlock mb;
    fixtures.getChildFile (format == "VST3" ? "vst3.state" : "au.state").loadFileAsData (mb);
    if (builtAu && format != "VST3")       // a saved AU state names its subtype, and an audio unit refuses another's: give it the one this process uses
    {
        const auto data = CFDataCreate (nullptr, static_cast<const UInt8*> (mb.getData()), (CFIndex) mb.getSize());
        const auto dict = (CFMutableDictionaryRef) CFPropertyListCreateWithData (nullptr, data, kCFPropertyListMutableContainers, nullptr, nullptr);
        const SInt32 subtype = 'Wldt';
        CFDictionarySetValue (dict, CFSTR (kAUPresetSubtypeKey), CFNumberCreate (nullptr, kCFNumberSInt32Type, &subtype));
        const auto out = CFPropertyListCreateData (nullptr, dict, kCFPropertyListBinaryFormat_v1_0, 0, nullptr);
        mb.replaceAll (CFDataGetBytePtr (out), (size_t) CFDataGetLength (out));
    }
    return mb;
}
void tuneTo (juce::AudioPluginInstance& p, int slot) { for (auto* prm : p.getParameters()) if (prm->getName (16) == "TUNE") prm->setValue (((float) slot + 0.5f) / 6.0f); }
juce::String str (const Conn& c) { return juce::String (c.opens) + " opened, " + juce::String (c.closes) + " closed"; }
double msSince (double t0) { return juce::Time::getMillisecondCounterHiRes() - t0; }

/** RX-11: a monitored project - prepared, rendering in real time for 10 s - and nobody touches RECEIVE. */
Conn monitoredWithoutReceive (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& id)
{
    const double t = epoch();
    auto p = load (fm, format, id, 48000.0, 512);
    p->prepareToPlay (48000.0, 512);
    juce::MidiBuffer notes;                    // the performer plays; that is not RECEIVE
    notes.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
    render (*p, 10.0, true, notes);
    p->releaseResources();
    p.reset();
    pump (1.0);
    return connections (t);
}

void lifecycle (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& id)
{
    std::printf ("%s RECEIVE\n", format.toRawUTF8());
    // RX-10: everything a host does without the user asking for the radio
    double t = epoch();
    for (int k = 0; k < 3; ++k) { auto p = load (fm, format, id, 48000.0, 512); if (p != nullptr) { (void) p->getParameters().size(); (void) p->getName(); } pump (0.4); }
    { auto p = load (fm, format, id, 48000.0, 512); p->prepareToPlay (48000.0, 512); pump (1.5); p->releaseResources(); pump (0.5); }
    { auto p = load (fm, format, id, 48000.0, 512); p->prepareToPlay (48000.0, 512); render (*p, 4.0, false); pump (2.0); p->releaseResources(); }
    { auto p = load (fm, format, id, 48000.0, 512); setOffline (*p, format); p->prepareToPlay (48000.0, 512); render (*p, 3.0, true); p->releaseResources(); }
    juce::MemoryBlock saved;
    { auto p = load (fm, format, id, 48000.0, 512); p->getParameters()[0]->setValue (0.6f); p->getStateInformation (saved); }
    { auto p = load (fm, format, id, 48000.0, 512); p->setStateInformation (saved.getData(), (int) saved.getSize()); p->prepareToPlay (48000.0, 512); render (*p, 2.0, true); }
    pump (1.0);
    check (connections (t).opens == 0, "RX-10 scan-like x3, prepare/release, fast rendering, offline rendering, restore + real time: " + str (connections (t)));

    const auto monitored = monitoredWithoutReceive (fm, format, id);
    check (monitored.opens == 0, "RX-11 monitored project, 10 s in real time with notes played, no RECEIVE: " + str (monitored));

    // RX-12..RX-15 with one instance
    auto p = load (fm, format, id, 48000.0, 512);
    p->prepareToPlay (48000.0, 512);
    render (*p, 1.0, true);
    t = epoch();
    const float peak = render (*p, 3.0, true, press());
    auto c = connections (t);
    check (c.opens == 1 && c.firstOpen - t <= 0.6 && peak > 0.0f, "RX-12 RECEIVE (mapped CC) while rendering: " + str (c) + ", first " + juce::String (c.firstOpen - t, 2) + " s after the gesture (limit 0.6); sound (peak " + juce::String (peak, 3) + ")");

    const double stopped = epoch();
    pump (6.5);
    c = connections (t);
    check (c.closes == c.opens && c.lastClose > 0 && c.lastClose - stopped <= 6.5, "RX-13 callbacks stop: closed " + juce::String (c.lastClose - stopped, 2) + " s later (" + str (c) + ")");
    t = epoch();
    render (*p, 2.0, true);
    check (connections (t).opens == 1, "RX-13 callbacks resume: reconnected without a new gesture (" + str (connections (t)) + ")");

    t = epoch();
    render (*p, 3.0, true, press());
    pump (1.0);
    c = connections (t);
    check (c.opens == 0 && c.closes == 1, "RX-14 RECEIVE off: closed, nothing new over 3 s of rendering (" + str (c) + ")");

    t = epoch();
    for (int k = 0; k < 5; ++k) { render (*p, 1.5, true, press()); render (*p, 1.0, true, press()); }
    pump (1.0);
    c = connections (t);
    check (c.opens == 5 && c.closes == 5, "RX-15 five on/off cycles: " + str (c));

    // RX-16: restore into an instance that is receiving
    render (*p, 1.5, true, press());
    t = epoch();
    double t0 = juce::Time::getMillisecondCounterHiRes();
    p->setStateInformation (saved.getData(), (int) saved.getSize());
    const double restoreMs = msSince (t0);
    render (*p, 3.0, true);
    pump (0.5);
    c = connections (t);
    check (c.opens == 0 && c.closes == 1 && restoreMs < 100.0, "RX-16 restore while receiving: closed, RECEIVE off, no reconnection over 3 s (" + str (c) + "; restore took " + juce::String (restoreMs, 1) + " ms)");
    render (*p, 1.0, true, press());           // RECEIVE was off: this press turns it on again
    t = epoch();
    render (*p, 1.0, true);
    check (connections (t - 1.2).opens == 1, "RX-16 after restore, a new gesture connects again (" + str (connections (t - 1.2)) + ")");

    // RX-20: PANIC (CC 120)
    {
        juce::MidiBuffer panic;
        panic.addEvent (juce::MidiMessage::allSoundOff (1), 0);
        t = epoch();
        render (*p, 3.0, true, panic);
        pump (0.5);
        c = connections (t);
        check (c.opens == 0 && c.closes == 1, "RX-20 PANIC (CC 120) while receiving: closed, RECEIVE off, nothing over 3 s (" + str (c) + ")");
    }
    p.reset();
    pump (0.5);

    // RX-17: in flight, toward a server that never answers (station slot 3 = /silent)
    for (int k = 0; k < 3; ++k)
    {
        auto q = load (fm, format, id, 48000.0, 512);
        tuneTo (*q, 2);
        q->prepareToPlay (48000.0, 512);
        render (*q, 0.5, true);
        t = epoch();
        render (*q, 1.0, true, press());
        const bool connecting = connections (t).opens == 1;
        juce::String how;
        double ms = 0;
        t0 = juce::Time::getMillisecondCounterHiRes();
        if (k == 0) { how = "RECEIVE off"; render (*q, 0.1, true, press()); }   // the gesture is a request the timer acts on: no call to time, only the outcome
        if (k == 1) { how = "restore"; q->setStateInformation (saved.getData(), (int) saved.getSize()); ms = msSince (t0); }
        if (k == 2) { how = "destroy"; q.reset(); ms = msSince (t0); }
        if (q != nullptr) render (*q, 2.5, true);
        else pump (2.5);
        check (connecting && ms < (k == 2 ? 1000.0 : 150.0) && connections (t).opens == 1,
               "RX-17 mid-connect to a silent server, then " + how + (k == 0 ? juce::String (":") : ": returned in " + juce::String (ms, 1) + " ms,") + " no later connection (" + juce::String (connections (t).opens) + " opened)");
    }

    // RX-18: the gesture during an offline render
    {
        auto q = load (fm, format, id, 48000.0, 512);
        setOffline (*q, format);
        q->prepareToPlay (48000.0, 512);
        t = epoch();
        render (*q, 4.0, true, press());
        q->releaseResources();
        pump (0.5);
        check (connections (t).opens == 0, "RX-18 RECEIVE during an offline render (paced, 4 s): " + str (connections (t)));
    }

    // RX-19: two instances
    {
        auto a = load (fm, format, id, 48000.0, 512), b = load (fm, format, id, 48000.0, 512);
        a->prepareToPlay (48000.0, 512);
        b->prepareToPlay (48000.0, 512);
        t = epoch();
        render ({ a.get(), b.get() }, 2.0, true, { press(), {} });
        check (connections (t).opens == 1, "RX-19 two instances, RECEIVE on one: " + str (connections (t)));
        t = epoch();
        render ({ a.get(), b.get() }, 2.0, true, { {}, press() });
        check (connections (t).opens == 1, "RX-19 RECEIVE on the second as well: one more (" + str (connections (t)) + ")");
        t = epoch();
        a.reset();
        render (*b, 2.0, true);
        c = connections (t);
        check (c.closes == 1 && c.opens == 0, "RX-19 destroying the first closes only its own (" + str (c) + ")");
        b.reset();
        pump (1.0);
    }

    // RX-22: PANIC and a RECEIVE toggle in the same block, from RECEIVE off: PANIC wins whatever the order in the block
    for (int order = 0; order < 2; ++order)
    {
        auto q = load (fm, format, id, 48000.0, 512);
        q->prepareToPlay (48000.0, 512);
        render (*q, 0.5, true);
        juce::MidiBuffer mb;
        const int panicAt = order == 0 ? 2 : 0, pressAt = order == 0 ? 0 : 1;
        mb.addEvent (juce::MidiMessage::controllerEvent (1, receiveCc, 127), pressAt);
        mb.addEvent (juce::MidiMessage::controllerEvent (1, receiveCc, 0), pressAt + 1);
        mb.addEvent (juce::MidiMessage::allSoundOff (1), panicAt);
        t = epoch();
        render (*q, 3.0, true, mb);
        check (connections (t).opens == 0, juce::String ("RX-22 ") + (order == 0 ? "toggle then PANIC" : "PANIC then toggle")
                                               + " in one block, from RECEIVE off: RECEIVE stays off (" + str (connections (t)) + ")");
        q.reset();
        pump (0.3);
    }

    // RX-23: a toggle still pending (the timer has not run) when PANIC or a restore arrives: it must not re-grant RECEIVE
    for (int k = 0; k < 2; ++k)
    {
        auto q = load (fm, format, id, 48000.0, 512);
        q->prepareToPlay (48000.0, 512);
        render (*q, 0.5, true);
        t = epoch();
        oneBlock (*q, press());                             // queued; no message-loop pass, so not yet applied
        if (k == 0) oneBlock (*q, panicMidi());             // PANIC in the next block
        else q->setStateInformation (saved.getData(), (int) saved.getSize());
        render (*q, 3.0, true);
        check (connections (t).opens == 0, juce::String ("RX-23 toggle pending, then ") + (k == 0 ? "PANIC in the next block" : "state restore")
                                               + ": no connection over 3 s (" + str (connections (t)) + ")");
        q.reset();
        pump (0.3);
    }

    // RX-24: the RECEIVE control played during an offline render must not leave an authorisation for real time
    {
        auto q = load (fm, format, id, 48000.0, 512);
        setOffline (*q, format, true);
        q->prepareToPlay (48000.0, 512);
        t = epoch();
        render (*q, 2.0, true, press());
        q->releaseResources();
        setOffline (*q, format, false);
        q->prepareToPlay (48000.0, 512);
        render (*q, 3.0, true);
        check (connections (t).opens == 0, "RX-24 RECEIVE pressed during an offline render, then 3 s in real time: " + str (connections (t)));
        t = epoch();
        render (*q, 2.0, true, press());
        check (connections (t).opens == 1, "RX-24 a real-time press afterwards still connects (" + str (connections (t)) + ")");
        q.reset();
        pump (0.5);
    }

    // RX-25: restoring a state saved before RECEIVE existed (PR #17 build: no mapping fields) clears the mapping
    {
        const auto old = fixture (format);
        if (old.isEmpty()) check (false, "RX-25 fixture missing: " + fixtures.getFullPathName());
        else
        {
            auto q = load (fm, format, id, 48000.0, 512);     // constructed with the test mapping (CC 102)
            q->setStateInformation (old.getData(), (int) old.getSize());
            q->prepareToPlay (48000.0, 512);
            render (*q, 0.5, true);
            t = epoch();
            render (*q, 3.0, true, press());
            check (connections (t).opens == 0, "RX-25 after restoring a pre-RECEIVE state, the formerly mapped CC does nothing (" + str (connections (t)) + ")");
            q->setStateInformation (saved.getData(), (int) saved.getSize());   // a current state carries the mapping again
            t = epoch();
            render (*q, 2.0, true, press());
            check (connections (t).opens == 1, "RX-25 restoring a current state brings the mapping back: one connection (" + str (connections (t)) + ")");
            q.reset();
            pump (0.5);
        }
    }

    int answered = 0, answeredClosed = 0;
    for (const auto& line : juce::StringArray::fromLines (serverLog.loadFileAsString()))
    {
        if (line.contains ("/silent")) continue;        // (the silent server's handler is asleep, so it never logs a close)
        if (line.startsWith ("open ")) ++answered;
        if (line.startsWith ("close ")) ++answeredClosed;
    }
    check (answered == answeredClosed, "no stream connection left open overall (" + juce::String (answered) + " opened, " + juce::String (answeredClosed) + " closed)");
}

// ---- PX-07 (docs/p1/PANIC-FIX.md): CC 120 while a station plays through the bundle as built -----------------------------
/** Plays `seconds` in real time, `block` samples at a time, pumping the message loop between blocks; `first` is the first
    block's MIDI. Appends each sample's larger magnitude of the two channels to `out`, if given. Returns the peak. */
float play (juce::AudioPluginInstance& p, double fs, int block, double seconds, const juce::MidiBuffer& first = {}, std::vector<float>* out = nullptr)
{
    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    float peak = 0;
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    const int blocks = (int) std::ceil (seconds * fs / block);
    for (int b = 0; b < blocks; ++b)
    {
        buffer.clear();
        midi.clear();
        if (b == 0) midi = first;
        p.processBlock (buffer, midi);
        for (int i = 0; i < block; ++i)
        {
            const float v = std::max (std::abs (buffer.getSample (0, i)), std::abs (buffer.getSample (1, i)));
            peak = std::max (peak, v);
            if (out != nullptr) out->push_back (v);
        }
        const double due = t0 + 1000.0 * (b + 1) * block / fs;
        while (juce::Time::getMillisecondCounterHiRes() < due) juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
    }
    return peak;
}
/** Plays until a quarter of a second holds sound, at most `limit` seconds. */
bool sounding (juce::AudioPluginInstance& p, double fs, int block, double limit)
{
    for (double t = 0; t < limit; t += 0.25) if (play (p, fs, block, 0.25) > 1.0e-3f) return true;
    return false;
}
void panicHosted (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& id)
{
    for (const auto& [fs, block] : { std::pair<double, int> { 48000.0, 64 }, std::pair<double, int> { 44100.0, 512 } })
    {
        auto p = load (fm, format, id, fs, block);
        if (p == nullptr) { check (false, "PX-07 " + format + " loads"); return; }
        p->prepareToPlay (fs, block);
        juce::AudioProcessorParameter* model = nullptr, *feedback = nullptr;
        for (auto* q : p->getParameters()) { if (q->getName (16) == "MODEL") model = q; if (q->getName (16) == "FEEDBACK") feedback = q; }
        if (model == nullptr || feedback == nullptr) { check (false, "PX-07 " + format + " has MODEL and FEEDBACK"); return; }
        play (*p, fs, block, 0.5, press());                 // RECEIVE: the mapped control
        int sounded = 0;
        for (int m = 0; m < wildband::kNumModels; ++m)
            for (const float fb : { 0.55f, 1.0f })
            {
                model->setValue ((float) m / (float) (wildband::kNumModels - 1));
                feedback->setValue (fb);
                const juce::String what = "PX-07 " + format + " " + juce::String (fs / 1000.0, 1) + " kHz / " + juce::String (block) + ", " + wildband::modelNames[m]
                                        + ", DISSOLVE half and half, FEEDBACK " + juce::String (fb, 2) + ", CC 120";
                if (! sounding (*p, fs, block, 8.0)) { check (false, what + ": INCONCLUSIVE, the station was not heard within 8 s"); play (*p, fs, block, 0.5, press()); continue; }
                play (*p, fs, block, 1.0);
                juce::MidiBuffer cc;
                cc.addEvent (juce::MidiMessage::allSoundOff (1), block - 1);       // on the block's last sample: the whole block must be silent
                std::vector<float> out;
                play (*p, fs, block, 1.0, cc, &out);
                int64_t nonZero = 0;
                float early = 0, late = 0;
                double lastMs = -1;
                for (size_t k = 0; k < out.size(); ++k)
                    if (out[k] != 0.0f)
                    {
                        ++nonZero;
                        lastMs = 1000.0 * (double) k / fs;
                        float& part = (double) k < 0.1 * fs ? early : late;
                        part = std::max (part, out[k]);
                    }
                sounded += nonZero > 0;
                check (nonZero == 0, what + ": 1 s from the CC 120 block, " + (nonZero == 0 ? juce::String ("every sample 0.0")
                                       : juce::String (nonZero) + " non-zero samples, first 0.1 s peak " + juce::String (early, 5) + ", after it " + juce::String (late, 5) + ", the last at " + juce::String (lastMs, 1) + " ms"));
                const double t = epoch();
                play (*p, fs, block, 0.25, press());              // RECEIVE again, explicitly
                const bool back = sounding (*p, fs, block, 6.0);
                const auto c = connections (t);
                check (back && c.opens >= 1, what + ": after a RECEIVE press, " + str (c) + ", sound " + (back ? "again" : "NOT heard") + " within 6 s");
            }
        std::printf ("PX-07 %s %.1f kHz / %d: %d of %d cases not silent\n", format.toRawUTF8(), fs / 1000.0, block, sounded, 2 * wildband::kNumModels);
        p->releaseResources();
    }
}
// ---- the editor through hosting (docs/p1/PLUGIN-UI.md): its size, closing and reopening, two at once, and its pixels
struct EditorWindow final : juce::DocumentWindow
{
    explicit EditorWindow (juce::Component& c, int x) : DocumentWindow ("WILDBAND hosted editor", juce::Colours::black, 0)
    {
        setUsingNativeTitleBar (true);
        setContentNonOwned (&c, true);
        setTopLeftPosition (x, 80);
        setVisible (true);
    }
    void closeButtonPressed() override {}
};
juce::File editorShots;
int expectedWidth = 1290, expectedHeight = 788;      // 1260 wide since DRIFT's sockets (A68), 1290 since LOOP's PLAY (A69)
void editorHosted (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& id)
{
    auto p = load (fm, format, id, 48000.0, 512);
    if (p == nullptr) { check (false, format + " loads"); return; }
    p->prepareToPlay (48000.0, 512);
    auto* editor = p->createEditorAndMakeActive();
    if (editor == nullptr) { check (false, format + " has an editor"); return; }
    {
        EditorWindow w (*editor, 60);
        pump (1.5);
        const int width = editor->getWidth(), height = editor->getHeight();
        check (width == expectedWidth && height == expectedHeight, format + " editor through hosting: " + juce::String (width) + " x " + juce::String (height) + " (expected " + juce::String (expectedWidth) + " x " + juce::String (expectedHeight) + ")");
        if (editorShots != juce::File())
        {
            const auto file = editorShots.getChildFile (format + "-hosted-editor.png");
            const int colours = captureWindow (*editor, file.getFullPathName());
            check (colours > 100, format + " hosted window drawn into " + file.getFileName() + " by AppKit (cacheDisplayInRect, this process's window only): " + juce::String (colours) + " distinct colours");
        }
        w.clearContentComponent();
    }
    delete editor;
    bool reopened = true;
    for (int k = 0; k < 3; ++k)
    {
        auto* again = p->createEditorAndMakeActive();
        if (again == nullptr) { reopened = false; break; }
        EditorWindow w (*again, 60);
        pump (0.4);
        reopened = reopened && again->getWidth() == expectedWidth && again->getHeight() == expectedHeight;
        w.clearContentComponent();
        delete again;
        pump (0.2);
    }
    check (reopened, format + " editor closed and opened again three times, the same size each time");
    auto q = load (fm, format, id, 48000.0, 512);
    if (q != nullptr)
    {
        q->prepareToPlay (48000.0, 512);
        auto* first = p->createEditorAndMakeActive();
        auto* second = q->createEditorAndMakeActive();
        EditorWindow w1 (*first, 40), w2 (*second, 1100);
        pump (1.0);
        check (first->getWidth() == expectedWidth && second->getWidth() == expectedWidth, format + " two instances, both editors open at once");
        w1.clearContentComponent();
        w2.clearContentComponent();
        delete first;
        delete second;
        q->releaseResources();
    }
    p->releaseResources();
}
// ---- A63 (the owner's audition of p2-routing-6): Shift, Escape and DEPTH in the hosted editor, by AppKit events posted to
// this process's queue, as the hardware's are. The plug-in is another binary: its patch field and DEPTH strip are found from
// the editor's layout (src/Plugin.cpp, resized(): 1290 x 1198), checked by control drags; the patch is read from its state.
juce::MemoryBlock saved (juce::AudioPluginInstance& p);
wildband::Graph graphOf (const juce::String& format, juce::AudioPluginInstance& p)
{
    const auto x = stateOf (format, saved (p));
    const std::string t = x != nullptr ? x->getStringAttribute ("explicitPatch").toStdString() : std::string();
    return wildband::playedOf (wildband::restorePatch (&t, wildband::Legacy {}, false)).graph;
}
/** A72 (A73): the first control input on the field's first input line other than `u` */
int U2Of (int u, int per)
{
    using namespace wildband;
    for (int i = 0; i < per && i < kNumInputs; ++i) { const int in = ui::PatchBay::kRow[kFirstInput + i]; if (ports[in].type == PortType::CV && in != u) return in; }
    return -1;
}
void editorGestures (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& id)
{
    using namespace wildband;
    auto p = load (fm, format, id, 48000.0, 512);
    if (p == nullptr) { check (false, format + " loads"); return; }
    p->prepareToPlay (48000.0, 512);
    auto* editor = p->createEditorAndMakeActive();
    if (editor == nullptr) { check (false, format + " has an editor"); return; }
    {
        EditorWindow w (*editor, 60);
        native::activate();
        w.setAlwaysOnTop (true);
        w.toFront (true);
        for (int k = 0; k < 50 && ! w.isActiveWindow(); ++k) pump (0.1);
        pump (1.0);
        void* view = w.getPeer()->getNativeHandle();
        native::watch();
        const long foreign0 = native::foreign();
        const juce::Rectangle<float> field (12, 998, 1266, 188 + ui::PatchBay::extraHeight());      // A72: and the wrapped lines;      // the patch field in the 1290 x 1198 editor (A69; A68 left 956 wide, the 980 editor's)
        ui::PatchBay geometry;
        geometry.setSize ((int) field.getWidth(), (int) field.getHeight());
        auto inWindow = [&] (juce::Point<float> q) { return w.getLocalPoint (editor, q); };
        auto at = [&] (int port) { return inWindow (geometry.socket (port) + field.getPosition()); };
        auto plugAt = [&] (int from, int to, int end) {
            const auto path = ui::PatchBay::cable (geometry.socket (from), geometry.socket (to));
            auto along = [&] (float d) { return path.getPointAlongPath (end == from ? d : path.getLength() - d); };
            for (float d = 16.0f; d <= 30.0f; d += 1.0f) if (geometry.socketAt (along (d)) < 0) return inWindow (along (d) + field.getPosition());
            return inWindow (along (22.0f) + field.getPosition()); };
        const auto space = inWindow ({ field.getX() + 1.0f, field.getY() + 0.5f * (geometry.socket (ui::PatchBay::kRow[kFirstInput - 1]).y + geometry.socket (ui::PatchBay::kRow[kFirstInput]).y) });      // between the rows (A72)
        auto send = [&] (native::Mouse m, juce::Point<float> q, bool shift) { native::mouse (view, m, q.x, q.y, shift); pump (0.015); };
        bool hostKeys = false;      // the host takes the keyboard back during the drag (its own view first), as a DAW may
        int strokes = 0;
        auto stroke = [&] (juce::Point<float> a, juce::Point<float> b, int shiftFrom = -1, int shiftTo = 99, bool escape = false, bool interfere = false)
        {
            const juce::String n = format + " stroke " + juce::String (++strokes);
            const long foreignBefore = native::foreign();
            native::traceMark ((n + " begins").toRawUTF8());
            bool held = false;
            auto shiftAt = [&] (int i) { const bool want = shiftFrom >= 0 && i >= shiftFrom && i < shiftTo; if (want != held) { native::shift (view, want); held = want; pump (0.015); } return want; };
            send (native::move, a, false);
            send (native::down, a, shiftAt (0));
            for (int i = 1; i <= 12; ++i)
            {
                send (native::drag, a + (b - a) * ((float) i / 12.0f), shiftAt (i));
                if (hostKeys && i == 5) native::keysToHost (view);
                if (escape && i == 9) { std::printf ("  ....  %s: Escape pressed; keys go to %s\n", format.toRawUTF8(), native::responder (view)); native::escape (view, held); pump (0.015); }
                if (interfere && i == 6) send (native::move, a + (b - a) * 0.5f, held);      // A66: what the physical mouse did during A65's runs, posted here
            }
            send (native::up, b, shiftAt (13));
            if (held) { native::shift (view, false); pump (0.015); }
            native::traceMark ((n + " released").toRawUTF8());
            pump (0.6);
            if (native::foreign() != foreignBefore) std::printf ("  ....  %s: crossed by %ld events from the physical mouse or keyboard\n", n.toRawUTF8(), native::foreign() - foreignBefore);
            if (native::tracing()) native::traceMark ((n + " ends: " + juce::String (wildband::savePatch (graphOf (format, *p), true))).toRawUTF8());
        };
        auto click = [&] (juce::Point<float> q) { send (native::move, q, false); send (native::down, q, false); send (native::up, q, false); pump (0.6); };
        const juce::MemoryBlock before = saved (*p);
        const Graph g0 = graphOf (format, *p);
        auto reset = [&] { p->setStateInformation (before.getData(), (int) before.getSize()); pump (0.6); return graphOf (format, *p) == g0; };
        auto local4 = [&] { const Graph g = graphOf (format, *p); return g.contains (kLocalAudioOut, kMixerIn4) && g.cablesInto (kMixerIn4) == 1; };

        // Escape: a control drag, the same drag with Escape, the control again; Escape is judged only between two controls that pass
        stroke (at (kLocalAudioOut), at (kMixerIn4));
        const bool c1 = local4();
        bool ok = reset();
        stroke (at (kLocalAudioOut), at (kMixerIn4), -1, 99, true);
        const bool unchanged = graphOf (format, *p) == g0;
        ok = reset() && ok;
        stroke (at (kLocalAudioOut), at (kMixerIn4));
        const bool c2 = local4();
        ok = reset() && ok;
        std::printf ("  ....  %s: the control before the Escape drag %s, after it %s; each state restored %s\n", format.toRawUTF8(), c1 ? "made" : "NOT made", c2 ? "made" : "NOT made", ok ? "yes" : "NO");
        check (c1 && c2 && ok, format + " hosted editor, control: a drag by AppKit events from LOCAL OUT onto MIXER IN 4 makes that cable, before and after the Escape drag, and the state restores");
        check (c1 && c2 && ok && unchanged, format + " hosted editor: Escape during the same drag, released on MIXER IN 4: no cable made, the patch as it was" + juce::String (c1 && c2 && ok ? "" : " (not established)"));
        hostKeys = true;
        stroke (at (kLocalAudioOut), at (kMixerIn4), -1, 99, true);
        hostKeys = false;
        const bool unchangedHost = graphOf (format, *p) == g0;
        ok = reset() && ok;
        check (c1 && c2 && ok && unchangedHost, format + " hosted editor: the same, with the host's own view taking the keyboard during the drag: Escape still cancels, no cable made" + juce::String (c1 && c2 && ok ? "" : " (not established)"));

        // Shift: held from before the press and let go just before the button; pressed after the drag has picked a cable up
        stroke (at (kResAudioOut), at (kMixerIn4));
        Graph g = graphOf (format, *p);
        const bool res4 = g.contains (kResAudioOut, kMixerIn4) && g.cablesInto (kMixerIn4) == 1;
        stroke (at (kLocalAudioOut), at (kMixerIn4), 0, 12);
        g = graphOf (format, *p);
        check (res4 && g.cablesInto (kMixerIn4) == 2 && g.contains (kLocalAudioOut, kMixerIn4) && g.contains (kResAudioOut, kMixerIn4),
               format + " hosted editor: RESONATOR OUT onto MIXER IN 4, then LOCAL OUT onto it with Shift held from before the press and let go just before the button: summed, both kept");
        stroke (at (kMixerIn4), at (kLoopAudioOut), 3);
        g = graphOf (format, *p);
        check (res4 && g.cablesInto (kMixerIn4) == 3 && g.contains (kLoopAudioOut, kMixerIn4) && g.contains (kLocalAudioOut, kMixerIn4) && g.contains (kResAudioOut, kMixerIn4),
               format + " hosted editor: from MIXER IN 4's own socket, Shift pressed after 3 moves (its cable already picked up), up to LOOP OUT: a third source summed, the two kept");
        ok = reset();

        // DEPTH (G7): the strip is laid out above the field (1290 wide, A69: the slider from x 266, 732 wide, its value box the last 58,
        // so its track's middle at 603; its row from y 964, below DRIFT's knobs)
        auto is = [] (float a, float b) { return std::abs (a - b) < 1.0e-4f; };
        auto depthOf = [&] (int from, int to) { const Graph h = graphOf (format, *p); for (int i = 0; i < h.size(); ++i) if (h[i].from == from && h[i].to == to) return h[i].depth; return 99.0f; };
        const float sy = 964.0f + 13.0f;
        stroke (at (kRadioActivityOut), at (kResExciteIn));
        const bool made = is (depthOf (kRadioActivityOut, kResExciteIn), 1.0f);
        click (inWindow ({ 603.0f, sy }));
        const float zero = depthOf (kRadioActivityOut, kResExciteIn);
        click (inWindow ({ 267.0f, sy }));
        const float minus = depthOf (kRadioActivityOut, kResExciteIn);
        check (made && std::abs (zero) <= 0.02f && is (minus, -1.0f), format + " hosted editor, G7: RADIO HITS > STRIKE made and selected; its DEPTH strip, clicked at its middle and at its left end: "
                                                                   + juce::String (juce::roundToInt (zero * 100)) + " %, then " + juce::String (juce::roundToInt (minus * 100)) + " %");
        stroke (at (kRadioLevelOut), at (kResShapeIn));
        click (inWindow ({ 939.0f, sy }));      // the track's right end: 266 + 732 - 58 (A69; 909 at 1260 wide)
        const float plus = depthOf (kRadioLevelOut, kResShapeIn);
        check (made && is (plus, 1.0f) && is (depthOf (kRadioActivityOut, kResExciteIn), -1.0f) && graphOf (format, *p).contains (kRadioLevelOut, kResShapeIn),
               format + " hosted editor: a second control cable, RADIO LEVEL > SHAPE, its DEPTH clicked at the right end (+100 %): each keeps its own");
        stroke (plugAt (kRadioActivityOut, kResExciteIn, kRadioActivityOut), at (kRadioLevelOut));
        g = graphOf (format, *p);
        check (made && g.contains (kRadioLevelOut, kResExciteIn) && ! g.contains (kRadioActivityOut, kResExciteIn) && is (depthOf (kRadioLevelOut, kResExciteIn), -1.0f),
               format + " hosted editor, G7: the plug at RADIO HITS dragged onto RADIO LEVEL: the cable comes from LEVEL, at -100 %");
        const Graph moved = graphOf (format, *p);
        if (editorShots != juce::File()) captureWindow (*editor, editorShots.getChildFile (format + "-depth-selected.png").getFullPathName());      // for a look, not a check
        stroke (plugAt (kRadioLevelOut, kResExciteIn, kRadioLevelOut), space, -1, 99, true);
        check (made && graphOf (format, *p) == moved, format + " hosted editor: the same plug carried into empty space, Escape before the release: the cable stays, at -100 %");
        const juce::MemoryBlock kept = saved (*p);
        ok = reset() && ok;
        p->setStateInformation (kept.getData(), (int) kept.getSize());
        pump (0.6);
        check (made && graphOf (format, *p) == moved, format + " hosted editor: the state saved and restored: LEVEL > STRIKE at -100 %, LEVEL > SHAPE at +100 %");
        ok = reset() && ok;

        // A72's wrapped lines (the owner's review, A73): cables between the outputs and both input lines, made from each end;
        // one carried by its plug from the second line to the first; the last input of the first line and the first of the
        // second pressed and released 1 px inside their reach, toward the other line; then the state saved and restored
        if (ui::PatchBay::linesOf (false) < 2) check (false, format + " hosted editor: INCONCLUSIVE, the inputs are on one line");
        else
        {
            const int per = ui::PatchBay::perLineOf (false);
            auto inputAt = [] (int index) { return ui::PatchBay::kRow[kFirstInput + index]; };
            int U = -1, L = -1;
            for (int i = 0; i + per < kNumInputs && U < 0; ++i)
                if (ports[inputAt (i)].type == PortType::CV && ports[inputAt (i + per)].type == PortType::CV) { U = inputAt (i); L = inputAt (i + per); }
            const int last1 = inputAt (per - 1), first2 = inputAt (per);
            auto outputFor = [] (int in) { const Graph e; for (int i = 0; i < kFirstInput; ++i) if (e.check (ui::PatchBay::kRow[i], in) == ConnectError::None) return ui::PatchBay::kRow[i]; return -1; };
            auto reachOf = [&] (int port, float dy) { float r = 0; while (r < 40.0f && geometry.socketAt (geometry.socket (port) + juce::Point<float> (0, dy * (r + 0.05f))) == port) r += 0.05f; return r; };
            auto near = [&] (int port, float dy) { return inWindow (geometry.socket (port) + juce::Point<float> (0, dy * (reachOf (port, dy) - 1.0f)) + field.getPosition()); };
            const int o1 = outputFor (last1), o2 = outputFor (first2);
            if (U < 0 || U2Of (U, per) < 0 || o1 < 0 || o2 < 0 || g0.cablesInto (last1) > 0 || g0.contains (o2, first2) || g0.cablesInto (U2Of (U, per)) > 0)      // first2 may have another's cable, which the release replaces (A74: ROOM's DELAY IN)
                check (false, format + " hosted editor: INCONCLUSIVE, the wrapped lines' inputs are not free in the instance's patch");
            else {
            stroke (at (kDriftAOut), at (L));
            stroke (at (U), at (kDriftBOut));
            const Graph a = graphOf (format, *p);
            stroke (plugAt (kDriftAOut, L, L), at (U2Of (U, per)));
            const Graph b = graphOf (format, *p);
            stroke (near (last1, 1.0f), at (o1));      // pressed toward the second line
            stroke (at (o2), near (first2, -1.0f));      // released toward the first
            const Graph made = graphOf (format, *p);
            const bool cross = a.contains (kDriftAOut, L) && a.contains (kDriftBOut, U) && b.contains (kDriftAOut, U2Of (U, per)) && ! b.contains (kDriftAOut, L)
                               && made.contains (o1, last1) && made.contains (o2, first2);
            check (cross, format + " hosted editor, the wrapped lines: DRIFT A onto " + ports[L].id + " (line 2) and " + ports[U].id
                          + " (line 1) onto DRIFT B, made; the first carried by its plug at line 2 onto " + ports[U2Of (U, per)].id + " (line 1); "
                          + ports[last1].id + " (the end of line 1) pressed and " + ports[first2].id + " (the start of line 2) released, 1 px inside their reach toward the other line: each cable made");
            const juce::MemoryBlock wrapped = saved (*p);
            ok = reset() && ok;
            p->setStateInformation (wrapped.getData(), (int) wrapped.getSize());
            pump (0.6);
            check (cross && graphOf (format, *p) == made, format + " hosted editor, the wrapped lines: the state saved and restored, every cable between the lines as made");
            ok = reset() && ok;
            }
        }

        // A66, the controlled reproduction of A65's interference: one mouse-moved event posted inside a drag (recorded, not
        // judged: it is about the harness's precondition, not the product). A real hand cannot send one while it holds the button.
        stroke (at (kLocalAudioOut), at (kMixerIn4), -1, 99, false, true);
        const bool madeCrossed = local4();
        ok = reset() && ok;
        stroke (at (kLocalAudioOut), at (kMixerIn4));
        const bool madeClean = local4();
        ok = reset() && ok;
        std::printf ("  ....  %s: controlled interference (A66): a drag LOCAL OUT > MIXER IN 4 with one mouse-moved event posted at its 6th of 12 moves: the cable %s; the same drag without it: %s\n",
                     format.toRawUTF8(), madeCrossed ? "made" : "NOT made", madeClean ? "made" : "NOT made");
        check (ok, format + " hosted editor: its state put back as found after each part");
        if (native::foreign() != foreign0)
        {
            ++interrupted;
            std::printf ("  ....  %s: INTERRUPTED: %ld events from the physical mouse or keyboard arrived during the posted gestures\n", format.toRawUTF8(), native::foreign() - foreign0);
        }
        w.clearContentComponent();
    }
    delete editor;
    p->releaseResources();
}
// ---- MC-04 (docs/p1/MIDI-TARGETS.md): an older build restores the newer build's state and never reinterprets a mapping
/** The WILDBAND element inside a hosted VST3 state (JUCE's VST3PluginState: the plug-in's own state, base64, in IComponent). */
std::unique_ptr<juce::XmlElement> wildbandOf (const juce::MemoryBlock& hosted)
{
    const auto outer = juce::AudioProcessor::getXmlFromBinary (hosted.getData(), (int) hosted.getSize());
    if (outer == nullptr || outer->getChildByName ("IComponent") == nullptr) return {};
    juce::MemoryBlock component;
    if (! component.fromBase64Encoding (outer->getChildByName ("IComponent")->getAllSubText().trim())) return {};
    return juce::AudioProcessor::getXmlFromBinary (component.getData(), (int) component.getSize());
}
/** The same hosted state, with the plug-in's own state replaced by `x`. */
juce::MemoryBlock withWildband (const juce::MemoryBlock& hosted, const juce::XmlElement& x)
{
    auto outer = juce::AudioProcessor::getXmlFromBinary (hosted.getData(), (int) hosted.getSize());
    juce::MemoryBlock component, out;
    juce::AudioProcessor::copyXmlToBinary (x, component);
    if (outer == nullptr || outer->getChildByName ("IComponent") == nullptr) return {};
    outer->getChildByName ("IComponent")->deleteAllTextElements();
    outer->getChildByName ("IComponent")->addTextElement (component.toBase64Encoding());
    juce::AudioProcessor::copyXmlToBinary (*outer, out);
    return out;
}
void mapCompat (juce::AudioPluginFormatManager& fm, const juce::String& newer, const juce::String& older)
{
    juce::StringArray numbered;      // format 1 as 46a5101 writes it: every target by a controller, the actions also by a note
    for (int k = 0; k < 18; ++k) numbered.add ("c" + juce::String (20 + k) + "=" + juce::String (k));
    for (int k = 10; k < 18; ++k) numbered.add ("n" + juce::String (60 + k) + "=" + juce::String (k));
    auto n = load (fm, "VST3", newer, 48000.0, 512), o = load (fm, "VST3", older, 48000.0, 512);
    if (n == nullptr || o == nullptr) { check (false, "MC-04 both VST3 bundles load"); return; }
    juce::MemoryBlock s0, s1, s2;
    n->getStateInformation (s0);
    auto x = wildbandOf (s0);
    if (x == nullptr) { check (false, "MC-04 the newer build's hosted state holds a WILDBAND state"); return; }
    x->setAttribute ("midiMap", numbered.joinIntoString (" "));
    const auto in = withWildband (s0, *x);
    n->setStateInformation (in.getData(), (int) in.getSize());
    n->getStateInformation (s1);                                    // the newer build's own state, with every target mapped
    const auto nx = wildbandOf (s1);
    check (nx != nullptr && nx->getStringAttribute ("midiMap") == numbered.joinIntoString (" "),
           "MC-04 the newer build (" + newer.fromLastOccurrenceOf ("/", false, false) + ") writes every target; midiTargets "
           + (nx != nullptr && nx->hasAttribute ("midiTargets") ? juce::String ("present") : juce::String ("absent")));
    o->setStateInformation (s1.getData(), (int) s1.getSize());      // a project saved by the newer build, opened by the older one
    o->getStateInformation (s2);
    const auto ox = wildbandOf (s2);
    const auto back = ox != nullptr ? ox->getStringAttribute ("midiMap") : juce::String ("(no state)");
    check (back == numbered.joinIntoString (" "), "MC-04 the older build reads it and writes back the same map in format 1, nothing reinterpreted (" + back.substring (0, 60) + "...)");
    check (ox != nullptr && ! ox->hasAttribute ("midiTargets"), "MC-04 and its state has no midiTargets, so a map it re-saves is the one a newer build reads back");
}
// ---- PI-06 (docs/p1/PANIC-INSTRUMENT.md): CC 120 with LOCAL patched into IN, through the bundles as built ---------------
/** The plug-in's own state inside a hosted one: JUCE's VST3PluginState (IComponent, base64), or the AU's class info (jucePluginState). */
std::unique_ptr<juce::XmlElement> stateOf (const juce::String& format, const juce::MemoryBlock& hosted)
{
    if (format == "VST3") return wildbandOf (hosted);
    const auto data = CFDataCreate (nullptr, static_cast<const UInt8*> (hosted.getData()), (CFIndex) hosted.getSize());
    const auto dict = (CFDictionaryRef) CFPropertyListCreateWithData (nullptr, data, kCFPropertyListImmutable, nullptr, nullptr);
    const auto inner = dict != nullptr ? (CFDataRef) CFDictionaryGetValue (dict, CFSTR ("jucePluginState")) : nullptr;
    return inner != nullptr ? juce::AudioProcessor::getXmlFromBinary (CFDataGetBytePtr (inner), (int) CFDataGetLength (inner)) : nullptr;
}
juce::MemoryBlock withState (const juce::String& format, const juce::MemoryBlock& hosted, const juce::XmlElement& x)
{
    if (format == "VST3") return withWildband (hosted, x);
    juce::MemoryBlock inner, out;
    juce::AudioProcessor::copyXmlToBinary (x, inner);
    const auto data = CFDataCreate (nullptr, static_cast<const UInt8*> (hosted.getData()), (CFIndex) hosted.getSize());
    const auto dict = (CFMutableDictionaryRef) CFPropertyListCreateWithData (nullptr, data, kCFPropertyListMutableContainers, nullptr, nullptr);
    if (dict == nullptr) return {};
    CFDictionarySetValue (dict, CFSTR ("jucePluginState"), CFDataCreate (nullptr, static_cast<const UInt8*> (inner.getData()), (CFIndex) inner.getSize()));
    const auto bytes = CFPropertyListCreateData (nullptr, dict, kCFPropertyListBinaryFormat_v1_0, 0, nullptr);
    out.replaceAll (CFDataGetBytePtr (bytes), (size_t) CFDataGetLength (bytes));
    return out;
}
// ---- ROOM in the built bundles (docs/p1/ROOM.md): RM-14, RM-16; RQ-01's hosted half and RQ-12 ---------------------
/** ROOM on (from the state) with its nine automated by the host: the engine's own samples, as RP-15 is with ROOM off. */
void roomSamples (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& id)
{
    setenv ("WILDBAND_TEST_INPUT", "1", 1);
    const double fs = 48000.0;
    const int block = 256, blocks = (int) (fs * 6.0 / block);
    auto p = load (fm, format, id, fs, block);
    if (p == nullptr) { check (false, "RM-14 " + format + " loads"); return; }
    p->setRateAndBufferSizeDetails (fs, block);
    p->prepareToPlay (fs, block);
    juce::MemoryBlock s0;
    p->getStateInformation (s0);
    auto x = stateOf (format, s0);
    if (x == nullptr) { check (false, "RM-14 " + format + "'s hosted state holds a WILDBAND state"); return; }
    x->setAttribute ("space", 1);
    const auto on = withState (format, s0, *x);
    p->setStateInformation (on.getData(), (int) on.getSize());
    check (latencyOk (*p, fs), "RM-13 " + format + " with ROOM on: the host is told " + juce::String (p->getLatencySamples()) + " samples, as without it");
    juce::AudioProcessorParameter* knob[wildband::kNumParams] = {}, *room[wildband::kNumSpaceParams] = {};
    for (auto* q : p->getParameters())
    {
        for (int i = 0; i < wildband::kNumParams; ++i) if (q->getName (16) == wildband::paramNames[i]) knob[i] = q;
        for (int i = 0; i < wildband::kNumSpaceParams; ++i) if (q->getName (16) == wildband::spaceParamNames[i]) room[i] = q;
    }
    for (auto* q : room) if (q == nullptr) { check (false, "RM-14 " + format + " has ROOM's nine"); return; }
    wildband::Engine engine, off;
    engine.prepare (fs); off.prepare (fs);
    wildband::TestSource source;
    source.prepare (fs);
    wildband::Controls c;
    c.stereo = wildband::Controls::kPlayedStereo; c.strum = wildband::Controls::kPlayedStrum; c.strikeResponse = wildband::Controls::kPlayedStrikeResponse;
    for (int i = 0; i < wildband::kNumParams; ++i) c.p[i] = knob[i]->getValue();
    wildband::apply (wildband::legacyInstrument (wildband::Controls::kPlayedDissolve, 1), c);      // A51: ROOM on, migrated
    const auto roomOff = wildband::legacyInstrument (wildband::Controls::kPlayedDissolve, 0);
    for (int i = 0; i < wildband::kNumSpaceParams; ++i) c.sp[(size_t) i] = room[i]->getValue();
    std::mt19937 rng (57);
    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    std::vector<float> in ((size_t) block), local ((size_t) block), l ((size_t) block), r ((size_t) block), ol ((size_t) block), orr ((size_t) block);
    size_t differ = 0, heard = 0;
    float peak = 0;
    for (int b = 0; b < blocks; ++b)
    {
        if (b > 4 && b % 12 == 0) { const int k = (int) (rng() % wildband::kNumSpaceParams); const float v = (float) (rng() % 17) / 16.0f; room[k]->setValue (v); c.sp[(size_t) k] = v; }
        c.detune = wildband::dial (c.p[wildband::kTune], 6).offCentre;
        auto o = c;
        wildband::apply (roomOff, o);
        for (auto& v : in) v = source.next();
        { const juce::ScopedNoDenormals mode; engine.process (in.data(), in.data(), local.data(), l.data(), r.data(), block, c); off.process (in.data(), in.data(), local.data(), ol.data(), orr.data(), block, o); }
        buffer.clear();
        p->processBlock (buffer, midi);
        for (int i = 0; i < block; ++i)
        {
            differ += ! juce::exactlyEqual (buffer.getSample (0, i), l[(size_t) i]) || ! juce::exactlyEqual (buffer.getSample (1, i), r[(size_t) i]);
            heard += ! juce::exactlyEqual (ol[(size_t) i], l[(size_t) i]);
            peak = std::max (peak, std::abs (l[(size_t) i]));
        }
    }
    check (differ == 0 && heard > 10000 && peak > 0.01f, "RM-14 " + format + " 48.0 kHz: ROOM on from the state, its nine automated by the host: the engine's own samples (" + juce::String ((int) differ)
           + " differ; ROOM off would in " + juce::String ((int) heard) + ", peak " + juce::String (peak, 3) + ")");
    unsetenv ("WILDBAND_TEST_INPUT");
}
/** The first `n` parameters as a host sees them: NAME=id:default:steps. */
juce::StringArray hostedList (juce::AudioPluginInstance& p, int n)
{
    juce::StringArray w;
    for (int i = 0; i < std::min (n, p.getParameters().size()); ++i)
    {
        auto* q = p.getParameters()[i];
        auto* h = dynamic_cast<juce::HostedAudioProcessorParameter*> (q);
        w.add (q->getName (32) + "=" + (h != nullptr ? h->getParameterID() : juce::String ("?")) + ":" + juce::String (q->getDefaultValue(), 4) + ":" + juce::String (q->getNumSteps()));
    }
    return w;
}
/** RQ-12 against an older build's bundles: the first eleven parameters unchanged, and the older VST3 opening a ROOM state. */
void roomCompat (juce::AudioPluginFormatManager& fm, const juce::String& newer, const juce::String& older, const juce::String& au, const juce::String& olderAu)
{
    for (const auto& [format, a, b] : { std::tuple<juce::String, juce::String, juce::String> { "VST3", newer, older }, { "AudioUnit", au, olderAu } })
    {
        if (a.isEmpty() || b.isEmpty()) continue;
        auto n = load (fm, format, a, 48000.0, 512), o = load (fm, format, b, 48000.0, 512);
        if (n == nullptr || o == nullptr) { check (false, "RQ-12 both " + format + " bundles load"); continue; }
        const auto mine = hostedList (*n, 11), theirs = hostedList (*o, 11);
        std::printf ("        %s older %s\n        %s newer %s\n", format.toRawUTF8(), theirs.joinIntoString (" ").toRawUTF8(), format.toRawUTF8(), mine.joinIntoString (" ").toRawUTF8());
        check (theirs.size() == 11 && mine == theirs, "RQ-12 " + format + ": the first eleven parameters (name, ID, default, steps, order) are the older build's");
        check (hostedList (*n, 20).size() == 20 && hostedList (*o, 20)[11] != hostedList (*n, 20)[11], "RQ-12 " + format + ": and ROOM's nine come after them (the older build has " + juce::String (o->getParameters().size()) + " in all, this one " + juce::String (n->getParameters().size()) + ")");
    }
    if (newer.isEmpty() || older.isEmpty()) return;
    auto n = load (fm, "VST3", newer, 48000.0, 512), o = load (fm, "VST3", older, 48000.0, 512);
    if (n == nullptr || o == nullptr) return;
    juce::MemoryBlock s0, s1, s2;
    n->getStateInformation (s0);
    auto x = wildbandOf (s0);
    if (x == nullptr) { check (false, "RM-16 the newer build's hosted state holds a WILDBAND state"); return; }
    wildband::Graph kept = wildband::legacyDefault();
    kept.setDepth (kept.cableInto (wildband::kResShapeIn), wildband::kResShapeIn, -0.4f);       // a change the older build knows
    wildband::Graph sent = kept;
    const bool cabled = sent.connect (wildband::kRadioLevelOut, wildband::kSpaceTimeIn, 0.5f) == wildband::ConnectError::None;
    x->setAttribute ("patch", juce::String (wildband::savePatch (sent, true)));
    x->setAttribute ("midiTargets", "c20=tone c21=space.age n70=next");
    x->setAttribute ("tone", 0.8);
    x->setAttribute ("model", 1);
    x->setAttribute ("space", 1);
    x->setAttribute ("space.time", 0.9);
    const auto in = withWildband (s0, *x);
    n->setStateInformation (in.getData(), (int) in.getSize());
    n->getStateInformation (s1);                                    // the newer build's own state: ROOM on, a cable into space.time, AGE on CC 21
    const auto nx = wildbandOf (s1);
    check (cabled && nx != nullptr && nx->getStringAttribute ("patch") == juce::String (wildband::savePatch (sent, true)) && nx->getIntAttribute ("space") == 1
           && nx->getStringAttribute ("midiTargets") == "c20=tone c21=space.age n70=next" && nx->getStringAttribute ("midiMap") == "c20=3 n70=11",
           "RM-16 the newer build's state: ROOM on, a cable into space.time, AGE on CC 21 by name; format 1 has only TONE and NEXT");
    o->setStateInformation (s1.getData(), (int) s1.getSize());      // a project saved with ROOM, opened by the older build
    o->getStateInformation (s2);
    const auto ox = wildbandOf (s2);
    if (ox == nullptr) { check (false, "RM-16 the older build writes a state back"); return; }
    check (ox->getStringAttribute ("patch") == juce::String (wildband::savePatch (kept, true)), "RM-16 the older build drops only the cable into space.time, and keeps the others and their depths (" + ox->getStringAttribute ("patch") + ")");
    check (ox->getStringAttribute ("midiMap") == "c20=3 n70=11", "RM-16 it keeps its MIDI map: TONE on CC 20, NEXT on note 70 (" + ox->getStringAttribute ("midiMap") + ")");
    check (std::abs (ox->getDoubleAttribute ("tone") - 0.8) < 1.0e-4 && ox->getIntAttribute ("model") == 1, "RM-16 and its eleven parameters (TONE " + juce::String (ox->getDoubleAttribute ("tone"), 3) + ", MODEL " + juce::String (ox->getIntAttribute ("model")) + ")");
}
/** KR-13 (docs/p1/KORUPT.md, section 9): the rollback target opens a project saved with KORUPT on. It keeps what it knows,
    drops KORUPT and plays; the newer build reopening what it re-saved finds KORUPT off. The VST3's hosted state passes as it
    is. The two AUs are registered under two component codes where a host has one, so the plug-in's state passes inside the
    receiving AU's own class info, as a host would hand it. */
void koruptCompat (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& newer, const juce::String& older)
{
    using namespace wildband;
    const juce::String kr = "KR-13 " + format;
    auto n = load (fm, format, newer, 48000.0, 512), o = load (fm, format, older, 48000.0, 512);
    if (n == nullptr || o == nullptr) { check (false, kr + " both bundles load"); return; }
    juce::MemoryBlock s0, s1, s2, s3, o0;
    n->getStateInformation (s0);
    o->getStateInformation (o0);
    auto x = stateOf (format, s0);
    if (x == nullptr) { check (false, kr + " the newer build's hosted state holds a WILDBAND state"); return; }
    Graph kept = legacyDefault();
    kept.setDepth (kept.cableInto (kResShapeIn), kResShapeIn, -0.4f);           // a change the older build knows
    kept.disconnect (kRadioAudioOut, kResAudioIn);                              // LOCAL into IN, so that it sounds without RECEIVE (amended, section 9)
    kept.connect (kLocalAudioOut, kResAudioIn);
    const juce::String patch (savePatch (kept, true));
    const double knobs[kNumKoruptParams] = { 0.3, 0.2, 0.9, 0.1, 0.59 };          // every one away from its default
    const int choices[kNumKoruptChoices] = { 3, 2, 5, 1, 1 };                    // x4, every 4th cycle, /7, the oscillator, vibrato
    x->setAttribute ("patch", patch);
    x->setAttribute ("midiTargets", "c20=tone c50=korupt.rate n70=next");
    x->setAttribute ("tone", 0.8);
    x->setAttribute ("model", 1);
    x->setAttribute ("korupt", 1);
    for (int i = 0; i < kNumKoruptParams; ++i) x->setAttribute (koruptParamIds[i], knobs[i]);
    for (int i = 0; i < kNumKoruptChoices; ++i) x->setAttribute (koruptChoiceIds[i], choices[i]);
    const auto in = withState (format, s0, *x);
    n->setStateInformation (in.getData(), (int) in.getSize());
    n->getStateInformation (s1);                                    // the newer build's own state, KORUPT on
    const auto nx = stateOf (format, s1);
    bool written = nx != nullptr && nx->getIntAttribute ("korupt") == 1 && nx->getStringAttribute ("patch") == patch && nx->getStringAttribute ("midiTargets") == "c20=tone c50=korupt.rate n70=next"
                   && nx->getStringAttribute ("midiMap") == "c20=3 n70=11" && std::abs (nx->getDoubleAttribute ("tone") - 0.8) < 1.0e-4 && nx->getIntAttribute ("model") == 1;
    for (int i = 0; written && i < kNumKoruptParams; ++i) written = std::abs (nx->getDoubleAttribute (koruptParamIds[i]) - knobs[i]) < 1.0e-4;
    for (int i = 0; written && i < kNumKoruptChoices; ++i) written = nx->getIntAttribute (koruptChoiceIds[i], -1) == choices[i];
    check (written, kr + " control: the newer build writes it all back (KORUPT on, its five knobs and five choices away from their defaults, RATE on CC 50 by name; "
                    "TONE 0.8, MODEL 1, SHAPE's depth -0.4, LOCAL into IN; format 1 has only TONE and NEXT)");
    if (nx == nullptr) return;
    const auto toOlder = format == "VST3" ? s1 : withState (format, o0, *nx);
    o->setStateInformation (toOlder.getData(), (int) toOlder.getSize());      // the project saved with KORUPT on, opened by the rollback target
    o->getStateInformation (s2);
    const auto ox = stateOf (format, s2);
    if (ox == nullptr) { check (false, kr + " the older build writes a state back"); return; }
    check (ox->getStringAttribute ("patch") == patch, kr + " the older build keeps the patch and SHAPE's depth (" + ox->getStringAttribute ("patch") + ")");
    check (std::abs (ox->getDoubleAttribute ("tone") - 0.8) < 1.0e-4 && ox->getIntAttribute ("model") == 1, kr + " and TONE 0.8, MODEL 1 (TONE " + juce::String (ox->getDoubleAttribute ("tone"), 3) + ", MODEL " + juce::String (ox->getIntAttribute ("model")) + ")");
    check (ox->getStringAttribute ("midiMap") == "c20=3 n70=11" && ! ox->hasAttribute ("midiTargets"), kr + " and its MIDI map in format 1, TONE on CC 20, NEXT on note 70; CC 50 maps nothing (" + ox->getStringAttribute ("midiMap") + ")");
    bool dropped = ! ox->hasAttribute ("korupt");
    for (int i = 0; i < kNumKoruptParams; ++i) dropped = dropped && ! ox->hasAttribute (koruptParamIds[i]);
    for (int i = 0; i < kNumKoruptChoices; ++i) dropped = dropped && ! ox->hasAttribute (koruptChoiceIds[i]);
    check (dropped, kr + " it drops KORUPT: no korupt attribute and none of its ten in the state it writes");
    o->prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    bool finite = true;
    float peak = 0;
    for (int b = 0; b < (int) std::ceil (3.0 * 48000.0 / 512); ++b)
    {
        buffer.clear();
        midi.clear();
        o->processBlock (buffer, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i) { const float v = buffer.getSample (c, i); finite = finite && std::isfinite (v); if (std::isfinite (v)) peak = std::max (peak, std::abs (v)); }
    }
    o->releaseResources();
    check (finite && peak > 1.0e-3f && peak <= Engine::kCeiling, kr + " it plays 3 s at 48 kHz, LOCAL into IN: every sample finite, it sounds, peak " + juce::String (peak, 4) + " (the ceiling is " + juce::String (Engine::kCeiling, 2) + ")");
    const auto toNewer = format == "VST3" ? s2 : withState (format, s1, *ox);
    n->setStateInformation (toNewer.getData(), (int) toNewer.getSize());      // rolled forward again: the project as the older build re-saved it
    n->getStateInformation (s3);
    const auto fx = stateOf (format, s3);
    check (fx != nullptr && fx->getIntAttribute ("korupt", -1) == 0 && fx->getStringAttribute ("patch") == patch && std::abs (fx->getDoubleAttribute ("tone") - 0.8) < 1.0e-4 && fx->getIntAttribute ("model") == 1,
           kr + " rolled forward: the newer build finds KORUPT off (its settings lost with the older build's save), TONE, MODEL and the patch kept"
           + (fx != nullptr ? " (KORUPT LEVEL " + juce::String (fx->getDoubleAttribute (koruptParamIds[0]), 3) + ")" : juce::String()));
}
/** LI-09 (docs/p1/LOOP.md): KR-13 extended to LOOP, against p1-korupt-2. Its 25 parameters are the newer build's first 25. It
    opens a project saved with LOOP's five away from their defaults and LOOP's actions mapped: it keeps what it knows, KORUPT
    included, drops LOOP and plays. The newer build reopening what it re-saved finds LOOP's defaults. */
void loopCompat (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& newer, const juce::String& older)
{
    using namespace wildband;
    const juce::String li = "LI-09 " + format;
    auto n = load (fm, format, newer, 48000.0, 512), o = load (fm, format, older, 48000.0, 512);
    if (n == nullptr || o == nullptr) { check (false, li + " both bundles load"); return; }
    const auto mine = hostedList (*n, 25 + kNumLoopParams), theirs = hostedList (*o, 25 + kNumLoopParams);      // a VST3 host adds JUCE's MIDI controllers after them
    bool same = mine.size() == 25 + kNumLoopParams && theirs.size() >= 25;
    for (int i = 0; same && i < 25; ++i) same = mine[i] == theirs[i];
    bool after = same;
    for (int i = 25; after && i < mine.size(); ++i) after = mine[i].startsWith ("LOOP ") && (i >= theirs.size() || ! theirs[i].startsWith ("LOOP "));
    check (same && after, li + " the older build's first 25 parameters (name, ID, default, steps, order) are the newer build's, and LOOP's five come after them ("
                          + juce::String (o->getParameters().size()) + " and " + juce::String (n->getParameters().size()) + " in all)");
    juce::MemoryBlock s0, s1, s2, s3, o0;
    n->getStateInformation (s0);
    o->getStateInformation (o0);
    auto x = stateOf (format, s0);
    if (x == nullptr) { check (false, li + " the newer build's hosted state holds a WILDBAND state"); return; }
    Graph kept = legacyDefault();
    kept.setDepth (kept.cableInto (kResShapeIn), kResShapeIn, -0.4f);
    kept.disconnect (kRadioAudioOut, kResAudioIn);
    kept.connect (kLocalAudioOut, kResAudioIn);
    const juce::String patch (savePatch (kept, true));
    const double loops[kNumLoopParams] = { 0.4, 0.5, 0.6, 0.7, 0.8 };             // every one away from its default
    const juce::String targets = "c20=tone c50=korupt.rate c60=loop.capture c70=loop.size n70=next n72=loop.play", known = "c20=tone c50=korupt.rate n70=next";
    x->setAttribute ("patch", patch);
    x->setAttribute ("midiTargets", targets);
    x->setAttribute ("tone", 0.8);
    x->setAttribute ("model", 1);
    x->setAttribute ("korupt", 1);
    x->setAttribute (koruptParamIds[4], 0.59);
    for (int i = 0; i < kNumLoopParams; ++i) x->setAttribute (loopParamIds[i], loops[i]);
    const auto in = withState (format, s0, *x);
    n->setStateInformation (in.getData(), (int) in.getSize());
    n->getStateInformation (s1);
    const auto nx = stateOf (format, s1);
    bool written = nx != nullptr && nx->getIntAttribute ("korupt") == 1 && nx->getStringAttribute ("patch") == patch && nx->getStringAttribute ("midiTargets") == targets
                   && std::abs (nx->getDoubleAttribute (koruptParamIds[4]) - 0.59) < 1.0e-4 && std::abs (nx->getDoubleAttribute ("tone") - 0.8) < 1.0e-4 && nx->getIntAttribute ("model") == 1;
    for (int i = 0; written && i < kNumLoopParams; ++i) written = std::abs (nx->getDoubleAttribute (loopParamIds[i]) - loops[i]) < 1.0e-4;
    check (written, li + " control: the newer build writes it all back (LOOP's five away from their defaults, CAPTURE on CC 60, SIZE on CC 70, PLAY on note 72; KORUPT on, RATE 0.59 on CC 50; "
                    "TONE 0.8, MODEL 1, SHAPE's depth -0.4, LOCAL into IN)");
    if (nx == nullptr) return;
    const auto toOlder = format == "VST3" ? s1 : withState (format, o0, *nx);
    o->setStateInformation (toOlder.getData(), (int) toOlder.getSize());      // the project saved with LOOP, opened by the rollback target
    o->getStateInformation (s2);
    const auto ox = stateOf (format, s2);
    if (ox == nullptr) { check (false, li + " the older build writes a state back"); return; }
    check (ox->getStringAttribute ("patch") == patch && std::abs (ox->getDoubleAttribute ("tone") - 0.8) < 1.0e-4 && ox->getIntAttribute ("model") == 1,
           li + " the older build keeps the patch, TONE 0.8 and MODEL 1 (" + ox->getStringAttribute ("patch") + ")");
    check (ox->getIntAttribute ("korupt", -1) == 1 && std::abs (ox->getDoubleAttribute (koruptParamIds[4]) - 0.59) < 1.0e-4,
           li + " and KORUPT on, RATE 0.59 (KORUPT " + juce::String (ox->getIntAttribute ("korupt", -1)) + ", RATE " + juce::String (ox->getDoubleAttribute (koruptParamIds[4]), 3) + ")");
    check (ox->getStringAttribute ("midiTargets") == known, li + " and the mappings it knows; LOOP's map nothing (" + ox->getStringAttribute ("midiTargets") + ")");
    bool dropped = true;
    for (int i = 0; i < kNumLoopParams; ++i) dropped = dropped && ! ox->hasAttribute (loopParamIds[i]);
    check (dropped, li + " it drops LOOP: none of its five in the state it writes");
    o->prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    bool finite = true;
    float peak = 0;
    for (int b = 0; b < (int) std::ceil (3.0 * 48000.0 / 512); ++b)
    {
        buffer.clear();
        midi.clear();
        o->processBlock (buffer, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i) { const float v = buffer.getSample (c, i); finite = finite && std::isfinite (v); if (std::isfinite (v)) peak = std::max (peak, std::abs (v)); }
    }
    o->releaseResources();
    check (finite && peak > 1.0e-3f && peak <= Engine::kCeiling, li + " it plays 3 s at 48 kHz, LOCAL into IN: every sample finite, it sounds, peak " + juce::String (peak, 4) + " (the ceiling is " + juce::String (Engine::kCeiling, 2) + ")");
    const auto toNewer = format == "VST3" ? s2 : withState (format, s1, *ox);
    n->setStateInformation (toNewer.getData(), (int) toNewer.getSize());      // rolled forward again
    n->getStateInformation (s3);
    const auto fx = stateOf (format, s3);
    bool defaults = fx != nullptr;
    for (int i = 0; defaults && i < kNumLoopParams; ++i) defaults = std::abs (fx->getDoubleAttribute (loopParamIds[i], -1.0) - loopParamDefaults[i]) < 1.0e-4;
    check (defaults && fx->getIntAttribute ("korupt", -1) == 1 && fx->getStringAttribute ("patch") == patch && fx->getStringAttribute ("midiTargets") == known,
           li + " rolled forward: the newer build finds LOOP's defaults (its settings and mappings lost with the older build's save), KORUPT, the patch and the other mappings kept");
}
/** RT-20e (docs/p2/ROUTING.md, section 12, S1 and S3): a state with two normals disconnected and KORUPT's IN VOICE off,
    opened by a P2 build from before A42 (p2-routing, p2-routing-2). It has no port named `off` and no IN VOICE for KORUPT:
    it keeps the cables and drops the `off|` entries and `korupt.voice`, so it plays both normals; the newer build reopening
    what it re-saved finds every normal connected and KORUPT in the voice. */
void normalsCompat (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& newer, const juce::String& older)
{
    using namespace wildband;
    const juce::String rt = "RT-20e " + format;
    auto n = load (fm, format, newer, 48000.0, 512), o = load (fm, format, older, 48000.0, 512);
    if (n == nullptr || o == nullptr) { check (false, rt + " both bundles load"); return; }
    juce::MemoryBlock s0, s1, s2, s3, o0;
    n->getStateInformation (s0);
    o->getStateInformation (o0);
    auto x = stateOf (format, s0);
    if (x == nullptr) { check (false, rt + " the newer build's hosted state holds a WILDBAND state"); return; }
    Graph cabled = legacyDefault();
    cabled.connect (kLocalAudioOut, kMixerIn2);
    const Mask off = maskBit (kMixerIn1 - kFirstInput) | maskBit (kDelayAudioIn - kFirstInput);      // A51: the old normals' gestures, as a shell writes them
    const juce::String patch (saveLegacy (cabled, off, true)), kept (savePatch (cabled, true));
    x->setAttribute ("patch", patch);
    x->setAttribute ("korupt", 1);
    x->setAttribute ("korupt.voice", 0);
    const auto in = withState (format, s0, *x);
    n->setStateInformation (in.getData(), (int) in.getSize());
    n->getStateInformation (s1);
    const auto nx = stateOf (format, s1);
    check (nx != nullptr && nx->getStringAttribute ("patch") == patch && nx->getStringAttribute ("korupt.voice") == "0" && nx->getIntAttribute ("korupt") == 1,
           rt + " control: the newer build writes it back (" + (nx != nullptr ? nx->getStringAttribute ("patch") : juce::String()) + "; KORUPT on, IN VOICE off)");
    if (nx == nullptr) return;
    const auto toOlder = format == "VST3" ? s1 : withState (format, o0, *nx);
    o->setStateInformation (toOlder.getData(), (int) toOlder.getSize());
    o->getStateInformation (s2);
    const auto ox = stateOf (format, s2);
    if (ox == nullptr) { check (false, rt + " the older build writes a state back"); return; }
    check (ox->getStringAttribute ("patch") == kept && ! ox->hasAttribute ("korupt.voice") && ox->getIntAttribute ("korupt", -1) == 1,
           rt + " the older P2 build keeps LOCAL's cable and KORUPT on, and drops both `off|` entries and KORUPT's IN VOICE (" + ox->getStringAttribute ("patch") + ")");
    const auto toNewer = format == "VST3" ? s2 : withState (format, s1, *ox);
    n->setStateInformation (toNewer.getData(), (int) toNewer.getSize());
    n->getStateInformation (s3);
    const auto fx = stateOf (format, s3);
    check (fx != nullptr && fx->getStringAttribute ("patch") == kept && fx->getStringAttribute ("korupt.voice") == "1",
           rt + " rolled forward: every normal connected and KORUPT in the voice, LOCAL's cable kept");
}

/** RT-24j (docs/p2/ROUTING.md, section 13, A45): a state with a cable into MASTER IN, and apart one with MASTER IN's normal
    disconnected, opened by a P2 build from before A45 (p2-routing-3, which knows A42's `off|`). It has no port named
    master.audio_in: it keeps LOCAL's cable, drops the cable into MASTER IN and the `off|` entry, and plays the mix. */
void masterCompat (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& newer, const juce::String& older)
{
    using namespace wildband;
    const juce::String rt = "RT-24j " + format;
    const int kMaster = findPort ("master.audio_in");      // by its ID: this check compiles, and fails, before the port exists
    const bool given = std::getenv ("WILDBAND_TEST_INPUT") != nullptr;
    setenv ("WILDBAND_TEST_INPUT", "1", 1);      // the play check: the test input in the radio's place
    auto n = load (fm, format, newer, 48000.0, 512), o = load (fm, format, older, 48000.0, 512);
    if (! given) unsetenv ("WILDBAND_TEST_INPUT");
    if (n == nullptr || o == nullptr) { check (false, rt + " both bundles load"); return; }
    Graph base = legacyDefault();
    base.connect (kLocalAudioOut, kMixerIn2);
    Legacy cabled { base }, off { base };      // A51: the shell's older patch, its gestures a mask
    off.normalsOff = maskBit (kMaster - kFirstInput);
    const bool made = cabled.cables.connect (kReverbAudioOut, kMaster) == ConnectError::None && hadNormal (kMaster);
    check (made, rt + " this build has MASTER IN: a cable from REVERB OUT into it, and apart its normal disconnected");
    if (! made) return;
    const juce::String kept (savePatch (base, true));
    for (const auto* g : { &cabled, &off })
    {
        const juce::String what = g == &cabled ? "the cable into MASTER IN" : "MASTER IN's `off|` entry";
        juce::MemoryBlock s0, s1, s2, o0;
        n->getStateInformation (s0);
        o->getStateInformation (o0);
        auto x = stateOf (format, s0);
        if (x == nullptr) { check (false, rt + " the newer build's hosted state holds a WILDBAND state"); return; }
        const juce::String patch (saveLegacy (g->cables, g->normalsOff, true));
        x->setAttribute ("patch", patch);
        const auto in = withState (format, s0, *x);
        n->setStateInformation (in.getData(), (int) in.getSize());
        n->getStateInformation (s1);
        const auto nx = stateOf (format, s1);
        check (nx != nullptr && nx->getStringAttribute ("patch") == patch, rt + " control: the newer build writes " + what + " back (" + (nx != nullptr ? nx->getStringAttribute ("patch") : juce::String()) + ")");
        if (nx == nullptr) return;
        const auto toOlder = format == "VST3" ? s1 : withState (format, o0, *nx);
        o->setStateInformation (toOlder.getData(), (int) toOlder.getSize());
        o->getStateInformation (s2);
        const auto ox = stateOf (format, s2);
        check (ox != nullptr && ox->getStringAttribute ("patch") == kept,
               rt + " the older P2 build drops " + what + " and keeps LOCAL's cable (" + (ox != nullptr ? ox->getStringAttribute ("patch") : juce::String()) + ")");
        o->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        bool finite = true;
        float peak = 0;
        for (int b = 0; b < (int) std::ceil (3.0 * 48000.0 / 512); ++b)
        {
            buffer.clear();
            midi.clear();
            o->processBlock (buffer, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 512; ++i) { const float v = buffer.getSample (c, i); finite = finite && std::isfinite (v); if (std::isfinite (v)) peak = std::max (peak, std::abs (v)); }
        }
        o->releaseResources();
        check (finite && peak > 1.0e-3f && peak <= Engine::kCeiling, rt + " and plays the mix, 3 s at 48 kHz, the test input in the radio's place: every sample finite, it sounds, peak " + juce::String (peak, 4));
    }
}

/** RT-10 (docs/p2/ROUTING.md): a P2 state opened by an older build: p1-loop (`knows` 2: KORUPT and LOOP), p1-korupt-2
    (1: KORUPT) or 46a5101 (p1r-ui, the installed rollback target, 0: neither), none with the mixer or P2's ports. A project saved with DP-8's cables, the mixer away from its defaults and LOOP IN VOICE off: the older build
    drops the cables it has no ports for and keeps the default patch's, keeps what it knows, and plays the P1 instrument.
    The newer build reopening what it re-saved finds the mixer's defaults and LOOP in the voice. */
void routingCompat (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& newer, const juce::String& older, int knows)
{
    using namespace wildband;
    const juce::String rt = "RT-10 " + format;
    const bool given = std::getenv ("WILDBAND_TEST_INPUT") != nullptr;
    setenv ("WILDBAND_TEST_INPUT", "1", 1);      // the play check: the test input in the radio's place, read as the instruments are made (offline, the radio has nothing in 3 s)
    auto n = load (fm, format, newer, 48000.0, 512), o = load (fm, format, older, 48000.0, 512);
    if (! given) unsetenv ("WILDBAND_TEST_INPUT");
    if (n == nullptr || o == nullptr) { check (false, rt + " both bundles load"); return; }
    juce::MemoryBlock s0, s1, s2, s3, o0;
    n->getStateInformation (s0);
    o->getStateInformation (o0);
    auto x = stateOf (format, s0);
    if (x == nullptr) { check (false, rt + " the newer build's hosted state holds a WILDBAND state"); return; }
    Graph dp8 = legacyDefault();      // tests/fixtures/patches/DP-8.patch
    const Graph cables = loadPatch ("radio.audio_out|korupt.audio_in;radio.audio_out|dissolve.audio_in;radio.audio_out|space.filter_in;radio.audio_out|loop.audio_in;"
                                    "korupt.mixed_out|mixer.in_2;dissolve.audio_out|mixer.in_3;loop.audio_out|mixer.in_4;space.reverb_out|mixer.in_4");
    for (int i = 0; i < cables.size(); ++i) dp8.connect (cables[i].from, cables[i].to);
    // A42: a disconnected normal, `off|`, which no older build has a port for (A51: as a shell writes it)
    const juce::String patch (saveLegacy (dp8, maskBit (kDelayAudioIn - kFirstInput), true)), p1 (savePatch (legacyDefault(), true));
    float mx[kNumMixerParams];
    for (int i = 0; i < kNumMixerParams; ++i) mx[i] = mixerParamDefaults[i];
    mx[kMixLevel2] = 0.6f; mx[kMixPan3] = 0.3f; mx[kMixMute1] = 1.0f;
    x->setAttribute ("patch", patch);
    x->setAttribute ("tone", 0.8);
    x->setAttribute ("model", 1);
    x->setAttribute ("korupt", 1);
    x->setAttribute ("loop.voice", 0);
    x->setAttribute ("korupt.voice", 0);
    x->setAttribute (loopParamIds[1], 0.7);
    for (int i = 0; i < kNumMixerParams; ++i) x->setAttribute (mixerParamIds[i], (double) mx[i]);
    const auto in = withState (format, s0, *x);
    n->setStateInformation (in.getData(), (int) in.getSize());
    n->getStateInformation (s1);
    const auto nx = stateOf (format, s1);
    bool written = nx != nullptr && nx->getStringAttribute ("patch") == patch && nx->getIntAttribute ("korupt") == 1 && nx->getStringAttribute ("loop.voice") == "0" && nx->getStringAttribute ("korupt.voice") == "0"
                   && std::abs (nx->getDoubleAttribute ("tone") - 0.8) < 1.0e-4 && nx->getIntAttribute ("model") == 1 && std::abs (nx->getDoubleAttribute (loopParamIds[1]) - 0.7) < 1.0e-4;
    for (int i = 0; written && i < kNumMixerParams; ++i) written = std::abs (nx->getDoubleAttribute (mixerParamIds[i], -1.0) - mx[i]) < 1.0e-4;
    check (written, rt + " control: the newer build writes it all back (DP-8's cables, DELAY's normal disconnected; LEVEL 2 0.6, PAN 3 0.3, MUTE 1 on; LOOP and KORUPT IN VOICE off; TONE 0.8, MODEL 1, KORUPT on, a LOOP knob 0.7)");
    if (nx == nullptr) return;
    const auto toOlder = format == "VST3" ? s1 : withState (format, o0, *nx);
    o->setStateInformation (toOlder.getData(), (int) toOlder.getSize());      // the P2 project, opened by the rollback target
    o->getStateInformation (s2);
    const auto ox = stateOf (format, s2);
    if (ox == nullptr) { check (false, rt + " the older build writes a state back"); return; }
    check (ox->getStringAttribute ("patch") == p1, rt + " the older build drops DP-8's cables and the disconnected normal, and keeps the default patch's (" + ox->getStringAttribute ("patch") + ")");
    check (std::abs (ox->getDoubleAttribute ("tone") - 0.8) < 1.0e-4 && ox->getIntAttribute ("model") == 1
               && (knows >= 1 ? ox->getIntAttribute ("korupt", -1) == 1 : ! ox->hasAttribute ("korupt"))
               && (knows >= 2 ? std::abs (ox->getDoubleAttribute (loopParamIds[1], -1.0) - 0.7) < 1.0e-4 : ! ox->hasAttribute (loopParamIds[1])),
           rt + " and keeps TONE 0.8, MODEL 1" + (knows >= 2 ? ", KORUPT on and the LOOP knob" : knows == 1 ? ", KORUPT on; it has no LOOP and drops it (LI-09)" : "; it has neither KORUPT nor LOOP and drops both (KR-13, LI-09)"));
    bool dropped = ! ox->hasAttribute ("loop.voice") && ! ox->hasAttribute ("korupt.voice");
    for (int i = 0; i < kNumMixerParams; ++i) dropped = dropped && ! ox->hasAttribute (mixerParamIds[i]);
    check (dropped, rt + " it drops the mixer and LOOP's and KORUPT's IN VOICE: none of them in the state it writes");
    o->prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    bool finite = true;
    float peak = 0;
    for (int b = 0; b < (int) std::ceil (3.0 * 48000.0 / 512); ++b)
    {
        buffer.clear();
        midi.clear();
        o->processBlock (buffer, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i) { const float v = buffer.getSample (c, i); finite = finite && std::isfinite (v); if (std::isfinite (v)) peak = std::max (peak, std::abs (v)); }
    }
    o->releaseResources();
    check (finite && peak > 1.0e-3f && peak <= Engine::kCeiling, rt + " it plays 3 s at 48 kHz, the test input in the radio's place: every sample finite, it sounds, peak " + juce::String (peak, 4));
    const auto toNewer = format == "VST3" ? s2 : withState (format, s1, *ox);
    n->setStateInformation (toNewer.getData(), (int) toNewer.getSize());      // rolled forward again
    n->getStateInformation (s3);
    const auto fx = stateOf (format, s3);
    bool defaults = fx != nullptr && fx->getStringAttribute ("loop.voice") == "1" && fx->getStringAttribute ("korupt.voice") == "1" && fx->getStringAttribute ("patch") == p1 && fx->getIntAttribute ("korupt", -1) == (knows >= 1 ? 1 : 0);
    for (int i = 0; defaults && i < kNumMixerParams; ++i) defaults = std::abs (fx->getDoubleAttribute (mixerParamIds[i], -1.0) - mixerParamDefaults[i]) < 1.0e-4;
    check (defaults, rt + " rolled forward: the newer build finds the mixer's defaults, LOOP and KORUPT in the voice, the default patch (every normal connected), and KORUPT " + (knows >= 1 ? "on" : "off (lost with the older build's save)"));
}
/** RT-10 (docs/p2/ROUTING.md): a state p1-loop wrote itself (TONE 0.8, MODEL 1, KORUPT on, LOOP's SPEED 0.7), opened by the
    newer build, plays as p1-loop plays it (RT-01): both render 3 s at 48 kHz from it, the test input in the radio's place, and
    every sample is the same. */
void oldStatePlays (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& newer, const juce::String& older)
{
    using namespace wildband;
    const juce::String rt = "RT-10 " + format;
    const bool given = std::getenv ("WILDBAND_TEST_INPUT") != nullptr;
    setenv ("WILDBAND_TEST_INPUT", "1", 1);      // read as the instruments are made
    auto n = load (fm, format, newer, 48000.0, 512), o = load (fm, format, older, 48000.0, 512);
    if (! given) unsetenv ("WILDBAND_TEST_INPUT");
    if (n == nullptr || o == nullptr) { check (false, rt + " both bundles load"); return; }
    juce::MemoryBlock o0, o1, n0;
    o->getStateInformation (o0);
    n->getStateInformation (n0);
    auto x = stateOf (format, o0);
    if (x == nullptr) { check (false, rt + " p1-loop's hosted state holds a WILDBAND state"); return; }
    x->setAttribute ("tone", 0.8);
    x->setAttribute ("model", 1);
    x->setAttribute ("korupt", 1);
    x->setAttribute (loopParamIds[1], 0.7);
    const auto in = withState (format, o0, *x);
    o->setStateInformation (in.getData(), (int) in.getSize());
    o->getStateInformation (o1);                          // the state as p1-loop writes it
    const auto ox = stateOf (format, o1);
    if (ox == nullptr) { check (false, rt + " p1-loop writes a state back"); return; }
    const auto toNewer = format == "VST3" ? o1 : withState (format, n0, *ox);
    n->setStateInformation (toNewer.getData(), (int) toNewer.getSize());
    auto render = [] (juce::AudioPluginInstance& p) {
        p.prepareToPlay (48000.0, 512);
        std::vector<float> out;
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        for (int b = 0; b < (int) std::ceil (3.0 * 48000.0 / 512); ++b)
        {
            buffer.clear();
            midi.clear();
            p.processBlock (buffer, midi);
            for (int i = 0; i < 512; ++i) for (int c = 0; c < 2; ++c) out.push_back (buffer.getSample (c, i));
        }
        p.releaseResources();
        return out;
    };
    const auto a = render (*o), b = render (*n);
    size_t differ = 0;
    float peak = 0, worst = 0;
    bool finite = true;
    for (size_t i = 0; i < a.size(); ++i)
    {
        finite = finite && std::isfinite (a[i]) && std::isfinite (b[i]);
        differ += ! juce::exactlyEqual (a[i], b[i]);
        peak = std::max (peak, std::abs (a[i]));
        worst = std::max (worst, std::abs (a[i] - b[i]));
    }
    for (auto* q : n->getParameters()) if (q->getName (32) == "MIXER LEVEL 1") q->setValue (0.74f);      // the control: channel 1 a little lower
    const auto c = render (*n);
    size_t moved = 0;
    for (size_t i = 0; i < a.size() && i < c.size(); ++i) moved += ! juce::exactlyEqual (a[i], c[i]);
    check (finite && a.size() == b.size() && differ == 0 && peak > 1.0e-3f && moved > 0,
           rt + " a state p1-loop wrote (TONE 0.8, MODEL 1, KORUPT on, LOOP's SPEED 0.7), opened by the newer build, plays as p1-loop plays it: 3 s at 48 kHz, the test input in the radio's place, "
               + juce::String ((int) differ) + " of " + juce::String ((int) a.size()) + " samples differ (largest " + juce::String (worst, 6) + "), peak " + juce::String (peak, 4)
               + "; control, MIXER LEVEL 1 at 0.74: " + juce::String ((int) moved) + " differ");
}
/** RT-15 (docs/p2/ROUTING.md) in the built plug-ins: each demo patch (tests/fixtures/patches, given as rt15=<folder>), set
    through the state as a project holds it, renders 3 s at 48 kHz: the test input in the radio's place (set before loading),
    LOOP's CAPTURE mapped to CC 60 and pressed at 0.25 s and 1.25 s. Every sample finite, sound, at most the ceiling. The
    mixer's meters are checked in process (StateCheck, SettingsCheck) */
/** RT-41's rollback (docs/p2/ROUTING.md, section 16.1; EXPLICIT-PATCHING.md, section 9.3): a sealed build (`older`, read
    only) opening the states this build writes. An explicit patch (Clear, New, one off every grid), KORUPT off and on, never
    plays the default instrument there: its older form is the silent one, and with the test input in the radio's place the
    older build gives exact zeros for 3 s. A patch held in its older form ("WILDBAND", DP-8) plays there. What the older build
    keeps of the new attribute on re-saving, what this build then restores, and the peak that plays for 3 s at 48 kHz with the
    test input in the radio's place, are printed for the record. A build that keeps
    no patch at all cannot be kept from its default instrument: reported to the owner, not passed */
void rollbackHosted (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& newer, const juce::String& older, const juce::String& fixtureDir)
{
    using namespace wildband;
    const juce::String rt = "RT-41 " + format;
    const bool given = std::getenv ("WILDBAND_TEST_INPUT") != nullptr;
    setenv ("WILDBAND_TEST_INPUT", "1", 1);      // the play check: the test input in the radio's place
    auto n = load (fm, format, newer, 48000.0, 512), o = load (fm, format, older, 48000.0, 512);
    if (! given) unsetenv ("WILDBAND_TEST_INPUT");
    if (n == nullptr || o == nullptr) { check (false, rt + " both bundles load"); return; }
    PatchState odd = newPatch();
    odd.graph.connect (kRadioLevelOut, kResDampIn, 0.123456789f);
    odd.dissolveA = 1; odd.reference = 0; odd.wetA = 0.37f; odd.voiceLevel = 1.39f; odd.spaceOn = { 1, 0, 1 };
    struct Case { juce::String name; HeldPatch h; int korupt; };
    PatchState most = newPatch();
    most.graph = fullGraph (true);      // RT-45f (A72): 128 cables, more than a build before A72 takes
    const std::vector<Case> cases { { "Clear", { {}, PatchState {}, true }, 0 }, { "New", { {}, newPatch(), true }, 0 }, { "New, KORUPT on", { {}, newPatch(), true }, 1 },
                                    { "one off every grid", { {}, odd, true }, 0 }, { "\"WILDBAND\"", { Legacy { legacyDefault(), 0, Controls::kPlayedDissolve } }, 0 },
                                    { "DP-8", { loadDemoPatch (fixtureDir.toStdString(), 8).legacy }, 0 }, { "128 cables", { {}, most, true }, 0 } };
    juce::MemoryBlock n0, o0;
    n->getStateInformation (n0);
    o->getStateInformation (o0);
    for (const auto& k : cases)
    {
        auto x = stateOf (format, n0);
        if (x == nullptr) { check (false, rt + " the newer build's hosted state holds a WILDBAND state"); return; }
        const Legacy L = olderOf (k.h);      // the state this build writes for the patch: its older form and switches, and the new attribute
        x->setAttribute ("patch", juce::String (saveLegacy (L.cables, L.normalsOff, true)));
        x->setAttribute ("dissolvePlace", L.dissolve);
        x->setAttribute ("space", L.space);
        x->setAttribute ("korupt.voice", L.koruptVoice);
        x->setAttribute ("loop.voice", L.loopVoice);
        x->setAttribute ("korupt", k.korupt);
        x->setAttribute ("explicitPatch", juce::String (saveExplicit (playedOf (k.h), L)));
        juce::MemoryBlock s1, s2, s3;
        const auto in = withState (format, n0, *x);
        n->setStateInformation (in.getData(), (int) in.getSize());
        n->getStateInformation (s1);
        const auto nx = stateOf (format, s1);
        check (nx != nullptr && nx->getStringAttribute ("patch") == x->getStringAttribute ("patch") && nx->getStringAttribute ("explicitPatch") == x->getStringAttribute ("explicitPatch"),
               rt + " control, " + k.name + ": the newer build writes its older form and the new attribute back");
        if (nx == nullptr) continue;
        const auto toOlder = format == "VST3" ? s1 : withState (format, o0, *nx);
        o->setStateInformation (toOlder.getData(), (int) toOlder.getSize());
        o->getStateInformation (s2);
        const auto ox = stateOf (format, s2);
        if (ox == nullptr || ! ox->hasAttribute ("patch"))
        {
            check (false, rt + " " + k.name + ": this build keeps no patch; it plays its own instrument whatever the state says (reported to the owner)");
            continue;
        }
        auto play = [] (juce::AudioPluginInstance& p, bool& finite, std::vector<float>* keep = nullptr) {      // 3 s at 48 kHz: the peak of what is finite
            p.prepareToPlay (48000.0, 512);
            juce::AudioBuffer<float> buffer (2, 512);
            juce::MidiBuffer midi;
            float peak = 0;
            finite = true;
            for (int b = 0; b < (int) std::ceil (3.0 * 48000.0 / 512); ++b)
            {
                buffer.clear();
                midi.clear();
                p.processBlock (buffer, midi);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 512; ++i) { const float v = buffer.getSample (c, i); finite = finite && std::isfinite (v); if (std::isfinite (v)) peak = std::max (peak, std::abs (v)); if (keep != nullptr) keep->push_back (v); }
            }
            p.releaseResources();
            return peak;
        };
        bool finite = true;
        const float peak = play (*o, finite);
        if (k.h.isExplicit && k.h.state.graph.size() > 64)      // RT-45f: what a build of 64 cables keeps of 128
        {
            PatchState kept;
            uint64_t beside = 0;
            const bool read = readExplicit (ox->getStringAttribute ("explicitPatch").toStdString(), kept, beside);
            Graph first;
            for (int i = 0; i < 64; ++i) first.connect (most.graph[i].from, most.graph[i].to, most.graph[i].depth);
            const int knows = kept.graph.size();
            check (read && kept.graph == first && finite && peak <= Engine::kCeiling,
                   "RT-45f " + format + " " + k.name + " in the older build: it keeps the first 64 made, in order, and re-saves them (" + juce::String (knows)
                   + " kept); 3 s at 48 kHz, every sample finite, peak " + juce::String (peak, 4) + " under the ceiling");
        }
        else if (k.h.isExplicit)
            check (finite && peak == 0.0f, rt + " " + k.name + " (explicit) in the older build: never its default instrument; 3 s at 48 kHz, the test input in the radio's place: exact zeros (peak "
                                               + juce::String (peak, 6) + "; it read patch=\"" + ox->getStringAttribute ("patch") + "\")");
        else
            check (finite && peak > 1.0e-3f && peak <= Engine::kCeiling, rt + " " + k.name + " (its older form) in the older build: it plays it, 3 s at 48 kHz: sound, every sample finite, peak " + juce::String (peak, 4));
        // A73 (the owner: "inferred expected behaviour is not verified behaviour"): where the older build keeps the explicit patch
        // exactly, does it play it as this build does? Two fresh instances, the same state, 3 s at 48 kHz, the test input in the
        // radio's place, every sample compared. An addition beside RT-41's line above, which stays as it is
        if (k.h.isExplicit && k.h.state.graph.size() <= 64 && ox->getStringAttribute ("explicitPatch") == nx->getStringAttribute ("explicitPatch"))
        {
            setenv ("WILDBAND_TEST_INPUT", "1", 1);
            auto fresh = load (fm, format, newer, 48000.0, 512), freshOlder = load (fm, format, older, 48000.0, 512);
            if (! given) unsetenv ("WILDBAND_TEST_INPUT");
            if (fresh == nullptr || freshOlder == nullptr) check (false, rt + " " + k.name + ": two fresh instances load");
            else
            {
                const auto forNewer = format == "VST3" ? s1 : withState (format, n0, *nx);
                fresh->setStateInformation (forNewer.getData(), (int) forNewer.getSize());
                freshOlder->setStateInformation (toOlder.getData(), (int) toOlder.getSize());
                std::vector<float> here, there;
                bool f1 = true, f2 = true;
                const float p1 = play (*fresh, f1, &here), p2 = play (*freshOlder, f2, &there);
                size_t differ = here.size() == there.size() ? 0 : std::max (here.size(), there.size());
                if (differ == 0) for (size_t i = 0; i < here.size(); ++i) differ += std::memcmp (&here[i], &there[i], sizeof (float)) != 0;
                check (f1 && f2 && differ == 0, rt + " " + k.name + " (A73): the older build keeps the explicit patch exactly, and plays it as this build does: "
                                                + juce::String ((int64_t) differ) + " of " + juce::String ((int64_t) here.size()) + " samples differ (peaks " + juce::String (p1, 6) + " here, " + juce::String (p2, 6) + " there)");
            }
        }
        // the record: what the older build kept on re-saving, and what this build restores from that
        const auto back = format == "VST3" ? s2 : withState (format, n0, *ox);
        n->setStateInformation (back.getData(), (int) back.getSize());
        n->getStateInformation (s3);
        const auto rx = stateOf (format, s3);
        bool heardFinite = true;
        const float heard = play (*n, heardFinite);      // what the reopened patch plays here, the test input in the radio's place
        std::printf ("  note  %s %s: re-saved by the older build, the new attribute %s; reopened here it plays 3 s at 48 kHz with peak %.6f%s; the explicit patch %s\n", rt.toRawUTF8(), k.name.toRawUTF8(),
                     ox->hasAttribute ("explicitPatch") ? "kept" : "dropped", (double) heard, heardFinite ? "" : " (not every sample finite)",
                     rx != nullptr && rx->getStringAttribute ("explicitPatch") == nx->getStringAttribute ("explicitPatch") ? "is back, exactly" : ("is not: " + (rx != nullptr ? rx->getStringAttribute ("explicitPatch") : juce::String ("(no state)"))).toRawUTF8());
    }
}

// ---- A54 (docs/p2/ROUTING.md, section 16.7): RT-41's historical states and Q11's investigation, in the built VST3s. Recorded,
// never judged: every result is a note, and §16.3's classes describe, they decide nothing. The test input plays in the
// radio's place (set before any bundle loads). A zero counts only where the same stimulus was shown live in that build.
struct Heard { std::vector<float> lr; float peak = 0; double last = -1; size_t nonzero = 0; bool finite = true; };
/** `seconds` at 48 kHz in blocks of 512, interleaved L R. `capture`: CC 60 pressed at 0.25 s and 1.25 s (LOOP's CAPTURE, if
    the state maps it); `notes`: note 60 every 0.5 s, released after 0.25 s; `midway`: a state set at `at` s, mid-stream. The
    peak, the samples not zero and the last of them count from `from` s. */
Heard hear (juce::AudioPluginInstance& p, double seconds, bool capture = false, bool notes = false, const juce::MemoryBlock* midway = nullptr, double at = 0, double from = 0, bool pump = false)
{
    Heard h;
    p.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < (int) std::ceil (seconds * 48000.0 / 512); ++b)
    {
        buffer.clear();
        midi.clear();
        if (capture && (b == 23 || b == 117)) midi.addEvent (juce::MidiMessage::controllerEvent (1, 60, 127), 0);
        if (capture && (b == 24 || b == 118)) midi.addEvent (juce::MidiMessage::controllerEvent (1, 60, 0), 0);
        for (int i = 0; notes && i < 512; ++i)
        {
            const long t = (long) b * 512 + i;
            if (t % 24000 == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), i);
            if (t % 24000 == 12000) midi.addEvent (juce::MidiMessage::noteOff (1, 60), i);
        }
        if (midway != nullptr && b == (int) std::round (at * 48000.0 / 512)) p.setStateInformation (midway->getData(), (int) midway->getSize());
        p.processBlock (buffer, midi);
        if (pump) juce::MessageManager::getInstance()->runDispatchLoopUntil (1);      // the message thread a host would run
        for (int i = 0; i < 512; ++i)
            for (int c = 0; c < 2; ++c)
            {
                const float v = buffer.getSample (c, i);
                const double t = ((double) b * 512 + i) / 48000.0;
                h.lr.push_back (v);
                h.finite = h.finite && std::isfinite (v);
                if (t >= from && std::isfinite (v) && v != 0.0f) { h.peak = std::max (h.peak, std::abs (v)); h.last = t; ++h.nonzero; }
            }
    }
    p.releaseResources();
    return h;
}
size_t differ (const Heard& a, const Heard& b)
{
    size_t d = a.lr.size() != b.lr.size();
    for (size_t i = 0; i < std::min (a.lr.size(), b.lr.size()); ++i) d += ! juce::exactlyEqual (a.lr[i], b.lr[i]);
    return d;
}
juce::String said (const Heard& h)
{
    return "peak " + juce::String (h.peak, 6) + ", " + juce::String ((juce::int64) h.nonzero) + " samples not zero" + (h.last >= 0 ? ", the last at " + juce::String (h.last, 4) + " s" : juce::String())
           + (h.finite ? "" : ", NOT every sample finite");
}
void writeF32 (const juce::File& f, const std::vector<float>& lr)
{
    f.getParentDirectory().createDirectory();
    f.replaceWithData (lr.data(), lr.size() * sizeof (float));
}
juce::MemoryBlock saved (juce::AudioPluginInstance& p) { juce::MemoryBlock m; p.getStateInformation (m); return m; }
void setTo (juce::AudioPluginInstance& p, const juce::MemoryBlock& m) { p.setStateInformation (m.getData(), (int) m.getSize()); }

/** The A42-era state (normalsCompat's: the default patch, LOCAL into IN 2, channel 1's and DELAY's normals disconnected,
    KORUPT on with its IN VOICE off) as p2-routing-3 re-saves it, rendered there and here from the same bytes, with
    "WILDBAND" (p2-routing-3's own default state) as the control. The renders go to `dir`/old and `dir`/new for D7. */
void a42Hosted (juce::AudioPluginFormatManager& fm, const juce::String& newer, const juce::String& older, const juce::File& dir)
{
    using namespace wildband;
    auto o = load (fm, "VST3", older, 48000.0, 512);
    if (o == nullptr) { check (false, "A54 the older build loads"); return; }
    const auto o0 = saved (*o);
    auto x = stateOf ("VST3", o0);
    if (x == nullptr) { check (false, "A54 the older build's state holds a WILDBAND state"); return; }
    Graph cabled = legacyDefault();
    cabled.connect (kLocalAudioOut, kMixerIn2);
    x->setAttribute ("patch", juce::String (saveLegacy (cabled, maskBit (kMixerIn1 - kFirstInput) | maskBit (kDelayAudioIn - kFirstInput), true)));
    x->setAttribute ("korupt", 1);
    x->setAttribute ("korupt.voice", 0);
    setTo (*o, withState ("VST3", o0, *x));
    const auto s2 = saved (*o);      // as p2-routing-3 re-saves it: both builds render these bytes
    const auto ox = stateOf ("VST3", s2);
    std::printf ("  note  A54 the A42-era state as p2-routing-3 re-saves it: patch=\"%s\", korupt=%s, korupt.voice=%s; explicitPatch %s\n",
                 ox != nullptr ? ox->getStringAttribute ("patch").toRawUTF8() : "(none)", ox != nullptr ? ox->getStringAttribute ("korupt").toRawUTF8() : "?",
                 ox != nullptr ? ox->getStringAttribute ("korupt.voice").toRawUTF8() : "?", ox != nullptr && ox->hasAttribute ("explicitPatch") ? "PRESENT" : "absent");
    for (const auto& [name, bytes] : { std::pair<const char*, const juce::MemoryBlock*> { "wildband", &o0 }, { "a42-state", &s2 } })
    {
        auto a = load (fm, "VST3", older, 48000.0, 512), b = load (fm, "VST3", newer, 48000.0, 512);
        if (a == nullptr || b == nullptr) { check (false, "A54 both bundles load"); return; }
        setTo (*a, *bytes);
        setTo (*b, *bytes);
        const auto ha = hear (*a, 3.0), hb = hear (*b, 3.0);
        writeF32 (dir.getChildFile ("old/" + juce::String (name) + "-48000.f32"), ha.lr);
        writeF32 (dir.getChildFile ("new/" + juce::String (name) + "-48000.f32"), hb.lr);
        std::printf ("  note  A54 %s, 3 s at 48 kHz: p2-routing-3 %s; here %s; %d of %d samples differ\n", name, said (ha).toRawUTF8(), said (hb).toRawUTF8(), (int) differ (ha, hb), (int) ha.lr.size());
    }
}
/** An A45 state (masterCompat's: LOCAL into IN 2, REVERB OUT into MASTER IN, no explicitPatch): no sealed build has MASTER
    IN and A51 has no sample of it, so it is rendered here and recorded (`dir`/here), not compared. */
void a45Here (juce::AudioPluginFormatManager& fm, const juce::String& newer, const juce::File& dir)
{
    using namespace wildband;
    auto n = load (fm, "VST3", newer, 48000.0, 512);
    if (n == nullptr) { check (false, "A54 this build loads"); return; }
    const auto n0 = saved (*n);
    auto x = stateOf ("VST3", n0);
    if (x == nullptr) { check (false, "A54 this build's state holds a WILDBAND state"); return; }
    Graph cabled = legacyDefault();
    cabled.connect (kLocalAudioOut, kMixerIn2);
    cabled.connect (kReverbAudioOut, findPort ("master.audio_in"));
    x->setAttribute ("patch", juce::String (saveLegacy (cabled, 0, true)));
    x->removeAttribute ("explicitPatch");
    setTo (*n, withState ("VST3", n0, *x));
    const auto back = stateOf ("VST3", saved (*n));
    const auto h = hear (*n, 3.0);
    writeF32 (dir.getChildFile ("here/a45-state-48000.f32"), h.lr);
    std::printf ("  note  A54 the A45 state (patch=\"%s\"), here, 3 s at 48 kHz: %s; it reads as explicitPatch=\"%s\"\n", x->getStringAttribute ("patch").toRawUTF8(), said (h).toRawUTF8(),
                 back != nullptr ? back->getStringAttribute ("explicitPatch").toRawUTF8() : "(no state)");
}
/** Q11 (section 16.5, as run in 16.7) in one sealed build: what it writes back of a state carrying every attribute this build
    writes for Clear (the silent form), with a MIDI mapping to a target no build has; then the silent form under (a) LOOP's
    CAPTURE on CC 60, (b) KORUPT on, (c) a note every 0.5 s, each beside a control showing whether the stimulus is live in
    that build (its own default state with and without it), and (d) "WILDBAND" for 2 s, the silent form set mid-stream, 2 s
    more. Each also reopened here from the older build's re-save (the reconstructed chain). */
void q11Hosted (juce::AudioPluginFormatManager& fm, const juce::String& newer, const juce::String& older)
{
    using namespace wildband;
    auto n = load (fm, "VST3", newer, 48000.0, 512), o = load (fm, "VST3", older, 48000.0, 512);
    if (n == nullptr || o == nullptr) { check (false, "Q11 both bundles load"); return; }
    juce::StringArray names;
    for (auto* q : o->getParameters()) names.add (q->getName (32));
    const auto all = names.joinIntoString (" ");
    const bool hasLoop = all.contains ("LOOP "), hasKorupt = all.contains ("KORUPT");
    const auto n0 = saved (*n), o0 = saved (*o);
    auto x = stateOf ("VST3", n0);
    if (x == nullptr) { check (false, "Q11 this build's state holds a WILDBAND state"); return; }
    const HeldPatch clear { {}, PatchState {}, true };
    const Legacy L = olderOf (clear);
    x->setAttribute ("patch", juce::String (saveLegacy (L.cables, L.normalsOff, true)));
    x->setAttribute ("dissolvePlace", L.dissolve);
    x->setAttribute ("space", L.space);
    x->setAttribute ("korupt.voice", L.koruptVoice);
    x->setAttribute ("loop.voice", L.loopVoice);
    x->setAttribute ("korupt", 0);
    x->setAttribute ("explicitPatch", juce::String (saveExplicit (playedOf (clear), L)));
    x->setAttribute ("midiTargets", "c60=loop.capture");
    setTo (*n, withState ("VST3", n0, *x));
    const auto s1 = saved (*n);      // every attribute this build writes, for Clear
    auto full = stateOf ("VST3", s1);
    if (full == nullptr) return;
    full->setAttribute ("midiTargets", full->getStringAttribute ("midiTargets") + " c61=q11.nowhere");      // added after this build's restore, which would drop it
    auto silentWith = [&] (int korupt) { juce::XmlElement y (*full); y.setAttribute ("korupt", korupt); return withState ("VST3", s1, y); };
    auto ownWith = [&] (int korupt) { auto y = stateOf ("VST3", o0); y->setAttribute ("midiTargets", "c60=loop.capture"); if (korupt >= 0) y->setAttribute ("korupt", korupt); return withState ("VST3", o0, *y); };
    {       // the capability table: handed straight to the older build
        auto a = load (fm, "VST3", older, 48000.0, 512);
        const auto in = silentWith (0);
        setTo (*a, in);
        const auto ax = stateOf ("VST3", saved (*a));
        if (ax == nullptr) { std::printf ("  note  Q11 table: the older build writes no WILDBAND state back\n"); return; }
        juce::StringArray kept, dropped;
        for (int i = 0; i < ax->getNumAttributes(); ++i) kept.add (ax->getAttributeName (i));
        for (int i = 0; i < full->getNumAttributes(); ++i) if (! ax->hasAttribute (full->getAttributeName (i))) dropped.add (full->getAttributeName (i));
        kept.sort (false);
        dropped.sort (false);
        const auto patch = ax->getStringAttribute ("patch"), map = ax->getStringAttribute ("midiTargets") + " | " + ax->getStringAttribute ("midiMap");
        std::printf ("  note  Q11 table: writes back %d attributes: %s\n", kept.size(), kept.joinIntoString (" ").toRawUTF8());
        std::printf ("  note  Q11 table: drops %d of the %d given: %s\n", dropped.size(), full->getNumAttributes(), dropped.joinIntoString (" ").toRawUTF8());
        std::printf ("  note  Q11 table: patch %s (\"%s\"); `off|` entries %s; explicitPatch %s; the unknown MIDI target %s; loop.capture on CC 60 %s (midiTargets | midiMap: \"%s\")\n",
                     ax->hasAttribute ("patch") ? "kept" : "DROPPED", patch.toRawUTF8(), patch.contains ("off|") ? "kept" : "dropped", ax->hasAttribute ("explicitPatch") ? "kept" : "dropped",
                     map.contains ("q11.nowhere") ? "kept" : "dropped", map.contains ("loop.capture") ? "kept" : "dropped", map.toRawUTF8());
    }
    struct Cond { const char* name; int korupt; bool capture, notes, applies; };
    const Cond conds[] = { { "plain", 0, false, false, true }, { "(a) LOOP's CAPTURE on CC 60 at 0.25 s and 1.25 s", 0, true, false, hasLoop },
                           { "(b) KORUPT on", 1, false, false, hasKorupt }, { "(c) a note every 0.5 s", 0, false, true, true } };
    juce::MemoryBlock resaved, resavedOn;      // the older build's re-saves of the silent form with KORUPT off and on
    for (const auto& k : conds)
    {
        if (! k.applies) { std::printf ("  note  Q11 %s: not run, the build has no %s\n", k.name, k.capture ? "LOOP" : "KORUPT"); continue; }
        auto c1 = load (fm, "VST3", older, 48000.0, 512), c2 = load (fm, "VST3", older, 48000.0, 512), a = load (fm, "VST3", older, 48000.0, 512), b = load (fm, "VST3", newer, 48000.0, 512);
        if (c1 == nullptr || c2 == nullptr || a == nullptr || b == nullptr) { check (false, "Q11 the bundles load"); return; }
        setTo (*c1, ownWith (k.korupt == 1 ? 1 : -1));
        setTo (*c2, ownWith (k.korupt == 1 ? 0 : -1));
        const auto with = hear (*c1, 3.0, k.capture, k.notes), without = hear (*c2, 3.0);
        const auto live = differ (with, without);
        setTo (*a, silentWith (k.korupt));
        const auto r = saved (*a);       // the older build's re-save, before it plays
        if (k.korupt == 0 && ! k.capture && ! k.notes) resaved = r;
        if (k.korupt == 1) resavedOn = r;
        const auto rx = stateOf ("VST3", r);
        const auto ha = hear (*a, 3.0, k.capture, k.notes);
        setTo (*b, r);
        const auto hb = hear (*b, 3.0, k.capture, k.notes);
        std::printf ("  note  Q11 %s: control, its own default state %s; the silent form there (re-saved patch=\"%s\", korupt=%s): %s; reopened here from that re-save: %s\n", k.name,
                     k.korupt == 0 && ! k.capture && ! k.notes ? ("plays " + said (with)).toRawUTF8() : (live > 0 ? "the stimulus is live (" + juce::String ((juce::int64) live) + " samples differ)" : juce::String ("the stimulus is NOT live here (0 samples differ)")).toRawUTF8(),
                     rx != nullptr ? rx->getStringAttribute ("patch").toRawUTF8() : "(none)", rx != nullptr ? rx->getStringAttribute ("korupt", "-").toRawUTF8() : "?", said (ha).toRawUTF8(), said (hb).toRawUTF8());
    }
    {       // (d) tails: "WILDBAND" for 2 s, the silent form set mid-stream, 2 s more; counted from the set
        auto a = load (fm, "VST3", older, 48000.0, 512), b = load (fm, "VST3", newer, 48000.0, 512);
        if (a == nullptr || b == nullptr) { check (false, "Q11 the bundles load"); return; }
        const auto sf = silentWith (0);
        setTo (*a, o0);
        const auto ha = hear (*a, 4.0, false, false, &sf, 2.0, 2.0);
        setTo (*b, o0);
        const auto hb = hear (*b, 4.0, false, false, &resaved, 2.0, 2.0);
        std::printf ("  note  Q11 (d) tails, \"WILDBAND\" for 2 s then the silent form set at 2 s, counted from the set: there %s; here, the older build's re-save set: %s\n", said (ha).toRawUTF8(), said (hb).toRawUTF8());
        // added after the first run (not registered; a diagnostic of (d)): the message thread run between blocks, as a
        // host runs it, 8 s after the set, the last second apart; and what this build reads from the older build's re-save
        auto c = load (fm, "VST3", older, 48000.0, 512), e = load (fm, "VST3", newer, 48000.0, 512);
        if (c == nullptr || e == nullptr) { check (false, "Q11 the bundles load"); return; }
        setTo (*c, o0);
        setTo (*e, o0);
        const auto hc = hear (*c, 10.0, false, false, &sf, 2.0, 2.0, true), he = hear (*e, 10.0, false, false, &resaved, 2.0, 2.0, true);
        auto lastSecond = [] (const Heard& h) { float m = 0; for (size_t i = h.lr.size() - 2 * 48000; i < h.lr.size(); ++i) m = std::max (m, std::abs (h.lr[i])); return m; };
        const auto ex = stateOf ("VST3", saved (*e));
        std::printf ("  note  Q11 (d) diagnostic, the message thread run, 8 s after the set: there %s, the last second's peak %.3g; here %s, the last second's peak %.3g; here it then plays explicitPatch=\"%s\"\n",
                     said (hc).toRawUTF8(), (double) lastSecond (hc), said (he).toRawUTF8(), (double) lastSecond (he), ex != nullptr ? ex->getStringAttribute ("explicitPatch").toRawUTF8() : "(no state)");
        // added before the report (not registered): what sounds before the set is KORUPT on and, where the build has LOOP,
        // LOOP captured at 0.25 s and 1.25 s and playing; the silent form set at 2 s; peaks over three seconds after it
        if (hasKorupt)
        {
            auto f = load (fm, "VST3", older, 48000.0, 512), g = load (fm, "VST3", newer, 48000.0, 512);
            if (f == nullptr || g == nullptr) { check (false, "Q11 the bundles load"); return; }
            const auto own = ownWith (1);
            setTo (*f, own);
            setTo (*g, own);
            const auto hf = hear (*f, 10.0, hasLoop, false, &sf, 2.0, 2.0, true), hg = hear (*g, 10.0, hasLoop, false, &resaved, 2.0, 2.0, true);
            auto peakIn = [] (const Heard& h, double t0, double t1) { float m = 0; for (size_t i = (size_t) (2 * t0 * 48000); i < (size_t) (2 * t1 * 48000) && i < h.lr.size(); ++i) m = std::max (m, std::abs (h.lr[i])); return m; };
            std::printf ("  note  Q11 (d) diagnostic, KORUPT on%s before the set: there %s, peaks over 2-3 s %.3g, 5-6 s %.3g, 9-10 s %.3g; here %s, peaks %.3g, %.3g, %.3g\n", hasLoop ? " and LOOP playing" : "",
                         said (hf).toRawUTF8(), (double) peakIn (hf, 2, 3), (double) peakIn (hf, 5, 6), (double) peakIn (hf, 9, 10), said (hg).toRawUTF8(), (double) peakIn (hg, 2, 3), (double) peakIn (hg, 5, 6), (double) peakIn (hg, 9, 10));
            // the same, with the silent form set with KORUPT on (korupt=1), so that the set itself does not turn KORUPT off
            auto f1 = load (fm, "VST3", older, 48000.0, 512), g1 = load (fm, "VST3", newer, 48000.0, 512);
            if (f1 == nullptr || g1 == nullptr) { check (false, "Q11 the bundles load"); return; }
            const auto sfOn = silentWith (1);
            setTo (*f1, own);
            setTo (*g1, own);
            const auto hf1 = hear (*f1, 10.0, hasLoop, false, &sfOn, 2.0, 2.0, true), hg1 = hear (*g1, 10.0, hasLoop, false, &resavedOn, 2.0, 2.0, true);
            std::printf ("  note  Q11 (d) diagnostic, the same with the silent form set with korupt=1: there %s, peaks over 2-3 s %.3g, 5-6 s %.3g, 9-10 s %.3g; here %s, peaks %.3g, %.3g, %.3g\n",
                         said (hf1).toRawUTF8(), (double) peakIn (hf1, 2, 3), (double) peakIn (hf1, 5, 6), (double) peakIn (hf1, 9, 10), said (hg1).toRawUTF8(), (double) peakIn (hg1, 2, 3), (double) peakIn (hg1, 5, 6), (double) peakIn (hg1, 9, 10));
        }
    }
}

void demoPatchesHosted (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& id, const juce::String& dir)
{
    using namespace wildband;
    int good = 0;
    juce::String seen;
    for (int k = 1; k <= wildband::kNumDemoPatches; ++k)
    {
        const auto d = loadDemoPatch (dir.toStdString(), k);
        auto p = load (fm, format, id, 48000.0, 512);
        if (p == nullptr) { check (false, "RT-15 " + format + " the bundle loads"); return; }
        juce::MemoryBlock s0;
        p->getStateInformation (s0);
        auto x = stateOf (format, s0);
        if (x == nullptr) { check (false, "RT-15 " + format + " the hosted state holds a WILDBAND state"); return; }
        x->setAttribute ("patch", juce::String (saveLegacy (d.legacy.cables, d.legacy.normalsOff, true)));
        for (int i = 0; i < kNumMixerParams; ++i) x->setAttribute (mixerParamIds[i], (double) d.mx[(size_t) i]);
        x->setAttribute ("loop.voice", d.legacy.loopVoice);
        x->setAttribute ("korupt", d.korupt);      // A42, S1: KORUPT on or bypassed, and its IN VOICE, as the fixture says
        x->setAttribute ("korupt.voice", d.legacy.koruptVoice);
        x->setAttribute ("midiTargets", "c60=loop.capture");
        const auto in = withState (format, s0, *x);
        p->setStateInformation (in.getData(), (int) in.getSize());
        p->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        bool finite = true;
        float peak = 0;
        for (int b = 0; b < (int) std::ceil (3.0 * 48000.0 / 512); ++b)
        {
            buffer.clear();
            midi.clear();
            if (b == 23 || b == 117) midi.addEvent (juce::MidiMessage::controllerEvent (1, 60, 127), 0);
            if (b == 24 || b == 118) midi.addEvent (juce::MidiMessage::controllerEvent (1, 60, 0), 0);
            p->processBlock (buffer, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 512; ++i) { const float v = buffer.getSample (c, i); finite = finite && std::isfinite (v); if (std::isfinite (v)) peak = std::max (peak, std::abs (v)); }
        }
        p->releaseResources();
        good += d.ok && finite && peak > 1.0e-3f && peak <= Engine::kCeiling;
        seen << " " << juce::String (d.name) << " " << juce::String (peak, 3);
    }
    check (good == wildband::kNumDemoPatches, "RT-15 " + format + " the " + juce::String (wildband::kNumDemoPatches) + " demo patches, set through the state, play 3 s (LOOP captured on CC 60 and playing): every sample finite, sound, at most the ceiling ("
                       + juce::String (good) + " of " + juce::String (wildband::kNumDemoPatches) + ";" + seen + ")");
}
void panicLocalHosted (juce::AudioPluginFormatManager& fm, const juce::String& format, const juce::String& id)
{
    const double fs = 48000.0;
    const int block = 64;
    wildband::Graph g = wildband::legacyDefault();
    g.disconnect (wildband::kRadioAudioOut, wildband::kResAudioIn);
    g.connect (wildband::kLocalAudioOut, wildband::kResAudioIn);
    int sounded = 0;
    for (int run = 0; run < 2 * wildband::kNumModels; ++run)
    {
        const int m = run % wildband::kNumModels;
        const bool room = run >= wildband::kNumModels;      // ROOM on and holding (docs/p1/ROOM.md, RM-09): PANIC in the shell empties it too
        const juce::String what = "PI-06 " + format + " 48.0 kHz / 64, LOCAL into IN, " + wildband::modelNames[m] + (room ? ", ROOM holding (REPEATS and DECAY at the stop)" : "") + ", CC 120";
        auto p = load (fm, format, id, fs, block);
        if (p == nullptr) { check (false, what + ": the bundle loads"); return; }
        p->prepareToPlay (fs, block);
        juce::MemoryBlock s0;
        p->getStateInformation (s0);
        auto x = stateOf (format, s0);
        if (x == nullptr) { check (false, what + ": the hosted state holds a WILDBAND state"); return; }
        x->setAttribute ("patch", juce::String (wildband::savePatch (g, true)));
        x->setAttribute ("model", m);
        if (room) for (const char* a : { "space.repeats", "space.decay", "space.delay", "space.reverb" }) x->setAttribute (a, 1.0);
        x->setAttribute ("space", room ? 1 : 0);
        const auto in = withState (format, s0, *x);
        p->setStateInformation (in.getData(), (int) in.getSize());
        if (! sounding (*p, fs, block, 3.0)) { check (false, what + ": INCONCLUSIVE, LOCAL not heard within 3 s"); continue; }
        play (*p, fs, block, 1.0);
        juce::MidiBuffer cc;
        cc.addEvent (juce::MidiMessage::allSoundOff (1), block - 1);       // on the block's last sample: the whole block must be silent
        std::vector<float> out;
        play (*p, fs, block, 4.0, cc, &out);
        int64_t first = 0, then = 0;
        float peak = 0;
        double lastMs = -1;
        for (size_t k = 0; k < out.size(); ++k)
            if (out[k] != 0.0f)
            {
                ((double) k < fs ? first : then) += 1;
                peak = std::max (peak, out[k]);
                lastMs = 1000.0 * (double) k / fs;
            }
        sounded += first + then > 0;
        check (first + then == 0, what + ": 1 s from the CC 120 block " + juce::String (first) + " non-zero samples, the 3 s after it " + juce::String (then)
                                  + (first + then == 0 ? juce::String() : ", peak " + juce::String (peak, 5) + ", the last at " + juce::String (lastMs, 1) + " ms"));
        p->releaseResources();
    }
    std::printf ("PI-06 %s: %d of %d cases not silent\n", format.toRawUTF8(), sounded, 2 * wildband::kNumModels);
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::String vst3, log, older, olderAu, rt15, rollback, a54, au;      // A66: named, or refused (below)
    bool auNamed = false;
    bool control = false, dumpOnly = false, distinct = false, show = false, panicOnly = false, editorOnly = false;
    static const char* const kKnobs[10] = { "TUNE", "PITCH", "SHAPE", "TONE", "COUPLE", "DRIFT", "FEEDBACK", "MIX", "LEVEL", "STATIC" };
    if (const char* cc = std::getenv ("WILDBAND_TEST_RECEIVE_CC")) receiveCc = juce::String (cc).getIntValue();
    else setenv ("WILDBAND_TEST_RECEIVE_CC", juce::String (receiveCc).toRawUTF8(), 1);   // read by the plugin when constructed
    for (int i = 1; i < argc; ++i)
    {
        const juce::String a (argv[i]);
        if (a.startsWith ("vst3=")) vst3 = a.fromFirstOccurrenceOf ("=", false, false);
        if (a == "au=installed") { au = "AudioUnit:Synths/aumu,Wldb,SwLb"; auNamed = true; }      // the installed AU, only when named so
        else if (a.startsWith ("au=")) { if (! registerBuiltAu (a.substring (3))) { std::printf ("could not register %s\n", a.toRawUTF8()); return 1; } au = "AudioUnit:Synths/aumu,Wldt,SwLb"; auNamed = true; }
        if (a.startsWith ("lifecycle=")) log = a.fromFirstOccurrenceOf ("=", false, false);
        if (a == "control=1") control = true;
        if (a == "panic=1") panicOnly = true;
        if (a == "editor=1") editorOnly = true;
        if (a.startsWith ("older=")) older = a.fromFirstOccurrenceOf ("=", false, false);
        if (a.startsWith ("rt15=")) rt15 = a.fromFirstOccurrenceOf ("=", false, false);
        if (a.startsWith ("a54=")) a54 = a.fromFirstOccurrenceOf ("=", false, false);      // A54: RT-41's historical states and Q11, with older=
        if (a.startsWith ("rollback=")) rollback = a.fromFirstOccurrenceOf ("=", false, false);      // RT-41: the demo patches' folder, with older=
        if (a.startsWith ("olderau=")) { if (! registerBuiltAu (a.substring (8), 'Wldo')) { std::printf ("could not register %s\n", a.toRawUTF8()); return 1; } olderAu = "AudioUnit:Synths/aumu,Wldo,SwLb"; }
        if (a.startsWith ("trace=")) native::trace (a.fromFirstOccurrenceOf ("=", false, false).toRawUTF8());      // A65's diagnostic: every event, to a file
        if (a.startsWith ("shots=")) editorShots = juce::File (a.fromFirstOccurrenceOf ("=", false, false));
        if (a.startsWith ("expect=")) { expectedWidth = a.fromFirstOccurrenceOf ("=", false, false).upToFirstOccurrenceOf ("x", false, false).getIntValue(); expectedHeight = a.fromLastOccurrenceOf ("x", false, false).getIntValue(); }
        if (a == "distinct=1") distinct = true;
        if (a.startsWith ("showstate=")) fixtures = juce::File (a.fromFirstOccurrenceOf ("=", false, false)), show = true;
        if (a.startsWith ("fixtures=")) fixtures = juce::File (a.fromFirstOccurrenceOf ("=", false, false));
        if (a.startsWith ("dumpstate=")) fixtures = juce::File (a.fromFirstOccurrenceOf ("=", false, false)), dumpOnly = true;
    }
    // A66 (the owner): "Require explicit candidate bundle paths so the harness cannot silently use older installed plug-ins."
    // Without au= the AU checked was the installed one (A64): now refused. au=installed names it deliberately (dumpstate's use).
    if (vst3.isEmpty() || ! juce::File::getCurrentWorkingDirectory().getChildFile (vst3).isDirectory())
    {
        std::printf ("refused: vst3= must name the VST3 bundle to check, and it must exist (%s)\n", vst3.isEmpty() ? "none given" : vst3.toRawUTF8());
        return 2;
    }
    if (! auNamed) { std::printf ("refused: au= must name the AudioUnit bundle to check (au=installed for the installed one, deliberately)\n"); return 2; }
    juce::AudioPluginFormatManager fm;
    juce::addDefaultFormatsToManager (fm);
    if (editorOnly)     // the editor through hosting (docs/p1/PLUGIN-UI.md)
    {
        if (editorShots != juce::File()) editorShots.createDirectory();
        for (const auto& [format, fid] : { std::pair<juce::String, juce::String> { "VST3", vst3 }, { "AudioUnit", au } })
            if (fid.isNotEmpty()) { editorHosted (fm, format, fid); editorGestures (fm, format, fid); }
        std::printf ("%d checks, %d failed\n", checks, failures);
        if (interrupted > 0)      // D19 (the owner): inconclusive, never a pass; an uninterrupted rerun is required
        {
            std::printf ("INCONCLUSIVE: %d of the hosted gesture runs were crossed by the physical mouse or keyboard; their results, passes and failures alike, are not established. Rerun without touching the computer.\n", interrupted);
            return 3;
        }
        return failures;
    }
    if (a54.isNotEmpty() && older.isNotEmpty())      // A54 (docs/p2/ROUTING.md, section 16.7): recorded, not judged
    {
        setenv ("WILDBAND_TEST_INPUT", "1", 1);      // before any plug-in is loaded: the test input in the radio's place
        const bool a42 = [&] { auto o = load (fm, "VST3", older, 48000.0, 512); if (o == nullptr) return false; const auto x = stateOf ("VST3", saved (*o)); return x != nullptr && x->hasAttribute ("korupt.voice"); }();
        if (a42) { a42Hosted (fm, vst3, older, juce::File (a54)); a45Here (fm, vst3, juce::File (a54)); }
        q11Hosted (fm, vst3, older);
        std::printf ("%d checks, %d failed\n", checks, failures);
        return failures;
    }
    if (rollback.isNotEmpty() && (older.isNotEmpty() || olderAu.isNotEmpty()))      // RT-41 (docs/p2/ROUTING.md, section 16.1): this build's states in a sealed build
    {
        if (older.isNotEmpty()) rollbackHosted (fm, "VST3", vst3, older, rollback);
        if (olderAu.isNotEmpty()) rollbackHosted (fm, "AudioUnit", au, olderAu, rollback);
        std::printf ("%d checks, %d failed\n", checks, failures);
        return failures;
    }
    if (rt15.isNotEmpty())      // RT-15 (docs/p2/ROUTING.md): the demo patches in the built plug-ins
    {
        setenv ("WILDBAND_TEST_INPUT", "1", 1);      // before any plug-in is loaded: the instrument reads it as it is made
        demoPatchesHosted (fm, "VST3", vst3, rt15);
        if (au.contains (",Wldt,")) demoPatchesHosted (fm, "AudioUnit", au, rt15);      // a built AU (au=), never the installed one
        std::printf ("%d checks, %d failed\n", checks, failures);
        return failures;
    }
    if (older.isNotEmpty() && [&] { auto o = load (fm, "VST3", older, 48000.0, 512); return o != nullptr && hostedList (*o, 25 + wildband::kNumLoopParams + wildband::kNumMixerParams).joinIntoString (" ").contains ("MIXER "); }())
    {
        const bool a42 = [&] { auto o = load (fm, "VST3", older, 48000.0, 512); if (o == nullptr) return false; juce::MemoryBlock s; o->getStateInformation (s); const auto x = stateOf ("VST3", s); return x != nullptr && x->hasAttribute ("korupt.voice"); }();
        if (a42)    // a P2 build from A42 to before A45 (p2-routing-3), which writes KORUPT's IN VOICE: RT-24j
        {
            masterCompat (fm, "VST3", vst3, older);
            if (olderAu.isNotEmpty()) masterCompat (fm, "AudioUnit", au, olderAu);
        }
        else        // a P2 build from before A42 (p2-routing, p2-routing-2): RT-20e
        {
            normalsCompat (fm, "VST3", vst3, older);
            if (olderAu.isNotEmpty()) normalsCompat (fm, "AudioUnit", au, olderAu);
        }
        std::printf ("%d checks, %d failed\n", checks, failures);
        return failures;
    }
    if (older.isNotEmpty() && [&] { auto o = load (fm, "VST3", older, 48000.0, 512); return o != nullptr && hostedList (*o, 25).joinIntoString (" ").contains ("KORUPT"); }())
    {               // the rollback target knows KORUPT (p1-korupt-2): LI-09 (docs/p1/LOOP.md), with olderau= and au= too, unless it knows
                    // LOOP as well (p1-loop); and RT-10 (docs/p2/ROUTING.md) for either
        const bool loopToo = [&] { auto o = load (fm, "VST3", older, 48000.0, 512); return hostedList (*o, 25 + wildband::kNumLoopParams).joinIntoString (" ").contains ("LOOP "); }();
        if (! loopToo) loopCompat (fm, "VST3", vst3, older);
        if (! loopToo && olderAu.isNotEmpty()) loopCompat (fm, "AudioUnit", au, olderAu);
        routingCompat (fm, "VST3", vst3, older, loopToo ? 2 : 1);
        if (olderAu.isNotEmpty()) routingCompat (fm, "AudioUnit", au, olderAu, loopToo ? 2 : 1);
        if (loopToo) oldStatePlays (fm, "VST3", vst3, older);
        if (loopToo && olderAu.isNotEmpty()) oldStatePlays (fm, "AudioUnit", au, olderAu);
        std::printf ("%d checks, %d failed\n", checks, failures);
        return failures;
    }
    if (older.isNotEmpty())     // MC-04: the state of vst3= opened by an older VST3 (docs/p1/MIDI-TARGETS.md); RQ-12 (docs/p1/ROOM.md), with olderau= and au= too
    {
        mapCompat (fm, vst3, older);
        roomCompat (fm, vst3, older, olderAu.isNotEmpty() ? au : juce::String(), olderAu);
        koruptCompat (fm, "VST3", vst3, older);      // KR-13 (docs/p1/KORUPT.md, section 9)
        if (olderAu.isNotEmpty()) koruptCompat (fm, "AudioUnit", au, olderAu);
        routingCompat (fm, "VST3", vst3, older, 0);      // RT-10 (docs/p2/ROUTING.md): 46a5101, the installed rollback target
        if (olderAu.isNotEmpty()) routingCompat (fm, "AudioUnit", au, olderAu, 0);
        std::printf ("%d checks, %d failed\n", checks, failures);
        return failures;
    }
    if (show)       // loads the two states in a folder into the given build and prints every knob
    {
        for (const auto& [format, fid] : { std::pair<juce::String, juce::String> { "VST3", vst3 }, { "AudioUnit", au } })
        {
            auto p = load (fm, format, fid, 48000.0, 512);
            const auto mb = fixture (format);
            if (p == nullptr || mb.isEmpty()) { std::printf ("could not load %s\n", format.toRawUTF8()); return 1; }
            p->setStateInformation (mb.getData(), (int) mb.getSize());
            std::printf ("%s:", format.toRawUTF8());
            for (auto* k : kKnobs) for (auto* prm : p->getParameters()) if (prm->getName (16) == juce::String (k)) std::printf (" %s=%.4f", k, (double) prm->getValue());
            std::printf ("\n");
        }
        return 0;
    }
    if (dumpOnly)   // writes the states of whatever build is given (vst3=) and installed (AU): used once, with the PR #17 build
    {
        for (const auto& [format, fid] : { std::pair<juce::String, juce::String> { "VST3", vst3 }, { "AudioUnit", au } })
        {
            auto p = load (fm, format, fid, 48000.0, 512);
            if (p == nullptr) { std::printf ("could not load %s\n", format.toRawUTF8()); return 1; }
            if (distinct)        // ten different knob values, so that a migration test can tell each of them
            {
                p->prepareToPlay (48000.0, 512);
                for (int i = 0; i < 10; ++i) for (auto* prm : p->getParameters()) if (prm->getName (16) == juce::String (kKnobs[i])) prm->setValue ((float) (i + 1) / 11.0f);
                for (auto* prm : p->getParameters()) if (prm->getName (16) == "MODEL") prm->setValue (1.0f);      // (the last one; builds before R5 have none)
                juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer none;
                for (int k = 0; k < 4; ++k) { b.clear(); p->processBlock (b, none); pump (0.05); }
            }
            juce::MemoryBlock mb;
            p->getStateInformation (mb);
            fixtures.createDirectory();
            fixtures.getChildFile (format == "VST3" ? "vst3.state" : "au.state").replaceWithData (mb.getData(), mb.getSize());
            std::printf ("%s state: %d bytes\n", format.toRawUTF8(), (int) mb.getSize());
        }
        return 0;
    }
    if (log.isNotEmpty())
    {
        serverLog = juce::File (log);
        if (panicOnly)      // PX-07 and PI-06: CC 120 through the bundles given (docs/p1/PANIC-FIX.md, PANIC-INSTRUMENT.md)
        {
            for (const auto& [format, fid] : { std::pair<juce::String, juce::String> { "VST3", vst3 }, { "AudioUnit", au } })
                if (fid.isNotEmpty()) { panicHosted (fm, format, fid); panicLocalHosted (fm, format, fid); }
            std::printf ("%d checks, %d failed\n", checks, failures);
            return failures;
        }
        if (control)        // positive control: a build that connects without RECEIVE must show it here
        {
            for (const auto& [format, fid] : { std::pair<juce::String, juce::String> { "VST3", vst3 }, { "AudioUnit", au } })
            {
                if (fid.isEmpty()) continue;
                const auto c = monitoredWithoutReceive (fm, format, fid);
                check (c.opens >= 1, format + " positive control, RX-11 scenario: " + str (c) + " (expected >= 1 for a build without RECEIVE)");
            }
            std::printf ("%d checks, %d failed\n", checks, failures);
            return failures;
        }
        if (vst3.isNotEmpty()) lifecycle (fm, "VST3", vst3);
        lifecycle (fm, "AudioUnit", au);
        std::printf ("%d checks, %d failed\n", checks, failures);
        return failures;
    }
    for (const auto& [format, fid] : { std::pair<juce::String, juce::String> { "VST3", vst3 }, { "AudioUnit", au } })
    {
        if (fid.isEmpty()) continue;
        exercise (fm, format, fid);
        sameSamples (fm, format, fid);
        roomSamples (fm, format, fid);
        if (fixtures != juce::File())
        {
            const auto first = fixture (format);
            const auto folder = fixtures;
            fixtures = folder.getSiblingFile ("state-2");
            const auto second = fixture (format);
            fixtures = folder;
            legacyState (fm, format, fid, first, second);
        }
    }
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures;
}

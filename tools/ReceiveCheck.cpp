// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// RECEIVE authorisation under concurrency (docs/p1/PLUGIN-RECEIVE.md, RX-26..RX-32): the real WildbandProcessor, in this
// process, with processBlock on one thread and the host / editor call on another. No network, no host, no DAW: the
// instance is never prepared through prepareToPlay, so its receiver is never live and cannot connect; what is checked
// is the authorisation itself (receiving()).
//
// Nothing in the plugin is changed or hooked for these checks. An interleaving is forced and then PROVED, not assumed:
// one block carries the gesture, then a controller that sets a knob (the "mark": the block has scanned the gesture),
// then a long run of ignored controllers, then a second mark. The other thread waits for the first mark, acts, and
// looks at the second: still unset means the action fell between the gesture and the end of the same block. If it was
// too late, the check is repeated with a longer block; if it never fits, it FAILS as inconclusive.
#include "../src/Plugin.cpp"

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <thread>

namespace
{
using wildband::WildbandProcessor;
using wildband::Instrument;
constexpr int kReceiveCc = 102, kMarkCc = 50, kEndCc = 51, kIgnoredCc = 52;
int failures = 0, checks = 0;
void check (bool ok, const juce::String& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.toRawUTF8()); }

/** A block's MIDI, every event at sample 0. (MidiBuffer::addEvent searches from the start, so a long block is written raw.) */
struct Midi
{
    juce::MidiBuffer buffer;
    Midi& cc (int number, int value, int times = 1)
    {
        juce::uint8 raw[9] = {};
        const juce::int32 at = 0;
        const juce::uint16 size = 3;
        std::memcpy (raw, &at, 4);
        std::memcpy (raw + 4, &size, 2);
        raw[6] = 0xb0; raw[7] = (juce::uint8) number; raw[8] = (juce::uint8) value;
        buffer.data.ensureStorageAllocated (buffer.data.size() + 9 * times);
        for (int i = 0; i < times; ++i) buffer.data.addArray (static_cast<const juce::uint8*> (raw), 9);
        return *this;
    }
    Midi& press (int number = kReceiveCc) { return cc (number, 127).cc (number, 0); }
};
Midi pressed (int number = kReceiveCc) { Midi m; m.press (number); return m; }

struct Rig
{
    WildbandProcessor p;
    juce::AudioBuffer<float> audio { 2, 512 };
    Rig()
    {
        p.instrument.prepareForHost (48000.0, 512);            // the engine only: prepareToPlay is not called, so no connection is possible
        p.instrument.ccMap[kMarkCc] = wildband::kTone;         // the marks: knobs the other thread can watch
        p.instrument.ccMap[kEndCc] = wildband::kDrift;
        block ({});
        unmark();
    }
    void unmark() { p.instrument.params[wildband::kTone] = 0.0f; p.instrument.params[wildband::kDrift] = 0.0f; }
    void block (Midi m) { p.processBlock (audio, m.buffer); }
    /** Lets the plugin's 30 Hz timer run a few times. */
    void pump (int ms = 150) { const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) ms; while (juce::Time::getMillisecondCounter() < until) juce::MessageManager::getInstance()->runDispatchLoopUntil (5); }

    /** Runs one block `before` + mark + filler + `after` + end mark on an audio thread, and `action` on this thread
        strictly between the two marks. Returns false if that could not be arranged. */
    bool during (const Midi& before, const std::function<void()>& action, const Midi& after = {})
    {
        for (int filler = 1 << 18; filler <= 1 << 22; filler <<= 1)
        {
            unmark();
            Midi m = before;
            m.cc (kMarkCc, 127).cc (kIgnoredCc, 1, filler);
            m.buffer.data.addArray (after.buffer.data);
            m.cc (kEndCc, 127);
            std::thread audioThread ([&] { p.processBlock (audio, m.buffer); });
            while (p.instrument.params[wildband::kTone].load() < 0.5f) std::this_thread::yield();
            action();
            const bool inside = p.instrument.params[wildband::kDrift].load() < 0.5f;
            audioThread.join();
            if (inside) return true;
            pump();                         // too late: let that attempt settle, start again from a known state
            p.setReceive (false);
        }
        return false;
    }
};
juce::String yes (bool b) { return b ? "on" : "off"; }

juce::MemoryBlock stateWith (int receiveCc, int padding = 0)
{
    juce::XmlElement xml ("WILDBAND");
    xml.setAttribute ("version", 1);
    xml.setAttribute ("receiveCc", receiveCc);
    xml.setAttribute ("receiveNote", -1);
    if (padding > 0) xml.createNewChildElement ("PAD")->setAttribute ("x", juce::String::repeatedString ("x", padding));
    juce::MemoryBlock mb;
    juce::AudioProcessor::copyXmlToBinary (xml, mb);
    return mb;
}
} // namespace

int main()
{
    setenv ("WILDBAND_TEST_RECEIVE_CC", juce::String (kReceiveCc).toRawUTF8(), 1);
    setenv ("WILDBAND_TEST_STATIONS", "http://127.0.0.1:9/,http://127.0.0.1:9/,http://127.0.0.1:9/,http://127.0.0.1:9/,http://127.0.0.1:9/,http://127.0.0.1:9/", 1);
    juce::ScopedJuceInitialiser_GUI init;
    std::printf ("RECEIVE authorisation under concurrency\n");

    {   // the harness itself: a press turns RECEIVE on, another turns it off, through the real processBlock and timer
        Rig r;
        r.block (pressed()); r.pump();
        const bool on = r.p.receiving();
        r.block (pressed()); r.pump();
        check (on && ! r.p.receiving(), "harness: a press turns RECEIVE on, the next turns it off");
    }

    // RX-26: a press already scanned by a block that has not finished, when an explicit setting, PANIC or restore arrives
    const auto restored = stateWith (kReceiveCc);
    struct Case { const char* name; std::function<void (WildbandProcessor&)> act; bool wanted; };
    const Case cases[] = {
        { "explicit RECEIVE off", [] (WildbandProcessor& p) { p.setReceive (false); }, false },
        { "PANIC", [] (WildbandProcessor& p) { p.panic(); }, false },
        { "state restore", [&] (WildbandProcessor& p) { p.setStateInformation (restored.getData(), (int) restored.getSize()); }, false },
        { "explicit RECEIVE on", [] (WildbandProcessor& p) { p.setReceive (true); }, true } };
    for (const auto& c : cases)
        for (const bool wasOn : { false, true })
        {
            Rig r;
            r.p.setReceive (wasOn);
            const bool forced = r.during (pressed(), [&] { c.act (r.p); });
            r.pump();
            check (forced && r.p.receiving() == c.wanted, juce::String ("RX-26 press in a block still in progress, then ") + c.name + " (RECEIVE was " + yes (wasOn) + "): "
                                                              + (forced ? "RECEIVE is " + yes (r.p.receiving()) + ", wanted " + yes (c.wanted) : juce::String ("INCONCLUSIVE, could not force the interleaving")));
            // RX-27: a press in a block that begins afterwards is a genuine gesture
            const bool before = r.p.receiving();
            r.block (pressed()); r.pump();
            check (r.p.receiving() != before, juce::String ("RX-27 a press in the next block still counts after ") + c.name);
        }

    // RX-28: a block that begins while a restore is running must not be judged by the mapping the restore replaces. The
    // state is large, so the restore takes long enough to place a whole block at ten moments between the call and its
    // return, whatever the order of the steps inside.
    {
        const auto big = stateWith (20, 40000000);
        double restoreMs = 0;
        {
            Rig r;
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            r.p.setStateInformation (big.getData(), (int) big.getSize());
            restoreMs = juce::Time::getMillisecondCounterHiRes() - t0;
            r.block (pressed (20)); r.pump();
            check (r.p.receiving(), "RX-28 the restored control works after the restore");
        }
        int inside = 0, authorised = 0;
        for (int k = 0; k < 10; ++k)
        {
            Rig r;
            std::atomic<bool> entered { false }, returned { false };
            std::thread host ([&] { entered = true; r.p.setStateInformation (big.getData(), (int) big.getSize()); returned = true; });
            while (! entered) std::this_thread::yield();
            const double due = juce::Time::getMillisecondCounterHiRes() + restoreMs * (k + 0.5) / 10.0;
            while (juce::Time::getMillisecondCounterHiRes() < due) std::this_thread::yield();
            r.block (pressed());                                // the OLD mapping's control
            inside += ! returned;
            host.join();
            r.pump();
            authorised += r.p.receiving();
        }
        check (inside >= 8 && authorised == 0, "RX-28 the old control pressed in a block during a restore, at ten moments of it: " + juce::String (inside) + " inside the call, " + juce::String (authorised) + " left RECEIVE on");
    }

    // RX-29: "rising through 64" belongs to a control; a new mapping does not inherit another control's last value
    {
        Rig r;
        Midi held; held.cc (kReceiveCc, 127);                   // pressed and held: RECEIVE on
        r.block (held); r.pump();
        const auto s = stateWith (20);
        r.p.setStateInformation (s.getData(), (int) s.getSize());
        r.block (pressed (20)); r.pump();
        check (r.p.receiving(), "RX-29 the first press of a newly restored control counts, though the old one was held");
    }
    {
        Rig r;
        Midi resting; resting.cc (20, 100);                     // an unmapped fader resting in its upper half
        r.block (resting);
        const auto s = stateWith (20);
        r.p.setStateInformation (s.getData(), (int) s.getSize());
        Midi nudge; nudge.cc (20, 101);
        r.block (nudge); r.pump();
        check (! r.p.receiving(), "RX-29 a fader already above 64 when it becomes mapped does not toggle RECEIVE when nudged");
    }

    // RX-30: LEARN against a restore
    {
        Rig r;
        r.p.armReceiveLearn();
        const auto s = stateWith (21);
        Midi late; late.cc (33, 100);
        // the mark itself is a controller: LEARN would capture it, so the block teaches with CC 60 first and re-arms
        r.block (Midi().cc (60, 10));
        check (r.p.receiveMapping() == "CC 60", "RX-30 LEARN captures the moved control");
        const bool forced = r.during ({}, [&] { r.p.armReceiveLearn(); r.p.setStateInformation (s.getData(), (int) s.getSize()); }, late);
        check (forced && r.p.receiveMapping() == "CC 21" && ! r.p.learningReceive(), "RX-30 restore during a block: a LEARN move later in that block cannot land (" + r.p.receiveMapping() + ")");
        r.pump();
        check (! r.p.receiving(), "RX-30 and it authorises nothing");
    }

    // RX-31: offline
    {
        Rig r;
        r.p.setNonRealtime (true);
        const bool forced = r.during (pressed(), [&] { r.p.setNonRealtime (false); });   // the host returns to real time mid-block
        r.pump();
        check (forced && ! r.p.receiving(), "RX-31 press in an offline block; the host returns to real time during it: RECEIVE is " + yes (r.p.receiving()));
        r.block (pressed()); r.pump();
        check (r.p.receiving(), "RX-31 a real-time press afterwards still counts");
    }

    // RX-32: MIDI PANIC is never lost: it outranks an explicit setting made while its block was still in progress
    {
        Rig r;
        const bool forced = r.during (Midi().cc (120, 0), [&] { r.p.setReceive (true); });
        r.pump();
        check (forced && ! r.p.receiving(), "RX-32 CC 120 in a block still in progress, then explicit RECEIVE on: PANIC wins");
        r.p.setReceive (true); r.pump();
        check (r.p.receiving(), "RX-32 explicit RECEIVE on afterwards holds");
    }

    // RP-09: a host's reset() clears every sound, from any thread, and leaves RECEIVE alone; PANIC does not
    {
        Rig r;
        r.p.instrument.params[wildband::kFeedback] = 0.95f;
        r.p.instrument.params[wildband::kMix] = 1.0f;
        wildband::Graph local;
        local.connect (wildband::kLocalAudioOut, wildband::kResAudioIn);
        auto play = [&] (int blocks) { float peak = 0; for (int b = 0; b < blocks; ++b) { r.block ({}); for (int c = 0; c < 2; ++c) peak = std::max (peak, r.audio.getMagnitude (c, 0, 512)); } return peak; };
        for (int round = 0; round < 4; ++round)      // a tail; a tail with a model switch behind it; a host that resets from its own thread; ROOM holding (docs/p1/ROOM.md, RM-11)
        {
            if (round == 3) { for (int i : { wildband::kRepeats, wildband::kDecay, wildband::kDelay, wildband::kReverb }) r.p.instrument.space[(size_t) i] = 1.0f; r.p.instrument.spaceOn = 1; }
            r.p.instrument.plans.publish (wildband::RoutingPlan::fromGraph (local));
            play (150);
            r.p.instrument.plans.publish (wildband::RoutingPlan::fromGraph (wildband::Graph()));      // the cable is pulled: only tails remain
            play (30);
            const int before = r.p.instrument.engine.resonator().model;
            if (round == 1) { r.p.modelParameter().setValueNotifyingHost (1.0f); play (1); }          // as a host does; 11 ms into it, the old engine still rings
            const int during = r.p.instrument.engine.resonator().model;
            check (round != 1 || (before == 0 && during == 2), "RP-09 the model did change (" + juce::String (before) + " to " + juce::String (during) + ")");
            const float ringing = play (1);
            r.p.setReceive (true);
            if (round == 2) { std::thread host ([&] { r.p.reset(); }); host.join(); } else r.p.reset();
            const float after = play (40);
            check (ringing > 1.0e-4f && juce::exactlyEqual (after, 0.0f), "RP-09 reset() " + juce::String (round == 0 ? "during a tail" : round == 1 ? "during a model switch" : round == 2 ? "from another thread" : "with ROOM holding (REPEATS and DECAY at the stop)") + ": peak before " + juce::String (ringing, 5) + ", after " + juce::String (after, 5));
            check (r.p.receiving(), "RP-09 and RECEIVE is still on");
            r.p.setReceive (false);
        }
        r.p.setReceive (true);
        r.p.panic();
        check (! r.p.receiving(), "RP-09 PANIC turns RECEIVE off, as before");
    }

    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// RECEIVE in the standalone (docs/p1/STANDALONE-RECEIVE.md): the plug-ins' authorization (ReceiverControl.h), the same
// classes and the same MIDI scan. The radio connects only while RECEIVE is on: never at start-up, on a settings
// restore, a station selection, a TUNE move or ordinary MIDI. RECEIVE is never saved; only its button, its learnt MIDI
// control, PANIC and destruction change it. Selecting a station only chooses what RECEIVE will play.
#pragma once

#include "Instrument.h"
#include "ReceiverControl.h"

namespace wildband
{

class StandaloneReceiver final : public juce::MidiInputCallback
{
public:
    explicit StandaloneReceiver (Instrument& i) : instrument (i) {}
    ~StandaloneReceiver() override { revoke(); }      // RECEIVE off, stream cancelled; Radio's destructor then joins its thread

    // ---- MIDI thread. RECEIVE's messages and CC 120 are taken here, as the plug-ins' block scan takes them; the
    // instrument sees everything else. Counts and publishes only: no lock, no network.
    void handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& m) override
    {
        const auto epoch = requests.beginBlock();           // a message is the standalone's block
        uint32_t toggles = 0;
        bool panicSeen = false;
        const int cc = m.isController() ? m.getControllerNumber() : -1;
        const bool mine = scan.scan (mapping, cc, cc >= 0 ? m.getControllerValue() : 0, m.isNoteOn() ? m.getNoteNumber() : -1,
                                     m.isNoteOff() ? m.getNoteNumber() : -1, false, toggles, panicSeen);
        requests.publishBlock (epoch, toggles, panicSeen);
        if (panicSeen)              // silent now; the next step revokes RECEIVE. Hushed after publishing (docs/p1/PANIC-FIX.md)
        {
            instrument.radio.hush();
            instrument.requestPanic();
            instrument.navSteps = 0;
            instrument.presetRequest = -1;
            instrument.panicPending = true;                 // the window turns MIC off
        }
        if (mine) { instrument.midiEvents.fetch_add (1); return; }
        instrument.handleIncomingMidiMessage (source, m);
    }

    // ---- message thread
    void setReceive (bool on)
    {
        const juce::ScopedLock sl (lock);
        requests.discardToggles();      // an explicit setting supersedes MIDI presses still pending
        control.setReceive (0, on);
        instrument.receiveGrants = control.grants();      // at once, so a PANIC after it outranks it (PR-4)
        if (! on) cancelLocked();
    }
    bool receiving() const { const juce::ScopedLock sl (lock); return control.receiving (0); }
    /** PANIC (its button): everything silent at once, RECEIVE revoked (SR-07). CC 120 comes through the MIDI input. */
    void panic()
    {
        const juce::ScopedLock sl (lock);
        instrument.radio.hush();
        instrument.receiveGrants = control.grants();      // before PANIC: a RECEIVE made before it is outranked (PR-4)
        instrument.requestPanic();
        instrument.navSteps = 0;
        instrument.presetRequest = -1;
        const int hushes = instrument.radio.hushCount();
        revokeLocked();
        instrument.radio.unhush (hushes);
    }
    void revoke() { const juce::ScopedLock sl (lock); revokeLocked(); }

    /** The station RECEIVE plays (a station chosen on the dial, by PREVIOUS, NEXT, a preset or an address, or TUNE
        resting on one). Never connects by itself; while RECEIVE is on, the next step retunes to it, or, for one that a
        trigger chose, the first step the budget allows (C6.5, A74). The newest selection replaces one still waiting. */
    void select (const juce::String& url, bool triggered = false) { const juce::ScopedLock sl (lock); selected = url; waits = triggered; }

    /** 30 Hz: MIDI's requests, then whether to hold a connection, as the plug-ins' timer decides it. audioRunning
        stands for the plug-ins' "the host is processing": the audio device is open. */
    void step (bool audioRunning)
    {
        const juce::ScopedLock sl (lock);
        const int hushes = instrument.radio.hushCount();     // before take(): see Plugin.cpp's timer
        const bool wasOn = control.receiving (0) || control.receiving (1);
        if (ReceiveRequests::applyTo (control, requests.take()))
        {
            instrument.panic = true;
            if (wasOn) instrument.holdStrike();      // PR-4: a RECEIVE this PANIC revoked restarted nothing (PT-06; the window's panic() holds it first)
            cancelLocked();
        }
        instrument.radio.unhush (hushes);
        instrument.receiveGrants = control.grants();      // PR-4: RECEIVE turned on releases STRIKE's PANIC hold

        const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        ReceiverControl::HostSnapshot h;
        h.prepared = audioRunning;
        h.lastCallback = audioRunning ? now : -1.0;
        control.updateHost (now, h);

        if (! control.shouldConnect (0) || selected.isEmpty()) { if (connected) cancelLocked(); return; }
        if (! connected)            // RECEIVE was just granted (or audio came back): the selected station, without tuner static
        {
            connected = true;
            playing = selected;
            budget.spend (now);
            instrument.radio.resume (playing);
            return;
        }
        if (selected != playing && (! waits || budget.allows (now)))      // a deliberate change of station while receiving: a retune, with static
        {
            playing = selected;
            budget.spend (now);
            instrument.radio.tune (playing);
        }
    }

    // ---- RECEIVE's MIDI control: LEARN, and the mapping, which is configuration (saved; RECEIVE itself never is)
    void armLearn() noexcept { mapping.armLearn(); }
    bool learning() const noexcept { return mapping.learning(); }
    void restoreMapping (int cc, int note) { const juce::ScopedLock sl (lock); requests.discardToggles(); mapping.restore (cc, note); }
    juce::String mappingText() const
    {
        const auto m = mapping.current();
        return m.cc >= 0 ? "CC " + juce::String (m.cc) : m.note >= 0 ? "note " + juce::String (m.note) : juce::String ("no MIDI control");
    }

    ReceiveMapping mapping;         // read by the MIDI thread; written by LEARN (MIDI thread) and restoreMapping

private:
    void revokeLocked()
    {
        requests.discardToggles();      // presses made before the revocation must not re-grant RECEIVE after it
        control.revokeAll();
        cancelLocked();
    }
    void cancelLocked()
    {
        if (connected) instrument.radio.resume ({});
        connected = false;
        playing.clear();
    }

    Instrument& instrument;
    ReceiveRequests requests;       // MIDI presses and PANIC, published per message
    ReceiveMidi scan;               // MIDI thread only
    juce::CriticalSection lock;     // the decision state below; never taken by the MIDI or audio thread
    ReceiverControl control;
    juce::String selected, playing;
    bool connected = false;
    RequestBudget budget;           // what a station chosen by a trigger waits for (C6.5; A74)
    bool waits = false;             // a trigger chose `selected`
};

} // namespace wildband

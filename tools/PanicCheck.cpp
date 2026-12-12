// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// PANIC in the plug-in (docs/p1/PANIC-FIX.md, PX-01..PX-06, PX-09) and for the whole instrument (docs/p1/PANIC-INSTRUMENT.md,
// PI-01..PI-05, PI-07, PI-08; PX-10 is retired into PI-07; KR-05, KORUPT on in either version: docs/p1/KORUPT.md; and PT-05, PT-06, PT-10: docs/p2/MODULATION-DESIGN-REVIEW.md): the real WildbandProcessor in this process, prepared as a host
// prepares it and called back in real time on an audio thread of its own, playing the local test stations; for PI-07, the
// bare instrument and the standalone's receiver (src/StandaloneReceiver.h), as its window drives them. Run through tools/run_panic_check.sh, which starts the server and sets
// WILDBAND_TEST_STATIONS. This thread is the message thread: the plug-in's timer runs only while it pumps, so a busy
// message thread can be imitated. Only what a host, the editor or the standalone reaches is used. The instrument's entry
// points were reached through requires-expressions so that this source could check the code before PANIC-INSTRUMENT; PI-07
// now drives StandaloneReceiver (SR-07), which that code does not have.
// Built with -fno-access-control: the harness's audio thread copies the instrument's LOCAL buffer after each block (PI-05).
//   wildband_panic_check [PX-NN | PI-NN ...]        the groups named, or all of them
#include "../src/Plugin.cpp"
#include "../src/StandaloneReceiver.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <thread>
#include <vector>

namespace
{
using namespace wildband;
int failures = 0, checks = 0;
void check (bool ok, const juce::String& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.toRawUTF8()); std::fflush (stdout); }
struct Tally { int cases = 0, sounded = 0, inconclusive = 0; };
std::map<juce::String, Tally> tally;     // per group: cases, cases that were not silent with the station heard, inconclusive ones

double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

// R6, added after the registration (disclosed in docs/p1/PANIC-FIX.md): heap allocations on the audio thread inside the
// plug-in's processBlock, counted over the whole run, with the instrument of tests/Tests.cpp's allocation gate.
using MallocLogger = void (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
extern "C" MallocLogger* malloc_logger;
std::atomic<int> audioAllocs { 0 }, allocControl { -1 };
std::atomic<bool> counting { false };
pthread_t audioThread {};
void countAllocs (uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
{
    if ((type & 2) != 0 && counting.load (std::memory_order_relaxed) && pthread_equal (pthread_self(), audioThread)) ++audioAllocs;
}
void pumpOnce() { juce::MessageManager::getInstance()->runDispatchLoopUntil (1); }
void pump (double seconds) { const double until = nowMs() + seconds * 1000.0; do pumpOnce(); while (nowMs() < until); }

/** What a stretch of the output holds; times from its start. */
struct Span
{
    int64_t nonZero = 0;
    float peak = 0, early = 0, late = 0;      // all of it; its first 0.1 s; from 0.1 s on
    double lastMs = -1;
    bool silent() const { return nonZero == 0; }
    juce::String str() const
    {
        if (silent()) return "every sample 0.0";
        return juce::String (nonZero) + " non-zero samples, peak " + juce::String (peak, 5) + " (first 0.1 s " + juce::String (early, 5)
             + ", after it " + juce::String (late, 5) + "), the last at " + juce::String (lastMs, 1) + " ms";
    }
};

/** A host: prepares the plug-in and calls it back in real time, `n` samples at a time, on its own thread, keeping every
    sample. For PX-10, the bare instrument instead, as the standalone's audio device drives it. */
struct Host
{
    WildbandProcessor p;
    Instrument* const bare;
    const double fs;
    const int n;
    std::vector<float> ringL, ringR, ringLocal;   // the last 20 s, by sample index; ringLocal: LOCAL's own samples (plug-in hosts)
    std::atomic<int64_t> begun { 0 }, done { 0 }, ccBlock { -1 };
    std::atomic<bool> sendCc120 { false }, running { true }, hold { false }, holding { false };
    std::atomic<uint32_t> midiWord { 0 };         // one three-byte message for the next block, on its last sample
    std::thread audio;

    Host (double rate, int block, Instrument* instrument = nullptr) : bare (instrument), fs (rate), n (block)
    {
        ringL.assign ((size_t) (20 * fs), 0.0f);
        ringR.assign ((size_t) (20 * fs), 0.0f);
        ringLocal.assign ((size_t) (20 * fs), 0.0f);
        if (bare != nullptr) bare->prepareForHost (fs, n);
        else p.prepareToPlay (fs, n);
        audio = std::thread ([this] { run(); });
    }
    ~Host()
    {
        running = false;
        audio.join();
        if (bare == nullptr) p.releaseResources();
    }
    Radio& radio() { return bare != nullptr ? bare->radio : p.instrument.radio; }

    void run()
    {
        juce::AudioBuffer<float> buffer (2, n);
        juce::MidiBuffer midi;
        if (bare == nullptr) audioThread = pthread_self();   // one plug-in host runs at a time
        if (bare == nullptr && allocControl.load() < 0)       // the counter's positive control, once
        {
            counting = true;
            { void* volatile q = std::malloc (64); std::free (q); }
            counting = false;
            allocControl = audioAllocs.exchange (0);
        }
        double t0 = nowMs();
        for (int64_t b = 0; running.load(); ++b)
        {
            if (hold.load())                                                 // a host between blocks: release, prepare, reset
            {
                holding = true;
                while (hold.load() && running.load()) std::this_thread::sleep_for (std::chrono::milliseconds (1));
                holding = false;
                t0 = nowMs() - 1000.0 * (double) b * n / fs;
            }
            midi.clear();
            if (sendCc120.exchange (false)) { midi.addEvent (juce::MidiMessage::allSoundOff (1), n - 1); ccBlock = b; }
            if (const auto w = midiWord.exchange (0); w != 0) midi.addEvent (juce::MidiMessage ((int) (w >> 16) & 0xff, (int) (w >> 8) & 0xff, (int) w & 0xff), n - 1);
            begun = b + 1;                                                   // block b begins
            buffer.clear();
            if (bare != nullptr) bare->renderForHost (buffer.getArrayOfWritePointers(), 2, n);
            else
            {
                counting = true;
                p.processBlock (buffer, midi);
                counting = false;
            }
            const auto size = (int64_t) ringL.size();
            for (int i = 0; i < n; ++i)
            {
                const auto at = (size_t) ((b * n + i) % size);
                ringL[at] = buffer.getSample (0, i);
                ringR[at] = buffer.getSample (1, i);
                if (bare == nullptr) ringLocal[at] = p.instrument.localBuf[i];      // this block's: one chunk, n <= its 2048
            }
            done.store (b + 1, std::memory_order_release);
            const double due = t0 + 1000.0 * (double) (b + 1) * n / fs;
            if (nowMs() > due + 20.0) t0 += nowMs() - due;                   // late (the machine was busy): go on in real time, no catch-up burst
            while (nowMs() < due) std::this_thread::sleep_for (std::chrono::microseconds (100));
        }
    }

    int64_t samples (double seconds) const { return (int64_t) std::llround (seconds * fs); }
    /** Until sample `end` has been produced, pumping the message loop meanwhile, or not (the message thread stalled). */
    void until (int64_t end, bool pumping = true)
    {
        while (done.load (std::memory_order_acquire) * n < end)
            if (pumping) pumpOnce(); else std::this_thread::sleep_for (std::chrono::milliseconds (1));
    }
    Span span (int64_t from, int64_t to) const
    {
        Span s;
        const auto size = (int64_t) ringL.size();
        const int64_t early = samples (0.1);
        for (int64_t k = from; k < to; ++k)
        {
            const auto at = (size_t) (k % size);
            const float v = std::max (std::abs (ringL[at]), std::abs (ringR[at]));
            if (v == 0.0f) continue;
            ++s.nonZero;
            s.lastMs = 1000.0 * (double) (k - from) / fs;
            s.peak = std::max (s.peak, v);
            float& part = k - from < early ? s.early : s.late;
            part = std::max (part, v);
        }
        return s;
    }
    /** The station plays: the receiver LIVE and the last 0.1 s not silent. Waits up to `limit` seconds. */
    bool heard (double limit)
    {
        const double until = nowMs() + limit * 1000.0;
        do
        {
            pump (0.05);
            const int64_t end = done.load (std::memory_order_acquire) * n;
            if (radio().state() == Radio::State::Playing && end > samples (0.1) && span (end - samples (0.1), end).peak > 1.0e-3f) return true;
        }
        while (nowMs() < until);
        return false;
    }
    /** PANIC as the editor's button makes it. Returns the origin: the first sample of the first block that begins after the call. */
    int64_t panicEditor()
    {
        p.panic();
        return begun.load() * n;
    }
    /** PANIC as MIDI CC 120 on the last sample of the next block. Returns the origin: that block's first sample. */
    int64_t panicMidi()
    {
        ccBlock = -1;
        sendCc120 = true;
        while (ccBlock.load() < 0) std::this_thread::yield();
        return ccBlock.load() * n;
    }
    int64_t panic (bool midi) { return midi ? panicMidi() : panicEditor(); }
    /** A three-byte MIDI message on the last sample of the next block. */
    void send (const juce::MidiMessage& m)
    {
        const auto* d = m.getRawData();
        while (midiWord.load() != 0) pumpOnce();
        midiWord = 0x80000000u | ((uint32_t) d[0] << 16) | ((uint32_t) d[1] << 8) | (uint32_t) (m.getRawDataSize() > 2 ? d[2] : 0);
    }
    /** The host stops calling back, releases, prepares and resets the plug-in, then calls back again. */
    void hostCycle()
    {
        hold = true;
        while (! holding.load()) std::this_thread::yield();
        p.releaseResources();
        p.prepareToPlay (fs, n);
        p.reset();
        hold = false;
    }
    /** Sound in the last 0.1 s, whatever its source. Waits up to `limit` seconds. */
    bool sounding (double limit)
    {
        const double until = nowMs() + limit * 1000.0;
        do
        {
            pump (0.05);
            const int64_t end = done.load (std::memory_order_acquire) * n;
            if (end > samples (0.1) && span (end - samples (0.1), end).peak > 1.0e-3f) return true;
        }
        while (nowMs() < until);
        return false;
    }

    void set (const char* name, float value) { for (auto* q : p.getParameters()) if (q->getName (16) == juce::String (name)) q->setValueNotifyingHost (value); }
    void tune (int slot) { set ("TUNE", ((float) slot + 0.5f) / (float) kNumStations); }
    void model (int m) { p.modelParameter().setValueNotifyingHost (p.modelParameter().convertTo0to1 ((float) m)); }
};

juce::String how (bool midi) { return midi ? "CC 120" : "editor"; }

/** PX-01..03: the station heard, 1 s more, PANIC, 1 s recorded; RECEIVE off; then an explicit RECEIVE, and the station
    heard again within 6 s. */
void playing (Host& h, const juce::String& group, const juce::String& name, bool midi)
{
    auto& t = tally[group];
    ++t.cases;
    const juce::String what = group + " " + name + ", " + how (midi);
    if (! h.heard (8.0)) { ++t.inconclusive; check (false, what + ": INCONCLUSIVE, the station was not heard within 8 s"); h.p.setReceive (true); return; }
    pump (1.0);
    const int64_t origin = h.panic (midi);
    bool off = ! h.p.receiving();                       // the editor: on return
    h.until (origin + h.samples (0.2));
    if (midi) off = ! h.p.receiving();                  // CC 120: 0.2 s after the origin
    h.until (origin + h.samples (1.0));
    const auto s = h.span (origin, origin + h.samples (1.0));
    t.sounded += ! s.silent();
    check (s.silent(), what + ": 1 s from the origin, " + s.str());
    const bool strikeHeld = h.p.instrument.strikeHeld.load();      // PR-4 (D21): held by PANIC, until a source is restarted
    h.p.setReceive (true);
    const bool back = h.heard (6.0);
    check (off && back, what + ": RECEIVE " + (off ? "off" : "NOT off") + (midi ? " 0.2 s after the origin" : " on return")
                          + "; the station " + (back ? "heard again" : "NOT heard") + " within 6 s of RECEIVE");
    if (back) check (strikeHeld && ! h.p.instrument.strikeHeld.load(), what + ": PT-06 STRIKE's plucks held by PANIC " + juce::String ((int) strikeHeld)
                                                                           + ", released by RECEIVE " + juce::String ((int) ! h.p.instrument.strikeHeld.load()));
}

enum class When { playing, connecting, buffering, retune };
const char* name (When w) { return w == When::playing ? "while playing" : w == When::connecting ? "while CONNECTING" : w == When::buffering ? "while BUFFERING" : "just after a retune"; }

/** PX-04, PX-09: PANIC in a receiver transition. `stalled`: the message thread does nothing for 1 s from the origin. */
void transition (Host& h, const juce::String& group, When when, bool midi, bool stalled)
{
    auto& t = tally[group];
    ++t.cases;
    const juce::String what = group + " " + name (when) + ", " + how (midi) + (stalled ? ", the message thread stalled 1 s" : "");
    bool ready = false;
    if (when == When::connecting || when == When::buffering)
    {
        h.p.setReceive (false);
        h.tune (when == When::connecting ? 2 : 4);      // 2: a station that never answers; 4: one with no burst, so the receiver buffers for 0.75 s
        pump (0.5);
        h.p.setReceive (true);
        const double limit = nowMs() + 3000.0;
        while (! ready && nowMs() < limit)
        {
            const auto st = h.radio().state();
            ready = st == (when == When::connecting ? Radio::State::Connecting : Radio::State::Buffering);
            if (! ready) { if (st == Radio::State::Idle) pumpOnce(); else std::this_thread::yield(); }     // the timer connects; then only watch
        }
    }
    else
    {
        h.tune (0);
        h.p.setReceive (true);
        if (! h.heard (8.0)) { ++t.inconclusive; check (false, what + ": INCONCLUSIVE, the station was not heard within 8 s"); return; }
        pump (1.0);
        ready = true;
        if (when == When::retune)
        {
            const int asked = h.radio().request();
            h.tune (3);                                 // another station; the timer asks for it once TUNE has rested 250 ms
            const double limit = nowMs() + 2000.0;
            while (h.radio().request() == asked && nowMs() < limit) pumpOnce();
            ready = h.radio().request() != asked;
        }
    }
    if (! ready) { ++t.inconclusive; check (false, what + ": INCONCLUSIVE, the transition was not caught"); h.tune (0); return; }
    const int64_t origin = h.panic (midi);
    const double length = stalled ? 1.6 : 3.0;
    int connects = -1;
    if (stalled) h.until (origin + h.samples (1.0), false);
    else { h.until (origin + h.samples (0.2)); connects = h.radio().connects.load(); }
    h.until (origin + h.samples (length));
    const auto s = h.span (origin, origin + h.samples (length));
    const auto state = h.radio().state();
    const bool off = ! h.p.receiving(), idle = state == Radio::State::Idle, none = connects < 0 || h.radio().connects.load() == connects;
    t.sounded += ! s.silent();
    check (s.silent(), what + ": " + juce::String (length, 1) + " s from the origin, " + s.str());
    check (off && idle && none, what + ": RECEIVE " + (off ? "off" : "ON") + ", the receiver " + Radio::name (state)
                                + (connects < 0 ? juce::String() : none ? juce::String (", no connection attempt from 0.2 s on") : juce::String (", a connection attempt from 0.2 s on")));
    h.tune (0);
}

/** PX-05: three PANICs within about 70 ms (editor, CC 120, editor), then RECEIVE. */
void repeated (Host& h)
{
    auto& t = tally["PX-05"];
    ++t.cases;
    h.tune (0);
    h.p.setReceive (true);
    if (! h.heard (8.0)) { ++t.inconclusive; check (false, "PX-05: INCONCLUSIVE, the station was not heard within 8 s"); return; }
    pump (1.0);
    const int64_t origin = h.panicEditor();
    pump (0.03);
    h.panicMidi();
    pump (0.03);
    h.panicEditor();
    h.until (origin + h.samples (1.0));
    const auto s = h.span (origin, origin + h.samples (1.0));
    t.sounded += ! s.silent();
    check (s.silent(), "PX-05 editor, CC 120, editor within 70 ms: 1 s from the first origin, " + s.str());
    h.p.setReceive (true);
    check (h.heard (6.0), "PX-05 then RECEIVE: the station heard again within 6 s");
}

/** PX-06: PANIC with RECEIVE already off, the engine still ringing after the fade-out. */
void alreadyOff (Host& h, bool midi)
{
    auto& t = tally["PX-06"];
    ++t.cases;
    const juce::String what = "PX-06 RECEIVE already off, " + how (midi);
    h.tune (0);
    h.p.setReceive (true);
    if (! h.heard (8.0)) { ++t.inconclusive; check (false, what + ": INCONCLUSIVE, the station was not heard within 8 s"); return; }
    pump (1.0);
    h.p.setReceive (false);
    pump (1.0);
    const int64_t end = h.done.load() * h.n;
    const float ringing = h.span (end - h.samples (0.1), end).peak;
    const int connects = h.radio().connects.load();
    const int64_t origin = h.panic (midi);
    h.until (origin + h.samples (1.0));
    const auto s = h.span (origin, origin + h.samples (1.0));
    const bool idle = h.radio().state() == Radio::State::Idle, none = h.radio().connects.load() == connects;
    t.sounded += ! s.silent();
    check (s.silent(), what + " (peak before " + juce::String (ringing, 5) + "): 1 s from the origin, " + s.str());
    check (idle && none && ! h.p.receiving(), what + ": the receiver " + Radio::name (h.radio().state()) + (none ? ", no connection attempt" : ", a connection attempt"));
}

// ---- PANIC for the whole instrument (docs/p1/PANIC-INSTRUMENT.md), registered before the change. The instrument's new
// entry points are reached through requires-expressions: on a build without them, the original behaviour is what runs
// (the standalone's button set instrument.panic; its TUNE tuned the radio), and a hold that cannot be observed is reported.
template <typename I> bool pressLocal (I& i) { if constexpr (requires (I& x) { x.restartLocal(); }) return i.restartLocal(); else return false; }
template <typename I> int localHeld (I& i) { if constexpr (requires (I& x) { x.localHeld(); }) return i.localHeld() ? 1 : 0; else return -1; }
juce::String held (int h) { return h < 0 ? "no hold to observe on this build" : h > 0 ? "held" : "NOT held"; }

/** LOCAL into the resonator's IN, the rest of the default patch as it is, or without any radio cable. */
Graph localIntoIn (bool radioCables = true)
{
    Graph g = legacyDefault();
    g.disconnect (kRadioAudioOut, kResAudioIn);
    g.connect (kLocalAudioOut, kResAudioIn);
    if (! radioCables) { g.disconnect (kRadioActivityOut, kResExciteIn); g.disconnect (kRadioLevelOut, kResDampIn); g.disconnect (kRadioLevelOut, kResDriftIn); }
    return g;
}
/** Everything PANIC must leave as it was (IR5): the patch, the parameters, MODEL, the three choices, both MIDI maps. */
juce::String settings (WildbandProcessor& p)
{
    juce::String s = juce::String (savePatch (p.patch(), true)) + " |";
    for (auto* q : p.getParameters()) s << " " << q->getName (16) << "=" << juce::String (q->getValue(), 6);
    s << " | " << p.instrument.dissolve.load() << "/" << p.instrument.decay.load() << "/" << p.instrument.drift.load() << " |";
    for (int n = 0; n < 128; ++n) { if (p.instrument.ccMap[(size_t) n].load() >= 0) s << " c" << n << "=" << p.instrument.ccMap[(size_t) n].load(); if (p.instrument.noteMap[(size_t) n].load() >= 0) s << " n" << n << "=" << p.instrument.noteMap[(size_t) n].load(); }
    return s + " | RECEIVE " + p.receiveMapping();
}

/** PI-01: LOCAL into IN, each model, FEEDBACK 0.55 and 1.0, the default place; R3 for 1 s. */
void localOnly (bool midi)
{
    auto& t = tally["PI-01"];
    for (int m = 0; m < kNumModels; ++m)
        for (const float feedback : { 0.55f, 1.0f })
        {
            ++t.cases;
            const juce::String what = "PI-01 LOCAL into IN, " + juce::String (modelNames[m]) + ", FEEDBACK " + juce::String (feedback, 2) + ", " + how (midi);
            Host h (48000.0, 64);
            h.p.setPatch (localIntoIn());
            h.model (m);
            h.set ("FEEDBACK", feedback);
            if (! h.sounding (3.0)) { ++t.inconclusive; check (false, what + ": INCONCLUSIVE, LOCAL not heard within 3 s"); continue; }
            pump (1.0);
            const int64_t origin = h.panic (midi);
            h.until (origin + h.samples (1.0));
            const auto s = h.span (origin, origin + h.samples (1.0));
            t.sounded += ! s.silent();
            check (s.silent(), what + ": 1 s from the origin, " + s.str());
        }
}

/** KR-05 (docs/p1/KORUPT.md): LOCAL into IN, KORUPT on in either version; R3 for 1 s. PANIC turns the original back to the
    corrected version, which is silent on silence (the original sounds on it: F3), and leaves KORUPT on, as a setting. */
void koruptPanic (bool original, bool midi)
{
    auto& t = tally["KR-05"];
    ++t.cases;
    const juce::String what = juce::String ("KR-05 LOCAL into IN, KORUPT on, ") + (original ? "the original" : "corrected") + ", " + how (midi);
    Host h (48000.0, 64);
    h.p.setPatch (localIntoIn());
    h.p.setKorupt (true);
    h.p.instrument.koruptOriginal = original;
    if (! h.sounding (3.0)) { ++t.inconclusive; check (false, what + ": INCONCLUSIVE, LOCAL not heard within 3 s"); return; }
    pump (1.0);
    const int64_t origin = h.panic (midi);
    h.until (origin + h.samples (1.0));
    const auto s = h.span (origin, origin + h.samples (1.0));
    t.sounded += ! s.silent();
    check (s.silent() && ! h.p.instrument.koruptOriginal.load() && h.p.instrument.koruptOn.load() == 1, what + ": 1 s from the origin, " + s.str() + "; the original "
           + (h.p.instrument.koruptOriginal.load() ? "STILL ON" : "off") + ", KORUPT " + (h.p.instrument.koruptOn.load() == 1 ? "on" : "OFF"));
}

/** LI-04 (docs/p1/LOOP.md), IR8 with LOOP: LOCAL into IN, LOOP playing or capturing it, then PANIC. Exact silence for 1 s, the
    loop STOPPED and kept; nothing of IR3's list starts it again for 3 s (a restore empties it instead: LI-06, StateCheck); the
    host's release, prepare and reset at the same rate keep it (LD8); PLAY plays it again. */
void loopPanic (bool capturing, bool midi)
{
    auto& t = tally["LI-04"];
    ++t.cases;
    const juce::String what = juce::String ("LI-04 LOCAL into IN, LOOP ") + (capturing ? "capturing" : "playing") + " it, " + how (midi);
    Host h (48000.0, 64);
    h.p.setPatch (localIntoIn (false));
    if (! h.sounding (3.0)) { ++t.inconclusive; check (false, what + ": INCONCLUSIVE, LOCAL not heard within 3 s"); return; }
    auto& e = h.p.instrument.engine;
    auto state = [&] { return (loop::State) e.loopState.load(); };
    auto named = [&] { static const char* names[] = { "EMPTY", "CAPTURING", "PLAYING", "STOPPED" }; return juce::String (names[(int) state()]); };
    auto press = [&] (int a) { h.p.instrument.loopActions[(size_t) a].fetch_add (1); pump (0.1); };
    press (kLoopCapture);
    pump (1.0);
    if (! capturing) press (kLoopCapture);                  // the second CAPTURE ends it, and the loop plays
    if (state() != (capturing ? loop::State::capturing : loop::State::playing)) { ++t.inconclusive; check (false, what + ": INCONCLUSIVE, LOOP " + named()); return; }
    const int64_t origin = h.panic (midi);
    h.until (origin + h.samples (1.0));
    const auto s = h.span (origin, origin + h.samples (1.0));
    const float kept = e.loopSeconds.load();
    t.sounded += ! s.silent();
    check (s.silent() && state() == loop::State::stopped && kept > 0.5f, what + ": 1 s from the origin, " + s.str() + "; LOOP " + named() + ", " + juce::String (kept, 2) + " s kept");
    const int64_t from = h.begun.load() * h.n;
    for (const int note : { 48, 60, 72 }) { h.send (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100)); pump (0.05); h.send (juce::MidiMessage::noteOff (1, note)); }
    for (const int cc : { 1, 7, 64, 74 }) h.send (juce::MidiMessage::controllerEvent (1, cc, 127));
    for (auto* q : h.p.getParameters())      // every parameter but MODEL; the mixer's MUTEs to off, so that PLAY below is heard (P2)
        if (q->getName (16) != "MODEL") q->setValueNotifyingHost (q->getName (16) == "TUNE" ? 0.62f : q->getName (16).startsWith ("MIXER MUTE") ? 0.0f : 0.8f);
    pump (0.3);
    h.hostCycle();
    pump (0.3);
    { auto g = localIntoIn (false); g.disconnect (kRoomActivityOut, kResPitchIn); g.connect (kRadioLevelOut, kResPitchIn); h.p.setPatch (g); }
    h.until (from + h.samples (3.0));
    const auto quiet = h.span (from, from + h.samples (3.0));
    t.sounded += ! quiet.silent();
    check (quiet.silent() && state() == loop::State::stopped && juce::exactlyEqual (e.loopSeconds.load(), kept),
           what + ": then notes, controllers, automation (LOOP's five too), the host's release, prepare and reset, a patch edit: 3 s, " + quiet.str() + "; LOOP " + named()
           + ", " + juce::String (e.loopSeconds.load(), 2) + " s");
    press (kLoopPlay);
    const int64_t at = h.begun.load() * h.n;
    h.until (at + h.samples (0.5));
    const auto back = h.span (at - h.samples (0.1), at + h.samples (0.5));
    const auto before = state();
    h.hostCycle();
    pump (0.3);
    check (! back.silent() && before == loop::State::playing && state() == loop::State::playing,
           what + ": then PLAY: " + (back.silent() ? juce::String ("SILENT") : "peak " + juce::String (back.peak, 4)) + " within 0.5 s; LOOP " + named() + " after the host's release, prepare and reset");
}

/** RT-12 (docs/p2/ROUTING.md) in the plug-in: DP-8 (every module heard by a cable) and DP-9 (LOOP recording the resonator
    through ROOM, the feedback point; channel 1 muted), as tests/fixtures/patches has them but with LOCAL in the radio's
    place; LOOP playing; PANIC from the editor's path or CC 120. Exact silence for 1 s from the origin; LOOP stopped and
    kept; the patch and the mixer unchanged (IR5); notes, controllers and the host's release, prepare and reset bring
    nothing back for 2 s (IR2, IR3). */
void demoPanic (int dp, bool midi)
{
    auto& t = tally["RT-12"];
    ++t.cases;
    const juce::String what = "RT-12 DP-" + juce::String (dp) + " (LOCAL for the radio), LOOP playing, " + how (midi);
    Host h (48000.0, 64);
    Graph g = localIntoIn (false);
    const Graph cables = loadPatch (dp == 8 ? "local.audio_out|korupt.audio_in;local.audio_out|dissolve.audio_in;local.audio_out|space.filter_in;local.audio_out|loop.audio_in;"
                                              "korupt.mixed_out|mixer.in_2;dissolve.audio_out|mixer.in_3;loop.audio_out|mixer.in_4;space.reverb_out|mixer.in_4"
                                            : "rings.audio_out|space.delay_in;space.reverb_out|loop.audio_in;loop.audio_out|mixer.in_2");
    for (int i = 0; i < cables.size(); ++i) g.connect (cables[i].from, cables[i].to);
    h.p.setPatch (g);
    if (dp == 9) h.p.mixerParameter (kMixMute1).setValueNotifyingHost (1.0f);
    auto& e = h.p.instrument.engine;
    auto state = [&] { return (loop::State) e.loopState.load(); };
    auto press = [&] (int a) { h.p.instrument.loopActions[(size_t) a].fetch_add (1); pump (0.1); };
    h.until (h.samples (0.5));      // the host running first: DP-9 has nothing to hear until LOOP plays
    press (kLoopCapture);
    pump (1.0);
    press (kLoopCapture);
    if (state() != loop::State::playing) { ++t.inconclusive; check (false, what + ": INCONCLUSIVE, LOOP not playing (state " + juce::String ((int) state()) + ", " + juce::String (e.loopSeconds.load(), 2) + " s)"); return; }
    if (! h.sounding (3.0)) { ++t.inconclusive; check (false, what + ": INCONCLUSIVE, nothing heard within 3 s of LOOP playing"); return; }      // DP-9 sounds only once LOOP plays (channel 1 muted)
    const juce::String patchBefore (savePatch (h.p.patch(), true));
    juce::String mixBefore, mixAfter;
    for (int i = 0; i < kNumMixerParams; ++i) mixBefore << " " << juce::String (h.p.mixerParameter (i).getValue(), 3);
    const int64_t origin = h.panic (midi);
    h.until (origin + h.samples (1.0));
    const auto s = h.span (origin, origin + h.samples (1.0));
    const float kept = e.loopSeconds.load();
    for (int i = 0; i < kNumMixerParams; ++i) mixAfter << " " << juce::String (h.p.mixerParameter (i).getValue(), 3);
    t.sounded += ! s.silent();
    check (s.silent() && state() == loop::State::stopped && kept > 0.5f && juce::String (savePatch (h.p.patch(), true)) == patchBefore && mixAfter == mixBefore,
           what + ": 1 s from the origin, " + s.str() + "; LOOP stopped with " + juce::String (kept, 2) + " s kept; the patch and the mixer (" + mixAfter + ") unchanged");
    const int64_t from = h.begun.load() * h.n;
    for (const int note : { 48, 60, 72 }) { h.send (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100)); pump (0.05); h.send (juce::MidiMessage::noteOff (1, note)); }
    for (const int cc : { 1, 7, 64, 74 }) h.send (juce::MidiMessage::controllerEvent (1, cc, 127));
    pump (0.3);
    h.hostCycle();
    h.until (from + h.samples (2.0));
    const auto quiet = h.span (from, from + h.samples (2.0));
    t.sounded += ! quiet.silent();
    check (quiet.silent() && state() == loop::State::stopped, what + ": then notes, controllers and the host's release, prepare and reset: 2 s, " + quiet.str());
}

/** PI-02: LOCAL into IN and the radio playing, its HITS into STRIKE; R3 for 1 s, and RECEIVE off. */
void localAndRadio (bool midi)
{
    auto& t = tally["PI-02"];
    ++t.cases;
    const juce::String what = "PI-02 LOCAL into IN, the radio playing (HITS into STRIKE), FEEDBACK 1.00, " + how (midi);
    Host h (48000.0, 64);
    h.p.setPatch (localIntoIn());
    h.set ("FEEDBACK", 1.0f);
    h.tune (0);
    h.p.setReceive (true);
    if (! h.heard (8.0)) { ++t.inconclusive; check (false, what + ": INCONCLUSIVE, the station was not heard within 8 s"); return; }
    pump (1.0);
    const int64_t origin = h.panic (midi);
    h.until (origin + h.samples (0.2));
    const bool off = ! h.p.receiving();
    h.until (origin + h.samples (1.0));
    const auto s = h.span (origin, origin + h.samples (1.0));
    t.sounded += ! s.silent();
    check (s.silent() && off, what + ": 1 s from the origin, " + s.str() + "; RECEIVE " + (off ? "off" : "NOT off") + " 0.2 s after it");
}

/** PI-03: after PANIC with LOCAL into IN, nothing re-arms anything for 5 s; and PANIC changed no setting (IR5). */
void nothingRearms()
{
    auto& t = tally["PI-03"];
    ++t.cases;
    Host h (48000.0, 64);
    h.p.setPatch (localIntoIn());
    h.set ("FEEDBACK", 1.0f);
    if (! h.sounding (3.0)) { ++t.inconclusive; check (false, "PI-03: INCONCLUSIVE, LOCAL not heard within 3 s"); return; }
    pump (1.0);
    juce::MemoryBlock same, plain;
    h.p.getStateInformation (same);
    { WildbandProcessor fresh; fresh.getStateInformation (plain); }          // the default patch
    const auto before = settings (h.p);
    const int64_t origin = h.panicEditor();
    h.until (origin + h.samples (0.2));
    const auto after = settings (h.p);
    check (after == before, "PI-03 (IR5) PANIC changed no setting" + (after == before ? juce::String() : ": before " + before + "; after " + after));
    juce::StringArray done;
    auto step = [&] (const juce::String& name, std::function<void()> f) { f(); done.add (name); pump (0.3); };
    step ("notes", [&] { for (const int note : { 48, 60, 72 }) { h.send (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100)); pump (0.05); h.send (juce::MidiMessage::noteOff (1, note)); } });
    step ("controllers 1, 7, 64, 74 and 120", [&] { for (const int cc : { 1, 7, 64, 74, 120 }) h.send (juce::MidiMessage::controllerEvent (1, cc, 127)); });
    step ("automation of the ten knobs (TUNE across a station) and MODEL", [&]
          { for (auto* q : h.p.getParameters()) if (q->getName (16) != "MODEL") q->setValueNotifyingHost (q->getName (16) == "TUNE" ? 0.62f : q->getName (16).startsWith ("MIXER MUTE") ? 0.0f : 0.8f);
            h.model (2); });
    step ("the same state restored", [&] { h.p.setStateInformation (same.getData(), (int) same.getSize()); });
    step ("the host's release, prepare and reset", [&] { h.hostCycle(); });
    step ("a patch edit (a cable into PITCH)", [&] { auto g = localIntoIn(); g.disconnect (kRoomActivityOut, kResPitchIn); g.connect (kRadioLevelOut, kResPitchIn); h.p.setPatch (g); });
    step ("a state with the default patch restored", [&] { h.p.setStateInformation (plain.getData(), (int) plain.getSize()); });
    h.until (origin + h.samples (5.0));
    const auto s = h.span (origin, origin + h.samples (5.0));
    t.sounded += ! s.silent();
    check (s.silent(), "PI-03 for 5 s from PANIC (" + done.joinIntoString (", ") + "): " + s.str());
}

/** PI-04: RECEIVE pressed after PANIC, LOCAL into IN, the radio patched nowhere: it re-arms the radio only. */
void receiveOnlyRadio()
{
    auto& t = tally["PI-04"];
    ++t.cases;
    Host h (48000.0, 64);
    h.p.setPatch (localIntoIn (false));
    h.set ("FEEDBACK", 1.0f);
    h.tune (0);
    if (! h.sounding (3.0)) { ++t.inconclusive; check (false, "PI-04: INCONCLUSIVE, LOCAL not heard within 3 s"); return; }
    pump (1.0);
    const int64_t origin = h.panicEditor();
    h.until (origin + h.samples (0.5));
    const int connects = h.radio().connects.load();
    h.p.setReceive (true);
    const int64_t press = h.begun.load() * h.n;
    h.until (press + h.samples (3.0));
    const auto s = h.span (press, press + h.samples (3.0));
    const bool playing = h.radio().state() == Radio::State::Playing && h.radio().connects.load() > connects;
    const int local = localHeld (h.p.instrument);
    t.sounded += ! s.silent();
    check (s.silent() && playing && local == 1, "PI-04 RECEIVE after PANIC, LOCAL into IN, the radio patched nowhere: 3 s from the press, " + s.str()
                                                + "; the receiver " + Radio::name (h.radio().state()) + ", " + juce::String (h.radio().connects.load() - connects)
                                                + " connection(s); LOCAL " + held (local));
}

/** PI-05: LOCAL's gesture after PANIC: sound within 50 ms, and LOCAL's first second is a new LOCAL's, sample for sample. */
void localGesture()
{
    auto& t = tally["PI-05"];
    ++t.cases;
    Host h (48000.0, 64);
    h.p.setPatch (localIntoIn (false));
    if (! h.sounding (3.0)) { ++t.inconclusive; check (false, "PI-05: INCONCLUSIVE, LOCAL not heard within 3 s"); return; }
    pump (1.0);
    const int64_t origin = h.panicEditor();
    h.until (origin + h.samples (0.5));
    const int connects = h.radio().connects.load();
    if (! pressLocal (h.p.instrument)) { check (false, "PI-05 LOCAL's gesture after PANIC: this build has no LOCAL gesture to press"); return; }
    const int64_t press = h.begun.load() * h.n;
    h.until (press + h.samples (1.2));
    const int64_t from = press - h.n;                  // the block that had begun when LOCAL was pressed may already restart it
    int64_t first = -1;
    for (int64_t k = from; k < press + h.samples (0.05) && first < 0; ++k) if (h.ringLocal[(size_t) (k % (int64_t) h.ringLocal.size())] != 0.0f) first = k;
    const auto heard = h.span (from, press + h.samples (0.05));
    TestSource fresh;
    fresh.prepare (48000.0);
    int64_t differ = first < 0 ? -1 : 0;
    if (first >= 0) for (int64_t k = 0; k < h.samples (1.0); ++k) differ += ! juce::exactlyEqual (h.ringLocal[(size_t) ((first + k) % (int64_t) h.ringLocal.size())], fresh.next());
    const bool quiet = ! h.p.receiving() && h.radio().connects.load() == connects;
    check (! heard.silent() && differ == 0 && quiet, "PI-05 LOCAL's gesture after PANIC: within 50 ms of the press " + (heard.silent() ? juce::String ("SILENT") : "peak " + juce::String (heard.peak, 5))
                                                     + "; LOCAL's first second against a new LOCAL's: " + (differ < 0 ? juce::String ("LOCAL did not start") : juce::String (differ) + " samples differ")
                                                     + "; RECEIVE " + (h.p.receiving() ? "ON" : "off") + ", " + juce::String (h.radio().connects.load() - connects) + " connection(s)");
}

/** PI-07, amended to SR-07 (docs/p1/STANDALONE-RECEIVE.md): the standalone (the bare instrument and its receiver; its PANIC as
    the button and CC 120 reach them), RECEIVE on, the radio playing and LOCAL into IN. After PANIC, RECEIVE is off; neither TUNE
    nor a station gesture brings the radio back; RECEIVE does. */
void standalone (const juce::String& url, const juce::String& other, bool midi)
{
    auto& t = tally["PI-07"];
    ++t.cases;
    const juce::String what = juce::String ("PI-07 the standalone, ") + (midi ? "CC 120" : "its PANIC button");
    Instrument instrument;
    Host h (48000.0, 64, &instrument);
    StandaloneReceiver receiver { instrument };
    instrument.params[kFeedback] = 1.0f;
    instrument.cables.publish ({ Legacy { localIntoIn() } });
    auto run = [&] (double seconds)            // the helper keeps sending ROOM's values, and the window's timer runs
    {
        const double until = nowMs() + seconds * 1000.0;
        do { instrument.publishRoom ({ 0.5f, 0.5f, 0.5f }); if (instrument.panicPending.exchange (false)) receiver.panic(); receiver.step (true); pump (0.03); } while (nowMs() < until);
    };
    receiver.select (url);
    receiver.setReceive (true);
    receiver.step (true);
    if (! h.heard (8.0)) { ++t.inconclusive; check (false, what + ": INCONCLUSIVE, the station was not heard within 8 s"); return; }
    run (1.0);
    if (midi) receiver.handleIncomingMidiMessage (nullptr, juce::MidiMessage::allSoundOff (1));
    else receiver.panic();
    const int64_t origin = h.begun.load() * h.n;
    run (1.0);
    h.until (origin + h.samples (1.0));
    const auto s = h.span (origin, origin + h.samples (1.0));
    const bool idle = h.radio().state() == Radio::State::Idle;
    const bool off = ! receiver.receiving();
    const bool neutral = juce::exactlyEqual (instrument.roomLevel.load(), 0.0f) && juce::exactlyEqual (instrument.roomActivity.load(), 0.0f) && juce::exactlyEqual (instrument.roomBrightness.load(), 0.0f);
    t.sounded += ! s.silent();
    check (s.silent() && idle && off && neutral, what + ": 1 s from the origin, " + s.str() + "; the receiver " + Radio::name (h.radio().state()) + ", RECEIVE " + (off ? "off" : "ON")
                                                 + "; ROOM's signals " + (neutral ? "neutral" : "NOT neutral (" + juce::String (instrument.roomLevel.load(), 3) + ")"));
    const int connects = h.radio().connects.load();
    instrument.cables.publish ({ Legacy { legacyDefault() } });       // the radio into IN: a patch edit re-arms nothing
    instrument.params[kTune] = dialCentre (3, kNumStations);                         // TUNE moved to another station, and followed
    receiver.select (other);
    receiver.select (url);                                                           // then a station gesture
    const int64_t moved = h.begun.load() * h.n;
    run (1.5);
    h.until (moved + h.samples (1.5));
    const auto m = h.span (moved, moved + h.samples (1.5));
    const int made = h.radio().connects.load() - connects;
    check (m.silent() && made == 0 && ! receiver.receiving(), what + ": then the radio patched into IN, TUNE moved and a station gesture: 1.5 s, " + m.str() + ", the receiver "
                                                              + Radio::name (h.radio().state()) + ", " + juce::String (made) + " connection(s), RECEIVE " + (receiver.receiving() ? "ON" : "off"));
    receiver.setReceive (true);                                                      // RECEIVE: the only way back
    receiver.step (true);
    check (h.heard (8.0), what + ": then RECEIVE: the station heard again within 8 s");
}

/** PT-05, the sample-and-hold's half (MODULATION-DESIGN-REVIEW.md, section 7.4; A67. DRIFT's half comes with DRIFT, step 3):
    the standalone's instrument, LOCAL into IN, MIC's HITS trigger into the S&H's TRIGGER IN, MIC's LEVEL into SIGNAL IN and
    HOLD OUT into ROOM's CUTOFF and into STRIKE (COUPLE full). Through PANIC the held value stays (C4.4) and MIC, held, triggers nothing (a trigger would
    sample its LEVEL, 0 while held), the output exactly silent, while the helper keeps sending a LEVEL and a HITS that rises
    every 0.2 s. Then a restore, as the plug-in flags it for LOOP (LI-06), clears the value to 0 (C4.3) */
void sampleAndHold()
{
    auto& t = tally["PT-05"];
    ++t.cases;
    Instrument instrument;
    Host h (48000.0, 64, &instrument);
    Graph g = localIntoIn (false);
    g.connect (kRoomHitsTrigOut, kShTriggerIn);
    g.connect (kRoomLevelOut, kShSignalIn);
    g.connect (kShHoldOut, kSpaceCutoffIn, -0.5f);
    g.connect (kShHoldOut, kResExciteIn);      // and into STRIKE, alone: the first STRIKE source that stays up through PANIC (C4.4; PR-4)
    instrument.params[kCouple] = 1.0f;
    instrument.cables.publish ({ Legacy { g } });
    auto run = [&] (double seconds, EnvFrame f, bool toggle = false)      // the helper's values; with toggle, HITS up and down every 0.1 s
    {
        const double start = nowMs(), until = start + seconds * 1000.0;
        do
        {
            EnvFrame x = f;
            if (toggle && ((int64_t) ((nowMs() - start) / 100.0) & 1) != 0) x.activity = 0.0f;
            instrument.publishRoom (x);
            pump (0.01);
        } while (nowMs() < until);
    };
    auto held = [&]      // between two blocks
    {
        h.hold = true;
        while (! h.holding.load()) std::this_thread::sleep_for (std::chrono::milliseconds (1));
        const float v = instrument.engine.output (kShHoldOut, 0);
        h.hold = false;
        return v;
    };
    if (! h.sounding (3.0)) { ++t.inconclusive; check (false, "PT-05: INCONCLUSIVE, LOCAL not heard within 3 s"); return; }
    run (0.3, { 0.6f, 0.0f, 0.5f });
    run (0.3, { 0.6f, 0.6f, 0.5f });
    const float before = held();
    auto hits = [&] { h.hold = true; while (! h.holding.load()) std::this_thread::sleep_for (std::chrono::milliseconds (1)); const int k = instrument.engine.resonator().hits; h.hold = false; return k; };
    const int heldHits = hits();      // the S&H's 0.6 plucked STRIKE as it was sampled; nothing after this until a source is restarted
    instrument.requestPanic();
    const int64_t origin = h.begun.load() * h.n;
    run (1.0, { 0.9f, 0.6f, 0.5f }, true);
    h.until (origin + h.samples (1.0));
    const float through = held();
    const auto s = h.span (origin, origin + h.samples (1.0));
    t.sounded += ! s.silent();
    check (before > 0.55f && before < 0.65f && juce::exactlyEqual (through, before) && s.silent(),
           "PT-05 the sample-and-hold through PANIC: " + juce::String (before, 4) + " held before (MIC's LEVEL, 0.6, at its HITS), " + juce::String (through, 4)
           + " after 1 s of MIC's HITS rising every 0.2 s and its LEVEL at 0.9, MIC held; 1 s from the origin, " + s.str());
    run (0.5, { 0.9f, 0.6f, 0.5f }, true);
    const bool stillHeld = hits() == heldHits;
    instrument.roomHeld = false;      // MIC's gesture (the standalone's setRoom): a source restarted (PR-4)
    run (0.3, { 0.1f, 0.0f, 0.5f });
    run (0.3, { 0.1f, 0.6f, 0.5f });
    run (0.3, { 0.8f, 0.0f, 0.5f });
    run (0.3, { 0.8f, 0.6f, 0.5f });
    const int rearmed = hits() - heldHits;
    check (stillHeld && rearmed >= 1, "PT-06 (the S&H, in the instrument) STRIKE held after PANIC: no pluck while every source is held; after MIC's gesture, the S&H's next rise plucks ("
                                      + juce::String (rearmed) + ")");
    instrument.loopEmpty = true;      // a restore: the flag the plug-in's setStateInformation sets (LI-06)
    run (0.1, { 0.9f, 0.0f, 0.5f });
    const float restored = held();
    check (before > 0.55f && juce::exactlyEqual (restored, 0.0f), "PT-05 then a restore, from a value held: HOLD OUT " + juce::String (restored, 4) + " (0: C4.3, not saved, C4.6)");

    // PR-4's other gestures, and PR-3: a restore releases nothing. The hold itself, after some blocks
    auto heldAfter = [&] { pump (0.05); return instrument.strikeHeld.load(); };
    instrument.requestPanic();
    const bool panicked = heldAfter();
    instrument.loopEmpty = true;
    const bool keptByRestore = heldAfter();
    instrument.loopActions[kLoopPlay].fetch_add (1);      // PLAY on an empty LOOP restarts no source (the owner, A67's review, 4)
    const bool emptyPlayKept = heldAfter() && instrument.engine.loopState.load() == (int) ::loop::State::empty;
    instrument.loopActions[kLoopCapture].fetch_add (1);   // a loop, then PANIC: LOOP STOPPED with something to play (IR8)
    pump (0.3);
    instrument.loopActions[kLoopCapture].fetch_add (1);
    pump (0.1);
    instrument.requestPanic();
    const bool stopped = heldAfter() && instrument.engine.loopState.load() == (int) ::loop::State::stopped;
    instrument.loopActions[kLoopPlay].fetch_add (1);      // PLAY that restarts it: a source restarted
    const bool byPlay = ! heldAfter() && instrument.engine.loopState.load() == (int) ::loop::State::playing;
    instrument.requestPanic();
    heldAfter();
    instrument.restartLocal();
    const bool byLocal = ! heldAfter();
    check (panicked && keptByRestore && emptyPlayKept && stopped && byPlay && byLocal,
           "PT-06 (the instrument) STRIKE's hold: set by PANIC " + juce::String ((int) panicked) + ", kept through a restore (PR-3) " + juce::String ((int) keptByRestore)
               + ", kept by PLAY on an empty LOOP " + juce::String ((int) emptyPlayKept) + ", set again by PANIC over a loop " + juce::String ((int) stopped)
               + ", released by PLAY restarting it " + juce::String ((int) byPlay) + " and by LOCAL's gesture " + juce::String ((int) byLocal) + " (RECEIVE's needs a radio: not tested here)");

    // A gesture made before PANIC, which the audio thread has not seen yet, releases nothing after it: PANIC outranks it,
    // as it outranks every toggle in its block (PLAY and CC 120 in one host block; RECEIVE and the editor's PANIC in one step)
    auto beforePanic = [&] (auto gesture)
    {
        h.hold = true;
        while (! h.holding.load()) std::this_thread::sleep_for (std::chrono::milliseconds (1));
        gesture();
        instrument.requestPanic();
        h.hold = false;
        return heldAfter();
    };
    const bool playFirst = beforePanic ([&] { instrument.loopActions[kLoopPlay].fetch_add (1); });
    const bool grantFirst = beforePanic ([&] { instrument.receiveGrants.fetch_add (1); });      // as a shell publishes RECEIVE turned on
    check (playFirst && grantFirst, "PT-06 (the instrument) a gesture made before PANIC, unseen by the audio thread, releases nothing after it: held after PLAY "
                                    + juce::String ((int) playFirst) + ", after RECEIVE turned on " + juce::String ((int) grantFirst));
}

/** PT-05 and PT-06, DRIFT's forms (MODULATION-DESIGN-REVIEW.md, section 7.4; A68): the standalone's instrument, LOCAL into IN,
    DRIFT A into STRIKE and B into ROOM's CUTOFF (COUPLE full), A at SPEED and RANGE 1, so that it rises through STRIKE's 0.35
    several times a second. Before PANIC, A plucks STRIKE. Through PANIC, A and B keep moving (C3.9) while the output stays
    exactly silent and STRIKE is plucked no more (PR-4, D21); after LOCAL's gesture, a source restarted, A plucks again */
void driftThroughPanic()
{
    auto& t = tally["PT-05"];
    ++t.cases;
    Instrument instrument;
    Host h (48000.0, 64, &instrument);
    Graph g = localIntoIn (false);
    g.connect (kDriftAOut, kResExciteIn);
    g.connect (kDriftBOut, kSpaceCutoffIn, -0.5f);
    instrument.params[kCouple] = 1.0f;
    instrument.driftKnobs[kDriftASpeed] = 1.0f;
    instrument.driftKnobs[kDriftARange] = 1.0f;
    instrument.driftKnobs[kDriftBSpeed] = 0.9f;
    instrument.cables.publish ({ Legacy { g } });
    auto between = [&] (auto read)      // between two blocks
    {
        h.hold = true;
        while (! h.holding.load()) std::this_thread::sleep_for (std::chrono::milliseconds (1));
        const auto v = read();
        h.hold = false;
        return v;
    };
    auto hits = [&] { return between ([&] { return instrument.engine.resonator().hits; }); };
    auto a = [&] { return between ([&] { return instrument.engine.output (kDriftAOut, 0); }); };
    auto b = [&] { return between ([&] { return instrument.engine.output (kDriftBOut, 0); }); };
    // A read between blocks every 2 ms, through a detector as STRIKE's: the rises STRIKE hears. DRIFT's path is not the
    // clock's, so each window waits, bounded, for the rises it needs, rather than counting a fixed time
    auto watch = [&] (int wanted, double atLeast, double atMost)
    {
        TriggerDetector d;
        int rises = 0;
        const double start = nowMs();
        double last = start;
        while (nowMs() - start < atMost * 1000.0 && (rises < wanted || nowMs() - start < atLeast * 1000.0))
        {
            const float v = a();
            const double now = nowMs();
            rises += d.process (v, (float) ((now - last) / 1000.0)) ? 1 : 0;
            last = now;
            pump (0.002);
        }
        pump (0.05);      // the pluck of the last rise, counted
        return rises;
    };
    if (! h.sounding (3.0)) { ++t.inconclusive; check (false, "PT-05 (DRIFT): INCONCLUSIVE, LOCAL not heard within 3 s"); return; }
    const int h0 = hits();
    const int risesBefore = watch (2, 0.0, 8.0);
    const int plucked = hits() - h0;
    if (risesBefore == 0) { ++t.inconclusive; check (false, "PT-05 (DRIFT): INCONCLUSIVE, A did not rise through 0.35 within 8 s before PANIC"); return; }
    instrument.requestPanic();
    const int64_t origin = h.begun.load() * h.n;
    pump (0.05);
    const int heldHits = hits();
    std::vector<float> as, bs;
    int risesHeld = 0, steps = 0;
    while ((steps < 4 || risesHeld < 2) && steps < 12) { risesHeld += watch (1000, 0.65, 0.65); as.push_back (a()); bs.push_back (b()); ++steps; }
    const double heldFor = 0.05 + 0.7 * steps;
    h.until (origin + h.samples (heldFor));
    const auto s = h.span (origin, origin + h.samples (heldFor));
    t.sounded += ! s.silent();
    int movedA = 0, movedB = 0;
    for (size_t k = 1; k < as.size(); ++k) { movedA += ! juce::exactlyEqual (as[k], as[k - 1]); movedB += ! juce::exactlyEqual (bs[k], bs[k - 1]); }
    juce::String path;
    for (size_t k = 0; k < as.size(); ++k) path << " " << juce::String (as[k], 3) << "/" << juce::String (bs[k], 3);
    check (plucked >= 1 && movedA == steps - 1 && movedB == steps - 1 && s.silent(),
           "PT-05 (DRIFT) through PANIC, DRIFT keeps moving (C3.9): A/B at " + juce::String (steps) + " steps of 0.7 s" + path + "; " + juce::String (heldFor, 2) + " s from the origin, " + s.str()
               + " (before it, A rose through STRIKE's 0.35 " + juce::String (risesBefore) + " times and plucked " + juce::String (plucked) + ")");
    const int duringPanic = hits() - heldHits;
    if (risesHeld == 0) { ++t.inconclusive; check (false, "PT-06 (DRIFT): INCONCLUSIVE, A did not rise through 0.35 in " + juce::String (heldFor, 2) + " s of PANIC"); return; }
    instrument.restartLocal();      // LOCAL's gesture: a source restarted (PR-4)
    const int risesAfter = watch (2, 0.0, 8.0);
    const int rearmed = hits() - heldHits - duringPanic;
    if (risesAfter == 0) { ++t.inconclusive; check (false, "PT-06 (DRIFT): INCONCLUSIVE, A did not rise through 0.35 within 8 s after LOCAL's gesture"); return; }
    check (plucked >= 1 && duringPanic == 0 && rearmed >= 1,
           "PT-06 (DRIFT) STRIKE fed by DRIFT after PANIC: A rose through 0.35 " + juce::String (risesHeld) + " times in " + juce::String (heldFor, 2) + " s and plucked "
               + juce::String (duringPanic) + "; after LOCAL's gesture, " + juce::String (risesAfter) + " rises and " + juce::String (rearmed) + " plucks (D21)");
}

/** PT-06, RECEIVE against CC 120 (the owner, A67's review, 5): a deterministic order, at the shells. RECEIVE turned on after
    a CC 120 and before the shell's timer applies that PANIC is revoked by it, as before (PANIC-FIX). The grant releases
    STRIKE's hold in the meantime (the registered gap: a callback sees a grant it cannot tell from a later one); once the
    PANIC is applied, STRIKE must be held again, RECEIVE off. A RECEIVE after it releases the hold. The message loop does not
    run here: each timer pass is called, in this order, and the audio thread runs its blocks in between */
void receiveAgainstCc120()
{
    auto blocks = [] { std::this_thread::sleep_for (std::chrono::milliseconds (40)); };      // about 30 blocks of 64 at 48 kHz
    {   // the plug-in: CC 120 in a host block; its timer applies the PANIC (applyTo)
        Host h (48000.0, 64);
        auto& timer = static_cast<juce::Timer&> (h.p);
        h.sendCc120 = true;
        while (h.ccBlock.load() < 0) std::this_thread::sleep_for (std::chrono::milliseconds (1));
        blocks();
        const bool byCc = h.p.instrument.strikeHeld.load();
        h.p.setReceive (true);                                                  // after CC 120, before the timer has applied it
        blocks();
        const bool window = ! h.p.instrument.strikeHeld.load();
        timer.timerCallback();                                                  // CC 120's PANIC applied: RECEIVE revoked
        blocks();
        const bool off = ! h.p.receiving(), held = h.p.instrument.strikeHeld.load();
        h.p.setReceive (true);                                                  // RECEIVE after that PANIC: a source restarted
        timer.timerCallback();
        blocks();
        const bool released = ! h.p.instrument.strikeHeld.load() && h.p.receiving();
        h.p.setReceive (false);
        timer.timerCallback();
        check (byCc && off && held && released,
               "PT-06 (the plug-in) RECEIVE turned on between a CC 120 and its timer pass: held by CC 120 " + juce::String ((int) byCc) + "; released meanwhile by the grant "
                   + juce::String ((int) window) + " (the registered gap); after the pass RECEIVE " + (off ? "off" : "ON") + " and STRIKE held " + juce::String ((int) held)
                   + "; a RECEIVE after it releases " + juce::String ((int) released));
    }
    {   // the standalone: CC 120 on the MIDI thread; the window's timer turns it into its PANIC (panic()), then the receiver's step
        Instrument instrument;
        Host h (48000.0, 64, &instrument);
        StandaloneReceiver receiver { instrument };
        auto windowTimer = [&] { if (instrument.panicPending.exchange (false)) receiver.panic(); receiver.step (true); };
        receiver.handleIncomingMidiMessage (nullptr, juce::MidiMessage::allSoundOff (1));
        blocks();
        const bool byCc = instrument.strikeHeld.load();
        receiver.setReceive (true);
        blocks();
        const bool window = ! instrument.strikeHeld.load();
        windowTimer();
        blocks();
        const bool off = ! receiver.receiving(), held = instrument.strikeHeld.load();
        receiver.setReceive (true);
        windowTimer();
        blocks();
        const bool released = ! instrument.strikeHeld.load() && receiver.receiving();
        receiver.setReceive (false);
        check (byCc && off && held && released,
               "PT-06 (the standalone) RECEIVE turned on between a CC 120 and the window's timer: held by CC 120 " + juce::String ((int) byCc) + "; released meanwhile by the grant "
                   + juce::String ((int) window) + " (the registered gap); after the timer RECEIVE " + (off ? "off" : "ON") + " and STRIKE held " + juce::String ((int) held)
                   + "; a RECEIVE after it releases " + juce::String ((int) released));
    }
}
} // namespace

/** PT-10 (docs/p2/MODULATION-DESIGN-REVIEW.md, PR-2 as the owner widened it in A70): LOOP's slice trigger in the plug-in.
    DRIFT A's events (DRIFT runs through PANIC) into LOOP's PLAY, LOOP playing a 0.15 s loop of LOCAL; SPEED 0.75, about two
    events a second, so a one-shot is STOPPED before the next. The positive control: before PANIC, they retrigger it. After
    PANIC from the editor's path or CC 120: exact silence for 4 s, LOOP STOPPED throughout (the shipping engine counts no
    events: that they go on is shown by DRIFT's PT-05 and by the one-shots right after the rearming PLAY). The
    user's PLAY restarts LOOP (counted) and rearms it. PANIC again holds it; LOCAL's gesture and a capture completed by
    CAPTURE rearm it, no PLAY counted. LOOP's state is read every 20 ms. */
void slicePanic (bool midi)
{
    auto& t = tally["PT-10"];
    ++t.cases;
    const juce::String what = juce::String ("PT-10 DRIFT A's events into LOOP's PLAY, ") + how (midi);
    Host h (48000.0, 64);
    Graph g = localIntoIn (false);
    const bool patched = g.connect (kLocalAudioOut, kLoopAudioIn) == ConnectError::None && g.connect (kLoopAudioOut, kMixerIn2) == ConnectError::None
                         && g.connect (kDriftATrigOut, kLoopPlayIn) == ConnectError::None;
    h.p.setPatch (g);
    int found = 0;
    for (auto* q : h.p.getParameters()) if (q->getName (16) == "DRIFT A SPEED") { q->setValueNotifyingHost (0.75f); ++found; }
    if (! patched || found != 1 || ! h.sounding (3.0))
    {
        ++t.inconclusive;
        check (false, what + ": INCONCLUSIVE, " + (! patched ? "the patch refused" : found != 1 ? "no DRIFT A SPEED parameter" : "LOCAL not heard within 3 s"));
        return;
    }
    auto& e = h.p.instrument.engine;
    auto state = [&] { return (loop::State) e.loopState.load(); };
    auto named = [&] { static const char* names[] = { "EMPTY", "CAPTURING", "PLAYING", "STOPPED", "OVERDUBBING" }; const int k = (int) state(); return juce::String (k >= 0 && k < 5 ? names[k] : "?"); };
    auto press = [&] (int a) { h.p.instrument.loopActions[(size_t) a].fetch_add (1); pump (0.1); };
    struct Seen { bool oneShots = false, moved = false; };      // STOPPED, then PLAYING again; anything but STOPPED
    auto watch = [&] (double seconds)
    {
        Seen s;
        bool stopped = false;
        const double until = nowMs() + seconds * 1000.0;
        while (nowMs() < until)
        {
            pump (0.02);
            const auto st = state();
            s.moved = s.moved || st != loop::State::stopped;
            if (st == loop::State::stopped) stopped = true;
            else if (stopped && st == loop::State::playing) s.oneShots = true;
        }
        return s;
    };
    press (kLoopCapture);
    pump (0.05);
    press (kLoopCapture);
    const int starts = e.loopStarts.load();
    const auto control = watch (3.0);
    if (! control.oneShots || e.loopStarts.load() != starts)
    {
        ++t.inconclusive;
        check (false, what + ": INCONCLUSIVE, before PANIC DRIFT A's events did not retrigger LOOP within 3 s (LOOP " + named() + ")");
        return;
    }
    const int64_t origin = h.panic (midi);
    const auto held = watch (4.0);
    h.until (origin + h.samples (4.0));
    const auto s = h.span (origin, origin + h.samples (4.0));
    t.sounded += ! s.silent();
    check (s.silent() && ! held.moved && e.loopStarts.load() == starts,      // the events go on: the rearming PLAY below meets them at once
           what + ": before PANIC they retrigger LOOP; for 4 s from PANIC: " + s.str() + "; LOOP " + (held.moved ? juce::String ("MOVED") : "STOPPED throughout"));
    press (kLoopPlay);
    const bool counted = e.loopStarts.load() == starts + 1;
    const auto played = watch (3.0);
    check (counted && played.oneShots, what + ": the user's PLAY restarts LOOP (" + (counted ? "counted" : "NOT COUNTED") + ") and rearms it: " + (played.oneShots ? "one-shots again within 3 s" : "NO ONE-SHOT in 3 s"));
    const int64_t again = h.panic (midi);
    const auto held2 = watch (2.0);
    h.until (again + h.samples (2.0));
    const auto s2 = h.span (again, again + h.samples (2.0));
    t.sounded += ! s2.silent();
    if (! pressLocal (h.p.instrument)) { check (false, what + ": this build has no LOCAL gesture to press"); return; }
    pump (0.3);
    const int before = e.loopStarts.load();
    press (kLoopCapture);
    pump (0.05);
    press (kLoopCapture);
    const auto captured = watch (3.0);
    check (s2.silent() && ! held2.moved && captured.oneShots && e.loopStarts.load() == before,
           what + ": PANIC again, 2 s: " + s2.str() + ", LOOP " + (held2.moved ? juce::String ("MOVED") : "STOPPED") + "; then LOCAL's gesture and a capture completed by CAPTURE rearm it: "
               + (captured.oneShots ? "one-shots within 3 s" : "NO ONE-SHOT in 3 s") + ", " + juce::String (e.loopStarts.load() - before) + " PLAY counted");
}

/** TG-08, TG-10, TG-11, TG-12 and PT-07 (docs/p2/MODULATION-DESIGN-REVIEW.md, section 6; A74): RADIO's NEXT and PREV inputs
    against the local server, in the plug-in or the standalone. An event is counted here as the audio thread counts one
    (Engine::radioSteps; that a cable's events are counted so: RoutingTests.cpp, --radio-nav); in the last part a cable does it.
    The standalone's two lines are its window's (src/Main.cpp); the window's own are SettingsCheck.cpp's */
void stationTriggers (const juce::StringArray& stations, bool alone)
{
    auto& t = tally["TG"];
    ++t.cases;
    const juce::String what = alone ? "the standalone, " : "the plug-in, ";
    std::unique_ptr<Instrument> bare (alone ? new Instrument : nullptr);
    Host h (48000.0, 64, bare.get());
    Instrument& instrument = alone ? *bare : h.p.instrument;
    std::unique_ptr<StandaloneReceiver> receiver (alone ? new StandaloneReceiver (*bare) : nullptr);
    RequestBudget& budget = alone ? receiver->budget : h.p.budget;
    auto& radio = h.radio();
    int tuned = 0;
    std::vector<double> asked;      // when each station request was made, ms
    int seen = radio.request();
    float gap = 0.0f;               // the static's signal, its highest since it was last set to 0
    auto wrapped = [] (int k) { return (k % kNumStations + kNumStations) % kNumStations; };
    auto run = [&] (double seconds)
    {
        const double until = nowMs() + seconds * 1000.0;
        double step = 0.0;
        do
        {
            pumpOnce();
            if (alone && nowMs() >= step)      // the window's timer, 30 Hz
            {
                step = nowMs() + 33.0;
                if (const int n = instrument.takeRadioSteps(); n != 0) { tuned = wrapped (tuned + n); receiver->select (stations[tuned], true); }
                receiver->step (true);
            }
            if (const int r = radio.request(); r != seen) { seen = r; asked.push_back (nowMs()); }
            gap = std::max (gap, radio.tuneGap.load());
        } while (nowMs() < until);
    };
    auto event = [&] (int way) { instrument.engine.radioSteps[way].fetch_add (1); };
    auto user = [&] (int slot) { if (alone) { tuned = slot; receiver->select (stations[slot]); } else h.tune (slot); };
    auto receive = [&] (bool on) { if (alone) receiver->setReceive (on); else h.p.setReceive (on); };
    auto receiving = [&] { return alone ? receiver->receiving() : h.p.receiving(); };
    auto station = [&] { return alone ? tuned : dial (h.p.instrument.params[kTune].load(), kNumStations).station; };
    auto url = [&] { const juce::ScopedLock sl (radio.lock); return radio.url; };
    auto plays = [&] (double limit) { const double until = nowMs() + limit * 1000.0; while (radio.state() != Radio::State::Playing && nowMs() < until) run (0.02); run (0.2); return radio.state() == Radio::State::Playing; };
    auto full = [&] { const double now = nowMs() / 1000.0; for (size_t i = 0; i < RequestBudget::kMost; ++i) budget.spend (now); };      // nothing more for 60 s
    auto freed = [&] { budget = RequestBudget(); };

    user (0);
    run (0.5);
    const int none = radio.connects.load();
    for (int k = 0; k < 3; ++k) { event (1); run (0.2); }
    run (0.6);
    check (station() == 3 && asked.empty() && radio.connects.load() == none && ! receiving() && gap == 0.0f,
           "TG-10 " + what + "RECEIVE off, three NEXTs: station " + juce::String (station() + 1) + " selected (4), " + juce::String ((int) asked.size()) + " requests, "
           + juce::String (radio.connects.load() - none) + " connections, no static; RECEIVE " + (receiving() ? "ON" : "off"));
    user (0);
    run (0.5);
    receive (true);
    if (! plays (8.0)) { ++t.inconclusive; check (false, "TG-08 " + what + "INCONCLUSIVE, the station was not heard within 8 s"); return; }
    run (1.0);
    gap = 0.0f;
    const bool quiet = asked.empty();      // RECEIVE's own connection is no station request
    event (1);
    run (0.1);
    event (1);
    run (0.1);
    event (1);                             // three in 0.2 s, then one more just after the first request
    const double from = nowMs();
    while (asked.empty() && nowMs() < from + 2000.0) run (0.01);
    const size_t first = asked.size();
    event (1);
    run (0.5);
    const size_t soon = asked.size();
    run (1.0);
    const double apart = asked.size() > 1 ? asked[1] - asked[0] : -1.0;
    const bool came = plays (8.0);
    check (quiet && first == 1 && soon == 1 && asked.size() == 2 && apart >= 995.0 && station() == 4 && url() == stations[4] && came,
           "TG-08 " + what + "RECEIVE on, three NEXTs in 0.2 s and a fourth as soon as a request is made: " + juce::String ((int) asked.size()) + " requests, " + juce::String (apart / 1000.0, 2)
           + " s apart (1 s at least); the last for the station counted to, " + juce::String (station() + 1) + " (5), which plays");
    user (0);
    freed();
    plays (8.0);
    run (1.2);
    gap = 0.0f;
    asked.clear();
    event (1);
    run (0.6);
    const float byTrigger = gap;
    const bool one = asked.size() == 1 && url() == stations[1] && plays (8.0);
    run (0.5);
    gap = 0.0f;
    run (0.5);
    const float after = gap;
    user (0);
    run (0.6);
    const float byUser = gap;
    const bool heard = plays (8.0);
    run (1.0);
    check (one && heard && byTrigger > 0.9f && byUser > 0.9f && juce::exactlyEqual (after, 0.0f), "TG-11 " + what + "the static during a triggered change is the manual change's (its signal reaches " + juce::String (byTrigger, 2) + " and " + juce::String (byUser, 2)
           + "), and 0 once the station plays");
    // nothing left in the budget: the selection moves, the request waits, the station plays on, no static
    full();
    asked.clear();
    gap = 0.0f;
    event (1);
    run (2.0);
    const bool waits = asked.empty() && station() == 1 && url() == stations[0] && radio.state() == Radio::State::Playing && juce::exactlyEqual (gap, 0.0f);
    event (0); run (0.3); event (0); run (0.3);
    const int newer = station();
    check (waits && newer == 5 && asked.empty(), "TG-08 " + what + "past 20 requests in 60 s a NEXT moves the selection and its request waits: 2 s, the station playing on, no static; two PREVs after it: station "
           + juce::String (newer + 1) + " (6), still waiting");
    const double at = nowMs();
    user (3);
    run (0.6);
    const double took = asked.empty() ? -1.0 : asked[0] - at;
    check (asked.size() == 1 && took < 450.0 && url() == stations[3], "C6.5 " + what + "the user's own change meanwhile does not wait: asked after " + juce::String (took, 0) + " ms, one request, station " + juce::String (station() + 1) + " (4)");
    plays (8.0);
    for (const bool midi : { false, true })      // RECEIVE off, then PANIC, with a request waiting
    {
        full();
        event (1);
        run (0.5);
        asked.clear();
        const bool pending = url() == stations[wrapped (station() - 1)];
        if (! midi) receive (false); else if (alone) receiver->panic(); else h.p.panic();
        run (0.2);
        const int connects = radio.connects.load();
        freed();      // even with the budget free again
        gap = 0.0f;
        const int64_t origin = h.begun.load() * h.n;
        run (0.8);
        event (1);
        run (0.8);
        const auto s = h.span (origin, origin + h.samples (1.0));
        const bool struck = instrument.strikeHeld.load();      // PANIC's hold of STRIKE (PR-4), which no event releases
        t.sounded += midi && ! s.silent();
        check (pending && asked.empty() && radio.connects.load() == connects && ! receiving() && radio.state() == Radio::State::Idle && gap == 0.0f && (! midi || (s.silent() && struck)),
               juce::String (midi ? "PT-07 " : "TG-08 ") + what + (midi ? "PANIC" : "RECEIVE off") + " cancels a waiting request; a NEXT after it moves the selection (station " + juce::String (station() + 1)
               + ") and asks for nothing" + (midi ? ": " + s.str() + "; STRIKE " + (struck ? "still held" : "RELEASED") : juce::String()) + "; RECEIVE " + (receiving() ? "ON" : "off"));
        receive (true);
        const bool back = plays (8.0);
        check (back, "TG-10 " + what + "RECEIVE, pressed again, plays the station selected (" + juce::String (station() + 1) + (back ? ")" : "), NOT HEARD"));
    }
    // TG-12, by cable: RADIO's own HITS into its NEXT (a station that bursts in asks for the next one), then DRIFT A's events
    for (const int from : { (int) kRadioHitsTrigOut, (int) kDriftATrigOut })
    {
        const bool hits = from == kRadioHitsTrigOut;
        Graph none = legacyDefault(), g = none;
        const bool made = g.connect (from, kRadioNextIn) == ConnectError::None;
        auto patch = [&] (const Graph& x) { if (alone) bare->cables.publish ({ Legacy { x } }); else h.p.setPatch (x); };
        patch (none);
        user (3);
        freed();
        run (0.6);
        if (! plays (8.0)) { ++t.inconclusive; check (false, "TG-12 " + what + "INCONCLUSIVE, the station was not heard within 8 s"); return; }
        run (1.0);
        asked.clear();
        const int connects = radio.connects.load();
        if (alone) bare->driftKnobs[kDriftASpeed] = 0.75f; else h.p.driftParameter (kDriftASpeed).setValueNotifyingHost (0.75f);
        patch (g);
        if (hits) event (1);      // the first one; the rest are the radio's own
        run (15.0);
        double nearest = 1.0e9;
        for (size_t i = 1; i < asked.size(); ++i) nearest = std::min (nearest, asked[i] - asked[i - 1]);
        check (made && asked.size() >= (hits ? 2u : 5u) && asked.size() <= 15u && nearest >= 995.0, "TG-12 " + what + (hits ? "RADIO's HITS into its own NEXT" : "DRIFT A's events into NEXT, SPEED 0.75") + ", 15 s: "
               + juce::String ((int) asked.size()) + " requests, " + juce::String (nearest / 1000.0, 2) + " s apart at least; now at station " + juce::String (station() + 1) + "; "
               + juce::String (radio.connects.load() - connects) + " connections");
        patch (none);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::StringArray only;
    for (int i = 1; i < argc; ++i) only.add (argv[i]);
    auto wanted = [&] (const char* id) { return only.isEmpty() || only.contains (id); };
    const char* env = std::getenv ("WILDBAND_TEST_STATIONS");
    const auto stations = juce::StringArray::fromTokens (env != nullptr ? env : "", ",", "");
    if (stations.size() < 4) { std::printf ("WILDBAND_TEST_STATIONS is not set: run tools/run_panic_check.sh\n"); return 2; }
    std::printf ("PANIC in the plug-in (docs/p1/PANIC-FIX.md), build " WILDBAND_BUILD_COMMIT "\n");
    malloc_logger = countAllocs;

    if (wanted ("PI-07")) for (const bool midi : { false, true }) standalone (stations[0], stations[3], midi);
    if (wanted ("PT-05") || wanted ("PT-06")) { sampleAndHold(); driftThroughPanic(); }
    if (wanted ("PT-06")) receiveAgainstCc120();
    if (wanted ("PI-01")) for (const bool midi : { false, true }) localOnly (midi);
    if (wanted ("PI-02")) for (const bool midi : { false, true }) localAndRadio (midi);
    if (wanted ("PI-03")) nothingRearms();
    if (wanted ("PI-04")) receiveOnlyRadio();
    if (wanted ("PI-05")) localGesture();
    if (wanted ("KR-05")) for (const bool original : { false, true }) for (const bool midi : { false, true }) koruptPanic (original, midi);
    if (wanted ("LI-04")) for (const bool capturing : { false, true }) for (const bool midi : { false, true }) loopPanic (capturing, midi);
    if (wanted ("RT-12")) for (const int dp : { 8, 9 }) for (const bool midi : { false, true }) demoPanic (dp, midi);
    if (wanted ("TG")) for (const bool alone : { false, true }) stationTriggers (stations, alone);      // A74
    if (wanted ("PT-10")) for (const bool midi : { false, true }) slicePanic (midi);
    {
        Host h (48000.0, 64);
        h.p.setReceive (true);
        if (wanted ("PX-06")) for (const bool midi : { false, true }) alreadyOff (h, midi);
        for (const bool midi : { false, true })
        {
            const char* group = midi ? "PX-02" : "PX-01";
            if (! wanted (group)) continue;
            h.tune (0);
            h.p.setReceive (true);
            for (int m = 0; m < kNumModels; ++m)
                for (int place = 0; place < kNumDissolves; ++place)
                    for (const float feedback : { 0.55f, 1.0f })
                    {
                        h.model (m);
                        h.p.instrument.dissolve = place;
                        h.set ("FEEDBACK", feedback);
                        playing (h, group, juce::String (modelNames[m]) + ", DISSOLVE " + dissolveNames[place] + ", FEEDBACK " + juce::String (feedback, 2) + ", 48 kHz / 64", midi);
                    }
        }
        h.p.instrument.dissolve = Controls::kPlayedDissolve;
        h.set ("FEEDBACK", 1.0f);
        if (wanted ("PX-04"))
            for (const When w : { When::connecting, When::buffering, When::retune })
                for (const bool midi : { false, true }) transition (h, "PX-04", w, midi, false);
        if (wanted ("PX-05")) repeated (h);
        if (wanted ("PX-09"))
            for (const When w : { When::playing, When::buffering, When::retune }) transition (h, "PX-09", w, true, true);
    }
    if (wanted ("PX-03"))
        for (const auto& [fs, n] : { std::pair<double, int> { 44100.0, 512 }, std::pair<double, int> { 96000.0, 32 } })
        {
            Host h (fs, n);
            h.p.instrument.dissolve = Controls::kPlayedDissolve;
            h.set ("FEEDBACK", 1.0f);
            h.p.setReceive (true);
            for (const bool midi : { false, true })
                for (int m = 0; m < kNumModels; ++m)
                {
                    h.model (m);
                    playing (h, "PX-03", juce::String (modelNames[m]) + ", DISSOLVE half and half, FEEDBACK 1.00, " + juce::String (fs / 1000.0, 1) + " kHz / " + juce::String (n), midi);
                }
        }

    malloc_logger = nullptr;
    check (allocControl.load() > 0 && audioAllocs.load() == 0, "PI-08 and R6 (added after the registration) heap allocations on the plug-in hosts' audio threads inside processBlock, over the whole run: "
                                                              + juce::String (audioAllocs.load()) + " (the counter's positive control saw " + juce::String (allocControl.load()) + ")");
    for (const auto& [group, t] : tally)
        std::printf ("%s: %d cases, %d not silent with the station heard, %d inconclusive\n", group.toRawUTF8(), t.cases, t.sounded, t.inconclusive);
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

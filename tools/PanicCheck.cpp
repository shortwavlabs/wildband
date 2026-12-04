// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// PANIC in the plug-in (docs/p1/PANIC-FIX.md, PX-01..PX-06, PX-09, PX-10): the real WildbandProcessor in this process,
// prepared as a host prepares it and called back in real time on an audio thread of its own, playing the local test
// stations. Run through tools/run_panic_check.sh, which starts the server and sets WILDBAND_TEST_STATIONS.
// This thread is the message thread: the plug-in's timer runs only while it pumps, so a busy message thread can be
// imitated. Only what a host or the editor reaches is used, so the same source checks the original code.
//   wildband_panic_check [PX-NN ...]        the groups named, or all of them
#include "../src/Plugin.cpp"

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
    std::vector<float> ringL, ringR;              // the last 20 s, by sample index
    std::atomic<int64_t> begun { 0 }, done { 0 }, ccBlock { -1 };
    std::atomic<bool> sendCc120 { false }, running { true };
    std::thread audio;

    Host (double rate, int block, Instrument* instrument = nullptr) : bare (instrument), fs (rate), n (block)
    {
        ringL.assign ((size_t) (20 * fs), 0.0f);
        ringR.assign ((size_t) (20 * fs), 0.0f);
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
            midi.clear();
            if (sendCc120.exchange (false)) { midi.addEvent (juce::MidiMessage::allSoundOff (1), n - 1); ccBlock = b; }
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
    h.p.setReceive (true);
    const bool back = h.heard (6.0);
    check (off && back, what + ": RECEIVE " + (off ? "off" : "NOT off") + (midi ? " 0.2 s after the origin" : " on return")
                          + "; the station " + (back ? "heard again" : "NOT heard") + " within 6 s of RECEIVE");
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

/** PX-10: the standalone path, unchanged: its PANIC silences the resonators, and the radio, tuned directly, plays on. */
void standalone (const juce::String& url)
{
    auto& t = tally["PX-10"];
    ++t.cases;
    Instrument instrument;
    Host h (48000.0, 64, &instrument);
    instrument.params[kFeedback] = 1.0f;
    instrument.radio.tune (url);
    if (! h.heard (8.0)) { ++t.inconclusive; check (false, "PX-10: INCONCLUSIVE, the station was not heard within 8 s"); return; }
    pump (1.0);
    instrument.panic = true;
    const int64_t origin = h.begun.load() * h.n;
    h.until (origin + h.samples (1.0));
    const auto s = h.span (origin, origin + h.samples (1.0));
    const bool live = h.radio().state() == Radio::State::Playing;
    check (live && s.lastMs > 900.0, juce::String ("PX-10 standalone PANIC (unaffected path): the receiver ") + Radio::name (h.radio().state()) + "; 1 s from the origin, " + s.str());
}
} // namespace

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

    if (wanted ("PX-10")) standalone (stations[0]);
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
    check (allocControl.load() > 0 && audioAllocs.load() == 0, "R6 (added after the registration) heap allocations on the plug-in hosts' audio threads inside processBlock, over the whole run: "
                                                              + juce::String (audioAllocs.load()) + " (the counter's positive control saw " + juce::String (allocControl.load()) + ")");
    for (const auto& [group, t] : tally)
        std::printf ("%s: %d cases, %d not silent with the station heard, %d inconclusive\n", group.toRawUTF8(), t.cases, t.sounded, t.inconclusive);
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

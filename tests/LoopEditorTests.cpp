// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// LOOP's waveform and splice editor (docs/p1/LOOP-EDITOR.md), the requirements as registered before the code.
// ctest: wildband_loop_editor_tests. On the loop: LE-04 (the operations and their refusals), LE-05 (no click) and LE-09
// (PANIC). In the engine: LE-02 (the overview), LE-03 (the snapshot), LE-05, LE-06 (real-time safety), LE-09 and LE-12
// (instances). Without a window: LE-07's geometry and gestures (src/LoopEdit.h).
#include "../src/Engine.h"
#include "Legacy.h"      // DISSOLVE's place and ROOM's switch of before, by migration (A51, section 16.2)

#include <atomic>
#include <cmath>
#include <cstdio>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <pthread.h>

using namespace loop;

static int checks = 0, failures = 0;
static void check (bool ok, const std::string& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.c_str()); }

constexpr size_t kN = 48000;      // the loops below: 1 s at 48 kHz

static void feed (Loop& l, size_t n)
{
    float a, b;
    for (size_t i = 0; i < n; ++i)
    {
        const float x = 0.5f * std::sin (0.0288f * (float) i) + 0.1f;
        l.process (x, -x, a, b);
    }
}

/** A loop of kN frames, as the candidate plays it (every correction), SIZE at `size` (0: plain mode, N1), STOPPED. */
static void captured (Loop& l, float size)
{
    l.corrections = Corrections::all();
    l.prepare (48000.0);
    l.setSize (size);
    l.capture();
    feed (l, kN);
    l.capture();
    l.panic();
}

static Edit edit (Edit::Op op, const Loop& l, size_t frame, size_t to = 0) { return { op, frame, to, l.splices().revision() }; }

static std::vector<size_t> starts (const Loop& l)
{
    std::vector<size_t> v;
    for (int i = 0; i < l.splices().count(); ++i)
        v.push_back (l.splices().at (i)->start);
    return v;
}
static size_t currentStart (const Loop& l) { return l.splices().currentSplice() != nullptr ? l.splices().currentSplice()->start : (size_t) -1; }
static size_t currentEnd (const Loop& l) { return l.splices().currentSplice() != nullptr ? l.splices().currentSplice()->end : (size_t) -1; }

/** Selects the splice containing frame, then stops again (select plays from STOPPED). */
static void selectStopped (Loop& l, size_t frame)
{
    l.edit (edit (Edit::select, l, frame));
    l.panic();
}

static void le04Add()
{
    Loop l;
    captured (l, 0.0f);
    const uint32_t r0 = l.splices().revision();
    check (l.edit (edit (Edit::add, l, kN / 2)), "LE-04 add: inside the loop, accepted");
    check (starts (l) == std::vector<size_t> { 0, kN / 2 } && l.splices().current() == 0 && currentEnd (l) == kN / 2, "LE-04 add: split; its first half current");
    check (l.splices().revision() != r0, "LE-04 add: the revision advances");
    const uint32_t r1 = l.splices().revision();
    check (! l.edit (edit (Edit::add, l, kN / 2)), "LE-04 add: refused on a marker");
    check (! l.edit (edit (Edit::add, l, 0)), "LE-04 add: refused at the loop's start");
    check (! l.edit (edit (Edit::add, l, kN)), "LE-04 add: refused at the loop's end");
    check (! l.edit (edit (Edit::add, l, kN + 7)), "LE-04 add: refused outside the loop");
    check (l.splices().revision() == r1 && l.splices().count() == 2, "LE-04 add: a refusal changes nothing");

    selectStopped (l, 3 * kN / 4);
    check (l.splices().current() == 1, "LE-04 select: the second splice current");
    check (l.edit (edit (Edit::add, l, kN / 4)), "LE-04 add: before the current splice, accepted");
    check (l.splices().current() == 2 && currentStart (l) == kN / 2 && currentEnd (l) == kN, "LE-04 add: before the current splice, the same splice stays current");
    check (l.edit (edit (Edit::add, l, 7 * kN / 8)), "LE-04 add: inside the current splice, accepted");
    check (l.splices().current() == 2 && currentStart (l) == kN / 2 && currentEnd (l) == 7 * kN / 8, "LE-04 add: inside the current splice, its first half stays current");
    check (l.edit (edit (Edit::add, l, 15 * kN / 16)), "LE-04 add: after the current splice, accepted");
    check (l.splices().current() == 2 && currentStart (l) == kN / 2 && currentEnd (l) == 7 * kN / 8, "LE-04 add: after the current splice, the current unchanged");

    for (size_t f = 100; l.splices().count() < Splices::kMax; f += 100)
        l.edit (edit (Edit::add, l, f));
    check (l.splices().count() == Splices::kMax, "LE-04 add: up to 16 splices");
    check (! l.edit (edit (Edit::add, l, kN / 8)), "LE-04 add: a 17th refused");
}

static void le04Remove()
{
    Loop l;
    captured (l, 0.0f);
    l.edit (edit (Edit::add, l, kN / 4));
    l.edit (edit (Edit::add, l, kN / 2));
    selectStopped (l, 3 * kN / 4);
    check (! l.edit (edit (Edit::remove, l, 0)), "LE-04 remove: the loop's start is not a marker");
    check (! l.edit (edit (Edit::remove, l, kN / 3)), "LE-04 remove: refused where there is no marker");
    const uint32_t r0 = l.splices().revision();
    check (l.edit (edit (Edit::remove, l, kN / 4)), "LE-04 remove: a marker before the current splice, accepted");
    check (starts (l) == std::vector<size_t> { 0, kN / 2 } && l.splices().current() == 1 && currentStart (l) == kN / 2, "LE-04 remove: merged; the same splice stays current");
    check (l.splices().revision() != r0, "LE-04 remove: the revision advances");
    check (l.edit (edit (Edit::remove, l, kN / 2)), "LE-04 remove: the current splice's start, accepted");
    check (starts (l) == std::vector<size_t> { 0 } && l.splices().current() == 0 && currentEnd (l) == kN, "LE-04 remove: merged into the splice before it, which is current");

    l.edit (edit (Edit::add, l, kN / 4));
    l.edit (edit (Edit::add, l, kN / 2));
    selectStopped (l, kN / 3);
    check (l.edit (edit (Edit::remove, l, kN / 2)), "LE-04 remove: the current splice's end, accepted");
    check (starts (l) == std::vector<size_t> { 0, kN / 4 } && l.splices().current() == 1 && currentEnd (l) == kN, "LE-04 remove: the current splice takes in the next");
}

static void le04Move()
{
    Loop l;
    captured (l, 0.0f);
    l.edit (edit (Edit::add, l, kN / 4));
    l.edit (edit (Edit::add, l, kN / 2));
    selectStopped (l, 3 * kN / 4);
    const uint32_t r0 = l.splices().revision();
    check (l.edit (edit (Edit::move, l, kN / 4, kN / 8)), "LE-04 move: accepted");
    check (starts (l) == std::vector<size_t> { 0, kN / 8, kN / 2 } && l.splices().current() == 2, "LE-04 move: moved; the current unchanged");
    check (l.splices().revision() != r0, "LE-04 move: the revision advances");
    check (l.edit (edit (Edit::move, l, kN / 8, 0)), "LE-04 move: onto the loop's start, accepted");
    check (starts (l) == std::vector<size_t> { 0, 1, kN / 2 }, "LE-04 move: clamped one frame after the previous marker");
    check (l.edit (edit (Edit::move, l, 1, kN)), "LE-04 move: past the next marker, accepted");
    check (starts (l) == std::vector<size_t> { 0, kN / 2 - 1, kN / 2 }, "LE-04 move: clamped one frame before the next marker");
    check (! l.edit (edit (Edit::move, l, kN / 3, kN / 4)), "LE-04 move: refused where there is no marker");
    check (! l.edit (edit (Edit::move, l, 0, kN / 4)), "LE-04 move: the loop's start is not a marker");
}

static void le04Select()
{
    Loop l;
    captured (l, 0.5f);      // grain mode
    l.edit (edit (Edit::add, l, kN / 4));
    l.edit (edit (Edit::add, l, kN / 2));
    check (l.edit (edit (Edit::select, l, kN / 3)), "LE-04 select: from STOPPED, accepted");
    check (l.splices().current() == 1 && l.state() == State::playing, "LE-04 select: from STOPPED, that splice plays");
    const uint32_t r0 = l.splices().revision();
    feed (l, 1000);
    check (l.edit (edit (Edit::select, l, 3 * kN / 4)), "LE-04 select: while playing, accepted");
    check (l.splices().current() == 2 && l.state() == State::playing, "LE-04 select: in grain mode, at once");
    check (l.splices().revision() == r0, "LE-04 select: the splice list unchanged");
    check (! l.edit (edit (Edit::select, l, kN + 1)), "LE-04 select: refused outside the loop");

    Loop p;
    captured (p, 0.0f);      // plain mode
    p.edit (edit (Edit::add, p, kN / 2));
    p.play();
    feed (p, 1000);
    check (p.edit (edit (Edit::select, p, 3 * kN / 4)) && p.busy() && p.splices().current() == 0, "LE-04 select: in plain mode, after the fade");
    feed (p, 300);
    check (! p.busy() && p.splices().current() == 1, "LE-04 select: in plain mode, the splice current after the fade");
}

static void le04States()
{
    Loop l;
    l.corrections = Corrections::all();
    l.prepare (48000.0);
    for (int op = 0; op < 4; ++op)
        check (! l.edit (edit ((Edit::Op) op, l, 10, 20)), "LE-04 EMPTY: operation " + std::to_string (op) + " refused");
    l.capture();
    feed (l, 1000);
    for (int op = 0; op < 4; ++op)
        check (! l.edit (edit ((Edit::Op) op, l, 10, 20)), "LE-04 CAPTURING: operation " + std::to_string (op) + " refused");
    l.capture();
    l.panic();
    const Edit stale = edit (Edit::add, l, 300);
    l.markAt (500);
    check (! l.edit (stale), "LE-04 a stale revision (a MARK came between): refused");
    check (starts (l) == std::vector<size_t> { 0, 500 }, "LE-04 a stale edit changes nothing");
}

/** Two identical loops with markers at kN/2 and 3kN/4, playing the first splice; one is edited away from the current splice. */
static void le05Untouched (float size, const char* mode)
{
    Loop a, b;
    for (Loop* l : { &a, &b })
    {
        captured (*l, size);
        l->edit (edit (Edit::add, *l, kN / 2));
        l->edit (edit (Edit::add, *l, 3 * kN / 4));
        l->play();
    }
    const auto same = [&a, &b] (size_t n)
    {
        bool equal = true;
        for (size_t i = 0; i < n; ++i)
        {
            float al, ar, bl, br;
            const float x = 0.3f * std::sin (0.01f * (float) i);
            a.process (x, x, al, ar);
            b.process (x, x, bl, br);
            equal = equal && al == bl && ar == br;
        }
        return equal;
    };
    same (1000);
    const std::string m = std::string ("LE-05 ") + mode + ": ";
    check (b.edit (edit (Edit::add, b, 7 * kN / 8)) && ! b.busy(), m + "an add in another splice acts at once");
    check (same (3000), m + "an add in another splice changes no sample");
    check (b.edit (edit (Edit::move, b, 3 * kN / 4, 5 * kN / 8)) && ! b.busy(), m + "a move of another splice's marker acts at once");
    check (same (3000), m + "a move of another splice's marker changes no sample");
    check (b.edit (edit (Edit::remove, b, 5 * kN / 8)) && ! b.busy(), m + "a remove of another splice's marker acts at once");
    check (same (3000), m + "a remove of another splice's marker changes no sample");
}

static void le05Touching()
{
    Loop l;
    captured (l, 0.0f);      // plain mode
    l.edit (edit (Edit::add, l, kN / 2));
    l.play();
    feed (l, 2000);
    check (l.edit (edit (Edit::add, l, kN / 4)) && l.busy() && l.splices().count() == 2, "LE-05 plain: an add in the current splice waits for the fade");
    size_t n = 0;
    float al = 1.0f, ar = 1.0f;
    while (l.busy() && n < 1000)
    {
        l.process (0.0f, 0.0f, al, ar);
        ++n;
    }
    check (n == 240, "LE-05 plain: it acts after N3's 5 ms (" + std::to_string (n) + " samples)");
    check (al == 0.0f && ar == 0.0f, "LE-05 plain: the sample where it acts is exact silence");
    check (starts (l) == std::vector<size_t> { 0, kN / 4, kN / 2 } && l.splices().current() == 0, "LE-05 plain: then the split is made");

    Loop g;
    captured (g, 0.5f);      // grain mode
    g.edit (edit (Edit::add, g, kN / 2));
    g.play();
    feed (g, 2000);
    check (g.edit (edit (Edit::add, g, kN / 4)) && ! g.busy() && g.splices().count() == 3, "LE-05 grain: an add in the current splice acts at once, as MARK does (LE-D2)");
}

static void le09Panic()
{
    Loop l;
    captured (l, 0.0f);
    l.edit (edit (Edit::add, l, kN / 2));
    l.play();
    feed (l, 2000);
    l.edit (edit (Edit::add, l, kN / 4));
    check (l.busy(), "LE-09 an edit waits for its fade");
    l.panic();
    check (! l.busy() && starts (l) == std::vector<size_t> { 0, kN / 4, kN / 2 }, "LE-09 PANIC applies it, as a pending MARK");
    check (l.state() == State::stopped && l.capturedFrames() == kN, "LE-09 PANIC keeps the loop, STOPPED");
}

// ---- In the engine
using wildband::Engine;
using wildband::Controls;
using Buf = std::vector<float>;
constexpr int kBlock = 256;

// allocation on the processing thread (malloc_logger, as in LoopIntegrationTests.cpp)
using MallocLogger = void (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
extern "C" MallocLogger* malloc_logger;
static std::atomic<int> allocs { 0 };
static pthread_t watched;
static void countAllocs (uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) { if ((type & 2) != 0 && pthread_equal (pthread_self(), watched)) ++allocs; }

static Controls played()
{
    Controls c;
    for (int i = 0; i < wildband::kNumParams; ++i) c.p[i] = wildband::paramDefaults[i];
    c.strum = Controls::kPlayedStrum; c.stereo = Controls::kPlayedStereo; c.strikeResponse = Controls::kPlayedStrikeResponse; wildband::legacy (c, Controls::kPlayedDissolve);
    return c;
}
static void press (Controls& c, wildband::LoopAction a) { ++c.la[(size_t) a]; }

/** The engine with the radio as input: a sine whose amplitude is `amp`, rising over the run so the bins differ. One
    callback first: a press counted before the first is not a press (LP-04). */
struct Rig
{
    Engine e;
    Controls c = played();
    double fs;
    size_t at = 0;
    float amp = 0.3f;
    Buf in, local, l, r;
    explicit Rig (double rate) : fs (rate), in (kBlock), local (kBlock, 0.0f), l (kBlock), r (kBlock) { e.prepare (fs); run (1.0 / fs, 1); }
    void run (double seconds, int block = kBlock)
    {
        for (size_t n = (size_t) (seconds * fs); n > 0;)
        {
            const int m = (int) std::min<size_t> ((size_t) block, n);
            for (int i = 0; i < m; ++i, ++at)
                in[(size_t) i] = amp * (0.2f + 0.8f * (float) ((at / 997) % 13) / 12.0f) * (float) std::sin (2.0 * M_PI * 300.0 * (double) at / fs);
            e.process (in.data(), in.data(), local.data(), l.data(), r.data(), m, c);
            n -= (size_t) m;
        }
    }
    const loop::Loop& looper() const { return e.looper(); }
    Edit edit (Edit::Op op, size_t frame, size_t to = 0) { return { op, frame, to, e.loopView.read().revision }; }
};

/** The peaks the overview should hold: each bin's largest |L| or |R| of the frames the reel holds. */
static bool overviewIsTheCapture (const Rig& g)
{
    const size_t used = g.looper().capturedFrames(), cap = g.looper().capacityFrames();
    std::vector<float> expect ((size_t) Engine::kLoopBins, -1.0f);
    for (size_t f = 0; f < used; ++f)
    {
        float l, r;
        g.looper().reel().read (f, l, r);
        float& b = expect[f * (size_t) Engine::kLoopBins / cap];
        b = std::max (b, std::max (std::fabs (l), std::fabs (r)));
    }
    bool equal = used > 0;
    for (size_t b = 0; b < (size_t) Engine::kLoopBins; ++b)
        if (expect[b] >= 0.0f)
            equal = equal && g.e.loopOverview[b].load() == expect[b];
    return equal;
}

static void le02Overview()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        const std::string at = " at " + std::to_string ((int) fs) + " Hz";
        Rig g (fs);
        press (g.c, wildband::kLoopCapture);
        g.run (0.6);
        press (g.c, wildband::kLoopCapture);
        g.run (0.05);
        check (overviewIsTheCapture (g), "LE-02 the overview is the capture's peaks, bin for bin" + at);
        g.amp = 0.02f;      // a quieter, shorter capture: none of the first may show
        press (g.c, wildband::kLoopCapture);
        g.run (0.2);
        press (g.c, wildband::kLoopCapture);
        g.run (0.05);
        check (overviewIsTheCapture (g), "LE-02 a new capture starts the overview again" + at);
    }
}

static bool viewIsTheLoop (Rig& g)
{
    const auto& v = g.e.loopView.read();
    const auto& s = g.looper().splices();
    bool ok = v.count == s.count() && v.current == s.current() && v.revision == s.revision() && v.state == (int) g.looper().state()
              && v.used == g.looper().capturedFrames() && v.capacity == g.looper().capacityFrames() && v.playhead == g.looper().playhead();
    for (int i = 0; ok && i < s.count(); ++i)
        ok = v.starts[i] == s.at (i)->start && v.starts[i + 1] == s.at (i)->end;
    return ok;
}

/** The engine's edits: through the queue, taken at a control tick; the snapshot agrees with the loop after each. */
static void le03le05Engine()
{
    Rig g (48000.0);
    g.run (0.01);
    check (viewIsTheLoop (g) && g.e.loopView.read().state == (int) loop::State::empty, "LE-03 EMPTY");
    press (g.c, wildband::kLoopCapture);
    g.run (0.5);
    check (viewIsTheLoop (g) && g.e.loopView.read().state == (int) loop::State::capturing, "LE-03 CAPTURING");
    press (g.c, wildband::kLoopCapture);
    g.run (0.1);
    check (viewIsTheLoop (g) && g.e.loopView.read().state == (int) loop::State::playing, "LE-03 PLAYING");
    const size_t n = g.looper().capturedFrames();
    check (g.e.editLoop (g.edit (Edit::add, 3 * n / 4)), "LE-05 an edit queued");
    g.run (0.01);
    check (g.looper().splices().count() == 2 && viewIsTheLoop (g), "LE-05 taken at a control tick; LE-03 the snapshot follows");
    g.e.editLoop (g.edit (Edit::move, 3 * n / 4, n / 2));
    g.run (0.02);
    check (g.looper().splices().at (1) != nullptr && g.looper().splices().at (1)->start == n / 2 && viewIsTheLoop (g), "LE-03 after a move");
    g.e.editLoop (g.edit (Edit::select, 3 * n / 4));
    g.run (0.02);
    check (g.looper().splices().current() == 1 && viewIsTheLoop (g), "LE-03 after a select");
    g.e.panic();
    g.run (0.01);
    check (g.looper().state() == loop::State::stopped && viewIsTheLoop (g), "LE-03 STOPPED");
    g.e.editLoop (g.edit (Edit::select, n / 4));
    g.run (0.02);
    check (g.looper().state() == loop::State::playing && g.looper().splices().current() == 0 && g.e.loopRunning(), "LE-05 a select from STOPPED is heard (the loop runs)");
    g.e.editLoop (g.edit (Edit::remove, n / 2));
    g.run (0.02);
    check (g.looper().splices().count() == 1 && viewIsTheLoop (g), "LE-03 after a remove");
    g.e.editLoop (g.edit (Edit::add, n / 3));
    g.run (0.05);
    const bool two = g.looper().splices().count() == 2;
    press (g.c, wildband::kLoopClearMarkers);
    g.run (0.05);
    check (two && g.looper().splices().count() == 1 && viewIsTheLoop (g), "LE-03 after CLEAR MARKERS (A74): the waveform shows one splice");
    press (g.c, wildband::kLoopClear);
    g.run (0.05);
    check (viewIsTheLoop (g) && g.e.loopView.read().state == (int) loop::State::empty, "LE-03 after CLEAR");
}

/** The snapshot's exchange, alone: a writer publishing consistent snapshots, a reader checking each one. */
static void le03Torn()
{
    wildband::Mailbox<wildband::LoopView> box;
    std::atomic<bool> done { false };
    std::thread writer ([&]
    {
        wildband::LoopView v;
        for (uint32_t k = 1; ! done.load(); ++k)
        {
            v.revision = k;
            v.count = 1 + (int) (k % (uint32_t) loop::Splices::kMax);
            v.current = (int) (k % (uint32_t) v.count);
            for (int i = 0; i <= v.count; ++i) v.starts[i] = (size_t) k * 100 + (size_t) i;
            v.used = v.starts[v.count];
            box.publish (v);
        }
    });
    int torn = 0, fresh = 0;
    uint32_t last = 0;
    for (int i = 0; i < 1000000; ++i)
    {
        const auto& v = box.read();
        bool ok = v.revision == 0 || (v.count >= 1 && v.count <= loop::Splices::kMax && v.current >= 0 && v.current < v.count && v.used == v.starts[v.count]);
        for (int b = 0; ok && v.revision != 0 && b <= v.count; ++b) ok = v.starts[b] == (size_t) v.revision * 100 + (size_t) b;
        torn += ! ok;
        fresh += v.revision != last;
        last = v.revision;
    }
    done = true;
    writer.join();
    check (torn == 0 && fresh > 1, "LE-03 10^6 reads while a thread publishes: none torn (" + std::to_string (fresh) + " fresh)");
}

static void le06RealTime()
{
    Rig g (48000.0);
    press (g.c, wildband::kLoopCapture);
    g.run (0.5);
    press (g.c, wildband::kLoopCapture);
    g.run (0.05);
    g.e.panic();
    g.run (0.01);
    int queued = 0;
    for (int i = 0; i < 32; ++i) queued += g.e.editLoop (g.edit (Edit::add, 1000 + 10 * (size_t) i));
    check (queued == 32 && ! g.e.editLoop (g.edit (Edit::add, 5000)) && g.e.loopEditsDropped.load() == 1, "LE-06 32 queued; a 33rd dropped and counted");
    g.run (0.1);
    check (g.looper().splices().count() == 2 && g.e.loopEditsRefused.load() == 31, "LE-06 32 edits from one snapshot: the first applies, 31 are stale, refused and counted");
    Edit stale = g.edit (Edit::add, 7000);
    stale.revision += 1000;
    g.e.editLoop (stale);
    g.run (0.01);
    g.e.editLoop (g.edit (Edit::remove, 12345));
    g.run (0.01);
    check (g.looper().splices().count() == 2 && g.e.loopEditsRefused.load() == 33, "LE-06 a stale and an invalid edit refused and counted");

    // no allocation on the processing thread while another thread edits (every operation, in turn)
    Rig h (48000.0);
    press (h.c, wildband::kLoopCapture);
    h.run (0.5);
    press (h.c, wildband::kLoopCapture);
    h.run (0.05);
    std::atomic<bool> done { false };
    std::atomic<int> pushed { 0 };
    std::thread ui ([&]
    {
        for (size_t k = 0; ! done.load(); ++k)
        {
            const auto& v = h.e.loopView.read();
            const size_t f = v.used == 0 ? 0 : (k * 7919) % v.used;
            const Edit::Op op = (Edit::Op) (k % 4);
            const size_t marker = v.count > 1 ? v.starts[1 + k % (size_t) (v.count - 1)] : f;
            pushed += h.e.editLoop ({ op, op == Edit::add || op == Edit::select ? f : marker, f, v.revision });
            std::this_thread::sleep_for (std::chrono::microseconds (20));
        }
    });
    watched = pthread_self();
    allocs = 0;
    malloc_logger = countAllocs;
    for (int i = 0; i < 4000 && pushed.load() < 2000; ++i) { h.c.lp[wildband::kLoopSize] = i % 10 < 5 ? 0.0f : 0.5f; h.run (0.01); }
    malloc_logger = nullptr;
    done = true;
    ui.join();
    const int counted = allocs.load();
    allocs = 0;
    malloc_logger = countAllocs;
    { std::vector<float> probe (4096, 1.0f); allocs += probe[3] == 2.0f; }
    malloc_logger = nullptr;
    check (allocs.load() > 0, "LE-06 control: the hook counts an allocation on this thread");
    check (counted == 0 && pushed.load() >= 2000, "LE-06 no allocation on the processing thread while " + std::to_string (pushed.load()) + " edits flow (" + std::to_string (counted) + ")");
}

static void le09Engine()
{
    Rig g (48000.0);      // SIZE 0 by default: plain mode
    press (g.c, wildband::kLoopCapture);
    g.run (0.5);
    press (g.c, wildband::kLoopCapture);
    g.run (0.1);
    const size_t n = g.looper().capturedFrames();
    g.e.editLoop (g.edit (Edit::add, n / 4));
    g.run (32.0 / 48000.0, 32);
    check (g.looper().busy() && g.looper().splices().count() == 1, "LE-09 the engine's edit waits for its fade");
    g.e.panic();
    check (g.looper().splices().count() == 2 && g.looper().state() == loop::State::stopped && g.looper().capturedFrames() == n, "LE-09 PANIC applies it; the loop kept, STOPPED");
}

static void le12Instances()
{
    Rig a (48000.0), b (48000.0), c (48000.0);
    bool same = true;
    for (Rig* g : { &a, &b, &c }) { press (g->c, wildband::kLoopCapture); g->run (0.4); press (g->c, wildband::kLoopCapture); g->run (0.05); }
    const size_t n = a.looper().capturedFrames();
    a.e.editLoop (a.edit (Edit::add, n / 2));
    a.run (0.01); b.run (0.01); c.run (0.01);
    a.e.editLoop (a.edit (Edit::add, 3 * n / 4));
    for (int i = 0; i < 50; ++i)
    {
        a.run (0.01); b.run (0.01); c.run (0.01);
        same = same && b.l == c.l && b.r == c.r;
    }
    check (a.looper().splices().count() == 3 && b.looper().splices().count() == 1 && b.e.loopView.read().count == 1, "LE-12 an edit to one instance: the other's splices and snapshot unchanged");
    check (same, "LE-12 the other's output unchanged");
}

// ---- Without a window: the frames-to-pixels map, the markers' reach and the gestures (LE-07)
static wildband::LoopView view (int state, std::vector<size_t> markers, size_t used)
{
    wildband::LoopView v;
    v.state = state;
    v.used = used;
    v.capacity = 384000;
    v.revision = 77;
    v.count = (int) markers.size() + 1;
    v.starts[0] = 0;
    for (size_t i = 0; i < markers.size(); ++i) v.starts[i + 1] = markers[i];
    v.starts[v.count] = used;
    return v;
}

static void le07Geometry()
{
    const wildband::LoopMap m { 20.0f, 800.0f, kN };
    check (m.x (0) == 20.0f && m.x ((double) kN) == 820.0f && m.x ((double) kN / 2) == 420.0f, "LE-07 map: frames to pixels across the captured length");
    check (m.frame (20.0f) == 0 && m.frame (420.0f) == kN / 2 && m.frame (820.0f) == kN - 1, "LE-07 map: pixels to frames, the last pixel the last frame");
    check (m.frame (-50.0f) == 0 && m.frame (5000.0f) == kN - 1, "LE-07 map: clamped to the loop");
    check (wildband::LoopMap { 0.0f, 100.0f, 0 }.frame (50.0f) == 0, "LE-07 map: an empty loop maps to frame 0");
    const auto v = view ((int) State::playing, { kN / 4, kN / 2 }, kN);
    check (wildband::markerNear (v, m, 223.0f, 5.0f) == 1 && wildband::markerNear (v, m, 417.0f, 5.0f) == 2, "LE-07 reach: the marker within 5 px");
    check (wildband::markerNear (v, m, 230.0f, 5.0f) == -1, "LE-07 reach: none beyond 5 px");
    check (wildband::markerNear (v, m, 21.0f, 5.0f) == -1, "LE-07 reach: the loop's start is no marker");
}

static void le07Gestures()
{
    const wildband::LoopMap m { 0.0f, 1000.0f, kN };
    const auto playing = view ((int) State::playing, { kN / 4, kN / 2 }, kN);
    const auto same = [] (const std::optional<Edit>& e, Edit::Op op, size_t frame, size_t to = 0)
    { return e.has_value() && e->op == op && e->frame == frame && (op != Edit::move || e->to == to) && e->revision == 77; };
    wildband::LoopGestures g;
    check (! g.down (playing, m, 700.0f, false) && same (g.up (playing, m, 700.0f, 1), Edit::select, m.frame (700.0f)), "LE-07 a click selects the splice there");
    check (same (g.doubleClick (playing, m, 600.0f), Edit::add, m.frame (600.0f)), "LE-07 a double-click adds a marker there");
    check (! g.up (playing, m, 600.0f, 2), "LE-07 the double-click's release does nothing more");
    g.down (playing, m, 251.0f, false);
    g.drag (300.0f);
    check (g.dragX() == 300.0f, "LE-07 a dragged marker is shown where it is going");
    check (same (g.up (playing, m, 330.0f, 1), Edit::move, kN / 4, m.frame (330.0f)) && g.dragX() < 0.0f, "LE-07 a drag moves the marker, on release");
    g.down (playing, m, 500.0f, false);
    g.drag (501.5f);
    check (same (g.up (playing, m, 501.5f, 1), Edit::select, m.frame (501.5f)), "LE-07 under 3 px it is a click");
    check (same (g.down (playing, m, 499.0f, true), Edit::remove, kN / 2) && ! g.up (playing, m, 499.0f, 1), "LE-07 alt-click or right-click on a marker removes it; its release does nothing more");
    check (! g.down (playing, m, 600.0f, true) && ! g.up (playing, m, 600.0f, 1), "LE-07 alt-click away from a marker does nothing");
    const auto stopped = view ((int) State::stopped, { kN / 4 }, kN);
    check (! g.down (stopped, m, 700.0f, false) && same (g.up (stopped, m, 700.0f, 1), Edit::select, m.frame (700.0f)), "LE-07 STOPPED: a click selects (and plays)");
    for (int s : { (int) State::empty, (int) State::capturing })
    {
        const auto v = view (s, {}, s == (int) State::empty ? 0 : kN / 2);
        const bool none = ! g.down (v, m, 100.0f, false) && ! g.up (v, m, 100.0f, 1) && ! g.doubleClick (v, m, 100.0f) && ! g.down (v, m, 100.0f, true);
        check (none, std::string ("LE-07 ") + (s == (int) State::empty ? "EMPTY" : "CAPTURING") + ": no gesture edits");
    }
}

int main()
{
    std::printf ("LOOP's editor (docs/p1/LOOP-EDITOR.md)\n");
    le04Add();
    le04Remove();
    le04Move();
    le04Select();
    le04States();
    le05Untouched (0.0f, "plain");
    le05Untouched (0.5f, "grain");
    le05Touching();
    le09Panic();
    le02Overview();
    le03le05Engine();
    le03Torn();
    le06RealTime();
    le09Engine();
    le12Instances();
    le07Geometry();
    le07Gestures();
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

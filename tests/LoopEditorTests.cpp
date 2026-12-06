// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// LOOP's waveform and splice editor (docs/p1/LOOP-EDITOR.md), the requirements as registered before the code.
// ctest: wildband_loop_editor_tests. On the loop: LE-04 (the operations and their refusals), LE-05 (no click) and LE-09
// (PANIC).
#include "../src/Loop.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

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
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

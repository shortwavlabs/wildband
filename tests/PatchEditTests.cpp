// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// The patch field's gestures (docs/p2/ROUTING.md, section 16.12, A59), registered before the code: PG-01 to PG-10 (PG-11 is the window checks').
// ctest: wildband_patch_edit_tests. No window: src/PatchEdit.h is the gestures, the patch field (src/InstrumentUI.h)
// only says what is under the pointer and draws.
#include "../src/PatchEdit.h"

#include <cstdio>
#include <string>

using namespace wildband;

static int checks = 0, failures = 0;
static void check (bool ok, const std::string& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.c_str()); }

using What = PatchOutcome::What;
static bool rebuilt = true;      // every graph a gesture leaves is a patch any order of its cables builds (A1)

static bool builds (const Graph& g)
{
    Graph again;
    for (int i = g.size(); --i >= 0;) if (again.connect (g[i].from, g[i].to, g[i].depth) != ConnectError::None) return false;
    return again.size() == g.size();
}
static bool has (const Graph& g, int from, int to) { return g.contains (from, to); }
static float depthOf (const Graph& g, int from, int to) { for (int i = 0; i < g.size(); ++i) if (g[i].from == from && g[i].to == to) return g[i].depth; return 99.0f; }

/** RADIO -> RESONATOR -> MIXER 1, MIX -> MASTER, and a control cable at -40 % */
static Graph bay()
{
    Graph g;
    bool ok = g.connect (kRadioAudioOut, kRingsAudioIn) == ConnectError::None;
    ok = ok && g.connect (kRingsAudioOut, kMixerIn1) == ConnectError::None;
    ok = ok && g.connect (kMixerMixOut, kMasterAudioIn) == ConnectError::None;
    ok = ok && g.connect (kRadioLevelOut, kResPitchIn, -0.4f) == ConnectError::None;
    if (! ok) { std::printf ("the fixture does not build\n"); std::exit (2); }
    return g;
}

struct Sel { int from = -1, to = -1; };

/** A press on `a`, a drag, a release on `b` (-1: empty space). The graph must not change before the release. */
static PatchOutcome gesture (Graph& g, PatchGestures& p, int a, int b, bool shiftStart = false, bool shiftDrop = false, Sel sel = {})
{
    const Graph before = g;
    p.down (g, { a, -1 }, 100.0f, 100.0f);
    p.drag (g, 103.0f, 100.0f, shiftStart, sel.from, sel.to);       // within the slop: still a click
    p.drag (g, 140.0f, 130.0f, shiftStart, sel.from, sel.to);
    rebuilt = rebuilt && g == before;
    const auto o = p.up (g, { b, -1 }, shiftDrop, sel.from, sel.to);
    rebuilt = rebuilt && builds (g) && ! p.carrying() && (o.changed() || g == before);
    return o;
}
static PatchOutcome gesture (Graph& g, int a, int b, bool shiftStart = false, bool shiftDrop = false, Sel sel = {}) { PatchGestures p; return gesture (g, p, a, b, shiftStart, shiftDrop, sel); }
static PatchOutcome click (Graph& g, PatchGestures& p, PatchHit hit, Sel sel = {})
{
    const Graph before = g;
    auto o = p.down (g, hit, 50.0f, 50.0f);
    const auto u = p.up (g, hit, false, sel.from, sel.to);
    rebuilt = rebuilt && g == before;
    return u.what != What::nothing ? u : o;
}

static void pg01()      // a new cable, from either end
{
    Graph a = bay(), b = bay();
    const auto out = gesture (a, kLocalAudioOut, kMixerIn2);
    check (out.what == What::connected && out.from == kLocalAudioOut && out.to == kMixerIn2 && has (a, kLocalAudioOut, kMixerIn2) && a.size() == 5,
           "PG-01 a drag from a free output to an input makes the cable");
    const auto in = gesture (b, kMixerIn2, kLocalAudioOut);
    check (in.what == What::connected && in.from == kLocalAudioOut && in.to == kMixerIn2 && a == b,
           "PG-01 a drag from a free input to an output makes the same cable: the same graph, cable for cable");
    Graph c = bay();
    const auto cv = gesture (c, kResDriftIn, kRadioActivityOut);
    check (cv.what == What::connected && has (c, kRadioActivityOut, kResDriftIn) && depthOf (c, kRadioActivityOut, kResDriftIn) == 1.0f, "PG-01 a control cable from its input: made at +100 %");
    Graph d = bay();
    const Graph before = d;
    check (gesture (d, kLocalAudioOut, -1).what == What::nothing && gesture (d, kMixerIn2, -1).what == What::nothing && gesture (d, kLocalAudioOut, kLocalAudioOut).what == What::nothing && d == before,
           "PG-01 a new cable dropped in space, or on the socket it left, is nothing");
}

static void pg02()      // an existing cable, moved from either end
{
    Graph g = bay();
    auto o = gesture (g, kMixerIn1, kMixerIn3);
    check (o.what == What::moved && o.from == kRingsAudioOut && o.to == kMixerIn3 && has (g, kRingsAudioOut, kMixerIn3) && ! has (g, kRingsAudioOut, kMixerIn1) && g.size() == 4,
           "PG-02 a drag from an occupied input picks its cable up by that end: dropped on another input, it is moved");
    o = gesture (g, kRadioAudioOut, kLocalAudioOut);
    check (o.what == What::moved && o.from == kLocalAudioOut && o.to == kRingsAudioIn && has (g, kLocalAudioOut, kRingsAudioIn) && ! has (g, kRadioAudioOut, kRingsAudioIn) && g.size() == 4,
           "PG-02 a drag from an occupied output picks its cable up by that end: dropped on another output, it is moved");
    o = gesture (g, kResPitchIn, kResDriftIn);
    const bool inEnd = o.what == What::moved && depthOf (g, kRadioLevelOut, kResDriftIn) == -0.4f && ! has (g, kRadioLevelOut, kResPitchIn);
    o = gesture (g, kRadioLevelOut, kRadioActivityOut);
    check (inEnd && o.what == What::moved && depthOf (g, kRadioActivityOut, kResDriftIn) == -0.4f && ! has (g, kRadioLevelOut, kResDriftIn) && g.size() == 4,
           "PG-02 a control cable moved by its input, then by its output, keeps its depth (-40 %)");
    const Graph before = g;
    check (gesture (g, kResDriftIn, kResDriftIn).what == What::nothing && gesture (g, kRadioActivityOut, kRadioActivityOut).what == What::nothing && g == before,
           "PG-02 a cable picked up and put back on its own socket: nothing, not an edit");
}

static void pg03()      // pulled out from either end
{
    Graph g = bay();
    auto o = gesture (g, kMixerIn1, -1);
    check (o.what == What::removed && o.from == kRingsAudioOut && o.to == kMixerIn1 && ! has (g, kRingsAudioOut, kMixerIn1) && g.size() == 3, "PG-03 a cable dragged off its input into space is removed, and only it");
    o = gesture (g, kRadioAudioOut, -1);
    check (o.what == What::removed && o.from == kRadioAudioOut && o.to == kRingsAudioIn && g.size() == 2 && has (g, kMixerMixOut, kMasterAudioIn) && has (g, kRadioLevelOut, kResPitchIn),
           "PG-03 a cable dragged off its output into space is removed, and only it");
}

static void pg04()      // Shift: additional cables
{
    Graph g = bay();
    auto o = gesture (g, kRadioAudioOut, kMixerIn2, true);
    check (o.what == What::connected && has (g, kRadioAudioOut, kMixerIn2) && has (g, kRadioAudioOut, kRingsAudioIn) && g.size() == 5, "PG-04 Shift-drag from an occupied output: a second cable from it, the first left alone");
    o = gesture (g, kMixerIn1, kLocalAudioOut, true);
    check (o.what == What::connected && has (g, kLocalAudioOut, kMixerIn1) && has (g, kRingsAudioOut, kMixerIn1) && g.cablesInto (kMixerIn1) == 2, "PG-04 Shift-drag from an occupied audio input: a second cable into it (summed)");
    Graph r = bay();
    o = gesture (r, kLocalAudioOut, kMixerIn1);
    const bool replaced = o.what == What::connected && r.cablesInto (kMixerIn1) == 1 && has (r, kLocalAudioOut, kMixerIn1) && r.size() == 4;
    Graph s = bay();
    o = gesture (s, kLocalAudioOut, kMixerIn1, false, true);
    check (replaced && o.what == What::connected && s.cablesInto (kMixerIn1) == 2 && s.size() == 5, "PG-04 a new cable dropped on a taken input replaces what is in it; with Shift at the drop it is summed");
    Graph m = bay();
    m.connect (kLocalAudioOut, kMixerIn2);
    o = gesture (m, kMixerIn2, kMixerIn1, false, true);
    const bool movedSum = o.what == What::moved && m.cablesInto (kMixerIn1) == 2 && m.cablesInto (kMixerIn2) == 0;
    Graph n = bay();
    n.connect (kLocalAudioOut, kMixerIn2);
    o = gesture (n, kMixerIn2, kMixerIn1);
    check (movedSum && o.what == What::moved && n.cablesInto (kMixerIn1) == 1 && has (n, kLocalAudioOut, kMixerIn1) && n.size() == 4, "PG-04 the same for a cable moved onto a taken input: replaced, or summed with Shift");
    Graph f = bay();
    for (const int from : { kLocalAudioOut, kRadioAudioOut, kLoopAudioOut }) f.connect (from, kMixerIn1);
    const Graph full = f;
    o = gesture (f, kFilterAudioOut, kMixerIn1, false, true);
    const bool fifth = o.what == What::refused && o.error == ConnectError::FanIn && f == full && f.cablesInto (kMixerIn1) == kMaxFanIn;
    o = gesture (f, kResDriftIn, kRadioActivityOut);
    o = gesture (f, kResDriftIn, kRadioLevelOut, true);
    check (fifth && o.what == What::refused && o.error == ConnectError::FanIn && f.cablesInto (kResDriftIn) == 1, "PG-04 a fifth cable into an audio input, or a second into a control input, is refused (that input is full)");
}

static void pg05()      // Escape
{
    bool ok = true;
    for (const int from : { kLocalAudioOut, kMixerIn2, kMixerIn1, kRadioAudioOut })      // a new cable from each end, a move by each end
    {
        Graph g = bay();
        const Graph before = g;
        PatchGestures p;
        p.down (g, { from, -1 }, 10.0f, 10.0f);
        const bool pending = p.cancel().what == What::cancelled && ! p.carrying();
        const bool nothingAfter = p.up (g, { kMixerIn3, -1 }, false, -1, -1).what == What::nothing && g == before;
        p.down (g, { from, -1 }, 10.0f, 10.0f);
        const bool carried = p.drag (g, 60.0f, 60.0f, false, -1, -1) && p.carrying();
        const auto c = p.cancel();
        ok = ok && pending && nothingAfter && carried && c.what == What::cancelled && ! p.carrying() && g == before
                && p.up (g, { kMixerIn3, -1 }, false, -1, -1).what == What::nothing && p.up (g, { -1, -1 }, false, -1, -1).what == What::nothing && g == before;
    }
    PatchGestures idle;
    check (ok && idle.cancel().what == What::nothing, "PG-05 Escape during a press or a drag cancels it: the patch is as it was, the release that follows does nothing; with no gesture it is nothing");
}

static void pg06()      // double-click
{
    Graph g = bay();
    PatchGestures p;
    auto o = p.doubleClick (g, { -1, 1 });
    const bool removed = o.what == What::removed && o.from == kRingsAudioOut && o.to == kMixerIn1 && g.size() == 3 && ! has (g, kRingsAudioOut, kMixerIn1);
    const Graph after = g;
    check (removed && p.doubleClick (g, { kMixerIn1, 0 }).what == What::nothing && p.doubleClick (g, { -1, -1 }).what == What::nothing && p.doubleClick (g, { -1, 9 }).what == What::nothing && g == after,
           "PG-06 a double-click on a cable removes it, and only it; on a socket or on nothing it does nothing");
}

static void pg07()      // selection, with several cables at a port
{
    Graph g = bay();
    g.connect (kRadioAudioOut, kMixerIn2);
    g.connect (kRadioAudioOut, kMixerIn3);      // three from RADIO: to RESONATOR (the oldest), MIXER 2, MIXER 3 (on top)
    PatchGestures p;
    auto o = click (g, p, { -1, 1 });
    const bool cable = o.what == What::selected && o.from == kRingsAudioOut && o.to == kMixerIn1;
    check (cable && click (g, p, { -1, -1 }).what == What::deselected && click (g, p, { kLocalAudioOut, -1 }).what == What::nothing && click (g, p, { kMixerIn4, -1 }).what == What::nothing,
           "PG-07 a click on a cable selects it; on empty space deselects; on a free socket does nothing");
    o = click (g, p, { kMasterAudioIn, -1 });
    const bool single = o.what == What::selected && o.from == kMixerMixOut && o.to == kMasterAudioIn && click (g, p, { kMasterAudioIn, -1 }, { o.from, o.to }).to == kMasterAudioIn;
    Sel s;
    int order[4] = {};
    for (int& to : order) { o = click (g, p, { kRadioAudioOut, -1 }, s); s = { o.from, o.to }; to = o.what == What::selected && o.from == kRadioAudioOut ? o.to : -1; }
    check (single && order[0] == kMixerIn3 && order[1] == kMixerIn2 && order[2] == kRingsAudioIn && order[3] == kMixerIn3,
           "PG-07 a click on a socket selects the cable on top at it; again, the next one down, and around: with one cable, always it");
    Graph a = g, b = g;
    o = gesture (a, kRadioAudioOut, -1, false, false, { kRadioAudioOut, kMixerIn2 });
    const bool chosen = o.what == What::removed && o.to == kMixerIn2 && a.size() == g.size() - 1;
    o = gesture (b, kRadioAudioOut, -1, false, false, { kMixerMixOut, kMasterAudioIn });
    check (chosen && o.what == What::removed && o.to == kMixerIn3, "PG-07 a drag from a socket with several cables picks up the selected one if it ends there; otherwise the one on top");
}

static void pg08()      // what Graph::check refuses stays refused, and nothing changes
{
    struct Case { int a, b; bool shiftStart, shiftDrop; ConnectError why; const char* what; };
    Graph base = bay();
    base.connect (kRingsAudioOut, kFilterAudioIn);
    base.connect (kLocalAudioOut, kMixerIn2);
    const Case cases[] = {
        { kLocalAudioOut, kResDriftIn, true, false, ConnectError::TypeMismatch, "audio into a control input" },
        { kResDriftIn, kLocalAudioOut, false, false, ConnectError::TypeMismatch, "a control input to an audio output" },
        { kRadioActivityOut, kRoomLevelOut, false, false, ConnectError::OutputToOutput, "a new cable on a second output" },
        { kMixerIn3, kMixerIn4, false, false, ConnectError::InputToInput, "a new cable on a second input" },
        { kMixerIn1, kFilterAudioOut, false, false, ConnectError::OutputToOutput, "a cable's input end on an output" },
        { kRadioAudioOut, kMixerIn3, false, false, ConnectError::InputToInput, "a cable's output end on an input" },
        { kRingsAudioOut, kRingsAudioIn, true, true, ConnectError::SelfConnection, "a module into itself" },
        { kFilterAudioOut, kRingsAudioIn, false, true, ConnectError::Cycle, "a new cable that would close a loop" },
        { kMixerIn2, kLocalAudioOut, true, false, ConnectError::Duplicate, "a second cable between the same two sockets" },
    };
    bool ok = true;
    std::string failed;
    for (const auto& c : cases)
    {
        Graph g = base;
        const auto o = gesture (g, c.a, c.b, c.shiftStart, c.shiftDrop);
        const bool good = o.what == What::refused && o.error == c.why && g == base;
        if (! good) failed += std::string (" [") + c.what + ": " + describe (o.error) + "]";
        ok = ok && good;
    }
    check (ok, "PG-08 each refusal of Graph::check stands, from either end, and leaves the patch as it was (a carried cable stays where it was)" + failed);
    Graph g = base;
    g.connect (kFilterAudioOut, kMixerIn3);      // RESONATOR -> FILTER -> MIXER 3
    const Graph before = g;
    auto o = gesture (g, kMixerIn3, kRingsAudioIn, false, true);      // FILTER's cable moved into RESONATOR, summed: a loop
    const bool loop = o.what == What::refused && o.error == ConnectError::Cycle && g == before;
    o = gesture (g, kMixerIn3, kLoopAudioIn);
    o = gesture (g, kLoopAudioOut, kRingsAudioIn, false, true);
    check (loop && o.what == What::connected && has (g, kFilterAudioOut, kLoopAudioIn) && has (g, kLoopAudioOut, kRingsAudioIn), "PG-08 a move that would close a loop is refused; through LOOP's input the loop is allowed, as by Graph::check (RD8)");
    Graph f = bay();
    for (const int from : { kLocalAudioOut, kRadioAudioOut, kLoopAudioOut }) f.connect (from, kMixerIn1);      // MIXER 1 is full
    o = gesture (f, kLocalAudioOut, kFilterAudioOut);
    check (o.what == What::moved && has (f, kFilterAudioOut, kMixerIn1) && f.cablesInto (kMixerIn1) == kMaxFanIn, "PG-08 a move is judged on the patch without the cable moved: a full input's cable can change its output");
}

static void pg09()      // what the field shows during a drag is what a release would do
{
    const Graph base = bay();
    int differ = 0, compared = 0;
    for (const int from : { kLocalAudioOut, kMixerIn3, kMixerIn1, kRadioAudioOut, kResPitchIn, kRadioLevelOut })
        for (const bool shiftStart : { false, true })
            for (const bool shiftDrop : { false, true })
                for (int s = 0; s < kNumPorts; ++s)
                {
                    Graph g = base;
                    PatchGestures p;
                    p.down (g, { from, -1 }, 0.0f, 0.0f);
                    if (! p.drag (g, 50.0f, 50.0f, shiftStart, -1, -1)) { ++differ; continue; }
                    const auto offered = p.offer (g, s, shiftDrop);
                    const bool faint = p.lifted (base[1]) || p.lifted (base[0]) || p.lifted (base[3]);
                    const auto o = p.up (g, { s, -1 }, shiftDrop, -1, -1);
                    const bool same = o.what == What::refused ? offered == o.error : offered == ConnectError::None;
                    const bool move = ! shiftStart && (from == kMixerIn1 || from == kRadioAudioOut || from == kResPitchIn || from == kRadioLevelOut);
                    differ += ! same || faint != move;
                    ++compared;
                }
    PatchGestures idle;
    check (differ == 0 && compared == 6 * 4 * kNumPorts && idle.anchor() < 0 && ! idle.lifted (base[0]), "PG-09 for every socket, what a drag offers is what its release does (" + std::to_string (compared) + " releases); the cable carried is marked, and only while carried");
}

int main()
{
    std::printf ("The patch field's gestures (docs/p2/ROUTING.md, section 16.12)\n");
    pg01();
    pg02();
    pg03();
    pg04();
    pg05();
    pg06();
    pg07();
    pg08();
    pg09();
    check (rebuilt, "PG-10 no gesture changed the patch before its release; each left a patch that builds cable by cable in another order (A1), and changed it only when it said so");
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures != 0;
}

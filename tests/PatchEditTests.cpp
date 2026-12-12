// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// The patch field's gestures (docs/p2/ROUTING.md, sections 16.12 to 16.14, A59 to A61), registered before the code: PG-01 to PG-10,
// PG-12 to PG-14 (PG-11 is the window checks'). A61 (the owner, after p2-routing-5): a drag from an occupied output's socket is a
// new cable; a drag from a cable's plug (its end, just outside the socket) carries that cable by that end, with no click first.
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
static int indexIn (const Graph& g, int from, int to) { for (int i = 0; i < g.size(); ++i) if (g[i].from == from && g[i].to == to) return i; return -1; }
/** The field's selection after an outcome, as PatchBay::apply keeps it: a cable clicked, made or moved is selected (a new
    cable is, for DEPTH); the selection goes with its cable */
static void follow (Sel& s, const Graph& g, const PatchOutcome& o)
{
    if (o.what == PatchOutcome::selected || o.what == PatchOutcome::connected || o.what == PatchOutcome::moved) s = { o.from, o.to };
    else if (o.what == PatchOutcome::deselected || indexIn (g, s.from, s.to) < 0) s = {};
}

/** A press on `a`, a drag, a release on `b` (-1: empty space). The graph must not change before the release. */
static PatchOutcome gesture (Graph& g, PatchGestures& p, PatchHit a, int b, bool shiftStart = false, bool shiftDrop = false, Sel sel = {})
{
    const Graph before = g;
    p.down (g, a, 100.0f, 100.0f);
    p.drag (g, 103.0f, 100.0f, shiftStart, sel.from, sel.to);       // within the slop: still a click
    p.drag (g, 140.0f, 130.0f, shiftStart, sel.from, sel.to);
    rebuilt = rebuilt && g == before;
    const auto o = p.up (g, { b, -1 }, shiftDrop, sel.from, sel.to);
    rebuilt = rebuilt && builds (g) && ! p.carrying() && (o.changed() || g == before);
    return o;
}
static PatchOutcome gesture (Graph& g, PatchGestures& p, int a, int b, bool shiftStart = false, bool shiftDrop = false, Sel sel = {}) { return gesture (g, p, PatchHit { a, -1 }, b, shiftStart, shiftDrop, sel); }
static PatchOutcome gesture (Graph& g, PatchHit a, int b, bool shiftStart = false, bool shiftDrop = false, Sel sel = {}) { PatchGestures p; return gesture (g, p, a, b, shiftStart, shiftDrop, sel); }
static PatchOutcome gesture (Graph& g, int a, int b, bool shiftStart = false, bool shiftDrop = false, Sel sel = {}) { PatchGestures p; return gesture (g, p, a, b, shiftStart, shiftDrop, sel); }
static PatchOutcome click (Graph& g, PatchGestures& p, PatchHit hit, Sel sel = {})
{
    const Graph before = g;
    auto o = p.down (g, hit, 50.0f, 50.0f);
    const auto u = p.up (g, hit, false, sel.from, sel.to);
    rebuilt = rebuilt && g == before;
    return u.what != What::nothing ? u : o;
}
/** What the field says is under the pointer on the plug of the cable `from` -> `to` at its end `end` (A61) */
static PatchHit plug (const Graph& g, int from, int to, int end) { return { -1, indexIn (g, from, to), end }; }
/** A click on the cable `from` -> `to`: the hand selects it */
static Sel pick (Graph& g, PatchGestures& p, int from, int to)
{
    const auto o = click (g, p, { -1, indexIn (g, from, to) });
    return o.what == What::selected ? Sel { o.from, o.to } : Sel {};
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

static void pg02()      // an existing cable, moved from either end, with no click first (A61)
{
    Graph g = bay();
    auto o = gesture (g, kMixerIn1, kMixerIn3);
    check (o.what == What::moved && o.from == kRingsAudioOut && o.to == kMixerIn3 && has (g, kRingsAudioOut, kMixerIn3) && ! has (g, kRingsAudioOut, kMixerIn1) && g.size() == 4,
           "PG-02 a drag from an occupied input's socket picks its cable up by that end: dropped on another input, it is moved");
    Graph h = bay();
    o = gesture (h, plug (h, kRingsAudioOut, kMixerIn1, kMixerIn1), kMixerIn3);
    check (o.what == What::moved && h == g, "PG-02 a drag from the cable's plug at its input does the same (A61)");
    PatchGestures p;
    o = gesture (g, p, plug (g, kRadioAudioOut, kRingsAudioIn, kRadioAudioOut), kLocalAudioOut);
    check (o.what == What::moved && o.from == kLocalAudioOut && o.to == kRingsAudioIn && has (g, kLocalAudioOut, kRingsAudioIn) && ! has (g, kRadioAudioOut, kRingsAudioIn) && g.size() == 4,
           "PG-02 a drag from a cable's plug at its output, with no click first, picks it up by that end: dropped on another output, it is moved (A61)");
    o = gesture (g, p, plug (g, kLocalAudioOut, kRingsAudioIn, kLocalAudioOut), kLoopAudioOut);
    check (o.what == What::moved && has (g, kLoopAudioOut, kRingsAudioIn) && ! has (g, kLocalAudioOut, kRingsAudioIn) && g.size() == 4,
           "PG-02 its plug goes with it: dragged again from where it now is, it moves again");
    o = gesture (g, kResPitchIn, kResDriftIn);
    const bool inEnd = o.what == What::moved && depthOf (g, kRadioLevelOut, kResDriftIn) == -0.4f && ! has (g, kRadioLevelOut, kResPitchIn);
    o = gesture (g, plug (g, kRadioLevelOut, kResDriftIn, kRadioLevelOut), kRadioActivityOut);
    check (inEnd && o.what == What::moved && depthOf (g, kRadioActivityOut, kResDriftIn) == -0.4f && ! has (g, kRadioLevelOut, kResDriftIn) && g.size() == 4,
           "PG-02 a control cable moved by its input's socket, then by its output's plug, keeps its depth (-40 %)");
    const Graph before = g;
    check (gesture (g, kResDriftIn, kResDriftIn).what == What::nothing && gesture (g, plug (g, kRadioActivityOut, kResDriftIn, kRadioActivityOut), kRadioActivityOut).what == What::nothing
               && gesture (g, plug (g, kRadioActivityOut, kResDriftIn, kResDriftIn), kResDriftIn).what == What::nothing && g == before,
           "PG-02 a cable picked up and put back on its own socket, by an input's socket or by either plug: nothing, not an edit");
}

static void pg03()      // pulled out from either end
{
    Graph g = bay();
    auto o = gesture (g, kMixerIn1, -1);
    check (o.what == What::removed && o.from == kRingsAudioOut && o.to == kMixerIn1 && ! has (g, kRingsAudioOut, kMixerIn1) && g.size() == 3, "PG-03 a cable dragged off its input's socket into space is removed, and only it");
    const Graph three = g;
    const bool fresh = gesture (g, kRadioAudioOut, -1).what == What::nothing && gesture (g, kRadioAudioOut, -1, false, false, { kRadioAudioOut, kRingsAudioIn }).what == What::nothing && g == three;
    PatchGestures p;
    click (g, p, { kRadioAudioOut, -1 });      // a click on the output's socket first changes nothing (A61)
    const bool stillFresh = gesture (g, p, kRadioAudioOut, -1, false, false, { kRadioAudioOut, kRingsAudioIn }).what == What::nothing && g == three;
    o = gesture (g, plug (g, kRadioAudioOut, kRingsAudioIn, kRadioAudioOut), -1);
    const bool outPlug = o.what == What::removed && o.from == kRadioAudioOut && o.to == kRingsAudioIn && g.size() == 2 && has (g, kMixerMixOut, kMasterAudioIn) && has (g, kRadioLevelOut, kResPitchIn);
    Graph h = bay();
    o = gesture (h, plug (h, kRadioLevelOut, kResPitchIn, kResPitchIn), -1);
    check (fresh && stillFresh && outPlug && o.what == What::removed && o.from == kRadioLevelOut && o.to == kResPitchIn && h.size() == 3,
           "PG-03 a cable dragged by either plug into space is removed, and only it, with no click first; from an output's socket that drag is a new cable dropped in space, clicked or not: nothing (A61)");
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
    Graph n = bay();
    n.connect (kLocalAudioOut, kMixerIn2);
    o = gesture (n, kMixerIn2, kMixerIn1);
    check (o.what == What::moved && n.cablesInto (kMixerIn1) == 1 && has (n, kLocalAudioOut, kMixerIn1) && n.size() == 4, "PG-04 the same for a cable moved onto a taken input: replaced (with Shift it is not moved: PG-14)");
    Graph f = bay();
    for (const int from : { kLocalAudioOut, kRadioAudioOut, kLoopAudioOut }) f.connect (from, kMixerIn1);
    const Graph full = f;
    o = gesture (f, kFilterAudioOut, kMixerIn1, false, true);
    const bool fifth = o.what == What::refused && o.error == ConnectError::FanIn && f == full && f.cablesInto (kMixerIn1) == kMaxFanIn;
    // D2 (the owner, A66): a control input takes four cables, as an audio input does: a plain drop replaces, Shift adds
    Graph c = bay();      // RADIO LEVEL > PITCH, at -0.4
    o = gesture (c, kRoomLevelOut, kResPitchIn);
    const bool replacedCv = o.what == What::connected && c.cablesInto (kResPitchIn) == 1 && has (c, kRoomLevelOut, kResPitchIn);
    o = gesture (c, kResPitchIn, kRadioLevelOut, true);      // Shift from the occupied control input's own socket
    const bool besideCv = o.what == What::connected && c.cablesInto (kResPitchIn) == 2 && has (c, kRadioLevelOut, kResPitchIn);
    for (const int from : { kRoomActivityOut, kRoomBrightnessOut }) o = gesture (c, from, kResPitchIn, false, true);
    const bool four = c.cablesInto (kResPitchIn) == 4;
    const Graph fullCv = c;
    o = gesture (c, kRadioActivityOut, kResPitchIn, false, true);
    check (fifth && replacedCv && besideCv && four && o.what == What::refused && o.error == ConnectError::FanIn && c == fullCv,
           "PG-04 a fifth cable into an audio input or a control input is refused (that input is full); into a control input a plain drop replaces, and Shift (from its socket, or at the drop) adds up to four (D2, A66)");
}

static void pg05()      // Escape
{
    const Graph base = bay();
    const PatchHit starts[] = { { kLocalAudioOut, -1 }, { kMixerIn2, -1 }, { kRadioAudioOut, -1 }, { kMixerIn1, -1 },      // new cables from each end; a move by an input's socket
                                plug (base, kRadioAudioOut, kRingsAudioIn, kRadioAudioOut), plug (base, kRingsAudioOut, kMixerIn1, kMixerIn1) };      // a move by each plug (A61)
    bool ok = true;
    for (int k = 0; k < 6; ++k)
    {
        Graph g = base;
        PatchGestures p;
        p.down (g, starts[k], 10.0f, 10.0f);
        const bool pending = p.cancel().what == What::cancelled && ! p.carrying();
        const bool nothingAfter = p.up (g, { kMixerIn3, -1 }, false, -1, -1).what == What::nothing && g == base;
        p.down (g, starts[k], 10.0f, 10.0f);
        const bool carried = p.drag (g, 60.0f, 60.0f, false, -1, -1) && p.carrying();
        const bool moving = p.lifted (g[0]) || p.lifted (g[1]);
        const auto c = p.cancel();
        ok = ok && pending && nothingAfter && carried && moving == (k >= 3) && c.what == What::cancelled && ! p.carrying() && g == base
                && p.up (g, { kMixerIn3, -1 }, false, -1, -1).what == What::nothing && p.up (g, { -1, -1 }, false, -1, -1).what == What::nothing && g == base;
    }
    PatchGestures idle;
    check (ok && idle.cancel().what == What::nothing, "PG-05 Escape during a press or a drag, from a socket or a plug, cancels it: the patch is as it was, and the release that follows does nothing; with no gesture it is nothing");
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
    Graph in1 = bay();
    in1.connect (kLocalAudioOut, kMixerIn1);
    in1.connect (kRadioAudioOut, kMixerIn1);      // three into MIXER 1: RESONATOR's (the oldest), LOCAL's, RADIO's (on top)
    Graph in2 = in1;
    o = gesture (in1, kMixerIn1, -1, false, false, { kLocalAudioOut, kMixerIn1 });
    const bool chosen = o.what == What::removed && o.from == kLocalAudioOut && in1.size() == in2.size() - 1;
    o = gesture (in2, kMixerIn1, -1, false, false, { kMixerMixOut, kMasterAudioIn });
    check (chosen && o.what == What::removed && o.from == kRadioAudioOut && o.to == kMixerIn1, "PG-07 a drag from an input with several cables picks up the selected one if it ends there; otherwise the one on top");
    Graph a = g, b = g;
    PatchGestures q;
    s = {};
    for (int k = 0; k < 2; ++k) { o = click (g, q, { kRadioAudioOut, -1 }, s); s = { o.from, o.to }; }      // RADIO -> MIXER 2 selected by two clicks on the socket
    o = gesture (a, q, kRadioAudioOut, -1, false, false, s);
    const bool socketIsNew = s.to == kMixerIn2 && o.what == What::nothing && a == g;
    o = gesture (b, plug (b, kRadioAudioOut, kMixerIn2, kRadioAudioOut), -1, false, false, { kRadioAudioOut, kMixerIn3 });
    check (socketIsNew && o.what == What::removed && o.from == kRadioAudioOut && o.to == kMixerIn2 && b.size() == g.size() - 1,
           "PG-07 a drag from an output's socket with several cables is a new cable, whichever is selected; a drag from a plug carries that plug's cable, whichever is selected (A61)");
}

static void pg08()      // what Graph::check refuses stays refused, and nothing changes
{
    struct Case { int a, b; bool shiftStart, shiftDrop; ConnectError why; const char* what; int plugOf = -1; };      // plugOf: the press is on the plug at `a` of the cable from `a` to it, or to `a` from it
    Graph base = bay();
    base.connect (kRingsAudioOut, kFilterAudioIn);
    base.connect (kLocalAudioOut, kMixerIn2);
    const Case cases[] = {
        { kLocalAudioOut, kResDriftIn, true, false, ConnectError::TypeMismatch, "audio into a control input" },
        { kResDriftIn, kLocalAudioOut, false, false, ConnectError::TypeMismatch, "a control input to an audio output" },
        { kRadioActivityOut, kRoomLevelOut, false, false, ConnectError::OutputToOutput, "a new cable on a second output" },
        { kMixerIn3, kMixerIn4, false, false, ConnectError::InputToInput, "a new cable on a second input" },
        { kMixerIn1, kFilterAudioOut, false, false, ConnectError::OutputToOutput, "a cable's input end on an output" },
        { kRadioAudioOut, kMixerIn3, false, false, ConnectError::InputToInput, "a cable's output end, by its plug, on an input", kRingsAudioIn },
        { kMixerIn1, kFilterAudioOut, false, false, ConnectError::OutputToOutput, "a cable's input end, by its plug, on an output", kRingsAudioOut },
        { kRadioAudioOut, kLocalAudioOut, false, false, ConnectError::OutputToOutput, "a new cable from an occupied output on a second output" },
        { kRingsAudioOut, kRingsAudioIn, true, true, ConnectError::SelfConnection, "a module into itself" },
        { kFilterAudioOut, kRingsAudioIn, false, true, ConnectError::Cycle, "a new cable that would close a loop" },
        { kMixerIn2, kLocalAudioOut, true, false, ConnectError::Duplicate, "a second cable between the same two sockets" },
    };
    bool ok = true;
    std::string failed;
    for (const auto& c : cases)
    {
        Graph g = base;
        PatchGestures p;
        const PatchHit at = c.plugOf < 0 ? PatchHit { c.a, -1 } : c.a < kFirstInput ? plug (g, c.a, c.plugOf, c.a) : plug (g, c.plugOf, c.a, c.a);
        const auto o = gesture (g, p, at, c.b, c.shiftStart, c.shiftDrop);
        const bool good = o.what == What::refused && o.error == c.why && g == base;
        if (! good) failed += std::string (" [") + c.what + ": " + describe (o.error) + "]";
        ok = ok && good;
    }
    check (ok, "PG-08 each refusal of Graph::check stands, from either end, and leaves the patch as it was (a carried cable stays where it was)" + failed);
    Graph g = base;
    g.connect (kFilterAudioOut, kMixerIn3);      // RESONATOR -> FILTER -> MIXER 3
    const Graph before = g;
    auto o = gesture (g, kMixerIn3, kRingsAudioIn);      // FILTER's cable moved into RESONATOR, in RADIO's place: a loop (with Shift it would be a new cable from MIXER IN 3: PG-14)
    const bool loop = o.what == What::refused && o.error == ConnectError::Cycle && g == before;
    o = gesture (g, kMixerIn3, kLoopAudioIn);
    o = gesture (g, kLoopAudioOut, kRingsAudioIn, false, true);
    check (loop && o.what == What::connected && has (g, kFilterAudioOut, kLoopAudioIn) && has (g, kLoopAudioOut, kRingsAudioIn), "PG-08 a move that would close a loop is refused; through LOOP's input the loop is allowed, as by Graph::check (RD8)");
    Graph f = bay();
    for (const int from : { kLocalAudioOut, kRadioAudioOut, kLoopAudioOut }) f.connect (from, kMixerIn1);      // MIXER 1 is full
    o = gesture (f, plug (f, kLocalAudioOut, kMixerIn1, kLocalAudioOut), kFilterAudioOut);
    check (o.what == What::moved && has (f, kFilterAudioOut, kMixerIn1) && f.cablesInto (kMixerIn1) == kMaxFanIn, "PG-08 a move is judged on the patch without the cable moved: a full input's cable can change its output");
}

static void pg09()      // what the field shows during a drag is what a release would do
{
    const Graph base = bay();
    const PatchHit starts[] = { { kLocalAudioOut, -1 }, { kMixerIn3, -1 }, { kMixerIn1, -1 }, { kRadioAudioOut, -1 }, { kResPitchIn, -1 }, { kRadioLevelOut, -1 },      // sockets
                                plug (base, kRadioAudioOut, kRingsAudioIn, kRadioAudioOut), plug (base, kRadioLevelOut, kResPitchIn, kRadioLevelOut), plug (base, kRingsAudioOut, kMixerIn1, kMixerIn1) };      // plugs (A61)
    int differ = 0, compared = 0;
    for (int k = 0; k < 9; ++k)
        for (const bool clicked : { false, true })      // a click on the socket or plug first: it selects the cable there, if there is one
            for (const bool shiftStart : { false, true })
                for (const bool shiftDrop : { false, true })
                    for (int s = 0; s < kNumPorts; ++s)
                    {
                        Graph g = base;
                        PatchGestures p;
                        Sel sel;
                        if (clicked) if (const auto c = click (g, p, starts[k]); c.what == What::selected) sel = { c.from, c.to };
                        p.down (g, starts[k], 0.0f, 0.0f);
                        if (! p.drag (g, 50.0f, 50.0f, shiftStart, sel.from, sel.to)) { ++differ; continue; }
                        const auto offered = p.offer (g, s, shiftDrop);
                        const bool faint = p.lifted (base[1]) || p.lifted (base[0]) || p.lifted (base[3]);
                        const auto o = p.up (g, { s, -1 }, shiftDrop, sel.from, sel.to);
                        const bool same = o.what == What::refused ? offered == o.error : offered == ConnectError::None;
                        const bool carries = starts[k].socket == kMixerIn1 || starts[k].socket == kResPitchIn || starts[k].socket < 0;      // an input's socket with a cable, or a plug
                        differ += ! same || faint != (! shiftStart && carries);
                        ++compared;
                    }
    PatchGestures idle;
    check (differ == 0 && compared == 9 * 8 * kNumPorts && idle.anchor() < 0 && ! idle.lifted (base[0]), "PG-09 for every socket, what a drag offers is what its release does (" + std::to_string (compared) + " releases, from six sockets and three plugs); the cable carried is marked, and only while carried: an input's cable from its socket, any cable from its plug, without Shift (A61)");
}

static void pg12()      // A61 (the owner, after p2-routing-5): an occupied output's socket always starts a new cable; a cable's plug carries it, with no click first
{
    Graph g = bay();
    PatchGestures p;
    Sel s;
    auto o = gesture (g, p, kRadioAudioOut, kMixerIn2, false, false, s);      // RADIO has a cable already, to RESONATOR
    const bool second = o.what == What::connected && has (g, kRadioAudioOut, kMixerIn2) && has (g, kRadioAudioOut, kRingsAudioIn) && g.size() == 5;
    follow (s, g, o);                                                          // the field selects the cable just made, for DEPTH
    const bool selected = s.from == kRadioAudioOut && s.to == kMixerIn2;
    o = gesture (g, p, kRadioAudioOut, kMixerIn3, false, false, s);
    check (second && selected && o.what == What::connected && has (g, kRadioAudioOut, kMixerIn3) && has (g, kRadioAudioOut, kMixerIn2) && has (g, kRadioAudioOut, kRingsAudioIn) && g.size() == 6,
           "PG-12 a plain drag from an occupied output's socket makes a second cable, and the next a third: the cable just made is selected, and is not carried");
    follow (s, g, o);
    const Graph six = g;
    o = gesture (g, p, kRadioAudioOut, -1, false, false, s);
    const auto onOutput = gesture (g, p, kRadioAudioOut, kLocalAudioOut, false, false, s);
    check (o.what == What::nothing && onOutput.what == What::refused && onOutput.error == ConnectError::OutputToOutput && g == six,
           "PG-12 the same drag released in empty space removes nothing; on another output it is refused, as a new cable is, and nothing moves");
    s = pick (g, p, kRadioAudioOut, kMixerIn2);
    o = gesture (g, p, kRadioAudioOut, kMixerIn4, false, false, s);
    const bool afterCable = o.what == What::connected && has (g, kRadioAudioOut, kMixerIn4) && has (g, kRadioAudioOut, kMixerIn2) && g.size() == 7;
    g = six;
    o = click (g, p, { kRadioAudioOut, -1 });
    o = gesture (g, p, kRadioAudioOut, kMixerIn4, false, false, { o.from, o.to });
    check (afterCable && o.what == What::connected && has (g, kRadioAudioOut, kMixerIn4) && g.size() == 7,
           "PG-12 a click first, on the cable or on the output's socket, changes nothing: the drag from the socket is still a new cable (A61: the click of G2 withdrawn)");
    g = six;
    o = gesture (g, p, plug (g, kRadioAudioOut, kMixerIn2, kRadioAudioOut), kLocalAudioOut);
    const bool moved = o.what == What::moved && has (g, kLocalAudioOut, kMixerIn2) && ! has (g, kRadioAudioOut, kMixerIn2) && has (g, kRadioAudioOut, kMixerIn3) && has (g, kRadioAudioOut, kRingsAudioIn) && g.size() == 6;
    g = six;
    o = gesture (g, p, plug (g, kRadioAudioOut, kMixerIn2, kRadioAudioOut), kMixerIn4, true);
    check (moved && o.what == What::connected && has (g, kRadioAudioOut, kMixerIn4) && has (g, kRadioAudioOut, kMixerIn2) && g.size() == 7,
           "PG-12 a drag from one of the three plugs at that output moves that cable alone; with Shift it is a new cable from the socket, the others left alone");
}

static void pg13()      // A61: a cable's plugs, its two ends just outside their sockets (the field says which is under the pointer)
{
    Graph g = bay();
    PatchGestures p;
    auto o = click (g, p, plug (g, kRadioLevelOut, kResPitchIn, kRadioLevelOut));
    const bool selects = o.what == What::selected && o.from == kRadioLevelOut && o.to == kResPitchIn;
    o = click (g, p, plug (g, kRingsAudioOut, kMixerIn1, kMixerIn1));
    check (selects && o.what == What::selected && o.from == kRingsAudioOut && o.to == kMixerIn1 && g == bay(), "PG-13 a click on a plug, at either end, selects its cable (for DEPTH) and changes nothing");
    Graph h = bay();
    h.connect (kLocalAudioOut, kMixerIn1);      // two into MIXER 1: RESONATOR's (older), LOCAL's (on top)
    o = gesture (h, plug (h, kRingsAudioOut, kMixerIn1, kMixerIn1), kMixerIn2, false, false, { kLocalAudioOut, kMixerIn1 });
    check (o.what == What::moved && has (h, kRingsAudioOut, kMixerIn2) && has (h, kLocalAudioOut, kMixerIn1) && h.cablesInto (kMixerIn1) == 1,
           "PG-13 at an input with several cables, a plug carries its own cable, whichever is selected or on top");
    Graph d = bay();
    o = p.doubleClick (d, plug (d, kRadioLevelOut, kResPitchIn, kResPitchIn));
    check (o.what == What::removed && o.from == kRadioLevelOut && ! has (d, kRadioLevelOut, kResPitchIn) && d.size() == 3, "PG-13 a double-click on a plug removes its cable, as on the cable");
}

static void pg14()      // A63 (the owner, after p2-routing-6: Shift-patching failed by hand): Shift's timing does not matter
{
    // A hand presses Shift before the press, or during the drag, and may let it go just before the button. Each is the gesture
    // Shift held from the press makes: a new cable from the socket pressed (a plug's socket), added; nothing existing moves.
    auto timed = [] (Graph& g, PatchHit a, int b, int shiftFrom, int shiftTo)      // Shift held over drag steps [shiftFrom, shiftTo); step 3 is the release
    {
        PatchGestures p;
        const Graph before = g;
        p.down (g, a, 100.0f, 100.0f);
        const float xs[] = { 103.0f, 140.0f, 170.0f };
        for (int k = 0; k < 3; ++k) p.drag (g, xs[k], 130.0f, k >= shiftFrom && k < shiftTo, -1, -1);
        rebuilt = rebuilt && g == before;
        const auto o = p.up (g, { b, -1 }, 3 >= shiftFrom && 3 < shiftTo, -1, -1);
        rebuilt = rebuilt && builds (g) && ! p.carrying() && (o.changed() || g == before);
        return o;
    };
    Graph a = bay();
    auto o = timed (a, { kLocalAudioOut, -1 }, kMixerIn1, 0, 3);
    check (o.what == What::connected && a.cablesInto (kMixerIn1) == 2 && has (a, kRingsAudioOut, kMixerIn1) && has (a, kLocalAudioOut, kMixerIn1),
           "PG-14 from an output's socket onto a taken audio input, Shift let go just before the release: summed, as with Shift held (G3)");
    for (const int from : { 1, 2 })      // pressed after the slop: the cable at the input's socket is already picked up
    {
        Graph b = bay();
        o = timed (b, { kMixerIn1, -1 }, kLocalAudioOut, from, 4);
        check (o.what == What::connected && b.cablesInto (kMixerIn1) == 2 && has (b, kRingsAudioOut, kMixerIn1) && has (b, kLocalAudioOut, kMixerIn1) && b.size() == 5,
               std::string ("PG-14 from a taken audio input's socket, Shift pressed during the drag (step ") + std::to_string (from) + "), up to LOCAL OUT: a second source summed into it, the first kept");
    }
    Graph c = bay();
    o = timed (c, plug (c, kRingsAudioOut, kMixerIn1, kMixerIn1), kLocalAudioOut, 2, 4);
    check (o.what == What::connected && c.cablesInto (kMixerIn1) == 2 && has (c, kRingsAudioOut, kMixerIn1) && c.size() == 5,
           "PG-14 the same from the cable's plug at the input: a new cable into that input from LOCAL OUT, the carried one stays where it was");
    Graph d = bay();
    o = timed (d, plug (d, kRadioLevelOut, kResPitchIn, kRadioLevelOut), kResShapeIn, 2, 4);
    check (o.what == What::connected && has (d, kRadioLevelOut, kResShapeIn) && has (d, kRadioLevelOut, kResPitchIn) && std::abs (depthOf (d, kRadioLevelOut, kResPitchIn) + 0.4f) < 1.0e-6f && d.size() == 5,
           "PG-14 a control cable's plug at its output, Shift pressed during the drag, onto SHAPE: a new cable from RADIO LEVEL; the first stays, at its -40 %");
    Graph e = bay();
    e.connect (kLocalAudioOut, kMixerIn2);
    const Graph e0 = e;
    o = timed (e, { kMixerIn2, -1 }, kMixerIn1, 2, 4);
    check (o.what == What::refused && o.error == ConnectError::InputToInput && e == e0,
           "PG-14 Shift pressed while an input's cable is carried, dropped on another input: refused as Shift from the press is (two inputs); nothing moves");
}

int main()
{
    std::printf ("The patch field's gestures (docs/p2/ROUTING.md, sections 16.12 to 16.14)\n");
    pg01();
    pg02();
    pg03();
    pg04();
    pg05();
    pg06();
    pg07();
    pg08();
    pg09();
    pg12();
    pg13();
    pg14();
    check (rebuilt, "PG-10 no gesture changed the patch before its release; each left a patch that builds cable by cable in another order (A1), and changed it only when it said so");
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures != 0;
}

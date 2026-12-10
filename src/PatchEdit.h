// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// The patch field's gestures (docs/p2/ROUTING.md, sections 16.12 and 16.13, A59 and A60): what a press, a drag, a release, a
// double-click and Escape do to the cables, from either end of a cable. No JUCE: the tests run without a window (PG-01 to
// PG-10 and PG-12; PG-11 is the windows').
// The graph is never changed during a drag: a gesture is at most one edit, made on release and judged by Graph::check
// on the patch as it would be.
#pragma once

#include "Patch.h"

#include <utility>

namespace wildband {

/** What lies under the pointer: a socket (a port), else the top-most cable (its index in the graph), else neither */
struct PatchHit { int socket = -1, cable = -1; };

struct PatchOutcome
{
    enum What { nothing, selected, deselected, connected, moved, removed, refused, cancelled };
    What what = nothing;
    ConnectError error = ConnectError::None;      // refused: why
    int from = -1, to = -1;                       // the cable selected, made, moved to or removed; refused: the one asked for
    bool changed() const noexcept { return what == connected || what == moved || what == removed; }      // the graph changed: one edit
};

/** The rules (section 16.13; G2, the owner, 2026-12-09):
      press, no drag   on a cable: selects it. On a socket: selects the cable on top at it; again, the next one down, and
                       around. On a free socket: nothing. On empty space: deselects. A cable selected so is the one
                       clicked, until another is, or empty space; it stays so through its own moves.
      drag             from a free socket, output or input: a new cable from it.
                       From an input with cables: the selected cable if it ends there, else the one on top, picked up by
                       that end. With Shift: a new cable beside them (a second summed into the audio input).
                       From an output with cables: a new cable beside them, with or without Shift. Only the cable
                       clicked, if it starts there, is picked up by that end instead (not with Shift). A cable just made
                       is selected, for DEPTH, but was not clicked: the next drag from its output is another cable.
      release          on a socket: the cable is made, or moved there with its depth. A cable whose input end is dropped
                       on a taken input replaces what is in it, or with Shift (audio) is summed with it. Refused by
                       Graph::check: nothing changes, and a carried cable stays where it was. On its own socket: nothing.
                       In empty space: a carried cable is removed; a new one is nothing.
      Escape           the press or drag is cancelled: nothing changes.
      double-click     on a cable: removes it. */
class PatchGestures
{
public:
    static constexpr float kSlop = 6.0f;      // a press that moves less is a click

    PatchOutcome down (const Graph& g, PatchHit hit, float x, float y) noexcept
    {
        mode = Mode::idle;
        pending = hit.socket;
        pressX = x;
        pressY = y;
        if (hit.socket >= 0) return {};      // decided by what follows: a release selects, a drag carries
        if (hit.cable >= 0 && hit.cable < g.size()) return noted ({ PatchOutcome::selected, ConnectError::None, g[hit.cable].from, g[hit.cable].to });
        return noted ({ PatchOutcome::deselected });
    }
    /** True while a cable is carried. `selFrom`, `selTo`: the selected cable, or -1. */
    bool drag (const Graph& g, float x, float y, bool shift, int selFrom, int selTo) noexcept
    {
        if (pending >= 0 && std::hypot (x - pressX, y - pressY) > kSlop)
        {
            int at = -1;
            if (! shift)
                for (int i = 0; i < g.size(); ++i)      // an input's: the selected one, else the last made (on top). An output's: the one clicked, or none (G2)
                    if (g[i].to == pending || (g[i].from == pending && g[i].to == selTo && armed (selFrom, selTo) == pending)) { at = i; if (g[i].from == selFrom && g[i].to == selTo) break; }
            mode = at >= 0 ? Mode::move : Mode::fresh;
            cable = at >= 0 ? g[at] : Connection {};
            fixed = at >= 0 ? (pending == cable.to ? cable.from : cable.to) : pending;
            pending = -1;
        }
        return carrying();
    }
    PatchOutcome up (Graph& g, PatchHit hit, bool shift, int selFrom, int selTo) noexcept
    {
        if (const int port = std::exchange (pending, -1); port >= 0)      // a click on a socket
        {
            int at[Graph::kMaxConnections], n = 0, chosen = -1;
            for (int i = 0; i < g.size(); ++i)
                if (g[i].from == port || g[i].to == port) { if (g[i].from == selFrom && g[i].to == selTo) chosen = n; at[n++] = i; }
            if (n == 0) return {};
            const auto& c = g[at[chosen < 0 ? n - 1 : (chosen + n - 1) % n]];
            return noted ({ PatchOutcome::selected, ConnectError::None, c.from, c.to });
        }
        if (mode == Mode::idle) return {};
        PatchOutcome o;
        if (hit.socket < 0)
        {
            if (mode == Mode::move) { g.disconnect (cable.from, cable.to); o = { PatchOutcome::removed, ConnectError::None, cable.from, cable.to }; }
        }
        else if (hit.socket != home())
        {
            Graph trial;
            o.error = plan (g, hit.socket, shift, trial, o.from, o.to);
            o.what = o.error != ConnectError::None ? PatchOutcome::refused : mode == Mode::move ? PatchOutcome::moved : PatchOutcome::connected;
            if (o.error == ConnectError::None) g = trial;
        }
        mode = Mode::idle;
        return noted (o);
    }
    PatchOutcome doubleClick (Graph& g, PatchHit hit) noexcept
    {
        pending = -1;
        mode = Mode::idle;
        if (hit.socket >= 0 || hit.cable < 0 || hit.cable >= g.size()) return {};
        const auto c = g[hit.cable];
        g.disconnect (c.from, c.to);
        cable = c;
        return noted ({ PatchOutcome::removed, ConnectError::None, c.from, c.to });
    }
    PatchOutcome cancel() noexcept
    {
        const bool any = pending >= 0 || mode != Mode::idle;
        pending = -1;
        mode = Mode::idle;
        return { any ? PatchOutcome::cancelled : PatchOutcome::nothing };
    }
    bool carrying() const noexcept { return mode != Mode::idle; }
    /** The output whose socket carries a cable instead of starting one: the selected cable's, if that cable is the one
        clicked; else -1 (G2). `selFrom`, `selTo`: the selected cable, so that a click gone stale carries nothing. */
    int armed (int selFrom, int selTo) const noexcept { return clickedTo >= 0 && clickedFrom == selFrom && clickedTo == selTo ? clickedFrom : -1; }
    /** The end that stays where it is while a cable is carried: a port, or -1 */
    int anchor() const noexcept { return carrying() ? fixed : -1; }
    /** Whether `c` is the cable carried (the field draws it faint: it is still in the patch) */
    bool lifted (const Connection& c) const noexcept { return mode == Mode::move && c.from == cable.from && c.to == cable.to; }
    /** What a release on `socket` would say: None if it would make or move the cable, or put it back */
    ConnectError offer (const Graph& g, int socket, bool shift) const noexcept
    {
        if (! carrying() || socket == home()) return ConnectError::None;
        Graph trial;
        int from, to;
        return plan (g, socket, shift, trial, from, to);
    }

private:
    enum class Mode { idle, fresh, move };
    /** The socket the loose end left: a carried cable's own, or a new cable's start */
    int home() const noexcept { return mode == Mode::move ? (fixed == cable.from ? cable.to : cable.from) : fixed; }
    /** The patch as a release on `target` would leave it, and Graph::check's verdict on it */
    ConnectError plan (const Graph& g, int target, bool shift, Graph& out, int& from, int& to) const noexcept
    {
        const bool seeksInput = fixed < kFirstInput;      // the fixed end is an output
        from = seeksInput ? fixed : target;
        to = seeksInput ? target : fixed;
        out = g;
        if (mode == Mode::move) out.disconnect (cable.from, cable.to);
        if (seeksInput && to >= kFirstInput && to < kNumPorts && ! (shift && ports[to].type == PortType::Audio))
            for (int in; (in = out.cableInto (to)) >= 0;) out.disconnect (in, to);      // the input is taken: replaced
        return out.connect (from, to, cable.depth);
    }

    /** Which cable is the one clicked, after an outcome: a click names it; it follows its own move; a new cable, another's
        move, its removal and a click on empty space end it. `cable` is the one carried or removed. */
    PatchOutcome noted (PatchOutcome o) noexcept
    {
        const bool own = cable.from == clickedFrom && cable.to == clickedTo;
        if (o.what == PatchOutcome::selected || (o.what == PatchOutcome::moved && own)) { clickedFrom = o.from; clickedTo = o.to; }
        else if (o.what == PatchOutcome::deselected || o.what == PatchOutcome::connected || o.what == PatchOutcome::moved || (o.what == PatchOutcome::removed && own)) clickedFrom = clickedTo = -1;
        return o;
    }

    Mode mode = Mode::idle;
    Connection cable;      // the cable carried (move), or a new one's depth
    int pending = -1, fixed = -1;
    int clickedFrom = -1, clickedTo = -1;      // the cable selected by a click, or -1
    float pressX = 0.0f, pressY = 0.0f;
};

}      // namespace wildband

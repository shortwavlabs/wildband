// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// The patch field's gestures (docs/p2/ROUTING.md, sections 16.12 to 16.14, A59 to A61, A63): what a press, a drag, a release,
// a double-click and Escape do to the cables, from either end of a cable. No JUCE: the tests run without a window (PG-01 to
// PG-10, PG-12 to PG-14; PG-11 is the windows').
// The graph is never changed during a drag: a gesture is at most one edit, made on release and judged by Graph::check
// on the patch as it would be.
#pragma once

#include "Patch.h"

#include <utility>

namespace wildband {

/** What lies under the pointer: a socket (a port); else a cable (its index in the graph), at its plug at the port `end` or,
    if `end` is -1, along it; else neither */
struct PatchHit { int socket = -1, cable = -1, end = -1; };

struct PatchOutcome
{
    enum What { nothing, selected, deselected, connected, moved, removed, refused, cancelled };
    What what = nothing;
    ConnectError error = ConnectError::None;      // refused: why
    int from = -1, to = -1;                       // the cable selected, made, moved to or removed; refused: the one asked for
    bool changed() const noexcept { return what == connected || what == moved || what == removed; }      // the graph changed: one edit
};

/** The rules (section 16.14; the owner, after p2-routing-5, A61). A plug is a cable's end, just outside its socket:
      press, no drag   on a plug or along a cable: selects that cable. On a socket: selects the cable on top at it; again,
                       the next one down, and around. On a free socket: nothing. On empty space: deselects.
      drag             from a free socket, output or input: a new cable from it.
                       From an output's socket with cables: a new cable beside them, with or without Shift.
                       From an input's socket with cables: the selected cable if it ends there, else the one on top,
                       picked up by that end. With Shift: a new cable beside them (summed into the input, up to four: D2, A66).
                       From a plug: its cable, picked up by that end, whatever is selected. With Shift: a new cable from
                       that plug's socket, as from the socket. Along a cable: nothing.
      release          on a socket: the cable is made, or moved there with its depth. A cable whose input end is dropped
                       on a taken input replaces what is in it; a new cable with Shift is summed with it (up to four). Refused by
                       Graph::check: nothing changes, and a carried cable stays where it was. On its own socket: nothing.
                       In empty space: a carried cable is removed; a new one is nothing.
      Shift            counts for the whole gesture once seen: at the press, during the drag or at the release, as if held
                       from the press (A63: a hand presses it late, or lets it go before the button). Seen while a cable
                       is carried, it leaves that cable where it is and starts a new one from the same socket.
      Escape           the press or drag is cancelled: nothing changes.
      double-click     on a cable or its plug: removes it. */
class PatchGestures
{
public:
    static constexpr float kSlop = 6.0f;      // a press that moves less is a click

    PatchOutcome down (const Graph& g, PatchHit hit, float x, float y) noexcept
    {
        mode = Mode::idle;
        shifted = false;
        const bool plug = hit.socket < 0 && hit.cable >= 0 && hit.cable < g.size() && (g[hit.cable].from == hit.end || g[hit.cable].to == hit.end);
        grab = plug ? g[hit.cable] : Connection {};
        pending = plug ? hit.end : hit.socket;
        pressX = x;
        pressY = y;
        if (pending >= 0) return {};      // decided by what follows: a release selects, a drag carries
        if (hit.cable >= 0 && hit.cable < g.size()) return { PatchOutcome::selected, ConnectError::None, g[hit.cable].from, g[hit.cable].to };
        return { PatchOutcome::deselected };
    }
    /** True while a cable is carried. `selFrom`, `selTo`: the selected cable, or -1. */
    bool drag (const Graph& g, float x, float y, bool shift, int selFrom, int selTo) noexcept
    {
        if (pending >= 0 && std::hypot (x - pressX, y - pressY) > kSlop)
        {
            int at = -1;
            for (int i = 0; i < g.size() && ! (shifted || shift); ++i)      // a plug's own cable; an input socket's: the selected one, else the last made (on top); an output socket's: none
                if (grab.to >= 0 ? g[i].from == grab.from && g[i].to == grab.to : g[i].to == pending) { at = i; if (grab.to >= 0 || (g[i].from == selFrom && g[i].to == selTo)) break; }
            mode = at >= 0 ? Mode::move : Mode::fresh;
            cable = at >= 0 ? g[at] : Connection {};
            fixed = at >= 0 ? (pending == cable.to ? cable.from : cable.to) : pending;
            pending = -1;
        }
        see (shift);
        return carrying();
    }
    PatchOutcome up (Graph& g, PatchHit hit, bool shift, int selFrom, int selTo) noexcept
    {
        see (shift);
        shift = std::exchange (shifted, false);
        if (const int port = std::exchange (pending, -1); port >= 0)      // a click on a socket or a plug
        {
            if (grab.to >= 0 && g.contains (grab.from, grab.to)) return { PatchOutcome::selected, ConnectError::None, grab.from, grab.to };
            int at[Graph::kMaxConnections], n = 0, chosen = -1;
            for (int i = 0; i < g.size(); ++i)
                if (g[i].from == port || g[i].to == port) { if (g[i].from == selFrom && g[i].to == selTo) chosen = n; at[n++] = i; }
            if (n == 0) return {};
            const auto& c = g[at[chosen < 0 ? n - 1 : (chosen + n - 1) % n]];
            return { PatchOutcome::selected, ConnectError::None, c.from, c.to };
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
        return o;
    }
    PatchOutcome doubleClick (Graph& g, PatchHit hit) noexcept
    {
        pending = -1;
        shifted = false;
        mode = Mode::idle;
        if (hit.socket >= 0 || hit.cable < 0 || hit.cable >= g.size()) return {};
        const auto c = g[hit.cable];
        g.disconnect (c.from, c.to);
        return { PatchOutcome::removed, ConnectError::None, c.from, c.to };
    }
    PatchOutcome cancel() noexcept
    {
        const bool any = pending >= 0 || mode != Mode::idle;
        pending = -1;
        shifted = false;
        mode = Mode::idle;
        return { any ? PatchOutcome::cancelled : PatchOutcome::nothing };
    }
    bool carrying() const noexcept { return mode != Mode::idle; }
    /** The end that stays where it is while a cable is carried: a port, or -1 */
    int anchor() const noexcept { return carrying() ? fixed : -1; }
    /** Whether `c` is the cable carried (the field draws it faint: it is still in the patch) */
    bool lifted (const Connection& c) const noexcept { return mode == Mode::move && c.from == cable.from && c.to == cable.to; }
    /** What a release on `socket` would say: None if it would make or move the cable, or put it back */
    ConnectError offer (const Graph& g, int socket, bool shift) const noexcept
    {
        PatchGestures then = *this;
        then.see (shift);      // as the release would see it
        if (! then.carrying() || socket == then.home()) return ConnectError::None;
        Graph trial;
        int from, to;
        return then.plan (g, socket, then.shifted, trial, from, to);
    }

private:
    enum class Mode { idle, fresh, move };
    /** The socket the loose end left: a carried cable's own, or a new cable's start */
    int home() const noexcept { return mode == Mode::move ? (fixed == cable.from ? cable.to : cable.from) : fixed; }
    /** Shift seen: from now on the gesture is Shift's. A cable carried is left where it is, and a new one starts from its socket */
    void see (bool shift) noexcept
    {
        shifted = shifted || shift;
        if (shifted && mode == Mode::move) { fixed = home(); cable = Connection {}; mode = Mode::fresh; }
    }
    /** The patch as a release on `target` would leave it, and Graph::check's verdict on it */
    ConnectError plan (const Graph& g, int target, bool shift, Graph& out, int& from, int& to) const noexcept
    {
        const bool seeksInput = fixed < kFirstInput;      // the fixed end is an output
        from = seeksInput ? fixed : target;
        to = seeksInput ? target : fixed;
        out = g;
        if (mode == Mode::move) out.disconnect (cable.from, cable.to);
        if (seeksInput && to >= kFirstInput && to < kNumPorts && ! (shift && ports[to].maxConnections > 1))      // Shift adds where an input takes several (D2)
            for (int in; (in = out.cableInto (to)) >= 0;) out.disconnect (in, to);      // the input is taken: replaced
        return out.connect (from, to, cable.depth);
    }

    Mode mode = Mode::idle;
    Connection cable;      // the cable carried (move), or a new one's depth
    Connection grab;       // the cable whose plug was pressed, or none (to -1)
    int pending = -1, fixed = -1;
    bool shifted = false;      // Shift seen since the press
    float pressX = 0.0f, pressY = 0.0f;
};

}      // namespace wildband

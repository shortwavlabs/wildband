// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// The demo patches (docs/p2/ROUTING.md, section 7), read from tests/fixtures/patches/DP-<n>.patch: lines of key=value,
// `#` for comments. `cables` lists the patch's cables (from|to;...), added to the default patch, and its disconnected
// normals (off|input, A42); `mixer.*`, `loop.voice`, `korupt` and `korupt.voice` are the plug-in state's own names.
// Anything not named is at its default. A patch that heard KORUPT only through cables names it on and out of the voice
// (A42, S1: off, it is a bypass). They are written as Stage 1 read them (`legacy`); since Stage 2 they play as migrated
// (`state`, A51).
#pragma once
#include "../src/Engine.h"
#include <fstream>
#include <map>
#include <string>

namespace wildband
{
/** DP-1 to DP-14 (DP-11 to 14: A32). */
inline constexpr int kNumDemoPatches = 14;

struct DemoPatch
{
    std::string name;      // "DP-1" ...
    Legacy legacy;         // as an older build read it
    PatchState state;      // what it means now (EXPLICIT-PATCHING.md, section 5)
    std::array<float, kNumMixerParams> mx = mixerDefaults();
    int korupt = 0;
    std::map<std::string, std::string> values;      // every key as written, for the shells' states
    bool ok = false;
};

inline DemoPatch loadDemoPatch (const std::string& dir, int n)
{
    DemoPatch d;
    d.name = "DP-" + std::to_string (n);
    std::ifstream in (dir + "/" + d.name + ".patch");
    if (! in) return d;
    for (std::string line; std::getline (in, line);)
    {
        if (line.empty() || line[0] == '#') continue;
        const size_t eq = line.find ('=');
        if (eq == std::string::npos) return d;
        d.values[line.substr (0, eq)] = line.substr (eq + 1);
    }
    d.legacy.cables = legacyDefault();
    const Graph cables = loadPatch (d.values["cables"]);
    int expected = 0;
    for (const auto& c : d.values["cables"]) expected += c == '|';
    for (size_t at = d.values["cables"].find ("off|"); at != std::string::npos; at = d.values["cables"].find ("off|", at + 1)) --expected;
    for (int i = 0; i < cables.size(); ++i) d.legacy.cables.connect (cables[i].from, cables[i].to, cables[i].depth);
    d.legacy.normalsOff = legacyNormalsOff (d.values["cables"]);
    for (int i = 0; i < kNumMixerParams; ++i)
        if (const auto v = d.values.find (mixerParamIds[i]); v != d.values.end()) d.mx[(size_t) i] = std::stof (v->second);
    if (const auto v = d.values.find ("loop.voice"); v != d.values.end()) d.legacy.loopVoice = v->second == "0" ? 0 : 1;
    if (const auto v = d.values.find ("korupt"); v != d.values.end()) d.korupt = v->second == "1" ? 1 : 0;
    if (const auto v = d.values.find ("korupt.voice"); v != d.values.end()) d.legacy.koruptVoice = v->second == "0" ? 0 : 1;
    d.state = migrate (d.legacy);
    d.ok = cables.size() == expected && d.legacy.cables.size() == legacyDefault().size() + expected && d.state.dropped == 0;      // every cable taken
    return d;
}

/** RT-15 (docs/p2/ROUTING.md): what a render of a demo patch shows: sound at the output (`peak`), and each mixer channel's
    meter (`seen`, once LOOP plays) above -60 dBFS where the channel has a source and is not muted, exactly nothing where it
    is empty or muted. `why` says what was seen */
inline bool playsAsPatched (const DemoPatch& d, float peak, const float* seen, std::string& why)
{
    const auto plan = RoutingPlan::fromGraph (d.state.graph);
    bool ok = d.ok && std::isfinite (peak) && peak > 1.0e-3f;
    why = d.name + ": peak " + std::to_string (peak) + ", meters";
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        const int i = kMixerIn1 + ch - kFirstInput;
        const bool has = plan.source[i][0] >= 0;
        const bool on = has && d.mx[(size_t) (kMixMute1 + ch)] < 0.5f;
        ok = ok && (on ? seen[ch] > 1.0e-3f : seen[ch] == 0.0f);
        why += " " + std::to_string (seen[ch]);
    }
    return ok;
}

/** PU-08 and RT-42 (docs/p2/ROUTING.md, section 16.5, A52): a patch as large as the graph takes, the first 64 cables it
    accepts with inputs and outputs in the registry's order, `skip`'s inputs left empty. Each control cable has its own
    depth, off any grid, or on the 4-decimal grid an older form's text keeps (`grid`) */
inline Graph fullGraph (bool grid, Mask skip = 0)
{
    Graph g;
    for (int in = kFirstInput; in < kNumPorts; ++in)
        for (int out = 0; out < kFirstInput && ! inMask (skip, in - kFirstInput); ++out)
        {
            const float d = (g.size() % 2 != 0 ? -1.0f : 1.0f) * (0.1234567f + 0.0123457f * (float) g.size());
            if (g.size() < Graph::kMaxConnections) g.connect (out, in, grid ? std::round (d * 1.0e4f) / 1.0e4f : d);
        }
    return g;
}
} // namespace wildband

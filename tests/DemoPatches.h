// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// The demo patches (docs/p2/ROUTING.md, section 7), read from tests/fixtures/patches/DP-<n>.patch: lines of key=value,
// `#` for comments. `cables` lists the patch's cables (from|to;...), added to the default patch; `mixer.*` and `loop.voice`
// are the plug-in state's own names. Anything not named is at its default.
#pragma once
#include "../src/Engine.h"
#include <fstream>
#include <map>
#include <string>

namespace wildband
{
struct DemoPatch
{
    std::string name;      // "DP-1" ...
    Graph graph;
    std::array<float, kNumMixerParams> mx = mixerDefaults();
    int loopVoice = 1;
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
    d.graph = Graph::defaultPatch();
    const Graph cables = loadPatch (d.values["cables"]);
    int expected = 0;
    for (const auto& c : d.values["cables"]) expected += c == '|';
    for (int i = 0; i < cables.size(); ++i) d.graph.connect (cables[i].from, cables[i].to, cables[i].depth);
    for (int i = 0; i < kNumMixerParams; ++i)
        if (const auto v = d.values.find (mixerParamIds[i]); v != d.values.end()) d.mx[(size_t) i] = std::stof (v->second);
    if (const auto v = d.values.find ("loop.voice"); v != d.values.end()) d.loopVoice = v->second == "0" ? 0 : 1;
    d.ok = cables.size() == expected && d.graph.size() == Graph::defaultPatch().size() + expected;      // every cable taken
    return d;
}
} // namespace wildband

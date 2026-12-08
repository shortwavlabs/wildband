// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// The settings of before Stage 2, for the suites written with them: DISSOLVE's place (0 nowhere, 1 instead of the
// resonator, 2 before it, 3 after it, 4 half and half; anything else nowhere, as it was) and ROOM's switch (1 on, anything
// else off), on the default patch of before or on other cables. Played by migration, the production code (A51, section 16.2:
// "a setup restated by migration keeps its assertion")
#pragma once
#include "../src/Engine.h"
#include <array>

namespace wildband
{
inline void legacy (Controls& c, int dissolve, int space, const Graph& cables)
{
    apply (migrate ({ .cables = cables, .dissolve = dissolve >= 0 && dissolve < 5 ? dissolve : 0, .space = space == 1 ? 1 : 0 }), c);
}
inline void legacy (Controls& c, int dissolve, int space = 0)
{
    static const auto states = [] {
        std::array<std::array<PatchState, 2>, 5> s {};
        for (int d = 0; d < 5; ++d) for (int r = 0; r < 2; ++r) s[(size_t) d][(size_t) r] = legacyInstrument (d, r);
        return s;
    }();
    apply (states[(size_t) (dissolve >= 0 && dissolve < 5 ? dissolve : 0)][space == 1 ? 1u : 0u], c);
}
} // namespace wildband

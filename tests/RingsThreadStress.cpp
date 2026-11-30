// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// ThreadSanitizer: two Rings engines at once, with model switches and resets (RP-06). Not part of the build; from the root:
//   E=build/_deps/eurorack-src; clang++ -std=c++20 -O1 -g -w -DTEST -fsanitize=thread -Ithird_party/overrides -I$E tests/RingsThreadStress.cpp \
//     $E/rings/dsp/*.cc $E/rings/resources.cc $E/stmlib/dsp/units.cc third_party/overrides/stmlib/utils/random.cc -o /tmp/rings_stress && /tmp/rings_stress
// Control: RingsVoice.h from before R2 with -I$E alone and $E/stmlib/utils/random.cc (upstream's shared word) must report races.
#include "../src/RingsVoice.h"
#include <cstdio>
#include <thread>
int main()
{
    auto run = [] (unsigned seed) { wildband::RingsVoice v; v.prepare (48000.0); wildband::RingsVoice::Params p; p.structure = 0.95f; p.damping = 0.7f; float acc = 0;
        for (int i = 0; i < 48000 * 6; ++i) { p.model = (i / 9000 + (int) seed) % 3; if (i % 70001 == 0) v.reset(); seed = seed * 1664525u + 1013904223u; float l, r; v.process (0.2f * (float) (int) seed / 2147483648.0f, l, r, p); acc += l + r; } return acc; };
    float a = 0, b = 0;
    std::thread t1 ([&] { a = run (1); }), t2 ([&] { b = run (2); });
    t1.join(); t2.join();
    std::printf ("done %.3f %.3f\n", (double) a, (double) b);
}

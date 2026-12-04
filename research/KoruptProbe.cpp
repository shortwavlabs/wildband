// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// Korupt source audit (docs/p1/KORUPT.md, evidence docs/p1/evidence/korupt-original-probe.md): the ORIGINAL Korupt,
// compiled in place from its own repository with the VCV Rack SDK's headers, driven the way its module (Korupt.cpp)
// drives it: input / 5 V, clamped to +/-1.5, Rack's SchmittTrigger at -0.18/+0.18, default parameters but RATE and mode.
// One second of silence, then three seconds of a sine at half Rack full scale. Prints one markdown row.
// None of Tapestry's or Rack's code is in this repository; this file is not part of any build target.
//
//   c++ -std=c++17 -O2 -ffp-contract=off -fno-access-control -I"$TAPESTRY_DIR/src" \
//       -isystem "$RACK_SDK_DIR/include" -isystem "$RACK_SDK_DIR/dep/include" research/KoruptProbe.cpp -o korupt_probe
//   korupt_probe <rate> <sine Hz> <RATE 0..1> <vibrato 0|1>
#include "dsp/korupt-dsp.h"
#include <dsp/digital.hpp>
#include <cstdio>
#include <cstdlib>
#include <cmath>
using namespace ShortwavDSP;
int main (int argc, char** argv) {
    const float fs = atof (argv[1]), f0 = atof (argv[2]), rate = atof (argv[3]); const bool vib = atoi (argv[4]);
    KoruptInputStage st; KoruptDSP d; rack::dsp::SchmittTrigger tr;
    st.setSampleRate (fs); d.setSampleRate (fs); st.reset(); d.reset(); tr.reset();
    KoruptParams p; p.rate = rate; p.vibratoMode = vib;
    double vmin = 1e9, vmax = 0, capmin = 9, capmax = -9, lockMax = 0, lockSum = 0, envSil = 0, trackSil = 0, rmsSil = 0; int nLock = 0, nSil = 0;
    const int n = (int) (fs * 4);
    for (int i = 0; i < n; ++i) {
        const float vin = i < (int) fs ? 0.f : 2.5f * (float) std::sin (2 * M_PI * f0 * (i - (int) fs) / fs);
        const auto c = st.process (rack::math::clamp (vin / 5.f, -1.5f, 1.5f));
        const auto ev = tr.processEvent (c.comparator, -0.18f, 0.18f);
        const auto r = d.process (c.audio, ev == rack::dsp::SchmittTrigger::TRIGGERED, tr.isHigh(), p);
        if (i > (int) (fs * 0.5) && i < (int) fs) { envSil = std::max (envSil, (double) c.envelope); trackSil += r.tracking; rmsSil += r.mixed * r.mixed; ++nSil; }
        if (i >= (int) (fs * 2)) { vmin = std::min (vmin, (double) d.vcoFrequency_); vmax = std::max (vmax, (double) d.vcoFrequency_);
            capmin = std::min (capmin, (double) d.loopCapacitor_); capmax = std::max (capmax, (double) d.loopCapacitor_); lockMax = std::max (lockMax, (double) r.lock); lockSum += r.lock; ++nLock; }
    }
    std::printf ("| %.1f kHz | %s | %.2f | %.0f Hz | %.1f to %.1f Hz | %.4f to %.4f | %.3f | %.3f | %.3f | %.2f | %.1f dBFS |\n", fs / 1000, vib ? "vibrato" : "glide", rate, f0,
        vmin, vmax, capmin, capmax, lockSum / nLock, lockMax, envSil, trackSil / nSil, 10 * std::log10 (rmsSil / nSil + 1e-30));
}

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// LOOP source audit (docs/p1/LOOP.md, evidence docs/p1/evidence/loop-original-probe.md): Tapestry's DSP as written
// (`src/dsp/tapestry-dsp.h` at 48517c8), compiled in place from its own repository, driven per sample the way its
// module (Tapestry.cpp, process()) drives it: overdub off, clock disconnected, PLAY normalled high, then the knobs
// (Mix, Grain Size, Density, Scan, Select at 0 with one splice, Speed), the CV inputs at 0, then process(). REC is its
// button: clearAndStartRecording (false, playhead) to start, stopRecordingRequest (false) to stop. Input is the
// normalized signal (the module divides its volts by 5). None of Tapestry's code is in this repository; this file is
// not part of any build target. Prints markdown.
//
//   c++ -std=c++17 -O2 -ffp-contract=off -I"$TAPESTRY_DIR/src" research/LoopProbe.cpp -o loop_probe
//   loop_probe
#include "dsp/tapestry-dsp.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <algorithm>
#include <vector>

using namespace ShortwavDSP;

namespace
{
constexpr double kTwoPi = 6.283185307179586;

struct Knobs { float mix = 1.0f, size = 0.0f, density = 0.3f, scan = 0.0f, speed = 0.5f; };      // the module's defaults

struct Module
{
    std::unique_ptr<TapestryDSP> dsp = std::make_unique<TapestryDSP>();
    explicit Module (float fs) { dsp->setSampleRate (fs); }
    void rec()      // the REC button's press, as processButtons does it
    {
        if (dsp->isRecording()) dsp->stopRecordingRequest (false);
        else dsp->clearAndStartRecording (false, (size_t) dsp->getGrainEngine().getPlayheadPosition());
    }
    TapestryDSP::ProcessResult step (float in, const Knobs& k)
    {
        auto& d = *dsp;
        d.setOverdubMode (false);
        d.onClockDisconnected();
        d.onPlayGate (true);
        d.setSos (k.mix); d.setGeneSize (k.size); d.setMorph (k.density); d.setSlide (k.scan);
        d.setOrganize (0.0f);
        d.setVariSpeed (k.speed);
        d.setSosCv (0.0f); d.setGeneSizeCv (0.0f, 0.0f); d.setVariSpeedCv (0.0f, 0.0f); d.setMorphCv (0.0f); d.setSlideCv (0.0f, 0.0f); d.setOrganizeCv (0.0f);
        return d.process (in, in);
    }
};

/** Captures `seconds` of `src` (frame index -> sample), then plays `playSeconds` with `k`; returns the left output while playing. */
template <typename Src>
std::vector<float> captureThenPlay (float fs, Src src, double seconds, double playSeconds, const Knobs& k, Module* reuse = nullptr)
{
    std::unique_ptr<Module> own;
    Module& m = reuse != nullptr ? *reuse : *(own = std::make_unique<Module> (fs));
    const int nCap = (int) std::lround (seconds * fs), nPlay = (int) std::lround (playSeconds * fs);
    m.rec();
    for (int i = 0; i < nCap; ++i) m.step (src (i), k);
    m.rec();
    std::vector<float> out ((size_t) nPlay);
    for (int i = 0; i < nPlay; ++i) out[(size_t) i] = m.step (0.0f, k).audioOutL;
    return out;
}

double rms (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return b > a ? std::sqrt (s / (double) (b - a)) : 0.0; }
double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }

/** Median rising-zero-crossing frequency over [a, b). */
double freq (const std::vector<float>& v, size_t a, size_t b, float fs)
{
    std::vector<double> periods; double last = -1;
    for (size_t i = a + 1; i < b; ++i)
        if (v[i - 1] <= 0.0f && v[i] > 0.0f)
        {
            const double t = (double) (i - 1) + v[i - 1] / (double) (v[i - 1] - v[i]);
            if (last >= 0) periods.push_back (t - last);
            last = t;
        }
    if (periods.size() < 3) return 0.0;
    std::sort (periods.begin(), periods.end());
    return fs / periods[periods.size() / 2];
}

/** The 10 ms RMS envelope over [a, b): its lowest and highest window, against the highest, and the share of windows 40 dB below it. */
void envelope (const std::vector<float>& v, size_t a, size_t b, float fs, double& lowDb, double& gapShare)
{
    const size_t w = (size_t) (0.01 * fs);
    std::vector<double> e;
    for (size_t i = a; i + w <= b; i += w) e.push_back (rms (v, i, i + w));
    double hi = 0; for (double x : e) hi = std::max (hi, x);
    double lo = hi; size_t gaps = 0; for (double x : e) { lo = std::min (lo, x); if (x < hi * 0.01) ++gaps; }
    lowDb = db (lo / std::max (hi, 1e-12)); gapShare = e.empty() ? 0 : (double) gaps / (double) e.size();
}
} // namespace

int main()
{
    std::printf ("Tapestry's DSP as written (vcv-tapestry 48517c8, tapestry-dsp.h), driven as its module drives it.\n\n");

    // ---- 1. Pitch against the sample rate: a 1 kHz sine at 0.5, 1 s captured, then played at Speed 1.0 (full forward)
    std::printf ("## 1. Pitch against the sample rate (1 kHz captured; Speed 1.0, every other knob at its default)\n\n");
    std::printf ("| rate | playback frequency | ratio to the captured 1 kHz |\n|---|---|---|\n");
    for (float fs : { 44100.0f, 48000.0f, 96000.0f, 192000.0f })
    {
        Knobs k; k.speed = 1.0f;
        const auto out = captureThenPlay (fs, [fs] (int i) { return 0.5f * (float) std::sin (kTwoPi * 1000.0 * i / fs); }, 1.0, 1.0, k);
        const double f = freq (out, (size_t) (0.1 * fs), out.size(), fs);
        std::printf ("| %.1f kHz | %.1f Hz | %.4f |\n", fs / 1000.0f, f, f / 1000.0);
    }

    // ---- 2. The speed law at 48 kHz, and the default
    std::printf ("\n## 2. Speed against its knob, 48 kHz (1 kHz captured, 1 s; Density at its default)\n\n");
    std::printf ("| Speed knob | output RMS (dBFS) | frequency | ratio |\n|---|---|---|---|\n");
    for (float s : { 0.0f, 0.1f, 0.25f, 0.45f, 0.49f, 0.5f, 0.511f, 0.55f, 0.75f, 1.0f })
    {
        Knobs k; k.speed = s;
        const float fs = 48000.0f;
        const auto out = captureThenPlay (fs, [fs] (int i) { return 0.5f * (float) std::sin (kTwoPi * 1000.0 * i / fs); }, 1.0, 2.0, k);
        const double f = freq (out, (size_t) (0.1 * fs), out.size(), fs);
        std::printf ("| %.3f%s | %.1f | %.1f Hz | %.4f |\n", s, s == 0.5f ? " (default)" : "", db (rms (out, 0, out.size())), f, f / 1000.0);
    }

    // ---- 3. Density: the envelope of a captured DC (0.5, 1 s) at Speed 1.0, and how far a captured sine is from the plain loop
    std::printf ("\n## 3. Density at Speed 1.0, 48 kHz, Grain Size at its default (the whole splice)\n\n");
    std::printf ("Envelope: a captured constant 0.5. Lowest 10 ms window against the highest, and the share 40 dB below it, over 4 s of play.\n");
    std::printf ("A plain loop of a constant is a constant: any dip is the grains' windows, any gap their spacing.\n\n");
    std::printf ("| Density | voices | overlap | envelope low | gaps | output RMS, DC (dBFS) |\n|---|---|---|---|---|---|\n");
    for (float m : { 0.0f, 0.1f, 0.2f, 0.3f, 0.35f, 0.4f, 0.45f, 0.49f, 0.5f, 0.6f, 0.8f, 1.0f })
    {
        Knobs k; k.speed = 1.0f; k.density = m;
        const float fs = 48000.0f;
        const auto out = captureThenPlay (fs, [] (int) { return 0.5f; }, 1.0, 4.0, k);
        double lo, gaps; envelope (out, 0, out.size(), fs, lo, gaps);
        const MorphState ms = TapestryUtil::calculateMorphState (m);
        std::printf ("| %.2f%s | %d | %.2f | %.1f dB | %.0f %% | %.1f |\n", m, m == 0.3f ? " (default)" : "", ms.activeVoices, ms.overlap, lo, 100.0 * gaps, db (rms (out, 0, out.size())));
    }

    // ---- 3b. What the grains read: a captured 1 s of silence with one 5 ms burst at 0.25 s. A plain loop at the playback's
    // speed gives one burst per pass; each further burst per pass is another voice reading elsewhere in the splice
    std::printf ("\n## 3b. Bursts heard per pass: 1 s captured, silent but for a 5 ms burst at 0.25 s; Speed 0.511 (x1.0154), 48 kHz, 6 s of play\n\n");
    std::printf ("| Density | bursts per pass | their levels against the captured burst (dB) |\n|---|---|---|\n");
    for (float m : { 0.3f, 0.35f, 0.45f, 0.49f, 0.6f, 1.0f })
    {
        Knobs k; k.speed = 0.511f; k.density = m;
        const float fs = 48000.0f;
        const auto out = captureThenPlay (fs, [fs] (int i) { const double t = i / (double) fs; return t >= 0.25 && t < 0.255 ? 0.5f * (float) std::sin (kTwoPi * 2000.0 * t) : 0.0f; }, 1.0, 6.0, k);
        // bursts: 5 ms windows whose peak passes -40 dB of the captured burst, merged when adjacent; counted over the last 3 passes
        const double pass = fs / 1.0154, start = out.size() - 3.0 * pass;
        int count = 0; bool in = false; double peak = 0; std::string levels;
        for (size_t i = (size_t) start; i < out.size(); ++i)
        {
            const double a = std::fabs (out[i]);
            if (a > 0.005) { if (! in) { in = true; peak = 0; } peak = std::max (peak, a); }
            else if (in && i > 0 && std::fabs (out[i - 1]) <= 0.005 && i + 48 < out.size() && std::fabs (out[i + 48]) <= 0.005)
            {
                // the burst ends once 1 ms passes below the threshold
                bool quiet = true; for (size_t j = i; j < i + 48; ++j) quiet = quiet && std::fabs (out[j]) <= 0.005;
                if (quiet) { in = false; ++count; if (count <= 4) { char b[16]; std::snprintf (b, sizeof b, "%s%.1f", levels.empty() ? "" : ", ", db (peak / 0.5)); levels += b; } }
            }
        }
        std::printf ("| %.2f%s | %.1f | %s |\n", m, m == 0.3f ? " (default)" : "", count / 3.0, levels.c_str());
    }

    // ---- 4. Playback during capture (Mix at 1: only playback is heard)
    std::printf ("\n## 4. What is heard while capturing (48 kHz, 1 kHz at 0.5, Speed 1.0, Mix 1.0)\n\n");
    {
        const float fs = 48000.0f; Module m (fs); Knobs k; k.speed = 1.0f;
        m.rec();
        std::vector<float> out (48000);
        for (int i = 0; i < 48000; ++i) out[(size_t) i] = m.step (0.5f * (float) std::sin (kTwoPi * 1000.0 * i / fs), k).audioOutL;
        std::printf ("During a 1 s capture: output RMS %.1f dBFS (the input is %.1f dBFS); the playhead plays the splice as it grows.\n", db (rms (out, 0, out.size())), db (0.5 / std::sqrt (2.0)));
    }

    // ---- 5. A new capture does not reset the grain engine: the same second capture after a first, against a fresh instance
    std::printf ("\n## 5. A second capture on one instance against the same capture on a fresh one (48 kHz, Speed 1.0)\n\n");
    {
        const float fs = 48000.0f; Knobs k; k.speed = 1.0f;
        auto sineA = [fs] (int i) { return 0.5f * (float) std::sin (kTwoPi * 300.0 * i / fs); };
        auto sineB = [fs] (int i) { return 0.5f * (float) std::sin (kTwoPi * 700.0 * i / fs); };
        Module m (fs);
        captureThenPlay (fs, sineA, 0.75, 0.6, k, &m);
        const auto second = captureThenPlay (fs, sineB, 1.0, 2.0, k, &m);
        const auto fresh = captureThenPlay (fs, sineB, 1.0, 2.0, k);
        double maxDiff = 0; for (size_t i = 0; i < second.size(); ++i) maxDiff = std::max (maxDiff, (double) std::fabs (second[i] - fresh[i]));
        std::printf ("Largest difference over 2 s of play: %.3g (%s).\n", maxDiff, maxDiff == 0.0 ? "identical: nothing carried over" : "the first capture's grain state carries over");
    }

    // ---- 6. Memory
    std::printf ("\n## 6. Memory\n\nOne TapestryDSP: %zu frames x 2 channels x 4 bytes = %.1f MB, allocated and zeroed by its constructor; clear() zeroes all of it again.\n",
                 TapestryBuffer::kMaxFrames, TapestryBuffer::kMaxFrames * 2.0 * 4.0 / 1.0e6);
    return 0;
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Stephane P. Pericat
//
// LOOP LQ-01 (docs/p1/LOOP.md): the port, corrections off, against the ORIGINAL, sample for sample, by value. The original
// (Tapestry's DSP, src/dsp/tapestry-dsp.h at 48517c8) is compiled in place from its own repository (CMake -DTAPESTRY_DIR),
// in this same binary and with the same flags (-ffp-contract=off; the port turns contraction off itself). Nothing of it is
// in this repository. ctest: wildband_loop_reference, only when TAPESTRY_DIR is given.
// The original is driven as its module drives it (Tapestry.cpp, process()): overdub off, clock disconnected, PLAY high,
// Mix 1, the knobs, Select 0, the CV inputs at 0, then process(); REC, SPLICE and SHIFT as its buttons. The comparison is
// by value (float ==): the original outputs in * 0 + playback, so a zero's sign may differ. Inputs are finite.
#include "dsp/tapestry-dsp.h"      // the original, from TAPESTRY_DIR
#include "../src/Loop.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace orig = ShortwavDSP;

namespace
{
int checks = 0, failures = 0;
unsigned long long compared = 0, sounding = 0;      // samples compared, and of those where the output is not 0
void check (bool ok, const std::string& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.c_str()); std::fflush (stdout); }

struct Knobs { float speed = 0.5f, size = 0.0f, density = 0.3f, scan = 0.0f; };      // the module's defaults

struct Original
{
    std::unique_ptr<orig::TapestryDSP> d = std::make_unique<orig::TapestryDSP>();
    explicit Original (float fs) { d->setSampleRate (fs); }
    size_t playhead() const { return (size_t) d->getGrainEngine().getPlayheadPosition(); }
    void rec()      // the REC button
    {
        if (d->isRecording()) d->stopRecordingRequest (false);
        else d->clearAndStartRecording (false, playhead());
    }
    void mark() { d->onSpliceTrigger (playhead()); }      // the SPLICE button
    void markAt (size_t frame) { d->onSpliceTrigger (frame); }
    void next() { d->onShiftTrigger(); }                  // the SHIFT button
    void step (float l, float r, const Knobs& k, bool overdub, float& ol, float& orr)
    {
        d->setOverdubMode (overdub);      // the OVERDUB switch, read first each sample as the module does
        d->onClockDisconnected();
        d->onPlayGate (true);
        d->setSos (1.0f); d->setGeneSize (k.size); d->setMorph (k.density); d->setSlide (k.scan);
        d->setOrganize (0.0f);      // Select 0: 0 / (splices - 1), or 0 with one splice or none
        d->setVariSpeed (k.speed);
        d->setSosCv (0.0f); d->setGeneSizeCv (0.0f, 0.0f); d->setVariSpeedCv (0.0f, 0.0f); d->setMorphCv (0.0f); d->setSlideCv (0.0f, 0.0f); d->setOrganizeCv (0.0f);
        const auto res = d->process (l, r);
        ol = res.audioOutL; orr = res.audioOutR;
    }
};

struct Port
{
    std::unique_ptr<loop::Loop> p = std::make_unique<loop::Loop>();      // corrections off: as written
    explicit Port (double fs) { p->prepare (fs); }
    void rec() { p->capture(); }
    void mark() { p->mark(); }
    void markAt (size_t frame) { p->markAt (frame); }
    void next() { p->next(); }
    void step (float l, float r, const Knobs& k, bool overdub, float& ol, float& orr)
    {
        p->setOverdub (overdub);
        p->setSpeed (k.speed); p->setSize (k.size); p->setDensity (k.density); p->setScan (k.scan);
        p->process (l, r, ol, orr);
    }
};

using Source = std::function<void (size_t, float&, float&)>;
enum Act { kRec, kMark, kMarkAt, kNext, kKnobs, kOverdub };      // kOverdub: the switch, on where frame is not 0
struct Event { size_t at; Act act; size_t frame = 0; Knobs k {}; };

/** Runs both for `samples`, the events applied before the sample they name. Returns the first sample that differs, or -1. */
long run (double fs, const Source& src, std::vector<Event> events, size_t samples, Knobs k, std::string& detail)
{
    Original o ((float) fs);
    Port p (fs);
    size_t e = 0;
    bool overdub = false;
    std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.at < b.at; });
    for (size_t n = 0; n < samples; ++n)
    {
        for (; e < events.size() && events[e].at == n; ++e)
        {
            const Event& ev = events[e];
            if (ev.act == kRec) { o.rec(); p.rec(); }
            else if (ev.act == kMark) { o.mark(); p.mark(); }
            else if (ev.act == kMarkAt) { o.markAt (ev.frame); p.markAt (ev.frame); }
            else if (ev.act == kNext) { o.next(); p.next(); }
            else if (ev.act == kOverdub) overdub = ev.frame != 0;
            else k = ev.k;
        }
        float l, r, ol, orr, pl, pr;
        src (n, l, r);
        o.step (l, r, k, overdub, ol, orr);
        p.step (l, r, k, overdub, pl, pr);
        ++compared;
        sounding += ol != 0.0f || orr != 0.0f;
        if (! (ol == pl && orr == pr))
        {
            char b[256];
            std::snprintf (b, sizeof b, "at sample %zu: original %.9g %.9g, port %.9g %.9g", n, (double) ol, (double) orr, (double) pl, (double) pr);
            detail = b;
            return (long) n;
        }
    }
    return -1;
}

constexpr double kTwoPi = 6.283185307179586;
Source sine (double fs) { return [fs] (size_t n, float& l, float& r) { l = (float) (0.5 * std::sin (kTwoPi * 440.0 * (double) n / fs)); r = (float) (0.4 * std::sin (kTwoPi * 660.0 * (double) n / fs + 0.3)); }; }
Source noise (uint32_t seed)
{
    auto v = std::make_shared<std::vector<float>>();
    std::mt19937 g (seed);
    std::uniform_real_distribution<float> u (-0.7f, 0.7f);
    v->resize (2 * 9 * 192000);
    for (auto& x : *v) x = u (g);
    return [v] (size_t n, float& l, float& r) { l = (*v)[(2 * n) % v->size()]; r = (*v)[(2 * n + 1) % v->size()]; };
}
Source burst (double fs) { return [fs] (size_t n, float& l, float& r) { const double t = std::fmod ((double) n / fs, 0.3); l = t < 0.005 ? (float) (0.8 * std::sin (kTwoPi * 1000.0 * t)) : 0.0f; r = -0.5f * l; }; }

struct Tally { int runs = 0, differ = 0; std::string first; };
void tally (Tally& t, long at, const std::string& what, const std::string& detail)
{
    ++t.runs;
    if (at >= 0) { ++t.differ; if (t.first.empty()) t.first = what + ": " + detail; }
}
void report (const Tally& t, const std::string& what)
{
    check (t.differ == 0, what + ": " + std::to_string (t.differ) + " of " + std::to_string (t.runs) + " runs differ" + (t.first.empty() ? "" : " (first: " + t.first + ")"));
}
size_t at (double fs, double seconds) { return (size_t) std::llround (seconds * fs); }
} // namespace

int main()
{
    std::printf ("LOOP LQ-01: the port, corrections off, against Tapestry's DSP as written (48517c8), by value\n");
    const double rates[] = { 44100.0, 48000.0, 96000.0, 192000.0 };

    // (1) capture lengths, then play, at the defaults and at two other settings
    {
        Tally t;
        const double lengths[] = { -1.0, 0.010, 0.25, 1.0, 3.0 };      // -1: one frame
        const Knobs settings[] = { Knobs { 1.0f, 0.0f, 0.3f, 0.0f }, Knobs { 0.75f, 0.4f, 0.6f, 0.3f }, Knobs { 0.1f, 0.8f, 0.05f, 0.9f } };
        for (double fs : rates)
            for (double len : lengths)
                for (const Knobs& k : settings)
                {
                    // A 1-frame capture plays 50 ms, not 1.5 s: in the gap mode (Density below 0.15) the original's wraps cost
                    // about 16 n^2 loop steps over n samples (F10), which at 192 kHz would take hours; the port's take none.
                    const size_t stop = len < 0 ? 1 : at (fs, len);
                    std::string d;
                    const long a = run (fs, sine (fs), { { 0, kRec }, { stop, kRec } }, stop + at (fs, len < 0 ? 0.05 : 1.5), k, d);
                    tally (t, a, std::to_string ((int) fs) + " Hz, " + std::to_string (stop) + " frames", d);
                }
        report (t, "LQ-01 (1) captures of 1 frame to 3 s, then play, 3 settings, 4 rates");
    }

    // (2) the knobs' grids: every Density band and its edges, the speed's dead zone and ends, Size and Scan
    {
        Tally t;
        const float speeds[] = { 0.0f, 0.1f, 0.25f, 0.45f, 0.489f, 0.49f, 0.491f, 0.5f, 0.509f, 0.51f, 0.511f, 0.75f, 1.0f };
        const float densities[] = { 0.0f, 0.1f, 0.149f, 0.15f, 0.3f, 0.349f, 0.35f, 0.49f, 0.5f, 0.6f, 0.699f, 0.7f, 0.8f, 1.0f };
        const float sizes[] = { 0.0f, 0.3f, 0.7f, 1.0f };
        const float scans[] = { 0.0f, 0.5f, 1.0f };
        for (double fs : rates)
        {
            const bool full = fs == 48000.0;
            for (float s : speeds)
                for (float d : densities)
                    for (float z : sizes)
                        for (float c : scans)
                        {
                            if (! full && ! ((z == 0.0f || z == 0.7f) && (c == 0.0f || c == 1.0f))) continue;
                            std::string why;
                            const size_t stop = at (fs, 0.4);
                            const long a = run (fs, noise (7), { { 0, kRec }, { stop, kRec } }, stop + at (fs, 0.8), Knobs { s, z, d, c }, why);
                            tally (t, a, std::to_string ((int) fs) + " Hz speed " + std::to_string (s) + " density " + std::to_string (d) + " size " + std::to_string (z) + " scan " + std::to_string (c), why);
                        }
        }
        report (t, "LQ-01 (2) Speed x Density x Size x Scan (the full grid at 48 kHz, Size and Scan at 2 values each elsewhere)");
    }

    // (3) MARK and NEXT during play, (4) knob changes during play
    {
        Tally t;
        const Knobs settings[] = { Knobs { 1.0f, 0.0f, 0.3f, 0.0f }, Knobs { 0.8f, 0.5f, 0.6f, 0.2f }, Knobs { 0.2f, 0.9f, 0.1f, 0.7f } };
        for (double fs : rates)
            for (const Knobs& k : settings)
            {
                const size_t stop = at (fs, 2.0);
                std::vector<Event> ev = { { 0, kRec }, { stop, kRec } };
                for (double s : { 0.4, 0.9, 1.3, 1.7 }) ev.push_back ({ stop + at (fs, s), kMark });
                for (double s : { 1.1, 2.0, 2.6 }) ev.push_back ({ stop + at (fs, s), kNext });
                std::string d;
                tally (t, run (fs, burst (fs), ev, stop + at (fs, 3.2), k, d), std::to_string ((int) fs) + " Hz MARK and NEXT", d);
                std::vector<Event> knobs = { { 0, kRec }, { stop, kRec } };
                for (int i = 0; i < 40; ++i)
                {
                    const float x = (float) i / 39.0f;
                    knobs.push_back ({ stop + at (fs, 0.05 * i), kKnobs, 0, Knobs { 1.0f - x, x * x, 0.5f + 0.5f * std::sin (6.0f * x), x } });
                }
                tally (t, run (fs, sine (fs), knobs, stop + at (fs, 2.5), k, d), std::to_string ((int) fs) + " Hz knobs moving", d);
            }
        report (t, "LQ-01 (3, 4) MARK and NEXT during play; the knobs moving during play");
    }

    // (5) a second capture on the same instance; (6) MARK one frame into a long capture and at its last frame (F10, S4)
    {
        Tally t;
        for (double fs : rates)
            for (const Knobs& k : { Knobs { 1.0f, 0.0f, 0.3f, 0.0f }, Knobs { 0.7f, 0.6f, 0.8f, 0.4f } })
            {
                std::string d;
                const size_t a1 = at (fs, 1.0), a2 = a1 + at (fs, 1.0), a3 = a2 + at (fs, 0.5);
                tally (t, run (fs, noise (11), { { 0, kRec }, { a1, kRec }, { a2, kRec }, { a3, kRec } }, a3 + at (fs, 1.0), k, d), std::to_string ((int) fs) + " Hz second capture", d);
                const size_t c = at (fs, 3.0);
                tally (t, run (fs, sine (fs), { { 0, kRec }, { c, kRec }, { c + at (fs, 0.7), kMarkAt, 1 } }, c + at (fs, 1.2), k, d), std::to_string ((int) fs) + " Hz MARK one frame in", d);
                tally (t, run (fs, sine (fs), { { 0, kRec }, { c, kRec }, { c + at (fs, 0.7), kMarkAt, c - 1 } }, c + at (fs, 1.2), k, d), std::to_string ((int) fs) + " Hz MARK at the last frame", d);
                const size_t l = at (fs, 6.0);
                tally (t, run (fs, noise (5), { { 0, kRec }, { l, kRec }, { l + at (fs, 0.5), kRec }, { l + at (fs, 0.6), kRec } }, l + at (fs, 1.2), k, d), std::to_string ((int) fs) + " Hz a short capture after a 6 s one", d);
            }
        report (t, "LQ-01 (5, 6) a second capture on one instance; MARK one frame in and at the last frame; a short capture after a long one");
    }

    // (7) a seeded fuzz of actions and knob values (each run within 8 s and 16 splices)
    {
        Tally t;
        std::mt19937 g (20261205u);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        for (int i = 0; i < 160; ++i)
        {
            const double fs = rates[i % 4];
            const size_t total = at (fs, 1.0 + 4.0 * u (g));
            std::vector<Event> ev;
            size_t n = 0;
            int marks = 0;
            bool recording = false;
            size_t started = 0;
            while (true)
            {
                n += 1 + (size_t) (u (g) * 0.4 * fs);
                if (n >= total) break;
                const float pick = u (g);
                if (pick < 0.25f)      // a capture lasts at least 10 ms here, for the same reason as in (1)
                {
                    if (recording && n < started + at (fs, 0.01)) continue;
                    ev.push_back ({ n, kRec });
                    recording = ! recording;
                    if (recording) { marks = 0; started = n; }
                }
                else if (pick < 0.45f && ! recording && marks < 15) { ev.push_back ({ n, kMark }); ++marks; }
                else if (pick < 0.6f) ev.push_back ({ n, kNext });
                else ev.push_back ({ n, kKnobs, 0, Knobs { u (g), u (g), u (g), u (g) } });
            }
            std::string d;
            const Source src = i % 3 == 0 ? sine (fs) : i % 3 == 1 ? noise (100u + (uint32_t) i) : burst (fs);
            tally (t, run (fs, src, ev, total, Knobs { u (g), u (g), u (g), u (g) }, d), "fuzz " + std::to_string (i), d);
        }
        report (t, "LQ-01 (7) a seeded fuzz of actions and knobs, 160 runs at the four rates");
    }

    // (8) OVERDUB (the port's LD12): layers over a loop from the playhead, across the splice's wrap, the switch moved during
    // a layer and during a first capture, MARK and NEXT around them; then a seeded fuzz with the switch among its actions
    {
        Tally t;
        for (double fs : rates)
            for (const Knobs& k : { Knobs { 1.0f, 0.0f, 0.3f, 0.0f }, Knobs { 0.75f, 0.4f, 0.6f, 0.3f }, Knobs { 0.3f, 0.0f, 0.3f, 0.0f } })
            {
                std::string d;
                const size_t c = at (fs, 0.5);
                auto after = [&] (double s) { return c + at (fs, s); };
                tally (t, run (fs, sine (fs), { { 0, kOverdub, 1 }, { 0, kRec }, { c, kRec } }, after (1.0), k, d), std::to_string ((int) fs) + " Hz a first capture with OVERDUB on", d);
                tally (t, run (fs, noise (21), { { 0, kRec }, { c, kRec }, { after (0.3), kOverdub, 1 }, { after (0.37), kRec }, { after (1.6), kRec } }, after (2.5), k, d),
                       std::to_string ((int) fs) + " Hz a layer of 1.23 s over 0.5 s", d);
                tally (t, run (fs, burst (fs), { { 0, kRec }, { c, kRec }, { after (0.2), kOverdub, 1 }, { after (0.2), kRec }, { after (0.5), kOverdub, 0 }, { after (0.9), kOverdub, 1 }, { after (1.4), kRec },
                                                 { after (1.5), kOverdub, 0 }, { after (1.6), kOverdub, 1 }, { after (1.7), kRec }, { after (1.75), kRec } }, after (2.6), k, d),
                       std::to_string ((int) fs) + " Hz the switch moved during a layer", d);
                tally (t, run (fs, sine (fs), { { 0, kRec }, { at (fs, 0.2), kOverdub, 1 }, { at (fs, 0.3), kOverdub, 0 }, { c, kRec }, { after (0.4), kMark }, { after (0.6), kOverdub, 1 }, { after (0.6), kRec },
                                                { after (0.9), kNext }, { after (1.0), kMark }, { after (1.5), kRec }, { after (1.6), kOverdub, 0 }, { after (1.8), kRec }, { after (2.0), kRec } }, after (2.8), k, d),
                       std::to_string ((int) fs) + " Hz the switch during a first capture; MARK and NEXT around a layer; then a capture with it off", d);
            }
        std::mt19937 g (20261209u);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        for (int i = 0; i < 120; ++i)
        {
            const double fs = rates[i % 4];
            const size_t total = at (fs, 1.0 + 3.0 * u (g));
            std::vector<Event> ev;
            size_t n = 0, started = 0;
            int marks = 0;
            bool recording = false, overdub = false, loop = false;
            while (true)
            {
                n += 1 + (size_t) (u (g) * 0.3 * fs);
                if (n >= total) break;
                const float pick = u (g);
                if (pick < 0.3f)
                {
                    if (recording && n < started + at (fs, 0.01)) continue;
                    ev.push_back ({ n, kRec });
                    recording = ! recording;
                    if (recording) { started = n; if (! (overdub && loop)) marks = 0; }
                    else loop = true;
                }
                else if (pick < 0.55f) { overdub = ! overdub; ev.push_back ({ n, kOverdub, overdub ? (size_t) 1 : (size_t) 0 }); }
                else if (pick < 0.65f && ! recording && marks < 15) { ev.push_back ({ n, kMark }); ++marks; }
                else if (pick < 0.75f) ev.push_back ({ n, kNext });
                else ev.push_back ({ n, kKnobs, 0, Knobs { u (g), u (g), u (g), u (g) } });
            }
            std::string d;
            const Source src = i % 3 == 0 ? sine (fs) : i % 3 == 1 ? noise (300u + (uint32_t) i) : burst (fs);
            tally (t, run (fs, src, ev, total, Knobs { u (g), u (g), u (g), u (g) }, d), "overdub fuzz " + std::to_string (i), d);
        }
        report (t, "LQ-01 (8) OVERDUB: a first capture with it on; layers across the wrap; the switch moved during a layer and a first capture; MARK and NEXT around layers; a seeded fuzz of 120 runs");
    }

    std::printf ("%llu samples compared, %llu of them not silent\n", compared, sounding);
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

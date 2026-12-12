// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Stephane P. Pericat
//
// LOOP (docs/p1/LOOP.md): the gates that need no Tapestry. ctest: wildband_loop_tests.
// LP-01 to LP-03 and LP-06 to LP-10 at the DSP's boundary, and LQ-04 (real time), on the corrected port: the requirements as
// registered in LOOP.md, section 4, before the code.
// LQ-03: upstream's own unit tests of the ported behaviour (vcv-tapestry 48517c8, src/tests/test_tapestry.cpp, the
// owner's), re-typed against the port with corrections off, every assertion of a selected test kept as a counted check
// unless it is listed below with its reason. Upstream's GrainEngine and TapestryDSP are one class here (loop::Loop), so
// their tests drive it through its knobs and actions; where a test set an engine state no knob gives (a speed of exactly
// x1, an overlap of exactly 1), the nearest knob value is used and named.
#include "../src/Loop.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <pthread.h>
#include <random>
#include <string>
#include <vector>

using namespace loop;

static int checks = 0, failures = 0;
static void check (bool ok, const std::string& what) { ++checks; failures += ! ok; if (! ok) std::printf ("  FAIL  %s\n", what.c_str()); }
static bool near (float a, float b, float tol) { return std::fabs (a - b) <= tol; }
static void test (const char* name, void (*body)()) { const int before = failures; body(); std::printf ("  %s  LQ-03 %s\n", failures == before ? "pass" : "FAIL", name); }

static constexpr float kEpsilon = 1e-5f;
static constexpr float kTightEpsilon = 1e-6f;

/** Upstream's tests run at 48 kHz. */
static std::unique_ptr<Loop> makeLoop()
{
    auto l = std::make_unique<Loop>();
    l->prepare (48000.0);
    return l;
}

/** Upstream: clearAndStartRecording, then process (x, x) n times, then stopRecordingRequest. */
template <typename F> static void captureFrames (Loop& l, int n, F input)
{
    l.capture();
    float a, b;
    for (int i = 0; i < n; ++i)
    {
        const float x = input (i);
        l.process (x, x, a, b);
    }
    l.capture();
}

static float playSum (Loop& l, int n, bool both = false)
{
    float total = 0.0f, a, b;
    for (int i = 0; i < n; ++i)
    {
        l.process (0.0f, 0.0f, a, b);
        total += std::fabs (a) + (both ? std::fabs (b) : 0.0f);
    }
    return total;
}

/** A splice list as upstream's SpliceManager::initialize (n) leaves it; in the port, a capture's first splice. */
static Splices initialized (size_t frames)
{
    Splices s;
    s.addAtEnd (0, frames);
    return s;
}

// ---- TapestryUtil

static void utilClamp()
{
    check (near (clamp (-1.0f, 0.0f, 1.0f), 0.0f, kEpsilon), "clamp (-1)");
    check (near (clamp (0.5f, 0.0f, 1.0f), 0.5f, kEpsilon), "clamp (0.5)");
    check (near (clamp (2.0f, 0.0f, 1.0f), 1.0f, kEpsilon), "clamp (2)");
    check (near (clamp01 (-0.5f), 0.0f, kEpsilon), "clamp01 (-0.5)");
    check (near (clamp01 (0.5f), 0.5f, kEpsilon), "clamp01 (0.5)");
    check (near (clamp01 (1.5f), 1.0f, kEpsilon), "clamp01 (1.5)");
}

static void utilHannWindow()
{
    check (near (hann (0.0f), 0.0f, kEpsilon), "hann (0)");
    check (near (hann (0.5f), 1.0f, kEpsilon), "hann (0.5)");
    check (near (hann (1.0f), 0.0f, kEpsilon), "hann (1)");
    check (near (hann (0.25f), hann (0.75f), kEpsilon), "hann symmetric");
}

static void utilCubicInterpolate()
{
    check (near (cubic (0.0f, 1.0f, 2.0f, 3.0f, 0.0f), 1.0f, kEpsilon), "cubic at 0");
    check (near (cubic (0.0f, 1.0f, 2.0f, 3.0f, 1.0f), 2.0f, kEpsilon), "cubic at 1");
    check (near (cubic (0.0f, 1.0f, 2.0f, 3.0f, 0.5f), 1.5f, 0.01f), "cubic at 0.5");
}

static void utilVarispeedCalculation()
{
    Speed s = variSpeed (0.0f);
    check (s.stopped, "centre: stopped");
    check (near (s.ratio, 0.0f, kEpsilon), "centre: ratio 0");
    s = variSpeed (0.5f);
    check (! s.stopped, "0.5: not stopped");
    check (s.ratio > 0.0f, "0.5: forward");
    check (s.ratio > 1.0f, "0.5: faster than x1");
    s = variSpeed (-0.5f);
    check (! s.stopped, "-0.5: not stopped");
    check (! (s.ratio > 0.0f), "-0.5: reverse");
    check (s.ratio < 0.0f, "-0.5: ratio negative");
    // Omitted: "0.02 is at unity or stopped" (isAtUnity is the speed LED's state; the LED is not ported).
}

static void utilFastRandom()
{
    Random rng { 12345u };
    for (int i = 0; i < 100; ++i) { const float v = rng.next(); check (v >= 0.0f && v < 1.0f, "next in [0, 1)"); }
    for (int i = 0; i < 100; ++i) { const float v = rng.bipolar(); check (v >= -1.0f && v < 1.0f, "bipolar in [-1, 1)"); }
    for (int i = 0; i < 100; ++i) { const float v = rng.range (5.0f, 10.0f); check (v >= 5.0f && v < 10.0f, "range in [5, 10)"); }
    Random a { 999u }, b { 999u };
    for (int i = 0; i < 10; ++i) check (near (a.next(), b.next(), kTightEpsilon), "same seed, same sequence");
}

// ---- TapestryBuffer (the port's Reel)

static void bufferBasicOperations()
{
    Reel reel;
    reel.allocate (48000);
    check (reel.used() == 0, "initially empty");
    check (reel.capacity() > 0, "capacity above 0");
    check (reel.write (0, 0.5f, -0.5f), "write frame 0");
    check (reel.used() == 1, "one frame used");
    float l, r;
    reel.readBounded (0.0, 0, 1, 1.0f, l, r);      // upstream reads frame 0 without interpolation: here a 1-frame region, exact
    check (near (l, 0.5f, kEpsilon), "read back left");
    check (near (r, -0.5f, kEpsilon), "read back right");
    reel.clear();
    check (reel.used() == 0, "empty after clear");
}

static void bufferBoundedInterpolation()
{
    Reel reel;
    reel.allocate (48000);
    for (size_t i = 0; i < 20; ++i)
        reel.write (i, static_cast<float> (i), 0.0f);
    float l, r;
    reel.readBounded (10.0, 5, 15, 1.0f, l, r);
    check (near (l, 10.0f, kEpsilon), "within [5, 15) at 10");
    reel.readBounded (14.5, 5, 15, 1.0f, l, r);
    check (l >= 5.0f && l < 15.0f, "at the boundary, wrapped within [5, 15)");
}

// ---- SpliceManager (the port's Splices)

static void spliceInitialization()
{
    Splices s;
    check (s.count() == 0, "initially empty");
    s = initialized (48000);
    check (s.count() == 1, "one splice");
    const Splice* splice = s.currentSplice();
    check (splice != nullptr, "a current splice");
    check (splice != nullptr && splice->start == 0, "starts at 0");
    check (splice != nullptr && splice->end == 48000, "ends at 48000");
}

static void spliceMarkerCreation()
{
    Splices s = initialized (1000);
    check (s.addMarker (500), "marker at 500");
    check (s.count() == 2, "two splices");
    check (s.at (0)->start == 0 && s.at (0)->end == 500, "first is [0, 500)");
    check (s.at (1)->start == 500 && s.at (1)->end == 1000, "second is [500, 1000)");
    check (s.addMarker (250), "marker at 250");
    check (s.count() == 3, "three splices");
}

static void spliceNavigationShift()
{
    Splices s = initialized (1000);
    s.addMarker (333);
    s.addMarker (666);
    check (s.current() == 0, "starts at 0");
    s.shiftImmediate();
    check (s.current() == 1, "shift to 1");
    s.shiftImmediate();
    check (s.current() == 2, "shift to 2");
    s.shiftImmediate();
    check (s.current() == 0, "wraps to 0");
}

static void spliceExtendForRecording()
{
    Splices s = initialized (1000);
    check (s.currentSplice()->end == 1000, "ends at 1000");
    s.extendLast (1500);
    check (s.currentSplice()->end == 1500, "extended to 1500");
}

// ---- GrainEngine (through the port's knobs and actions)

static void grainBasicSetup()
{
    // Upstream: one voice, overlap 1, speed x1, retrigger. Here DENSITY 0.3499 (overlap 0.9995, one voice), SPEED 0.511
    // (x1.0154, the slowest forward speed), NEXT; "a voice is active" is observed as output.
    auto l = makeLoop();
    captureFrames (*l, 1000, [] (int) { return 0.5f; });
    l->setDensity (0.3499f);
    l->setSpeed (0.511f);
    l->next();
    check (playSum (*l, 100) > 0.0f, "a voice plays");
}

static void grainStoppedMode()
{
    auto l = makeLoop();
    captureFrames (*l, 1000, [] (int) { return 1.0f; });
    l->setSpeed (0.5f);
    float a = 1.0f, b = 1.0f;
    l->process (0.0f, 0.0f, a, b);
    check (near (a, 0.0f, kEpsilon), "stopped: left silent");
    check (near (b, 0.0f, kEpsilon), "stopped: right silent");
}

static void grainRetrigger()
{
    auto l = makeLoop();
    captureFrames (*l, 1000, [] (int i) { return static_cast<float> (i) / 1000.0f; });
    l->setDensity (0.3499f);
    l->setSpeed (0.511f);
    l->next();
    playSum (*l, 100);
    l->next();
    check (l->playhead() >= 0.0 && l->playhead() < 1100.0, "the playhead within bounds after a retrigger");
}

static void grainSlideParameter()
{
    auto l = makeLoop();
    captureFrames (*l, 10000, [] (int i) { return static_cast<float> (i); });
    l->setSpeed (0.511f);
    l->setScan (0.0f);
    l->next();
    playSum (*l, 1);
    l->setScan (0.5f);
    l->next();
    playSum (*l, 1);
    check (l->playhead() >= 0.0, "the playhead at or after 0");
}

static void grainReversePlayback()
{
    // Upstream: speed x-1. Here SPEED 0.489 (x-1.014, the slowest reverse speed).
    auto l = makeLoop();
    captureFrames (*l, 1000, [] (int i) { return static_cast<float> (i); });
    l->setSpeed (0.489f);
    l->next();
    check (playSum (*l, 10) > 0.0f, "a voice plays in reverse");
}

static void grainMultipleVoices()
{
    // Upstream: four voices, overlap 4, random pitch and pan. Here DENSITY 1 (overlap 3.9990, four voices, both on).
    auto l = makeLoop();
    captureFrames (*l, 10000, [] (int) { return 0.5f; });
    l->setDensity (1.0f);
    l->setSpeed (0.511f);
    l->next();
    check (playSum (*l, 1000, true) > 0.0f, "the voices play");
    check (playSum (*l, 100, true) > 0.0f, "voices still active");
}

static void grainPositionWrapping()
{
    auto l = makeLoop();
    captureFrames (*l, 1000, [] (int) { return 1.0f; });
    l->setSpeed (0.511f);
    l->next();
    playSum (*l, 2000);
    check (l->playhead() >= 0.0 && l->playhead() < 2000.0, "the playhead stays within twice the splice");
}

static void edgeEmptySplice()
{
    auto l = makeLoop();
    l->setSpeed (0.511f);
    float a = 1.0f, b = 1.0f;
    l->process (0.0f, 0.0f, a, b);
    check (near (a, 0.0f, kEpsilon), "nothing captured: silent");
}

// ---- TapestryDSP (the port's Loop)

static void dspInitialization()
{
    auto l = makeLoop();
    check (! l->capturing(), "not capturing");
    check (l->capturedFrames() == 0, "the reel empty");
    check (l->splices().count() == 0, "no splices");
}

static void dspBasicRecording()
{
    auto l = makeLoop();
    l->capture();
    check (l->capturing(), "capturing");
    float a, b;
    for (int i = 0; i < 100; ++i)
        l->process (0.5f, 0.5f, a, b);
    l->capture();
    check (l->capturedFrames() != 0, "the reel not empty");
    check (l->capturedFrames() > 0, "frames used");
}

static void dspPlaybackBasic()
{
    auto l = makeLoop();
    captureFrames (*l, 1000, [] (int) { return 0.5f; });
    l->setSpeed (0.6f);
    l->play();
    check (playSum (*l, 500, true) > 0.0f, "it plays");
}

static void dspVarispeedStopped()
{
    auto l = makeLoop();
    captureFrames (*l, 1000, [] (int) { return 0.5f; });
    l->setSpeed (0.5f);
    float a, b;
    l->process (0.0f, 0.0f, a, b);
    check (near (a, 0.0f, 0.01f), "stopped: left");
    check (near (b, 0.0f, 0.01f), "stopped: right");
}

static void dspSpliceCreation()
{
    auto l = makeLoop();
    captureFrames (*l, 2000, [] (int) { return 0.5f; });
    const int initial = l->splices().count();
    l->setSpeed (0.6f);
    l->play();
    playSum (*l, 500);
    l->markAt (1000);
    check (l->splices().count() > initial, "MARK adds a splice");
}

static void dspShiftNavigation()
{
    auto l = makeLoop();
    captureFrames (*l, 3000, [] (int) { return 0.5f; });
    l->markAt (1000);
    l->markAt (2000);
    const int initial = l->splices().current();
    l->next();
    check (l->splices().current() != initial, "NEXT moves to another splice");
}

static void dspMorphParameter()
{
    auto l = makeLoop();
    captureFrames (*l, 1000, [] (int) { return 0.5f; });
    l->setSpeed (0.6f);
    l->setDensity (0.1f);
    l->play();
    const float low = playSum (*l, 500);
    l->setDensity (0.9f);
    l->play();
    const float high = playSum (*l, 500);
    check (low > 0.0f, "plays at a low Density");
    check (high > 0.0f, "plays at a high Density");
}

static void dspSlideParameter()
{
    auto l = makeLoop();
    captureFrames (*l, 5000, [] (int i) { return static_cast<float> (i) / 5000.0f; });
    l->setSpeed (0.6f);
    l->setSize (0.2f);
    l->setScan (0.0f);
    l->play();
    float a1, b1, a2, b2;
    l->process (0.0f, 0.0f, a1, b1);
    l->setScan (0.5f);
    l->play();
    l->process (0.0f, 0.0f, a2, b2);
    check (std::fabs (a1) >= 0.0f, "Scan 0: an output");
    check (std::fabs (a2) >= 0.0f, "Scan 0.5: an output");
}

static void dspGeneSizeParameter()
{
    auto l = makeLoop();
    captureFrames (*l, 2000, [] (int) { return 0.5f; });
    l->setSpeed (0.6f);
    l->setSize (0.0f);
    l->play();
    const float out1 = playSum (*l, 50);
    l->setSize (1.0f);
    l->play();
    const float out2 = playSum (*l, 50);
    check (out1 > 0.0f, "plays at Size 0");
    check (out2 > 0.0f, "plays at Size 1");
}

static void dspClearOperations()
{
    auto l = makeLoop();
    captureFrames (*l, 1000, [] (int) { return 0.5f; });
    check (l->capturedFrames() != 0, "the reel not empty");
    l->clear();
    check (l->capturedFrames() == 0, "the reel empty after CLEAR");
    check (l->splices().count() == 0, "no splices after CLEAR");
}

// ---- edge and stress

static void edgeMaxSplices()
{
    Splices s = initialized (100000);
    int added = 0;
    for (size_t i = 1; i < 300 && added < 300; ++i)
    {
        if (s.addMarker (i * 300))
            ++added;
        else
            break;
    }
    check (added > 0, "markers added");
    check (s.count() <= Splices::kMax, "no more than the maximum (S2: 16 here, 300 upstream)");
}

static void edgeBufferBoundaries()
{
    Reel reel;
    reel.allocate (48000);
    check (reel.write (reel.capacity() - 1, 1.0f, 1.0f), "the last frame written");
    check (! reel.write (reel.capacity() + 100, 1.0f, 1.0f), "past the end refused");
}

static void stressContinuousPlayback()
{
    auto l = makeLoop();
    l->capture();
    float a, b;
    for (int i = 0; i < 10000; ++i)
        l->process (std::sin (i * 0.01f), std::cos (i * 0.01f), a, b);
    l->capture();
    l->setSpeed (0.7f);
    l->setDensity (0.8f);
    check (playSum (*l, 50000, true) > 0.0f, "50000 samples play");
}

static void dspOverdubModeDefaultOff()
{
    auto l = makeLoop();
    check (! l->overdub(), "overdub is off by default");
}

static void dspOverdubModeToggle()
{
    auto l = makeLoop();
    l->setOverdub (true);
    check (l->overdub(), "on");
    l->setOverdub (false);
    check (! l->overdub(), "off");
}

static void dspOverdubModeReplaceBehavior()
{
    auto l = makeLoop();
    captureFrames (*l, 100, [] (int) { return 0.5f; });
    check (l->capturedFrames() == 100, "100 frames");
    l->setOverdub (false);
    l->capture();
    check (l->capturedFrames() == 0, "with overdub off, a capture empties the reel");
    float a, b;
    for (int i = 0; i < 50; ++i)
        l->process (0.8f, 0.8f, a, b);
    l->capture();
    check (l->capturedFrames() == 50, "only the new frames");
}

static void dspOverdubModeKeepExisting()
{
    auto l = makeLoop();
    captureFrames (*l, 100, [] (int) { return 0.5f; });
    check (l->capturedFrames() == 100, "100 frames");
    l->setOverdub (true);
    l->capture();
    check (l->capturedFrames() == 100, "with overdub on, a capture keeps the reel");
    float a, b;
    for (int i = 0; i < 50; ++i)
        l->process (0.8f, 0.8f, a, b);
    l->capture();
    check (l->capturedFrames() >= 100, "the 100 frames are still there");
}

// ---- LP and LQ-04: the corrected port (Corrections::all(), what the candidate plays), registered in LOOP.md, section 4

using MallocLogger = void (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
extern "C" MallocLogger* malloc_logger;
static std::atomic<int> allocs { 0 };
static pthread_t watched;
static void countAllocs (uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) { if ((type & 2) != 0 && pthread_equal (pthread_self(), watched)) ++allocs; }

static void testLP (const char* name, void (*body)()) { const int before = failures; body(); std::printf ("  %s  %s\n", failures == before ? "pass" : "FAIL", name); }

static const double kRates[] = { 44100.0, 48000.0, 96000.0, 192000.0 };
static std::string hz (double fs) { return std::to_string ((int) fs) + " Hz"; }

static std::unique_ptr<Loop> corrected (double fs)
{
    auto l = std::make_unique<Loop>();
    l->corrections = Corrections::all();
    l->prepare (fs);
    return l;
}

static size_t fadeLen (double fs) { return (size_t) std::lround (0.005 * fs); }

struct Out { std::vector<float> l, r; };
static Out run (Loop& lp, size_t n)
{
    Out o;
    o.l.resize (n);
    o.r.resize (n);
    for (size_t i = 0; i < n; ++i)
        lp.process (0.0f, 0.0f, o.l[i], o.r[i]);
    return o;
}

/** CAPTURE, n samples of f (i, l, r), CAPTURE. */
template <typename F> static void captureWith (Loop& lp, size_t n, F f)
{
    lp.capture();
    float a, b, x, y;
    for (size_t i = 0; i < n; ++i)
    {
        f (i, x, y);
        lp.process (x, y, a, b);
    }
    lp.capture();
}

static float frameL (const Loop& lp, size_t i) { float l, r; lp.reel().read (i, l, r); return l; }
static float frameR (const Loop& lp, size_t i) { float l, r; lp.reel().read (i, l, r); return r; }

/** M1's inverse: the SPEED that gives this ratio. */
static float speedFor (double ratio)
{
    const double semis = 12.0 * std::log2 (std::fabs (ratio));
    const double a = semis <= 0.0 ? 0.02 + 0.48 * (semis + 24.0) / 24.0 : 0.5 + 0.5 * semis / 12.0;
    return (float) (ratio > 0.0 ? 0.5 + a / 2.0 : 0.5 - a / 2.0);
}

/** From the intervals between rising zero crossings (linear interpolation), the median band; robust to grain edges. */
static double frequency (const std::vector<float>& x, size_t from, size_t to, double fs)
{
    std::vector<double> t, d;
    for (size_t i = from + 1; i < to; ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f && x[i] != 0.0f)
            t.push_back ((double) (i - 1) + (double) x[i - 1] / ((double) x[i - 1] - (double) x[i]));
    for (size_t i = 1; i < t.size(); ++i)
        d.push_back (t[i] - t[i - 1]);
    if (d.size() < 8)
        return 0.0;
    std::vector<double> s = d;
    std::nth_element (s.begin(), s.begin() + (long) s.size() / 2, s.end());
    const double median = s[s.size() / 2];
    double sum = 0.0;
    int n = 0;
    for (double v : d)
        if (std::fabs (v - median) < 0.005 * median)
        {
            sum += v;
            ++n;
        }
    return n == 0 ? 0.0 : fs * n / sum;
}

static float maxStep (const std::vector<float>& x, size_t from, size_t to)
{
    float m = 0.0f;
    for (size_t i = from + 1; i < to; ++i)
        m = std::max (m, std::fabs (x[i] - x[i - 1]));
    return m;
}

static void sineIn (size_t i, float& l, float& r, double fs, double f, float amp)
{
    l = (float) (amp * std::sin (2.0 * M_PI * f * (double) i / fs));
    r = (float) (0.8 * amp * std::sin (2.0 * M_PI * f * (double) i / fs + 0.7));
}

static void lp01CaptureSampleAccurate()
{
    for (double fs : kRates)
    {
        auto lp = corrected (fs);
        auto sig = [] (size_t n, float& x, float& y) { x = (float) (0.5 * std::sin (0.0123 * (double) n)); y = (float) (0.4 * std::cos (0.0071 * (double) n)); };
        float a, b, x, y;
        size_t n = 0;
        for (; n < 100; ++n) { sig (n, x, y); lp->process (x, y, a, b); }
        lp->capture();
        const size_t first = n, frames = (size_t) (0.5 * fs);
        for (; n < first + frames; ++n) { sig (n, x, y); lp->process (x, y, a, b); }
        lp->capture();
        float l0, r0, l1, r1;
        sig (first, l0, r0);
        sig (first + frames - 1, l1, r1);
        check (lp->capturedFrames() == frames, "LP-01 " + hz (fs) + " the frames captured");
        check (frameL (*lp, 0) == l0 && frameR (*lp, 0) == r0, "LP-01 " + hz (fs) + " the first frame is the input where CAPTURE was pressed");
        check (frameL (*lp, frames - 1) == l1 && frameR (*lp, frames - 1) == r1, "LP-01 " + hz (fs) + " the last frame is the input before it was pressed again");
    }
}

static void lp02Cap()
{
    for (double fs : kRates)
    {
        auto lp = corrected (fs);
        const size_t cap = (size_t) std::lround (8.0 * fs);
        check (lp->capacityFrames() == cap, "LP-02 " + hz (fs) + " the capacity is 8 s x rate");
        lp->capture();
        float a, b;
        for (size_t i = 0; i < cap; ++i)
            lp->process (0.25f, -0.25f, a, b);
        const bool stillCapturing = lp->capturing();
        lp->process (0.25f, -0.25f, a, b);
        check (stillCapturing && ! lp->capturing() && lp->capturedFrames() == cap, "LP-02 " + hz (fs) + " a capture stops by itself at exactly 8 s x rate frames");
        check (lp->state() == State::playing, "LP-02 " + hz (fs) + " and then plays");
    }
    auto lp = corrected (48000.0);
    lp->capture();
    lp->capture();
    check (lp->state() == State::empty && lp->capturedFrames() == 0 && ! lp->sounding(), "LP-02 a capture of 0 frames leaves EMPTY");
    captureWith (*lp, 1, [] (size_t, float& l, float& r) { l = 0.37f; r = -0.21f; });
    lp->setSpeed (0.75f);
    lp->setSize (0.0f);
    const Out o = run (*lp, 2000);
    bool exact = true;
    for (size_t i = fadeLen (48000.0); i < o.l.size(); ++i)
        exact = exact && o.l[i] == 0.37f && o.r[i] == -0.21f;
    check (exact, "LP-02 a capture of 1 frame plays that frame and nothing else (plain loop, unity)");
    lp->setSize (0.5f);
    lp->setDensity (1.0f);
    const Out g = run (*lp, 20000);
    bool bounded = true;
    for (size_t i = 0; i < g.l.size(); ++i)
        bounded = bounded && std::isfinite (g.l[i]) && std::fabs (g.l[i]) <= 2.5f * 0.37f && std::fabs (g.r[i]) <= 2.5f * 0.37f;
    check (bounded, "LP-02 a capture of 1 frame on the grains at DENSITY 1: bounded by the frame");
}

static void lp03ReplaceClearPanic()
{
    const double fs = 48000.0;
    auto lp = corrected (fs);
    captureWith (*lp, (size_t) fs, [] (size_t, float& l, float& r) { l = r = 100.0f; });      // the canary
    run (*lp, 1000);
    captureWith (*lp, (size_t) (0.25 * fs), [fs] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 440.0, 0.5f); });
    bool clean = true;
    for (float speed : { 0.75f, 1.0f, 0.0f, speedFor (0.5) })
        for (float size : { 0.0f, 0.5f })
        {
            lp->setSpeed (speed);
            lp->setSize (size);
            lp->setDensity (size == 0.0f ? 0.3f : 1.0f);
            const Out o = run (*lp, (size_t) fs);
            lp->mark();
            const Out p = run (*lp, (size_t) (0.5 * fs));
            lp->next();
            const Out q = run (*lp, (size_t) (0.5 * fs));
            for (const Out* x : { &o, &p, &q })
                for (size_t i = 0; i < x->l.size(); ++i)
                    clean = clean && std::fabs (x->l[i]) <= 1.25f && std::fabs (x->r[i]) <= 1.25f;
        }
    check (clean, "LP-03 after a second capture nothing of the first is read (canary 100, the second's peak 0.5)");
    {
        auto fresh = corrected (fs);      // N2: the used instance (random draws, marks, splice 2 current) against a fresh one
        for (Loop* x : { lp.get(), fresh.get() })
        {
            x->setSpeed (speedFor (1.5));
            x->setSize (0.5f);
            x->setDensity (1.0f);
            x->setScan (0.3f);
            captureWith (*x, (size_t) (0.4 * fs), [fs] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 220.0, 0.5f); });
        }
        const Out u = run (*lp, (size_t) fs), f = run (*fresh, (size_t) fs);
        check (u.l == f.l && u.r == f.r, "LP-03 N2: a capture plays on a used instance exactly as on a fresh one (DENSITY 1, random pitch and pan)");
    }
    float l, r;
    lp->reel().read (lp->capturedFrames(), l, r);
    check (l == 0.0f && r == 0.0f, "LP-03 past the second capture the reel reads 0");

    auto c = corrected (fs);
    captureWith (*c, (size_t) (0.25 * fs), [fs] (size_t i, float& x, float& y) { sineIn (i, x, y, fs, 440.0, 0.5f); });
    c->setSpeed (0.75f);
    run (*c, (size_t) (0.1 * fs));
    c->clear();
    const Out o = run (*c, (size_t) fs);
    size_t silentFrom = o.l.size();
    for (size_t i = o.l.size(); i-- > 0;)
        if (o.l[i] != 0.0f || o.r[i] != 0.0f)
            break;
        else
            silentFrom = i;
    check (silentFrom <= fadeLen (fs), "LP-03 CLEAR: silent within 5 ms (from sample " + std::to_string (silentFrom) + ")");
    check (c->state() == State::empty && c->capturedFrames() == 0, "LP-03 CLEAR: then EMPTY");

    auto p = corrected (fs);
    captureWith (*p, (size_t) (0.5 * fs), [fs] (size_t i, float& x, float& y) { sineIn (i, x, y, fs, 440.0, 0.5f); });
    p->setSpeed (0.75f);
    run (*p, (size_t) (0.2 * fs));
    const size_t kept = p->capturedFrames();
    p->panic();
    const Out after = run (*p, (size_t) fs);
    bool silent = true;
    for (size_t i = 0; i < after.l.size(); ++i)
        silent = silent && after.l[i] == 0.0f && after.r[i] == 0.0f;
    check (silent, "LP-03 PANIC: exact silence from the next sample");
    check (p->state() == State::stopped && p->capturedFrames() == kept, "LP-03 PANIC: STOPPED, the loop kept");
    p->play();
    const Out again = run (*p, (size_t) (0.2 * fs));
    bool same = true;
    for (size_t k = fadeLen (fs); k < again.l.size(); ++k)
        same = same && again.l[k] == frameL (*p, k) && again.r[k] == frameR (*p, k);
    check (same, "LP-03 PANIC then PLAY: the same loop again, from its start");

    {
        auto x = corrected (fs);      // STOP, CLEAR and PLAY within one fade: PLAY cancels the STOP, not the CLEAR
        captureWith (*x, (size_t) (0.25 * fs), [fs] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 440.0, 0.5f); });
        run (*x, 1000);
        x->play();
        x->clear();
        x->play();
        const Out o = run (*x, 2 * fadeLen (fs) + 2);
        check (x->state() == State::empty && o.l.back() == 0.0f, "LP-03 STOP, CLEAR, PLAY within the fade: the CLEAR still empties the loop");
        auto y = corrected (fs);      // CLEAR then PANIC within the fade: PANIC does not undo the CLEAR
        captureWith (*y, (size_t) (0.25 * fs), [fs] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 440.0, 0.5f); });
        run (*y, 1000);
        y->clear();
        run (*y, 10);
        y->panic();
        y->play();
        const Out z = run (*y, (size_t) (0.1 * fs));
        bool silent = true;
        for (float v : z.l) silent = silent && v == 0.0f;
        check (y->state() == State::empty && silent, "LP-03 CLEAR then PANIC within the fade: EMPTY, and PLAY returns nothing");
    }

    auto q = corrected (fs);
    q->capture();
    float a, b;
    for (int i = 0; i < 9600; ++i)
        q->process (0.3f, 0.3f, a, b);
    q->panic();
    check (! q->capturing() && q->capturedFrames() == 9600 && q->state() == State::stopped, "LP-03 PANIC during a capture: stopped, what was captured kept, STOPPED");
}

static void lp06Rate()
{
    for (double fs : kRates)
    {
        auto lp = corrected (fs);
        auto twin = corrected (fs);
        for (Loop* x : { lp.get(), twin.get() })
        {
            captureWith (*x, (size_t) (0.3 * fs), [fs] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 330.0, 0.5f); });
            x->setSpeed (0.75f);
            run (*x, 1000);
        }
        lp->prepare (fs);
        const Out a = run (*lp, 5000), b = run (*twin, 5000);
        check (a.l == b.l && a.r == b.r && lp->state() == State::playing, "LP-06 " + hz (fs) + " a prepare at the same rate keeps the loop playing, unchanged (LD8)");
        lp->play();
        run (*lp, 2 * fadeLen (fs) + 2);
        const bool stopped = lp->state() == State::stopped;
        lp->prepare (fs);
        check (stopped && lp->state() == State::stopped && lp->capturedFrames() != 0, "LP-06 " + hz (fs) + " and keeps it STOPPED");
        const double other = fs == 48000.0 ? 44100.0 : 48000.0;
        lp->prepare (other);
        const Out e = run (*lp, 1000);
        bool silent = true;
        for (float v : e.l) silent = silent && v == 0.0f;
        check (lp->state() == State::empty && lp->emptiedByRate() && silent && lp->capacityFrames() == (size_t) std::lround (8.0 * other),
               "LP-06 " + hz (fs) + " a prepare at another rate empties it, and says so");
        captureWith (*lp, 100, [] (size_t, float& l, float& r) { l = r = 0.1f; });
        check (! lp->emptiedByRate(), "LP-06 " + hz (fs) + " the next capture clears the notice");
        lp->prepare (fs);
        lp->clear();
        check (lp->state() == State::empty && ! lp->emptiedByRate(), "LP-06 " + hz (fs) + " so does a CLEAR: the notice says why it is empty, and a CLEAR is not a rate change");
    }
}

static void lp07Seam()
{
    for (double fs : kRates)
    {
        const size_t n = (size_t) (0.3 * fs);
        std::mt19937 g (7);
        std::uniform_real_distribution<float> u (-0.7f, 0.7f);
        std::vector<float> noise (2 * n);
        for (auto& v : noise) v = u (g);
        for (int fixture = 0; fixture < 3; ++fixture)
        {
            const char* name = fixture == 0 ? "sine" : fixture == 1 ? "noise" : "DC";
            auto in = [&] (size_t i, float& l, float& r)
            {
                if (fixture == 0) sineIn (i, l, r, fs, 440.0, 0.5f);
                else if (fixture == 1) { l = noise[2 * i]; r = noise[2 * i + 1]; }
                else { l = 0.3f; r = -0.2f; }
            };
            for (bool gestures : { false, true })
            {
                auto lp = corrected (fs);
                captureWith (*lp, n, in);
                lp->setSpeed (0.75f);
                std::vector<float> material (n);
                for (size_t i = 0; i < n; ++i) material[i] = frameL (*lp, i);
                const float limit = 1.25f * maxStep (material, 0, n);
                Out o = run (*lp, (size_t) (0.45 * fs));
                std::vector<size_t> presses;
                if (gestures)
                {
                    presses.push_back (o.l.size());
                    lp->mark();
                    Out m = run (*lp, (size_t) (0.4 * fs));
                    o.l.insert (o.l.end(), m.l.begin(), m.l.end());
                    presses.push_back (o.l.size());
                    lp->next();
                    Out x = run (*lp, (size_t) (0.4 * fs));
                    o.l.insert (o.l.end(), x.l.begin(), x.l.end());
                }
                const std::string what = std::string ("LP-07 ") + hz (fs) + " " + name + (gestures ? ", MARK and NEXT" : "");
                if (fixture < 2)
                {
                    o.l.insert (o.l.begin(), 0.0f);      // the silence before playback: N3's fade in is measured too
                    check (maxStep (o.l, 0, o.l.size()) <= limit, what + ": the largest step at most 1.25 x the material's, from the silence before");
                }
                else
                {
                    bool constant = true, under = true;
                    for (size_t i = fadeLen (fs); i < o.l.size(); ++i)
                    {
                        bool inFade = false;
                        for (size_t p : presses) inFade = inFade || (i >= p && i <= p + 2 * fadeLen (fs) + 1);
                        under = under && std::fabs (o.l[i]) <= 0.3f + 1e-6f;
                        if (! inFade) constant = constant && std::fabs (o.l[i] - 0.3f) <= 1e-6f;
                    }
                    check (constant && under, what + ": the constant plays as that constant (outside N3's fades, never above it)");
                }
            }
        }
        for (size_t len = 1; len <= 4; ++len)
        {
            auto lp = corrected (fs);
            captureWith (*lp, len, [] (size_t i, float& l, float& r) { l = 0.1f * (float) (i + 1); r = -l; });
            lp->setSpeed (0.75f);
            const Out o = run (*lp, 4 * fadeLen (fs));
            const size_t period = len == 4 ? 3 : len;
            bool exact = true;
            for (size_t k = fadeLen (fs); k < o.l.size(); ++k)
            {
                const size_t p = k % period;
                const size_t frame = len == 4 && p == 0 ? 3 : p;      // a 4-frame splice: a 1-frame fade, so its frame 0 is faded out
                exact = exact && o.l[k] == frameL (*lp, frame) && o.r[k] == frameR (*lp, frame);
            }
            check (exact, "LP-07 " + hz (fs) + " a splice of " + std::to_string (len) + " frames repeats its frames exactly at unity");
            auto dc = corrected (fs);
            captureWith (*dc, len, [] (size_t, float& l, float& r) { l = 0.3f; r = 0.3f; });
            dc->setSpeed (0.75f);
            const Out d = run (*dc, 4 * fadeLen (fs));
            bool constant = true;
            for (size_t k = fadeLen (fs); k < d.l.size(); ++k) constant = constant && std::fabs (d.l[k] - 0.3f) <= 1e-6f;
            check (constant, "LP-07 " + hz (fs) + " a constant of " + std::to_string (len) + " frames plays as that constant");
        }
    }
}

static void lp08Speed()
{
    const double ratios[] = { 0.5, std::pow (2.0, -1.5), 1.0, 2.0, -1.0, -2.0 };
    for (double fs : kRates)
        for (bool grains : { false, true })
            for (double ratio : ratios)
            {
                auto lp = corrected (fs);
                captureWith (*lp, (size_t) (2.0 * fs), [fs] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 1000.0, 0.5f); });
                lp->setSpeed (speedFor (ratio));
                lp->setSize (grains ? 0.5f : 0.0f);
                lp->setDensity (0.3f);
                const Out o = run (*lp, (size_t) (0.6 * fs));
                const double f = frequency (o.l, (size_t) (0.05 * fs), o.l.size(), fs);
                const double cents = f > 0.0 ? 1200.0 * std::log2 (f / (1000.0 * std::fabs (ratio))) : 1e9;
                char b[64];
                std::snprintf (b, sizeof b, "%+.3f cents", cents);
                check (std::fabs (cents) <= 1.0, "LP-08 " + hz (fs) + (grains ? " grains" : " plain") + " x" + std::to_string (ratio) + ": " + b);
                if (! grains && std::fabs (ratio) == 1.0)
                {
                    const size_t P = lp->capturedFrames() - fadeLen (fs);
                    bool exact = true;
                    for (size_t k = fadeLen (fs); k < o.l.size(); ++k)
                    {
                        const size_t p = ratio > 0.0 ? k % P : (P - k % P) % P;
                        if (p >= fadeLen (fs))
                            exact = exact && o.l[k] == frameL (*lp, p) && o.r[k] == frameR (*lp, p);
                    }
                    check (exact, "LP-08 " + hz (fs) + " plain x" + std::to_string (ratio) + ": away from the seam, the captured frames exactly");
                }
            }
}

static void lp09Splices()
{
    const double fs = 48000.0;
    auto lp = corrected (fs);
    std::mt19937 g (3);
    std::uniform_real_distribution<float> u (-0.5f, 0.5f);
    captureWith (*lp, (size_t) fs, [&] (size_t, float& l, float& r) { l = u (g); r = u (g); });
    lp->setSpeed (0.75f);
    run (*lp, (size_t) (0.3 * fs));
    const size_t m = (size_t) lp->playhead();
    lp->mark();
    run (*lp, 2 * fadeLen (fs) + 2);
    check (lp->splices().count() == 2 && lp->splices().at (0)->end == m && lp->splices().current() == 0, "LP-09 under N1, MARK ends the current splice at the playhead");
    bool inside = true;
    float a, b;
    for (int i = 0; i < (int) fs; ++i)
    {
        lp->process (0.0f, 0.0f, a, b);
        inside = inside && lp->playhead() < (double) m;
    }
    check (inside, "LP-09 and the loop goes round it");
    lp->next();
    run (*lp, 2 * fadeLen (fs) + 2);
    const bool second = lp->splices().current() == 1;
    lp->next();
    run (*lp, 2 * fadeLen (fs) + 2);
    check (second && lp->splices().current() == 0, "LP-09 NEXT wraps");
    lp->setSize (0.5f);      // the grains: MARK at once
    run (*lp, 10);
    const int before = lp->splices().count();
    lp->markAt (0);
    lp->markAt (m);
    lp->markAt (lp->capturedFrames());
    lp->markAt (lp->capturedFrames() + 100);
    check (lp->splices().count() == before, "LP-09 MARK at the start, on a boundary, at the end or past it: refused");
    lp->markAt (m / 2);
    lp->markAt (m / 2);
    check (lp->splices().count() == before + 1, "LP-09 MARK twice at one frame: the second refused");
    for (size_t f = m + 1000; lp->splices().count() < Splices::kMax; f += 1000)
        lp->markAt (f);
    lp->markAt (m + 500);
    check (lp->splices().count() == Splices::kMax, "LP-09 past 16 splices: refused");
    const Out o = run (*lp, (size_t) fs);
    bool finite = true;
    for (float v : o.l) finite = finite && std::isfinite (v);
    check (finite, "LP-09 and it plays on");
}

static void lp10Bounds()
{
    const double fs = 48000.0;
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    const float hostile[] = { 1e6f, -1e6f, nan, inf, -inf, 0.5f, -0.5f };
    auto lp = corrected (fs);
    lp->capture();
    float a, b;
    for (size_t i = 0; i < (size_t) (0.5 * fs); ++i)
        lp->process (hostile[i % 7], hostile[(i + 3) % 7], a, b);
    lp->capture();
    bool written = true;
    float peak = 0.0f;
    for (size_t i = 0; i < lp->capturedFrames(); ++i)
    {
        const float l = frameL (*lp, i), r = frameR (*lp, i);
        written = written && std::isfinite (l) && std::isfinite (r);
        peak = std::max (peak, std::max (std::fabs (l), std::fabs (r)));
    }
    check (written && peak == 1e6f, "LP-10 S3: a non-finite input frame is written as 0");
    bool bounded = true;
    long samples = 0;
    for (float speed : { 0.0f, 0.25f, 0.75f, 1.0f, nan, inf, -inf })
        for (float size : { 0.0f, 0.005f, 0.5f, 1.0f, nan })
            for (float density : { 0.0f, 0.1f, 0.3f, 1.0f, nan })
                for (float scan : { 0.0f, 1.0f, nan })
                {
                    lp->setSpeed (speed);
                    lp->setSize (size);
                    lp->setDensity (density);
                    lp->setScan (scan);
                    for (int i = 0; i < 2400; ++i)
                    {
                        lp->process (hostile[i % 7], hostile[(i + 1) % 7], a, b);
                        bounded = bounded && std::isfinite (a) && std::isfinite (b) && std::fabs (a) <= 2.5f * peak && std::fabs (b) <= 2.5f * peak;
                        ++samples;
                    }
                }
    check (bounded, "LP-10 every knob at its ends and NaN or +-Inf, hostile input: finite, |out| <= 2.5 x the captured peak (" + std::to_string (samples) + " samples)");
}

/** A scripted session through every state and action. */
static void script (Loop& lp, double fs, std::vector<float>* out)
{
    float a, b;
    auto go = [&] (size_t n, float x) { for (size_t i = 0; i < n; ++i) { lp.process (x, -x, a, b); if (out != nullptr) out->push_back (a); } };
    lp.setSpeed (0.75f);
    go (100, 0.0f);
    lp.capture();
    go ((size_t) (0.3 * fs), 0.4f);
    lp.capture();
    go (5000, 0.0f);
    lp.mark();
    go (5000, 0.0f);
    lp.next();
    go (5000, 0.0f);
    lp.play();
    go (5000, 0.0f);
    lp.play();
    go (5000, 0.0f);
    lp.setSize (0.5f);
    lp.setDensity (1.0f);
    go (5000, 0.0f);
    lp.mark();
    lp.next();
    go (5000, 0.0f);
    lp.panic();
    go (1000, 0.0f);
    lp.play();
    go (5000, 0.0f);
    lp.clear();
    go (5000, 0.0f);
    lp.capture();
    go (1000, 0.2f);
    lp.panic();
    lp.capture();
    go (1000, 0.1f);
    lp.clear();
    go (1000, 0.0f);
    lp.prepare (fs);
    go (100, 0.0f);
}

static void lq04RealTime()
{
    watched = pthread_self();
    int total = 0;
    for (bool all : { false, true })
        for (double fs : kRates)
        {
            auto lp = std::make_unique<Loop>();
            if (all) lp->corrections = Corrections::all();
            lp->prepare (fs);
            allocs = 0;
            malloc_logger = countAllocs;
            script (*lp, fs, nullptr);
            malloc_logger = nullptr;
            total += allocs.load();
        }
    allocs = 0;
    malloc_logger = countAllocs;
    { std::vector<float> probe (4096, 1.0f); total += probe[7] == 2.0f; }
    malloc_logger = nullptr;
    check (allocs.load() > 0, "LQ-04 control: the hook counts an allocation on this thread");
    check (total == 0, "LQ-04 no allocation in process() or any action, through every state, as written and corrected, four rates: " + std::to_string (total));

    std::vector<float> x, y;
    auto one = corrected (48000.0), two = corrected (48000.0);
    script (*one, 48000.0, &x);
    script (*two, 48000.0, &y);
    check (x == y, "LQ-04 deterministic: two instances, one script, identical output (" + std::to_string (x.size()) + " samples; per sample, so no block size)");

    for (double fs : kRates)
        for (bool grains : { false, true })
        {
            auto lp = corrected (fs);
            captureWith (*lp, (size_t) (2.0 * fs), [fs] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 440.0, 0.5f); });
            lp->setSpeed (speedFor (1.5));
            lp->setSize (grains ? 0.5f : 0.0f);
            lp->setDensity (grains ? 1.0f : 0.3f);
            const size_t n = (size_t) (2.0 * fs);
            float a, b, sink = 0.0f;
            const auto t0 = std::chrono::steady_clock::now();
            for (size_t i = 0; i < n; ++i) { lp->process (0.0f, 0.0f, a, b); sink += a; }
            const double ns = std::chrono::duration<double, std::nano> (std::chrono::steady_clock::now() - t0).count() / (double) n;
            std::printf ("  info  LQ-04 cost %s %s: %.1f ns per sample%s\n", hz (fs).c_str(), grains ? "DENSITY 1 (four voices)" : "the plain loop", ns, sink == 12345.0f ? " " : "");
        }

    for (bool all : { false, true })
    {
        const double fs = 192000.0;
        auto lp = std::make_unique<Loop>();
        if (all) lp->corrections = Corrections::all();
        lp->prepare (fs);
        captureWith (*lp, lp->capacityFrames(), [fs] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 440.0, 0.5f); });
        lp->setSpeed (0.9f);
        lp->setSize (0.5f);
        lp->setDensity (1.0f);
        run (*lp, (size_t) fs);
        lp->setSize (0.5f);
        float a, b;
        double baseline = 0.0;
        for (int i = 0; i < (int) fs; ++i)
        {
            const auto t0 = std::chrono::steady_clock::now();
            lp->process (0.0f, 0.0f, a, b);
            baseline = std::max (baseline, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count());
        }
        lp->markAt (1);
        double worst = 0.0;
        for (int i = 0; i < (int) fs; ++i)
        {
            const auto t0 = std::chrono::steady_clock::now();
            lp->process (0.0f, 0.0f, a, b);
            worst = std::max (worst, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count());
        }
        lp->capture();
        double worst2 = 0.0;
        for (int i = 0; i < (int) fs; ++i)
        {
            const auto t0 = std::chrono::steady_clock::now();
            lp->process (0.1f, 0.1f, a, b);
            worst2 = std::max (worst2, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count());
        }
        std::printf ("  info  LQ-04 worst single sample, 192 kHz, %s: %.1f us in the 1 s after MARK one frame into a full 8 s capture at DENSITY 1; %.1f us in a second capture after it; %.1f us in the 1 s before MARK (the timer and the scheduler)\n",
                     all ? "corrected" : "as written", worst, worst2, baseline);
    }
}

// ---- OVERDUB (LP-15; docs/p1/LOOP.md, LD12): the corrected port
/** What a plain loop of `frames` repeats every, at ratio 1: the splice less N1's seam. */
static size_t periodOf (size_t frames, double fs) { return frames - std::min (fadeLen (fs), frames / 4); }
static constexpr float kLayerTol = 2.0e-5f;

/** A loop of `frames` of a 440 Hz sine at 0.25, heard for `startAfter` samples; then a layer of another sine at 0.2, OVERDUB
    switched at each span's start; then three passes. Every sample heard, during the layer and after it, against a model by
    phase: what was heard there before, plus (OVERDUB on) or replaced by (off) what was played there. So a layer is heard
    where it was played, however many passes later, across the seam and the wrap. */
static bool layerModel (double fs, size_t frames, size_t startAfter, const std::vector<std::pair<size_t, bool>>& spans, std::string& why)
{
    auto lp = corrected (fs);
    lp->setSpeed (speedFor (1.0));
    captureWith (*lp, frames, [fs] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 440.0, 0.25f); });
    const size_t period = periodOf (frames, fs), used = lp->capturedFrames();
    run (*lp, period * (fadeLen (fs) / period + 2));      // whole passes, past N3's fade in
    const Out base = run (*lp, period);
    std::vector<float> el = base.l, er = base.r;
    run (*lp, startAfter);
    size_t phase = startAfter % period, n = 0, bad = 0;
    float worst = 0.0f, a, b;
    auto hear = [&] { const float d = std::max (std::fabs (a - el[phase]), std::fabs (b - er[phase])); worst = std::max (worst, d); bad += ! (d <= kLayerTol); };
    lp->setOverdub (true);
    lp->capture();
    const bool layering = lp->state() == State::overdubbing && lp->capturing() && lp->sounding();
    for (const auto& [count, on] : spans)
    {
        lp->setOverdub (on);
        for (size_t i = 0; i < count; ++i, ++n)
        {
            float x, y;
            sineIn (n, x, y, fs, 733.0, 0.2f);
            lp->process (x, y, a, b);
            hear();      // the loop as it was before this sample was written
            el[phase] = on ? el[phase] + x : x;
            er[phase] = on ? er[phase] + y : y;
            phase = (phase + 1) % period;
        }
    }
    lp->capture();
    const bool playsOn = lp->state() == State::playing && lp->capturedFrames() == used;
    for (size_t i = 0; i < 3 * period; ++i)
    {
        lp->process (0.0f, 0.0f, a, b);
        hear();
        phase = (phase + 1) % period;
    }
    why = std::to_string ((int) fs) + " Hz, " + std::to_string (frames) + " frames, from phase " + std::to_string (startAfter % period) + ": " + std::to_string (bad) + " samples off, worst "
          + std::to_string (worst) + (layering ? "" : "; not OVERDUBBING and sounding") + (playsOn ? "" : "; not PLAYING with its length kept after the layer");
    return bad == 0 && layering && playsOn;
}

static void lp15Layers()
{
    int runs = 0, failed = 0;
    std::string first;
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (size_t frames : { (size_t) (0.25 * fs), (size_t) 64 })
        {
            const size_t period = periodOf (frames, fs);
            for (size_t startAfter : { (size_t) 0, period - 3, period / 3 + 7 })
                for (int schedule = 0; schedule < 3; ++schedule)
                {
                    const std::vector<std::pair<size_t, bool>> spans = schedule == 0 ? std::vector<std::pair<size_t, bool>> { { period / 2, true } }
                                                                      : schedule == 1 ? std::vector<std::pair<size_t, bool>> { { period + period / 2, true } }
                                                                                      : std::vector<std::pair<size_t, bool>> { { period / 2, true }, { period / 3, false }, { period, true }, { period / 5, false }, { 2 * period, true } };
                    std::string why;
                    ++runs;
                    if (! layerModel (fs, frames, startAfter, spans, why)) { ++failed; if (first.empty()) first = why; }
                }
        }
    check (failed == 0, "LP-15 a layer is heard where it was played: during it and for three passes after, every sample is the loop as it was plus (OVERDUB on) or replaced by (off) what was played at that phase, "
           "within 2e-5; half a pass, a pass and a half, and five spans switching OVERDUB during the layer; started at the seam, 3 samples before the wrap and elsewhere; loops of 0.25 s and of 64 frames; "
           "44.1, 48 and 96 kHz: " + std::to_string (failed) + " of " + std::to_string (runs) + " runs fail" + (first.empty() ? "" : " (first: " + first + ")"));
}

/** Two loops through one script, `toggling` switching OVERDUB every 97 samples: the same output, state and reel. */
static void lp15ToggleAlone()
{
    const double fs = 48000.0;
    auto one = corrected (fs), two = corrected (fs);
    bool same = true;
    size_t n = 0;
    auto go = [&] (size_t count, float x)
    {
        for (size_t i = 0; i < count; ++i, ++n)
        {
            if (n % 97 == 0) two->setOverdub ((n / 97) % 2 == 0);
            float a, b, c, d;
            one->process (x, -x, a, b);
            two->process (x, -x, c, d);
            same = same && a == c && b == d && one->state() == two->state() && one->capturedFrames() == two->capturedFrames();
        }
    };
    for (auto* lp : { one.get(), two.get() }) lp->setSpeed (speedFor (1.0));
    go (500, 0.3f);                                              // EMPTY
    const bool empty = two->state() == State::empty;
    for (auto* lp : { one.get(), two.get() }) lp->capture();     // OVERDUB on or off, into an empty loop: the same capture
    const bool capturing = two->state() == State::capturing;
    go (12000, 0.3f);
    for (auto* lp : { one.get(), two.get() }) lp->capture();
    go (30000, 0.1f);                                            // PLAYING
    const bool playing = two->state() == State::playing;
    for (auto* lp : { one.get(), two.get() }) lp->play();
    go (2000, 0.1f);                                             // STOPPED
    const bool stopped = two->state() == State::stopped;
    bool reel = true;
    for (size_t i = 0; i < one->capturedFrames(); ++i) reel = reel && frameL (*one, i) == frameL (*two, i) && frameR (*one, i) == frameR (*two, i);
    check (same && reel && empty && capturing && playing && stopped,
           "LP-15 OVERDUB switched alone, every 97 samples, while EMPTY, CAPTURING (into an empty loop), PLAYING and STOPPED: output, state, length and reel the same as without it, sample for sample");

    auto on = corrected (fs), off = corrected (fs);
    on->setOverdub (true);
    bool equal = true;
    for (auto* lp : { on.get(), off.get() }) { lp->setSpeed (speedFor (1.0)); lp->capture(); }
    equal = equal && on->state() == State::capturing && ! on->sounding();
    for (size_t i = 0; i < 9000; ++i) { float a, b, c, d, x, y; sineIn (i, x, y, fs, 440.0, 0.5f); on->process (x, y, a, b); off->process (x, y, c, d); equal = equal && a == c && b == d; }
    for (auto* lp : { on.get(), off.get() }) lp->capture();
    const Out p = run (*on, 20000), q = run (*off, 20000);
    check (equal && p.l == q.l && p.r == q.r && on->capturedFrames() == 9000 && on->state() == State::playing,
           "LP-15 into an empty loop CAPTURE captures with OVERDUB on as with it off: CAPTURING and silent, 9000 frames, then the same loop sample for sample");

    captureWith (*off, 3000, [] (size_t, float& l, float& r) { l = r = 0.125f; });
    bool replaced = off->capturedFrames() == 3000;
    for (size_t i = 0; i < 3000; ++i) replaced = replaced && frameL (*off, i) == 0.125f;
    check (replaced, "LP-15 OVERDUB off over a loop of 9000 frames: CAPTURE replaces it, the new 3000 frames and nothing of the old");
}

static void lp15Bounds()
{
    const double fs = 48000.0;
    const size_t frames = 24000;
    auto lp = corrected (fs);
    lp->setSpeed (speedFor (1.0));
    captureWith (*lp, frames, [] (size_t, float& l, float& r) { l = 0.25f; r = -0.25f; });
    run (*lp, 3000);
    lp->markAt (frames / 2);
    run (*lp, 3000);      // N3's fade, then the first of two splices from its start
    const Splice* s = lp->splices().currentSplice();
    const bool two = lp->splices().count() == 2 && s != nullptr && s->start == 0 && s->end == frames / 2;
    lp->setOverdub (true);
    lp->capture();
    float a, b;
    for (size_t i = 0; i < 3 * frames; ++i) lp->process (1.0f, 1.0f, a, b);      // six passes of the splice
    lp->capture();
    bool inside = true, outside = true;
    for (size_t i = 0; i < frames / 2; ++i) inside = inside && frameL (*lp, i) > 1.0f;
    for (size_t i = frames / 2; i < frames; ++i) outside = outside && frameL (*lp, i) == 0.25f && frameR (*lp, i) == -0.25f;
    check (two && inside && outside && lp->capturedFrames() == frames,
           "LP-15 a layer stays in the current splice: six passes over the first of two splices, every frame of it layered, the other splice's frames untouched, the length kept");

    // from STOPPED: the splice plays from its start and the layer starts there
    auto st = corrected (fs);
    st->setSpeed (speedFor (1.0));
    captureWith (*st, frames, [] (size_t, float& l, float& r) { l = r = 0.25f; });
    run (*st, 7000);
    st->play();
    run (*st, 1000);
    const bool stopped = st->state() == State::stopped;
    st->setOverdub (true);
    st->capture();
    const bool starts = st->state() == State::overdubbing && st->sounding();
    for (size_t i = 0; i < 2000; ++i) st->process (1.0f, 1.0f, a, b);
    st->capture();
    bool head = true;
    for (size_t i = 0; i < 2000; ++i) head = head && near (frameL (*st, i), 1.25f, kTightEpsilon);
    check (stopped && starts && head && frameL (*st, 2000) == 0.25f && st->state() == State::playing,
           "LP-15 CAPTURE with OVERDUB on from STOPPED: the splice plays from its start and the layer is written from there (2000 samples: frames 0 to 1999 layered, frame 2000 not)");
}

static void lp15Transport()
{
    const double fs = 48000.0;
    const size_t frames = 24000, fade = fadeLen (fs);
    auto fresh = [&]
    {
        auto lp = corrected (fs);
        lp->setSpeed (speedFor (1.0));
        captureWith (*lp, frames, [] (size_t, float& l, float& r) { l = r = 0.25f; });
        run (*lp, 5000);
        lp->setOverdub (true);
        lp->capture();
        float a, b;
        for (size_t i = 0; i < 1000; ++i) lp->process (0.5f, 0.5f, a, b);      // frames 5000 to 5999
        return lp;
    };
    auto layered = [&] (const Loop& lp) { size_t n = 0; for (size_t i = 0; i < lp.capturedFrames(); ++i) n += frameL (lp, i) != 0.25f; return n; };
    auto feed = [] (Loop& lp, size_t n) { Out o; o.l.resize (n); o.r.resize (n); for (size_t i = 0; i < n; ++i) lp.process (0.5f, 0.5f, o.l[i], o.r[i]); return o; };

    auto p = fresh();
    p->panic();
    const Out silent = feed (*p, 2000);
    bool zero = true;
    for (size_t i = 0; i < silent.l.size(); ++i) zero = zero && silent.l[i] == 0.0f && silent.r[i] == 0.0f;
    const bool kept = p->state() == State::stopped && ! p->capturing() && p->capturedFrames() == frames && layered (*p) == 1000 && near (frameL (*p, 5500), 0.75f, kTightEpsilon);
    p->play();
    const Out again = run (*p, 3000);
    check (zero && kept && std::fabs (again.l[2999]) > 0.1f,
           "LP-15 PANIC during a layer: exact silence from the next sample, the layer stops and what it wrote is kept (1000 frames), nothing more is written, the loop is kept, STOPPED; PLAY plays it");

    auto q = fresh();
    q->play();
    const bool ended = ! q->capturing();
    feed (*q, 2 * fade);
    check (ended && q->state() == State::stopped && layered (*q) == 1000, "LP-15 PLAY during a layer: the layer ends at once (nothing more is written), then the loop stops after N3's fade");

    auto x = fresh();
    x->markAt (frames / 2);      // refused while a layer is written, as while capturing
    feed (*x, 2 * fade);
    const bool refused = x->splices().count() == 1 && x->capturing();
    x->next();
    const bool nexted = ! x->capturing();
    feed (*x, 2 * fade);
    check (refused && nexted && x->state() == State::playing && layered (*x) == 1000 + 2 * fade, "LP-15 during a layer MARK is refused, as while capturing; NEXT ends the layer at once, then acts");

    auto c = fresh();
    c->clear();
    const bool cleared = ! c->capturing();
    feed (*c, 2 * fade);
    check (cleared && c->state() == State::empty && c->capturedFrames() == 0, "LP-15 CLEAR during a layer: the layer ends at once, and the loop empties after N3's fade");
}

static void lp15Accumulation()
{
    const double fs = 48000.0;
    const size_t frames = 1024, period = periodOf (frames, fs);
    auto lp = corrected (fs);
    lp->setSpeed (speedFor (1.0));
    captureWith (*lp, frames, [] (size_t, float& l, float& r) { l = r = 0.0f; });
    run (*lp, 2 * period);
    lp->setOverdub (true);
    float a, b, low = 1.0e30f, high = -1.0e30f;
    auto pass = [&] (size_t passes, float x) { lp->capture(); for (size_t i = 0; i < passes * period; ++i) lp->process (x, x, a, b); lp->capture(); };
    auto level = [&] { low = 1.0e30f; high = -1.0e30f; for (size_t i = 0; i < period; ++i) { lp->process (0.0f, 0.0f, a, b); low = std::min ({ low, a, b }); high = std::max ({ high, a, b }); } };
    pass (8, 0.5f);
    level();
    const bool eight = near (low, 4.0f, 1.0e-4f) && near (high, 4.0f, 1.0e-4f);
    pass (200, 12.0f);
    level();
    const bool grown = std::isfinite (low) && near (low, 2404.0f, 0.01f) && near (high, 2404.0f, 0.01f);
    std::printf ("  info  LP-15 accumulation: a silent loop of %zu frames, OVERDUB on: 8 passes of 0.5 play back at %.4f; 200 more passes of 12 (an audio cable's limit) at %.2f. Each pass adds its input: there is no feedback coefficient and no limiter in the loop\n",
                 frames, 4.0, (double) high);
    check (eight && grown, "LP-15 repeated layers add up exactly and stay finite: 8 passes of 0.5 over silence play back at 4.0; 200 more of 12.0 at 2404.0, every phase");

    std::vector<float> before (2 * frames);
    for (size_t i = 0; i < frames; ++i) { before[2 * i] = frameL (*lp, i); before[2 * i + 1] = frameR (*lp, i); }
    lp->capture();
    const float bad[] = { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity() };
    for (size_t i = 0; i < 3 * period; ++i) lp->process (bad[i % 3], 0.3f, a, b);
    lp->capture();
    bool untouched = true;
    for (size_t i = 0; i < frames; ++i) untouched = untouched && frameL (*lp, i) == before[2 * i] && frameR (*lp, i) == before[2 * i + 1];
    check (untouched, "LP-15 S3 in a layer: a frame with a non-finite sample adds nothing (three passes of NaN and the infinities on one side: the reel unchanged, both sides)");

    watched = pthread_self();
    auto rt = corrected (fs);
    rt->setSpeed (speedFor (1.0));
    captureWith (*rt, 24000, [] (size_t, float& l, float& r) { l = r = 0.1f; });
    allocs = 0;
    malloc_logger = countAllocs;
    rt->setOverdub (true);
    rt->capture();
    for (size_t i = 0; i < 60000; ++i) { if (i % 9000 == 0) rt->setOverdub ((i / 9000) % 2 == 0); rt->process (0.2f, 0.2f, a, b); }
    rt->capture();
    rt->setSize (0.5f);
    rt->setDensity (1.0f);
    rt->capture();
    for (size_t i = 0; i < 30000; ++i) rt->process (0.2f, 0.2f, a, b);
    rt->panic();
    malloc_logger = nullptr;
    bool finite = true;
    for (size_t i = 0; i < rt->capturedFrames(); ++i) finite = finite && std::isfinite (frameL (*rt, i)) && std::isfinite (frameR (*rt, i));
    check (allocs.load() == 0 && finite && rt->capturedFrames() == 24000,
           "LP-15 real time: no allocation starting, switching, wrapping or ending a layer, plain and in grains (90000 samples): " + std::to_string (allocs.load()) + "; the reel finite, its length kept");
}

// Not re-typed, with the reason (LQ-03):
static const char* const kOmitted[] = {
    "util_lerp: not used by the ported code",
    "buffer_interpolation: the unbounded read is not used by the ported code (only the bounded one is)",
    "buffer_sound_on_sound, dsp_sound_on_sound: sound-on-sound's blend is not ported (Mix is fixed at 1)",
    "dsp_overdub_mode_reset: the port has no reset(); OVERDUB is a setting, set by whoever owns the loop",
    "buffer_bulk_operations: bulk copy (the module's file load and save) is not ported",
    "buffer_clear_range, splice_marker_deletion, splice_delete_all, dsp_clear_all_markers, dsp_clear_markers_* (2): deletion is not ported",
    "splice_navigation_organize, splice_pending_system, splice_organize_vs_shift_priority, dsp_organize_parameter: ORGANIZE and the pending shift are not ported (inert at Select 0; LQ-01)",
    "bitcrusher_* (6), moog_filter_* (9): the effects are not ported",
    "splice_count_* (3): the module's splice-count setting is not ported",
};

// ---- LT-02 to LT-06 and LT-09's LOOP part (MODULATION-DESIGN-REVIEW.md, section 7; D14 (B), A69): the slice trigger,
// trigger(), on the corrected port. The engine's input (its 20 ms, PANIC's hold) is the routing suite's
static float energy (const Out& o, size_t from, size_t n) { float e = 0.0f; for (size_t i = from; i < from + n && i < o.l.size(); ++i) e += o.l[i] * o.l[i] + o.r[i] * o.r[i]; return e; }
static size_t lastSound (const Out& o) { size_t k = 0; for (size_t i = 0; i < o.l.size(); ++i) if (o.l[i] != 0.0f || o.r[i] != 0.0f) k = i; return k; }
static bool silentFrom (const Out& o, size_t from) { for (size_t i = from; i < o.l.size(); ++i) if (o.l[i] != 0.0f || o.r[i] != 0.0f) return false; return true; }
static bool sameAs (const Out& a, size_t ao, const Out& b, size_t bo, size_t n)
{
    for (size_t i = 0; i < n; ++i) if (a.l[ao + i] != b.l[bo + i] || a.r[ao + i] != b.r[bo + i]) return false;
    return true;
}

static void ltSliceTrigger()
{
    const double fs = 48000.0;
    const size_t frames = 24000, fade = fadeLen (fs), period = periodOf (frames, fs), tail = 24000;
    auto fresh = [&] (float speed, float size)      // PLAYING from the splice's start (N2)
    {
        auto lp = corrected (fs);
        lp->setSpeed (speedFor (speed));
        lp->setSize (size);
        captureWith (*lp, frames, [fs] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 440.0, 0.5f); });
        return lp;
    };
    auto stopped = [&] (float speed, float size) { auto lp = fresh (speed, size); run (*lp, 3000); lp->play(); run (*lp, 2 * fade); return lp; };

    // LT-02: from STOPPED, PLAY's start sample for sample (N4's restart, N3's fade in), for the whole gene
    auto t = stopped (1.0f, 0.0f);
    const bool wasStopped = t->state() == State::stopped;
    t->trigger();
    const Out ot = run (*t, period + 2 * fade + tail);
    auto p = stopped (1.0f, 0.0f);
    p->play();
    const Out op = run (*p, period + 2 * fade + tail);
    bool envelope = true;
    for (size_t i = 0; i < fade; ++i)
    {
        const float g = 0.5f - 0.5f * std::cos (3.14159265359f * (float) (i + 1) / (float) fade);
        envelope = envelope && std::fabs (ot.l[i]) <= g * 0.5f + 1.0e-6f && std::fabs (ot.r[i]) <= g * 0.4f + 1.0e-6f;
    }
    check (wasStopped && sameAs (ot, 0, op, 0, period - fade) && envelope,
           "LT-02 from STOPPED, an event starts the current splice at its start with N3's fade in: PLAY's start sample for sample until the gene's closing fade (" + std::to_string (period - fade)
               + " samples), no sample above the fade's envelope");

    // LT-04 (D14 (B)): to the end of the gene (the splice, in the plain loop: N1), N3's fade closing it, then STOPPED; PLAY's
    // loop goes on. The closing fade is PLAY's start under N3's falling envelope, and nothing of the splice's start again
    const size_t last = lastSound (ot);
    bool closing = true;
    for (size_t i = period - fade; i < period; ++i) closing = closing && std::fabs (ot.l[i]) <= std::fabs (op.l[i]) + 1.0e-6f && std::fabs (ot.r[i]) <= std::fabs (op.r[i]) + 1.0e-6f;
    check (t->state() == State::stopped && last + fade >= period && last < period && closing && silentFrom (ot, period) && p->state() == State::playing && energy (op, period + fade, tail) > 1.0f,
           "LT-04 the plain loop: it plays the splice once (" + std::to_string (period) + " samples, the seam's period), N3's fade closing it within the period (its last sound "
               + std::to_string (last) + ", within PLAY's start's envelope), silent from the period's end, STOPPED. PLAY's start, the same until then, loops on");
    auto rv = stopped (-1.0f, 0.0f);
    rv->trigger();
    const Out orv = run (*rv, period + 2 * fade + tail);
    const size_t lastRv = lastSound (orv);
    check (rv->state() == State::stopped && lastRv + fade >= period && lastRv < period && silentFrom (orv, period) && energy (orv, period / 2, 1000) > 1.0f,
           "LT-04 in reverse (SPEED for -1): the same length, the gene measured by the distance played, not by the head's wrap (its last sound " + std::to_string (lastRv) + ")");
    // At SPEED's top (2) the period is played in half the samples, and N3's closing fade (5 ms of output, so 10 ms of the
    // splice) still ends within it: nothing of the splice's start again
    auto fw = stopped (2.0f, 0.0f);
    fw->trigger();
    const Out ofw = run (*fw, period + 2 * fade + tail);
    auto pw = stopped (2.0f, 0.0f);
    pw->play();
    const Out opw = run (*pw, period + 2 * fade + tail);
    const size_t half = (period + 1) / 2, lastFw = lastSound (ofw);
    bool under = true;
    for (size_t i = 0; i < half; ++i) under = under && std::fabs (ofw.l[i]) <= std::fabs (opw.l[i]) + 1.0e-6f && std::fabs (ofw.r[i]) <= std::fabs (opw.r[i]) + 1.0e-6f;
    check (fw->state() == State::stopped && lastFw + fade >= half && lastFw <= half && silentFrom (ofw, half + 1) && under,
           "LT-04 at SPEED's top (2): the period in " + std::to_string (half) + " samples, N3's closing fade within it (its last sound " + std::to_string (lastFw)
               + "), under PLAY's start's envelope, silent after");
    // A splice shorter than two fades' worth of it: the one-shot still sounds (at least half its period before the closing
    // fade), then STOPPED
    auto sp = corrected (fs);
    sp->setSpeed (speedFor (1.0f));
    sp->setSize (0.0f);
    captureWith (*sp, 320, [fs] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 440.0, 0.5f); });
    run (*sp, 3000);
    sp->play();
    run (*sp, 2 * fade);
    sp->trigger();
    const Out osp = run (*sp, 4000);
    check (sp->state() == State::stopped && energy (osp, 0, 400) > 1.0f && lastSound (osp) >= 120 && silentFrom (osp, 1000),
           "LT-04 a splice of 320 frames (its period 240, shorter than two fades): the one-shot sounds (its last sound " + std::to_string (lastSound (osp)) + "), then STOPPED");
    const float gene = std::min (geneSizeSamples (0.5f, (float) frames), (float) frames);
    auto gt = stopped (1.0f, 0.5f);
    gt->trigger();
    const Out ogt = run (*gt, frames + 2 * fade + tail);
    auto gp = stopped (1.0f, 0.5f);
    gp->play();
    const Out ogp = run (*gp, frames + 2 * fade + tail);
    const size_t lastGene = lastSound (ogt);
    check (gt->state() == State::stopped && (float) lastGene + 2.0f >= gene && (float) lastGene < gene + (float) fade + 1.0f && silentFrom (ogt, (size_t) gene + fade + 1)
               && sameAs (ogt, 0, ogp, 0, (size_t) gene - 1) && gp->state() == State::playing && energy (ogp, (size_t) gene + fade + 100, tail) > 1.0f,      // DENSITY 0.3: genes apart
           "LT-04 the grains (SIZE 0.5): PLAY's start until its first gene (" + std::to_string ((int) gene) + " samples) ends, then N3's fade and STOPPED (its last sound "
               + std::to_string (lastGene) + "); PLAY's start plays on");

    // LT-03: while PLAYING, N3's fade out from where it is, the event at the fade's silent end, then PLAY's start sample for sample
    auto a = fresh (1.0f, 0.0f);
    run (*a, 10000);
    auto c = fresh (1.0f, 0.0f);
    run (*c, 10000);
    a->trigger();
    const Out oa = run (*a, fade + period);
    const Out oc = run (*c, fade);
    bool falling = true;
    for (size_t i = 0; i < fade; ++i)
    {
        const float g = 0.5f - 0.5f * std::cos (3.14159265359f * (float) (fade - 1 - i) / (float) fade);
        falling = falling && near (oa.l[i], oc.l[i] * g, 1.0e-6f) && near (oa.r[i], oc.r[i] * g, 1.0e-6f);
    }
    const float step = maxStep (oa.l, 0, 3 * fade), own = maxStep (op.l, 2 * fade, period + 2 * fade + tail);      // the loop's own, its seam included
    check (falling && oa.l[fade - 1] == 0.0f && sameAs (oa, fade, op, 0, period - fade) && step <= own * 1.01f,
           "LT-03 while PLAYING: N3's fade out from the playhead (" + std::to_string (fade) + " samples, to exact silence), then PLAY's start sample for sample until the gene's closing fade; no step at the junction (at most "
               + std::to_string (step) + ", the loop's own " + std::to_string (own) + ")");

    // LT-05: EMPTY, CAPTURING and OVERDUBBING: nothing; the same calls on a PLAYING loop act (their control)
    auto e = corrected (fs);
    e->trigger();
    const Out oe = run (*e, 2 * fade);
    const bool empty = e->state() == State::empty && silentFrom (oe, 0);
    auto capture = [&] (bool events)
    {
        auto lp = corrected (fs);
        lp->capture();
        Out o;
        o.l.resize (frames); o.r.resize (frames);
        for (size_t i = 0; i < frames; ++i)
        {
            if (events && i % 997 == 0) lp->trigger();
            float x, y;
            sineIn (i, x, y, fs, 440.0, 0.5f);
            lp->process (x, y, o.l[i], o.r[i]);
        }
        const bool capturing = lp->state() == State::capturing;
        lp->capture();
        return std::make_pair (std::move (lp), capturing);
    };
    auto [cw, cwOn] = capture (true);
    auto [cn, cnOn] = capture (false);
    bool reels = cw->capturedFrames() == cn->capturedFrames();
    for (size_t i = 0; i < frames && reels; ++i) reels = frameL (*cw, i) == frameL (*cn, i) && frameR (*cw, i) == frameR (*cn, i);
    auto layer = [&] (bool events)
    {
        auto lp = fresh (1.0f, 0.0f);
        run (*lp, 5000);
        lp->setOverdub (true);
        lp->capture();
        Out o;
        o.l.resize (6000); o.r.resize (6000);
        for (size_t i = 0; i < 6000; ++i)
        {
            if (events && i % 997 == 0) lp->trigger();
            lp->process (0.3f, -0.3f, o.l[i], o.r[i]);
        }
        return std::make_pair (std::move (lp), o);
    };
    auto [lw, low] = layer (true);
    auto [ln, lon] = layer (false);
    bool layers = lw->state() == State::overdubbing && sameAs (low, 0, lon, 0, 6000);
    for (size_t i = 0; i < frames && layers; ++i) layers = frameL (*lw, i) == frameL (*ln, i) && frameR (*lw, i) == frameR (*ln, i);
    auto pc = fresh (1.0f, 0.0f), pn = fresh (1.0f, 0.0f);
    Out opc, opn;
    opc.l.resize (6000); opc.r.resize (6000); opn.l.resize (6000); opn.r.resize (6000);
    for (size_t i = 0; i < 6000; ++i) { if (i % 997 == 0) pc->trigger(); pc->process (0.0f, 0.0f, opc.l[i], opc.r[i]); pn->process (0.0f, 0.0f, opn.l[i], opn.r[i]); }
    check (empty && cwOn && cnOn && reels && layers && ! sameAs (opc, 0, opn, 0, 6000),
           "LT-05 EMPTY: an event changes nothing, silent; CAPTURING and OVERDUBBING: events every 997 samples leave the capture's frames, the layer's frames and the output identical to none. "
           "Control: the same events on a PLAYING loop change its output");

    // LT-06: an event during another's fade is dropped (no fades stacked); events 20 ms apart never step beyond the signal's own
    auto d1 = fresh (1.0f, 0.0f), d2 = fresh (1.0f, 0.0f), d3 = fresh (1.0f, 0.0f), d4 = fresh (1.0f, 0.0f);
    run (*d1, 10000); run (*d2, 10000); run (*d3, 10000); run (*d4, 10000);
    d1->trigger(); d2->trigger(); d3->trigger(); d4->trigger();
    run (*d1, fade / 2);
    run (*d2, fade / 2);
    d2->trigger();      // during the first's fade out
    run (*d3, fade + fade / 2);
    run (*d4, fade + fade / 2);
    d3->trigger();      // after the first acted: during its fade in
    const Out o1b = run (*d1, 3 * fade), o2b = run (*d2, 3 * fade), o3b = run (*d3, 3 * fade), o4b = run (*d4, 3 * fade);
    auto b = fresh (1.0f, 0.0f);
    run (*b, 10000);
    float burst = 0.0f;
    for (int k = 0; k < 50; ++k) { b->trigger(); const Out o = run (*b, 960); burst = std::max (burst, maxStep (o.l, 0, 960)); }
    check (sameAs (o1b, 0, o2b, 0, 3 * fade) && ! sameAs (o3b, 0, o4b, 0, 3 * fade) && burst <= own * 1.01f,
           "LT-06 an event while another waits for its fade is dropped: the output as with one event; one after it acted (in its fade in) acts; 50 events 20 ms apart: no step above the loop's own (at most "
               + std::to_string (burst) + ")");

    // LT-06: an event in a one-shot's closing fade is not dropped: at the fade's silent end, the splice again, PLAY's start
    auto e1 = stopped (1.0f, 0.0f);
    e1->trigger();
    run (*e1, period - fade / 2);
    const bool inFade = e1->busy();
    e1->trigger();
    const Out oe1 = run (*e1, fade + 10000);
    const size_t restartAt = fade / 2;      // the closing fade's silent end, from here
    check (inFade && e1->state() == State::playing && sameAs (oe1, restartAt, op, 0, 10000),
           "LT-06 an event in a one-shot's closing fade (" + std::to_string (fade / 2) + " samples before its end): at the fade's silent end the splice again, PLAY's start sample for sample (10000 samples); "
           "so events at the gene's own rate play every gene");
    // LT-05 there too: a layer started in a one-shot's closing fade (OVERDUB on) is OVERDUBBING, and an event then changes
    // nothing: the samples and the state as without it
    auto layered = [&] (bool event)
    {
        auto o = stopped (1.0f, 0.0f);
        o->setOverdub (true);
        o->trigger();
        run (*o, period - fade / 2);
        o->capture();
        const bool over = o->state() == State::overdubbing;
        if (event) o->trigger();
        Out out = run (*o, fade + 10000);
        return std::make_tuple (over, o->state(), out);
    };
    const auto [overA, stA, oA] = layered (false);
    const auto [overB, stB, oB] = layered (true);
    check (overA && overB && stA == stB && sameAs (oB, 0, oA, 0, fade + 10000),
           "LT-05 a layer started in a one-shot's closing fade (OVERDUB on): OVERDUBBING, and an event then changes nothing (the samples and the state as without it)");

    // LT-09, LOOP's part: what ends a one-shot. PLAY (a stop while it plays; a loop from STOPPED), NEXT, a layer, CAPTURE, CLEAR and PANIC
    auto after = [&] (auto gesture) { auto lp = stopped (1.0f, 0.0f); lp->trigger(); run (*lp, 1000); gesture (*lp); const Out o = run (*lp, period + 2 * fade + 4000); return std::make_pair (std::move (lp), o); };
    auto [q1, o1q] = after ([] (Loop& lp) { lp.play(); });
    auto [q2, o2q] = after ([] (Loop& lp) { lp.next(); });
    auto [q3, o3q] = after ([] (Loop& lp) { lp.setOverdub (true); lp.capture(); });
    auto [q4, o4q] = after ([] (Loop& lp) { lp.clear(); });
    auto [q5, o5q] = after ([] (Loop& lp) { lp.panic(); });
    q5->play();
    const Out o5p = run (*q5, period + 2 * fade + 4000);
    auto q6 = stopped (1.0f, 0.0f);
    q6->trigger();
    run (*q6, period + 2 * fade);
    const bool ended = q6->state() == State::stopped;
    q6->play();
    run (*q6, period + 2 * fade + 4000);
    auto [q7, o7q] = after ([fs] (Loop& lp) { captureWith (lp, 12000, [fs] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 220.0, 0.5f); }); });
    check (q1->state() == State::stopped && silentFrom (o1q, 2 * fade), "LT-09 PLAY during a one-shot stops it, after N3's fade (N4's toggle)");
    check (q2->state() == State::playing && energy (o2q, period + fade, 4000) > 1.0f, "LT-09 NEXT during a one-shot: the next splice (here the same) from its start, looping: NEXT is the player's, it ends the one-shot");
    check (q3->state() == State::overdubbing && energy (o3q, period + fade, 4000) > 1.0f, "LT-09 a layer started during a one-shot plays on past the gene's end, written where the loop is heard (C7.5)");
    check (q4->state() == State::empty && silentFrom (o4q, fade), "LT-09 CLEAR during a one-shot empties the loop, after N3's fade");
    check (q5->state() == State::playing && silentFrom (o5q, 0) && energy (o5p, period + fade, 4000) > 1.0f, "LT-09 PANIC during a one-shot: exact silence, STOPPED; the PLAY after it loops, the one-shot forgotten");
    check (ended && q6->state() == State::playing, "LT-09 after a one-shot has stopped by itself, PLAY starts the loop again, looping");
    check (q7->state() == State::playing && energy (o7q, period + fade, 4000) > 1.0f, "LT-09 CAPTURE during a one-shot replaces the loop, which then loops (N2)");
}

// ---- LT-11 to LT-15, LOOP's part (A72; OD-9, OD-10): NEXT and MARK from their trigger inputs (next (false), mark()), and
// the slice trigger with them, in one interval or while they wait for N3's fade. Two splices told apart by their level:
// 0.25 in the first, 0.5 in the second (the plain loop plays a constant exactly; the grains are told by the playhead)
static bool near (float x, float want) { return std::fabs (x - want) < 1.0e-4f; }
static void ltNextMarkTriggers()
{
    const double fs = 48000.0;
    const size_t half = 12000, fade = fadeLen (fs), period = periodOf (half, fs);
    auto two = [&] (float size, bool stopped)      // two splices, the first current; PLAYING it from its start, or STOPPED
    {
        auto lp = corrected (fs);
        lp->setSpeed (speedFor (1.0));
        lp->setSize (size);
        captureWith (*lp, 2 * half, [] (size_t i, float& l, float& r) { l = r = i < half ? 0.25f : 0.5f; });
        lp->play();
        run (*lp, 2 * fade);      // STOPPED: a marker acts at once
        lp->markAt (half);
        if (! stopped) { lp->play(); run (*lp, 2 * fade); }
        return lp;
    };

    // LT-11: from STOPPED, a NEXT from the input moves to the next splice and stays silent; on an EMPTY LOOP, nothing
    auto s = two (0.0f, true);
    s->next (false);
    const Out os = run (*s, 10000);
    auto e = corrected (fs);
    e->next (false);
    const Out oe = run (*e, 1000);
    check (s->splices().count() == 2 && s->splices().current() == 1 && s->state() == State::stopped && silentFrom (os, 0) && e->state() == State::empty && silentFrom (oe, 0),
           "LT-11 from STOPPED, NEXT from its input: the next splice, still STOPPED, every sample 0.0 (no PANIC hold needed: it starts nothing); EMPTY: nothing");

    // LT-12: CAPTURING and OVERDUBBING drop it; the user's NEXT ends a layer (the control)
    auto c = two (0.0f, false);
    c->capture();      // a new loop's capture
    run (*c, 1000);
    c->next (false);
    run (*c, 1000);
    auto o = two (0.0f, false), u = two (0.0f, false);
    o->setOverdub (true); u->setOverdub (true);
    o->capture(); u->capture();      // a layer each
    run (*o, 1000); run (*u, 1000);
    o->next (false); u->next();
    run (*o, 1000); run (*u, 1000);
    check (c->state() == State::capturing && c->capturedFrames() == 2000 && o->state() == State::overdubbing && o->splices().current() == 0 && u->state() == State::playing,
           "LT-12 CAPTURING and OVERDUBBING: a NEXT from its input changes nothing (the capture goes on, 2000 frames; the layer goes on, the splice kept); the user's NEXT ends the layer (control)");

    // LT-13 (OD-9): in a one-shot, a NEXT from its input moves to the next splice after N3's fade and the one-shot goes on
    // there: one gene of the new splice from its start, then STOPPED. The user's NEXT ends the one-shot (LT-09)
    auto q = two (0.0f, true), qu = two (0.0f, true);
    q->trigger(); qu->trigger();
    run (*q, 2000); run (*qu, 2000);
    q->next (false); qu->next();
    const Out oq = run (*q, fade + 2 * fade + 100);      // its fade out, the shift, its fade in
    const bool moved = q->splices().current() == 1 && near (oq.l.back(), 0.5f) && q->state() == State::playing;
    run (*q, period - 3 * fade - 1200);
    const bool still = q->state() == State::playing;      // the new splice's gene, not what was left of the old one's
    run (*q, 3 * fade + 2000);
    const Out oqu = run (*qu, 3 * fade + period + 2000);
    check (moved && still && q->state() == State::stopped && qu->state() == State::playing && energy (oqu, oqu.l.size() - 2000, 2000) > 1.0f,
           "LT-13 in a one-shot, a NEXT from its input: after N3's fade the next splice from its start (0.5), playing its gene (still PLAYING "
           + std::to_string (period - 1100) + " samples on), then STOPPED; the user's NEXT ends the one-shot, LOOP looping (LT-09)");

    // LT-14 (OD-9): a slice event in the interval of a NEXT, or while a NEXT or MARK waits for N3's fade: at the fade's
    // silent end the new splice from its start, as a one-shot. The plain loop (where NEXT and MARK wait) and the grains
    auto p = two (0.0f, false), pu = two (0.0f, false), pm = two (0.0f, false);
    run (*p, 3000); run (*pu, 3000); run (*pm, 3000);
    p->next (false); p->trigger();      // one interval
    pu->next(); run (*pu, fade / 2); pu->trigger();      // the user's NEXT, the event in its fade
    pm->markAt (6000); pm->trigger();
    const Out op = run (*p, 2 * fade + 100), opu = run (*pu, 2 * fade + 100);
    run (*pm, 2 * fade + 100);
    const bool newSplice = p->splices().current() == 1 && near (op.l.back(), 0.5f) && pu->splices().current() == 1 && near (opu.l.back(), 0.5f)
                           && pm->splices().count() == 3 && pm->splices().current() == 0 && pm->state() == State::playing;
    run (*p, period + 2 * fade); run (*pu, period + 2 * fade); run (*pm, periodOf (6000, fs) + 2 * fade);
    auto g = two (0.5f, false);
    run (*g, 3000);
    g->next (false); g->trigger();
    run (*g, 2 * fade + 200);
    const bool there = g->splices().current() == 1 && g->playhead() >= (double) half && g->playhead() < (double) (2 * half);
    run (*g, 30000);
    check (newSplice && p->state() == State::stopped && pu->state() == State::stopped && pm->state() == State::stopped && there && g->state() == State::stopped,
           "LT-14 a slice event with a NEXT from its input in one interval, in the fade of the user's NEXT, or with a MARK waiting: at the fade's end the new splice (0.5; MARK's shortened first) "
           "from its start, one gene, then STOPPED; the grains likewise (the playhead in the new splice)");

    // LT-15 (OD-10): MARK's limits as they stand. 16 splices at most (S2), then refused; a mark on a boundary, or twice at
    // one frame, adds one; one frame apart is allowed (no minimum beyond a frame); refused while recording and when EMPTY
    auto m = two (0.0f, true);
    for (int k = 1; k <= 30; ++k) m->markAt ((size_t) (700 * k + 1));
    const bool cap = m->splices().count() == Splices::kMax;
    auto r = two (0.0f, true);
    r->markAt (half); r->markAt (500); r->markAt (500);
    const bool once = r->splices().count() == 3;
    r->markAt (501);
    const bool frame = r->splices().count() == 4;
    auto w = two (0.0f, false);
    w->setOverdub (true); w->capture();
    w->markAt (6000);
    auto n = two (0.0f, false);
    n->capture();
    run (*n, 2000);
    n->markAt (1000);
    auto z = corrected (fs);
    z->markAt (10);
    check (cap && once && frame && w->splices().count() == 2 && n->splices().count() == 1 && z->splices().count() == 0,
           "LT-15 MARK: at most 16 splices (30 marks, 16 kept); on a boundary or twice at one frame, one marker; one frame apart, two (no minimum spacing beyond a frame); "
           "refused while OVERDUBBING or CAPTURING, and on an EMPTY LOOP");
}

// CM-01 to CM-08 (docs/p1/LOOP.md, section 13; A74): CLEAR MARKERS, LOOP's own part. A second of a 220 Hz sine in four splices
static void cmClearMarkers()
{
    const double fs = 48000.0;
    const size_t whole = 48000, quarter = 12000, fade = fadeLen (fs);
    auto sine = [=] (size_t i, float& l, float& r) { sineIn (i, l, r, fs, 220.0, 0.25f); };
    // Four splices, the third current; PLAYING it, a while in, or STOPPED
    auto four = [&] (float size, float density, float scan, double ratio, bool playing)
    {
        auto lp = corrected (fs);
        lp->setSpeed (speedFor (ratio)); lp->setSize (size); lp->setDensity (density); lp->setScan (scan);
        captureWith (*lp, whole, sine);
        lp->play();
        run (*lp, 2 * fade);
        for (size_t i = 1; i < 4; ++i) lp->markAt (i * quarter);
        lp->next (false); lp->next (false);
        if (playing) { lp->play(); run (*lp, 5000); }
        return lp;
    };
    auto samples = [] (const Loop& lp) { std::vector<float> v; for (size_t i = 0; i < lp.capturedFrames(); ++i) { v.push_back (frameL (lp, i)); v.push_back (frameR (lp, i)); } return v; };
    auto whole1 = [&] (const Loop& lp) { const auto& s = lp.splices(); return s.count() == 1 && s.current() == 0 && s.at (0)->start == 0 && s.at (0)->end == whole && lp.capturedFrames() == whole; };
    const float own = (float) (0.25 * 2.0 * M_PI * 220.0 / fs);      // the material's largest step at speed 1

    // CM-01, CM-03: STOPPED
    {
        auto lp = four (0.0f, 0.3f, 0.0f, 1.0, false);
        const auto before = samples (*lp);
        const uint32_t revision = lp->splices().revision();
        const bool made = lp->splices().count() == 4 && lp->splices().current() == 2 && lp->state() == State::stopped;
        lp->clearMarkers();
        const Out o = run (*lp, whole);
        check (made && whole1 (*lp) && samples (*lp) == before && lp->splices().revision() != revision && lp->state() == State::stopped && silentFrom (o, 0),
               "CM-01, CM-03 STOPPED, four splices: one is left, the whole recording, current; every sample kept; still STOPPED, 1 s silent");
    }
    // CM-02: PLAYING the plain loop, forward and back: one dip of N3's fades, and the playhead goes on from its place
    for (const double ratio : { 1.0, -1.0 })
    {
        auto lp = four (0.0f, 0.3f, 0.0f, ratio, true);
        const auto before = samples (*lp);
        lp->clearMarkers();
        Out o;
        size_t jumps = 0, wrong = 0;
        double was = lp->playhead();
        for (size_t i = 0; i < whole; ++i)
        {
            float l, r;
            lp->process (0.0f, 0.0f, l, r);
            o.l.push_back (l); o.r.push_back (r);
            const double now = lp->playhead();
            jumps += std::fabs (now - was - ratio) > 1.0e-6;
            was = now;
            const double p = now;
            if (i > 2 * fade && p >= (double) fade && p < (double) (whole - fade)) wrong += l != frameL (*lp, (size_t) p);      // at speed 1, the reel's own frames
        }
        const size_t dip = (size_t) std::count_if (o.l.begin(), o.l.begin() + 3 * (long) fade, [] (float x) { return std::fabs (x) < 1.0e-7f; });
        check (whole1 (*lp) && samples (*lp) == before && lp->state() == State::playing && jumps == 1 && wrong == 0 && maxStep (o.l, 0, whole) <= 1.25f * own && dip < 2 * fade,
               "CM-02 PLAYING, the plain loop at speed " + std::to_string (ratio) + ": the playhead goes on from its place (" + std::to_string (jumps) + " jump: the recording's end; " + std::to_string (wrong)
               + " samples not the reel's), the largest step " + std::to_string (maxStep (o.l, 0, whole) / own) + " of the material's");
    }
    // CM-02: PLAYING grains: at once, each grain where it was
    for (const float density : { 0.1f, 0.5f, 0.9f })
        for (const float scan : { 0.0f, 0.4f })
        {
            auto lp = four (0.3f, density, scan, 1.0, true);
            const Out was = run (*lp, 9600);
            double p0[Loop::kVoices], p1[Loop::kVoices];
            float w0[Loop::kVoices], w1[Loop::kVoices];
            lp->grainsView (p0, w0);
            lp->clearMarkers();
            Out o = was;
            for (size_t i = 0; i < 2 * fade; ++i)
            {
                float l, r;
                lp->process (0.0f, 0.0f, l, r);
                o.l.push_back (l);
                if (i == 0) lp->grainsView (p1, w1);
            }
            double moved = 0.0;
            for (int v = 0; v < Loop::kVoices; ++v) if (w0[v] > 0.01f && w1[v] > 0.01f) moved = std::max (moved, std::fabs (p1[v] - p0[v]));
            const float loops = maxStep (was.l, 0, was.l.size()), here = maxStep (o.l, was.l.size() - 1, o.l.size());
            check (whole1 (*lp) && lp->state() == State::playing && moved <= 2.5 && here <= 1.25f * loops,
                   "CM-02 PLAYING grains, DENSITY " + std::to_string (density) + ", SCAN " + std::to_string (scan) + ": each grain where it was (moved " + std::to_string (moved)
                   + " frames in a sample), the largest step " + std::to_string (here / loops) + " of the loop's own");
        }
    // CM-04: without a marker, nothing: 40 of them change no sample
    for (const float size : { 0.0f, 0.3f })
    {
        auto a = corrected (fs), b = corrected (fs);
        for (Loop* lp : { a.get(), b.get() }) { lp->setSpeed (speedFor (1.0)); lp->setSize (size); lp->setDensity (0.5f); captureWith (*lp, whole, sine); }
        size_t differ = 0;
        for (int k = 0; k < 40; ++k)
        {
            b->clearMarkers();
            const Out x = run (*a, 1000), y = run (*b, 1000);
            for (size_t i = 0; i < 1000; ++i) differ += x.l[i] != y.l[i] || x.r[i] != y.r[i];
        }
        check (differ == 0, std::string ("CM-04 no marker, ") + (size == 0.0f ? "the plain loop" : "grains") + ": 40 of them change no sample (" + std::to_string (differ) + ")");
    }
    // CM-05: EMPTY, CAPTURING and OVERDUBBING: nothing, and nothing queued
    {
        auto e = corrected (fs);
        e->clearMarkers();
        const Out oe = run (*e, 1000);
        bool same = e->state() == State::empty && silentFrom (oe, 0);
        for (const bool layer : { false, true })
        {
            auto a = four (0.0f, 0.3f, 0.0f, 1.0, true), b = four (0.0f, 0.3f, 0.0f, 1.0, true);
            for (Loop* lp : { a.get(), b.get() })
            {
                lp->setOverdub (layer);
                lp->capture();
                float l, r;
                for (int i = 0; i < 9000; ++i)
                {
                    if (lp == b.get() && i % 1000 == 500) lp->clearMarkers();
                    lp->process (0.1f, 0.05f, l, r);
                }
                lp->capture();
                run (*lp, 4 * fade);
            }
            same = same && a->splices().count() == b->splices().count() && a->splices().count() == (layer ? 4 : 1) && a->capturedFrames() == b->capturedFrames() && samples (*a) == samples (*b);
        }
        check (same, "CM-05 EMPTY, CAPTURING and OVERDUBBING: nothing changes and nothing waits for the recording's end; what is recorded is the same");
    }
    // CM-06: PANIC
    {
        auto lp = four (0.0f, 0.3f, 0.0f, 1.0, true);
        lp->panic();
        lp->clearMarkers();
        const Out o = run (*lp, 4800);
        auto mid = four (0.0f, 0.3f, 0.0f, 1.0, true);
        mid->clearMarkers();
        run (*mid, 50);
        mid->panic();
        const Out q = run (*mid, 4800);
        check (whole1 (*lp) && lp->state() == State::stopped && silentFrom (o, 0) && whole1 (*mid) && mid->state() == State::stopped && silentFrom (q, 0),
               "CM-06 after PANIC: the markers go and LOOP stays STOPPED, silent; PANIC in its fade: the markers are gone, silence at once");
    }
    // CM-07: in the order pressed
    {
        auto before = four (0.0f, 0.3f, 0.0f, 1.0, true), after = four (0.0f, 0.3f, 0.0f, 1.0, true), next = four (0.0f, 0.3f, 0.0f, 1.0, true);
        before->markAt (30000); before->clearMarkers(); run (*before, 4 * fade);
        after->clearMarkers(); after->markAt (30000); run (*after, 4 * fade);
        next->clearMarkers(); next->next(); run (*next, 2 * fade);
        const auto& s = after->splices();
        check (whole1 (*before) && s.count() == 2 && s.at (0)->end == 30000 && s.at (1)->end == whole && whole1 (*next) && next->playhead() < (double) (2 * fade),
               "CM-07 a MARK before it is removed, one after it stays; NEXT after it plays the whole recording from its start (the playhead at " + std::to_string (next->playhead()) + ")");
    }
    // CM-08: slices. An event with it plays the whole recording once, from PLAYING and from STOPPED; a slice already playing
    // plays on to the recording's end
    {
        auto soundsFor = [&] (Loop& lp) { size_t n = 0; float l, r; while (lp.state() == State::playing && n < 3 * whole) { lp.process (0.0f, 0.0f, l, r); ++n; } return n; };
        auto playing = four (0.0f, 0.3f, 0.0f, 1.0, true), stopped = four (0.0f, 0.3f, 0.0f, 1.0, false), slice = four (0.0f, 0.3f, 0.0f, 1.0, false);
        playing->clearMarkers(); playing->trigger();
        const size_t a = soundsFor (*playing);
        stopped->clearMarkers(); stopped->trigger();
        const size_t b = soundsFor (*stopped);
        slice->trigger(); run (*slice, 3000); slice->clearMarkers();
        const size_t c = soundsFor (*slice), left = whole - (2 * quarter + 3000);
        auto about = [&] (size_t n, size_t of) { return n + 3 * fade >= of && n <= of + 3 * fade; };
        check (whole1 (*playing) && about (a, whole) && about (b, whole) && about (c, left) && whole1 (*slice),
               "CM-08 a slice event with it: the whole recording once (" + std::to_string (a) + " samples from PLAYING, " + std::to_string (b) + " from STOPPED, of " + std::to_string (whole)
               + "); a slice already playing: on to the recording's end (" + std::to_string (c) + ", of " + std::to_string (left) + " left)");
    }
}

int main()
{
    std::printf ("LOOP LQ-03: upstream's tests (vcv-tapestry 48517c8, src/tests/test_tapestry.cpp) re-typed against the port, corrections off\n");
    test ("util_clamp", utilClamp);
    test ("util_hann_window", utilHannWindow);
    test ("util_cubic_interpolate", utilCubicInterpolate);
    test ("util_varispeed_calculation", utilVarispeedCalculation);
    test ("util_fast_random", utilFastRandom);
    test ("buffer_basic_operations", bufferBasicOperations);
    test ("buffer_bounded_interpolation", bufferBoundedInterpolation);
    test ("splice_initialization", spliceInitialization);
    test ("splice_marker_creation", spliceMarkerCreation);
    test ("splice_navigation_shift", spliceNavigationShift);
    test ("splice_extend_for_recording", spliceExtendForRecording);
    test ("grain_basic_setup", grainBasicSetup);
    test ("grain_stopped_mode", grainStoppedMode);
    test ("grain_retrigger", grainRetrigger);
    test ("grain_slide_parameter", grainSlideParameter);
    test ("grain_reverse_playback", grainReversePlayback);
    test ("grain_multiple_voices", grainMultipleVoices);
    test ("grain_position_wrapping", grainPositionWrapping);
    test ("edge_empty_splice", edgeEmptySplice);
    test ("dsp_initialization", dspInitialization);
    test ("dsp_basic_recording", dspBasicRecording);
    test ("dsp_playback_basic", dspPlaybackBasic);
    test ("dsp_varispeed_stopped", dspVarispeedStopped);
    test ("dsp_splice_creation", dspSpliceCreation);
    test ("dsp_shift_navigation", dspShiftNavigation);
    test ("dsp_morph_parameter", dspMorphParameter);
    test ("dsp_slide_parameter", dspSlideParameter);
    test ("dsp_gene_size_parameter", dspGeneSizeParameter);
    test ("dsp_clear_operations", dspClearOperations);
    test ("edge_max_splices", edgeMaxSplices);
    test ("edge_buffer_boundaries", edgeBufferBoundaries);
    test ("stress_continuous_playback", stressContinuousPlayback);
    test ("dsp_overdub_mode_default_off", dspOverdubModeDefaultOff);
    test ("dsp_overdub_mode_toggle", dspOverdubModeToggle);
    test ("dsp_overdub_mode_replace_behavior", dspOverdubModeReplaceBehavior);
    test ("dsp_overdub_mode_keep_existing", dspOverdubModeKeepExisting);
    for (const char* o : kOmitted)
        std::printf ("  omitted  %s\n", o);
    std::printf ("LOOP LP and LQ-04: the corrected port (Corrections::all())\n");
    testLP ("CM-01 to CM-08 CLEAR MARKERS (A74)", cmClearMarkers);
    testLP ("LP-01 capture is sample-accurate", lp01CaptureSampleAccurate);
    testLP ("LP-02 the cap; 0 and 1 frames", lp02Cap);
    testLP ("LP-03 replace, CLEAR and PANIC", lp03ReplaceClearPanic);
    testLP ("LP-06 rate; LD8's same-rate prepare", lp06Rate);
    testLP ("LP-07 the seam", lp07Seam);
    testLP ("LP-08 speed and reverse", lp08Speed);
    testLP ("LP-09 splices", lp09Splices);
    testLP ("LP-10 bounds", lp10Bounds);
    testLP ("LQ-04 real time", lq04RealTime);
    testLP ("LP-15 OVERDUB: a layer is heard where it was played", lp15Layers);
    testLP ("LP-15 OVERDUB: the switch alone; an empty loop; off replaces", lp15ToggleAlone);
    testLP ("LP-15 OVERDUB: the splice's bounds; from STOPPED", lp15Bounds);
    testLP ("LP-15 OVERDUB: PANIC and the transport", lp15Transport);
    testLP ("LP-15 OVERDUB: accumulation, S3 and real time", lp15Accumulation);
    testLP ("LT-02 to LT-06, LT-09: the slice trigger (A69)", ltSliceTrigger);
    testLP ("LT-11 to LT-15: NEXT and MARK from their inputs, and the slice trigger with them (A72)", ltNextMarkTriggers);
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

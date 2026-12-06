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

// Not re-typed, with the reason (LQ-03):
static const char* const kOmitted[] = {
    "util_lerp: not used by the ported code",
    "buffer_interpolation: the unbounded read is not used by the ported code (only the bounded one is)",
    "buffer_sound_on_sound, dsp_sound_on_sound, dsp_overdub_mode_* (5): overdub and sound-on-sound are not ported",
    "buffer_bulk_operations: bulk copy (the module's file load and save) is not ported",
    "buffer_clear_range, splice_marker_deletion, splice_delete_all, dsp_clear_all_markers, dsp_clear_markers_* (2): deletion is not ported",
    "splice_navigation_organize, splice_pending_system, splice_organize_vs_shift_priority, dsp_organize_parameter: ORGANIZE and the pending shift are not ported (inert at Select 0; LQ-01)",
    "bitcrusher_* (6), moog_filter_* (9): the effects are not ported",
    "splice_count_* (3): the module's splice-count setting is not ported",
};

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
    for (const char* o : kOmitted)
        std::printf ("  omitted  %s\n", o);
    std::printf ("LOOP LP and LQ-04: the corrected port (Corrections::all())\n");
    testLP ("LP-01 capture is sample-accurate", lp01CaptureSampleAccurate);
    testLP ("LP-02 the cap; 0 and 1 frames", lp02Cap);
    testLP ("LP-03 replace, CLEAR and PANIC", lp03ReplaceClearPanic);
    testLP ("LP-06 rate; LD8's same-rate prepare", lp06Rate);
    testLP ("LP-07 the seam", lp07Seam);
    testLP ("LP-08 speed and reverse", lp08Speed);
    testLP ("LP-09 splices", lp09Splices);
    testLP ("LP-10 bounds", lp10Bounds);
    testLP ("LQ-04 real time", lq04RealTime);
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

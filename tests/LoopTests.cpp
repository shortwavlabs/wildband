// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Stephane P. Pericat
//
// LOOP (docs/p1/LOOP.md): the gates that need no Tapestry. ctest: wildband_loop_tests.
// LQ-03: upstream's own unit tests of the ported behaviour (vcv-tapestry 48517c8, src/tests/test_tapestry.cpp, the
// owner's), re-typed against the port with corrections off, every assertion of a selected test kept as a counted check
// unless it is listed below with its reason. Upstream's GrainEngine and TapestryDSP are one class here (loop::Loop), so
// their tests drive it through its knobs and actions; where a test set an engine state no knob gives (a speed of exactly
// x1, an overlap of exactly 1), the nearest knob value is used and named.
#include "../src/Loop.h"

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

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
    reel.readBounded (0.0, 0, 1, l, r);      // upstream reads frame 0 without interpolation: here a 1-frame region, exact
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
    reel.readBounded (10.0, 5, 15, l, r);
    check (near (l, 10.0f, kEpsilon), "within [5, 15) at 10");
    reel.readBounded (14.5, 5, 15, l, r);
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
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

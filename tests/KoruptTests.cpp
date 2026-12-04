// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Stephane P. Pericat
//
// KORUPT (docs/p1/KORUPT.md): the gates that need neither Tapestry nor the Rack SDK. ctest: wildband_korupt_tests.
// KQ-03: upstream's own unit tests (vcv-tapestry 48517c8, src/tests/test_korupt.cpp, the owner's), re-typed against the
// port with every assertion kept (they used assert, which a Release build drops; here each is a counted check).
// KQ-04, KQ-05: the corrections C1 to C3, each switched on its own.
#include "../src/Korupt.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

using namespace korupt;

static int checks = 0, failures = 0;
static void check (bool ok, const std::string& what) { ++checks; failures += ! ok; if (! ok) std::printf ("  FAIL  %s\n", what.c_str()); }
static void test (const char* name, void (*body)()) { const int before = failures; body(); std::printf ("  %s  KQ-03 %s\n", failures == before ? "pass" : "FAIL", name); }
static void test4 (const char* name, void (*body)()) { const int before = failures; body(); std::printf ("  %s  %s\n", failures == before ? "pass" : "FAIL", name); }

static Result runSquareInput (Core& engine, const Params& params, int sample)
{
    const int phase = sample % 120;
    const bool high = phase < 60;
    const bool rising = phase == 0;
    const float input = high ? 1.f : -1.f;
    return engine.process (input, rising, high, params);
}

static void intervalTables()
{
    for (int i = 0; i < 8; i++)
    {
        check (Core::oscillatorMultiplierForProgram (i) == i + 1, "multiplier table");
        check (Core::subharmonicDivisorForProgram (i) == i + 2, "divisor table");
    }
    check (Core::oscillatorMultiplierForProgram (-8) == 1, "multiplier below");
    check (Core::oscillatorMultiplierForProgram (99) == 8, "multiplier above");
    check (Core::subharmonicDivisorForProgram (-8) == 2, "divisor below");
    check (Core::subharmonicDivisorForProgram (99) == 9, "divisor above");
}

static void audioPotLaw()
{
    check (Core::audioPotLaw (0.f) == 0.f, "pot law at 0");
    check (Core::audioPotLaw (1.f) == 1.f, "pot law at 1");
    check (Core::audioPotLaw (0.5f) < 0.5f, "pot law is audio taper");
    check (Core::audioPotLaw (1.f) * 3.f > Core::audioPotLaw (1.f), "pot law positive");
}

static void inputStageConditioning()
{
    InputStage inputStage;
    inputStage.setSampleRate (48000.f);
    inputStage.reset();
    float minComparator = 1.f, maxComparator = -1.f, maxEnvelope = 0.f;
    bool finite = true;
    for (int i = 0; i < 48000; i++)
    {
        const float phase = static_cast<float> (i) * 6.28318530718f * 110.f / 48000.f;
        const Conditioned c = inputStage.process (std::sin (phase) * 0.65f);
        finite = finite && std::isfinite (c.audio) && std::isfinite (c.comparator) && std::isfinite (c.envelope);
        minComparator = std::min (minComparator, c.comparator);
        maxComparator = std::max (maxComparator, c.comparator);
        maxEnvelope = std::max (maxEnvelope, c.envelope);
    }
    check (finite, "conditioned outputs finite");
    check (minComparator < -0.2f, "comparator swings low");
    check (maxComparator > 0.2f, "comparator swings high");
    check (maxEnvelope > 0.1f, "envelope rises");
}

static void counter4024()
{
    Counter4024 counter;
    counter.reset();
    check (! counter.outputHigh (0), "4024 starts low");
    check (! counter.outputRising (0), "4024 no edge at start");
    counter.clock();
    check (counter.outputHigh (0), "4024 bit 0 high");
    check (counter.outputRising (0), "4024 bit 0 rises");
    check (! counter.outputHigh (1), "4024 bit 1 low");
    counter.clock();
    check (! counter.outputHigh (0), "4024 bit 0 low again");
    check (! counter.outputRising (0), "4024 bit 0 no edge");
    check (counter.outputHigh (1), "4024 bit 1 high");
    check (counter.outputRising (1), "4024 bit 1 rises");
    for (int i = 0; i < 2; i++)
        counter.clock();
    check (counter.outputHigh (2), "4024 bit 2 high");
    check (counter.outputRising (2), "4024 bit 2 rises");
}

static void counter4017()
{
    Counter4017 counter;
    counter.reset();
    check (counter.decodedOutput() < 0.f, "4017 starts low");
    check (! counter.clock (3), "4017 1 of 3");
    check (counter.decodedOutput() < 0.f, "4017 low");
    check (! counter.clock (3), "4017 2 of 3");
    check (counter.decodedOutput() < 0.f, "4017 low");
    check (counter.clock (3), "4017 3 of 3 decodes");
    check (counter.decodedOutput() > 0.f, "4017 high");
    check (! counter.clock (3), "4017 next");
    check (counter.decodedOutput() < 0.f, "4017 low again");
    check (! counter.clock (5), "4017 reset changed, 1 of 5");
    check (! counter.clock (5), "4017 2 of 5");
    check (! counter.clock (5), "4017 3 of 5");
    check (! counter.clock (5), "4017 4 of 5");
    check (counter.clock (5), "4017 5 of 5 decodes");
    check (counter.decodedOutput() > 0.f, "4017 high");
}

static void silenceStaysFinite()
{
    Core engine;
    engine.setSampleRate (48000.f);
    engine.reset();
    Params params;
    bool ok = true;
    for (int i = 0; i < 48000; i++)
    {
        const Result r = engine.process (0.f, false, false, params);
        ok = ok && std::isfinite (r.mixed) && std::isfinite (r.lock) && std::abs (r.mixed) < 0.05f;
    }
    check (ok, "silence into the core: finite, |mixed| < 0.05");
}

static void drivenInputProducesVoices()
{
    Core engine;
    engine.setSampleRate (48000.f);
    engine.reset();
    Params params;
    params.oscillatorProgram = 4;
    params.subharmonicProgram = 2;
    params.rate = 0.65f;
    int oscillatorTransitions = 0, subTransitions = 0;
    float lastOscillator = 0.f, lastSubharmonic = 0.f;
    for (int i = 0; i < 48000; i++)
    {
        const Result r = runSquareInput (engine, params, i);
        if (i > 0 && r.oscillator * lastOscillator < 0.f) oscillatorTransitions++;
        if (i > 0 && r.subharmonic * lastSubharmonic < 0.f) subTransitions++;
        lastOscillator = r.oscillator;
        lastSubharmonic = r.subharmonic;
    }
    check (oscillatorTransitions > 20, "oscillator voice moves");
    check (subTransitions > 5, "subharmonic voice moves");
}

static void voiceMixControlsGateMixedOutput()
{
    Params mutedParams;
    mutedParams.squareMix = 0.f;
    mutedParams.subharmonicMix = 0.f;
    mutedParams.oscillatorMix = 0.f;
    mutedParams.level = 1.f;
    Params squareParams = mutedParams;
    squareParams.squareMix = 1.f;
    Core mutedEngine, squareEngine;
    mutedEngine.setSampleRate (48000.f);
    mutedEngine.reset();
    squareEngine.setSampleRate (48000.f);
    squareEngine.reset();
    float mutedPeak = 0.f, squarePeak = 0.f, isolatedSquarePeak = 0.f;
    for (int i = 0; i < 48000; i++)
    {
        const Result muted = runSquareInput (mutedEngine, mutedParams, i);
        const Result square = runSquareInput (squareEngine, squareParams, i);
        mutedPeak = std::max (mutedPeak, std::abs (muted.mixed));
        squarePeak = std::max (squarePeak, std::abs (square.mixed));
        isolatedSquarePeak = std::max (isolatedSquarePeak, std::abs (square.square));
    }
    check (mutedPeak < 0.001f, "all mixes at 0: silent");
    check (isolatedSquarePeak > 0.75f, "square voice present");
    check (squarePeak > 0.2f, "square mix reaches the output");
}

static void extremeParamsStayFiniteAndBounded()
{
    Core engine;
    engine.setSampleRate (48000.f);
    engine.reset();
    Params params;
    params.level = 12.f;
    params.squareMix = -4.f;
    params.oscillatorMix = 9.f;
    params.subharmonicMix = 6.f;
    params.rate = 5.f;
    params.oscillatorProgram = 99;
    params.oscillatorRoot = 99;
    params.subharmonicProgram = -99;
    params.subharmonicRoot = 99;
    params.vibratoMode = true;
    bool ok = true;
    for (int i = 0; i < 48000; i++)
    {
        const Result r = runSquareInput (engine, params, i);
        ok = ok && std::isfinite (r.mixed) && std::isfinite (r.square) && std::isfinite (r.oscillator) && std::isfinite (r.subharmonic)
                && std::isfinite (r.lock) && std::isfinite (r.tracking) && std::isfinite (r.glitch) && std::abs (r.mixed) <= 1.3501f
                && r.lock >= 0.f && r.lock <= 1.f && r.tracking >= 0.f && r.tracking <= 1.f && r.glitch >= 0.f && r.glitch <= 1.f;
    }
    check (ok, "extreme parameters: finite and bounded");
}

static void inputRootChoiceAffectsSubharmonicVoice()
{
    Params inputRootParams;
    inputRootParams.subharmonicMix = 1.f;
    inputRootParams.subharmonicProgram = 0;
    inputRootParams.subharmonicRoot = 0;
    inputRootParams.oscillatorProgram = 7;
    inputRootParams.rate = 0.8f;
    Params oscillatorRootParams = inputRootParams;
    oscillatorRootParams.subharmonicRoot = 1;
    Core inputRootEngine, oscillatorRootEngine;
    inputRootEngine.setSampleRate (48000.f);
    inputRootEngine.reset();
    oscillatorRootEngine.setSampleRate (48000.f);
    oscillatorRootEngine.reset();
    float differenceSum = 0.f;
    for (int i = 0; i < 48000; i++)
    {
        const Result a = runSquareInput (inputRootEngine, inputRootParams, i);
        const Result b = runSquareInput (oscillatorRootEngine, oscillatorRootParams, i);
        if (i > 24000) differenceSum += std::abs (a.subharmonic - b.subharmonic);
    }
    check (differenceSum > 500.f, "subharmonic root changes the voice");
}

static void trackingFollowsInputEnvelope()
{
    Core engine;
    engine.setSampleRate (48000.f);
    engine.reset();
    Params params;
    float drivenTracking = 0.f;
    bool finite = true;
    for (int i = 0; i < 240000; i++)
    {
        Result r;
        if (i < 48000)
        {
            r = runSquareInput (engine, params, i);
            if (i > 24000) drivenTracking = std::max (drivenTracking, r.tracking);
        }
        else
            r = engine.process (0.f, false, false, params);
        finite = finite && std::isfinite (r.tracking);
    }
    const Result silent = engine.process (0.f, false, false, params);
    check (finite, "tracking finite");
    check (drivenTracking > 0.95f, "tracking rises when driven");
    check (silent.tracking < 0.05f, "tracking falls on silence into the core");
}

// ---- the corrections (KORUPT.md section 3), on korupt::Channel, the module's path

static float sine (int i, float fs, float hz, float level) { return level * (float) std::sin (2.0 * M_PI * hz * i / fs); }

/** KQ-04: glide (the default), RATE 0.35, 48 kHz, 220 Hz at 0.5, two seconds. */
static void c1LeakMovesTheLoop()
{
    struct Span { float capMin = 1e9f, capMax = -1e9f, vcoMin = 1e9f, vcoMax = -1e9f; };
    auto run = [] (Corrections k)
    {
        Channel ch;
        ch.corrections = k;
        ch.prepare (48000.f);
        ch.reset();
        Span s;
        for (int i = 0; i < 2 * 48000; ++i)
        {
            ch.process (sine (i, 48000.f, 220.f, 0.5f));
            if (i < 4800) continue;
            s.capMin = std::min (s.capMin, ch.core().loopCapacitor()); s.capMax = std::max (s.capMax, ch.core().loopCapacitor());
            s.vcoMin = std::min (s.vcoMin, ch.core().vcoFrequency()); s.vcoMax = std::max (s.vcoMax, ch.core().vcoFrequency());
        }
        return s;
    };
    const Span off = run ({}), on = run ({ true, false, false });
    std::printf ("        as written: capacitor %.6f to %.6f, VCO %.1f to %.1f Hz; C1 alone: capacitor %.6f to %.6f, VCO %.1f to %.1f Hz\n",
                 off.capMin, off.capMax, off.vcoMin, off.vcoMax, on.capMin, on.capMax, on.vcoMin, on.vcoMax);
    check (off.capMin == 0.12f && off.capMax == 0.12f, "as written, the capacitor stays at 0.12 (F1)");
    check (on.capMax - on.capMin > 0.01f, "C1: the capacitor moves");
    check (on.vcoMin < 220.f && on.vcoMax > 220.f, "C1: the VCO crosses the input's frequency");
}

struct Silence { long firstLoud = -1, below120 = -1, zero = -1; bool allZero = true; };
/** Every output of the channel after `quietFrom`: when it last exceeded -120 dBFS (1e-6) and when it last was not
    exactly zero (as sample counts after quietFrom; -1 if it never was). allZero: exact zero throughout. */
static Silence watch (Channel& ch, long samples, long quietFrom, float (*input) (long))
{
    Silence w;
    for (long i = 0; i < samples; ++i)
    {
        const Result r = ch.process (input (i));
        if (i < quietFrom) continue;
        const float outs[] = { r.mixed, r.square, r.oscillator, r.subharmonic, r.lock, r.tracking, r.glitch };
        float peak = 0.f; bool zero = true;
        for (float v : outs) { peak = std::max (peak, std::abs (v)); zero = zero && v == 0.f; }
        if (peak > 1.0e-6f) w.below120 = i - quietFrom + 1;
        if (! zero) { w.zero = i - quietFrom + 1; w.allZero = false; }
    }
    return w;
}

/** KQ-05, the part that is not a pilot value: after reset() (what PANIC does to it) silence is exactly zero at once. */
static void c2c3ResetIsSilent()
{
    for (float fs : { 44100.f, 48000.f, 96000.f })
    {
        const std::string at = " at " + std::to_string ((int) fs) + " Hz";
        Channel fresh;
        fresh.corrections = Corrections::all();
        fresh.prepare (fs);
        fresh.reset();
        check (watch (fresh, (long) fs, 0, [] (long) { return 0.f; }).allZero, "C2, C3: reset, then silence: every output exactly zero from the first sample" + at);

        Channel played;
        played.corrections = Corrections::all();
        played.prepare (fs);
        played.reset();
        for (long i = 0; i < (long) fs; ++i) played.process (sine ((int) i, fs, 220.f, 0.8f));
        played.reset();
        check (watch (played, (long) fs, 0, [] (long) { return 0.f; }).allZero, "C2, C3: a second of 220 Hz, reset, then silence: exactly zero from the first sample" + at);

        Channel original;
        original.prepare (fs);
        original.reset();
        check (! watch (original, (long) fs, 0, [] (long) { return 0.f; }).allZero, "control: as written, reset then silence sounds (F3)" + at);
    }
}

/** KQ-05's settling, measured (its limits are pilot values, set by the pilot amendment): a second of 220 Hz at 0.8,
    then exact silence for twelve seconds. */
static void c2c3SilenceSettles()
{
    auto run = [] (Corrections k)
    {
        Channel ch;
        ch.corrections = k;
        ch.prepare (48000.f);
        ch.reset();
        return watch (ch, 13L * 48000, 48000, [] (long i) { return i < 48000 ? sine ((int) i, 48000.f, 220.f, 0.8f) : 0.f; });
    };
    const Silence all = run (Corrections::all()), noFlush = run ({ true, true, false });
    std::printf ("        C1 to C3: below -120 dBFS after %.3f s, exactly zero after %.3f s; without C3: %.3f s, %s\n",
                 all.below120 / 48000.0, all.zero / 48000.0, noFlush.below120 / 48000.0,
                 noFlush.zero < 0 ? "never non-zero" : (std::to_string (noFlush.zero / 48000.0) + " s").c_str());
    check (all.zero >= 0 && all.zero <= 10L * 48000, "C1 to C3: exactly zero within 10 s of silence");
    check (noFlush.zero > 10L * 48000, "control: without C3, not yet exactly zero after 10 s");
}

int main()
{
    std::printf ("KORUPT, docs/p1/KORUPT.md\n");
    test ("interval tables", intervalTables);
    test ("audio pot law", audioPotLaw);
    test ("input stage conditioning", inputStageConditioning);
    test ("4024 counter bits and rising edges", counter4024);
    test ("4017 counter pulse and reset change", counter4017);
    test ("silence stays finite", silenceStaysFinite);
    test ("extreme parameters stay finite and bounded", extremeParamsStayFiniteAndBounded);
    test ("driven input produces voices", drivenInputProducesVoices);
    test ("voice mixes gate the mixed output", voiceMixControlsGateMixedOutput);
    test ("input root choice affects the subharmonic voice", inputRootChoiceAffectsSubharmonicVoice);
    test ("tracking follows the input envelope", trackingFollowsInputEnvelope);
    std::printf ("KORUPT corrections (KQ-04, KQ-05)\n");
    test4 ("C1: the leak moves the loop", c1LeakMovesTheLoop);
    test4 ("C2, C3: reset, then silence, is exactly zero", c2c3ResetIsSilent);
    test4 ("C2, C3: silence settles to exact zero", c2c3SilenceSettles);
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

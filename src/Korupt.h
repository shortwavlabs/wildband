// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Stephane P. Pericat
//
// KORUPT (docs/p1/KORUPT.md): a port of Korupt from shortwavlabs/vcv-tapestry at 48517c8 (src/dsp/korupt-dsp.h, and the
// per-channel path of src/Korupt.cpp), the owner's code, GPL-3.0-or-later. Combined with WILDBAND's AGPL-3.0 code under
// GPLv3 section 13 (docs/LICENSING.md).
// Modified: the VCV Rack SDK's RCFilter, ExponentialFilter, ExponentialSlewLimiter, SchmittTrigger and clamp are replaced by
// this file's own types, which compute the same arithmetic, so that as written the port equals the original sample for
// sample (KQ-01); one channel; no CV inputs, lights or polyphony; the module's +/-5 V scaling removed (WILDBAND's +/-1 is
// its +/-5 V). Floating-point contraction is off in this file, so that the product computes exactly what KQ-01 tests.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#pragma STDC FP_CONTRACT OFF
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wfloat-equal"      // the filters below compare exactly on purpose: Rack's, which stop where a step no longer moves

namespace korupt {

/** Limits x to [lo, hi]; a NaN becomes hi (fmin then fmax), as in the original. */
inline float clampf (float x, float lo = 0.f, float hi = 1.f) { return std::fmax (std::fmin (x, hi), lo); }
inline int clampi (int x, int lo, int hi) { return std::max (std::min (x, hi), lo); }

/** C3 (KORUPT.md): a decaying state below this is set to zero, so silence reaches exact zero without denormals. */
inline constexpr float kFlush = 1.0e-15f;
inline void flushTiny (float& v) { if (std::abs (v) < kFlush) v = 0.f; }

/** A cutoff as a fraction of the rate, held below 0.49. */
inline float normalizedCutoff (float frequency, float sampleRate) { return clampf (frequency / std::max (1.f, sampleRate), 0.f, 0.49f); }

/** Bilinear one-pole: low-pass y, high-pass x - y. ratio is the cutoff over the rate. */
struct OnePole
{
    float c = 0.f, x1 = 0.f, y1 = 0.f;
    void setCutoffRatio (float ratio) { const float w = (float) (2.0 * 3.14159265358979323846 * ratio); c = 2.f / w; }
    void reset() { x1 = 0.f; y1 = 0.f; }
    void process (float x) { const float y = (x + x1 - y1 * (1.f - c)) / (1.f + c); x1 = x; y1 = y; }
    float lowpass() const { return y1; }
    float highpass() const { return x1 - y1; }
    void flush() { flushTiny (x1); flushTiny (y1); }
};

/** Exponential approach, one Euler step per call. When a step changes nothing (it is below the float's resolution),
    the output jumps to the input: the behaviour as written (KORUPT.md F1 is what that does to the loop). */
struct Smoother
{
    float out = 0.f, lambda = 0.f;
    void reset() { out = 0.f; }
    void setLambda (float l) { lambda = l; }
    void setTau (float tau) { lambda = 1.f / tau; }
    float process (float dt, float in) { const float y = out + (in - out) * lambda * dt; out = out == y ? in : y; return out; }
};

/** The same with separate rise and fall rates. */
struct SlewFollower
{
    float out = 0.f, rise = 0.f, fall = 0.f;
    void reset() { out = 0.f; }
    void setRiseFallTau (float riseTau, float fallTau) { rise = 1.f / riseTau; fall = 1.f / fallTau; }
    float process (float dt, float in)
    {
        const float lambda = in > out ? rise : fall;
        const float y = out + (in - out) * lambda * dt;
        out = out == y ? in : y;
        return out;
    }
};

/** Hysteresis comparator. Its first crossing of a threshold sets its state without an event, as the original's. */
struct Schmitt
{
    enum class State : uint8_t { low, high, unknown };
    enum class Event { none, rose, fell };
    State s = State::unknown;
    void reset() { s = State::unknown; }
    bool isHigh() const { return s == State::high; }
    Event process (float in, float lowThreshold, float highThreshold)
    {
        if (s == State::low && in >= highThreshold) { s = State::high; return Event::rose; }
        if (s == State::high && in <= lowThreshold) { s = State::low; return Event::fell; }
        if (s == State::unknown && in >= highThreshold) s = State::high;
        else if (s == State::unknown && in <= lowThreshold) s = State::low;
        return Event::none;
    }
};

struct Params
{
    float level = 0.8f;
    float squareMix = 0.7f;
    float oscillatorMix = 0.7f;
    float subharmonicMix = 0.7f;
    float rate = 0.35f;
    int oscillatorProgram = 0;
    int oscillatorRoot = 0;
    int subharmonicProgram = 0;
    int subharmonicRoot = 0;
    bool vibratoMode = false;
};

/** KORUPT.md section 3: each correction a separate switch. All off (the default) is the original as written, which
    KQ-01 compares sample for sample. */
struct Corrections
{
    bool leak = false;        // C1: the loop's leak without the snap that freezes it (F1)
    bool envelope = false;    // C2: tracking from the input stage's envelope, which is zero on silence (F3)
    bool flush = false;       // C3: decaying states below kFlush set to zero
    static Corrections all() { return { true, true, true }; }
};

struct Result
{
    float mixed = 0.f, square = 0.f, oscillator = 0.f, subharmonic = 0.f, lock = 0.f, tracking = 0.f, glitch = 0.f;
};

struct Conditioned
{
    float audio = 0.f, comparator = 0.f, envelope = 0.f;
};

/** The pedal's input: coupling, a guitar-band limiter, three CMOS inverters. */
class InputStage
{
public:
    void setSampleRate (float sampleRate)
    {
        sampleRate_ = std::max (1.f, sampleRate);
        sampleTime_ = 1.f / sampleRate_;
        inputCoupling_.setCutoffRatio (normalizedCutoff (18.f, sampleRate_));
        preFilter_.setCutoffRatio (normalizedCutoff (5200.f, sampleRate_));
        inverter1Filter_.setCutoffRatio (normalizedCutoff (18000.f, sampleRate_));
        inverter2Filter_.setCutoffRatio (normalizedCutoff (18000.f, sampleRate_));
        inverter3Filter_.setCutoffRatio (normalizedCutoff (18000.f, sampleRate_));
        envelope_.setRiseFallTau (0.0015f, 0.13f);
    }

    void reset()
    {
        inputCoupling_.reset();
        preFilter_.reset();
        inverter1Filter_.reset();
        inverter2Filter_.reset();
        inverter3Filter_.reset();
        envelope_.reset();
    }

    Conditioned process (float in, bool flush = false)
    {
        const float input = clampf (in, -2.f, 2.f);
        inputCoupling_.process (input);
        const float coupled = inputCoupling_.highpass();
        preFilter_.process (coupled);
        const float preFiltered = preFilter_.lowpass();

        const float driven = clampf (preFiltered * 3.4f, -3.5f, 3.5f);
        const float inverter1 = cmosInverter (driven, inverter1Filter_, 2.6f, -0.035f);
        const float inverter2 = cmosInverter (inverter1, inverter2Filter_, 3.1f, 0.018f);
        const float inverter3 = cmosInverter (inverter2, inverter3Filter_, 4.2f, -0.006f);

        const float envTarget = std::min (1.f, std::abs (preFiltered) * 1.8f);
        const float env = envelope_.process (sampleTime_, envTarget);

        Conditioned result;
        result.audio = clampf (inverter2, -1.25f, 1.25f);
        result.comparator = clampf (inverter3, -1.25f, 1.25f);
        result.envelope = clampf (env);
        if (flush)      // C3: after the outputs, so this sample is as written
        {
            inputCoupling_.flush(); preFilter_.flush();
            inverter1Filter_.flush(); inverter2Filter_.flush(); inverter3Filter_.flush();
            flushTiny (envelope_.out);
        }
        return result;
    }

private:
    static float cmosInverter (float input, OnePole& filter, float drive, float bias)
    {
        const float transfer = -std::tanh ((input + bias) * drive);
        const float skew = transfer + 0.055f * transfer * transfer - 0.025f;
        filter.process (clampf (skew, -1.12f, 1.08f));
        return filter.lowpass();
    }

    float sampleRate_ = 44100.f;
    float sampleTime_ = 1.f / 44100.f;
    OnePole inputCoupling_, preFilter_, inverter1Filter_, inverter2Filter_, inverter3Filter_;
    SlewFollower envelope_;
};

/** 4024: seven-bit ripple counter. */
class Counter4024
{
public:
    void reset() { count_ = 0; previous_ = 0; }
    void clock() { previous_ = count_; count_ = static_cast<uint8_t> ((count_ + 1) & 0x7f); }
    bool outputHigh (int bit) const { return (count_ & mask (bit)) != 0; }
    bool outputRising (int bit) const { return (previous_ & mask (bit)) == 0 && (count_ & mask (bit)) != 0; }

private:
    static uint8_t mask (int bit) { return static_cast<uint8_t> (1u << clampi (bit, 0, 6)); }
    uint8_t count_ = 0, previous_ = 0;
};

/** 4017: decade counter whose reset is the divisor; one decoded pulse per cycle. */
class Counter4017
{
public:
    void reset() { count_ = 0; resetCount_ = 10; decodedHigh_ = false; }

    bool clock (int resetCount)
    {
        resetCount = clampi (resetCount, 1, 10);
        if (resetCount != resetCount_)
        {
            count_ = 0;
            decodedHigh_ = false;
            resetCount_ = resetCount;
        }
        if (decodedHigh_)
            decodedHigh_ = false;
        count_++;
        if (count_ >= resetCount_)
        {
            count_ = 0;
            decodedHigh_ = true;
            return true;
        }
        return false;
    }

    float decodedOutput() const { return decodedHigh_ ? 1.f : -1.f; }

private:
    int count_ = 0, resetCount_ = 10;
    bool decodedHigh_ = false;
};

/** The 4046 loop, the dividers, the three voices and the output stage. */
class Core
{
public:
    void setSampleRate (float sampleRate)
    {
        sampleRate_ = std::max (1.f, sampleRate);
        sampleTime_ = 1.f / sampleRate_;
        squareSmoother_.setCutoffRatio (normalizedCutoff (18500.f, sampleRate_));
        oscillatorSmoother_.setCutoffRatio (normalizedCutoff (18500.f, sampleRate_));
        subharmonicSmoother_.setCutoffRatio (normalizedCutoff (18500.f, sampleRate_));
        outputDcBlock_.setCutoffRatio (normalizedCutoff (8.8f, sampleRate_));
        outputLowpass1_.setCutoffRatio (normalizedCutoff (8200.f, sampleRate_));
        outputLowpass2_.setCutoffRatio (normalizedCutoff (8200.f, sampleRate_));
        inputEnvelope_.setRiseFallTau (0.0018f, 0.16f);
        pfdMagnitudeFilter_.setTau (0.018f);
        lockFilter_.setTau (0.08f);
    }

    void reset()
    {
        rootCounter_.reset();
        feedbackCounter_.reset();
        subCounter_.reset();
        squareSmoother_.reset();
        oscillatorSmoother_.reset();
        subharmonicSmoother_.reset();
        outputDcBlock_.reset();
        outputLowpass1_.reset();
        outputLowpass2_.reset();
        inputEnvelope_.reset();
        controlNodeFilter_.reset();
        pfdMagnitudeFilter_.reset();
        lockFilter_.reset();
        samplesSinceRoot_ = 0.f;
        rootPeriodSamples_ = 0.f;
        rootFrequency_ = 0.f;
        vcoPhase_ = 0.f;
        vcoControl_ = 0.12f;
        loopCapacitor_ = 0.12f;
        controlNodeFilter_.out = 0.12f;
        vcoFrequency_ = vcoFrequencyFromControl (vcoControl_);
        lfoPhase_ = 0.f;
        pfdUp_ = false;
        pfdDown_ = false;
        lastPfdMagnitude_ = 0.f;
    }

    Result process (float input, bool inputRisingEdge, bool inputHigh, const Params& rawParams, Corrections k = {})
    {
        const Params params = normalizedParams (rawParams);

        samplesSinceRoot_ += 1.f;
        const float envelope = inputEnvelope_.process (sampleTime_, std::min (1.f, std::abs (input)));

        bool rootEdge = false;
        if (inputRisingEdge)
        {
            rootCounter_.clock();
            if (params.oscillatorRoot == 0) rootEdge = true;
            else if (params.oscillatorRoot == 1) rootEdge = rootCounter_.outputRising (0);
            else rootEdge = rootCounter_.outputRising (1);
        }
        if (rootEdge)
        {
            updateRootEstimate();
            pfdUp_ = true;
        }

        const int oscillatorMultiplier = oscillatorMultiplierForProgram (params.oscillatorProgram);
        bool oscillatorEdge = false;
        const float rawOscillator = tickVco (&oscillatorEdge);

        if (oscillatorEdge && feedbackCounter_.clock (oscillatorMultiplier))
            pfdDown_ = true;
        if (pfdUp_ && pfdDown_)
        {
            pfdUp_ = false;
            pfdDown_ = false;
        }
        update4046Loop (params, k.leak);

        const int subharmonicDivisor = subharmonicDivisorForProgram (params.subharmonicProgram);
        const bool subSourceEdge = params.subharmonicRoot == 0 ? inputRisingEdge : oscillatorEdge;
        if (subSourceEdge)
            subCounter_.clock (subharmonicDivisor);

        const float tracking = envelope > 0.012f ? 1.f : envelope * 83.333f;
        squareSmoother_.process (inputHigh ? 1.f : -1.f);
        oscillatorSmoother_.process (rawOscillator);
        subharmonicSmoother_.process (subCounter_.decodedOutput());
        const float square = tracking * squareSmoother_.lowpass();
        const float oscillator = tracking * oscillatorSmoother_.lowpass();
        const float subharmonic = tracking * subharmonicSmoother_.lowpass();

        float mixed = mixAndOutput (square, oscillator, subharmonic, params);

        lockFilter_.process (sampleTime_, lockConfidence (params, oscillatorMultiplier, tracking));

        if (! std::isfinite (mixed))
            mixed = 0.f;
        if (k.flush)      // C3: after this sample's outputs
        {
            squareSmoother_.flush(); oscillatorSmoother_.flush(); subharmonicSmoother_.flush();
            outputDcBlock_.flush(); outputLowpass1_.flush(); outputLowpass2_.flush();
            flushTiny (inputEnvelope_.out); flushTiny (pfdMagnitudeFilter_.out); flushTiny (lockFilter_.out);
        }

        Result result;
        result.mixed = mixed;
        result.square = square;
        result.oscillator = oscillator;
        result.subharmonic = subharmonic;
        result.lock = clampf (lockFilter_.out);
        result.tracking = clampf (tracking);
        result.glitch = clampf (tracking * (1.f - result.lock + lastPfdMagnitude_ * 0.18f));
        return result;
    }

    float vcoFrequency() const { return vcoFrequency_; }       // tests
    float loopCapacitor() const { return loopCapacitor_; }

    static int oscillatorMultiplierForProgram (int program) { return clampi (program + 1, 1, 8); }
    static int subharmonicDivisorForProgram (int program) { return clampi (program + 2, 2, 9); }
    static float audioPotLaw (float value) { value = clampf (value); return 0.035f * value + 0.965f * value * value; }

private:
    static Params normalizedParams (const Params& raw)
    {
        Params p = raw;
        p.level = clampf (p.level);
        p.squareMix = clampf (p.squareMix);
        p.oscillatorMix = clampf (p.oscillatorMix);
        p.subharmonicMix = clampf (p.subharmonicMix);
        p.rate = clampf (p.rate);
        p.oscillatorProgram = clampi (p.oscillatorProgram, 0, 7);
        p.oscillatorRoot = clampi (p.oscillatorRoot, 0, 2);
        p.subharmonicProgram = clampi (p.subharmonicProgram, 0, 7);
        p.subharmonicRoot = clampi (p.subharmonicRoot, 0, 1);
        return p;
    }

    void updateRootEstimate()
    {
        if (samplesSinceRoot_ > 2.f && samplesSinceRoot_ < sampleRate_ * 2.f)
        {
            if (rootPeriodSamples_ <= 0.f) rootPeriodSamples_ = samplesSinceRoot_;
            else rootPeriodSamples_ += 0.18f * (samplesSinceRoot_ - rootPeriodSamples_);
            rootFrequency_ = sampleRate_ / std::max (1.f, rootPeriodSamples_);
        }
        samplesSinceRoot_ = 0.f;
    }

    float vcoMax() const { return std::min (9800.f, sampleRate_ * 0.36f); }

    float vcoFrequencyFromControl (float control) const
    {
        control = clampf (control);
        const float vcoMin = 18.f;
        const float bentControl = std::pow (control, 1.22f);
        return vcoMin + bentControl * (vcoMax() - vcoMin);
    }

    float tickVco (bool* oscillatorEdge)
    {
        *oscillatorEdge = false;
        vcoPhase_ += vcoFrequency_ * sampleTime_;
        if (vcoPhase_ >= 1.f)
        {
            vcoPhase_ -= std::floor (vcoPhase_);
            *oscillatorEdge = true;
        }
        return vcoPhase_ < 0.5f ? 1.f : -1.f;
    }

    void update4046Loop (const Params& params, bool leak)
    {
        const float pump = (pfdUp_ ? 1.f : 0.f) - (pfdDown_ ? 1.f : 0.f);
        lastPfdMagnitude_ = pfdMagnitudeFilter_.process (sampleTime_, std::abs (pump));

        const float pumpRate = 0.95f + params.rate * params.rate * 16.f;
        loopCapacitor_ += pump * pumpRate * sampleTime_;

        const float leakageHz = params.vibratoMode ? 0.42f : 0.045f;
        if (leak)      // C1: the same Euler step, without the snap that sets the capacitor back to 0.12 every sample (F1)
            loopCapacitor_ = clampf (loopCapacitor_ + (0.12f - loopCapacitor_) * (6.28318530718f * leakageHz) * sampleTime_);
        else
        {
            loopLeakageFilter_.out = loopCapacitor_;
            loopLeakageFilter_.setLambda (6.28318530718f * leakageHz);
            loopCapacitor_ = clampf (loopLeakageFilter_.process (sampleTime_, 0.12f));
        }

        float targetControl = loopCapacitor_;
        if (params.vibratoMode)
        {
            const float vibratoHz = 0.55f + params.rate * 18.f;
            lfoPhase_ += vibratoHz * sampleTime_;
            if (lfoPhase_ >= 1.f)
                lfoPhase_ -= std::floor (lfoPhase_);
            const float tri = lfoPhase_ < 0.5f ? (lfoPhase_ * 4.f - 1.f) : (3.f - lfoPhase_ * 4.f);
            targetControl += tri * 0.028f;
        }

        const float glideHz = params.vibratoMode ? 650.f : (0.45f + params.rate * params.rate * 95.f);
        controlNodeFilter_.setLambda (6.28318530718f * glideHz);
        vcoControl_ = clampf (controlNodeFilter_.process (sampleTime_, targetControl));
        vcoFrequency_ = vcoFrequencyFromControl (vcoControl_);
    }

    float lockConfidence (const Params& params, int oscillatorMultiplier, float tracking) const
    {
        if (tracking <= 0.f || rootFrequency_ <= 1.f)
            return 0.f;
        const float desiredFrequency = rootFrequency_ * static_cast<float> (oscillatorMultiplier);
        const float vcoMin = 18.f;
        if (desiredFrequency < vcoMin || desiredFrequency > vcoMax())
            return 0.f;
        const float ratioError = std::abs (vcoFrequency_ - desiredFrequency) / std::max (1.f, desiredFrequency);
        const float holdWindow = 0.16f + params.rate * 0.22f;
        const float phasePenalty = clampf (lastPfdMagnitude_ * 0.55f);
        return tracking * clampf (1.f - ratioError / holdWindow) * (1.f - phasePenalty);
    }

    static float asymmetricClip (float input)
    {
        if (input >= 0.f)
            return 1.04f * std::tanh (input / 1.04f);
        return -1.14f * std::tanh ((-input) / 1.14f);
    }

    float mixAndOutput (float square, float oscillator, float subharmonic, const Params& params)
    {
        const float squareGain = audioPotLaw (params.squareMix);
        const float oscillatorGain = audioPotLaw (params.oscillatorMix);
        const float subharmonicGain = audioPotLaw (params.subharmonicMix);

        float mixed = square * squareGain + oscillator * oscillatorGain + subharmonic * subharmonicGain;
        mixed = asymmetricClip (mixed * 1.25f);

        outputDcBlock_.process (mixed);
        mixed = outputDcBlock_.highpass();
        outputLowpass1_.process (mixed);
        outputLowpass2_.process (outputLowpass1_.lowpass());

        const float levelGain = 0.02f + params.level * 1.72f;
        return clampf (outputLowpass2_.lowpass() * levelGain, -1.35f, 1.35f);
    }

    float sampleRate_ = 44100.f;
    float sampleTime_ = 1.f / 44100.f;
    Counter4024 rootCounter_;
    Counter4017 feedbackCounter_, subCounter_;
    OnePole squareSmoother_, oscillatorSmoother_, subharmonicSmoother_, outputDcBlock_, outputLowpass1_, outputLowpass2_;
    SlewFollower inputEnvelope_;
    Smoother loopLeakageFilter_, controlNodeFilter_, pfdMagnitudeFilter_, lockFilter_;
    float samplesSinceRoot_ = 0.f;
    float rootPeriodSamples_ = 0.f;
    float rootFrequency_ = 0.f;
    float vcoPhase_ = 0.f;
    float vcoControl_ = 0.12f;
    float loopCapacitor_ = 0.12f;
    float vcoFrequency_ = 55.f;
    float lfoPhase_ = 0.f;
    bool pfdUp_ = false;
    bool pfdDown_ = false;
    float lastPfdMagnitude_ = 0.f;
};

/** The module's path for one channel: its normalized input (volts / 5) clamped, the input stage, the comparator's
    Schmitt trigger at -0.18/+0.18 (its edges and its state are the root and the square), then the core. Its own state,
    controls (params), processing and reset: the DSP boundary P2 patches. */
class Channel
{
public:
    Params params;
    Corrections corrections;      // all off: as written
    Conditioned conditioned;      // the stage's outputs for the last sample (read by tests)
    const Core& core() const { return core_; }

    void prepare (float sampleRate) { stage_.setSampleRate (sampleRate); core_.setSampleRate (sampleRate); }
    void reset() { stage_.reset(); core_.reset(); trigger_.reset(); }

    Result process (float x)
    {
        conditioned = stage_.process (clampf (x, -1.5f, 1.5f), corrections.flush);
        const Schmitt::Event event = trigger_.process (conditioned.comparator, -0.18f, 0.18f);
        // C2: the core reads its input only for its envelope; the stage's envelope is zero on silence, its audio is not
        return core_.process (corrections.envelope ? conditioned.envelope : conditioned.audio, event == Schmitt::Event::rose, trigger_.isHigh(), params, corrections);
    }

private:
    InputStage stage_;
    Core core_;
    Schmitt trigger_;
};

} // namespace korupt

#pragma clang diagnostic pop
#pragma STDC FP_CONTRACT DEFAULT

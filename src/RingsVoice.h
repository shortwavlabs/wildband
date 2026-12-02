// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// WILDBAND voice experiment P1-R: an adapter around the Rings resonator DSP by Emilie Gillet (Mutable Instruments),
// which is MIT-licensed and is NOT part of this repository: it is compiled from upstream (pichenettes/eurorack at f4cfa76,
// stmlib at e3bd7c9), unmodified but for one recorded override (third_party/overrides). This file is WILDBAND's own and uses only upstream's public
// interface, rings::Part. Provenance, the upstream assumptions handled here, and the tests: docs/p1/RINGS-EXPERIMENT.md
//
// Upstream works at 48 kHz in blocks of at most 24 samples, so this adapter collects 24 samples, processes them and
// plays them out: 24 samples of latency whatever the host block size. It knows no other rate: RingsPath.h does. No
// allocation after construction.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

#include "rings/dsp/part.h"
#include "rings/dsp/plucker.h"
#include "stmlib/dsp/filter.h"
#include "stmlib/dsp/units.h"
#include "stmlib/utils/random.h"      // WILDBAND's override: random state per engine

namespace wildband
{

class RingsVoice
{
public:
    static constexpr int kBlock = (int) rings::kMaxBlockSize;      // 24: also the latency in samples
    enum Model : int { kModal, kSympathetic, kString };

    struct Params
    {
        float note = 48.0f;          // MIDI note
        float structure = 0.4f, brightness = 0.6f, damping = 0.6f, position = 0.3f;   // 0..1, upstream's four macros
        float drive = 1.0f;          // input gain
        int model = kModal;
        // LAB (docs/p1/RINGS-R6.md); 0, false: upstream's own sound, as auditioned
        int stereo = 0;              // modal near position 0.5: 0 = as upstream (its even partials vanish there), 1 = step over it, 2 = fill it from the other output, 3 = step over it only while position rests there
        int strum = 0;               // a hit plucks: 0 = nothing, 1 = upstream's internal exciter, whose excitation filter and routing then stay on for the input too, 2 = the same pluck into the input, which keeps its own
        int hits = 0;                // counts; a new value plucks once
        float velocity = 1.0f;       // of that pluck (strum 2), 0..1
        float damp = 0.0f;           // (sympathetic model only) the strings: how fast what they ring with dies away after the input, in units of 60 dB per second (0: as upstream's, about 10 s)
    };

    RingsVoice() : part (std::make_unique<rings::Part>()), reverb (std::make_unique<uint16_t[]> (kReverbSize)) { reset(); }

    void reset() noexcept
    {
        std::memset (reverb.get(), 0, kReverbSize * sizeof (uint16_t));
        std::memset (static_cast<void*> (part.get()), 0, sizeof (rings::Part));
        part->Init (reverb.get());
        part->set_polyphony (1);
        model = -1;
        hits = -1;
        filled = 0.0f;
        std::memset (static_cast<void*> (&plucker), 0, sizeof plucker);      // (Init leaves its comb's memory as it was)
        plucker.Init();
        pulseFilter.Init();
        strength = 0.0f;
        lastPosition = -1.0f; rested = 0; stepped = 0.0f;
        heard = wanted60 = natural60 = 0.0f; damped = 1.0f;
        random = stmlib::Random::kSeed;
        std::fill (std::begin (in), std::end (in), 0.0f);
        std::fill (std::begin (outL), std::end (outL), 0.0f);
        std::fill (std::begin (outR), std::end (outR), 0.0f);
        fill = 0;
    }

    /** One sample in, one sample out (24 samples late). */
    void process (float input, float& left, float& right, const Params& p) noexcept
    {
        left = outL[fill];
        right = outR[fill];
        in[fill] = std::isfinite (input) ? std::min (4.0f, std::max (-4.0f, input * p.drive)) : 0.0f;
        if (++fill < kBlock) return;
        fill = 0;

        const int wanted = std::min (2, std::max (0, p.model));
        if (wanted != model)
        {
            model = wanted;
            part->set_model (model == kModal ? rings::RESONATOR_MODEL_MODAL : model == kSympathetic ? rings::RESONATOR_MODEL_SYMPATHETIC_STRING : rings::RESONATOR_MODEL_STRING);
        }
        rings::Patch patch;
        patch.structure = clamp01 (p.structure) * 0.9995f;
        patch.brightness = clamp01 (p.brightness);
        patch.damping = clamp01 (p.damping);
        patch.position = clamp01 (p.position);
        const float off = patch.position - 0.5f, distance = std::abs (off);
        if (model == kModal && p.stereo == 1 && distance < kHole) patch.position = 0.5f + (off < 0.0f ? -kHole : kHole);
        {   // 3: where it rests for 150 ms inside the hole, position glides to the nearer edge in about 100 ms, and back as soon as it moves
            const bool moving = std::abs (patch.position - lastPosition) > 1.0e-5f;      // 0.02 a second
            lastPosition = patch.position;
            rested = moving ? 0 : std::min (rested + 1, kRest);
            stepped += 0.005f * ((model == kModal && p.stereo == 3 && distance < kRestHole && rested >= kRest ? 1.0f : 0.0f) - stepped);
            if (distance < kRestHole && stepped > 1.0e-4f) patch.position += stepped * (0.5f + (off < 0.0f ? -kRestHole : kRestHole) - patch.position);
        }
        const float fillT = model == kModal && p.stereo == 2 && distance < kHole ? 0.5f * (1.0f + std::cos (3.14159265f * distance / kHole)) : 0.0f;
        rings::PerformanceState state;
        const bool struck = p.strum != 0 && hits >= 0 && p.hits != hits;
        state.strum = p.strum == 1 && struck;                      // the broadcast is the exciter: nothing is strummed internally, but for upstream's own pluck
        hits = p.hits;
        state.internal_exciter = p.strum == 1;
        state.internal_strum = false;
        state.internal_note = false;
        state.tonic = 0.0f;
        state.note = std::min (108.0f, std::max (12.0f, p.note));
        state.fm = 0.0f;
        state.chord = 0;
        {
            const stmlib::Random::Binding mine (&random);      // this engine's own noise, whichever thread is running it
            if (p.strum == 2) pluck (struck ? clamp01 (p.velocity) : 0.0f, patch, state.note);
            for (float v : in) heard += 0.0021f * (v * v - heard);              // (10 ms)
            if (state.strum) heard = std::max (heard, 0.04f);                   // upstream's own pluck is not in the input
            part->Process (state, patch, in, outL, outR, (size_t) kBlock);
        }
        {   // the strings' energy as it is, and as it would be if they died away as asked: the difference is an output gain
            const bool on = model == kSympathetic && p.damp > 0.0f;
            natural60 = std::max (heard, natural60 * fall (kNatural));
            wanted60 = on ? std::max (heard, wanted60 * fall (std::max (kNatural, p.damp))) : natural60;
            const float target = ! on ? std::min (1.0f, damped + 0.0025f) : natural60 > 1.0e-14f ? std::sqrt (std::min (1.0f, wanted60 / natural60)) : 1.0f;      // (off: back over 0.2 s)
            if (target < 1.0f || damped < 1.0f)
                for (int i = 0; i < kBlock; ++i) { damped += (target - damped) / (float) (kBlock - i); outL[i] *= damped; outR[i] *= damped; }
        }
        if (fillT > 0.0f || filled > 0.0f)
            for (int i = 0; i < kBlock; ++i) { filled += (fillT - filled) * (1.0f / (float) (kBlock - i)); outR[i] += filled * outL[i]; }
        for (int i = 0; i < kBlock; ++i)      // never let a non-finite sample out of the adapter
        {
            if (! std::isfinite (outL[i])) outL[i] = 0.0f;
            if (! std::isfinite (outR[i])) outR[i] = 0.0f;
        }
    }

    static size_t memoryBytes() noexcept { return sizeof (rings::Part) + kReverbSize * sizeof (uint16_t) + sizeof (RingsVoice); }

private:
    static constexpr size_t kReverbSize = 32768;
    static float clamp01 (float v) noexcept { return std::isfinite (v) ? std::min (1.0f, std::max (0.0f, v)) : 0.0f; }
    std::unique_ptr<rings::Part> part;
    std::unique_ptr<uint16_t[]> reverb;
    float in[kBlock], outL[kBlock], outR[kBlock];
    uint32_t random = stmlib::Random::kSeed;
    /** Upstream's pluck (its Plucker, or in the modal model its filtered pulse) into the external input, so that the input keeps its own
        excitation filter and routing: a hit is as strong as it is, and the broadcast sounds as it does without hits. The gains undo what upstream
        divides its external input by, and what that input's filter takes from the fundamental where TONE is low and PITCH high. In the sympathetic
        model all strings are struck, where upstream's own strikes the first and lets the others answer: its gain keeps that below Rings' limiter. */
    void pluck (float velocity, const rings::Patch& patch, float note) noexcept
    {
        const float cutoff = patch.brightness * (2.0f - patch.brightness), frequency = stmlib::SemitonesToRatio (note - 69.0f) * 440.0f / 48000.0f;
        const float filter = std::min (frequency * stmlib::SemitonesToRatio ((cutoff - 0.5f) * 96.0f), 0.499f);      // upstream's, for its internal exciter
        const float above = std::max (1.0f, frequency / (0.4f * stmlib::SemitonesToRatio ((cutoff - 1.0f) * 108.0f)));       // the fundamental over the input filter's cutoff
        if (velocity > 0.0f) strength = velocity;
        float burst[kBlock];
        if (model == kModal)
        {
            std::fill (std::begin (burst), std::end (burst), 0.0f);
            if (velocity > 0.0f) burst[0] = std::min (8.0f, above * above) * velocity * 0.25f * stmlib::SemitonesToRatio (filter * filter * 24.0f) / filter;
            pulseFilter.set_f_q<stmlib::FREQUENCY_DIRTY> (filter, 1.5f);
            pulseFilter.Process<stmlib::FILTER_MODE_LOW_PASS> (burst, burst, (size_t) kBlock);
            for (int i = 0; i < kBlock; ++i) in[i] += burst[i];
            return;
        }
        if (velocity > 0.0f) plucker.Trigger (frequency, filter * 8.0f * (0.4f + 0.6f * velocity), patch.position);
        plucker.Process (burst, (size_t) kBlock);
        const float gain = strength * (model == kString ? 1.41421356f * std::min (8.0f, above) : 0.8f);
        for (int i = 0; i < kBlock; ++i) in[i] += gain * burst[i];
    }
    static float fall (float rate) noexcept { return std::exp2 (-19.9316f * rate * (float) kBlock / 48000.0f); }      // the energy left after a block, at `rate` times 60 dB per second
    static constexpr float kNatural = 0.1f;    // 60 dB in 10 s
    float heard = 0.0f, wanted60 = 0.0f, natural60 = 0.0f, damped = 1.0f;
    rings::Plucker plucker;
    stmlib::Svf pulseFilter;
    float strength = 0.0f;
    static constexpr float kHole = 0.04f;      // half the width of position's dead centre in the modal model, as auditioned
    static constexpr float kRestHole = 0.06f;  // and where it is stepped over at rest: there the outputs are within 24 dB wherever brightness is 0.25 or more (docs/p1/RINGS-R7.md)
    static constexpr int kRest = 300;          // blocks: 150 ms
    float lastPosition = -1.0f, stepped = 0.0f;
    int rested = 0;
    float filled = 0.0f;
    int fill = 0, model = -1, hits = -1;      // hits: -1 until the first block has seen the count
};

} // namespace wildband

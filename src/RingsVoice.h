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
        int stereo = 0;              // modal near position 0.5: 0 = as upstream (its even partials vanish there), 1 = step over it, 2 = fill it from the other output
        bool pluck = false;          // upstream's internal exciter, with its own excitation filter and routing
        int hits = 0;                // counts; a new value plucks once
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
        const float fillT = model == kModal && p.stereo == 2 && distance < kHole ? 0.5f * (1.0f + std::cos (3.14159265f * distance / kHole)) : 0.0f;
        rings::PerformanceState state;
        state.strum = p.pluck && hits >= 0 && p.hits != hits;      // the broadcast is the exciter: nothing is strummed internally, but for the LAB's pluck
        hits = p.hits;
        state.internal_exciter = p.pluck;
        state.internal_strum = false;
        state.internal_note = false;
        state.tonic = 0.0f;
        state.note = std::min (108.0f, std::max (12.0f, p.note));
        state.fm = 0.0f;
        state.chord = 0;
        {
            const stmlib::Random::Binding mine (&random);      // this engine's own noise, whichever thread is running it
            part->Process (state, patch, in, outL, outR, (size_t) kBlock);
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
    static constexpr float kHole = 0.04f;      // half the width of position's dead centre in the modal model
    float filled = 0.0f;
    int fill = 0, model = -1, hits = -1;      // hits: -1 until the first block has seen the count
};

} // namespace wildband

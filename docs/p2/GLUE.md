# WILDBAND — GLUE: the master bus compressor (P2, with the mixer)

**Status:** registered 2026-12-03, before any code. **Accepted by the owner the same day** (the integration review): the musical requirements and the proposed lightweight compressor; GC-1 to GC-4 with the broader scope of section 6. Implementation stays in P2, with the mixer; no compressor code starts before it.
- **What it is:** an owner-approved enhancement, built with P2's four-channel mixer ([roadmap](../ROADMAP.md), P2).
- **What it is not:** a separate DSP milestone. It does not interrupt ROOM, Korupt, LOOP or DRIFT, and adds no date to the schedule.
- **What is done now:** these documents only. Nothing is implemented until the mixer is.

**Purpose (owner):**
- one knob that makes WILDBAND's combined sound feel more cohesive;
- it gently manages unpredictable dynamics;
- pushed further, it offers creative compression and pumping.

## 1. The control

**Exactly one user-facing control: GLUE.** The positions below describe the musical behaviour wanted. They are not engineering thresholds. The final mapping is set by ear in the focused audition (section 8).

| GLUE | Musical behaviour |
|---|---|
| 0 % | True bypass |
| 25 % | Gentle dynamic levelling |
| 50 % | Musical bus compression |
| 75 % | Pronounced compression and pumping |
| 100 % | Heavily compressed, experimental textures |

**Default:** 0 %, for new instances and for projects saved before GLUE existed.

## 2. Signal path

The four-channel mixer → MASTER IN → **GLUE** → the existing output safety stage → the master output.

- **MASTER IN** (A45, [ROUTING.md](ROUTING.md) §13) is normalled to the mixer's MIX OUT, and a cable overrides it, so ROOM or another processor can be inserted before GLUE. LEVEL comes after MASTER IN and before GLUE (ROUTING.md S6 and S7).
- GLUE does not replace or weaken the output protection. The safety clip (`kCeiling`, about −1 dBFS, `tanh`) stays the last stage, unchanged.
- GLUE has no audio sockets of its own: it sits on the fixed master path.

**Open, for P2's design review (not decided here).** The owner directed that these be settled against the mixer as it is actually built, not before:
- **Where LEVEL sits** relative to GLUE. Today the engine runs mix, then LEVEL, then the safety clip; the owner named only mixer → GLUE → safety stage. **Settled since:** LEVEL, then GLUE (ROUTING.md S6, A42; S7, A45).
- **Feedback routing: whether a P2 path can take the signal after GLUE:** a feedback send, LOOP's capture, resampling. This decides whether GLUE is inside a loop, and so its RP-21 scope.
- **COUPLE on GLUE's cable** (section 5) and **the qualification thresholds** (section 8).
- **Makeup gain drives the `tanh` clip harder,** and that clip is the tape-like saturation the owner accepted. How much this matters is heard in the audition.

## 3. DSP requirements (owner)

| | Requirement |
|---|---|
| GR-1 | A straightforward, proven compressor architecture |
| GR-2 | Stereo-linked gain reduction: one gain for both channels, so the stereo image is kept |
| GR-3 | Soft-knee compression |
| GR-4 | Program-dependent release |
| GR-5 | Restrained, bounded automatic makeup gain |
| GR-6 | Smooth changes of the control, including by modulation |
| GR-7 | Zero additional latency: no lookahead, and the reported latency unchanged |
| GR-8 | Timing independent of the sample rate |
| GR-9 | No allocation, lock or blocking call on the audio thread |
| GR-10 | No noise when the input is silent: silence in gives silence out |
| GR-11 | The one knob coordinates the compression parameters internally, to give a musically useful progression |

**Excluded:** lookahead, multiband, sidechain routing, saturation modes, further user-facing parameters, hardware emulation, circuit research.

## 4. The algorithm: what was consulted, and the recommendation

| Consulted | What it showed |
|---|---|
| JUCE's `dsp::Compressor` (pinned JUCE `d60b7a7`, `juce_Compressor.cpp`) | An envelope per channel (`processSample (channel, …)`), so the channels are not linked. A hard knee: unity below the threshold, a power law above. Fixed attack and release. No makeup. It meets GR-2 to GR-5 only by wrapping its parts, which is more code than writing the small processor itself |
| The DSP skill (`dsp`, `references/effects.md`) | A mono envelope follower with a hard-knee gain in the linear domain. A starting point for the follower, not the design |
| Mutable Instruments Streams' compressor (`streams/compressor.h`, `.cc`; the pinned eurorack `f4cfa76`, MIT, already a dependency through Rings) | Gain in the log domain and an optional soft knee. One "amount" sets the ratio and the makeup together, which is close to a one-knob design. Fixed-point code for a microcontroller; whether it links two channels was not read. A design reference, not a port. If any of its code is ever ported, `docs/LICENSING.md` changes with it |

**Recommendation** (confirmed at implementation; no research project):
- **The design:** a small floating-point compressor of WILDBAND's own, on the common feed-forward design.
- **Detection:** one detector for both channels (the larger of the two levels), so GR-2 holds by construction.
- **The gain computer:** in decibels, with a soft knee.
- **Timing:**
  - attack and release smoothing of the gain, set in seconds and converted for the current sample rate;
  - a program-dependent release: a faster recovery after short peaks, a slower one after sustained reduction.
- **Makeup:** automatic, derived from the static curve and capped.
- **Output:** one gain applied to both channels.
- **The knob:** GLUE's amount drives the threshold, ratio, knee, timing and makeup together.

JUCE's compressor stays acceptable if, at implementation, it proves simpler for the same requirements.

## 5. Modulation and the interface

| | Contract |
|---|---|
| **Destination** | GLUE is a patchable modulation destination: one CV input (proposed ID `glue.amount_cv_in`, label GLUE). Its cable has a bipolar DEPTH, as every cable does. The amount is the knob plus depth × CV, clamped to 0–100 % and smoothed (GR-6). **Open:** whether COUPLE scales this cable as it scales the resonator's |
| **Indicator** | A small gain-reduction indicator beside the knob |
| **Host parameter** | `glue`, 0–1, default 0, which is also its migration default (GC-3). Appended after every host parameter established when it is built (GC-1). Automatable, and MIDI-learnable like the other knobs once saved MIDI targets are stable (GC-2) |
| **Where it appears** | The functional knob and the indicator, in the shared prototype interface (`src/InstrumentUI.h`) of the standalone, the AU and the VST3. Production styling and Blender wait for P4 |
| **Saved** | With the project: the plug-in's state, and the standalone's settings |

## 6. Compatibility: requirements from the source as it is

Accepted by the owner (2026-12-03) with a broader scope: they apply to every host parameter added from now on, not to GLUE alone, and the [inventory](../PORTS-AND-PARAMETERS.md) carries them as rules.

| | Requirement | Why (the source today) |
|---|---|---|
| GC-1 | **Appended last, when it is built.** `glue` is declared after every host parameter established at that time, ROOM's and other modules' included, with a version hint above every hint shipped by then. No position is reserved for it and no hint is fixed now: twelfth place and hint 3 are only today's arithmetic (`model` is 2). The hosted AU list keeps every established parameter in its place, and the VST3 IDs are unchanged. Checked on the hosted list, as the juce-plugin skill prescribes | The ten floats are declared in one loop over `kNumParams` and `model` after them (`src/Plugin.cpp`). Extending that loop's enum would declare a new parameter before `model` |
| GC-2 | **Saved MIDI targets are stable. A prerequisite for adding any host parameter, ROOM's included** (owner, 2026-12-03). Targets are saved by stable semantic identifiers, or through an explicitly versioned migration. Every existing knob, navigation and station mapping keeps its meaning; states saved by earlier builds are tested against the new implementation; an older build never reinterprets a newer mapping as an unrelated action | The plug-in's `midiMap` stores raw target numbers, and actions (PREVIOUS, NEXT, the stations) are numbered from `kNumParams` (`src/Instrument.h`). One more parameter would re-point every saved action. The standalone saves by name and is not affected |
| GC-3 | **Every new parameter has an explicit migration default.** A state saved without `glue` sets GLUE to 0 %, even when restored into an instance set otherwise. The same holds for every parameter added later: restoring an older project into a configured instance never keeps the new parameter's previous value | Restore skips a missing attribute (`if (! xml->hasAttribute (id)) continue;`), so the instance would keep its current value |
| GC-4 | **Both directions between versions.** An older build ignores `glue`, and the new build loads `9a78854`'s and `46a5101`'s states, checked as #43 checked them | Optional attributes of state version 3 |

## 7. PANIC

- **PANIC's guarantees stand with GLUE at every setting** ([PANIC-FIX.md](../p1/PANIC-FIX.md), R1–R7): exact silence within 25 ms, and silence held until an explicit act.
- **GLUE's state is reset with the engine's.** The detector, the gain and the smoothing return to their state after `prepare`: no reduction and no makeup swell. Sound after recovery is not shaped by what came before the PANIC.
- **This is independent of the open decision** on internal generators (G1–G4, [the owner's qualification of `46a5101`](../p1/PLUGIN-UI-OWNER-QUALIFICATION.md)).

## 8. Qualification (proportionate to a small processor)

**Thresholds** (tolerances, CPU budget, levels) are written into this table before the implementation, as PANIC's were. That happens once the mixer's levels exist; they are not frozen now. **The methods reuse the existing harnesses.**

| | Owner's item | What is shown |
|---|---|---|
| GL-01 | Settled bypass at zero | At 0 %, once settled, the output is sample-identical to the path without GLUE |
| GL-02 | Static response and timing | The static curve at several GLUE settings: continuous, never decreasing, with the soft knee. Attack, release and the program-dependent release measured on level steps |
| GL-03 | Stereo linking and image | One gain on both channels. A signal in one channel reduces both equally. The left/right level ratio is unchanged under compression. A mono input stays identical in both channels |
| GL-04 | Makeup and maximum output | The makeup stays within its bound at every setting. The maximum reachable level before the safety clip, at the mixer's worst case, is recorded for RP-21's maximum-drive rule |
| GL-05 | Silence, transients, sustained and mixed material | Silence in gives exactly zero out, after any history, and no denormals. Peaks at onsets recorded. Long drones (FEEDBACK 1.0) and mixed material (radio, LOCAL, Rings, noise) give no NaN and a bounded gain |
| GL-06 | Modulation and bypass transitions | GLUE's CV at full bipolar depth, slow to audio rate, and steps: the gain stays bounded and changes smoothly. Moving to and from 0 % gives no click |
| GL-07 | Sample rate and buffer size | Timing equal across 44.1, 48, 88.2 and 96 kHz. Output identical across buffer sizes, random ones included, at one rate. Latency unchanged |
| GL-08 | RP-21, connected path | GLUE at 0 %, 50 % and 100 % in P2's exit-gate run (the amended method). Its scope follows the open question on paths after GLUE (section 2) |
| GL-09 | PANIC and state | Section 7 (the PANIC check's R3, at GLUE 100 %). Section 6, GC-1 to GC-4 |
| GL-10 | CPU and real time | No allocation on the audio thread (PANIC's R6 counter); no locks; callback time with GLUE at 100 % against without (the RP-16 method) |
| A-GLUE | One focused musical audition | In the complete mixer context (both radios, LOOP, FIELD NOISE, LOCAL, Rings). The owner sets the mapping of section 1 by ear, and the result is recorded |
| C-GLUE | A sealed, playable development candidate | Standalone, AU and VST3, sealed by `tools/make_candidate.sh` in `auditions/` |

## 9. Provisional starting points (for the audition, not requirements)

**Levels are relative to the mixer's nominal level,** which does not exist yet.

| GLUE | Ratio | Knee | Attack | Release | Makeup |
|---|---|---|---|---|---|
| 25 % | about 1.5:1 | wide | slow (tens of ms) | slow, program-dependent | small |
| 50 % | about 2:1 to 3:1 | wide | medium | medium | moderate |
| 75 % | about 4:1 | narrower | faster | fast enough to pump | toward its cap |
| 100 % | about 10:1 | narrow | fast | fast | at its cap (provisionally +6 dB) |

# P1-R — Rings as the production resonator: implementation plan

**Date:** 2026-11-30. **Status:** approved after independent review at 8fb1f4c, with the amendments
incorporated here; R1 to R8 proceed with their stops. Musical decision: Rings replaces
the original resonator entirely, all three models selectable, DISSOLVE retained ([owner](../p0/OWNER-SECOND-AUDITION.md)). Milestone:
P1 (Dec 17); no date moves. Numbers marked *measured* are from this repository's adapter at `main` 7cb9a55, offline, one thread.

## What is known before starting

| Fact | Evidence | Consequence |
|---|---|---|
| Upstream works at 48 kHz only. In the same adapter an impulse dies (−60 dB) in 2.98 s at 48 kHz and **1.34 s at 96 kHz** (modal); sympathetic 11.5 / 5.9 s, string 4.0 / 2.0 s | measured; `kSampleRate`, `a3`, filter and rt60 formulas in `rings/dsp` | §3 |
| `stmlib::Random` is one static word per process, used by the string model's dispersion and the plucker | `string.cc:146`, `plucker.h:72`, `random.cc:34` | §4 |
| `set_model` marks the part dirty and the next block calls `Init()` on every string or resonator: **a model switch erases the tail**, also between the two string models. Ringing at −14 to −17 dB falls to −34 to −43 dB in the next 50 ms, with a step of 0.08 to 0.16 at the adapter (measured, silent input). RG-07 ("no step above 0.03") passes, so it does not see this: **unreconciled**, it tests the whole engine with a broadcast playing | `Part::ConfigureResonators`; measured | §8, RP-08 |
| The **reverb runs only in upstream's "string and reverb" model**, none of the three chosen. `RINGS-EXPERIMENT.md` says reverb and limiter are part of what is heard; only the limiter is | `Part::Process` | Corrected there in this PR |
| With `internal_exciter` off, the excitation filter does not follow pitch, and all eight sympathetic strings (`2 × kMaxPolyphony`, polyphony 1) get the same input; with it on, both change | `Part::Process`, `RenderStringVoice` | §7: toggling it while playing is audible |
| The wet path is 24 samples late and the dry path is not, so MIX between its ends combs today | `Engine::process`, `RingsVoice` | §3 |
| The broadcast is summed to mono for Rings; its two outputs are odd and even partials (or two pickups). Balance over 15 settings: string 0 dB, sympathetic 0.2 to 3.3 dB, modal within 2 dB **except at position exactly 0.5, where the right output is silent** (so with DRIFT centred modal plays left only) | `RingsVoice`, measured | §11, RP-19 |
| The original resonators keep running under a Rings voice | `Engine::process` | Removing them lowers the cost measured so far |
| AU/VST3: ten parameters in a frozen hosted order; no `reset()` override; no latency reported | `Plugin.cpp`, `PluginCheck.cpp` | §6, §11 |

The choices below rest on upstream at the pinned commit and on WILDBAND's own records and measurements. TALORA is private; nothing of it is
published here.

## 1. Provenance and pinned dependencies

Upstream `pichenettes/eurorack` f4cfa7697095a28d292bff758beb51deb49b5a86, `stmlib` e3bd7c9cc00e4364166f9905c0509b6ffd0535ec, MIT, as now. Rings stops being optional:

- Default (decided): fetched by CMake at the pinned commits, like JUCE; nothing vendored. `-DEURORACK_DIR` stays for offline builds.
  Either way configuring **fails** unless the checkout and its `stmlib` are their own repositories, at the pins and clean. No build
  depends on another project's folder.
- A manifest of the files actually compiled (from the compiler's dependency output) with SHA-256 and licence header, checked by
  `ctest`; notices and the corresponding-source checklist updated in the commit that makes Rings part of a distributed target.
- Upstream stays unmodified except one recorded override (§4), kept in its own folder with its MIT notice and the exact diff. For
  distribution, the corresponding source is WILDBAND's commit plus these pinned commits and the override; the release checklist names them
  and requires a source archive that contains them, not only links.

## 2. Removing the original resonator

Leaves `Engine`: the six delay lines, ratios, drift phases, coupling, loop gain and wet compensation, the `WILDBAND_HAS_RINGS` switches
and the LAB voice "Resonator". Stays: detune, static, patch input, MIX, LEVEL, the ceiling, DRY and REFERENCE (comparison), the port
IDs `resonator.*` and the panel word RESONATOR. ENGINE means Rings. `tests/baseline/` keeps the frozen original as evidence, compiled by
no product target.

Every existing test is listed in the PR as **kept**, **restated for Rings** or **retired with its reason**, none silently:

| Tests | Proposed |
|---|---|
| bounded, block-invariance, no-allocation, no-clicks, graph, patching, AT-03, -05, -06, -07, -09, -11, -12, -13, -15, ST-01, -03, CT-*, RG-*, RX-* | Kept, on the new engine |
| tuning, decay, AT-04 (sign and direction), ST-02, SR-02…06 | Restated per model, criteria registered before the numbers |
| AT-01, AT-02 (bit parity with the auditioned engine), ST-04, DV-05 "nothing changes with the resonator selected" | Retired: they protect the engine being replaced. AT-02's loading of an old patch is kept without the sound claim |
| DV-01…04, 06, 07 | Kept; topology tests added (§9) |
| `research/VoiceLab.cpp`, `tools/TunerCheck.cpp`, `tools/PluginCheck.cpp`, `tools/DepthCheck.cpp` | Each is listed too: they build the engine, name voices or depend on its sound. The lab keeps the original's renders as files, not as a voice |

## 3. Sample-rate adaptation

| Option | For | Against |
|---|---|---|
| **A. Rings at 48 kHz behind resamplers, in and out (proposed)** | Upstream untouched, one reference to compare with at every rate | Latency; the input is resampled too, because the broadcast is the exciter |
| B. Rescale coefficients per rate | No resampler, lower latency | Modifies most of `rings/dsp`, tables included; every rate needs its own qualification |

A (decided; up to 2.5 ms away from 48 kHz is accepted): at 48 kHz the resamplers are bypassed. Elsewhere two windowed-sinc polyphase
converters, preallocated, scheduled by sample position only. 24-sample blocks always. Every path that is not Rings (dry, reference,
DISSOLVE alone, and DISSOLVE after Rings) is delayed to match, so MIX and every transition stay aligned; DISSOLVE before Rings sees the
undelayed input. The latency depends only on the sample rate: never on the model, the voice, the DISSOLVE configuration or a parameter,
and the plugin reports exactly it.

**How pitch, decay and spectrum are compared (RP-03).** The same continuous-time signals, built analytically below 10 kHz and sampled at
each host rate, against the 48 kHz render of the same model, settings and seed. *Spectrum:* third octaves 100 Hz to 10 kHz of a 10 s
broadcast-like excitation, only bands within 40 dB of the loudest. *Decay:* Schroeder integration of the response to one burst, the time
for −10 to −40 dB extrapolated to 60 dB, in the whole band and, for the inharmonic and sympathetic models (several decays at once), in the
octaves around the fundamental and around the strongest other partial. *Pitch:* modal, the fundamental; inharmonic string, the three
strongest partials against the same partials at 48 kHz, since a harmonic ratio means nothing there; sympathetic, the spectral peaks of the
strings that stand within 30 dB of the strongest. Peaks by zero-padded, windowed FFT with parabolic interpolation.

## 4. Per-instance random state, thread safety

Each engine instance, active **and** retiring (§8), owns its generator word. A replacement for `stmlib/utils/random.{h,cc}`, first on the
include path, keeps upstream's generator and seed and reaches the word through a binding set around each call into Rings and cleared after
it. The binding may be per thread; the **state** is not: several instruments share a processing thread and an instance moves between
threads. Proved by test: isolation, deterministic reset, instances interleaved on one thread, concurrent threads, migration between
threads mid-stream, and no allocation on the first use of a fresh thread (RP-06, RP-07).

## 5. The three models

Modal, sympathetic strings, inharmonic string, in upstream's order. Production names are the owner's (no Mutable Instruments names on the
panel). Selector: one stepped control in the standalone, one host parameter in the plugin, both writing one atomic.

## 6. Parameters, IDs, automation, state

The ten IDs, their order, ranges and defaults do not change. `model` is the eleventh: `AudioParameterChoice`, version hint 2, three
choices with fixed indices, never reordered; AU order re-frozen with it last. Meaning is **not** assumed:

| Control (ID fixed) | Original meaning | LAB mapping (as auditioned) | What changes | To settle |
|---|---|---|---|---|
| PITCH | Root C2–C6 | note | Same | Kept |
| SHAPE | Ratio sets, strings to bell | structure | Different timbre axis; in the string model, dispersion with a dead zone near 0.25 | Kept as structure; curve per model |
| TONE | Damping filter cutoff | brightness | Also the excitation filter | Kept |
| **FEEDBACK** | Loop gain to 1.25: drone, self-oscillation, PANIC | damping (decay) | No self-oscillation; at 1.0 its cable has no room (measured: +100 % changes nothing) | Decay with headroom above the knob, or another musical reading of sustain. No external feedback loop only to reproduce the old knob. Listening |
| **DRIFT** | Movement: wander rate, depth and coupling | position (a place) | Motion becomes a static colour; its cable moves the place instead of the rate | Position alone; position **moved** by a slow wander (keeps DRIFT's meaning); or both. Listening |
| COUPLE | Master of every control cable | same | Same | Kept |
| STRIKE (input) | Excitation trade | input gain | §7 | Unresolved by decision |
| TUNE, MIX, LEVEL, STATIC | — | — | Same | Kept |

The mapping the owner heard is the default until the two open rows are compared by ear (R7).

**State.** Plugin: version 2 adds `model`; version 1 (no `model`) loads with the **modal** model (decided as the provisional default, final
after listening) and unchanged knobs; version 2 read
by the old build ignores it. Standalone: `labVoice` 3, 4, 5 become models 0, 1, 2; 0 becomes the default; 1 and 2 become the Dissolve
choice with the default model; cables, depths and MIDI maps load unchanged. Old projects **sound different by decision**; the release
notes say so. Fixtures saved from today's build are committed before anything changes.

## 7. Excitation and native strum

External excitation only, as auditioned. Native strum (`internal_exciter` with `strum`) is studied, not adopted: the flag also changes the
excitation filter and the sympathetic routing, so it cannot be switched per hit without a jump. Compare by ear, in LAB: none; upstream's
pluck with the flag always on; a WILDBAND burst added to the external input. STRIKE stays unresolved until its purpose is established; the
port and its saved cables stay.

## 8. Click-free model switching, tails

Two preallocated parts. A switch starts the new model on the idle one, crossfades the **excitation** in 10 ms, and lets the old part ring
out with silent input. It rests once it is below −60 dB of its level at the switch; at 8 s, if it is still above that (sympathetic strings
ring longer), it **fades out over 1 s**, raised cosine, never truncated. A switch during a ring-out fades the older tail over 20 ms, then
reuses that part: at most one tail at a time, so under rapid switching earlier tails are cut short by that fade, by design. Cost up to twice
during a tail; memory about 0.35 MB. Simpler fallback if the cost gate fails: 10 ms fade, switch, fade (tails lost), only with the
owner's agreement. **PANIC and host reset** account for every signal-holding part: both engines and their random words, the resamplers' histories, the
delayed dry path, DISSOLVE's history, the switching envelopes and any retiring tail. PANIC also does what it does today (RECEIVE off and
the stream cancelled in the plugin). A host's `reset()`, not handled today, clears the same signal state and leaves RECEIVE, the stream
and the receiver buffer alone; it is taken by the audio thread without a lock.

## 9. DISSOLVE

DISSOLVE is an accepted, required part of the instrument. What the owner accepted ran into the **original** resonator, so **no production
baseline merges that removes the original without a working combination with Rings**; experimental drafts may. Four configurations are
compared in LAB at matched levels and the owner chooses the topology: before Rings (grains excite it), after Rings (the resonance
dissolves), a blend of both ends, and Dissolve alone. Grain normalisation revisited. At most one new control, and only after.

## 10. Patching and modulation

Ports, cables, depths and COUPLE unchanged. Each destination is re-tested for sign, zero, depth and headroom per model, and any range that
leaves a cable without effect at ordinary settings is listed for the owner.

## 11. Standalone, AU, VST3

One `Engine` path, no LAB in the plugin. The three shells are compared with **injected** audio, the same sample-positioned controls and the same reset seeds, never with separate
live transmissions. Stereo: the broadcast's
width is gone in the wet path; mono compatibility and left/right balance are measured per model, as RP-19 defines. Decided: keep the auditioned character as far as
possible, remove the dropout (modal at position 0.5, where upstream's even set is empty), and compare alternatives by ear before it is
final. The models are not narrowed to meet a number.

## 12. Order of work

| PR | Content | Stop |
|---|---|---|
| R1 | State and settings fixtures from today's build; dependency default, pin check, manifest, notices | |
| R2 | Per-instance random state | |
| R3 | 48 kHz path, resamplers, dry alignment, latency | **Technical review** |
| R4 | Engine swap, original removed, test dispositions | |
| R5 | Model parameter, state 2, selector, switching and tails, host reset | |
| R6 | DISSOLVE topologies and strum options, in LAB | **Owner listening** |
| after R6's listening | Resampler configuration of RP-21 (44.1 kHz: C; 88.2, 96, 192 kHz: A; 48 kHz unchanged), requalified; if FILL is chosen, a focused comparison of its width | |
| R7 | FEEDBACK and DRIFT decided; ranges; re-baselined modulation; **gain-staging investigation** (below). [Record](RINGS-R7.md) | **Owner listening** ([sheet](R7-LISTENING.md)) |
| R8 | Convergence of the selected R6 and R7 behaviours; qualification run and evidence; host procedure. [Record](RINGS-R8.md) | **Review**: accepted 2026-12-01 |
| Final | The owner's configuration in all formats, the last qualification, the candidate. [Record](P1R-FINAL.md) | **Before installing** |

Roughly 7 to 9 working days, most of it R3 to R5 (this replaces the proposal's 5 plus 2). If it runs past Dec 17, R7's second option and R6's extra topologies give way first, not
the models, not DISSOLVE.

**Gain staging, a separate investigation in R7** (review of PR #35). Examine: gain staging across the selected DISSOLVE topology; FEEDBACK's semantics and DISSOLVE's regeneration; combined levels during model-tail transitions; internal headroom and how often the clip acts; whether targeted output-stage oversampling is warranted.
The safety clip is a final protection, not a compensation for unnecessarily high internal levels. Conversion artefacts (RP-21) and the clip's intrinsic nonlinear aliasing are kept apart. No aggressive limiting, compression or global filtering is introduced automatically; intentional saturation, dynamics and expressive feedback are preserved.

## Acceptance gates (registered now)

| ID | Gate |
|---|---|
| RP-20 | The standalone, the ROOM helper, AU and VST3 record macOS 12.0 as their minimum in the Mach-O headers; every API and library used is available there or guarded. That is compilation evidence: no older system is claimed without running on one |
| RP-01 | Configuring fails on a Rings or `stmlib` checkout that is not at the pin, not clean, or not its own repository; the compiled-file manifest matches |
| RP-02 | At 48 kHz, output equals direct `rings::Part` calls bit for bit, three models, 60 s of broadcast-like input with moving controls: same seed, parameters per 24-sample block, input gain, initialisation, and the known 24-sample offset |
| RP-03 | At 44.1, 88.2 and 96 kHz (and 192 if it runs): pitch within 5 cents, decay to −60 dB within 5 %, third-octave spectrum within 1 dB (100 Hz–10 kHz) of the 48 kHz reference; resampler images and aliases below −80 dB *(registered with no band, **not met above 20 kHz**; restated by the R3 technical review, 2026-11-30: below −80 dB for whatever lands at or below 20 kHz within the representable band of each agreed rate, the whole spectrum measured and reported; [why](RINGS-48K.md))* |
| RP-04 | Same output for host blocks of 1, 16, 24, 64, 511, 1024 at every rate, with identical **sample-positioned** control and automation sequences |
| RP-05 | Dry and wet aligned within one sample, in every voice and DISSOLVE configuration and through transitions between them; `getLatencySamples` equals the measured latency, within 0.5 ms at 48 kHz and 2.5 ms elsewhere, and does not change with model, voice or parameters |
| RP-06 | Instances isolated and deterministic from their own reset when interleaved on one thread, run on two threads at once, and moved between threads mid-stream; ThreadSanitizer 0 reports (with a positive control) |
| RP-07 | No allocation, lock or system call on the audio thread, including first use on a new thread, model switches and PANIC |
| RP-08 | Model switch while playing, all six pairs, also every 50 ms: no step above 0.03; the old tail decays as it would have without a switch, within 1 dB, until it rests or reaches 8 s, where it fades over 1 s without a step; under switches closer together than the tail, only the newest tail is kept and the older fades over 20 ms without a step |
| RP-09 | Silence in: below −90 dBFS after the model's decay. After PANIC or host reset with silent input: exact silence, also from mid-switch, mid-tail, in every DISSOLVE configuration and at every rate; with live input: nothing of the earlier signal. Reset leaves RECEIVE and the stream alone; PANIC does not |
| RP-10 | Bounded under the ceiling with hostile input and all controls at extremes, 10 minutes per model and rate; no NaN; no denormal slowdown |
| RP-11 | Ten parameter IDs, ranges, defaults and hosted order unchanged in AU and VST3; `model` last; automation of it recorded and replayed in the headless check |
| RP-12 | Fixtures from today's build (plugin states, settings, patches, depths, MIDI maps) load as §6 says, each field checked |
| RP-13 | Every modulation destination, per model: zero neutral, sign, depth, COUPLE 0, unavailable source neutral, click-free |
| RP-14 | Each Dissolve topology: silent in, silent out; bounded; nothing kept after deselection; no step on switching |
| RP-15 | Same samples from the standalone engine, AU and VST3 for the same injected audio, sample-positioned events and reset seed (a test input inert unless set, as the station list is today) |
| RP-16 | CoreAudio, radio live: worst callback at most 12 % of the period at 96 kHz / 32 with the costliest model, 20 % during a tail; 0 late callbacks; positive control detected |
| RP-17 | Every existing test accounted for (kept, restated, retired); RECEIVE, tuner, identity and depth suites unchanged and passing |
| RP-19 | *Dropout:* over a grid of structure, brightness, damping and position (5 values each, position including 0.5) with a fixed 5 s noise-burst input, no model has a channel more than 24 dB below the other, and moving position through 0.5 makes no step in either channel's level over 6 dB per 0.01. *Mono:* the mono sum L+R is not more than 6 dB below the power sum of the channels anywhere on the grid. *Character:* each model's mean width (side to mid energy) stays within 3 dB of the auditioned adapter's, the dropout cells excepted. Figures outside are listed for the owner, not narrowed away *(open; registered fixture run: [R6](RINGS-R6.md). If the owner prefers FILL: a focused comparison of the current and a wider fill; structure-dependent width only if fixed widths prove insufficient; character measured on a position sweep dense enough to see the affected region)* |
| RP-21 *(R3 review)* | Wherever Rings feeds a nonlinear or time-varying processor (output clip, DISSOLVE, later ROOM and Korupt): the audible-band difference against a band-limited reference is measured and reported, intended DSP apart from conversion artefacts; filtering or other resampling only if that evidence warrants it *(R4 to R6 review: investigated. **Accepted and frozen at the review of PR #35:** unwanted audible-band conversion products at most −90 dB at default drive and −80 dB at maximum reachable drive, thresholds selected after pilot measurements; validated on an independent set, both channels, all agreed rates, through connected paths as well as isolated processors; reference and near-silent signals defined: [RP-21](RP-21-INVESTIGATION.md). ROOM, Korupt and qualified feedback routing carry it. **Method amended at the final P1-R review, 2026-12-01:** half a second of silence before every signal; thresholds unchanged; registered results kept)* |
| RP-22 *(R3 review)* | Control timing: a control moved at host sample t is first heard at t plus the reported latency, for every control and voice, at every rate: exactly for MIX, LEVEL and mode changes, within one 24-sample block of Rings and one control tick for what Rings is told; measured |
| RP-18 | No code path or menu offers the original resonator; `tests/baseline` is in no product target |

RP-03, RP-05, RP-08, RP-16 and RP-19 carry proposed thresholds with no pilot behind them yet. If R3 or R5 shows one to be wrong it comes
back for review with the data; it is not adjusted to pass.

Musical acceptance (which mapping, which Dissolve topology, strum, default model, names) is the owner's, by ear, and is not one of these.
Passing them qualifies neither a host nor a release.

## Owner decisions (2026-11-30)

1. Rings and stmlib fetched at their pins by default, verified offline checkouts supported, nothing vendored.
2. Up to 2.5 ms away from 48 kHz, for correct decay, tuning and timbre.
3. Modal is the provisional default for new instruments and migrated states; final after listening.
4. FEEDBACK and DRIFT readings compared by ear; musical meaning over mere identifiers.
5. Tails kept across model switches, subject to the realtime gate.
6. The macOS deployment target is corrected in R1.
7. Modal stereo as auditioned as far as possible, without dropout; alternatives by ear.

Settled and not asked again: Rings replaces the original; DISSOLVE stays. Stops: R3 technical review, R6 and R7 owner listening, R8 final
review. If a threshold without a pilot proves wrong, the measurements and the reason come for review before it changes.

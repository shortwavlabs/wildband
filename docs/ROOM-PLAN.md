# WILDBAND — ROOM: source audit and implementation contract

**Status:** for review, 2026-12-01. Read-only research and planning: **no code is written, ported or integrated**, nothing is heard, nothing is qualified, and no production DSP enters the P1-R branches. Direction: [ROOM-SECTION.md](ROOM-SECTION.md) (owner, 2026-11-30). Earlier reading of the source: [WYRD-REUSE-RESEARCH.md](WYRD-REUSE-RESEARCH.md). It stops here, at this review.

**The owner's decisions, 2026-12-04:** all eight below are approved, with refinements (section 3). The implementation contract that replaces section 2's proposal is `docs/p1/ROOM.md`, registered before any code on ROOM's own branch, stacked on this one; it lists what differs from this proposal and why. Its baseline is `main` after #46, #47 and #48 (GC-2 with strict parsing, instrument-wide PANIC), not `9a1bb13`. Sections 1 and 2 stay as written: the audit and the proposal as reviewed.

ROOM is **essential**: three distinguishable parts, a **filter**, a **delay** and an **atmospheric reverb**, after the voice and before the output. Wyrd is the preferred start, not a requirement to transplant the VCV module. Wyrd's activation/excitation and TOUCH stay separate desirable features and are not prerequisites.

## 1. Source audit

Source: [shortwavlabs/vcv-tapestry](https://github.com/shortwavlabs/vcv-tapestry) at `48517c8` (its `main`, public), read in the local checkout without changing it. Measurements: a probe compiled outside that repository ([source and output](p1/evidence/room-wyrd-probe.txt)).

### What can be reused

| Part | Source | Reuse | Notes |
|---|---|---|---|
| **Delay** | `TimeFilterExperiment` (`src/dsp/wyrd-dsp.h`, about 170 lines) | **Yes, as the base of ROOM's delay** | Mono. 5 ms to 2.45 s (cap 2.75 s), cubic (Hermite) reads, five taps at 0.37/0.50/0.73/0.91/1.0 of the time, three diffusing allpasses, wow, a 12 ms smoother on the time (tape-like glide), filtered and "aged" feedback with an asymmetric polynomial and a `tanh` write, a feedback CV output. Its `coloredFeedback` input comes from Wyrd's Vult core: 0 without it |
| **Reverb** | `WyrdAmbientReverb` (same header, about 100 lines with its delay lines) | **Yes, as ROOM's reverb** | Mono in, stereo out: four input allpasses, a cross-coupled two-tank loop with damping, modulated reads, `tanh` in the loop, DC blocking, output clamp. In Wyrd only its mono sum is used; ROOM uses its two outputs |
| Small helpers | `DcBlocker`, `OnePoleLowpass`, `ControlSmoother`, `DelayAllpass`, `ReverbDelayLine` (same header) | Yes, with the two above | Coefficients are recomputed every sample with `exp`/`pow`: correct, and cheap enough (below); moved to control rate when ported |
| **Filter** | Wyrd has none to reuse as a part of its own: its "filter" is a one-pole inside the delay's loop and wet path | Wyrd's stays inside the delay, as its tone | Two candidates for ROOM's filter: WILDBAND's own **TPT state-variable filter** (in `Engine.h`, the REFERENCE chain: linear, stable under fast modulation, low-, band- and high-pass from one structure) or Tapestry's **`MoogVCFDSP`** (`src/dsp/tapestry-effects.h`, 24 dB low-pass, `tanh` at its input, resonance to 3.99, Euler one-poles). Decision 2 |
| Not reused | `WyrdCoreProcessor` and the Vult core, `StrengthProcessor`, `AgitationGenerator`, the TOUCH matrix, `WyrdEngine`, `Wyrd.cpp`/`.hpp` (VCV panel, parameters, lights, JSON, ±5 V scaling) | — | Activation/excitation and TOUCH are separate features; the VCV module's controls, drawing and infrastructure are replaced by WILDBAND's |

### Provenance and licence

| Question | Finding |
|---|---|
| Who wrote it | `wyrd-dsp.h`, the generated Vult code, the Vult sources and `tapestry-effects.h`: the owner, alone (Git history). Six commits by an automated agent exist in that repository; none touches these files |
| Licence | Tapestry: GPL-3.0-or-later (`plugin.json`; `LICENSE.md` is the GPLv3 text). WILDBAND: AGPL-3.0-only ([LICENSING.md](LICENSING.md)). GPLv3 section 13 allows combining GPLv3 code with AGPLv3 code; and since the owner is the only author of these files, the owner can license them to WILDBAND as AGPL-3.0-only. Decision 1 |
| Vult | Only `WyrdCoreProcessor` needs the generated `wyrd_core` and its runtime `vultin` (MIT, © 2015 Leonardo Laguna Ruiz). But `wyrd-dsp.h` includes `generated/wyrd_core.h` at its top, so the port **extracts** the delay and the reverb into WILDBAND sources without that include: no Vult code and no Vult notice are needed for ROOM |
| Reused-code disclosure | The contest asks for it: the port names the repository, the commit and the files, in `THIRD-PARTY-NOTICES.md` or, if relicensed, in `docs/LICENSING.md` |

### Behaviour measured (probe, outside the repository)

| | Delay (`TimeFilterExperiment`, mono) | Reverb (`WyrdAmbientReverb`) |
|---|---|---|
| Wyrd's own tests at `48517c8` | 2 800 449 checks, 0 failed (all of Wyrd) | (same run) |
| Cost per sample | 86 to 153 ns: 0.4 % of one core at 48 kHz, 1.7 % at 192 kHz, per channel | 55 to 85 ns: 0.3 % at 48 kHz, 1.1 % at 192 kHz |
| Memory | 4.5 MB per instance, sized for 384 kHz whatever the rate | 3.1 MB, fixed |
| Decay to −60 dB after 2 s of noise | DECAY 0.28: 0.5 to 0.6 s; 0.7: 1.1 to 1.5 s; 1.0: never reached, **because its own noise (below) lies above that threshold**, not because it holds | DECAY 0.28: 1.9 to 2.1 s; 0.7 and 1.0: longer than 20 s |
| Loudest sample after 20 s of silence | **−68.5 to −89 dBFS: never silent.** It adds noise by design, of peak (0.000015 + 0.00042 × DECAY²) × (1.45 − ABSORB): −87.8, −74.5 and −68.6 dBFS at DECAY 0.28, 0.7 and 1.0 (ABSORB 0.6), which is what was measured | DECAY 0.28: −411 to −423 dBFS; 0.7: −34 to −40 dBFS (a very long decay); **1.0: −3.8 to −4.2 dBFS (it holds)** |
| Peak, input −10 dBFS | −11 dBFS | −12 dBFS at DECAY 0.28, **−2.7 to −3.1 dBFS at 1.0** |
| Sample rates | Clamps to 1 to 384 kHz | **Clamps to 192 kHz** (WILDBAND runs to 192 kHz: enough) |
| Loop gain (from the code) | What it writes back: up to 1.13 × (0.12 + 0.88 × ABSORB) of its filtered taps: 0.73 at ABSORB 0.6, **1.13 at ABSORB 1.0**. **Measured afterwards (2026-12-01): at full ABSORB it sustains itself from DECAY 0.8, at −1.5 to −4.5 dB RMS, close to full scale; at ABSORB 0.85 only at DECAY 1.0 (−6 dB RMS); below that it decays to its noise floor** (−80 to −86 dB RMS within 15 s) (without Wyrd's core feeding it) | The tank writes `tanh(1.12 × …)` of a loop scaled by its decay gain: **above unity from DECAY 0.714** (0.991 at 0.7, 1.10 at 1.0), so it grows until its own saturation and holds there |

The earlier figures in [ROOM-SECTION.md](ROOM-SECTION.md) ("idles at −105 dBFS", "4.4 MB") came from a first reading; the measured ones above replace them: the idle floor depends on DECAY and ABSORB as stated, and the memory is 4.5 MB as written, 0.5 to 2.1 MB per channel once sized for the rate.

### What the port has to change (Rack-independent, realtime)

1. **Memory sized at `prepare()`** for the actual rate (the delay: 2.75 s at the rate, 0.5 MB per channel at 48 kHz, 2.1 MB at 192 kHz), allocated off the audio thread; nothing allocated after.
2. **Clearing on the audio thread in pieces** (PANIC, a host reset): Wyrd's `reset()` fills 4.2 + 3.1 MB at once. As DISSOLVE does (`forgetSome`), with exact silence when it is done; `reset()` only off the audio thread.
3. **Silence after silence.** The delay's built-in noise breaks WILDBAND's requirement (below −90 dBFS after the decay, exact silence after a reset or PANIC). Proposed: the noise follows the delay's own recent activity and is exactly zero once that has decayed. Decision 5.
4. **Bounded decay.** The reverb's loop gain passes unity at DECAY 0.714: above it, it grows until it saturates and then holds. The delay's reaches 1.13 at full ABSORB, and it does hold there from DECAY 0.8, near full scale (measured). **A loop above unity gain until it saturates is exactly the mechanism of P1-R's RP-21 build-up finding** (it multiplied conversion's alias residue by 50 to 70 dB before saturating), so it is also a qualification risk, not only a musical one. Proposed: the controls are mapped so that their whole range below the stop stays under unity loop gain and decays; the hold is only at the stop. Decision 4.
5. **Stereo.** The delay is mono: two instances with the same controls and a slight difference of tap times (proposed), so that Rings' and DISSOLVE's stereo survives. The reverb is used with both outputs.
6. **Control rate.** Coefficients (`exp`, `pow`, `sin`) computed every 16 samples (the engine's control interval), with the engine's parameter smoothing; the delay's own 12 ms time smoother and its wow stay (they are its character).
7. **Inputs in WILDBAND's scale** (±1 full scale), not Rack's ±5 V; Wyrd's internal clamps (±1.2 in the loop, ±1 out) kept.
8. **Determinism.** The delay's noise generator is seeded per instance and reset with it; nothing is shared between instances (the lesson of R2).

## 2. Implementation contract (proposed)

### Signal flow

```
voice (Rings, DISSOLVE)  ─►  FILTER  ─►  DELAY  ─►  REVERB  ─►  ROOM's mix  ─►  MIX, LEVEL, safety clip
                                 │           └─(its own feedback, toned, aged)
                                 └─ dry, for ROOM's mix
```

One serial path, in this order: the filter shapes what enters the space, the delay repeats and smears it, the reverb places it. **Each part has its own amount**, so each is distinguishable and can be left out: FILTER at its open end is transparent; DELAY and REVERB at 0 pass the signal on unchanged. Proposed defaults: **ROOM off**, for a new instrument and for every saved session from before ROOM, so that the accepted sound is unchanged until the owner decides otherwise (decision 8). FILTER at its open end is close to transparent but not exactly: only ROOM off is a true bypass. The order is a proposal for the listening session (decision 3): the alternative is the delay and the reverb side by side, both after the filter.

### Controls: nine, each a modulation destination

| Control | Proposed range, law | Default (new instrument) | Maps to |
|---|---|---|---|
| ROOM | off / on (a saved choice, like DISSOLVE's place) | **off** | **Off is the path without ROOM**: the engine's output sample for sample as today's (gate below) |
| CUTOFF | 20 Hz – 20 kHz, exponential | open (20 kHz) | Filter frequency |
| RESONANCE | 0 – just below self-oscillation | 0.2 | Filter Q (or the ladder's feedback) |
| TIME | 5 ms – 2.45 s, exponential (Wyrd's map) | 0.35 s | Delay time; glides as on tape |
| REPEATS | none – long; **holds only at the stop** | low | Delay feedback (Wyrd's DECAY) |
| AGE | clean – worn | middle | One control for Wyrd's ABSORB and its loop filter: how much each repeat darkens, smears and wears |
| DELAY | 0 – 1 | 0 | The delay's amount |
| SIZE | small – very large | small | Reverb size (Wyrd's SIZE; its diffusion fixed at 0.6, its modulation following size) |
| DECAY | short – long; **holds only at the stop** | short | Reverb decay, remapped (decision 4) |
| REVERB | 0 – 1 | 0 | The reverb's amount |

Each of the nine is a modulation destination; ROOM on/off is configuration. Not exposed: diffusion, the reverb's tone (it follows AGE), wow depth (it follows REPEATS and AGE, as in Wyrd), the tap weights. Few controls on purpose; each of the nine changes something audible.

### Ports (prefix `space.`, never `room.`: see [ROOM-SECTION.md](ROOM-SECTION.md))

| ID (proposed) | Type | Meaning |
|---|---|---|
| `space.audio_in` | audio, stereo, in | Normalled from the voice |
| `space.audio_out` | audio, stereo, out | Normalled to MIX/LEVEL |
| `space.cutoff_in`, `space.resonance_in`, `space.time_in`, `space.repeats_in`, `space.age_in`, `space.delay_in`, `space.size_in`, `space.decay_in`, `space.reverb_in` | CV, in | One destination per control; bipolar depth per cable, combination as the patch field's rule |
| `space.clear_in` | trigger, in | Empties the delay and the reverb within 50 ms, fading (not a click); rate-limited. **Reserved:** the trigger type arrives with P2; until then CLEAR is a panel button |
| `space.motion_out` | CV, out | The delay's feedback motion (Wyrd's CV2), smoothed, 0 when silent |

**In the first build:** the audio input and output, the nine CV inputs (today's unipolar CV type, depth per cable) and `space.motion_out`; `space.clear_in` waits for the trigger type. IDs become permanent when they first ship. Each goes into the [inventory](PORTS-AND-PARAMETERS.md) with every field it requires, in the same change as the code.

### Behaviour

| Subject | Contract |
|---|---|
| Feedback and headroom | Only the delay's loop and the reverb's tank feed back, each saturating inside (Wyrd's `tanh` and clamps at ±1.2), outputs clamped at ±1. how far ROOM's output can rise above its input at the most it reaches is measured and written down before RP-21's products; the output stage's safety clip is not used as ROOM's limiter |
| Dry/wet | Each part's amount is a crossfade that keeps level (equal power), so turning ROOM up does not jump |
| Smoothing | All nine at the engine's parameter rate (15 ms); TIME additionally through the delay's own glide; CUTOFF smoothed exponentially. No zipper, no click on any jump (checked as RP-04/RP-07 are) |
| Tails | Changing the model, DISSOLVE's place or a preset does not cut ROOM's tails. Lowering an amount fades the part's output, its memory keeps ringing until it has decayed |
| Reset, PANIC | A host's reset and PANIC: exact silence, the memory emptied in pieces on the audio thread; RECEIVE untouched by a reset (as now) |
| Latency | None added: ROOM reads nothing ahead. The plug-in's reported latency stays Rings' path's |
| Rates, blocks | 44.1 to 192 kHz; the same output for any host block size with the same sample-positioned controls (as RP-04) |
| State | Plug-in: the nine as **host parameters appended after MODEL** (new stable IDs, an AU version hint above MODEL's; the eleven's IDs, order and defaults untouched); ROOM on/off saved in the plug-in's state, version 4; older states open with ROOM off. Standalone: settings keys; older settings open with ROOM off. Decision 6 |
| Formats | One engine for the standalone, the AU and the VST3; the plug-ins' temporary panel gets the nine knobs |
| Cost | Measured in the host-like timing test (RP-16): proposed budget, ROOM at most 3 % of the period at 96 kHz / 32 on top of today |

### Qualification (focused)

| Gate | What |
|---|---|
| **ROOM off is today's sound** | With ROOM off, the engine's output is sample for sample that of `9a1bb13`'s engine, every model, place and mode, in the engine and in the built AU and VST3 (as RP-02 and RP-15); older states and settings open so |
| Silence | Below −90 dBFS after the decay at every place, rate and amount below the stop; exact silence after a reset and PANIC; staying so (as RP-09) |
| Bounds | Hostile input, every control at its ends, ten minutes per rate: finite, under the ceiling, no denormal slowdown (as RP-10) |
| Invariance | Block sizes and rates (as RP-04); allocation-free and lock-free on the audio thread (as RP-07); two instances on two threads (as RP-06) |
| Formats | The plug-ins equal the engine sample for sample; state and migration (as RP-12, RP-15) |
| **RP-21** | ROOM is fed by Rings and has nonlinear stages and feedback, so RP-21 applies by its amended method, **in P1**: its operating range and maximum reachable drive written down first; each part alone and the connected path; settled, onset, build-up, sustained feedback and decay measured apart; thresholds −90/−80 dB unchanged. The P1-R build-up finding (a loop above unity gain multiplying conversion's alias residue) is tested for directly, in both loops: the delay at high REPEATS and full AGE, the reverb's tank at long DECAY, **and the hold at the stop, which is inside ROOM's registered operating range** (so its build-up and its settled hold are measured, not excused) |
| Timing | RP-16's real-time test with ROOM on |
| Listening | One focused session, below |

Proportion: these are P1-R's gates reused, not a new research campaign; the source's own 2.8 million test checks are kept as reference vectors where they apply.

### The owner's listening session (about 40 minutes)

With the accepted defaults of Rings and DISSOLVE, at matched levels, live radio and the usual test material: (1) each part alone, at its useful settings; (2) the order: serial (proposed) against delay and reverb side by side; (3) the ranges and defaults of the nine, and whether AGE is one control or two; (4) the reverb's long end and its hold at the stop; (5) the filter: state-variable or ladder, if both are offered; (6) two or three patches with cables (radio level into TIME, EARSHOT hits into CLEAR or DECAY). Answers go into the contract before integration.

## 3. Decisions needed to begin implementation

| # | Decision | Proposed |
|---|---|---|
| 1 | The licence of the ported delay and reverb in WILDBAND | The owner licenses their own Tapestry code to WILDBAND as AGPL-3.0-only (simplest: one licence, a line in LICENSING.md and the notices naming the source); the alternative keeps GPL-3.0-or-later headers in a separate directory |
| 2 | The filter | WILDBAND's state-variable filter (lowest risk, linear, its own code); the Tapestry ladder offered at the listening session if a 24 dB character is wanted (it brings a `tanh` stage into RP-21) |
| 3 | The order | Serial: filter, delay, reverb, each with its amount; the side-by-side alternative heard at the session |
| 4 | The long end of REPEATS and DECAY | Bounded decay over most of the range, holding only at the stop (Wyrd holds from about 0.7) |
| 5 | The delay's built-in noise | Kept as part of its character while it sounds, exactly zero once the delay has decayed |
| 6 | Host parameters | The nine appended after MODEL with new stable IDs; older sessions open with ROOM off |
| 7 | The branch | ROOM's code on a new branch from `main` after P1-R's integration (or, if that waits, stacked on #38 as its own draft PR); never on the P1-R branches |
| 8 | What a new instrument opens with | ROOM off (the accepted sound unchanged) until the listening session decides whether a new instrument opens with ROOM audible, and how |

### The owner's decisions (2026-12-04)

| # | Decided |
|---|---|
| 1 | As proposed, and limited: the portions of Tapestry's delay and reverb for which the owner holds the copyright are incorporated into WILDBAND under AGPL-3.0-only. The provenance findings are verified again; the source repository, commit, files and modifications are recorded in `LICENSING.md`. Tapestry's own licence is unchanged; no third-party code is relicensed |
| 2 | WILDBAND's TPT state-variable filter; no ladder unless the audition establishes a need |
| 3 | Serial, voice → FILTER → DELAY → REVERB → the output path, the three keeping their own boundaries for P2's routing. No parallel variant is built for comparison. The stereo image is kept throughout and qualified explicitly: stereo input, channel balance, mono compatibility, decorrelation |
| 4 | Bounded, progressively longer decay below the stop; an intentional sustained hold at the stop, musically expressive, bounded and stable, never uncontrolled growth into saturation; the hold is inside the registered operating range and its qualification |
| 5 | Wyrd's aged character and its noise are kept while the delay is active; the noise decays to exact silence once its activity has ended, never excites the loop on its own and never prevents silence after PANIC |
| 6 | The nine controls, each host-automatable and a patchable modulation destination, appended after every established host parameter (IDs, order, automation and MIDI mappings of the established ones unchanged), with explicit migration defaults, also for a state restored into an instance already configured. ROOM on/off is saved configuration; CLEAR stays a panel trigger until P2's trigger ports. IDs in `space.*`, kept apart from the microphone's `room.*` |
| 7 | A new branch from `main` after #46–#48 (stacked on this one, which is first brought up to that `main`); never on a baseline without GC-2 and instrument-wide PANIC |
| 8 | ROOM off for new instances and migrated projects, sample for sample the accepted sound of the newly integrated baseline (not `9a1bb13`); the defaults of a new instrument are decided at the audition; older projects keep opening with ROOM off |

Also decided: Wyrd's character kept, only its Rack-independent DSP extracted; memory allocated at `prepare()`, nothing allocated or blocking on the audio thread; bounded incremental clearing with immediate invalidation, so that old tails never return; CLEAR acts on ROOM only, PANIC on the whole instrument; bypass transitions and tails defined; no added latency; no unsafe feedback at any combination of REPEATS, AGE and DECAY; the nine in the complete shared prototype interface of the standalone, the AU and the VST3 (the temporary plug-in panel above is obsolete), distinguished from the microphone; production UI and Blender work deferred. RP-21 is kept, not weakened, and does not replace P2's connected-path exit gate. One sealed, playable development candidate (standalone, AU, VST3) for the owner's audition; technical qualification is not musical acceptance.

**Not measured by this audit:** the delay with Wyrd's core feeding it (not used in ROOM); anything heard.

**Estimate:** the port and its gates two to three days, the listening session, then integration; RP-21 is the longest part (it took the most time in P1-R). It fits the December 10 target only if P1-R's integration happens on December 3 and the decisions above are taken first; Korupt shares that week.

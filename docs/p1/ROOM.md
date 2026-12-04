# WILDBAND — ROOM: the implementation contract and its qualification (registered before the code)

**Status:** registered 2026-12-04, before any production code of ROOM. **Pilot values set by §5** (2026-12-04), after the pilot measurement and before any qualification run. **The eight decisions are the owner's** (2026-12-04, below). Research and the source audit: [ROOM-PLAN.md](../ROOM-PLAN.md) (#39, on which this branch is stacked), [ROOM-SECTION.md](../ROOM-SECTION.md). Nothing here is heard yet; technical qualification is not musical acceptance (the owner's audition decides that).

**Baseline:** `main` after the development integration of #46, #47 and #48 (`488987a`): GC-2 (saved MIDI targets by name, strict parsing) and instrument-wide PANIC are in it. "Today's sound" below means that baseline's engine, not `9a1bb13`'s.

**Where each figure comes from.** (O) the owner's decisions; (39) #39's contract; (E) an established WILDBAND gate reused; **(pilot)** this contract's own starting value. Pilot values are set once, by an amendment to this file after a pilot measurement of the port and **before any qualification run**; after that, changing one needs the owner's approval, as any registered threshold.

## 1. The owner's decisions (2026-12-04)

| # | Decision |
|---|---|
| 1 | **Licence.** The owner's own Tapestry code (the delay and the reverb of Wyrd, `src/dsp/wyrd-dsp.h`) is incorporated into WILDBAND under AGPL-3.0-only. Tapestry's own licence is unchanged; no third-party code is relicensed. Provenance and modifications: [LICENSING.md](../LICENSING.md) |
| 2 | **Filter:** WILDBAND's TPT state-variable filter. No ladder unless the audition asks for one |
| 3 | **Serial:** voice → FILTER → DELAY → REVERB → the output path. Three processors with their own boundaries, so that P2's patch field can route them apart later. No parallel variant built for comparison. The stereo image is kept throughout and qualified |
| 4 | **REPEATS and DECAY:** bounded, progressively longer decay below the stop; a sustained hold at the stop, bounded and stable, never growth into saturation. The hold is inside the registered operating range |
| 5 | **The delay's noise:** kept while the delay is active; exactly zero once its activity has ended. It never excites the loop on its own and never prevents silence after PANIC |
| 6 | **Nine controls,** host-automatable and patchable: CUTOFF, RESONANCE, TIME, REPEATS, AGE, DELAY, SIZE, DECAY, REVERB. Appended after every established host parameter; IDs in `space.*`; explicit migration defaults. ROOM on/off is saved configuration; CLEAR is a panel button until P2's trigger ports |
| 7 | **Branch:** from `main` after #46–#48; never on a baseline without GC-2 and instrument-wide PANIC; #39 reconciled first |
| 8 | **ROOM off** for new instruments and migrated projects, sample for sample today's sound. The defaults of a new instrument are decided at the audition |

### What differs from #39's proposal

| #39 proposed | Now | Why |
|---|---|---|
| Gated against `9a1bb13` | Against `488987a` (the integrated `main`) | Decision 8 |
| Plug-in state version 4 | Version 3 with new optional attributes (RM-16) | An older build (`46a5101`) keeps reading the state; nothing it knows changes |
| `space.audio_in/out`, `space.motion_out` in the first build | Not in this build: P2 | Decision 3 keeps the processors' boundaries for P2's routing; no P1 consumer of an audio or motion port is needed |
| CLEAR as a trigger input, reserved | A panel button | Decision 6 |
| The plug-ins' temporary panel gets the nine knobs | The shared prototype interface, all three formats | The owner: the temporary panel is obsolete |
| Ladder offered at the session | Not built | Decision 2 |
| Side-by-side order heard at the session | Not built | Decision 3 |
| Memory emptied in pieces per block | Invalidated by sample count (RM-09) | The output after PANIC must not depend on the host's block size (RM-19) |
| — | The microphone shown as MIC | The owner: keep ROOM and the legacy `room.*` microphone apart in the interface |

## 2. What is built

```
voice (Rings, DISSOLVE; REFERENCE in its mode) ─► FILTER ─► DELAY ─► REVERB ─► MIX, LEVEL, safety clip
                                                   (SVF)   (Wyrd's   (Wyrd's
                                                           delay ×2)  reverb, mid in, stereo out)
```

- **Where:** on the wet voice, after the resonator's latency alignment and before MIX: the dry radio and DRY mode are not processed (ROOM is "after the voice, before the output").
- **FILTER:** a low-pass TPT state-variable filter per channel. CUTOFF 20 Hz to 20 kHz (exponential, held below 0.45 × the rate); RESONANCE from Q 0.5 to Q 12 (pilot), never self-oscillating. No amount: at its open end it is close to transparent, not exactly.
- **DELAY:** Wyrd's `TimeFilterExperiment`, one per channel, the right one's times 3 % (pilot) longer and its noise seeded apart. TIME 5 ms to 2.45 s (Wyrd's map, its 12 ms glide and wow kept). AGE drives Wyrd's ABSORB inverted (clean = bright and persistent, worn = dark and lossy) and its loop filter together. DELAY is an equal-power crossfade from its input to its output.
- **REVERB:** Wyrd's `WyrdAmbientReverb`, fed the mid of its input, both outputs used. SIZE as Wyrd's; diffusion fixed at 0.6; tone follows AGE; modulation follows SIZE. REVERB is an equal-power crossfade.
- **Host parameters and engine controls:** ROOM's nine are a separate set in the engine (they do not grow the voice's ten), so the voice's couplings (the knob row, the settings keys, the MIDI action numbers) are untouched; the plug-in adds the nine after MODEL explicitly.
- **What the port changes** (each named in LICENSING.md): memory sized at `prepare()` for the rate; control-rate coefficients; the loop gains remapped (RM-06, RM-07); the noise gated (RM-08); invalidation by sample count (RM-09); no `1e-24` offsets (silence must be able to reach zero); Rack's ±5 V scaling removed.
- **Not in this build** (P2, the patch field): `space.audio_in/out`, `space.motion_out`, the CLEAR trigger input, the ladder, any parallel routing.

## 3. Requirements

| | Requirement |
|---|---|
| RM-01 | **ROOM off is a true bypass:** the engine's output sample for sample the baseline's, every model, DISSOLVE place and mode, at 44.1 to 192 kHz; ROOM is not processed while off (O) |
| RM-02 | **On and off without a click:** a 20 ms (pilot) crossfade each way. Turned off, ROOM's tails fade out with it and its memory is invalidated (RM-09); turned on, it starts from silence. Older tails never return |
| RM-03 | **Stereo** (O: qualified explicitly): a mono input gives L and R within 1 dB (pilot) of each other; a hard-left input keeps its dry and delayed sound on the left (less than −40 dB (pilot) on the right with REVERB at 0); the reverb's two outputs are decorrelated (correlation of the tail below 0.5 (pilot)); the mono sum of ROOM's output is within 3 dB (pilot) of the mean of L and R in energy (no cancellation) |
| RM-04 | **Levels:** each part's amount is equal-power (39); each part's output is bounded (±1 inside Wyrd's clamps); the safety clip is not ROOM's limiter (39): how far ROOM's output rises above its input at RM-12's inputs is measured and written down; pilot bound 6 dB above the input's peak, at most −1 dBFS |
| RM-05 | **Smooth controls:** the nine smoothed as the engine's (15 ms, E), TIME also through the delay's own glide; no zipper or click on any jump (as RP-04 and RP-07 check, E) |
| RM-06 | **Bounded decay below the stop** (O): for REPEATS < 1 and DECAY < 1, at every AGE, SIZE, TIME, CUTOFF and RESONANCE, every loop stays below what sustains it: the reverb's tank by construction (its gain per pass, `1.12 × decay gain`, at most 0.97 (pilot); its allpasses, damping and interpolation cannot add gain); the delay's loop, whose taps, filters and allpasses make an exact bound impractical, by its mapping, at most 0.9 (pilot) of the gain measured to sustain it at its worst AGE, TIME and CUTOFF. Measured: after 2 s of noise at −10 dBFS, below −90 dBFS (E) within 60 s (pilot) at the longest settings |
| RM-07 | **The hold at the stop** (O): REPEATS at 1 (or DECAY at 1) sustains what is in the loop; a held sound stays within ±3 dB (pilot) over 30 s; whatever the input, the loop's level never passes −6 dBFS (pilot): a level control in the loop, not saturation; leaving the stop decays again (RM-06) |
| RM-08 | **The delay's noise** (O): its amount is Wyrd's, times a gate. The gate follows only the delay's **input** (the filter's output), never the loop, so the noise cannot keep itself alive: open while that input is above −90 dBFS (pilot), closing over the loop's current decay time, capped at 10 s (pilot). **During a hold** with silent input the noise fades out within that cap; the hold keeps sustaining what the loop holds, with no new noise. From silence (a cleared ROOM, silent input), ROOM's output is exactly zero at every setting, the stops included, for 60 s (pilot) |
| RM-09 | **PANIC** (O): exact silence from PANIC's block. Every delay line of ROOM counts the samples written since it was invalidated, and reads anything older as zero: invalidation is immediate and needs no clearing pass, each sample written replaces one stale one (bounded work, one per sample), and nothing written before PANIC can ever be read again. The small states (filters, smoothers' internal states, DC blockers, the noise gate) are zeroed at once. Proof: loops filled at the stops, PANIC, then silent input: exactly zero for 30 s (pilot); ROOM sounds again at once with new input |
| RM-10 | **CLEAR** (O: ROOM only): its wet parts fade out within 50 ms (39), then its memory is invalidated as RM-09; the dry voice and the rest of the instrument are untouched; nothing from before returns |
| RM-11 | **A host's reset** (prepare, reset): exact silence, as PANIC for ROOM |
| RM-12 | **Bounds:** hostile input (±4, full-scale square and noise), every control at its ends, five minutes per rate (pilot): finite, bounded, no denormal slowdown (as RP-10, E) |
| RM-13 | **Real time** (O): no allocation, lock or blocking call on the audio thread; memory allocated at `prepare()` for the rate; no added latency (the plug-in's reported latency unchanged); ROOM on at its heaviest costs at most 3 % of the period at 96 kHz / 32 samples (39), measured as RP-16 |
| RM-14 | **Host parameters** (O): the nine appended after MODEL, IDs `space.cutoff`, `space.resonance`, `space.time`, `space.repeats`, `space.age`, `space.delay`, `space.size`, `space.decay`, `space.reverb`, version hint 3 (above `model`'s 2). The eleven established keep their IDs, order, hints, defaults and automation, compared in the built AU and VST3 against `46a5101`'s sealed bundles |
| RM-15 | **MIDI and modulation** (O): the nine are MIDI-learnable, saved by their IDs (GC-2's names); each has a CV input in the patch field (`space.<control>_cv_in`), depth per cable |
| RM-16 | **State** (O): the plug-in's state stays version 3: `space` (on/off) and the nine by ID are new optional attributes. Absent, ROOM is off and the nine take their migration defaults (the new-instrument defaults), also when restored into an instance already configured otherwise. `46a5101` restoring a new state keeps its eleven parameters and MIDI map, and drops only the cables to `space.*` ports (its loader skips a cable whose port it does not know and keeps the others). Standalone: settings keys `space` and `paramCUTOFF`…; older settings open with ROOM off |
| RM-17 | **Interface** (O): one ROOM section in the shared prototype interface, standalone, AU and VST3: ROOM on/off, CLEAR, the nine knobs. The microphone feature is shown as MIC (its `room.*` IDs unchanged), so the two are never confused |
| RM-18 | **RP-21** applies (Rings feeds ROOM's nonlinear loops), by its amended method, thresholds unchanged (−90 dB at default drive, −80 dB at maximum reachable drive; E, O: not weakened, not a replacement for P2's connected-path exit gate): ROOM alone and the connected path, both channels, every agreed rate; both loops at their longest decays below the stop; **the hold at the stop, its build-up and its settled state measured, not excused** |
| RM-19 | **Invariance** (as RP-04 and RP-06, E): ROOM on, the same output for any host block size with the same sample-positioned controls, PANIC and CLEAR included; two instances on two threads share nothing |

**Default drive** for RP-21: the instrument's defaults with ROOM on at DELAY 0.5, REPEATS 0.5, REVERB 0.5, DECAY 0.5. **Maximum reachable drive:** the hottest registered voice drive with ROOM at RESONANCE 1, DELAY 1, REPEATS 1, REVERB 1, DECAY 1, SIZE 1.

## 4. Tests (registered before the code)

| | Covers | Case |
|---|---|---|
| RQ-01 | RM-01 | **Reference captured before the first engine edit:** a test renders the baseline engine (every model, place, mode, 44.1/48/96/192 kHz, 10 s of the test sources) and compares a digest of its output samples with a table committed from `488987a` in the same commit as the test, before ROOM's code. After ROOM: identical digests with ROOM off. (The frozen engine in `tests/baseline/` is P0's, `9c0a409`: not this reference.) The built AU and VST3 with ROOM off against the engine (as RP-15) |
| RQ-02 | RM-02 | ROOM switched on and off during a tone: no step above the tone's own sample-to-sample change; after off then on, silent input gives exact zero |
| RQ-03 | RM-03 | Mono, hard-left and decorrelation measurements as stated |
| RQ-04 | RM-04, RM-12 | Hostile inputs and controls at their ends, per rate: finite, bounded, the peak ratio written down |
| RQ-05 | RM-05 | Each control jumped end to end during a tone: no click (as RP-07's check) |
| RQ-06 | RM-06 | A grid of REPEATS and DECAY at 0.25/0.5/0.75/0.95, AGE 0/0.5/1, SIZE 0/1, TIME short/long: decay below −90 dBFS within the bound |
| RQ-07 | RM-07 | The stops: a held tone within the bound over 30 s; hot noise into the hold: the loop never above its ceiling; the stop left: decays |
| RQ-08 | RM-08 | From a cleared ROOM, silent input at every setting including the stops: exactly zero for the bound. **A burst at the highest loop gain below the stop** (REPEATS 0.99, AGE 0 and 1) and at the stop: the noise term reaches exactly zero within its cap and stays there; below the stop the output then falls below −90 dBFS within RM-06's bound |
| RQ-09 | RM-09, RM-11 | Loops filled at the stops, PANIC (and, separately, reset): exact zero from that block and for the bound with silent input; new input sounds at once |
| RQ-10 | RM-10 | CLEAR during a held tail: wet below −90 dBFS within 50 ms, the dry voice unchanged, nothing returns |
| RQ-11 | RM-13 | Allocation and lock checks on the audio thread with ROOM on (as RP-07); the plug-in's latency unchanged; RP-16's timing test with ROOM on at its heaviest |
| RQ-12 | RM-14, RM-16 | The hosted AU's and VST3's parameter lists: the first eleven's order, IDs and hints equal to the sealed `46a5101` bundles', the nine after them; states with and without the new attributes, restored into fresh and configured instances; the sealed `46a5101` VST3 restoring a new state with a `space.*` cable (MC-04's method); standalone settings old and new |
| RQ-13 | RM-15 | MIDI learn on a ROOM knob saved and restored by name; a cable into each `space.*` input moves its control |
| RQ-14 | RM-17 | The editor check (UI-01) with the ROOM section: every control present, nothing overlapping; ROOM on, CLEAR and a ROOM knob by mouse act on the processor; the standalone driven once by hand |
| RQ-15 | RM-18 | RP-21's harness, ROOM alone and connected, at the drives above, including the stops |
| RQ-16 | RM-19 | RP-04's block-size harness with ROOM on and its controls, PANIC and CLEAR in the script; RP-06's two-instance checks with ROOM on |
| RQ-17 | (regression) | The existing suites: unit tests, Rings, state, settings, plug-in, PANIC (in process and hosted), RECEIVE, lifecycle, tuner, editor |

**Negative controls:** RQ-01 is checked to fail when ROOM is forced on; RQ-08 is checked to fail with the gate fed from the loop instead of the input, and with the gate removed; RQ-09 is checked to fail with invalidation disabled; in a scratch build each time. **Musical acceptance** is the owner's, at the audition: one sealed candidate, standalone, AU and VST3.

## 5. The pilot amendment (2026-12-04, before any qualification run)

Measured on the port (`src/Room.cpp`) with the tests above and two scratch probes (the delay's open-loop gain over AGE, TIME and REPEATS at 48 and 96 kHz; the holds over TIME, SIZE, AGE and 80 Hz to 5 kHz). Each (pilot) figure of §2 and §3 is set here; a figure not named keeps its registered value. Thresholds of (E) and (O) are unchanged.

| | Set | Basis |
|---|---|---|
| Mappings (§2) | CUTOFF 20 Hz × 1000^x, held below 0.45 × the rate; RESONANCE Q 0.5 × 24^x (0.5 to 12); TIME 5 ms × 490^x (to 2.45 s), the right channel's 3 % longer; AGE: Wyrd's ABSORB = 1 − AGE, its FILTER = 1 − 0.35 AGE, the delay's loop gain × 0.75 at AGE 1, the reverb's tone 850 Hz to 18 kHz at 1 − 0.7 AGE; SIZE 0.34 to 1.35 of Wyrd's lengths; DECAY 1 s to 30 s for 80 dB | The registered ranges; Wyrd's own maps where it has them |
| RM-02 | 20 ms each way (unchanged). RQ-02's "after off then on, silent input gives exact zero" is measured as: ROOM off then on is, sample for sample, the engine with ROOM never on (the voice is not silent with silent input, so zero cannot be its reference; identity also covers anything held). "ROOM on is heard" is measured with MIX at 1, threshold unchanged | The engine rings on after its input; MIX's dry radio masks ROOM |
| RM-03 | 1 dB, −40 dB, 0.5 unchanged. The mono sum: **at most 3 dB below** the mean of L and R (no cancellation). One-sided: the sum can never exceed the mean by more than 3.01 dB, which is exactly what a mono signal gives | (L+R)²/2 ≤ L² + R² |
| RM-04 | 6 dB above the input's peak, at RM-12's inputs **and at a tone at the cutoff with RESONANCE at its end** (where a Q of 12 would otherwise rise 21.6 dB). To meet it, above Q 1.9 the filter's output is scaled by 1.9 / Q: at RESONANCE 1 its passband is 16 dB lower (resonance trades level, as in many synthesizer filters; the audition judges it). "At most −1 dBFS" is read as its consequence: an input peaking at or below −7 dBFS leaves ROOM at or below −1 dBFS (RM-12's inputs peak at +12 dBFS and pass the filter unchanged, so no other reading is consistent) | RQ-04: 5.6 dB at the cutoff, at most 3.7 dB at RM-12's inputs |
| RM-05 | 15 ms (E); SIZE glides over 100 ms, since each change moves the whole tank; TIME also through Wyrd's 12 ms glide | RQ-05 |
| RM-06 | 0.97 and 0.9 unchanged; 60 s unchanged. CUTOFF and RESONANCE are outside the loops (the FILTER precedes them), so the sustaining gain is measured over AGE (0 to 1 by 0.1), TIME (0 to 1 by 0.05), REPEATS (0 to 1 by 0.1) and both channels, the lowest kept: 0.461 at AGE 0 to 0.654 at AGE 1. Below the stop the mapping makes either loop fall 80 dB within 30 s by construction | RQ-06: 72 of 72, the longest 17.4 s |
| RM-07 | ±3 dB over 30 s and −6 dBFS unchanged. **How the hold holds:** at the stop the delay's tape is recirculated unchanged (one pass, a whole number of samples, the delay time without its wow, written unsaturated) and the reverb's tank runs at 1 per pass (undamped, without its DC blocker, read at whole samples without modulation, written unsaturated): nothing is lost per pass. The level control is a ceiling on what each loop feeds back, −6 dBFS, recovering over 50 ms; the input still enters a held loop, under the ceiling. "The loop's level" is what is fed back, after the ceiling. A held tone is measured on the output, 220 Hz at TIME 0.5 and SIZE 0.5 (RQ-07). The held delay's output still moves with its wow (its taps read through it), and with what a pass holds when the pass is longer than the measuring window: that is its flutter and its content, not the hold's drift | Probe: the delay's loop within 0.0 dB at TIME 0 to 1, AGE 0 and 1, 80 Hz to 5 kHz; the reverb's output within 1.2 dB at SIZE 0 to 1, 80 Hz to 1 kHz. RQ-07 |
| RM-07, rejected | A gain in the loop holding the level the loop had when its input ended. It lost the level when a pass was longer than the input (−30 dB at TIME 1) and let the loop's own resonance take over at short passes (+10 dB): a scalar gain cannot hold what a frequency-dependent loop loses | The pilot probe, kept as a negative result |
| RM-08 | −90 dBFS unchanged, heard for 50 ms after it; the gate opens over 5 ms and closes over 0.25 s plus the loop's 80 dB time, capped at 10 s (unchanged) | RQ-08: zero 10.0 s after the input, below −90 dBFS within 9.7 s |
| RM-09, RM-10 | 30 s unchanged. CLEAR fades the wet parts over 20 ms (within 50 ms), then invalidates; after any invalidation the loops' input fades in over 20 ms | RQ-09, RQ-10 |
| Defaults | CUTOFF 1, RESONANCE 0.2, TIME 0.686, REPEATS 0.35, AGE 0.4, DELAY 0.3, SIZE 0.45, DECAY 0.45, REVERB 0.3, ROOM off: provisional, decided at the audition (decision 8) | — |
| RM-15 | Each control is its knob plus COUPLE × depth × source, clamped to 0–1 once: COUPLE is the master depth of every cable, as the patch field's rule has it ([MODULATION-AND-PATCH-FIELD.md](../MODULATION-AND-PATCH-FIELD.md)). The first plumbing left COUPLE out; RQ-13 caught it once COUPLE 0.5 and 0 were in it (failed, then passed) | RQ-13 |

## 6. Qualification of the candidate (registered 2026-12-04, before these runs)

Thresholds of (E) and (O) are unchanged. A line that fails is recorded as failing, with one bounded diagnosis; no threshold, window or case is changed after a result.

| | Registered | Where |
|---|---|---|
| RQ-15: the drives | **Default:** as §3 (ROOM on at DELAY, REPEATS, REVERB and DECAY 0.5, the rest at its defaults), limit −90 dB. **Longest decays below the stop:** RESONANCE, DELAY, REVERB and SIZE 1, REPEATS and DECAY 0.999, limit −80 dB. The host's parameters are continuous; at 0.999 the delay's loop gain is within 0.001 % of its limit below the stop, and both loops take their longest time to fall (RM-06's 30 s at long passes). **The hold (maximum reachable):** the same at REPEATS and DECAY 1, limit −80 dB. Each maximum is run with the harness's own maximum drive (LEVEL 1; FEEDBACK at least 0.8, and 1 in the sustained runs; COUPLE 1 and every cable where the harness patches); each default with its default drive | `RingsTests --rp21-room` |
| RQ-15: the windows | RP-21's amended method (half a second of silence first; settled, onset and output onset). **ROOM alone** gains 3 s after the sound, and a fourth window, what ROOM carries on: from 0.5 s after the sound to the end. **The hold's build-up:** the second half of a 6 s sustained input (as RP-21's sustained runs); **its settled state:** from 0.5 s after the input ends to the end of 3 s after it, and the same after 30 s of input ("held for 30 s") | |
| RQ-15: the cases | **ROOM alone:** Rings (3 models × 4 notes × 16 of RP-21's settings) → the converter → ROOM, both channels, 44.1, 88.2, 96 and 192 kHz, the four signals; default drive Rings at half, maximum Rings normalised to −6 dBFS RMS (the voice at its most; DISSOLVE's limiter holds it there). **Connected:** the engine as played, half and half, plain and with hits and cables, every agreed rate. **Sustained:** half and half, 3 models × 3 notes × 2 settings, pink, broadcast-like and tuner static, the four rates, FEEDBACK 0.55 (default) and 1.0 (maximum); the hold also for 30 s of input, each model and rate | |
| RQ-15: the controls | **Null control first:** the same input twice, through ROOM alone and through the engine with ROOM on, at each maximum: the difference at the floor (below −170 dB) with the output above −60 dBFS. A pilot at one rate for its cost; the full set once, on the candidate | |
| RQ-11: "heaviest" | Measured offline before the device run (`RoomSectionTests --cost`, 96 kHz / 32, 20 s, best of 3): ROOM off 4.3 µs per block; ROOM on at its defaults 8.3; every control at 1 (the stops) 7.6 to 7.9; at 1 but REPEATS and DECAY 0.999, 7.5 to 7.7; every control moving every 10 ms, 7.8. ROOM costs about 4 µs per block whatever its setting; its defaults are the costliest probed, so RP-16's ROOM rows use them | `src/Main.cpp` (`--measure`) |
| RQ-11: the statistic | RP-16's sweep with ROOM rows at 48 and 96 kHz / 32: each model and the switched row with DISSOLVE half before, half after, ROOM on, paired with the same row ROOM off in the same sweep. **Judged:** at 96 kHz / 32, for each pair, the mean callback time with ROOM on minus with it off, at most 10.0 µs (3 % of the 333.3 µs period). **Reported, not judged:** 48 kHz; the maxima (on this device the same row's maximum varies by tens of microseconds between sweeps); late callbacks. Run from the candidate's own app; if the device is absent, RQ-11's timing stays open | `docs/p1/evidence/` |
| RQ-18: the level match (the owner's audition) | ROOM on at its provisional defaults against ROOM off, the engine as played: each model, DISSOLVE half and half, every knob at its default, 20 s at 48 kHz of a broadcast-like programme and of tuner static; the output's power (both channels) from 2 s to 20 s. **Tolerance, each case:** within ±1.0 dB. No gain is added to meet it: a provisional default (decision 8) is moved, said here, or the owner is told | `RoomSectionTests` |
| The candidate | Sealed with `tools/make_candidate.sh` from a clean commit; nothing installed. The standalone driven once by hand (RQ-14). [ROOM-AUDITION.md](ROOM-AUDITION.md) is the owner's note. Technical qualification is not musical acceptance | `auditions/` |

**RQ-18's result (2026-12-04).** At the provisional defaults ROOM on was 0.45 to 1.20 dB *quieter* than off; two cases failed (modal and sympathetic strings with tuner static, −1.13 and −1.20 dB). One bounded diagnosis (a scratch probe, each part of ROOM alone): the filter costs nothing (±0.03 dB), the delay −0.3 to +0.3 dB, the reverb −0.5 to −1.0 dB: its equal-power crossfade takes 1 dB from the dry signal at REVERB 0.3, and its wet comes back quieter than its input, broadband static most. As registered, no gain was added: **REVERB's provisional default moves from 0.3 to 0.25**, the smallest move that meets ±1.0 dB in every case (worst −0.92 dB). The owner decides the defaults at the audition; that the reverb trades level as it rises is said in [ROOM-AUDITION.md](ROOM-AUDITION.md). Both runs: [evidence/room-rq18-levels.txt](evidence/room-rq18-levels.txt)

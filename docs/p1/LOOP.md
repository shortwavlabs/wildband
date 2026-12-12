# WILDBAND — LOOP: the source audit and the implementation contract (registered before the code)

**Status:** registered 2026-12-05, before any production code of LOOP. **Why now:** the owner's instruction of 2026-12-05, after accepting KORUPT: "Proceed directly with LOOP, based on the existing roadmap and the Tapestry implementation", with the established source audit, DSP verification, real-time qualification and musical audition. LOOP is to be "an independent, self-contained module with its own audio input and output, ready for P2's flexible routing architecture", keeping WILDBAND's ephemeral, improvisational character. The result is a sealed standalone, AU and VST3 audition candidate and a separate draft PR. Nothing is merged or installed. The deferred P2 decisions and the pending host qualification stay open and do not block LOOP.

**What this builds on.** The direction is in [TAPESTRY-LOOPER-RESEARCH.md](../TAPESTRY-LOOPER-RESEARCH.md) (2026-11-27). Gate L0 is in [LOOP-L0.md](LOOP-L0.md): the pinned source, the budget, the lifecycle and LP-01 to LP-14. Nothing is heard yet. Technical qualification is not musical acceptance: **inclusion follows the owner's audition** (L5).

**Where each figure comes from.** (E) an established WILDBAND gate reused; (L0) registered at gate L0; **(pilot)** a starting value, set once by an amendment after a pilot and **before any qualification run**, as KORUPT's §4 did. After that, changing one needs the owner's approval.

## 1. Source audit

**Source:** `shortwavlabs/vcv-tapestry` (public) at `48517c80c8adfeb5c53b724c880807466ed10cc0`. The files are:

| File | Lines |
|---|---|
| `src/dsp/tapestry-core.h` | 440 |
| `src/dsp/tapestry-buffer.h` | 285 |
| `src/dsp/tapestry-splice.h` | 468 |
| `src/dsp/tapestry-grain.h` | 442 |
| `src/dsp/tapestry-dsp.h` | 815 |

They include only each other and the standard library. The module's wrapper `src/Tapestry.cpp` was read only for how it drives the DSP (out of scope, L0). Upstream's tests are in `src/tests/test_tapestry.cpp` (2054 lines).

**Authorship**, checked again on 2026-12-05 with `git log --format=%an`: the owner alone on all six paths, with no co-author trailers. **Licence:** GPL-3.0-or-later. Read in place; nothing in Tapestry changed.

**What it is.**

- **Buffer** (`TapestryBuffer`): one interleaved stereo array of 8 352 000 frames, allocated and zeroed by its constructor. It has a used length and Hermite cubic reads; the bounded read wraps within a splice.
- **Splices** (`SpliceManager`): `[start, end)` markers in a `std::vector`, at most 300, with a current index. MARK splits the splice under the playhead. SHIFT moves to the next one, with wrap-around. ORGANIZE (the module's Select) picks one by knob, and a pending change applies at the end of a gene.
- **Grains** (`GrainEngine`): four voices, each a Hann-windowed read with its own position, phase, pan and pitch factor. One pseudo-random generator is seeded once and never reseeded.
  - The gene (grain) length runs from 48 samples to the whole splice. Gene size = 48 + (1 − SIZE)⁴ × (splice − 48).
  - Slide (the module's Scan) offsets the reads by SCAN × (splice − gene).
  - Morph (the module's Density) sets the overlap, the active voices, the panning and the pitch randomization:

| Density | Overlap | Voices | Also |
|---|---|---|---|
| below 0.15 | −0.5 to 0 | 1 | gaps |
| 0.15 to 0.35 | 0 to 1 | 1 | |
| 0.35 to 0.5 | 1 to 2 | 2 | |
| 0.5 to 0.7 | 2 to 3 | 3 | panning |
| 0.7 and above | 3 to 4 | 4 | panning and pitch ×1–2 |

  - Each voice advances by speed × 48000 ⁄ rate per sample.
- **Core** (`TapestryDSP`):
  - Recording in replace mode: REC clears the buffer and the splices and writes from frame 0 into one growing splice.
  - Playback runs while PLAY is high (the module normals it high).
  - The output is `in × (1 − Mix) + playback × Mix`.
  - The core also has overdub, sound-on-sound, clock sync and time stretch, auto-level, an envelope output, marker and splice-audio deletion, and reel load and save.
- **The module,** per sample, in this order:
  1. overdub off, clock disconnected, PLAY high;
  2. its knobs: Mix 1, Grain Size 0, Density 0.3, Scan 0, Select 0 and Speed 0.5 at their defaults;
  3. the CV inputs at 0;
  4. `process (in ⁄ 5)`, and the output × 5 V.
- **The module's buttons:**
  - REC: `clearAndStartRecording (false, playhead)` to start and `stopRecordingRequest (false)` to stop;
  - SPLICE: `onSpliceTrigger (playhead)`;
  - SHIFT: `onShiftTrigger()`.
- **Rate:** the DSP runs at the device rate (`onSampleRateChange` → `setSampleRate`).

**Ported:** what the module does with those buttons and knobs. That is replace-mode capture and its stop; playback with PLAY normalled high; MARK and NEXT (SHIFT); ORGANIZE at 0; the grains; and the Mix fixed at 1 (WILDBAND keeps the live sound on its own path, so LOOP outputs only its playback).

**Not ported:**

- sound-on-sound's blend (overdub was not ported here either; it is since 2026-12-09, §11);
- recording into a new splice;
- clock sync and time stretch;
- auto-level;
- the envelope and end-of-splice outputs;
- marker and splice-audio deletion;
- reel load and save;
- the module's modes and colours;
- the wrapper's equal-slice count.

LOOP serializes no audio.

## 2. Findings

Evidence: [loop-original-probe.md](evidence/loop-original-probe.md), the original compiled in place and driven as its module drives it ([research/LoopProbe.cpp](../../research/LoopProbe.cpp)). Findings marked *(read)* come from the source, not from a run.

| # | Finding |
|---|---|
| F1 | **The pitch depends on the sample rate.** A 1 kHz capture at Speed 1.0 plays at 2176.9 Hz at 44.1 kHz, 2000 Hz at 48, 1000 Hz at 96 and 500 Hz at 192: each voice advances by speed × 48000 ⁄ rate. The 48-sample minimum gene is likewise 48 samples at any rate *(read)* |
| F2 | **The speed law.** The default, 0.5, is stopped (a ±0.02 dead zone, so 0.49 is stopped too). Forward runs from ×1.0154 (0.511) to ×2. Reverse runs from ×1.014 to ×4.49 at knob 0, 26 semitones *faster*, although the source's comment says "more range slowing down" *(read)*. **Unity is not reachable**, and nothing plays slower than the capture |
| F3 | **There is no plain loop.** At the default Grain Size the gene is the whole splice. At Density 0.3 its one voice's Hann window reaches silence at the seam, so a captured constant plays with 30 % of the time silent. At no Density does a constant play as a constant: the closest is −0.5 dB dips at 0.49, where two copies play half a pass apart. A 5 ms burst comes back once per pass at −5.8 dB at the default, and 2 to 6 times per pass from 0.45 up |
| F4 | **During capture the output plays the growing capture** (Mix 1): −15.1 dBFS while a −9.0 dBFS tone is captured |
| F5 | **A second capture on the same instance plays differently from the same capture on a fresh one.** The largest difference is 0.786: a new capture resets neither the grain voices, their phase nor the random generator |
| F6 | **Memory:** 66.8 MB allocated and zeroed in the constructor. `clear()`, `reset()` and `clearReel()` zero all of it again *(read)*, which is unbounded work on the audio thread |
| F7 | **Allocation on the audio thread** *(read)*. The splices are a `std::vector`: MARK inserts, and a capture's first splice is a `push_back` |
| F8 | **Voices beyond the active count** *(read)*. A new grain may start in any free voice of the four, but `process()` runs only the first *active-count* voices. One started beyond them stays active and silent and holds its slot. This is part of F3's measured gaps and bursts |
| F9 | **Grains replay one region** *(read)*. With overlap above 0 (Density from 0.15), each new grain starts a gene after the grains' start, which moves only in the gap mode (below 0.15). A gene shorter than the splice therefore repeats one region, and only SCAN moves it |
| F10 | **Unbounded work in one sample** *(read)*. Positions are wrapped into the splice by repeated subtraction (`while (pos >= length) pos -= length`). MARK accepts a splice of 1 frame, under voices whose positions can be up to the whole capture (8 s × rate frames in the port). That is about 1.5 million iterations per voice in a single sample at 192 kHz. The start of a second capture, whose splice begins at 1 frame, does the same |

## 3. What this branch builds

**`src/Loop.h`:** the port. Its licence is GPL-3.0-or-later, with a notice naming its origin (§6). It sits beside `src/Korupt.h` (KORUPT's precedent), not in L0's proposed `src/loop/`: it is one file.

It has its own DSP boundary (roadmap, 2026-12-04): its own state, controls, processing and reset, and no engine, interface or host code, so that P2 patches it without rewriting it. Stereo in, stereo out.

`loop::Loop` has:

- `prepare (rate)`: allocates, off the audio thread;
- `clear()`: logical, O(1), safe on the audio thread;
- `process (inL, inR, outL, outR)`;
- the actions `capture()`, `play()`, `mark()`, `next()` and `clear()`;
- a status (EMPTY, CAPTURING, PLAYING or STOPPED; captured and current frames; splice k of n).

**Bounded by construction** (not switches; outside LQ-01, tested apart):

| | Change | Why |
|---|---|---|
| S1 | Capacity **8 s × the prepared rate**, stereo, allocated in `prepare` and zeroed there. A capture stops by itself at the cap. CLEAR, a new capture and a `prepare` at another rate are a **logical clear**: the used length goes to 0 at once, and no read reaches past it. A `prepare` at the same rate keeps the buffer and reallocates nothing | F6; L0's budget (12.3 MB at 192 kHz) |
| S2 | At most **16 splices**, in a fixed array. A 17th MARK is refused, as the original refuses a 301st | F7 |
| S3 | A non-finite input frame is written as 0 | No NaN or Inf is kept |
| S4 | Every wrap by repeated subtraction or addition of the splice's length is one `fmod`. Both are exact in IEEE arithmetic for these doubles (integer lengths, positions below 2⁵³), and they stop at the same multiple, so the values are identical. LQ-01 confirms this with a MARK one frame in. *Amended at the code (2026-12-05), before LQ-01 ran:* a step is exact only where it does not grow \|x\|. The subtractions and the additions toward 0 qualify, the last addition excepted, which the port performs as the loop does. One wrap adds while \|x\| grows: the playhead's, into absolute frames below the splice's start. It keeps the original loop for up to 64 steps (a voice starts at most a few genes early). Past 64, which only a DENSITY jump from just above 0.15 can cause, it uses the closed form. That may differ from the loop in the last bit of a position that only MARK reads, truncated to a frame | F10 |

**Corrections and new behaviour**, each a separate switch. All off is **as written**, which is what LQ-01 compares. Only all off and all on (what the candidate plays) are qualified.

| | Class | Change | Why |
|---|---|---|---|
| C1 | Defect | Speed in device samples: the 48000 ⁄ rate factor removed. The minimum gene is 1 ms × rate, which is what the constant's own comment says 48 samples is | F1: a loop plays at the pitch it was captured at, at every rate |
| M1 | Mapping | **The speed law** (b = 2 × (SPEED − 0.5); stopped where \|b\| < 0.02, as written): (1) both directions from −24 semitones at the dead zone's edge, through unity at \|b\| = 0.5 (SPEED 0.25 reverse, 0.75 forward), to +12 at the ends; (2) piecewise linear in semitones; (3) a unity detent of ±0.1 semitone, which gives exactly ×1 | F2: unity reachable and exact, slower than the capture reachable, reverse no longer faster than forward |
| M2 | Mapping | SPEED's default is unity forward (0.75), not stopped. A default value only, no code in the module | F2: as written, a new loop is silent until SPEED is moved |
| N1 | New behaviour | **The plain loop:** with SIZE below 0.01 (the whole splice), one read head at SPEED through the current splice. Its seam is an equal-gain raised-cosine crossfade of min(5 ms, splice ⁄ 4), so the loop's period is the splice less the fade. DENSITY and SCAN have no effect there (as written, SCAN has none at SIZE 0 either). Above 0.01 the grains play as written. Crossing 0.01 switches abruptly: an audition item | F3 |
| N2 | New behaviour | **Silent while capturing.** When the capture stops, playback starts at the splice's start. The grain voices and phase are reset and the random generator is reseeded, so a capture plays the same on a used instance as on a fresh one | F4, F5 |
| N3 | New behaviour | **No clicks from the gestures:** playback starts with a 5 ms raised-cosine fade in. STOP, CLEAR, and under N1 NEXT and MARK, fade out over 5 ms before they take effect. Under N1 they then jump to the current splice's start and fade in. MARK leaves the read head at the new splice's end, so it goes round the shortened loop through that fade rather than by a jump. The seam's own fade is 0 for splices of 1 to 3 frames, which then repeat plainly. CAPTURE and PANIC cut at once: CAPTURE overwrites the buffer, and PANIC's guarantee is exact silence (IR1) | L0's LP-03 ("after a bounded fade") |
| N4 | New behaviour | **STOP and PLAY,** one toggle. STOP silences at once (after N3's fade); PLAY from STOPPED restarts at the current splice's start. Upstream's PLAY is a gate whose falling edge lets the current gene finish; the module normals it high, so the module can never stop | L0's lifecycle (PLAYING ⇄ STOPPED); IR8's gesture |

**Reported, not repaired:** F8 and F9 are part of the grains as written. They are kept, with C1 applied, unless the owner asks after hearing them (KORUPT's KD1 precedent).

**The reference for LQ-01** is a test target, `wildband_loop_reference`, built only when CMake is given `TAPESTRY_DIR` (the original needs no Rack). It compiles the original in place, in the same binary as the port and with the same flags (`-O2 -ffp-contract=off`). No Tapestry file is in this repository.

**The engine** (`src/Engine.h`, AGPL-3.0, WILDBAND's own). LOOP's place in P1 is **provisional, like KORUPT's KD2.** P2 makes its input and output patchable.

- **Input:** the instrument's excitation after the cable (`xl`, `xr`: RADIO with its static and detune, or LOCAL where it is patched), before LOOP's own output is added. **LOOP never records itself** (LI-10).
- **Output:** added to that excitation, times LEVEL, before KORUPT. Everything after hears it: KORUPT, DISSOLVE, the resonator, DRY, ROOM. The radio followers (HITS) are before the cable and do not hear it.
- **Nothing runs while it is EMPTY or STOPPED** (once the fade has ended). That leaves the engine sample-identical to the accepted instrument (adding a zero is not identical: −0 + 0 = +0). While capturing it writes and adds nothing (N2).
- **Lifecycle:**
  - a retune (`Controls::request` changes) stops a capture in progress; what was captured plays;
  - a finished loop survives a retune;
  - **PANIC stops LOOP's playback and keeps what it captured** ([PANIC-INSTRUMENT.md](PANIC-INSTRUMENT.md), IR8, registered 2026-12-03: "PANIC is not CLEAR"). It is exact silence at once, the loop is STOPPED, and a capture in progress stops and keeps what it has. The silence holds until LOOP's own gesture, PLAY (IR2). Nothing in IR3's list starts it again: MIDI other than a learnt gesture, automation, a restore, the host's prepare, release, reset or transport, the editor, a patch edit;
  - **the host's reset** (an AU Reset; a VST3 `setProcessing (false)`; both reach `engine.reset()` in the pinned JUCE) **and a re-prepare at the same rate keep the loop as it is,** playing or not (LD8). LOOP is a source this instance holds, like LOCAL, not a tail. The rendering contract says it "plays what this instance holds" ([RECORDING-AND-RENDERING.md](../RECORDING-AND-RENDERING.md)). Whether Logic resets at transport start or stop is not established ([LOGIC-OWNER-CHECKLIST.md](LOGIC-OWNER-CHECKLIST.md), row 13);
  - a `prepare` at **another rate empties** the loop, and the status says "emptied: the sample rate changed" (LP-06);
  - CLEAR empties it (after N3's fade). Unload discards it;
  - nothing is captured without the CAPTURE gesture: not at start-up, not on restore, not by automation. CAPTURE's arming is never a modulation destination ([MODULATION-AND-PATCH-FIELD.md](../MODULATION-AND-PATCH-FIELD.md)).
- **Static:** if the tuner's static reached the excitation during a capture (`staticGain × srcW[0]` above 10⁻³ at any captured sample), the status says the loop contains tuner static (L0).
- **Controls:** five host parameters, **appended after KORUPT's** (the 26th to the 30th). Their IDs are permanent and carry no Morphagene names:

| ID | Panel label | Default | Law |
|---|---|---|---|
| `loop.level` | LEVEL | 1 | linear gain; 1 = the level it was captured at |
| `loop.speed` | SPEED | 0.75 | M1, M2 |
| `loop.size` | SIZE | 0 | |
| `loop.density` | DENSITY | 0.3 | as written |
| `loop.scan` | SCAN | 0 | |

  All are smoothed as KORUPT's knobs are.
- **Actions, not host parameters:** CAPTURE (toggle), PLAY (toggle: from STOPPED it restarts at the current splice's start), MARK, NEXT and CLEAR.
  - They are MIDI-learnable targets appended after KORUPT's and saved by name ([GC-2](MIDI-TARGETS.md)).
  - They are not host parameters because automation must never capture.
  - Each is a counter in `Controls` that changes with every press (as ROOM's CLEAR is), applied at the next control tick: at most one of each per 16 samples. *Added at the engine (2026-12-05), before its test ran:* several in one tick act in this order: CLEAR, CAPTURE, MARK, NEXT, PLAY. So CLEAR and CAPTURE together give a fresh capture.
- **The inventory:** these IDs and P2's proposed ports are in [PORTS-AND-PARAMETERS.md](../PORTS-AND-PARAMETERS.md) ("Planned: LOOP"), final for the parameters at the audition candidate.
- **State:** the five knobs are saved by name. Audio, splices and the loop's state are never saved: a restore gives EMPTY (LP-13).
- **Interface** (the shared prototype editor, all three formats): a LOOP panel with the five knobs, the five actions and a status line. The status shows EMPTY, CAPTURING with the seconds of 8, PLAYING or STOPPED with the splice k of n, "with tuner static" and "emptied: the sample rate changed". No waveform display in P1 (L0's overview: not built).

## 4. Requirements and tests (registered before the code)

| | Requirement and its test | Limit |
|---|---|---|
| LQ-01 | **The port is the original.** Corrections off, LOOP's left and right outputs against the original's playback, driven as its module drives it (Mix 1). **Rates:** 44.1, 48, 96 and 192 kHz. **Scenarios** (each within 8 s and 16 splices): (1) captures of 1 frame, 10 ms, 0.25 s, 1 s and 3 s; (2) SPEED, SIZE, DENSITY and SCAN on grids that cover every Density band, the dead zone's edges and the ends; (3) MARK and NEXT during play; (4) knob changes during play; (5) a second capture on the same instance; (6) MARK one frame into a long capture, and at its last frame (F10, S4); (7) a seeded fuzz of actions and knob values. **Fixtures:** a sine, seeded noise, a burst, and channels that differ. The count of runs is reported. **Compared by value** (float `==`): the original outputs `in·0 + playback`, so a zero's sign may differ. Inputs are finite | **Identical by value.** No tolerance |
| LQ-02 | **No upstream dependency in the product** (KQ-02's wording). The product contains Tapestry-derived code by design (`src/Loop.h`). The check establishes that no product source includes a Tapestry or Rack header, and that `TAPESTRY_DIR` reaches only the voice lab and the two reference targets. `tests/korupt_no_rack_check.sh` is extended, red then green | None found |
| LQ-03 | **Upstream's tests of the ported behaviour,** re-typed against the port, corrections off. The selection is listed in the test, and each omitted test names its reason (not ported: overdub, sound-on-sound, deletion, bulk copy, effects) | All selected pass |
| LQ-04 | **Real time (E):** no allocation, lock or I/O in `process` or any action, in every state transition (the allocation gate). Deterministic, and independent of the block size. Cost per sample at 44.1, 48, 96 and 192 kHz, at the plain loop and at DENSITY 1. **The worst single sample** is also reported: MARK one frame into a full 8 s capture with four voices at 192 kHz, and a second capture after one (F10; the allocation gate cannot see it) | Gate: none. Cost reported; the worst sample is bounded (S4) |
| LP-01 | **Capture is sample-accurate** (L0): the loop's first and last frames are exactly the input's at the samples where capture started and stopped, on both channels | Exact |
| LP-02 | **The cap** (L0): a capture stops at exactly 8 s × rate frames. A capture of 0 frames leaves EMPTY; one of 1 frame plays it, reading nothing else | Exact; no read outside |
| LP-03 | **Replace, CLEAR and PANIC** (L0): after a second capture nothing of the first can be read (canary). CLEAR: silence within 5 ms, then EMPTY. No old frame is returned afterwards. PANIC: exact silence at the next sample, the loop STOPPED and kept (IR8); PLAY plays the same loop again | As stated |
| LP-04 | **No hidden capture** (L0): with CAPTURE never pressed, the buffer is never written (canary), through start-up, retunes, PANIC, restore and rate changes | Never |
| LP-05 | **The instrument unchanged while EMPTY** (L0): see LI-01 | — |
| LP-06 | **Rate** (L0): `prepare` at any rate empties the loop and says so. No frame is read at another rate | As stated |
| LP-07 | **The seam** (N1, L0): sine, noise and DC fixtures. The largest sample-to-sample step within 10 ms of the seam is at most 1.25 × the largest in the captured material. A captured constant plays as that constant. The same across MARK and NEXT under N1 (N3), and for splices of 1 to 4 frames, where the seam's fade is 0 or 1 frame. *Amended before the test ran (2026-12-05):* for splices of 1 to 4 frames the step bound is replaced by exactness, since a 3-frame splice's own wrap can step further than 1.25 × its material and no fade is possible there: at unity they repeat their frames exactly (4 frames: x3, x1, x2, the seam's 1-frame fade taking frame 0), and a constant of 1 to 4 frames plays as that constant. The constant is checked outside N3's fades and is never exceeded within them. The step is measured over the whole output from the silence before playback, N3's fade in included, not only within 10 ms of the seam (the fade in was added to the check after its first green run: stricter) | Steps as stated; the constant within 1e-6; short splices exact |
| LP-08 | **Speed and reverse** (C1, M1, L0): a 1 kHz capture plays at ×0.5, ×0.354 (−18 semitones), ×1, ×2, ×−1 and ×−2 of its frequency, with SPEED computed for each (×0.25 is M1's dead-zone edge, where a float SPEED may fall either side, so it is not a test point). Measured on the plain loop at 44.1, 48, 96 and 192 kHz, and on the grains at DENSITY 0.3. At ×1 and ×−1 (the detent) the plain loop's frames away from the seam are the captured frames exactly | Within 1 cent; exact at unity |
| LP-09 | **Splices** (L0): MARK at the playhead splits the splice under it. NEXT wraps. MARK on a boundary or an edge, twice at one frame, or past 16 splices is refused safely. Under N1, MARK ends the current splice at the playhead and the loop goes round it through N3's fade | As stated |
| LP-10 | **Bounds** (L0): every knob at its extremes and NaN or ±Inf, with hostile input (±1e6, NaN, ±Inf). Reads stay inside the captured region | Finite; \|out\| ≤ 2.5 × the captured peak (four voices at 1⁄√4, and the cubic's overshoot of up to 1.25: its weights at the midpoint are −1⁄16, 9⁄16, 9⁄16, −1⁄16) |
| LP-11 | See LQ-04 | — |
| LP-12 | **Signed depth from the patch field** (L0): **P2**, not this branch. Here the actions are edge-triggered (counters) and limited to one of each per control tick | — |
| LP-13 | **No audio in saved state** (L0): a captured pattern is searched for, byte for byte, in the standalone's settings and in both formats' plug-in state | Not found |
| LP-14 | **The CoreAudio sweep** (L0, E): the existing real-time harness, with LOOP playing at DENSITY 1 beside the radio and the selected voice, with the late-callback positive control | As registered for that harness |
| LI-01 | **EMPTY or STOPPED is the accepted instrument:** every engine output sample, with LOOP never used, after CLEAR's fade, and STOPPED after PANIC, against a digest. The digest is rendered by this test from the engine at `f273d37` (KORUPT accepted, LOOP not yet in the engine) before LOOP's first edit to it, and committed with it. Every voice and DISSOLVE place, ROOM off and on, KORUPT off and on (KI-01's method) | Bit-identical |
| LI-02 | **Retune:** a capture in progress stops at the request's change and plays what it has. A finished loop plays on across a retune | As stated |
| LI-03 | **Static:** a capture during a retune's static carries the flag; one with STATIC at 0 does not | As stated |
| LI-04 | **PANIC, host reset, re-prepare.** PANIC: exact silence at once, STOPPED, the capture kept, and nothing of IR3's list starts it again; PLAY does (the instrument's PANIC checks extended; IR8 tested with LOOP). The host's reset and a re-prepare at the same rate: the loop kept, and its playing or stopped state unchanged (LD8). A re-prepare at another rate: EMPTY, with "emptied: the sample rate changed" | As stated |
| LI-05 | **Host parameters:** LOOP's five are the 26th to the 30th, with their IDs, in both formats. The first 25 are unchanged (KR-06's check extended) | Exact |
| LI-06 | **State:** the five are saved and restored by name. The loop restores EMPTY. A state from before LOOP (p1-korupt-2) loads with LOOP's defaults | As stated |
| LI-07 | **The editor:** LOOP's panel by mouse (CAPTURE, PLAY, MARK, NEXT, CLEAR and the knobs). The status is shown. The editor's size and control count change, red then green | As stated |
| LI-08 | **MIDI:** each action learnable, saved by name, and restored | As stated |
| LI-09 | **Rollback (KR-13 extended):** the new build's state loads in the sealed p1-korupt-2 candidate, and the candidate's state loads in the new build, in both formats | As KR-13 |
| LI-10 | **LOOP never records itself:** with LOOP playing, a new capture contains the excitation without the loop's output | Exact |
| LQ-11 | **RP-21, LOOP alone (E):** the criterion and the amended method as registered (½ s of silence first; onsets and sustain apart; 20 Hz to 19.5 kHz). **(a)** RP-21's registered set (the converted signal, and the same without alias and image) captured and played at LOOP's defaults and at its maximum reachable drive. **(b)** LOOP's own varispeed. The reference is the same port with its cubic replaced by an ideal band-limited interpolator (windowed sinc, its cutoff scaled by 1 ⁄ \|speed\| above unity), everything else identical: the same positions, windows, fades, pans and random pitches. So the difference is the interpolation's products alone, and the designed amplitude shapes are applied equally to both. Cases: a band-limited fixture on the plain loop at SPEED for ×2, ×0.5, the slowest outside the dead zone (about ×0.25) and ×−2; and on the grains at DENSITY 1, whose random pitch of ×1 to ×2 is varispeed too, as the maximum reachable drive | **−90 dB at default drive, −80 dB at the maximum reachable drive** (unchanged) |
| LQ-12 | **RP-21, connected:** in the place of §3, LOOP playing a capture of the radio stand-in beside the live input, with the same criterion and method (KQ-12's) | As LQ-11 |

**Stated before any RP-21 run.**

- At unity (the default, by M1's detent) the plain loop replays the captured frames exactly. So in LQ-11(a) LOOP adds no product of its own; it carries the input's.
- Away from unity, the interpolation is the original's Hermite cubic with no anti-aliasing. **LQ-11(b) is expected to fail at every speed that is not ±1**, at ×2 from aliasing and at ×0.5 and ×0.25 from imaging, and on the grains at DENSITY 1 (their random pitches up to ×2).
- If they fail, they are reported as failing. The thresholds do not change. A deferral or a design change (band-limited varispeed) is the owner's decision.
- The drives, rates and cases are registered in an amendment here **before the first run**, with a 44.1 kHz pilot first (KORUPT's §7 precedent). Memory is established up to 192 kHz before the run.

**Existing assertions this changes, each red then green:**

- KQ-02's script (LQ-02);
- `tools/make_candidate.sh`'s list of binaries and tests;
- the editor and depth checks (980 × 838 and 80 controls today);
- the plug-in check's parameter positions (25 today);
- the PANIC checks (LI-04);
- KR-13 (LI-09).

## 5. Decisions for the owner (provisional; the candidate is built with the first answer of each)

| | Question | Built with |
|---|---|---|
| LD1 | Confirm sole authorship of the five Tapestry files. The licence does not depend on it (the port stays GPL-3.0-or-later), but L0 recorded it as the open item | Not presumed: LICENSING.md records "per git history; the owner's confirmation pending" until given |
| LD2 | The cap: 4, 8 or 12 s (L0) | **8 s** |
| LD3 | The place in P1 (§3) | **The excitation after the cable, before KORUPT; never recording itself.** P2 makes it patchable |
| LD4 | The controls | **LEVEL, SPEED, SIZE, DENSITY, SCAN; CAPTURE, PLAY, MARK, NEXT, CLEAR.** Equal slices (4 ⁄ 8 ⁄ 16, L0) are not built: the original DSP has none, and MARK and NEXT chop |
| LD5 | What the candidate plays | **C1, M1, M2 and N1 to N4 on.** As written stays the reference, heard in level-matched renders against the corrected version, not as a switch in the candidate. F8 and F9 are kept (§3) |
| LD6 | PANIC | **Not a question: registered by the owner** ([PANIC-INSTRUMENT.md](PANIC-INSTRUMENT.md), IR8, 2026-12-03). PANIC stops playback and keeps the capture; PLAY brings it back. *(The first version of this registration, 1957bfc, had PANIC empty the loop; it was corrected here before any code, against IR8.)* |
| LD7 | Retune during a capture | **Stops it** (L0's first-prototype rule) |
| LD8 | The host's reset (an AU Reset, a VST3 `setProcessing (false)`) and a re-prepare at the same rate | **Keep the loop as it is.** Emptying it would erase a loop whenever a host resets, possibly at the transport's start, so a loop could not be carried into a recording ("kept by recording it in real time in the host"). A rate change still empties it |
| LD9 | A restore on an instance that is running (a preset or session recalled in the host, a state set while playing): does the loop empty, or keep playing? *(Added 2026-12-05, while building LI-06.)* | **It empties.** "A restore gives EMPTY" (LP-13) is read as any restore, so a recalled state never carries a loop it did not make. The other reading keeps a playing loop through a preset change in performance |
| LD10 | The editor's size *(added 2026-12-05, LI-07)* | **980 × 926, 88 higher than before**, with LOOP's panel above KORUPT's, as in the signal; the standalone's window likewise (at least 886 high). P2's interface may arrange the modules differently |
| LD11 | Whether a host resets the plug-in at the transport's start or stop *(added 2026-12-05; host qualification is pending and does not block LOOP)* | **Not observed yet.** LD8 keeps the loop through a reset either way; the audition guide asks for it to be checked in Logic and Live |

## 6. Order of work, resources and licence

**Order of work:**

1. This registration, with the probe and its evidence.
2. LQ-02 red then green; the reference target; the as-written port; LQ-01 and LQ-03.
3. S1 to S4, then C1, M1 and N1 to N4, each with its LP tests red then green; LQ-04.
4. LI-01's digest from the engine before LOOP's first edit. Then the engine (LI-02 to LI-04, LI-10), the host parameters, state, MIDI and editor (LI-05 to LI-09), and the existing assertions red then green.
5. The regression suites and the real-time checks. Then LQ-11 and LQ-12's run registered here, the pilot, and the run.
6. Level-matched renders (as written against what the candidate plays, on synthesized fixtures). The sealed candidate `auditions/p1-loop` (`tools/make_candidate.sh`). `LOOP-AUDITION.md`. A separate draft PR stacked on #50.

**Resources:**

| Item | Estimate |
|---|---|
| A sealed candidate | About 160 MB (p1-korupt-2 is 156 MB; 2.7 TB free) |
| A clean build | A few minutes |
| The regression suites | About 15 min |
| LOOP's RP-21 | Smaller than KORUPT's (2671 s elapsed, 42 634 s of CPU) |
| Memory | 12.3 MB per instance at 192 kHz |

The candidate's working tree is never edited while `make_candidate.sh` runs.

**Stopping conditions:**

- Stop at the sealed candidate, its evidence, the audition guide and the draft PR.
- Stop and report if LQ-01 cannot be made identical once its cause is found, or if an RP-21 run would exceed twice KORUPT's cost.
- Nothing is merged or installed.

**Licence:**

- `src/Loop.h` and `tests/LoopReference.cpp` carry `SPDX-License-Identifier: GPL-3.0-or-later` and a notice naming their origin.
- They are combined with WILDBAND's AGPL-3.0 code under GPLv3 §13, as KORUPT is.
- [LICENSING.md](../LICENSING.md) gets LOOP's row, its provenance and its modifications in the port's commit.

## 7. RP-21 with LOOP, LQ-11 and LQ-12: the run, registered (2026-12-05, before any product is measured)

**LQ-12's premise, checked in every case, not assumed.** RP-21's product is put in where Rings' output leaves its converter (the test tap in `RingsPath.h`). LOOP is on the excitation, before KORUPT and the resonator (LD3), and records the excitation only (LI-10). So in LQ-12 the product cannot reach LOOP. LOOP changes what drives the resonator and everything after it. In each run and its reference, Rings' own output must be identical, sample for sample. This is counted as KQ-12's premise was.

**Drives.**

| | Default drive (limit −90 dB) | Maximum reachable drive (limit −80 dB) |
|---|---|---|
| LQ-11(a), LOOP alone | Rings' output at half, LOOP at its defaults: LEVEL 1, SPEED 0.75 (unity), SIZE 0 (the plain loop), DENSITY 0.3, SCAN 0 | Rings' output normalised to −6 dBFS RMS (as KQ-11's), LOOP's knobs at 1 but SCAN at 0.25 (below): the grains at ×2, 1 ms genes, four voices panned with random pitches of ×1 to ×2 |
| LQ-11(b), LOOP's varispeed | The plain loop at ×2, ×0.5, ×0.2516 (−23.9 semitones, the slowest outside the dead zone) and ×−2, LOOP's defaults otherwise | The grains at DENSITY 1, as §4 registers them, with SIZE 0.5 (unity; random pitches of ×1 to ×2). Added: LOOP's five knobs at 1 |
| LQ-12, connected | RP-21's default drive (each harness's), LOOP playing at its defaults | RP-21's maximum (as KQ-12's), LOOP's five knobs at 1 |

§4 names "the grains at DENSITY 1" without a SIZE. At SIZE 0, the default, DENSITY does nothing (N1: the plain loop), so the grains are taken at SIZE 0.5. Knobs at 1 is a case added to §4's; no limit changes.

LOOP plays as the candidate plays it: C1, M1, M2 and N1 to N4 on. In LQ-11, one stereo LOOP takes both of Rings' outputs. In LQ-12, LOOP captures the excitation for 1 s, starting 64 samples after the ½ s of silence ends, then plays that capture. In LQ-11(a) the capture starts where the silence ends and holds the whole signal, and playback starts there.

**Why the capture starts after the silence, and SCAN is 0.25 in LQ-11(a).** Both were found before any product was measured.
- **The arithmetic.** At DENSITY 1 the grains do not move through the splice. Each starts about one gene after SCAN's point, so at SIZE 1 they replay the same few milliseconds. At SCAN 1 that point is past the splice's end and wraps to the capture's start. This is the original's arithmetic, and it is kept.
- **The silence.** A capture that begins with the ½ s of silence therefore plays silence. The first M1 for LOOP alone at its knobs at 1 gave −106 dBFS, under the method's −60 dBFS minimum. For the same reason, LQ-11(b)'s grains get a fixture that sounds from its first sample.
- **SCAN in LQ-11(a).** Even when the capture starts where the silence ends, Rings' output is still building up in its first milliseconds. A levels-only pass (`--rp21-loop-alone-levels`: the clean playback's RMS in the settled window at 44.1 kHz, no product computed) found the following clean playbacks under −60 dBFS, of 6144 at each setting:

  | | Under −60 dBFS (of 6144) | Median |
  |---|---|---|
  | Knobs at 1 (SCAN 1) | 2955, including all 1536 impulse cases | −57.9 dBFS RMS |
  | SCAN 0.5 | 78 | −17.5 |
  | SCAN 0.25 | **14** | −18.2 |
  | Default drive (LOOP at unity: Rings' own quiet settings) | 419 | −23.4 |

  So LQ-11(a)'s maximum is LOOP's knobs at 1 with SCAN at 0.25 (evidence: [loop-rp21-levels.txt](evidence/loop-rp21-levels.txt), from `72e9e4a`). In LQ-12 the capture is the excitation, which sounds from its start, so there the knobs stay at 1.

**LQ-11(b)'s reference** is the port with its reel's read replaced (`LoopT<SincReel>`), everything else the same code:
- **The interpolator:** a Kaiser-windowed sinc (β 12, 128 taps). Its cutoff is min (1, 1 ⁄ |step|) of Nyquist, where the step is the read's advance per sample: the speed, times the voice's random pitch. Its taps wrap within the splice, as the cubic's points do.
- **The null controls**, run before this registration (from `72e9e4a`; [loop-rp21-levels.txt](evidence/loop-rp21-levels.txt), 13 of 13 pass):
  - The same machinery with the cubic put back (`LoopT<CubicReel>`) plays the port's output sample for sample in every case: 0 of 45 612 000 samples differ. This shows the template seam changes nothing.
  - The reference itself, its positions, wraps and kernel included: at ×1 and ×−1 the plain loop reads whole frames, where the sinc is the sample. Through the seam, at the four rates, its difference from the port is at the floor.
- **What the difference contains.** Away from whole frames, it is everything the cubic does differently from the band-limited read. That includes its in-band magnitude and phase error, not only alias and image. A failure is not, by itself, evidence of aliasing.
- **The fixture:** pink noise or the broadcast-like signal, band-limited as a whole to 20 Hz – min (18 kHz, 0.4 × fs). The limit is circular, so it also holds across the loop's wrap.
  - **The plain loop's fixture:** 1 s of silence, 2 s of signal, 1 s of silence, played for one pass (at most 10 s). The onset (its silence ends at 1 s ⁄ |ratio|) and the sustain are measured apart.
  - **The grains' fixture:** 4 s of signal, the sustain measured from 1 s to 4 s.
- **Rates:** 44.1, 48, 96 and 192 kHz.

**The levels LOOP brings.** These are RP-21's own surveys (`wildband_rings_tests --rp21-loop-levels`), run before any product, with LOOP playing at the end of every survey run (16 341 of 16 341 per setting). The figures are dBFS RMS into the output clip at LEVEL 1.0, as RP-21's registered figures; the survey without LOOP reproduces those exactly.

| | LOOP not used (registered) | At its defaults | The grains at DENSITY 1 (SIZE 0.5) | Knobs at 1 | At its defaults, KORUPT's knobs at 1 | The grains, KORUPT's knobs at 1 | Both at 1 |
|---|---|---|---|---|---|---|---|
| DISSOLVE nowhere | −8.8 | −7.4 | −9.0 | −4.5 | −7.2 | −6.7 | −8.0 |
| Anywhere | 5.6 | 7.2 | 7.3 | **10.4** | 8.2 | 8.4 | 8.4 |
| A model switch while ringing | 6.2 | 7.2 | 7.4 | 7.4 | 6.7 | 6.7 | 6.9 |
| As played (hits, COUPLE, cables), the resonator in the path | 5.8 | 5.7 | 5.7 | 7.2 | 5.3 | 5.1 | 3.7 |
| As played, DISSOLVE alone | 11.7 | 11.8 | 11.7 | 13.3 | **16.5** | 16.4 | 16.4 |

The first survey's "DENSITY 1" setting left SIZE at 0, which is the plain loop (N1), so its figures were the defaults'. It was redefined as the grains at SIZE 0.5 and surveyed again before this registration. Its figures are under the highest of the others. The whole survey was then run again from the harness's commit (`72e9e4a`, a clean code tree): the five settings surveyed before reproduce line for line, and LOOP is playing at the end of 16 341 of 16 341 runs in each of the seven settings. Evidence: [loop-rp21-levels.txt](evidence/loop-rp21-levels.txt), with the levels-only passes below.

So LOOP raises two of RP-21's maximum reachable drives:
- the output clip's, from 6.2 (8.2 with KORUPT) to **10.4**;
- the clip at DISSOLVE alone's level, from 11.7 (16.4 with KORUPT) to **16.5**.

**LQ-12 therefore adds the registered isolated set at 10.4 and at 16.5 dBFS RMS into the clip.** The second, like KQ-12's 16.4 line, is production in level and synthetic in signal. These are the highest figures over the settings surveyed, not over every setting: SPEED, SCAN, MARK and NEXT were not surveyed apart.

**The parts** (`wildband_rings_tests --rp21-loop`, RP-21's amended method: ½ s of silence first; the settled, onset and output-onset windows; both channels; 20 Hz to 19.5 kHz):
- **The method:**
  - M1 to M5 and M7 as `--rp21-method` runs them (the measuring code, unchanged).
  - **M1 for LOOP:** LOOP alone, twice, at both drives. The engine with LOOP playing at its knobs at 1, played twice, ROOM and KORUPT off and then on. Each at the floor. Also LQ-11(b)'s null control.
  - **M4** (½ s and 1 s of silence) on LQ-11(a)'s worst case, and on LQ-12's worst connected case in both passes.
- **LQ-11(a):**
  - RP-21's registered isolated set: 3 models; notes 41, 60, 72, 90; 64 settings; pink, sweep, impulses, broadcast-like.
  - 44.1, 88.2, 96 and 192 kHz.
  - Its premise is counted: at its defaults, LOOP plays the captured frames exactly. The check excludes 5 ms at each end (N3's fade in, and the seam's fade).
- **LQ-11(b):** as above.
- **LQ-12, ROOM and KORUPT off:**
  - connected as played, and as played with hits and cables;
  - DISSOLVE off, and half and half;
  - 44.1, 48, 88.2, 96 and 192 kHz;
  - KQ-12's sustained runs (settled, and what is carried on) and its 30 s of input. LOOP plays on after the input stops, as it does in the instrument, so "what is carried on" is LOOP's playback driving the resonator, not a decay.
- **LQ-12, ROOM and KORUPT on:** connected only. Each is at its default drive at the default, and at its maximum at the maximum (ROOM's longest decays below the stop, KORUPT's knobs at 1).
- **LQ-12, the output clip alone:** at 10.4 and 16.5 dBFS RMS.
- **LQ-12's premises:** counted in each pass. Rings' own output is the same in each run and its reference, and LOOP is playing at the end of every run.
- **Not run:**
  - LOOP as written (LD5: renders only, never in the candidate);
  - the sustained and 30 s runs with ROOM and KORUPT on (KQ-12 ran them with ROOM on; here the cost goes to LOOP's own lines);
  - ROOM holding (RQ-15's own);
  - LOOP's other settings in LQ-11(a) and LQ-12 (only its defaults and its knobs at 1; LQ-11(b) adds the speeds and the grains);
  - MARK and NEXT.

**Expected, stated before the run:**
- LQ-11(b) fails at every speed except ±1, and on the grains (§4).
- In LQ-11(a), at the default drive, LOOP at unity carries the input's products unchanged. At the maximum, the grains (×2 to ×4) add their own aliasing.
- Any failure is reported as a failure, whatever its class. A deferral or a design change (band-limited varispeed) is the owner's decision.

**Thresholds unchanged.** The harness is `72e9e4a`'s. The run is made from a committed, clean tree with no product or test code changed since then, and its revision and evidence are recorded with the results. A pilot at 44.1 kHz comes first, for the run's cost; its lines are not results. The run stops if it would exceed twice KORUPT's (5342 s elapsed, 85 268 s of CPU).

**Memory at 192 kHz.** A pilot at 44.1 kHz cannot establish this, so the bound is arithmetic:
- One LOOP's buffer is 8 s × 192 000 × 2 channels × 4 bytes = 12.3 MB.
- Each of the 18 worker threads holds at most one LOOP at a time: two LOOPs one after the other in LQ-11, one engine in LQ-12.
- So LOOP adds at most 221 MB at 192 kHz, on a machine with 128 GB.
- The whole process's peak is measured in the run. The levels survey's peak footprint was 284 MB.

### RP-21 with LOOP, LQ-11 and LQ-12: the results (2026-12-06)

Evidence: [loop-rp21.txt](evidence/loop-rp21.txt), every line. Built from `63aa248`, a clean tree (no product or test code changed since the harness, `72e9e4a`): `wildband_rings_tests --rp21-loop`, 44 minutes elapsed, 11.5 hours of CPU, under the registered stop (5342 s and 85 268 s). The pilot at 44.1 kHz ran before it, 11 minutes (not a result). Thresholds as registered. **410 checks, 47 fail.**

| Part | Lines | Fail | What fails, or the worst |
|---|---|---|---|
| The method, M1 to M5 and M7 (LOOP not used) | 13 | 1 | M4, connected at hold: −123.4 and −104.4 dB. The 13 lines are the same, line for line, as KORUPT's run's; the case and figures are on record ([RP-21-INVESTIGATION.md](RP-21-INVESTIGATION.md), "M4"). Not LOOP's |
| M1 for LOOP, and LQ-11(b)'s null controls | 13 | 0 | LOOP alone twice at both drives; the engine with LOOP's knobs at 1 played twice, ROOM and KORUPT off and then on: the difference at the floor. The cubic put back: 0 of 45 612 000 samples differ. The reference at ×1 and ×−1 through the seam, four rates: at the floor |
| **LQ-11(a)**, LOOP alone, fed Rings' converted output | 24, the premise and M4 | **9** | Default drive: 12 of 12 pass, worst −115.7 (onset, 88.2 kHz). **Maximum (knobs at 1, SCAN 0.25): fails at 44.1, 88.2 and 96 kHz in all three windows** (below); 192 kHz passes (worst −97.5). The premise: 0 of 6 427 809 792 differ. M4 on the worst case passes (−66.9 and −66.7) |
| **LQ-11(b)**, LOOP's varispeed against a band-limited read | 40 | **32** | Every line but ×2 and ×−2 at 96 and 192 kHz (below) |
| **LQ-12**, connected, ROOM and KORUPT off | 120, 24 sustained and held, 2 premises | **1** | Connected: default −101.3 (limit −90); maximum −87.3 (limit −80; as played, DISSOLVE 0, silence first, 44.1 kHz). **Sustained, 44.1 kHz, maximum: −72.4 dB, 1 of 54 cases** (below). The other sustained lines pass (worst −92.2); held 30 s, worst −107.2 |
| **LQ-12**, connected, ROOM and KORUPT on | 120, 2 premises | 0 | Default −104.5; maximum −85.9 (output onset, hits and cables, DISSOLVE 4, 96 kHz) |
| LQ-12's premises, in the two rows above | 4 | 0 | Rings' own output identical in each run and its reference: **0 differing of 31 176** (off) and **of 30 720** (on). LOOP playing at the end of every run: 70 032 of 70 032 and 69 120 of 69 120 |
| **LQ-12**, the output clip alone at 10.4 dBFS RMS | 24 | 0 | 44.1 kHz, maximum: onset −80.6 and output onset −80.4: **0.4 dB in hand** |
| **LQ-12**, the output clip alone at 16.5 dBFS RMS | 24 | **2** | 44.1 kHz, maximum: **onset −77.4** (5 of 6144 cases) and **output onset −75.5** (4 of 6144). Silence first passes at −80.9; the other rates pass |
| M4 on LQ-12's worst connected case | 2 | **2** | One case, the worst over both passes, from ROOM and KORUPT on (DISSOLVE 4, as played, 44.1 kHz, maximum), played with both on and off. **On: −86.3 and −88.1 dB**, both under the limit and 1.8 dB apart. **Off: −98.8 and −114.4**, both under the limit and 15.6 dB apart. The criterion is within 1 dB, or both 30 under. *Corrected 2026-12-06, before the candidate: this row first said each pass chose its own case* |

**LQ-11(a) at the maximum, cases failing of 6144 (worst, dB):**

| Rate | Silence first | Onset | Output onset |
|---|---|---|---|
| 44.1 kHz | 4 (−66.9) | 4 (−68.1) | 4 (−67.1) |
| 88.2 kHz | 94 (−71.4) | 88 (−74.4) | 94 (−71.2) |
| 96 kHz | 76 (−72.6) | 70 (−75.8) | 75 (−72.5) |
| 192 kHz | 0 (−97.7) | 0 (−98.2) | 0 (−97.5) |

The worst case at 44.1 kHz is one setting: modal, note 72, impulses. At 88.2 and 96 kHz the worst cases are string settings on pink noise that RP-21 classes as near-silent. At the default drive LOOP plays the captured frames exactly (the premise), so it carries Rings' products unchanged, as stated before the run, and every line passes. That the failures at the maximum come from the grains' speed-up (×2 to ×4) folding the converter's products above the measured band into it, more at 88.2 and 96 kHz than at 44.1 and 192, is **inferred, not checked**.

**LQ-11(b), the worst of 4 cases per line (two fixtures, two channels), dB:**

| | 44.1 kHz | 48 kHz | 96 kHz | 192 kHz |
|---|---|---|---|---|
| The plain loop at ×2 (limit −90), sustain and onset | −12.7, −13.0 | −14.2, −15.1 | pass: −136.7, −136.7 | pass: −136.5, −136.7 |
| At ×−2 | −13.1, −12.6 | −15.1, −14.0 | pass: −136.7, −136.7 | pass: −136.7, −136.5 |
| At ×0.5 | −24.5, −23.9 | −26.3, −26.3 | −50.9, −50.6 | −73.8, −73.8 |
| At ×0.2516 | −23.7, −22.7 | −25.5, −25.1 | −49.8, −49.0 | −72.8, −72.7 |
| The grains at DENSITY 1, SIZE 0.5 (limit −80), sustain | −17.8 | −21.2 | −50.8 | −73.0 (2 of 4 cases) |
| LOOP's knobs at 1 (limit −80), sustain | −5.3 | −6.7 | −49.0 | −73.8 |

- **Stated before the run:** LQ-11(b) fails at every speed except ±1, and on the grains. **It was wrong for ×2 and ×−2 at 96 and 192 kHz, which pass.**
  - At ×±2 the plain loop reads every other frame, where the cubic returns the sample itself. So its difference from the reference is what the reference's low-pass at a quarter of the rate removes: the fixture's content above that, folded.
  - The fixture reaches 17.6 kHz at 44.1 kHz and 18 kHz at 48, above a quarter of the rate (11.0 and 12.0). At 96 and 192 kHz it stops at 18 kHz, below 24 and 48.
  - This explanation is **inferred from the arithmetic** and fits the pattern; it was not checked apart. At ×±2 the difference is aliasing.
- **At ×0.5, ×0.2516 and in the grains,** the reads fall between frames. The difference falls as the rate rises: about −25 dB at 44.1 and 48 kHz, −50 at 96, −73 at 192. It holds the cubic's in-band error as well as its images, and is **not, by itself, evidence of aliasing** (as registered).

**Beside the records without LOOP** (context, not a control: other revisions, and LOOP changes what drives the resonator):
- **The sustained failure is the case that fails on record without LOOP or KORUPT:** modal, note 78, shape 0.22, tone 0.77, feedback 1.00, drift 0.96, tuner static. On record it gives −74.6 dB, 1 of 108 ([rp21-gate-amended.txt](evidence/rp21-gate-amended.txt), a larger set). With LOOP playing it gives −72.4, 1 of 54: 2.2 dB higher. With KORUPT on, in KORUPT's run, the line passed. That failure stands; LOOP does not change its verdict.
- **The output clip is measured alone; LOOP sets only its level.**
  - The 16.5 line is KORUPT's 16.4 line, 0.1 dB louder, and it fails the same way: −77.4 and −75.5 here, against −77.5 and −75.5 there.
  - On record without either, the clip fails at 11.7 dBFS RMS by one case in each of the same two windows.
  - Of the settings surveyed, 16.5 is reached only as played, DISSOLVE alone, with KORUPT's knobs at 1 and LOOP at its defaults. With LOOP alone at its knobs at 1, the most is 13.3.
- **M4 on the worst connected case, KORUPT's run:** ROOM on −86.4 and −87.7 (failed, 1.3 dB apart); ROOM off −98.9 and −98.9 (passed). Here the same case with ROOM and KORUPT off gives −114.4 with 1 s of silence, against −98.8 with ½ s: **observed, not explained.** Both figures are under the limit, so the verdict against the limit does not change; the registered criterion does not hold. **The off pass's own worst connected case** (−87.3: as played, DISSOLVE 0, 44.1 kHz, silence first) **has no M4 of its own**: the registered M4 was built as one case, the worst over both passes, as KORUPT's was.

**Memory.** The whole process's peak footprint was 8 787 386 072 bytes (8.8 GB), with 18 threads. The registered bound, 221 MB at 192 kHz, is LOOP's own buffers. LOOP's share was not measured apart, so this figure neither confirms the bound nor contradicts it.

**What this means, for the owner.**
- **LQ-12, what the candidate plays (LOOP on the excitation, before KORUPT and the resonator):**
  - Every connected line passes, in both passes (240 lines), and every held line.
  - The premise holds in every case with a converter, and LOOP is playing at the end of every run.
  - **Five lines fail:** the sustained case that already fails on record without LOOP; the output clip at 16.5 dBFS RMS in two onset windows (the clip's own failure, at a level LOOP raises by 0.1 dB); and M4 on the worst connected case, played with ROOM and KORUPT on and off.
- **LQ-11(a): LOOP alone after the resonator, which only P2 can patch.** At its defaults it passes everywhere. At its maximum it fails 9 lines at 44.1, 88.2 and 96 kHz, worst −66.9 dB.
- **LQ-11(b) fails 32 of 40 lines.** The cubic read is not band-limited. Away from whole frames, and at ×±2 at 44.1 and 48 kHz, it differs from a band-limited read by −5 to −74 dB.
- **The decision.** Whether these failures are deferred to P2, or answered by a band-limited varispeed (a design change), is the owner's decision. Nothing is reclassified, and no threshold changed.

## 8. Real time: LQ-04's report, and LP-14 registered (2026-12-06, before the sweep runs)

**LQ-04, the cost** (`wildband_loop_tests`, the corrected port, Release flags, the same machine):
- The plain loop costs 15.0 to 15.6 ns per sample at 44.1, 48, 96 and 192 kHz (one run).
- DENSITY 1 (four voices) costs 65.1 to 65.9 ns per sample at the four rates in that run, and 63.7 to 66.4 ns at 96 kHz over six runs.
- At 96 kHz / 32 that is 2.1 µs per callback, 0.6 % of its 333 µs period.

**LQ-04, the worst single sample** at 192 kHz, DENSITY 1, MARK one frame into a full 8 s capture (six runs):
- After MARK: 16.1 to 21.6 µs.
- In a second capture after it: 0.4 to 19.2 µs.
- In the 1 s before MARK, where LOOP does nothing new: 0.8 to 19.2 µs. That is the timer and the scheduler.
- So the worst sample after MARK is **within this measurement's own noise**; it is reported, not resolved. The allocation gate and determinism pass (574 checks, 0 failed).

**LP-14, registered.** RP-16's sweep (`--measure`, `src/Main.cpp`) gains, at 48 and 96 kHz / 32:
- **LOOP's rows:** each model with DISSOLVE half and half, LOOP playing at its knobs at 1. That is DENSITY 1, the most voices; SIZE 1, the shortest grains; SPEED ×2. Each is paired with the same row without LOOP in the same sweep.
- **One row with everything at once:** the model switched every second (two engines), ROOM at its heaviest, KORUPT on at its defaults, and LOOP.
- **The capture.** A rate change empties LOOP, so each row captures 2 s of the excitation while it settles, then plays it through the 20 s window. A column gives the share of the window LOOP was playing.
- **KORUPT and LOOP pinned in every row.** The sweep previously inherited both from the owner's settings. Now KORUPT is off and LOOP EMPTY in every other row.

**Judged, RP-16's limits:**
- At 96 kHz / 32, the worst callback of each LOOP row is at most 12 % of the period; the row with everything at once (a tail always ringing) at most 20 %.
- 0 late callbacks in every row.
- The positive control's deliberate overrun is counted.
- LOOP plays through at least 95 % of each of its rows' windows; otherwise the row does not count.

**Reported, not judged:** 48 kHz; the mean deltas against the same rows without LOOP. Run once, from the candidate's own app, on the MiniFuse 1, with the radio live and the machine otherwise idle. If the device is absent, LP-14 stays open. Before the candidate, one pilot from `build/` checks that the new rows run and that LOOP plays through their windows: not a result. *The pilot (2026-12-06, `95e9921`'s build, 18 minutes): every row ran; LOOP played through 100 % of each of its rows' windows and 0 % of the others; KORUPT was on only in the row with everything at once; the positive control was counted.*

**LP-14's result (2026-12-06): pass.** The sweep ran from the sealed candidate's own app (`auditions/p1-loop`, `9c655b7`) on the MiniFuse 1, with the radio live and the machine otherwise idle (18 minutes). Evidence: [evidence/coreaudio-loop.md](evidence/coreaudio-loop.md).
- **Judged, at 96 kHz / 32:**
  - LOOP's rows: worst callback 8.6 % of the period (modal), 9.5 % (sympathetic strings) and 9.1 % (inharmonic string), against a limit of 12.
  - The row with everything at once: 9.3 %, against a limit of 20.
  - 0 late callbacks in all 44 rows, and the positive control's deliberate overrun was counted.
  - LOOP played through 100 % of each of its rows' windows, and 0 % of the others. KORUPT was on only in the two rows with everything at once.
- **Reported, not judged:**
  - The mean callback with LOOP minus the same row without it: +3.5 to +3.7 µs at 96 kHz, and +8.4 to +9.3 µs at 48 kHz. Offline, LOOP costs about 2.1 µs per 32-sample callback at any rate (above). The larger figure at 48 kHz is **observed, not explained**; ROOM's record shows the same pattern.
  - KORUPT and LOOP together, against the same switched row with ROOM at its heaviest: +7.9 µs at 96 kHz and +9.4 at 48.
  - The largest callback in any LOOP row was 67 µs at 48 kHz (10.1 % of the period, everything at once).
  - No row had a radio underrun, a reconnect or an engine fault.

## 9. The candidate (2026-12-06)

**Sealed:** `auditions/p1-loop` (local, outside Git), from `9c655b7` on a clean tree, with `tools/make_candidate.sh`. 190 files, 241 MB; its SHA256SUMS has sha256 `421d436a…92fc`. Nothing is installed. The estimate was about 160 MB plus 46 MB of renders. The rest is the KORUPT renders the script already copies (the candidate's `renders/` is 136 MB in all). `auditions/p1-korupt` and `auditions/p1-korupt-2` verify unchanged.

**The regression,** run from inside it against its own build: 17 steps, **0 failed** ([evidence](evidence/loop-candidate-regression.txt)). Its logs name LI-01 to LI-06, LI-08 to LI-10, LP-01 to LP-04, LP-06 to LP-10, LP-13, LQ-01, LQ-03 and LQ-04. It includes:
- LI-04 (PANIC with LOOP, in process: 209 checks; hosted: 60);
- LI-05, LI-06 and LI-08 (the plug-in check: 82; the state check: 76; settings: 101);
- LI-09, both older candidates opening the new state: `p1-korupt-2`, 16 checks, and `46a5101`, 25.

**The mouse checks,** first left out because the screen was locked, were then run from inside the candidate with it unlocked: depth 33 of 33, and editor **22 of 22, LI-07 included**. LOOP's status says EMPTY; CAPTURE, PLAY, MARK, NEXT and CLEAR each press once by mouse; SPEED moves its host parameter; CAPTURE is MIDI-learned. The editor is 980 × 926. **Not run:** auval, which runs on an installed AU only: the owner's step.

**The renders (LD5):** `renders/loop`, 30 files and their report, each pair matched within 0.1 LU, byte-identical to two scratch runs ([evidence](evidence/loop-ab-loudness.txt)).

**The branch after the seal:** everything committed after `9c655b7` is documentation and evidence; `src/`, `tests/`, `research/` and `tools/` are the candidate's.

## 10. The owner's audition verdict (2026-12-06)

The owner auditioned `auditions/p1-loop`.
- **LOOP is functional and musically promising, but difficult to control with the current interface.**
- **Provisionally accepted,** pending two improvements, each registered and built on its own branch and draft pull request:
  - **a waveform and splice editor** in the prototype interface: the captured waveform, the playhead, every splice marker with the active one highlighted, markers added, removed and moved on the waveform, a splice selected and auditioned directly, the state (EMPTY, CAPTURING, PLAYING, STOPPED) and forward, reverse and granular playback made visible, in sync with CAPTURE, PLAY, MARK, NEXT and CLEAR, the MIDI-mappable controls kept. A functional prototype, not the final visual design;
  - **P2's modular audio routing, brought forward:** LOOP captures from any source or upstream processor, and its output goes to the mixer or into any processor.
- **The patch bay** (a finding about the whole instrument): its hardcoded audio routing prevents meaningful independent audition of the modules and of their interactions.
- **Kept:**
  - the ephemeral policy: captured audio is never saved, in a project, a preset or the settings;
  - LOOP's current DSP, as the comparison baseline. Neither improvement changes it;
  - `auditions/p1-loop`, sealed, for comparison and rollback.
- **RP-21:** every failure and threshold stays on record (§7). The new routing must support systematic qualification of the new signal paths, LOOP's varispeed included. Nothing is reclassified.
- **The decisions LD1 to LD11 (§5)** were not answered one by one in the verdict. The candidate's answers stay in force, provisionally; LD1, the authorship, stays open.
- **The editor** is registered in [LOOP-EDITOR.md](LOOP-EDITOR.md) (2026-12-06, before its code), on `p1/loop-ui`.

## 11. OVERDUB (2026-12-09; the owner's disposition of `p2-routing-4`, LD12)

**The owner's rule** (2026-12-09): "OVERDUB is a binary toggle governing how LOOP records into its existing buffer, not a separate transport mode."

- "OVERDUB ON: Recording adds the incoming signal to the existing recording, retaining previously recorded material."
- "OVERDUB OFF: Recording overwrites existing material at the recording position rather than layering incoming audio over it."
- "Toggling OVERDUB alone must not start, stop, clear or otherwise modify the loop."
- "The existing CAPTURE and playback controls remain responsible for transport."
- "Recording into an empty buffer must work with either toggle setting."

### 11.1 The original, as audited

`vcv-tapestry` at `48517c8`: `src/dsp/tapestry-dsp.h`, `tapestry-buffer.h`, and `src/Tapestry.cpp` for how the module drives them.

- **The switch** is the module's `OVERDUB_TOGGLE`, read first each sample into `setOverdubMode`. It is a flag and nothing else. `reset()` turns it off.
- **REC while idle** calls `clearAndStartRecording (false, playhead)`:
  - **Off:** the buffer and the splices are cleared, and a first recording runs from frame 0 into one growing splice, up to the reel's maximum.
  - **On, with a loop** (a valid current splice and frames in the buffer): nothing is cleared. The record head starts at the playhead, or at the splice's start when the playhead is frame 0.
  - **On, empty:** the same first recording as off.
- **Each sample of a recording over a loop:**
  - **On:** `write (existing + live)`. Unity plus unity: no feedback coefficient, no limiter, no clamp, and Mix is ignored.
  - **Off** (reached only by moving the switch during such a recording): `live × (1 − Mix) + existing × Mix`.
  - The head advances one frame a sample, whatever the playback speed, and wraps from the splice's end to its start.
- **Gain staging:** the module feeds `in ⁄ 5` and plays `out × 5`; auto-level (not ported) scales the input before that.
- **Transport:** REC again stops the recording. Playback continues throughout. SPLICE is refused while recording; SHIFT is not.

### 11.2 What is built

- **As written** (corrections off): the above, by value. LQ-01 (8) compares the port with the original over 168 runs (layers across the wrap, the switch moved during a layer and during a first capture, MARK and NEXT around layers, a seeded fuzz), and none differs. Upstream's `dsp_overdub_mode_*` tests are re-typed, four of five; the fifth tests `reset()`, which the port does not have.
  - At the port's fixed Mix of 1 the original's "off" blend keeps the frame, so as written OVERDUB off during a layer records nothing.
- **N5,** a correction, on in `Corrections::all()` (what the product plays):
  1. **The head starts at the frame heard** in the layer's first sample. As written it starts at the playhead of the press, one frame behind.
  2. **In the plain loop (N1) the head wraps with N1's period,** the splice less its seam, and writes the seam's two frames. As written it wraps on the whole splice, so each pass would put the layer 5 ms earlier than it was played.
  3. **OVERDUB off during a layer replaces the frame.** This is the owner's rule, and the original's blend at Mix 0.
  4. **A gesture that moves or stops the playback ends the layer** at once: PLAY's stop, NEXT, CLEAR, PANIC, and a retune (LD7). MARK and the editor's operations are refused, as while capturing.
  5. **From STOPPED** the splice plays from its start and the layer starts there.
  6. **The head never leaves the current splice.**
- **Status:** OVERDUBBING (`State::overdubbing`, appended to the states). LOOP is heard during a layer; N2's silence applies to a first capture only.
- **Saved:** the switch, as `loop.overdub` in the plug-in's state (version 3, optional) and `loopOverdub` in the standalone's settings; off unless "1". It is not a host parameter (LI-05's thirty are unchanged) and a MIDI target since A72 (LD16, OD-15: `loop.overdub`, on from 64). No audio is saved, and a restore gives EMPTY as before (LI-06, LP-13).
- **The overview** follows the frames a layer writes.
- **The panel:** an OVERDUB switch beside CLEAR, in both shells (the development UI).

### 11.3 Requirements and tests

| ID | Requirement | Where | Result (2026-12-09) |
|---|---|---|---|
| LQ-01 (8) | As written, OVERDUB equals the original by value | `wildband_loop_reference` | 0 of 168 runs differ |
| LQ-03 | Upstream's `dsp_overdub_mode_*` (4 of 5) | `wildband_loop_tests` | pass |
| LP-15 | **A layer is heard where it was played:** during it and for three passes after, every sample is the loop as it was plus (on) or replaced by (off) what was played at that phase, within 2e-5. Half a pass, a pass and a half, and five spans with the switch moved; started at the seam, 3 samples before the wrap and elsewhere; loops of 0.25 s and 64 frames; 44.1, 48 and 96 kHz | `wildband_loop_tests` | 54 runs pass |
| LP-15 | **The switch alone** changes nothing while EMPTY, CAPTURING, PLAYING or STOPPED. **Into an empty loop** CAPTURE is the same with it on or off. **Off** over a loop replaces it | same | pass |
| LP-15 | **Bounds:** a layer stays in the current splice; from STOPPED it starts at the splice's start | same | pass |
| LP-15 | **Transport:** PANIC, PLAY, NEXT, CLEAR and MARK during a layer | same | pass |
| LP-15 | **Accumulation, S3 and real time:** 8 passes of 0.5 play back at 4.0, 200 more of 12 at 2404; a non-finite frame adds nothing; no allocation | same | pass |
| LI-11 | **In the instrument:** the switch alone; a layer with LOOP heard and its length kept; the overview; PANIC; a retune; a layer left running with the master under its ceiling; no allocation (LQ-04) | `wildband_loop_integration_tests` | pass |
| LI-12 | **State:** saved and restored, off without it or with nonsense; a restore during a layer gives EMPTY | `wildband_state_check`; the standalone in `wildband_settings_check` | pass |

The window check's three LI-12 lines were written after the panel's code and were not seen failing first. The others were.

### 11.4 Measured

- **Level:** each pass adds its input, exactly. A silent loop layered 8 times with 0.5 plays back at 4.0; 200 more passes of 12 (an audio cable's limit) at 2404.
- **In the instrument:** a layer left running 5.5 s over a 0.1 s loop, the radio at full scale and periodic in the loop, leaves the reel's largest frame at 57. The master stays finite and under its ceiling of 0.89.

### 11.5 For the owner, and the owner's answers (2026-12-09; [ROUTING.md](../p2/ROUTING.md), §16.13)

"LOOP: approve LD12–LD15 as built".

| # | Question | Built as | The owner, 2026-12-09 |
|---|---|---|---|
| LD12 | **What OVERDUB off does on CAPTURE.** The original, and CAPTURE as accepted in the audition, replace the whole loop: what lay beyond the new capture's end is gone. "Overwrites existing material at the recording position" can also be read as a punch-in that keeps the loop's length | **Replace**, as the original. Punch-in is not built | **Approved as built.** "OVERDUB OFF followed by CAPTURE replaces the entire recording." "OVERDUB ON retains additive recording." |
| LD13 | **A limit on accumulation.** The original has none, and none is added. A cable's read limits what leaves LOOP to ±12 (RD12) and the master has its ceiling, but the reel itself grows | **None** | **Approved as built.** "No new musical limiter, normalization or feedback coefficient." "Preserve finite-value protection, cable bounds, master protection and PANIC." |
| LD14 | **The layer's edges.** A layer starts and stops at once, as a capture does, so an input that is not silent at those instants is written with a step | **At once** | **Approved as built,** pending the audition: "Retain current recording-edge behavior pending audition." **Passed at the audition of `p2-routing-5`** ("Overdub recording edges", A61): kept as built |
| LD15 | **The round trip.** A layer played to what is heard arrives late by the audio interface's output and input latency, as in the original. It is not compensated | **Not compensated** | **Approved as built:** "Defer latency compensation." |
| LD16 | **A MIDI target for the switch** | **None** | "register OVERDUB as a future MIDI-mappable control." **Registered, not built:** OVERDUB has no MIDI target today. **Built in A72 (step 6):** `loop.overdub`, on from 64 |

**The audition of `p2-routing-5`** (2026-12-09; [ROUTING.md](../p2/ROUTING.md), §16.14). The owner accepted "LOOP overwrite", "LOOP overdub", "Overdub recording edges" and "Accumulation and feedback", recorded as audition passes, not numerical qualification: "Preserve the accepted LOOP DSP." Nothing in LOOP is changed.

### 11.6 Parity with the original

| The original | WILDBAND | Note |
|---|---|---|
| REC, replace mode | CAPTURE | By value (LQ-01) |
| OVERDUB switch | OVERDUB | By value as written; N5 on top (§11.2) |
| Sound-on-sound: the Mix (S.O.S.) knob and its CV, in the output and in a recording | No | Mix is fixed at 1: LOOP outputs its playback only |
| Recording into a new splice at the reel's end | No | |
| SPLICE, SHIFT | MARK, NEXT | By value; and as trigger inputs, MARK IN and NEXT IN, since A72 (OD-9, OD-10) |
| ORGANIZE (a splice chosen by knob or CV) | No | Inert at 0. The editor selects a splice by click instead (LOOP-EDITOR.md). Its CV deferred by the owner (A72, OD-17): an omission decided, not a gap |
| Marker deletion, splice-audio deletion, clear all markers | Partly | The editor removes and moves markers; no audio is deleted but by CLEAR. CLEAR SPLICES, deferred in A72 (OD-17), asked for in A74: CLEAR MARKERS (section 13) |
| Vari-Speed, Gene Size, Morph, Slide | SPEED, SIZE, DENSITY, SCAN | C1 and M1 corrected |
| CV inputs for the five | Yes, since A72 (step 4; OD-1, OD-6, OD-7) | LEVEL, SPEED, SIZE, DENSITY and SCAN, each its knob + COUPLE × its cables (L0); SPEED's stop band kept, SIZE with a hysteresis at N1's boundary ([PORTS-AND-PARAMETERS.md](../PORTS-AND-PARAMETERS.md)) |
| PLAY gate | PLAY | N4: a toggle |
| Clock sync, time stretch | No | Deferred by the owner (A72, OD-17) |
| Auto-level | No | No reason recorded. Its effect is missed by ENV: a quiet capture gives a small ENV (LOCAL: 0.22 at most), where the original would scale the recording towards 0.8 (A74) |
| Envelope follower and end-of-splice outputs | Yes, since A72 (step 7; OD-17) | ENV (`loop.env_out`): the original's follower, 1 ms and 100 ms, on the playback before LEVEL, 1 for its 8 V; measured against it within 2e-6 in every mode, and about 0.97 of the source's peak (MD-53; A74). END> (`loop.end_trig_out`): an event at each gene's end in the grains, as the original's EOSG; in the plain loop (N1, WILDBAND's) at each end of the splice's period, or a one-shot's end ([PORTS-AND-PARAMETERS.md](../PORTS-AND-PARAMETERS.md)) |
| Bitcrusher and filter | No | |
| Reel load and save, 32 reels, the modes and colours | No | Nothing of LOOP's audio is saved (LP-13) |
| Splice-count setting; up to 300 splices | No | 16, fixed (S2) |
| About 2.9 minutes of reel | 8 s (S1, LD2) | |
| The expander (TapestryExpander) | No | Deferred by the owner (A72, OD-17) |

Nothing else of this list is introduced.

## 12. The slice trigger (2026-12-10; built in A69, 2026-12-11)

**The owner:** "Preserve the slice-playback trigger functionality from the original Tapestry VCV Rack module." A dedicated trigger input for playing or retriggering a slice; the original audited before porting; triggers from RADIO's and MIC's HITS, DRIFT and other compatible trigger sources; "Preserve existing playback, splice editing, overwrite and overdub behavior." "Implement this alongside P2 trigger routing, not as a separate development cycle now."

**The original, audited** (pinned `48517c8`, read in place; [the P2 design review](../p2/MODULATION-DESIGN-REVIEW.md), §7.1):
- Its Play Gate is normalled high.
- A rising edge resets the grain voices and restarts the current splice at its start plus Scan, stopped or playing, with no fade.
- With the gate low, playback ends at the end of the current gene. So a short trigger plays the slice once, and a held gate loops it.
- The slice is the current splice, chosen by NEXT and the Select CV.

**The port:** `loop.play_in`, a trigger input ([PORTS-AND-PARAMETERS.md](../PORTS-AND-PARAMETERS.md)).
- **The PLAY button stays the toggle of N4.**
- An event restarts or starts the current splice, through N3's fades.
- It does nothing while LOOP is empty, capturing or overdubbing.
- With nothing patched into it, LOOP is unchanged bit for bit.
- Its contract is C7.1 to C7.10 in the design review. Whether the slice loops after an event or plays once and stops (the original's) is the owner's decision D14 there.

**Acceptance tests,** written and seen failing before its code (their full text is in the design review, §7.3):

| ID | Asserts |
|---|---|
| LT-01 | The port: a trigger input, its stable ID, saved and restored |
| LT-02 | From STOPPED: the current splice starts at its start, faded in |
| LT-03 | While PLAYING: it restarts at its start, faded out and in, with no step |
| LT-04 | Looping or one-shot, as D14 decides |
| LT-05 | EMPTY, CAPTURING, OVERDUBBING: nothing changes, the capture's and overdub's samples identical |
| LT-06 | Events closer than the minimum interval are dropped; no stacked fades |
| LT-07 | Nothing patched: LOOP's reference and suites unchanged |
| LT-08 | RADIO's HITS, MIC's HITS and DRIFT each retrigger it |
| LT-09 | The splice editor, MARK, NEXT, CLEAR, OVERDUB and PANIC as their existing tests say, with events between them |

**As built (A69;** [evidence](../p2/evidence/A69.txt) §10**):** D14 (B), the original's with a short trigger.
- **An event** plays the current splice from its start (plus SCAN's offset in the grains), with N3's fade in. While PLAYING, it comes after N3's fade out.
- **It plays to the end of the current gene, then LOOP stops.** In the plain loop (N1) the gene is the whole splice, counted by the distance played, so a stopped dead zone waits and reverse plays it too. N3's closing fade ends at the period's end at any SPEED (it starts 5 ms of output before it), so nothing of the splice's start is heard again; a splice shorter than two fades plays half its period, then fades. With SIZE up, the gene is one grain.
- **Never queued:** EMPTY, CAPTURING, OVERDUBBING, or a gesture waiting for its fade, and the event does nothing. One exception: an event in a one-shot's own closing fade plays the splice again at that fade's end, so events at the gene's own rate play every gene.
  **Corrected 2026-12-11 (A72, OD-9):** a NEXT or a MARK waiting for its fade is now a second exception. The event plays, at that fade's end, the splice they leave current, so a NEXT and a slice event in one control interval play the new splice. A CLEAR, an edit, a retrigger already waiting, or a stop the player asked for still drop it. As A69 built it, an event while a NEXT or a MARK waited did nothing. `loop.next_in` and `loop.mark_in` themselves: [PORTS-AND-PARAMETERS.md](../PORTS-AND-PARAMETERS.md), LOOP.
- **Events at least 20 ms apart** (D11), from any trigger output (D9 (b)).
- **PANIC holds it** until the user's PLAY restarts LOOP, or the user's CAPTURE completes a new loop (PR-2, the capture added by the owner in A70; PR-3). It counts in no PLAY, so it never releases STRIKE's hold (PR-4).
- **Nothing patched:** LOOP plays as before. LT-07 is checked by the loop suites and LI-01, both unchanged.

## 13. CLEAR MARKERS (2026-12-11, A74)

**The owner:** "an option to clear markers without deleting the recording". It revises OD-17's omission of CLEAR SPLICES; Tapestry's other deferred features stay deferred. Two distinct operations:
- **CLEAR MARKERS** removes every marker and keeps the recording.
- **CLEAR LOOP** is the existing CLEAR (`loop.clear`, unchanged but for its button's name): it removes the recording and its markers.

**The original, audited** (pinned `48517c8`, read in place: `tapestry-splice.h` 214, `tapestry-dsp.h` 329, `Tapestry.cpp`):
- CLEAR SPLICES has a button and a gate; SHIFT + SPLICE held long does the same. Each calls `deleteAllMarkers`.
- `deleteAllMarkers` does nothing while recording, overdub included, or without a splice. Otherwise the list becomes one splice from 0 to the last one's end, and it becomes the current one. The reel is not touched.
- No fade. The playhead's position is counted from the current splice's start, so in any splice but the first the sound jumps by that splice's start.
- The button also resets two controls WILDBAND's LOOP does not have (the splice count's toggle and ORGANIZE).

**The contract:**

| ID | Asserts |
|---|---|
| CM-01 | One splice, the whole recording; it is the current one. Every recorded sample and the length are kept |
| CM-02 | PLAYING goes on, and the playhead keeps its place in the recording (WILDBAND's: not the original's jump). In the plain loop behind N3's 5 ms fades, as MARK and NEXT; in the grains at once, each grain where it was. No step above the loop's own |
| CM-03 | STOPPED stays STOPPED, silent. It never starts playback |
| CM-04 | Without a marker it does nothing, not even a fade: repeated presses and triggers change no sample |
| CM-05 | EMPTY: nothing. CAPTURING and OVERDUBBING: nothing, as the original, never queued: the recording goes on, its samples the same |
| CM-06 | PANIC: after it, the markers can be cleared, and LOOP stays STOPPED. It releases no hold (the slice trigger's included). PANIC during its fade: the markers are gone, silence at once |
| CM-07 | Gestures act in the order pressed: a MARK before it is removed, a MARK after it stays. NEXT after it plays the whole recording from its start |
| CM-08 | A slice event in its interval plays the whole recording from its start, once. A slice already playing plays on to the recording's end, then stops |
| CM-09 | CLEAR LOOP empties LOOP, as before |
| CM-10 | The control: `loop.clear_markers`, an action of LOOP's, MIDI-mappable, saved by its name. The trigger input: `loop.clear_markers_in`, one cable from any trigger output, its edges 20 ms apart at least (D11), dropped while capturing. PANIC does not hold it: it starts no sound |

In one control interval the order is CLEAR LOOP, CLEAR MARKERS, CAPTURE, MARK, NEXT, PLAY, the trigger inputs after the user's.

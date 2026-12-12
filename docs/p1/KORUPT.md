# WILDBAND — KORUPT: the source audit and the implementation contract (registered before the code)

**Status:** registered 2026-12-04, before any production code of Korupt. **Why now:** the owner's ROOM decision of 2026-12-04 ends "Proceed to Korupt", and the roadmap (2026-12-01) plans "a port and a dedicated musical audition … after ROOM; inclusion follows the audition". An earlier condition, in [VOICE-RESEARCH.md](../p0/VOICE-RESEARCH.md) (2026-11-30), was that no Rack-free port starts before the owner has heard the existing renders and the original VCV module. **That is not shown met;** this contract relies on the owner's instruction of 2026-12-04. Nothing here is heard yet. Technical qualification is not musical acceptance, and **inclusion in the instrument follows the owner's audition** (roadmap). Issue [#2](https://github.com/shortwavlabs/wildband/issues/2) stays open.

**The owner's decisions (2026-12-04, "KORUPT implementation decisions"):** the source audit and the as-written port are accepted as the development foundation; KD1 to KD4 are decided (§5), with requirements this contract did not have (§8). The audition prerequisite of VOICE-RESEARCH is acknowledged by the owner as not completed: the original's reference renders are preserved and offered in the coming audition.

**Where each figure comes from.** (E) an established WILDBAND gate reused; (I2) issue #2's port criteria; **(pilot)** this contract's own starting value, set once by an amendment after a pilot measurement of the port and **before any qualification run**, as ROOM's §5 did. After that, changing one needs the owner's approval.

## 1. Source audit

**Source:** `shortwavlabs/vcv-tapestry` (public) at `48517c80c8adfeb5c53b724c880807466ed10cc0`: `src/dsp/korupt-dsp.h` (472 lines, the DSP), `src/Korupt.cpp` (216, the VCV module), `src/tests/test_korupt.cpp` (326, its unit tests). **Authorship**, checked again on 2026-12-04 with `git log --format=%an`: the owner alone, on all three paths (seven commits, the last `b8ee095`, 2026-07-16). **Licence:** GPL-3.0-or-later (Tapestry's licence). Read in place; nothing in Tapestry changed.

**What it is.** Per channel:

- **Input stage** (`KoruptInputStage`): an 18 Hz coupling high-pass and a 5.2 kHz low-pass (bilinear one-poles); drive ×3.4; three "CMOS inverter" stages (`tanh` with bias and skew, each into an 18 kHz low-pass). It returns `audio` (the second inverter), `comparator` (the third) and `envelope` (a slew follower of the pre-filtered input).
- **Counters:** a 7-bit ripple counter (4024: the root's octave down) and a decade counter with a variable reset (4017: the feedback divider and the subharmonic divider).
- **Core** (`KoruptDSP`): a 4046-style loop. A phase-frequency detector sets UP on the root's edge and DOWN on the divided oscillator's edge. A charge pump drives a leaky capacitor, then a glide (or vibrato) node, then a square VCO from 18 Hz to min(9.8 kHz, 0.36 × the rate). The root's period is estimated from its edges. Tracking is a gate from an envelope of the core's input. Three voices (the input's square, the VCO, the divided subharmonic) are smoothed by 18.5 kHz one-poles and multiplied by tracking. They are mixed through an audio-taper law, then go through an asymmetric `tanh` clip, an 8.8 Hz DC block, two 8.2 kHz low-passes and LEVEL, and are clamped to ±1.35. LOCK is a confidence from the frequency error and the detector's activity; GLITCH is derived from it.
- **The module:** ±5 V in (÷5, clamped ±1.5); Rack's Schmitt trigger at −0.18/+0.18 on `comparator` gives the edges and the square; CV adds to the five continuous controls and the two programs; outputs ×5 V (the mix clamped ±10 V), LOCK ×10 V; polyphonic; three lights.

**What the port must replace (Rack SDK 2.6.6, read for its semantics; nothing copied):**

| Rack | Behaviour the as-written port must reproduce exactly |
|---|---|
| `dsp::RCFilter` | Bilinear one-pole, `c = 2 / (2π f/fs)`, `y = (x + x₁ − y₁(1 − c)) / (1 + c)`; low-pass `y`, high-pass `x − y` |
| `dsp::ExponentialFilter`, `dsp::ExponentialSlewLimiter` | Forward Euler, `y = out + (in − out) λ Δt` (rise or fall λ for the slew), and **when `y == out` the output is set to the input** |
| `dsp::SchmittTrigger` | Three states. The first crossing of a threshold sets the state **without an event**; after that, LOW→HIGH at `≥ high` is TRIGGERED, HIGH→LOW at `≤ low` |
| `math::clamp` (float, int) | `fmax(fmin(x, b), a)`: a NaN becomes the upper bound; ints by `max(min)` |

## 2. Findings (evidence: [korupt-original-probe.md](evidence/korupt-original-probe.md))

| # | Finding |
|---|---|
| F1 | **In glide, the default, the loop never moves** at RATE 0.35, 0.65 and 1, at 44.1, 48 and 96 kHz. The master oscillator sits at 754.3 Hz whatever the input; lock stays 0. Cause: the leak goes through Rack's `ExponentialFilter`, whose step is below float resolution near the capacitor's rest, so the filter snaps the capacitor back to 0.12 every sample. In vibrato the loop escapes at some settings and not others, **depending on the sample rate**. This settles, for these fixtures, what VOICE-RESEARCH left "not established" |
| F2 | **With only the snap removed, the loop moves but hunts.** Around a 220 Hz input the VCO swings over about two to five octaves; mean lock 0.07–0.29, highest 0.5. It never settles into a stable lock |
| F3 | **It sounds on silence.** Tracking reads the stage's `audio`, which rests at −0.277, so tracking is 1 and the output is −2.5 dBFS RMS. The stage's `envelope`, which the module never reads, is 0.000 on silence |
| F4 | **Every voice is a naive square** (the input's, the VCO's, the dividers'), only one-pole smoothed before a `tanh` clip. Its aliasing is part of the sound as written, and is not measured yet |
| F5 | **Upstream's tests** check tables, counters, finiteness, bounds and that voices sound. None requires lock to rise or silence to be silent |

## 3. What this branch builds

- **`src/Korupt.h`**, WILDBAND's own code (licence: §6, KD3). WILDBAND's own one-poles, Schmitt trigger and counters. The input stage, the core, and **`korupt::Channel`**: the module's path for one channel (clamp ±1.5, stage, trigger, core), with `prepare(rate)`, `reset()`, `process(x)` and the seven outputs (mixed, square, oscillator, subharmonic, lock, tracking, glitch). WILDBAND's ±1 is the module's ±5 V, so there is no gain change.
- **Its own DSP boundary** (roadmap, 2026-12-04): its own state, controls, processing and reset. No engine, interface or host code, so that P2 patches it without rewriting it. Mono; the module's polyphony and CV inputs are not ported (the patch field drives the controls).
  - **Added 2026-12-11 (A72, OD-1, OD-5):** the CV inputs are now built, in the engine and not in KORUPT's DSP: five for its knobs (L0) and two stepped for its programs. Its own boundary is unchanged. See [PORTS-AND-PARAMETERS.md](../PORTS-AND-PARAMETERS.md), KORUPT's ports.
- **Corrections,** each a separate switch. All off is **as written**, which is what KQ-01 compares sample for sample:

| | Correction | Why |
|---|---|---|
| C1 | The loop's leak applied without the snap | F1: as written, the loop is frozen in the default mode |
| C2 | The core's tracking from the stage's `envelope` (zero on silence) instead of the level of `audio` | F3: silence between stations is real in WILDBAND and must be silent |
| C3 | States below a flush level (pilot 1e-15) set to zero; PANIC and reset leave exact zeros | Silence reaches exact zero and the one-poles do not decay into denormals (as ROOM) |

- **No new loop filter is designed.** F2's hunting is reported, not repaired, unless the owner asks for it after hearing it (KD1).
- **The reference for KQ-01** is a test target built only when CMake is given both `TAPESTRY_DIR` and `RACK_SDK_DIR`, as the voice lab is. It compiles the original in place, in the same binary as the port and with the same flags (`-ffp-contract=off` on both: with `==` snaps and edge counters, one ulp diverges completely). No Tapestry or Rack file is in this repository, and the product never includes Rack (KQ-02).
- **Integration** (KD1, KD2, decided 2026-12-04): registered in §8 before it is built. **Band-limiting is not in this branch** unless KQ-10's figures justify it (KD4).

## 4. Requirements and tests (registered before the code)

| | Requirement and its test | Limit |
|---|---|---|
| KQ-01 | **The port is the original (I2).** Corrections off: every output of the channel, and the stage's `audio`, `comparator` and `envelope`, sample for sample, at 44.1, 48 and 96 kHz. Fixtures: silence then a sine (three levels, 55 to 1760 Hz); a sweep; seeded white noise; a square; a burst then silence; a reset in the middle; `prepare` called twice. Parameters: both modes × RATE {0, 0.35, 0.65, 1} × oscillator program {0, 4, 7} × its root {0, 1, 2} × subharmonic program {0, 2, 7} × its root {0, 1}, mixes and LEVEL at their defaults and ends, out-of-range and NaN values | **Bit-identical** (float `==`). No tolerance |
| KQ-02 | **No upstream Rack or Tapestry dependency in the product.** The product contains Tapestry-derived KORUPT code by design (`src/Korupt.h`, GPL-3.0-or-later, KD3). The test establishes that no product source includes a Rack or Tapestry header and no product target has their include directories or build inputs; it does **not** establish, and is not meant to establish, the absence of derived code (wording clarified by the owner, 2026-12-04) | None found |
| KQ-03 | **Upstream's own tests,** re-typed against the port, corrections off | All 11 pass |
| KQ-04 | **C1, red then green:** glide at 48 kHz, 220 Hz input. With C1 off the capacitor stays at 0.12. With C1 on it moves, and the VCO crosses the input's frequency | As stated |
| KQ-05 | **C2 and C3: silence is silent.** After PANIC or `reset()`, exact zero at once. After the input becomes exact zero, below −120 dBFS within 1 s and **exactly zero** within 10 s (pilot). *Amended 2026-12-04, before the pilot ran:* the two settling limits are the pilot's worst case × 1.5, rounded up to 0.1 s. They are a **regression bound**, not a perceptual criterion; the pilot also reports when the output falls below −60 dBFS, which is what says whether the tail is heard. **Pilot values (amendment, 2026-12-04, from the pilot, before the qualification run): below −120 dBFS within 3.7 s and exactly zero within 7.1 s** (worst 2.415 s and 4.681 s, × 1.5). Qualification on fixtures the pilot did not use: a 440 Hz and a 55 Hz sine at 0.8 and seeded noise at 0.5, each 1 s then 10 s of exact zero, at 44.1, 48 and 96 kHz, glide and vibrato, RATE 0.35 and 1 | As stated |
| KQ-06 | **Bounded and finite** for hostile input (±1e6, NaN, ±Inf, DC, full-scale noise) and controls (NaN, ±Inf, out of range), corrections off and on. *Amended 2026-12-04, before any run:* also **after** hostile input: a burst of it then ordinary input stays finite and bounded, and a burst then `reset()` equals a fresh channel | Every output finite; \|mixed\| ≤ 1.35; lock, tracking, glitch in [0, 1]; after the burst and `reset()`, bit-identical to fresh |
| KQ-07 | **Reset and rate:** `reset()` equals a new instance. `prepare` at another rate and back equals a fresh one. 44.1 to 192 kHz. *Wording clarified 2026-12-04, before any run:* a fresh channel is `prepare (rate)` then `reset()`. `prepare` sets coefficients and does not clear state; `reset()` clears it. So: a channel that has played, then `reset()`, equals fresh; a channel prepared at another rate, played, prepared back and `reset()`, equals fresh | Bit-identical; finite |
| KQ-08 | **Real time (E):** no allocation, lock or I/O in `process` (the allocation gate). Cost per sample at 44.1, 48 and 96 kHz | Gate: none. Cost reported; its limit comes with the place (KD2) |
| KQ-09 | **Lock, reported for the owner:** F1 and F2's table over the fixtures, both modes, the RATE grid and the programs, at 44.1, 48 and 96 kHz, as written and with C1. *Amended 2026-12-04, before any run:* also with all three corrections (what the candidate plays), and with the hunting, octave-jump and glitch measures defined in §8. If lock does not depend on the program, that is shown by a check and the rows are collapsed, not dropped | Reported, no threshold |
| KQ-10 | **Korupt's own aliasing, reported for KD4** (method amended 2026-12-04, before any run: the owner's KD4). Three figures, kept apart. **(a) Spectral aliasing:** with each voice's fundamental held fixed (a steady sine into the square voice; the loop as written in glide, whose VCO sits still, F1, for the oscillator and subharmonic voices), the energy at frequencies that are not harmonics of that fundamental, relative to the voice's energy, 20 Hz to 19.5 kHz, at 44.1, 48 and 96 kHz; and the same voice computed at 8× and decimated (band-limited), which shows what band-limiting would remove. **(b) The loop's own rate dependence:** with the loop moving (C1), its frequency and lock over time at the native rate and at 8×, compared as trajectories and statistics, not waveforms. **(c) The raw difference** between native and 8× outputs, reported, and **not attributed to aliasing**: it holds (b) as well as (a) | Reported, no threshold. Not RP-21 (that is KQ-11) |
| KQ-11 | **RP-21, Korupt alone (E):** the criterion and the amended method as registered (½ s of silence first, M1 to M4, both outputs where there are two, 20 Hz to 19.5 kHz). Korupt is fed RP-21's registered set (Rings' output as converted, and the same without alias and image), with the corrections the candidate will have | **−90 dB at default drive, −80 dB at the maximum reachable drive** (unchanged). The drives are registered before any run |
| KQ-12 | **RP-21, connected:** in the place KD2 chooses, the same criterion and method | As KQ-11 |

**Stated before any RP-21 run.** RP-21's product is the difference between two runs of the same processor. Korupt is driven by edges: an input difference smaller than one sample's timing can move an edge, and with it a whole square. So Korupt may fail RP-21 through that timing sensitivity, however little alias the input carries. If it fails, it is reported as failing. The thresholds do not change. A deferral or a design change is the owner's decision. *(Corrected for KQ-12, 2026-12-04, before any RP-21 run: in KD2's place the converters' products enter after KORUPT, so KORUPT cannot amplify them there; see §7, "RP-21 with KORUPT". The statement stands for KQ-11.)*

## 5. Decisions (asked 2026-12-04; decided by the owner the same day)

Each decision matches the recommendation it was asked with. What each one requires is in §8.

| | Question | The owner's decision |
|---|---|---|
| KD1 | What the audition plays: as written, C1 to C3, or both | **Both, for comparison; the corrected version by default** whenever KORUPT is on. C1 to C3 each independent; the as-written implementation kept as the reference. The original sounds on silence (F3), so it is **not an unrestricted production mode**: a controlled audition comparison, with output protection and the instrument's PANIC. Keeping both as permanent user-facing modes is **not** decided: that follows listening |
| KD2 | Its place for the audition | **Temporary:** RADIO or the selected excitation → KORUPT → RINGS → ROOM → output, **bypassed by default**, the bypass sample-identical to the accepted instrument once settled. KORUPT's direct output can be heard without Rings or ROOM. Not the final architecture: P2 places it as an independent module |
| KD3 | The port's licence | **GPL-3.0-or-later**, as documented; attribution, provenance and notices kept; KQ-02's wording clarified (§4); the open licensing items stay for release qualification |
| KD4 | Korupt's own aliasing | **Measure first** (KQ-10, amended); preserve the original waveform for comparison; separate spectral aliasing from the loop's rate-dependent edge timing and state; band-limit only if justified, lightweight, keeping the CMOS character, within the real-time budget. RP-21's thresholds are not weakened and failures are not reclassified as character; KQ-10 and RP-21 stay distinct |

## 6. Order of work, and licence

1. KQ-02, KQ-03 and KQ-01 with the as-written port. Then C1 to C3 with KQ-04 and KQ-05. Then KQ-06 to KQ-10. Pilot values set by an amendment here before any qualification run.
2. After KD1 and KD2: an amendment for the integration (controls appended after every existing host parameter, state, interface), KQ-11 and KQ-12, and one sealed candidate for the owner's dedicated audition. Nothing is installed.
3. **Licence:** the port's files carry `SPDX-License-Identifier: GPL-3.0-or-later` and a notice naming their origin. They are combined with WILDBAND's AGPL-3.0 code under GPLv3 §13 ([LICENSING.md](../LICENSING.md), which gets Korupt's provenance and modifications when the code lands). The Rack types are replaced, not copied. LICENSING.md's open question, whether reimplementing them leaves any Rack-licence question, stays open.

## 7. Results: the as-written port (2026-12-04)

Evidence: [korupt-port-kq01-03.txt](evidence/korupt-port-kq01-03.txt), at `4322992`. `src/Korupt.h`, before the corrections (below). **The product computes what KQ-01 tests:** a digest of every output of `korupt::Channel` is the same under `-O2`, `-O3`, `-O3 -march=armv8.4-a` and `-ffp-contract=off`, and differs without the file's pragma (same evidence; `-ffp-contract=fast` and `-ffast-math` would override it, and are not used).

| | Result |
|---|---|
| KQ-01 | **Pass.** 2160 runs (the grid of 432 settings on the burst, and 8 fixtures × 9 settings × 4 ways of starting: fresh, reset first, prepare twice, reset in the middle), 135.4 million samples at 44.1, 48 and 96 kHz: every output and the stage's three bit-identical. **Negative control:** the same test built with the compiler's default contraction fails in all 2160 runs from sample 2 (one ulp in the comparator), which is why the port turns contraction off itself. The original as VCV builds it (`-O3 -funsafe-math-optimizations`) is therefore not bit for bit what is compared; F1 holds there too (evidence of §2) |
| KQ-02 | **Pass.** Negative control: a planted Tapestry include in `src/` and a Rack include directory on the product target are both reported |
| KQ-03 | **Pass:** upstream's 11 tests, 65 checks |

The project's whole suite after the build change: 9 of 9 pass (same evidence).

**Added to KQ-01 since** (below): a fixture with a gap of more than two seconds.

**Known before C2 is built** (arithmetic from the source's constants, to be measured by the pilot): with C2, tracking follows two envelopes in series (falls of 0.13 s, then 0.16 s) and opens fully above about 0.012. So after a loud input stops it stays at 1 for up to about a second, and an input peaking below about −43 dBFS fades instead of playing at full level. KQ-05's "−120 dBFS within 1 s" is a pilot value: it is set by the pilot amendment before any qualification run, and is not met by adding a harder gate. Both figures go to the owner with KD1.

### The corrections (2026-12-04)

Evidence: [korupt-corrections-kq04-05.txt](evidence/korupt-corrections-kq04-05.txt). `korupt::Corrections`, three switches on the channel, all off by default (the original). Each test was run first against the switches with no behaviour behind them, and failed (9 of 79 checks), then passed once built.

| | Result |
|---|---|
| KQ-04 | **Pass.** Glide, RATE 0.35, 48 kHz, 220 Hz: as written the capacitor is 0.120000 and the VCO 754.3 Hz throughout. **C1 alone:** the capacitor moves over 0.000 to 0.090, the VCO over 57 to 435 Hz: it crosses the input's frequency, hunting around it (F2) |
| KQ-05, at once | **Pass** at 44.1, 48 and 96 kHz. With C2 and C3, `reset()` (what PANIC does to it) then silence: every output exactly zero from the first sample, whether or not it had played. Control: as written, the same sounds (F3) |
| KQ-05, settling | **Measured; its limits are pilot values (§8).** A second of 220 Hz at 0.8, then exact silence, 48 kHz: below −120 dBFS after **2.395 s**, exactly zero after **4.490 s** (registered provisional values: 1 s and 10 s). Without C3: still not exactly zero after 12 s, which is what C3 is for. The 1 s is not met by the natural decay, as §7 expected from the source's constants; it is not met by adding a gate either: the pilot sets it |
| KQ-01 again | **Pass, corrections built and off:** 2268 runs, 159.1 million samples, bit-identical. The new fixture (0.5 s of 220 Hz, 2.5 s of silence, 0.5 s of 330 Hz) holds 2.486 s between two rising edges at each rate, so the root estimate's guard on long gaps is exercised |

The whole suite: 9 of 9 pass.

### The pilot, KQ-06 to KQ-10 (2026-12-04)

Evidence: [korupt-pilot-reports.md](evidence/korupt-pilot-reports.md) (`wildband_korupt_report`, every table in full) and `wildband_korupt_tests` (KQ-06 to KQ-08). Methods as registered in §8 (`d1840d2`) before any of this ran.

| | Result |
|---|---|
| Pilot: opening | With C1 to C3, tracking opens fully (plateau 1.00) for a sine at −40 dBFS and above. At −50 dBFS it reaches 0.46 (the output at −9.0 dBFS RMS), at −60 dBFS 0.14 (−18.9 dBFS): quiet input fades rather than gating. Rise: 1 to 11 ms. As written, tracking is 1 whatever the input, and the output plays at −2.5 dBFS on silence (F3) |
| Pilot: the tail | After the input stops, tracking holds 0.05 s (−60 dBFS input) to 0.81 s (the speech-like fixture); the output stays above −60 dBFS for 0.69 to 1.46 s, which is **an audible tail of up to about 1.5 s** after loud input. Gaps up to about 0.77 s (speech pauses included) are bridged: tracking does not fall within them. Longer gaps fall to silence and return within 1 ms of the input |
| KQ-05's worst case | 144 runs (three rates, both modes, four RATE values, a sine and a tone, three levels): below −60 dBFS (mixed) within 1.518 s, below −120 dBFS within 2.415 s, exactly zero within 4.681 s, all from the loudest level (−2 dBFS); settling grows with the level that stopped (−24 dBFS: 2.148 s and 4.294 s). Hence the amended limits in §4: **3.7 s and 7.1 s** |
| KQ-05, qualified | **Pass**, 36 of 36 on the held-out fixtures (440 and 55 Hz sines at 0.8, noise at 0.5; three rates, both modes, RATE 0.35 and 1): worst below −120 dBFS 2.442 s, exactly zero 4.654 s, within 3.7 s and 7.1 s. Evidence: [korupt-tests-kq03-08.txt](evidence/korupt-tests-kq03-08.txt) |
| Matched level (KD1) | Tracking fully open in both versions on all 14 fixtures. Trim for the original **+0.06 dB** (median), spread 0.20 dB (−0.02 to +0.18): the versions are already level wherever tracking is open, and the trim is applied as measured. On silence and quiet input they cannot match (the original's −2.5 dBFS) |
| KQ-06 | **Pass.** 108 cases (9 hostile inputs × 6 sets of controls × 2 versions): bounded during, bounded on ordinary input after, and bit-identical to fresh after `reset()` |
| KQ-07 | **Pass.** Six rates from 44.1 to 192 kHz, both modes, both versions: played then `reset()`, and prepared at another rate, played, prepared back and `reset()`, both bit-identical to fresh. Control: not reset, it differs |
| KQ-08 | **Pass:** no allocation in `process()` or `reset()` (control: the hook sees an allocation). Cost: 44 ns per sample as written, **46 ns with C1 to C3**, at every rate (about 0.2 % of one core at 48 kHz) |
| KQ-09 | 648 rows (three rates, both modes, four RATE values, oscillator programs 0, 4 and 7, three fixtures, three versions). As written in glide the VCO never moves (F1, every row). With C1 (C1 to C3 identical here: the input plays) the loop **hunts**: over the last 2 s the VCO spans 0.02 to 6.9 octaves (median 1.9 in glide, 1.5 in vibrato), mean lock 0.04 to 0.94 (median 0.28 glide, 0.36 vibrato), highest 0.99; octave jumps 0 per second in most settings and up to 93 to 97 in the worst; glitches 0 to 13.5 per second. The program changes lock in every setting (0 of 216 identical), so no rows are collapsed |
| KQ-10 (a) | The voices alias **like naive squares**: non-harmonic energy −26.9 dB (square), −21.4 dB (oscillator), −29.9 dB (subharmonic) at 44.1 kHz; −27.5, −22.0, −30.5 dB at 48 kHz; −33.2, −27.8, −36.5 dB at 96 kHz. A naive square at the same frequency: 1 to 2 dB worse. Computed at 8× and band-limited: about 17.6 dB lower, the same as a naive square at 8× through the same path, so 8× is itself not alias-free and **band-limiting would remove at least 17.6 dB**. Analyser floor −147 to −164 dB |
| KQ-10 (b) | **The hunting depends on the rate the loop runs at.** At 44.1, 48 and 96 kHz it is alike (VCO 5th to 95th percentile spanning 2.1 to 2.3 octaves, mean lock 0.12 to 0.13, 5 to 6 octave jumps per second); the one-sample control is the same. Computed at 8× the base rate, the loop nearly locks: 0.23 octave and mean lock 0.91 (from 44.1 kHz), 0.33 and 0.58 (from 48 kHz), 1.21 and 0.12 (from 96 kHz). So F2's hunting is in part the loop's discrete time at audio rates, and it is consistent across the rates the product runs at |
| KQ-10 (c) | Native against 8× (both band-limited): as written, −14 to −27 dB (mixed); corrected, −1.1 to −1.3 dB. The control (the same rate, the input one sample later) gives −23 to −29 dB as written and **−1.0 dB corrected**: the corrected loop is **chaotic**, a one-sample change in its input changes its output completely |

**What this means for the next steps.**
- **KD4 (band-limiting).** The figures justify it on spectral grounds: the voices alias as naive squares do. It changes the sound, and the owner asked to keep the CMOS character, so this candidate **does not band-limit**: the owner hears the voices as measured, and decides with these figures.
- **RP-21 (KQ-11, KQ-12)** compares the output with and without its input's alias and image. Because the corrected loop is chaotic, it may amplify that tiny input difference whatever the aliasing (KQ-10 (c)'s control). KQ-11 and KQ-12 run as registered, thresholds unchanged, and their results are reported as they come out, not reclassified.
- **The level that reaches KORUPT in the instrument** (§8, the pilot) is measured with the integration, where the insertion point exists.

### The integration, KR-01 to KR-12 (2026-12-04)

Evidence: [korupt-integration-kr.txt](evidence/korupt-integration-kr.txt) (built from the integration's tree, uncommitted at the time: `adb3d79a14-dirty`). KORUPT sits on the excitation after the cable into IN and before DISSOLVE, the reference chain and the resonator: the radio's control followers (LEVEL, HITS) are taken before it and do not change. ROOM is after the voice, as before. The corrected version plays unless ORIGINAL is on.

| | Result |
|---|---|
| KR-01 | **Pass.** Never turned on: KI-01's 102 renders identical to the engine before KORUPT, at 44.1, 48 and 96 kHz. Turned off: no longer running 890, 961 and 1921 samples after the off (limits 898, 976, 1936) |
| KR-02 | **Pass**, both versions, three rates: in DRY the output is LEVEL's gain on a reference channel fed (L + R) / 2, through the ceiling, `latency()` later; largest difference below 1e-6 (printed 0.000000) |
| KR-03 | **Pass**, three rates: largest step 1.00 × the sine's own (limit 1.1); exact silence while on; the sine's level back after off. *Correction to the registered wording, made before the test's first run:* LEVEL 0 is not silent (upstream keeps a gain of 0.02 there, −34 dB), so the test silences KORUPT with its three mixes at 0; the limit is unchanged |
| KR-04 | **Pass**, both versions, three rates: on, off and on again is bit-identical to a first turn-on; control: KORUPT left on is told apart |
| KR-05 | **Pass.** Engine: exact zero from the first sample after PANIC in both versions at three rates, the original turned back as `requestPanic()` does; control: the original kept through PANIC plays on silence (peak about 0.2). Plug-in (`wildband_panic_check KR-05`): LOCAL into IN, KORUPT on, either version, PANIC by the editor and by CC 120: every sample 0.0 for 1 s, ORIGINAL off afterwards, KORUPT still on |
| KR-06 | **Pass.** In process (`wildband_state_check`): 25 parameters, KORUPT's five after ROOM's nine with IDs `korupt.*`, hint 4, names `KORUPT LEVEL` … and upstream's defaults. Built bundles (`wildband_plugin_check`, 112 checks): the ten, MODEL and ROOM's nine where they were in both formats; KORUPT's five the 21st to the 25th, the VST3 as declared, the AU in JUCE's order, now frozen: LEVEL, RATE, SQUARE, SUB, OSC |
| KR-07 | **Pass**, both shells: a new instance, a version-3 state without KORUPT (restored into an instance with everything of KORUPT's moved), and each of the standalone's six older settings files (none, before Rings, R7, R8 twice, nonsense) open with KORUPT off at the defaults, every choice the first; on, the five and the five choices come back; nonsense (`1.0`, `2`, −3, 5, nan, inf, `8`, `-1`, `01`, `02`, `1x`, empty) reads as off, inside 0..1 and the first choice |
| KR-08 | **Pass**, both shells: no attribute or key names the original; a restore and a start turn it off, even when it was on in the instance restored into |
| KR-09 | **Pass**, both shells: KORUPT's RATE learnt on CC 50 is saved as `c50=korupt.rate` (never in format 1) and comes back; the standalone's `cckorupt.square`; CC 120 is never restored; the 27 targets of before keep their names and numbers |
| KR-10 | **Pass**: no allocation in the engine's processing with KORUPT on, off, in both versions, at three rates (the hook's control counts). The harness's first version counted its own buffers (30): measured again with only `process()` and `panic()` under the hook |
| KR-11 | **Figures.** The radio as KI-01 renders it (a stand-in: no broadcast is recorded here): −18.8 dBFS RMS, peak −7.8; LOCAL −23.3 RMS, peak −11.9: both above the pilot's opening level (−40 dBFS), and tracking is fully open 100 % of the time. KORUPT gives −0.7 and −1.0 dBFS RMS at its defaults. So the instrument, radio stand-in, default controls, ROOM off: ENGINE −25.7 dBFS RMS without KORUPT, **−17.0 with it** (+8.7 dB); DRY −24.9 and **−7.7** (+17.2 dB); peaks −9.5 and −4.9 dBFS, under the ceiling (−1.0) |
| KR-12 | **Pass**, by mouse on the sealed candidate (the end of this row). First built and partly checked: both shells have KORUPT's panel (ON, ORIGINAL, five knobs with their MIDI LEARN labels, five choices) between the buttons and ROOM; both windows grew from 788 to 838 points (the standalone's minimum from 748 to 798) and the patch bay gave up 50. `wildband_editor_check`: 980 × 838, 80 controls placed, none outside or overlapping, rendered. Its mouse-driven cases, KORUPT's among them, did not run: the screen was locked, so macOS delivered no mouse events, and the cases of before KORUPT failed the same way. To be repeated before the candidate is sealed. *Repeated on the sealed candidate instead, whose binaries are the ones played ([evidence](evidence/korupt-candidate-regression.txt)):* in two runs the mouse events stopped reaching the window, from RATE's drag on and then entirely, and the mouse cases there failed; their cause was not established (the state of the machine's display is the likely one, not proven). **A third run, with the display held awake (2026-12-05): 20 of 20 pass**, among them KORUPT ON and ORIGINAL by mouse, **RATE's knob by mouse (0.350 to 0.590)**, SUB ÷4 and PANIC. *(Corrected 2026-12-05: an earlier wording gave a cause and a timeline for the first two runs that were not established; removed.)* |

**What this means for the audition.** At its defaults KORUPT is far louder than the radio it replaces: about +9 dB at the output in ENGINE and +17 dB in DRY on the stand-in, and the resonator is driven about 18 dB harder. That is upstream's LEVEL (0.8 → gain 1.40) on a ±1 signal. The candidate keeps upstream's default; the owner judges whether a lower default LEVEL or a trim is wanted (not decided here). The original's matched trim (+0.06 dB) compares the two versions with each other, not KORUPT with the radio.

### RP-21 with KORUPT, KQ-11 and KQ-12: the run, registered (2026-12-04, before any product is measured)

**KQ-11 runs as registered.** Its input set is not amended. In P1, KORUPT is on the excitation (KD2), so nothing converted reaches it and no shell plays KQ-11's configuration; P2's patch field may put KORUPT after the resonator, and this is the line that covers it. A failure is reported as a failure, whatever the class; a deferral is the owner's decision.

**A correction to the expectation, written before the run.** The statement above ("Stated before any RP-21 run") and §7's note say that KORUPT's chaotic loop may amplify the input difference. That holds for **KQ-11**. For **KQ-12** it does not: RP-21's product is put in where Rings' output leaves its converter (the test tap in `RingsPath.h`), which is after KORUPT in KD2's place. KORUPT's input is the radio or LOCAL, the cable into IN and the tuner static, and the control voltages that reach the excitation come from the radio's followers and the room's inputs, none from the resonator. So in KQ-12 KORUPT cannot amplify the product: it changes what drives the resonator and everything after it. This premise is **checked in every case, not assumed**: Rings' own output must be identical, sample for sample, in each run and its reference.

**Drives.**
| | Default drive (limit −90 dB) | Maximum reachable drive (limit −80 dB) |
|---|---|---|
| KQ-11, KORUPT alone | Rings' output at half; KORUPT at its defaults (LEVEL 0.8, SQUARE 0.7, OSC 0.7, SUB 0.7, RATE 0.35; x1, every cycle, /2, the input, glide) | Rings' output normalised to −6 dBFS RMS (the most of the voice, as DISSOLVE's and ROOM's lines); KORUPT's five knobs at 1, its choices as at the default |
| KQ-12, connected | RP-21's default drive (each harness's), KORUPT at its defaults | RP-21's maximum (LEVEL 1.0, FEEDBACK 0.8 and up, every radio control cabled, as each harness has it), KORUPT's five knobs at 1 |

Both corrected (C1 to C3), as KORUPT plays when it is turned on. KQ-11 puts one KORUPT on each of Rings' two outputs (KORUPT has one input and one output). **The levels KORUPT brings** (RP-21's own surveys, `wildband_rings_tests --rp21-korupt-levels`, run before any product; dBFS RMS into the output clip at LEVEL 1.0, as RP-21's registered figures, which the survey with KORUPT off reproduces exactly):

| | KORUPT off (registered) | At its defaults | Knobs at 1 |
|---|---|---|---|
| DISSOLVE nowhere | −8.8 | −7.9 | −8.6 |
| Anywhere | 5.6 | 5.5 | **8.2** (DISSOLVE instead of the resonator) |
| A model switch while ringing | 6.2 | 5.7 | 6.9 |
| As played (hits, COUPLE, cables), the resonator in the path | 5.8 | 3.2 | 4.8 |
| As played, DISSOLVE alone | 11.7 | 13.4 | **16.4** |

So KORUPT raises two of RP-21's maximum reachable drives: the output clip's (6.2 → **8.2**) and the clip at DISSOLVE alone's level (11.7 → **16.4**). As played with the resonator in the path it stays under its figure (4.8 against 5.8). The registered isolated clip lines were qualified below the new figures, so **KQ-12 adds the registered isolated set at 8.2 and at 16.4 dBFS RMS into the clip** (the second, like the registered 11.7 line, is production in level and synthetic in signal: with DISSOLVE alone the resonator rests and nothing is converted). These are the highest figures over the two KORUPT settings surveyed, not over every setting (its programs and vibrato were not surveyed), and knobs at 1 is not the hottest everywhere (with DISSOLVE off, its defaults give 0.7 dB more).

**The voice into ROOM.** By the engine's code (MIX 1, DRY 0: the clip's input is 2 × LEVEL² times the voice ROOM takes; inferred from the code, not measured), the voice into ROOM is 6.0 dB under these figures: up to +0.2 dBFS RMS without KORUPT and +0.9 with it, the resonator in the path (+2.2 with DISSOLVE alone). ROOM alone (RQ-15) was qualified with the voice normalised to −6 dBFS RMS, below both. ROOM in the engine, at whatever the engine reaches, is in KQ-12's connected lines with ROOM on. ROOM alone is not run again at the higher figure here; that its line stands below what the engine reaches even without KORUPT is a finding for the owner, not a KORUPT result.

**The parts** (`wildband_rings_tests --rp21-korupt`, RP-21's amended method: ½ s of silence first; the settled, onset and output-onset windows; both channels; 20 Hz to 19.5 kHz):
- **The method:** M1 to M5 and M7 as `--rp21-method` runs them (the measuring code, unchanged); **M1 for KORUPT**: KORUPT alone twice at both drives, and the engine with KORUPT on (ROOM off and on) played twice, at the floor; **M4** (½ s and 1 s of silence) on KQ-11's worst case and on KQ-12's worst connected case (ROOM off and on).
- **KQ-11:** RP-21's registered isolated set (3 models; notes 41, 60, 72, 90; 64 settings; pink, sweep, impulses, broadcast-like), 44.1, 88.2, 96 and 192 kHz.
- **KQ-12**, with ROOM off, and with ROOM on (its default drive at the default; its longest decays below the stop at the maximum): connected as played, and as played with hits and cables, DISSOLVE off and half and half, 44.1, 48, 88.2, 96 and 192 kHz; the sustained runs as RQ-15's (half and half; 3 models; notes 41, 60, 78; 2 settings; pink, broadcast-like, tuner static; FEEDBACK 0.55 and 1.0; four rates; settled and what is carried on); and 30 s of input, after and half and half, FEEDBACK 1.0, four rates; the output clip alone at 8.2 and 16.4 dBFS RMS (above). The premise above, counted.
- **Not run:** the original version (KD1: an audition comparison only, never the default); ROOM holding (RQ-15's own); the sustained set's other places and FEEDBACK 0.8 and 0.9 (RQ-15's reduced set, as for ROOM).

**Thresholds unchanged.** The run is made from a committed, clean tree; its revision and the evidence ([korupt-rp21.txt](evidence/korupt-rp21.txt)) are recorded with the results. A pilot at 44.1 kHz only comes first, for the run's cost; its lines are not results.

### RP-21 with KORUPT, KQ-11 and KQ-12: the results (2026-12-04)

Evidence: [korupt-rp21.txt](evidence/korupt-rp21.txt), every line. Built from `d68decd`, a clean tree (no product or test code changed since the registration, `2e2041c`): `wildband_rings_tests --rp21-korupt`, 45 minutes elapsed, 12 hours of CPU; the pilot at 44.1 kHz before it, 11 minutes (not a result). Thresholds as registered. **382 checks, 28 fail.**

| Part | Lines | Fail | What fails, or the worst |
|---|---|---|---|
| The method, M1 to M5 and M7 (KORUPT off) | 13 | 1 | M4, connected at hold: −123.4 and −104.4 dB, the case and figures on record ([RP-21-INVESTIGATION.md](RP-21-INVESTIGATION.md), "M4"). Not KORUPT's |
| M1 for KORUPT | 4 | 0 | KORUPT alone twice, at both drives, and the engine with KORUPT's knobs at 1 played twice, ROOM off and on: the difference at the floor |
| **KQ-11**, KORUPT alone, fed Rings' converted output | 24, and M4 | **24** | **Every line** (below). M4 on its worst case passes (3.4 and 3.4 dB): the length of the silence does not change it |
| **KQ-12**, connected, ROOM off | 144, and the premise | 0 | Default drive −106.8 (limit −90); maximum −87.2 (limit −80; as played with hits and cables, DISSOLVE 4, silence first) |
| **KQ-12**, connected, ROOM on | 144, and the premise | 0 | Default −104.1; maximum −86.4 (as played, DISSOLVE 4, silence first) |
| KQ-12, the premise | 2 | 0 | Rings' own output identical in each run and its reference in **0 differing of 31,176 pairs** per ROOM setting: every connected, sustained and held case with a converter (44.1, 88.2, 96 and 192 kHz; at 48 kHz Rings runs at its own rate and nothing is put in) |
| **KQ-12**, the output clip alone at 8.2 dBFS RMS | 24 | 0 | −81.8 (onset, maximum drive, 44.1 kHz): 1.8 dB in hand |
| **KQ-12**, the output clip alone at 16.4 dBFS RMS | 24 | **2** | 44.1 kHz, maximum drive: **onset −77.5** (5 of 6144 cases) and **output onset −75.5** (4 of 6144); the other windows and rates pass (silence first −81.0) |
| M4 on KQ-12's worst connected case | 2 | **1** | The case (DISSOLVE 4, as played, 44.1 kHz, maximum drive) came from ROOM on: **ROOM on −86.4 and −87.7 dB** (both under the limit, but 1.3 dB apart; the criterion is within 1 dB, or both 30 under); the same case with ROOM off −98.9 and −98.9, pass |

KQ-12's lines in full: connected as played, and with hits and cables; DISSOLVE off and half and half; silence first, onset and output onset; five rates; both drives (240 lines over ROOM off and on, 0 fail). Sustained (settled and what is carried on, 32 lines) and held 30 s (16 lines): 0 fail, worst −87.4 (settled, maximum drive, ROOM on) and −108.1.

**KQ-11, every line, cases failing of 6144 (worst, dB):**

| Rate | Default drive (−90): silence first | onset | output onset | Maximum (−80): silence first | onset | output onset |
|---|---|---|---|---|---|---|
| 44.1 kHz | 8 (−0.3) | 3 (−48.5) | 5 (−17.4) | 11 (−0.0) | 2 (−35.8) | 3 (−36.1) |
| 88.2 kHz | 80 (+3.4) | 89 (−21.3) | 101 (+0.8) | 92 (+3.4) | 45 (−27.6) | 40 (+0.8) |
| 96 kHz | 78 (+2.7) | 89 (−41.5) | 125 (−4.4) | 115 (+3.3) | 55 (−13.9) | 49 (−0.9) |
| 192 kHz | 290 (+2.2) | 167 (−24.1) | 275 (−3.0) | 257 (+3.7) | 101 (+1.3) | 119 (+3.0) |

In the settled window 71 to 98 % of the cases are at the floor (KORUPT's two outputs the same to RP-21's floor), and the worst cases differ by about as much as the output itself (0 dB and above). That is what KQ-10 (c) measured of the corrected loop (a one-sample change in its input changes its output completely); that each failure begins with one edge moved by the input's difference is **inferred, not checked**. The failures grow with the rate (8 to 11 cases at 44.1 kHz, 40 to 290 at 88.2 to 192 kHz): **observed, not explained**.

**Beside the records without KORUPT** (context, not a control: they are other revisions, `9a1bb13` for RP-21's amended run and `302f7a7` for ROOM's, and KORUPT changes what drives the resonator, so the cases are not the same sounds): KQ-12's connected lines are within a few dB of the records, at worst 5.6 dB higher (hits and cables, DISSOLVE 4, maximum drive, ROOM off: −87.2 against −92.8), elsewhere lower. The two sustained lines that fail on record without KORUPT (ROOM off −74.6, in the registered set, which is larger than the one run here; ROOM on −75.1, in the same reduced set) pass with KORUPT on (−92.8 and −87.4): another excitation, **not an improvement**. KORUPT is off by default, and those failures stand. The output clip at DISSOLVE alone's level fails on record at 11.7 dBFS RMS without KORUPT, in the same two windows, by one case each (−79.9 and −79.3); with KORUPT it reaches 16.4 and fails by more. At KORUPT's defaults that level is 13.4 dBFS RMS, which was not run.

**What this means, for the owner.**
- **KQ-12, what the candidate plays (KORUPT before the resonator):** every connected, sustained and held line passes, ROOM off and on, and the premise holds in every case with a converter. **Three lines fail:** the output clip at 16.4 dBFS RMS in two onset windows (a level only DISSOLVE alone reaches, the line that already fails without KORUPT at 11.7), and M4's margin on the worst connected case with ROOM on.
- **KQ-11 (KORUPT after the resonator, which only P2 can patch; no shell plays it in P1) fails in every line**, as stated before any run. It is reported as failing; whether it is deferred to P2 or answered by a change in the design is the owner's decision.
- **ROOM off's own worst connected case (−87.2) has no M4 of its own:** the registered "M4 on KQ-12's worst connected case (ROOM off and on)" was built as one case, the worst over both, played with ROOM off and on.

## 8. What the owner's decisions require (registered 2026-12-04, before the code they govern)

**Character (owner).** KORUPT is an experimental CMOS/PLL-inspired processor, not a precision pitch detector or a guitar synthesizer. The PLL is **not** redesigned for stable pitch tracking. The corrected loop's hunting, unstable tracking, octave jumps and glitches may be musically desirable, particularly with complex radio material: they are **measured and documented** (KQ-09, and the pilot below), and the owner judges them. No abrupt noise gate is added to meet a provisional settling target: thresholds are set by the pilot amendment, before qualification. PANIC and reset still give immediate silence (KQ-05).

**The pilot (before any qualification run; its figures and the amendment they lead to are recorded here).** The corrected tracking envelope (C2) measured on: quiet signals (−60 to −20 dBFS), transients, speech, sustained notes, and gaps in the input (100 ms to 5 s). For each: tracking's rise and hold, the output's level, how long until silence after the input stops. The same fixtures as written, for comparison. **KQ-01 gains a fixture with a gap of more than two seconds** (§7), so the root estimate's guard on long gaps is exercised.

**The pilot and KQ-05 to KQ-10: method, registered 2026-12-04 before any of them ran.**
- **Fixtures.** Quiet: a 220 Hz sine at −60, −50, −40, −30 and −20 dBFS. Transients: decaying plucks (5 ms attack, 80 ms decay) every 0.5 s. Speech: a **synthetic** speech-like signal (a glottal pulse train at 110 to 140 Hz through three formant resonators, syllables at about 4 Hz, pauses of 0.2 to 0.6 s); real speech is the audition's (radio). Sustained: a harmonic tone (eight partials, 1/n) at −12 dBFS for 3 s. Gaps: a 220 Hz sine at −12 dBFS interrupted by exact silence for 0.1, 0.3, 1, 2 and 5 s. Each played as written and with C1 to C3, at 48 kHz; the settling grid also at 44.1 and 96 kHz, both modes, RATE {0, 0.35, 0.65, 1}.
- **Measured for each:** tracking's rise (input start to tracking ≥ 0.9 of its plateau) and hold (input stop to tracking < 0.1); the mixed output's RMS while the input plays; after the input stops, when every output falls for good below −60 dBFS, below −120 dBFS, and to exact zero.
- **The level that reaches KORUPT in the instrument:** the excitation's RMS at the insertion point (§8, the temporary place) for the radio as KI-01 renders it and for LOCAL, set against the level at which tracking opens fully.
- **KQ-05's worst case:** settling follows the slowest decay in `Korupt.h`, and its length grows with the log of the level that stopped, so it is measured at three input levels (−24, −12, −2 dBFS) over the grid above and bounded from the loudest.
- **Matched levels (KD1):** the trim for the original is measured only where tracking is fully open (≥ 0.99) in both versions for the whole window: sustained harmonic tones at −20 and −12 dBFS on 110, 220 and 440 Hz, and a dense chord (three tones, −12 dBFS). Per fixture, the ratio of the mixed outputs' RMS in dB, default controls, both modes; the trim is the median, and the spread (highest − lowest) is reported. If the spread exceeds 2 dB, it is reported rather than forced into one number. The original stays near −2.5 dBFS on quiet input and on silence (F3), where no trim can match the corrected version.
- **Hunting, octave jumps, glitch rate (KQ-09):** *hunting* is the span of the VCO's frequency over the last 2 s of a steady input, in octaves (log2 of highest over lowest), reported with mean and highest lock; an *octave jump* is the VCO's frequency changing by a factor of 1.9 or more within 10 ms, counted per second; the *glitch rate* is the GLITCH output's rises through 0.5, per second.
- **KQ-06's hostile controls and inputs** include a NaN burst; `clampf` (`fmax(fmin(x, hi), lo)`) maps a NaN input to the clamp's top, so the input clamp is a guard and is tested as one.
- **KQ-08:** the allocation gate as `RoomSectionTests` (macOS `malloc_logger`, on the processing thread); cost as nanoseconds per sample, best of five, at 44.1, 48 and 96 kHz, Release flags. Product targets are compiled without fast-math (JUCE's recommended configuration adds `-O3` only; `Korupt.h` sets `FP_CONTRACT OFF`), so a guard proven in the test target holds in the product.
- **KQ-10 (a):** the square voice driven by a sine at a coherent frequency (f0 = k·fs/N, k odd, N = 65536; rectangular window; harmonics fall on bins, everything else is not harmonic). The oscillator and subharmonic voices as written in glide (still, F1): a Kaiser window with sidelobes below −110 dB, bins within its main lobe of each harmonic of the voice's measured fundamental excluded. Controls: an additive band-limited square (the analyser's floor) and a naive square (aliasing that must be seen). **8×:** the same voice computed at 8× the rate, band-limited by an FFT brick wall at the base rate's 19.5 kHz and decimated; analysed away from the capture's ends, where the brick wall's wrap-around rings. Its floor (the band-limited square through the same path) is reported, and nothing below it is.
- **KQ-10 (b):** C1, glide, 220 Hz: VCO frequency and lock over time, native against 8×, compared as statistics (median, span, mean lock, octave-jump rate). **Control:** native against native with the input delayed by one sample, which shows how far the hunting loop diverges by itself; only differences beyond that spread are called rate dependence.
- **KQ-10 (c):** the RMS of native minus 8× (decimated), per voice, relative to the voice, as written and corrected. Reported; not attributed to aliasing.

**The original version in the instrument (KD1): a controlled comparison.**
- The corrected version is what KORUPT plays when it is turned on. The original is an audition choice, **not saved and not restored**: off at start-up, off after a state or settings restore, and turned back to the corrected version by PANIC. It is never a host parameter (not automatable).
- Both versions are heard at **matched levels** (the matching gain is measured by the pilot, stated here, and applied only to the original).
- Output protection: the instrument's output ceiling stays in the path. PANIC silences KORUPT at once, in either version.

**The temporary place (KD2).**
- Source (RADIO, or what the patch sends into the resonator) → KORUPT → the resonator (Rings) → ROOM → output. KORUPT processes the excitation where the instrument takes it: DISSOLVE, the reference chain and DRY all receive KORUPT's output while it is on.
- **Bypassed by default.** Off and settled, KORUPT does not run and the instrument computes exactly what it computed before KORUPT (bit-identical, as ROOM's RM-01). Turning it on or off fades over a short, fixed time (no click); once off, its state is cleared.
- **KORUPT's direct output**, without Rings or ROOM: the existing listening comparison's DRY, which plays the excitation (KORUPT's output while it is on) and which ROOM never processes. No new routing.
- **Stereo.** KORUPT is mono. Its input is the mean of the two channels, (L + R) / 2: the same sum the resonator already takes, so both channels count equally and neither is discarded. Its output goes to both channels. Content in opposite phase on the two channels cancels at its input, as it does at the resonator's. A dual-mono or stereo arrangement is P2's to choose.
- Not the final architecture. **P2 must support KORUPT as an independent module:** placement before or after other processors, parallel routing, direct mixer connections. The full P2 routing engine is not built now.

**P2 port inventory (KD2).** KORUPT's audio input, mixed output, square, oscillator and subharmonic voices, LOCK, TRACKING and GLITCH are registered, with their signal types, in [PORTS-AND-PARAMETERS.md](../PORTS-AND-PARAMETERS.md) ("Planned: KORUPT"). They are not patchable in this candidate.

**What integration must preserve (owner).** Existing host parameter IDs and their order (new parameters appended after every existing one, with a higher version hint); stable MIDI target serialization (saved by name); explicit migration defaults for anything saved before KORUPT (off); instrument-wide PANIC; independent module DSP boundaries (`korupt::Channel` stays free of engine, interface and host code); ROOM's accepted sound; every sealed candidate and rollback asset. The integration's own requirements and tests are registered in this section before they are built.

**The integration: requirements and tests (registered 2026-12-04, before the code).** Engine-level cases in `wildband_korupt_integration_tests`; parameters and state in `wildband_state_check` and `wildband_plugin_check`; settings in `wildband_settings_check`; PANIC in `wildband_panic_check`.

| | Requirement and its test | Limit |
|---|---|---|
| KR-01 | **Off is the engine before KORUPT.** Never turned on: KI-01's 102 digests. Turned on, then off: once the fade has ended KORUPT no longer runs and its state is cleared | KI-01 bit-identical; not running within 20 ms and one control interval |
| KR-02 | **The place.** KORUPT takes (L + R) / 2 of the excitation after the cable into IN and gives its mixed output to both channels; DISSOLVE, the reference and DRY receive it. In DRY, settled, the engine's output is LEVEL's gain on a reference `korupt::Channel` fed the same mono excitation, through the ceiling, delayed by the engine's latency | Within 1e-6 |
| KR-03 | **On and off fade over 20 ms.** KORUPT at its LEVEL 0 (silent) turned on and off while a sine plays in DRY: the output moves to silence and back with no step larger than 1.1 × the sine's own largest step | As stated |
| KR-04 | **Turned on again, it starts empty:** after on, off and on, the DRY output equals that of an engine where KORUPT is turned on at that moment for the first time | Bit-identical |
| KR-05 | **PANIC:** with KORUPT on in either version, the instrument's PANIC (sources held) gives exact silence at once; `requestPanic()` turns the original back to the corrected version before it raises the engine's flag. Control: the original on silence sounds (F3) | Exact zero; the original's flag off |
| KR-06 | **Host parameters:** every existing parameter keeps its ID, order, version hint and default (the AU order frozen as before); KORUPT's five continuous controls, `korupt.level`, `korupt.square`, `korupt.oscillator`, `korupt.subharmonic`, `korupt.rate`, are appended after ROOM's nine with version hint 4, at upstream's defaults (0.8, 0.7, 0.7, 0.7, 0.35) | As stated |
| KR-07 | **Saved choices:** on/off (`korupt`), the oscillator's program (×1 to ×8) and root (every input cycle, every 2nd, every 4th), the subharmonic's program (÷2 to ÷9) and source (the input, the oscillator), and the mode (glide, vibrato): in the plug-ins' state and the standalone's settings, by name, read strictly. Absent (saved before KORUPT): off, at upstream's defaults | Round trip; migration; an invalid value gives the default |
| KR-08 | **The original version is runtime only:** never a host parameter, never saved; off at start-up and after a state or settings restore; reverted by PANIC. The matched-level trim (+0.06 dB, §7) applies to it alone | As stated |
| KR-09 | **MIDI:** KORUPT's five knobs are MIDI LEARN targets after ROOM's, saved by name (`korupt.*` in the plug-ins' `midiTargets`; `cc` + the ID in the standalone's settings). Every existing target keeps its name and number | Round trip; nothing existing changes |
| KR-10 | **Real time:** no allocation in the engine's processing with KORUPT on, turned on and off, in either version | None |
| KR-11 | **The level that reaches KORUPT and leaves it,** for the radio as KI-01 renders it and for LOCAL, set against the pilot's opening level (−40 dBFS for a sine) | Reported |
| KR-12 | **The interface:** in the plug-ins' editor and the standalone's window, a KORUPT panel with ON, ORIGINAL (the audition comparison), the five knobs with their MIDI LEARN labels, and the five choices | Seen in both shells |

**The audition (owner).** One sealed, playable development candidate in standalone, AU and VST3, with: original against corrected at matched levels; radio speech and music driving KORUPT; LOCAL driving it; sustained tonal input and complex material; glide and vibrato; the three voices alone and mixed; KORUPT directly and through Rings; KORUPT with ROOM; RATE moved and unstable tracking. Its purpose is to decide whether KORUPT is musically inspiring, not whether the port is correct. Nothing is merged or installed without the owner's authorization.


## 9. After the candidate: the owner's instructions (2026-12-05), and what they require

**The instructions.**
- The owner auditions the sealed candidate (`auditions/p1-korupt`, `75ad26b`).
- **No change to KORUPT's sonic character until then:** not to `Korupt.h`, the defaults, the original's trim or band-limiting.
- PR #50 stays a draft: nothing merged, nothing installed.
- RP-21's failures and thresholds are kept as they are.

**Moved to P2, in the roadmap's P2 exit gate** ([roadmap](../ROADMAP.md), P2):
- **KQ-11** becomes an explicit qualification gate for flexible audio routing. Its 24 failing lines stay on record.
- **ROOM's input level** ("The voice into ROOM", §7) goes to P2's gain-staging review.

**Before integration** (before PR #50 can be proposed for merging; IG, the integration gate, not KI-01):

| | Requirement | State |
|---|---|---|
| IG-1 | **RATE by mouse** in the plug-in's editor, KORUPT on | **Passed:** KR-12's third run on the sealed candidate, RATE 0.350 to 0.590 ([evidence](evidence/korupt-candidate-regression.txt)) |
| IG-2 | **Rollback to `46a5101` with KORUPT on** (KR-13, below) | **Passed, both formats:** the VST3 18 of 18 in two runs (the second as amended), then the VST3 and the AU, 25 of 25 ([evidence](evidence/korupt-kr13-rollback.txt)) |
| IG-3 | **Standalone RECEIVE in the candidate:** every format needs an explicit RECEIVE before it connects to a stream, and LOCAL plays without it | See below |

**KR-13: the rollback target opens a project saved with KORUPT on** (registered 2026-12-05, before the code). In `wildband_plugin_check older=` (beside MC-04 and RM-16), the candidate's VST3 against `46a5101`'s VST3:
1. **The project.** The newer build's state with:
   - KORUPT on;
   - its five knobs away from their defaults (LEVEL 0.3, SQUARE 0.2, OSC 0.9, SUB 0.1, RATE 0.59);
   - its five choices away from theirs (OSC ×4, root every 4th cycle, SUB ÷7, source the oscillator, vibrato);
   - `midiTargets` `c20=tone c50=korupt.rate n70=next`;
   - changes the older build knows: TONE 0.8, MODEL 1, and SHAPE's cable at depth −0.4.

   **Positive control:** the newer build writes all of it back.
2. **The older build opens it and writes it back.** It keeps:
   - the patch with SHAPE's depth;
   - TONE 0.8 and MODEL 1;
   - its MIDI map in format 1, `c20=3 n70=11`, so CC 50 maps to nothing.

   It drops KORUPT: no `korupt` attribute and no `korupt.*` attribute in its state. **Built-in control:** every value it must keep is away from its default, so a state it ignored would fail.
3. **It plays:** after the restore, 2 s of processing at 48 kHz in blocks of 512. Every sample is finite and no peak is above the instrument's ceiling.

   *Amended 2026-12-05, after the first run and before the second.* The first run passed, but its output was silent (peak 0): with RECEIVE off and the radio in IN, nothing sounded, so the line showed only that the output was finite. The project now patches **LOCAL into IN** in place of the radio, which the older build must keep too. The line runs 3 s and also requires sound (peak above 10⁻³). Both runs are recorded.
4. **Rolled forward again:** the newer build opens the older build's re-saved state. It finds KORUPT off (the migration default, KR-07) and keeps TONE, MODEL and the patch. This is reported as what a rollback costs: **KORUPT's settings are lost** once the older build saves the project.

**KR-13's results (2026-12-05).** Both runs passed every line, 18 of 18, against the sealed candidate's own VST3 and `auditions/p1r-ui`'s. Each run also repeated MC-04, RQ-12 and RM-16.
- The first run's playing line was silent (see the amendment).
- In the second run, the older build kept the patch with LOCAL into IN and SHAPE's depth, TONE, MODEL and its format 1 map (CC 50 mapped to nothing). It dropped KORUPT and played LOCAL (peak 0.19, below the ceiling of 0.89).
- Rolled forward, the newer build found KORUPT off at its defaults (LEVEL 0.8). **What a rollback costs:** a project saved again by `46a5101` loses KORUPT's settings. Nothing else in it changes.
- **The AU (third run, as extended):** the same, every line, 25 of 25 with the VST3's repeated. The AU's restore is now checked, not inferred.

The AU is not restored here: RQ-12 already checks its parameter order against `46a5101`. That the AU restores state as the VST3 does is **inferred** (the same plug-in code under JUCE's two wrappers), not checked.

*Extended 2026-12-05, after the VST3 runs and before any AU run.* The rollback steps reinstall the AU too, and Logic loads only the AU, so the VST3 alone does not close IG-2. KR-13 now runs steps 1 to 4 on the AU as well: the candidate's AU against `46a5101`'s (`au=`, `olderau=`), through the AU's own state (its class info, `jucePluginState`). A host has one component code for both builds, but the check registers them under two. So the plug-in's state passes from one AU to the other inside the receiving AU's own class info, which is what a host would hand it. The VST3 path is unchanged, and the hosted state passes as it is.

**IG-3, standalone RECEIVE.**
- It is not new work. It was built on this branch in `db4cef6` and `dc8fab5` (SR-01 to SR-10, [STANDALONE-RECEIVE.md](STANDALONE-RECEIVE.md)). Both are in the sealed candidate (ancestors of `75ad26b`).
- On the candidate, `wildband_settings_check` passed 89 of 89, including every SRT line: SRT-01 to SRT-08, each with its positive control.
- The plug-ins' RECEIVE ([PLUGIN-RECEIVE.md](PLUGIN-RECEIVE.md)) passed in `wildband_receive_check` (41 of 41) and in the panic checks (197 and 60).
- SR-10's hint is in the code (`Main.cpp`), with no automated check; the owner sees it in K2.
- **For the owner to judge:** `--receive` on the standalone's command line turns RECEIVE on at start-up. It is a test aid for the measuring harnesses: an explicit grant by whoever launches the app, never a setting.
- It goes into integration with this branch.

**The level-matched comparison of ORIGINAL and corrected (registered 2026-12-05, before any render).**
- **Purpose.** The instrument's trim (+0.06 dB) matches the two versions only where tracking is fully open. The original also sounds on silence, and the corrected version fades. So on material with gaps the live ON/ORIGINAL toggle may differ in loudness. This comparison removes that difference.
- **What renders it.** `wildband_voice_lab <folder> korupt-ab`, a mode of its own in the research lab. It renders the instrument (`Engine`) as the candidate plays it:
  - the integration tests' played defaults (`played()`), KORUPT at its defaults, ROOM off, 256-sample blocks;
  - the original with its trim, as `koruptOriginal` applies it;
  - the source entering where the radio does, both channels, LOCAL silent.
- **Two modes, K9's pair:** DRY (KORUPT alone) and ENGINE (KORUPT into the resonator). ROOM, which follows either version the same way, is not rendered.
- **Sources** (12 s, 48 kHz):
  - the lab's speech-like, music, percussion and static fixtures (synthetic);
  - the radio's stand-in as KI-01 renders it;
  - LOCAL's generator (as KR-11), entering at the radio's input rather than patched.
- **The silence fixture** is measured and reported, never matched and never written: the corrected version is silent on it.
- **The meter.** ITU-R BS.1770-4 integrated loudness:
  - the standard's tabulated 48 kHz K-weighting;
  - 400 ms blocks with 75 % overlap;
  - an absolute gate at −70 LKFS and a relative gate at −10 LU;
  - left and right weighted 1.
- **The meter's own check, before any figure is used.** A 997 Hz sine at full scale in one channel reads −3.01 LKFS. One at −23 dBFS in both channels reads −23.0, and still −23.0 with 10 s of silence appended (the gate). Each within 0.05 LU.

  *Corrected 2026-12-05, in a scratch run before any render was kept.* The third expectation was wrong: the meter read −23.066. With overlapping blocks, the three 400 ms blocks across the tone's end hold ¾, ½ and ¼ of it, and they pass both gates. By the standard's arithmetic that gives −23 + 10·log10(98.5/100) = −23.07; without the gate it would be −26.0. The check now expects −23.07 (within 0.05 LU), which still tells a gated meter from an ungated one.
- **Matching, one decision per pair.** For each source and mode, both versions are brought to one target, −23 LUFS integrated over the whole programme. If either one's sample peak would rise above −1 dBFS, the pair's target is lowered for both by the same amount. Nothing is clipped or limited.
- **The written files are read back and measured again.** Each must be within 0.1 LU of the pair's target, and the pair within 0.1 LU of each other.
- **Reported, per pair:**
  - each version's loudness as the instrument plays it;
  - **the difference, original minus corrected**: what the live toggle carries on that material;
  - the same difference over only the blocks where the input is active (its own 400 ms block above −50 dBFS mean square);
  - each raw render's sample peak against the engine's ceiling, and the gains applied.

  A pair whose two differences disagree by more than 0.5 LU is named. So is a pair in which either render reaches the ceiling, since output gain cannot undo a shaped peak.
- **Where it goes.** A new folder, `auditions/p1-korupt-ab/`: the files, the lab's report, a README and its own SHA256SUMS.
  - The sealed candidate is not touched, and its SHA256SUMS is verified afterwards.
  - Rendered from a committed, clean tree whose `src/` is the candidate's (`git diff 75ad26b -- src` empty). It is the same source as the candidate, not its binaries.
  - `kKoruptOriginalTrim` is not changed.

**The comparison's results (2026-12-05).** Evidence: [korupt-ab-loudness.txt](evidence/korupt-ab-loudness.txt). Folder: `auditions/p1-korupt-ab`, with its README and SHA256SUMS.
- **The meter** passed its check: −3.010, −23.000 and −23.066 LKFS.
- **Every pair matched.** All 12 written pairs (6 sources, DRY and ENGINE) were within 0.1 LU on read-back (−23.00 each), with no peak lowering their target. No pair was named: the input-active differences agree with the whole-programme ones within 0.2 LU, and every peak is at least 3.8 dB below the ceiling. **That agreement is no evidence, though.** At 400 ms these fixtures are active nearly everywhere (percussion's hat every 0.27 s leaves no block inactive), so the mask excluded few blocks or none. The count was not taken.
- **At matched loudness, the original's peaks on percussion are lower:** 3.0 dB below the corrected version's in DRY and 2.4 dB in ENGINE (raw peak plus gain, from the report). Its energy lies more between the hits, so at equal integrated loudness the corrected version's hits stand out more. Listen to that pair with this in mind. In every other pair the two peaks are within 1 dB.
- **What the live toggle carries** (original minus corrected, as the instrument plays them; DRY, ENGINE, in LU):

  | source | DRY | ENGINE |
  |---|---|---|
  | percussion | **+3.1** | **+2.5** |
  | speech-like | +0.8 | +0.8 |
  | LOCAL's generator | +0.8 | +0.6 |
  | radio stand-in | +0.3 | +0.3 |
  | music | +0.2 | +0.2 |
  | static | −0.4 | −0.4 |

- **On silence**, the corrected version is silent. The original plays at −5.9 LUFS in DRY and −14.9 in ENGINE (F3). Silence is not matched and has no file.
- **The +0.06 dB trim was measured on sustained tones.** On this material it leaves differences from −0.4 to +3.1 LU: up to 3 dB on percussion and about 1 dB on speech and LOCAL, with ORIGINAL the louder. *Inferred, not measured:* the larger differences come from the original sounding through gaps and decays where the corrected version fades. That fits its lower peaks on percussion at matched loudness, but static, a sustained source, reads −0.4. The trim is not changed (no sonic change before the audition). The guide's addendum tells the owner.
- **Not covered:** ROOM on, other KORUPT settings and real broadcasts. All sources are synthetic, and LOCAL's generator enters at the radio's input.

## 10. The owner's audition verdict (2026-12-05), and the refinement it asks for (registered before the code and before any measurement)

**The verdict.** The owner auditioned the sealed candidate. KORUPT is musically useful, and its **permanent inclusion in WILDBAND is approved**, subject to the refinement below. It is a focused refinement, not a redesign. Once the sub-oscillator refinement is accepted, the work proceeds toward LOOP.
- PR #50 stays a draft. Nothing is merged or installed without the owner's authorization.
- The sealed candidate (`auditions/p1-korupt`, `75ad26b`) is **the accepted musical baseline**. It is not modified.
- RP-21's thresholds and every failure on record are kept.

### VINTAGE (supersedes KD1's "not decided" on keeping both versions)

| | Requirement | Test |
|---|---|---|
| KV-1 | **ORIGINAL is relabelled VINTAGE**, permanently, on KORUPT's panel, which the standalone, the AU and the VST3 share. Its tooltip says what it is. The corrected version stays the default: it is what ON plays | Red first: `wildband_settings_check` (the standalone's panel) and `wildband_editor_check` (the plug-ins' editor, `Plugin.cpp`) require the button's text to be VINTAGE |
| KV-2 | **Nothing else changes with it:** the as-written implementation and its sample equivalence (KQ-01); `kKoruptOriginalTrim`; the safeguards (never saved, off at every start, turned off by PANIC: KR-08 and the panic checks); parameter IDs, order and state; any other DSP | KQ-01 at the reference build, and the regression set of the refinement candidate (below) |

**For the owner:** because VINTAGE stays unsaved and off at every start (the instruction keeps state compatibility and the safeguards), a project reopens with the corrected version even if VINTAGE was on. Saving it would be a state change, for the owner to decide.

### KS: the sub-oscillator investigation

**The owner's observation.** The sub-oscillator was barely audible with the resonator active. With DISSOLVE "instead of the resonator" it was audible, but it still did not sound like the original VCV Rack module.

**The question.** Where does the difference come from: the oscillator (the divided voice), its tracking envelope, the integration's gain structure, or what follows it (Rings, DISSOLVE, ROOM)? **Nothing is boosted to compensate for an unidentified problem.**

**What the code already says (read, not measured).** The subharmonic voice is the 4017's *decoded* output: high for one source cycle in N. So it is a square only at ÷2; at ÷3 to ÷9 it is a narrow pulse of duty 1/N with a DC offset. That offset enters the mix's shared asymmetric clip before the DC block. The VCV module has a SUBHARMONIC jack: the voice × 5 V, without the mix's clip, DC block, low-passes and LEVEL. The instrument plays only the mix. Each of these is checked below, not assumed.

**Implementations,** each given the same input, rate and settings:

- **R1, the VCV module as installed.** Tapestry 2.2.0's `plugin.dylib`, the binary that VCV Rack 2 Pro 2.6.6 loads (SHA-256 `63ac67fc66e1bd6cc128a8732f32ab77397f0cc745df677dc93412dab3bd2828`). Its source revision and compiler are not recorded. Its Korupt files last changed on 2026-07-16; Tapestry's `48517c8` is of 2026-08-07, the binary's date.
  - **The host:** [research/KoruptRackHost.cpp](../../research/KoruptRackHost.cpp) drives it headlessly through the Rack SDK 2.6.6 library, as Rack's engine does. A context with an engine at the case's rate; the module made by the plug-in's own model (its constructor, then `onReset`; and also without `onReset`, as Rack adds a module); the input in volts (sample × 5 V) on one channel; `process` once per sample.
  - Parameters, inputs and outputs are found by their names, not by index.
  - Outputs: AUDIO, and the SUBHARMONIC, SQUARE and OSCILLATOR jacks, in volts.
- **R2, `48517c8` as VCV builds it.** Tapestry's own Makefile with the Rack SDK's flags (`compile.mk` and `plugin.mk`, arm64: `-O3 -funsafe-math-optimizations -fno-omit-frame-pointer -march=armv8-a+fp+simd -fPIC`, C++11), with today's Apple clang. Built out of tree in a scratch folder (nothing is written into Tapestry) and driven by the same host.
- **R3, the same build with KQ-01's flags** (`-O2 -fno-unsafe-math-optimizations -ffp-contract=off` appended). **This is the harness's control.** With `onReset`, R3 must equal the port as written (P-V) sample for sample, in every case. Otherwise the harness is wrong, and nothing it measures is used.
- **P-V and P-C, the port** (`src/Korupt.h`), as written (VINTAGE) and corrected (C1 to C3). `prepare` then `reset`; volts computed as the module computes them (each voice × 5 V; the mix × 5 V, clamped to ±10 V).
- **W, the instrument** (`Engine`, KORUPT on), VINTAGE with its trim and corrected, stage by stage (below).

**R1 against R2 is not required to be bit-identical,** since the compiler of August is not known. Agreement is judged on the measures, and any difference is reported as found.

**Cases** (48 kHz, the audition's rate; R1 against P-V also at 44.1 kHz):
- **Steady inputs,** 1.5 s, measured over the last 1.0 s: a 110 Hz sine and a 110 Hz sawtooth (naive) at the module's ±5 V (1.0), and a 220 Hz sine at 0.1 (−20 dBFS peak).
- **Settings:** SUB alone (SQUARE 0, OSC 0, SUB 0.7) and the defaults; SUB ÷2 to ÷9; SUB SOURCE the input and the oscillator; GLIDE and VIBRATO. Otherwise the defaults: RATE 0.35, LEVEL 0.8, OSC ×1, its root every cycle.
- **Programme material,** 6 s: the A/B's six sources (speech-like, music, percussion, static, the radio's stand-in, LOCAL's generator), SUB alone, ÷2, the input, both modes.
- **A second pass at native levels:** Rack at ±5 V; the instrument at what reaches KORUPT from the radio's stand-in and LOCAL, measured at KORUPT's input.

**Measures:**
- **The isolated voice** (the SUBHARMONIC jack; the port's `subharmonic` × 5 V):
  - its fundamental (the median period between rising zero crossings) and the division ratio (the input's frequency, or the oscillator's, over it);
  - duty (the fraction of time above zero);
  - harmonics 2 to 9 against the fundamental (a DFT over a whole number of periods), DC, RMS and peak;
  - tracking, as the voice's envelope: RMS in 50 ms windows over time.
- **The mix** (AUDIO; the port's `mixed`): RMS, peak, and the level at the sub's fundamental against the mix's RMS (the sub's share), with SUB alone and at the defaults.
- **The stages, in the instrument** (W): DRY, then ENGINE, DISSOLVE instead of the resonator, and ROOM on. At each tap, RMS and the levels at the sub's fundamental and at the input's:
  - KORUPT's input;
  - KORUPT's output, after the trim and the fade;
  - the resonator's output and DISSOLVE's;
  - the instrument's output, after LEVEL and the ceiling.

  Rings' gain at f/N against its gain at f, at the played defaults, for each of its three models.
- **As each would be heard.** Rack's audio interface plays 10 V as full scale; the instrument plays its output as it is. Both are reported in dBFS as heard.

**Reading the result.** Stage by stage, with identical input, the first stage where the instrument departs from R1 names the origin. They agree when the divisors are the same, duty is within 1 point, and RMS and harmonic levels are within 0.5 dB. The two passes are then compared: if identical input agrees and native levels do not, the origin is the gain structure.

**What follows from it** (decided now, before the figures):
- **Inside KORUPT** (the voice or its tracking differ from R1): a correction is a new switch in `korupt::Corrections`, off in VINTAGE so that KQ-01 stays bit-identical. It is registered with its test before its code, then qualified, keeping the character of both accepted algorithms.
- **Outside KORUPT** (the mix path, the gain structure, Rings, DISSOLVE or ROOM): no compensation inside KORUPT, which would be the boost the owner ruled out, and no change to the other processors on this authority. It is reported with a proposal for the owner. P2's independent outputs (KP-1) are where a raw voice is reached.
- **No difference found:** reported, and nothing changes.

**Resource estimate and stop.**
- The host and the two out-of-tree builds of Tapestry go in the session's scratch (under 100 MB), seconds to minutes each.
- The voice files go there too (about 0.5 GB at most) and are deleted after the analysis, which keeps the figures. The evidence is text in `docs/p1/evidence/`.
- Nothing is installed. VCV Rack is not launched. Tapestry and the installed plug-in are only read.
- **Stop:** if the installed binary cannot be driven headlessly after two attempts, R1 is reported as not measured and R2 stands in for it, named as such.

### KS: the results (2026-12-05)

Evidence: [korupt-sub-investigation.txt](evidence/korupt-sub-investigation.txt), with the commands and every figure.

- **The harness holds.** R3 equals the port as written in every output of all 268 cases, bit for bit.
- **The installed module is Tapestry `48517c8` built with VCV's production flags.** R1 equals R2 bit for bit in all 268 cases.
  - Against the port, the production flags change float bits: every output at 48 kHz, AUDIO at 44.1 kHz.
  - Each difference is below one half-precision step, except at a few of the oscillator's edges in VIBRATO: 3 samples in 4 s, which reach the mix at −53 to −63 dB re the signal.
- **The oscillator is not the origin.** The subharmonic voice is the module's in every measure and case: ratio, frequency, duty, DC, RMS, peak and harmonics 2 to 9.
  - It is a square at ÷2, and a pulse of duty 1/N with a DC offset at ÷3 to ÷9.
  - Its level depends neither on N nor on the input's level.
- **The tracking envelope is not the origin.** It holds the voice at full level on every programme fixture. VINTAGE does this as the module does. Corrected's C2 lets the voice fall on speech in 4 % of windows.
- **KORUPT's output in the instrument is Rack's AUDIO** (within 0.06 dB). Heard in DRY at LEVEL 0.5, which is Rack's scale, it is within 0.5 dB; that difference is the ceiling's soft clip.
- **The instrument departs where KORUPT meets the resonator.**
  - At MIX 0.7, KORUPT is heard through DRY's 0.3 share only: all of KORUPT, the sub included, 10.4 dB below DRY.
  - The resonator is fed 16 to 24 dB above the radio it is staged for, and it limits. A 55 Hz square comes out at nearly the same level whether it goes in at the radio's level or at KORUPT's. The resonator passes the sub's fundamental 18 to 48 dB down, and its own answer is 12 to 15 dB below DRY's share. With the radio alone, it answers at or above the radio's share.
  - **Instead of the resonator**, KORUPT is heard through DISSOLVE's grains (×1.39) beside DRY's share. It plays 10 to 13 dB louder than with the resonator, and the ceiling takes 1 to 2 dB at peaks. What is heard is an echo or cloud of KORUPT, not KORUPT itself.
  - ROOM changes the sub by less than 0.1 dB.
- **Not reproduced:** a loss of the sub *relative to the rest of KORUPT*.
  - At the played defaults, the sub's share of what is heard is its share of KORUPT's output, within 0.3 dB.
  - That the sub sounded barely audible because all of KORUPT is 10.4 dB down, beside a nearly silent resonator, is inferred from these figures, not measured from the owner's session.
- **Two behaviours of the module itself, the same in Rack:**
  - On broadcast material, the sub divides the input's zero-crossing rate: 1.1 to 1.3 kHz on speech, percussion and static, and 140 to 240 Hz where a low fundamental dominates. With a pitched source it is a sub-octave; with a broadcast it often is not.
  - With SUB SOURCE set to the oscillator, VINTAGE divides the frozen oscillator (F1). A 110 Hz input gives 378 Hz.
- **VINTAGE against corrected.** The voice is the same with SUB SOURCE set to the input. The two differ in the mix through OSC, which tracks the input in the corrected version:
  - the sub's share differs by up to 2.0 dB on steady inputs;
  - through the resonator, the output differs by up to 7.5 dB RMS (model 2).

**Decision, by the registered rule: the origin is outside KORUPT.**
- No correction inside KORUPT and no boost.
- No change to the resonator, DISSOLVE or MIX on this authority.
- KORUPT's DSP is unchanged: the refinement candidate differs from the sealed one by the VINTAGE label.

**Proposal for the owner** (nothing is built):
1. **Hearing KORUPT as in Rack, now:** DRY plays KORUPT's output at Rack's scale, within 0.5 dB.
2. **P2's gain staging**, next to ROOM's input level, which is already registered there: bring KORUPT's output into the resonator and DISSOLVE at the level the radio arrives at, so that the resonator answers KORUPT instead of limiting it. This would change the accepted sound of KORUPT with the resonator, so it is the owner's decision, made with renders, in P2.
3. **KP-1:** the SUB output patched straight into the mixer is the module's SUBHARMONIC jack.

**Amended after the figures (2026-12-05):**
- **RP-21:** the owner's instruction names RP-21 among the checks, so it is run on the refinement candidate with its thresholds and failures as they are. This replaces "not re-run" in the registration below.
- **The renders:** before and after are the same for KORUPT itself. The pairs show the findings instead:
  - the module against DRY;
  - DRY against the resonator and against DISSOLVE instead of it;
  - VINTAGE against corrected through the resonator;
  - the staging control.

### KP: P2's routing (the owner, 2026-12-05; registered in the roadmap and the inventory)

- **KP-1.** KORUPT's square, oscillator, subharmonic and mixed outputs are each a patchable audio output in P2: into other processors, and straight into the mixer. Nothing is built in P1.
  - The raw voices carry DC: the sub at ÷3 to ÷9 is a narrow pulse.
  - They bypass the mix's clip, DC block, low-passes and LEVEL.
  - Their level, DC and RP-21 are part of P2's gain staging and qualification.
- **KP-2. KQ-11's broader scope is approved:** KORUPT is measured wherever processed audio can reach it through P2's routing, not only after the resonator.

### The refinement candidate

After the decision above:
- **Renders:** level-matched before and after, emphasizing the isolated sub-oscillator and its interaction with Rings.
- **Checks:** regression (KQ-01, the KORUPT tests, integration, settings, state and editor), state compatibility (KR-13), PANIC, real time (KQ-08) and RP-21 (KQ-12), as the change requires.
  - If the engine's DSP is unchanged, that is shown: `src/` differs only by the label. RP-21 is then not re-run, and that is said.
  - Failures and thresholds stay as they are.
- **One new sealed candidate,** `auditions/p1-korupt-2`, for the standalone, the AU and the VST3.
- **Records:** the audition record, the roadmap and PR #50 are updated.

**Results (2026-12-05; [evidence/korupt-2-regression.txt](evidence/korupt-2-regression.txt)).** Sealed at `0a2db1f`, 138 files. `src/` differs from the sealed candidate's by `InstrumentUI.h` only, the label (KV-1). Each check ran from inside the candidate, on its own binaries:
- **KQ-01:** 0 of 2268 runs differ.
- **Regression, state (KR-13 in both formats), PANIC, real time (KQ-08):** every suite passes, 0 failures. The two window checks passed on their second run (below).
- **RP-21:** 382 checks, 28 failed. The output is line for line the one on record (KQ-11's 24 lines, KQ-12's three, M4's own case), at the same thresholds.
- **The window checks:**
  - First run: the screen was locked, so no mouse event reached a window. The editor check's 12 mouse cases failed without events; the depth check was inconclusive. Not a product result, kept on record.
  - Run again with the screen unlocked: editor 21 of 21 (KV-1 and KR-12 included), depth 33 of 33.
- **Not run here:** auval on the installed AU (the owner's step).

## 11. The owner's acceptance (2026-12-05)

- **The refinement and the sub-oscillator investigation are accepted.** KORUPT is musically approved for permanent inclusion in WILDBAND.
- **Kept:** both algorithms and the VINTAGE toggle. The sub-oscillator's DSP is not modified.
- **P2:**
  - The gain-staging investigation is approved for KORUPT, Rings, DISSOLVE and ROOM. Any change to the accepted sound is evaluated through comparative renders and the owner's audition.
  - KORUPT's four audio outputs stay independently patchable (KP-1).
- **Deferred to P2:** VINTAGE persistence, the default LEVEL, VINTAGE's trim and band-limiting (KD4). The current behaviour stays until then.
- **RP-21:** every failure stays recorded, with unchanged thresholds and qualification requirements.
- **Kept, with their evidence:** both sealed candidates, `auditions/p1-korupt` and `auditions/p1-korupt-2`.
- **Next: LOOP.** It is not blocked on the deferred P2 decisions or on pending host qualification; those requirements stay open.

## 12. The owner's confirmation (2026-12-06, in LOOP's audition)

The owner auditioned `auditions/p1-loop`, which plays KORUPT as `auditions/p1-korupt-2` does.
- **KORUPT works as expected; its musical acceptance is confirmed.** KORUPT is accepted.
- **The patch bay** (a finding about the whole instrument): its hardcoded audio routing prevents meaningful independent audition of the modules and of their interactions. P2's modular audio routing is brought forward, with KORUPT's four outputs exposed independently (KP-1), KORUPT receiving processed audio (KQ-11's broader scope, KP-2) and the gain-staging investigation (§11) run through the new routing. That work is registered and tracked on its own branch and draft pull request, not here.
- **Unchanged:** both sealed candidates, the algorithms and VINTAGE, the deferred P2 decisions (§11), and every RP-21 failure, with its thresholds.

# WILDBAND — KORUPT: the source audit and the implementation contract (registered before the code)

**Status:** registered 2026-12-04, before any production code of Korupt. **Why now:** the owner's ROOM decision of 2026-12-04 ends "Proceed to Korupt", and the roadmap (2026-12-01) plans "a port and a dedicated musical audition … after ROOM; inclusion follows the audition". An earlier condition, in [VOICE-RESEARCH.md](../p0/VOICE-RESEARCH.md) (2026-11-30), was that no Rack-free port starts before the owner has heard the existing renders and the original VCV module. **That is not shown met;** this contract relies on the owner's instruction of 2026-12-04. Nothing here is heard yet. Technical qualification is not musical acceptance, and **inclusion in the instrument follows the owner's audition** (roadmap). Issue [#2](https://github.com/shortwavlabs/wildband/issues/2) stays open.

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
- **Corrections,** each a separate switch. All off is **as written**, which is what KQ-01 compares sample for sample:

| | Correction | Why |
|---|---|---|
| C1 | The loop's leak applied without the snap | F1: as written, the loop is frozen in the default mode |
| C2 | The core's tracking from the stage's `envelope` (zero on silence) instead of the level of `audio` | F3: silence between stations is real in WILDBAND and must be silent |
| C3 | States below a flush level (pilot 1e-15) set to zero; PANIC and reset leave exact zeros | Silence reaches exact zero and the one-poles do not decay into denormals (as ROOM) |

- **No new loop filter is designed.** F2's hunting is reported, not repaired, unless the owner asks for it after hearing it (KD1).
- **The reference for KQ-01** is a test target built only when CMake is given both `TAPESTRY_DIR` and `RACK_SDK_DIR`, as the voice lab is. It compiles the original in place, in the same binary as the port and with the same flags (`-ffp-contract=off` on both: with `==` snaps and edge counters, one ulp diverges completely). No Tapestry or Rack file is in this repository, and the product never includes Rack (KQ-02).
- **Not in this branch until the owner decides KD1 and KD2:** integration into the instrument (place, controls, parameters, state, interface), the audition candidate, and RP-21's connected path. Band-limiting is not in it until KD4.

## 4. Requirements and tests (registered before the code)

| | Requirement and its test | Limit |
|---|---|---|
| KQ-01 | **The port is the original (I2).** Corrections off: every output of the channel, and the stage's `audio`, `comparator` and `envelope`, sample for sample, at 44.1, 48 and 96 kHz. Fixtures: silence then a sine (three levels, 55 to 1760 Hz); a sweep; seeded white noise; a square; a burst then silence; a reset in the middle; `prepare` called twice. Parameters: both modes × RATE {0, 0.35, 0.65, 1} × oscillator program {0, 4, 7} × its root {0, 1, 2} × subharmonic program {0, 2, 7} × its root {0, 1}, mixes and LEVEL at their defaults and ends, out-of-range and NaN values | **Bit-identical** (float `==`). No tolerance |
| KQ-02 | **No Rack or Tapestry code in the product:** no product source includes a Rack or Tapestry header, and no product target has their include directories | None found |
| KQ-03 | **Upstream's own tests,** re-typed against the port, corrections off | All 11 pass |
| KQ-04 | **C1, red then green:** glide at 48 kHz, 220 Hz input. With C1 off the capacitor stays at 0.12. With C1 on it moves, and the VCO crosses the input's frequency | As stated |
| KQ-05 | **C2 and C3: silence is silent.** After PANIC or `reset()`, exact zero at once. After the input becomes exact zero, below −120 dBFS within 1 s and **exactly zero** within 10 s (pilot) | As stated |
| KQ-06 | **Bounded and finite** for hostile input (±1e6, NaN, ±Inf, DC, full-scale noise) and controls (NaN, ±Inf, out of range), corrections off and on | Every output finite; \|mixed\| ≤ 1.35; lock, tracking, glitch in [0, 1] |
| KQ-07 | **Reset and rate:** `reset()` equals a new instance. `prepare` at another rate and back equals a fresh one. 44.1 to 192 kHz | Bit-identical; finite |
| KQ-08 | **Real time (E):** no allocation, lock or I/O in `process` (the allocation gate). Cost per sample at 44.1, 48 and 96 kHz | Gate: none. Cost reported; its limit comes with the place (KD2) |
| KQ-09 | **Lock, reported for the owner:** F1 and F2's table over the fixtures, both modes, the RATE grid and the programs, at 44.1, 48 and 96 kHz, as written and with C1 | Reported, no threshold |
| KQ-10 | **Korupt's own aliasing, reported for KD4:** the output against the same channel run at 8× the rate (its input upsampled and its output decimated, both band-limited), 20 Hz to 19.5 kHz, relative to its output in that band. Defaults and ends, as written and corrected | Reported, no threshold. Not RP-21 (that is KQ-11) |
| KQ-11 | **RP-21, Korupt alone (E):** the criterion and the amended method as registered (½ s of silence first, M1 to M4, both outputs where there are two, 20 Hz to 19.5 kHz). Korupt is fed RP-21's registered set (Rings' output as converted, and the same without alias and image), with the corrections the candidate will have | **−90 dB at default drive, −80 dB at the maximum reachable drive** (unchanged). The drives are registered before any run |
| KQ-12 | **RP-21, connected:** in the place KD2 chooses, the same criterion and method | As KQ-11 |

**Stated before any RP-21 run.** RP-21's product is the difference between two runs of the same processor. Korupt is driven by edges: an input difference smaller than one sample's timing can move an edge, and with it a whole square. So Korupt may fail RP-21 through that timing sensitivity, however little alias the input carries. If it fails, it is reported as failing. The thresholds do not change. A deferral or a design change is the owner's decision.

## 5. Decisions for the owner

None blocks §3's port and KQ-01 to KQ-10. Each is asked on 2026-12-04, with a recommendation:

| | Decision | Recommendation |
|---|---|---|
| KD1 | **What the audition plays.** (a) As written: no tracking in glide, see F1. (b) C1 to C3: the loop hunts, silence is silent. (c) Both, switchable in the audition build | (c), opening on (b). The roadmap's Korupt "keeps its CMOS/PLL tracking", and (a) has none in its default mode. Hearing both is how to judge F2 |
| KD2 | **Its place for the audition** (temporary, like ROOM's fixed path; P2's patch field routes it later). Before the resonator (radio → KORUPT → resonator, the "radio steers a voice" idea in VOICE-RESEARCH and FIELD-KIT), after it, or as its own voice beside it | Before the resonator, Korupt off by default |
| KD3 | **The port's licence.** GPL-3.0-or-later files, as LICENSING.md plans and this contract follows, or AGPL-3.0-only as the owner decided for ROOM | GPL-3.0-or-later, as planned |
| KD4 | **Korupt's own aliasing:** keep the naive squares as part of the sound, or band-limit them (a design and cost change) | After KQ-10's figures |

## 6. Order of work, and licence

1. KQ-02, KQ-03 and KQ-01 with the as-written port. Then C1 to C3 with KQ-04 and KQ-05. Then KQ-06 to KQ-10. Pilot values set by an amendment here before any qualification run.
2. After KD1 and KD2: an amendment for the integration (controls appended after every existing host parameter, state, interface), KQ-11 and KQ-12, and one sealed candidate for the owner's dedicated audition. Nothing is installed.
3. **Licence:** the port's files carry `SPDX-License-Identifier: GPL-3.0-or-later` and a notice naming their origin. They are combined with WILDBAND's AGPL-3.0 code under GPLv3 §13 ([LICENSING.md](../LICENSING.md), which gets Korupt's provenance and modifications when the code lands). The Rack types are replaced, not copied. LICENSING.md's open question, whether reimplementing them leaves any Rack-licence question, stays open.

## 7. Results: the as-written port (2026-12-04)

Evidence: [korupt-port-kq01-03.txt](evidence/korupt-port-kq01-03.txt), at `4322992`. `src/Korupt.h`, corrections not yet built (C1 to C3 come next, each red then green). **The product computes what KQ-01 tests:** a digest of every output of `korupt::Channel` is the same under `-O2`, `-O3`, `-O3 -march=armv8.4-a` and `-ffp-contract=off`, and differs without the file's pragma (same evidence; `-ffp-contract=fast` and `-ffast-math` would override it, and are not used).

| | Result |
|---|---|
| KQ-01 | **Pass.** 2160 runs (the grid of 432 settings on the burst, and 8 fixtures × 9 settings × 4 ways of starting: fresh, reset first, prepare twice, reset in the middle), 135.4 million samples at 44.1, 48 and 96 kHz: every output and the stage's three bit-identical. **Negative control:** the same test built with the compiler's default contraction fails in all 2160 runs from sample 2 (one ulp in the comparator), which is why the port turns contraction off itself. The original as VCV builds it (`-O3 -funsafe-math-optimizations`) is therefore not bit for bit what is compared; F1 holds there too (evidence of §2) |
| KQ-02 | **Pass.** Negative control: a planted Tapestry include in `src/` and a Rack include directory on the product target are both reported |
| KQ-03 | **Pass:** upstream's 11 tests, 65 checks |

The project's whole suite after the build change: 9 of 9 pass (same evidence).

**Still to add to KQ-01** (not blocking): every fixture lasts one second, so the root estimate's guard on gaps of two seconds or more is never exercised; one fixture with such a gap, at the next KQ-01 run.

**Known before C2 is built** (arithmetic from the source's constants, to be measured by the pilot): with C2, tracking follows two envelopes in series (falls of 0.13 s, then 0.16 s) and opens fully above about 0.012. So after a loud input stops it stays at 1 for up to about a second, and an input peaking below about −43 dBFS fades instead of playing at full level. KQ-05's "−120 dBFS within 1 s" is a pilot value: it is set by the pilot amendment before any qualification run, and is not met by adding a harder gate. Both figures go to the owner with KD1.

# DRIFT: the original audited, and its port (A68, step 3)

The owner's step 3 (A67's review): "Audit the pinned original Tapestry DRIFT implementation. Preserve its musical
behavior and parameter laws. Implement two independent instances. Implement outputs A, B and normalized C. Implement
independent trigger outputs at new random segments." The contract is C3 of
[MODULATION-DESIGN-REVIEW.md](MODULATION-DESIGN-REVIEW.md), with D5, D6, D7 and D10.

## 1. The source, pinned

`shortwavlabs/vcv-tapestry` (public) at `48517c80c8adfeb5c53b724c880807466ed10cc0`, read from the local checkout
without changing it. Digests are SHA-256 of the files at that commit (`git show 48517c8:<path>`), verified again on
2026-12-10.

| File | Bytes | SHA-256 | Used for |
|---|---|---|---|
| `src/dsp/vult/drift_core.vult` | 5335 | `b98e8a3276b321a309ec6325127f4ce6e4d5dbb7b07c3bd5769fa76d777f7674` | The source of the laws |
| `src/dsp/generated/drift_core.cpp` | 7795 | `e943dd19c8958237ac176acb63eb016acc16f63128d959bfdb93e64425e2970c` | Ported expression for expression; compiled in DQ-01 only |
| `src/dsp/generated/drift_core.h` | 3352 | `34f0919c0d6e3d138943170d29fba613e2d05f29a523ab3581977c2f9119d137` | The context's fields and initial values |
| `src/dsp/generated/drift_core.tables.h` | 165 | `1fc0af2b6abc5c0a64f1aaa59a1e4b1fe3acda72c65b607d3457c29b38b18a32` | Empty: no tables |
| `src/dsp/drif-dsp.h` | 2630 | `f49200921d8115b55de84550beb98c243ab6240d2342178884022e9313a9927b` | The wrapper: defaults for what is not finite, the input's scale, the reset |
| `src/Drift.cpp`, `src/Drift.hpp` | 1208, 3766 | `53803958…6bf23`, `63a88fa8…9dc8d` | The Rack module: its controls, defaults and ranges. Not ported |
| `src/tests/test_drift.cpp` | 5077 | `a86f95d3849b01d6f624f30d50029be17456d3f640fcec59dec61e0b118e496a` | Its five tests, re-typed (DQ-03) |
| `docs/DRIFT.md` | 8036 | `94558116a5eda6f6ee6c8580326474b3b3e14c488e21e971426eb5209233d6ca` | The original's description |

**Authorship.** The four commits touching these files (`68b5a9c` and `6edadb9`, 2026-08-06; `c83dd0e` and
`5b89b2f`, 2026-08-07) are the owner's, with no co-author trailer. The owner's confirmation is recorded in
[p1/LOOP-L0.md](../p1/LOOP-L0.md) ("given for Korupt, Wyrd and Drift").

**No Vult runtime.** Every helper the core calls (`clip`, `abs1`, `fract`, `smoothstep`, `smooth_param`, `hash01`,
`speed_hz`) is a function of `drift_core.vult`, generated into `drift_core.cpp`; it uses only `floorf`, `expf` and
`sinf` from the C library. The Vult runtime (`vultin.cpp`, MIT) is linked into the reference test (DQ-01) only, from
Tapestry's own checkout, never into the instrument (DQ-02 checks that).

## 2. What the original does

| | The law (from `drift_core.vult`) |
|---|---|
| SPEED | `speed_hz = 0.01 × exp (6.39692965522 × smoothstep (speed))`: 0.01 Hz at 0, 6 Hz at 1, smoothed over 18 ms |
| Segments | A phase advances by `speed_hz / rate`. At each wrap a new segment begins: its target from four hash steps of the seed, its bend and its jitter. Between wraps the value glides from the segment's start to its target along the bend, with interference terms and a slow amplitude |
| RANGE | `smoothstep (range)` scales the mixed signal; smoothed over 12 ms |
| OFFSET | `2 × (offset − 0.5)` is added after RANGE; smoothed over 12 ms |
| MIX | With a cable in the input, `|mix|` crossfades from the generated value to the input ("Signal B"), `sign (mix)` its polarity; with none, MIX does nothing. Smoothed over 10 ms |
| Limits | The generated value within ±1.25, the mix within ±1.4, the output within ±2 (±10 V) |
| Start | Every smoother starts at its target; the seed is 0.374151 |
| Defaults (`Drift.hpp`, and the wrapper for what is not finite) | SPEED 0.38, RANGE 0.72, OFFSET 0.5, MIX 0 |
| The wrapper (`drif-dsp.h`) | The input in volts / 5, within ±1.4; a value that is not finite read as its default; a result that is not finite resets the core |
| The module | One input, one output (`out`), four knobs. The core's other results (the random value, the mix, its activity) feed lights only. No reseed, no clock, no trigger |

**D10, confirmed.** A new random segment begins at each phase wrap and only there, so the segments come at
`speed_hz` per second: 359 in 60 s at SPEED 1 (6.0 Hz), 146 in 600 s at SPEED 0.5 (0.245 Hz), none in 60 s at SPEED 0
(0.01 Hz) (DQ-04). An event at each new segment is therefore an event at a rate SPEED sets, as D10 asked.

## 3. The port (`src/Drift.h`)

`drift::Core` is the original's `process()` and helpers, expression for expression, floating-point contraction off.
DQ-01 compiles the original from Tapestry's checkout beside it and compares all four results, and every wrap, bit for
bit, over a sweep of every control and the input (plugged and pulled) and four seeds, at six rates (the control rate
at 44.1, 48, 96 and 192 kHz, and 48 kHz and 1 kHz): 36 checks, 0 failed. Changing one constant (0.013 to 0.0131) made
all 36 fail.

What differs from the original, and why:

1. **The seed is given.** Generator A starts from the original's 0.374151; B from 0.731937 (WILDBAND's: any other
   value would do). Two generators from one seed would be one generator (C3.1).
2. **A new segment is reported** (`wrapped`), for D10's event. It changes no value.
3. **The rate is the control rate** (the sample rate / 16: 2756.25 Hz at 44.1 kHz, 3000 Hz at 48 kHz), not the audio
   rate (C3.6). The laws are in seconds and hertz, so SPEED, the smoothers and the segment rate are as the original's
   at any rate (DQ-04, DQ-09: the same event counts at 44.1, 48 and 96 kHz). The values between are not the original's
   at 48 kHz sample for sample, nor the same from one sample rate to another.
4. **The unit is 1 = the original's 5 V, and the output is the original's, ±2 (±10 V), not clipped short of it**
   (the owner, A68's review; A69). It passes ±1 when RANGE is high (the generated value reaches ±1.25) or OFFSET is away
   from its centre (DQ-14, DQ-15). A68 clamped it to ±1; that was undone. **Where it arrives is WILDBAND's:** every CV
   input clamps what its cables bring to ±1, one cable as several (C2.2), so a destination hears at most 1 (5 V) of A
   at depth 1, and 0.8 of A at 1.6 through depth 0.5 (DQ-16). Before A69 one cable was not clamped, as no source then
   passed 1; for every other source the clamp changes nothing. STRIKE's back-off reads its source at most at 1, and a
   pluck's velocity (strum 2) is COUPLE times at most 1 (DQ-17).
5. **Signal B is the sum of IN's cables, clamped to ±1, unsmoothed** (C3.3), as the sample-and-hold's SIGNAL IN reads
   it. The original's input takes up to ±1.4 (±7 V). So A past 1 into B's IN flattens at 1 there, where the original's
   would follow to 1.4 (DQ-15, correlated). C is (A + B) / √2 of the unclipped A and B, then clamped to ±1 (D5).
6. **Not ported:** the module, its lights, and the random, mixed and activity results as outputs. The owner's A, B and
   C supersede them (C3.4).
7. **The C library's `sinf` and `expf`.** Bit equality is established against the original compiled on the same
   machine. That the same seed gives the same trajectory on another platform is not claimed.

## 4. In the instrument (C3, D5, D6, D10)

| Contract | What was built | Shown by |
|---|---|---|
| C3.1 two instances | `driftGen[2]` in the engine, nothing shared | DQ-10: B's knobs moving and three cables into B's five inputs leave A bit for bit as it was |
| C3.2 controls | SPEED, RANGE, OFFSET, MIX for each: host parameters `drift_a.speed` … `drift_b.mix` (version hint 7, after the mixer's), in the original's ranges (MIX −1 to +1) and defaults; and CV inputs `drift_a.speed_in` … Each control is its knob + COUPLE × its cables' smoothed, clamped sum (C2.2 to C2.4), as ROOM's nine | DQ-08, DQ-11, DQ-13 |
| C3.3 IN | `drift_a.in`, `drift_b.in`: Signal B | DQ-11 |
| C3.4, C3.5 outputs | `drift.a_out`, `drift.b_out`, `drift.c_out`, bipolar; A and B in the original's ±2, C = clamp ((A + B) / √2, −1, +1) of them (A69) | DQ-05 (uncorrelated, correlated, cross-modulated), DQ-09, DQ-14, DQ-15; DQ-11 with A and B past 1 |
| C2.2 at A and B's range | Every CV input clamps its cables' value to ±1, one cable as several (A69) | DQ-16 (depths ±1, ±0.5 into PITCH, which has no clamp of its own), DQ-17 (STRIKE) |
| D10 events | `drift.a_trig_out`, `drift.b_trig_out`: one control interval at 1 at each new segment (C5.1) | DQ-04, DQ-09 |
| C3.6 rate | Once a control interval; not again when controls snap after a reset | DQ-09, DQ-12 |
| C2.8, C3.7 order | Each generator, and the sample-and-hold, reads DRIFT's and HOLD's values of the interval before; every other source as before | DQ-11: nine cables among A, B and C, two into one input, equal to a model bit for bit; B fed A whole is A one interval late |
| C3.8, D6 seeds | `drift_a.seed`, `drift_b.seed` saved with the state; a restore restarts both from them; nothing else does. A state without them: seeds A and B | DQ-12, DQ-13 |
| C3.9 PANIC | DRIFT keeps moving through PANIC and a host's reset; what its inputs hear and the DRIFT and HOLD values they read are kept | DQ-12 (with and without cables into DRIFT), PT-05 (DRIFT) |
| PR-4, D21 | STRIKE fed by DRIFT is held by PANIC until a source is restarted | PT-06 (DRIFT): A rose through STRIKE's 0.35 four times in 2.85 s of PANIC and plucked none; after LOCAL's gesture it plucks. Without the hold, the same run plucks 3 times |

**Not claimed (D6):** that a performance with DRIFT modulated from outside (the radio, MIC, a host) is reproduced from
its seeds. Without such modulation, a restore at the same sample rate replays the same trajectory (DQ-13).

## 5. Tests

| ID | Where | What |
|---|---|---|
| DQ-01 | `tests/DriftReference.cpp` (with `TAPESTRY_DIR`) | The core against the original, bit for bit, six rates |
| DQ-02 | `tests/korupt_no_rack_check.sh` | No Tapestry, Vult or Rack header or file reaches the instrument |
| DQ-03 | `tests/DriftTests.cpp` | The original's five tests, re-typed (bounds the original's ±10.001 V from A69; ±1 in A68) |
| DQ-04 | `tests/DriftTests.cpp` | Events at new segments only, at the SPEED law's rate |
| DQ-05 to DQ-07 | `tests/DriftTests.cpp` | C, correlated and cross-modulated generators; restart; what is not finite |
| DQ-08 to DQ-12 | `tests/RoutingTests.cpp`, `drifts()` | The ports, the engine against the generator, isolation, the order, PANIC, NEW, CLEAR, "WILDBAND", restore |
| DQ-14 | `tests/DriftTests.cpp` | The original's range: the output is the core's, past 1 with RANGE 1 and OFFSET off-centre (A69) |
| DQ-15 to DQ-17 | `tests/RoutingTests.cpp`, `drifts()` | The range in the engine: C from unclipped A and B; correlated through IN; one cable clamped as several; STRIKE's back-off and pluck velocity (A69) |
| DQ-18, DQ-19 | `tools/StateCheck.cpp`; `tools/SettingsCheck.cpp` | DRIFT's eight as MIDI targets 54 to 61, learned, saved and restored by ID, in the plug-in and the standalone (A69) |
| DQ-13 | `tools/StateCheck.cpp`; `tools/PluginCheck.cpp` | Host parameters, seeds and state; the parameters' order as hosted |
| PT-05, PT-06 (DRIFT) | `tools/PanicCheck.cpp` | Through PANIC in the real-time instrument |

## 6. Open

- **The output's range: decided** (the owner, A68's review): the original's ±2, 1 = 5 V kept, nothing halved; built in
  A69 (section 3, 4).
- **D7, the name.** The resonator's DRIFT knob and DRIFT A and B share a name; the host shows "DRIFT A SPEED" beside
  "DRIFT". For the control-contract review; nothing renamed.
- **No reseed.** The source has none (`drift_X.reseed_in` was proposed only). Every new instance starts from seeds A
  and B, so two new instances drift alike until something modulates one of them.
- **DRIFT's knobs** (the owner, A68's review): eight ordinary knobs in both development editors, MIDI targets, built in
  A69 (`docs/p2/evidence/A69.txt`).

# WILDBAND — Control and modulation coverage audit (A71)

The owner's request (2026-12-11, after the p2-modulation-1 audition, which is **not yet formally accepted**): a read-only,
source-level audit of every control, port and musical action, with the gaps in modulation and trigger coverage, parity
with the original Tapestry modules, and the capacity the complete inventory needs. **This is an audit and a requirements
review only:** nothing here is implemented, built, run, sealed, installed or merged, and no DSP or patching semantics
change. Every proposal below waits for the owner's review ([§10](#10-decisions-for-the-owner)).

**Source audited:** `p2/explicit-patching` at `285b8f8`. Its code (`src`, `tests`, `tools`, `CMakeLists.txt`) is the
code of the sealed candidate `auditions/p2-modulation-1`, commit `29a1a5c` (no difference between the two). The original
modules: Tapestry for VCV Rack at commit `48517c80c8adfeb5c53b724c880807466ed10cc0`, read in git without a checkout.

**"Tested"** below names checks that exist in the source and last ran on the candidate's own binaries
([A70-seal.txt](evidence/A70-seal.txt)), with its known failures still open: LI-01 (15 lines, LOOP in the instrument),
RP-05 (the resonator) and RT-01 row 10 (routing). This audit ran nothing.

## 1. Summary

| | Today | With every proposal |
|---|---|---|
| Continuous controls with a CV input | **23 of 49** (46.9 %); 23 of the 46 eligible without a decision (50.0 %) | 49 of 49 |
| Autonomous-eligible trigger actions with a trigger input | **2 of 10** (20.0 %) | 10 of 10, and up to 7 more on the owner's decisions |
| Continuous controls a host can automate | 45 of 49 (91.8 %) | unchanged unless OD-20 |
| Continuous controls with a MIDI target | 45 of 49 (91.8 %) | 48 of 49 with OD-20 (STRIKE has no knob) |
| Musical discrete controls with a MIDI target | 17 of 32 (53.1 %) | 20 of 32 with OD-12, OD-15, OD-23 |
| Input sockets | 46 (the limit is 64) | 79 to 92 |
| Output sockets | 37 | 37 to 62 |
| All ports | 83 (the limit is 127) | 116 to 154 |

- **KORUPT and LOOP have no CV input at all:** 0 of 5 each. The original Korupt had 6 CV inputs, and the original Tapestry had 6 CV inputs and 7 gate inputs. WILDBAND carries one of these 19: Tapestry's PLAY gate, as the slice trigger. Both gaps were deferred to P2 ([KORUPT.md](../p1/KORUPT.md) "the patch field drives the controls"; this inventory's "no modulation inputs until P2"), and P2 has not built them yet.
- **Other continuous controls without CV:**
  - the mixer's LEVEL and PAN (8);
  - TUNE, STATIC, COUPLE, MIX (VOICE BLEND) and the master LEVEL;
  - DISSOLVE A's and B's WET, and VOICE WET LEVEL.
- **LOOP NEXT is registered here as a mandatory trigger input,** `loop.next_in` (§5.1). It fits today's capacity. Read in the source, NEXT starts no sound from silence, so it needs no PANIC hold.
- **The first hard limit is the 64-bit input mask, not the 64 cables.** The proposals alone take the inputs past 64. The port index (`int8_t`, at most 127 ports) is next: the core proposals plus the owner's optional items reach 129. Both must widen before the inventory is built; [§8](#8-capacity-and-architecture) gives the changes. The provisional patch field limits nothing here.
- **Findings beyond coverage:**
  - The standalone does not save DRIFT's seeds (§2.10).
  - A trigger output cannot reach STRIKE: STRIKE is a CV input, and a cable never crosses types (`src/Patch.h:299`).
  - DISSOLVE B borrows DISSOLVE A's controls but not STRIKE's drive (`src/Engine.h:843–844`).
  - The original Tapestry's CLEAR SPLICES gate went unrecorded (§7.2).

## 2. The control matrix

One row per parameter, control, switch or musical action. Each module's own ports are listed after its table, and
[§2.14](#214-the-registry-by-module) gives the whole registry.

**Legend**

| Mark | Meaning |
|---|---|
| **Y** | Built |
| **—** | None |
| **R** | Registered: planned in a document, with a proposed ID; not built |
| **P** | Proposed by this audit |
| **D** | Needs an owner decision |
| **X** | Excluded, with the reason in the last column |

| Column | Meaning |
|---|---|
| SA, PI | The standalone's and the plug-ins' editors |
| Host | A host parameter (its version hint) |
| MIDI | A target of the MIDI map (CC, or note for actions), saved by name in `midiTargets` |
| CV | A CV input that moves this control |
| Trig | A trigger input |

**Saved** values:

| Value | Meaning |
|---|---|
| P | The plug-ins' state |
| S | The standalone's settings |
| patch | Saved with the explicit patch (`PatchState`, `src/Migrate.h`) |
| map | Only its MIDI mapping is saved |

Defaults are the code's (`src/Engine.h`, `src/Plugin.cpp`).

### 2.1 RADIO (A)

| Control | ID | Kind | Range, default | SA | PI | Host | MIDI | CV | Trig | Saved | Tests | Recommended | Exclusion |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| TUNE | `tune` | continuous | 0–1; 0.0833, the centre of slot 1 (`dialCentre`; both shells override the array's 0) | Y knob, dial | Y | Y (1) | Y | — | — | P, S | CT, MC-01, PU-07 | D: `radio.tune_cv_in`, detuning within the current slot only (OD-2) | — |
| STATIC | `static` | continuous | 0–1; 0.5 | Y | Y | Y (1) | Y | — | — | P, S | MC-01 | P: `radio.static_cv_in` | — |
| PREV | MIDI target `kActionPrev` | action | — | Y | Y | — | Y | — | R `radio.prev_in` | map | MC-01, PU-07 | R (owner, 2026-12-09). Not started, as instructed | — |
| NEXT | MIDI target `kActionNext` | action | — | Y | Y | — | Y | — | R `radio.next_in` | map | MC-01, PU-07 | R, as PREV | — |
| Station slots 1–6 | 6 MIDI targets | action | 6 slots | Y dial | Y dial | — (TUNE moves) | Y | — | — | map | MC-01, PU-05, PU-07 | None: NEXT and PREV cover them | — |
| Station addresses | `station*` (standalone) | text | 6 URLs | Y | — | — | — | — | — | S | — | — | X: network configuration |
| RECEIVE | — | privileged action | — | Y | Y | — | its own CC and note (`receiveCc`, `receiveNote`) | never | never | its control only | RX, MC-08, MC-09 | — | X: network authorization (owner). The RECEIVE/CC 120 gap stays open |
| RECEIVE's LEARN | — | UI | — | Y | Y | — | — | — | — | — | RX | — | X: configuration |

Ports:
- **Outputs:** `radio.audio_out`, `radio.level_out` (CV), `radio.activity_out` (HITS, CV), `radio.hits_trig_out` (HIT>, trigger).
- **Inputs:** none.

### 2.2 MIC (EARSHOT)

| Control | ID | Kind | Range, default | SA | PI | Host | MIDI | CV | Trig | Saved | Tests | Recommended | Exclusion |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| MIC enable, and macOS permission | `roomButton` | privileged | off | Y | — (sockets neutral) | — | — | never | never | no | PX | — | X: privacy, the owner's rule |

MIC has no continuous control. Its sensitivity would be a calibration, which belongs to SENSE (planned).

Ports:
- **Outputs:** `room.audio_out` (the standalone only), `room.level_out`, `room.activity_out`, `room.brightness_out` (CV), `room.hits_trig_out` (trigger).
- **Inputs:** none.
- The IDs keep `room.` (EARSHOT is a rename).

### 2.3 LOCAL

| Control | ID | Kind | Range, default | SA | PI | Host | MIDI | CV | Trig | Saved | Tests | Recommended | Exclusion |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| LOCAL (restart) | `localButton`, `restartLocal()` | action | — | Y | Y | — | — | never | never | no | PX, PI | — | X: the user's gesture that brings LOCAL back after PANIC |

LOCAL has **no continuous control**: it is a fixed, deterministic generative source. There is no control to modulate. Adding controls would be new DSP and belongs to another assignment (OD-22).

Ports:
- **Outputs:** `local.audio_out`.

### 2.4 VOICE: the resonator and its blend

| Control | ID | Kind | Range, default | SA | PI | Host | MIDI | CV | Trig | Saved | Tests | Recommended | Exclusion |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| PITCH | `pitch` | continuous | 0–1; 0.33 (note 36 + 48x) | Y | Y | Y (1) | Y | Y `resonator.pitch_cv_in` | — | P, S | RP, CV-01–05, RT, MC-01 | — | — |
| SHAPE | `shape` | continuous | 0–1; 0.4 | Y | Y | Y (1) | Y | Y `resonator.shape_cv_in` | — | P, S | as PITCH | — | — |
| TONE | `tone` | continuous | 0–1; 0.6 | Y | Y | Y (1) | Y | Y `resonator.damp_cv_in` | — | P, S | as PITCH | — | — |
| STRIKE | none: CV only | continuous | the excitation's drive, 1 at rest, up to 3; plucks on a rise through 0.35 after falling below 0.2, at least 80 ms apart | — | — | — | — | Y `resonator.excite_cv_in` | — | cables | CV-05, DQ-17, SR-02–06 | P: `resonator.strike_in`, a trigger input (OD-11) | — |
| DRIFT | `drift` | continuous | 0–1; 0.2 | Y | Y | Y (1) | Y | Y `resonator.drift_cv_in` | — | P, S | as PITCH | — | — |
| FEEDBACK | `feedback` | continuous | 0–1; 0.55 | Y | Y | Y (1) | Y | Y `resonator.feedback_cv_in` | — | P, S | as PITCH | — | — |
| COUPLE | `couple` | continuous | 0–1; 0.4. Scales every CV cable | Y | Y | Y (1) | Y | — | — | P, S | MC-01, CV-04 | D: `resonator.couple_cv_in`, not scaled by COUPLE (OD-3) | — |
| MIX (VOICE BLEND) | `mix` | continuous | 0–1; 0.7, dry to wet | Y | Y | Y (1) | Y | — | — | P, S | MC-01 | P: `resonator.mix_cv_in` | — |
| MODEL | `model` | choice | modal, sympathetic strings, inharmonic string; modal | Y | Y | Y (2) | — | — | — | P, S | PluginCheck (order) | P: a MIDI target. D: a step trigger `resonator.model_in` (OD-12) | — |
| FEEDBACK mode | `feedbackMode` | choice | as upstream, damped at the output; as upstream | Y | Y | — | — | — | — | P, S | SRT | none | A voicing setting, not a performance control (OD-14) |
| DRIFT mode | `driftMode` | choice | a position, a movement; a position | Y | Y | — | — | — | — | P, S | SRT | none | as FEEDBACK mode |
| ENGINE / DRY / REFERENCE | `Controls::mode` | choice | ENGINE | Y | Y | — | — | — | — | no | UI | — | X: a listening comparison |

Ports:
- **Outputs:** `resonator.audio_out`.
- **Inputs:**
  - `resonator.audio_in`, `resonator.wet_in` (audio);
  - `resonator.pitch_cv_in`, `resonator.shape_cv_in`, `resonator.damp_cv_in`, `resonator.excite_cv_in`, `resonator.drift_cv_in`, `resonator.feedback_cv_in` (CV).
- **RINGS** (`rings.*`, the resonator as a processor):
  - outputs `rings.audio_out`, `rings.odd_out`, `rings.even_out`;
  - input `rings.audio_in`;
  - it shares the six controls above.

### 2.5 DISSOLVE A and B, VOICE WET and REFERENCE

| Control | ID | Kind | Range, default | SA | PI | Host | MIDI | CV | Trig | Saved | Tests | Recommended | Exclusion |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| DISSOLVE A | `PatchState::dissolveA` | switch | off, on; per patch | Y | Y | — | — | — | — | patch | PG, RT | none | A processor switch: structure (OD-14) |
| DISSOLVE A WET | `PatchState::wetA` (`dissolveAWet`) | continuous | 0–1; 1 | Y (VOICE row) | Y | — | — | — | — | patch | PG | P: `dissolve.wet_cv_in`. D: a MIDI target (OD-20) | — |
| DISSOLVE B | `PatchState::dissolveB` | switch | off, on; per patch | Y | Y | — | — | — | — | patch | PG, RT | none | as DISSOLVE A |
| DISSOLVE B WET | `PatchState::wetB` (`dissolveBWet`) | continuous | 0–1; 1 | Y | Y | — | — | — | — | patch | PG | P: `dissolve_b.wet_cv_in`; D as A | — |
| DISSOLVE's own controls | none: borrowed | — | TIME from PITCH, DISSOLVE from SHAPE, SPRAY from DRIFT, REGEN from FEEDBACK, DAMPING from TONE, DRIVE from STRIKE. B reads the same values with its drive fixed at 1 (`src/Engine.h:843–844`) | through the voice's knobs | same | through the voice's | same | through the voice's CV inputs | — | — | RP | D: its own parameters and CV inputs for A and B, or borrowing kept (OD-16) | — |
| VOICE WET LEVEL | `PatchState::voiceLevel` | continuous | 0–4; 1 | Y | Y | — | — | — | — | patch | PG | P: `voice_wet.level_cv_in` (OD-8); D as WET (OD-20) | — |
| REFERENCE (heard in VOICE WET) | `PatchState::reference` | switch | on | Y | Y | — | — | — | — | patch | PG | — | X: a listening comparison |

Ports:
- `dissolve.audio_in` / `dissolve.audio_out`.
- `dissolve_b.audio_in` / `dissolve_b.audio_out`.
- `reference.audio_in` / `reference.audio_out`.
- `voice_wet.engine_in`, `voice_wet.reference_in` / `voice_wet.audio_out`.
- The legacy patch field `dissolvePlace` (`dissolve` in the standalone) is migration state with no control.

### 2.6 KORUPT

| Control | ID | Kind | Range, default | SA | PI | Host | MIDI | CV | Trig | Saved | Tests | Recommended | Exclusion |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| LEVEL | `korupt.level` | continuous | 0–1; 0.8. Gain 0.02 + 1.72x | Y | Y | Y (4) | Y | — | — | P, S | KR-06, KR-09, KR-12, KQ | P: `korupt.level_cv_in` (the original had none) | — |
| SQUARE | `korupt.square` | continuous | 0–1; 0.7. Share 0.035x + 0.965x² | Y | Y | Y (4) | Y | — | — | P, S | as LEVEL | P: `korupt.square_cv_in` (the original's SQUARE_MIX_CV) | — |
| OSC | `korupt.oscillator` | continuous | 0–1; 0.7, the same law | Y | Y | Y (4) | Y | — | — | P, S | as LEVEL | P: `korupt.oscillator_cv_in` (OSCILLATOR_MIX_CV) | — |
| SUB | `korupt.subharmonic` | continuous | 0–1; 0.7, the same law | Y | Y | Y (4) | Y | — | — | P, S | as LEVEL | P: `korupt.subharmonic_cv_in` (SUBHARMONIC_MIX_CV) | — |
| RATE | `korupt.rate` | continuous | 0–1; 0.35. GLIDE 0.45 + 95x² Hz, VIBRATO 0.55 + 18x Hz | Y | Y | Y (4) | Y | — | — | P, S | as LEVEL | P: `korupt.rate_cv_in` (RATE_CV) | — |
| KORUPT on | `korupt` | switch | off | Y | Y | — (the host is told) | — | — | — | P, S | KR-07, KR-12 | none | A processor switch (OD-14) |
| VINTAGE | `Controls::koruptOriginal` | switch | off; never saved | Y | Y | — | — | — | — | no | KR-08 | — | X: the audition's comparison |
| OSC program (×1 to ×8) | `korupt.oscProgram` | choice | 0–7; ×1 | Y | Y | — | — | — | — | P, S | KR-07 | P: a stepped CV, `korupt.osc_program_cv_in` (OSCILLATOR_PROGRAM_CV; OD-5) | — |
| OSC root (every cycle, 2nd, 4th) | `korupt.oscRoot` | choice | 0–2; every cycle | Y | Y | — | — | — | — | P, S | KR-07 | none: the original has no CV for it | — |
| SUB program (÷2 to ÷9) | `korupt.subProgram` | choice | 0–7; ÷2 | Y | Y | — | — | — | — | P, S | KR-07 | P: a stepped CV, `korupt.sub_program_cv_in` (SUBHARMONIC_PROGRAM_CV; OD-5) | — |
| SUB source (input, oscillator) | `korupt.subSource` | choice | 0–1; the input | Y | Y | — | — | — | — | P, S | KR-07 | none: the original has no CV for it | — |
| Loop mode (glide, vibrato) | `korupt.mode` | choice | 0–1; glide | Y | Y | — | — | — | — | P, S | KR-07 | none: the original has no CV for it | — |

Ports:
- **Input:** `korupt.audio_in`.
- **Audio outputs:** `korupt.mixed_out`, `korupt.square_out`, `korupt.oscillator_out`, `korupt.subharmonic_out`.
- **CV outputs:** `korupt.lock_out`, `korupt.tracking_out`, `korupt.glitch_out`.
- `korupt.voice` is a legacy patch field (migration), not a control.

### 2.7 LOOP

| Control | ID | Kind | Range, default | SA | PI | Host | MIDI | CV | Trig | Saved | Tests | Recommended | Exclusion |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| LEVEL | `loop.level` | continuous | 0–1; 1 | Y | Y | Y (5) | Y | — | — | P, S | LI-05, LI-08, LP | P: `loop.level_cv_in` | — |
| SPEED | `loop.speed` | continuous | 0–1; 0.75 (M1: stopped within 0.5 ± 0.01) | Y | Y | Y (5) | Y | — | — | P, S | LP, LQ | P: `loop.speed_cv_in` (OD-7) | — |
| SIZE | `loop.size` | continuous | 0–1; 0. Below 0.01, the plain loop | Y | Y | Y (5) | Y | — | — | P, S | LP, LQ | P: `loop.size_cv_in` (OD-6) | — |
| DENSITY | `loop.density` | continuous | 0–1; 0.3 | Y | Y | Y (5) | Y | — | — | P, S | LP | P: `loop.density_cv_in` | — |
| SCAN | `loop.scan` | continuous | 0–1; 0 | Y | Y | Y (5) | Y | — | — | P, S | LP | P: `loop.scan_cv_in` | — |
| CAPTURE | `loop.capture` | action | — | Y | Y | — | Y | — | — | map | LI-07, LI-08, PT-09 | none | User only: off OVERDUB it replaces the loop. "CAPTURE's arming is never a modulation destination" (this inventory, 2026-12-05). OD-15 |
| PLAY (transport) | `loop.play` | action (toggle, N4) | — | Y | Y | — | Y | — | — (the slice trigger is another action) | map | LI-07, LT, PT | none | The owner kept PLAY a toggle and made the gate a slice trigger (D14 (B)); after PANIC only PLAY starts LOOP |
| Slice trigger | `loop.play_in` | action | at least 20 ms apart; held by PANIC (PR-2, PR-3) | — | — | — | — | — | **Y** | cables | LT-01–09, PT-04, PT-09, PT-10 | — | — |
| MARK | `loop.mark` | action | — | Y | Y | — | Y | — | R `loop.mark_in` | map | LI-07, LI-08 | P: build with NEXT (OD-10) | — |
| NEXT | `loop.next` | action | — | Y | Y | — | Y | — | R `loop.next_in`, **mandatory** | map | LI-07, LI-08 | **Mandatory** (owner, 2026-12-11); contract §5.1 | — |
| CLEAR | `loop.clear` | action | — | Y | Y | — | Y | — | — | map | LI-07, LI-08 | none | User only: it empties the loop, with no undo (OD-15) |
| OVERDUB | `loop.overdub` (`loopOverdub` in S) | switch | off | Y | Y | — | R (LD16) | — | — | P, S | LQ | P: a MIDI target (LD16, registered). D: a gate (OD-15) | — |
| Marker edits | the LOOP editor | UI | — | Y | Y | — | — | — | — | no | LE | — | X: editing, not performance |

Ports:
- **Audio:** `loop.audio_in`, `loop.audio_out`.
- **Trigger input:** `loop.play_in`.
- `loop.voice` is a legacy patch field.
- LOOP's audio, splices and state are never saved: a restore gives EMPTY (LI-06).

### 2.8 ROOM: FILTER, DELAY, REVERB

| Control | ID | Kind | Range, default | SA | PI | Host | MIDI | CV | Trig | Saved | Tests | Recommended | Exclusion |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| CUTOFF, RES | `space.cutoff`, `space.resonance` | continuous | 0–1; 1.0, 0.2 | Y | Y | Y (3) | Y | Y (`space.*_cv_in`) | — | P, S | RQ, RM-14, RM-15, CV-04 | — | — |
| TIME, REPEATS, AGE, DELAY | `space.time`, `space.repeats`, `space.age`, `space.delay` | continuous | 0–1; 0.686, 0.35, 0.4, 0.3 | Y | Y | Y (3) | Y | Y | — | P, S | as above | — | — |
| SIZE, DECAY, REVERB | `space.size`, `space.decay`, `space.reverb` | continuous | 0–1; 0.45, 0.45, 0.25 | Y | Y | Y (3) | Y | Y | — | P, S | as above | — | — |
| ROOM on | `space` | switch | off | Y | Y | — | — | — | — | P, S | RM-16 | none | A processor switch (OD-14) |
| FILTER, DELAY, REVERB switches | `PatchState::spaceOn[3]` | switch | per patch | Y | Y | — | — | — | — | patch | UI-12 | none | as ROOM on |
| CLEAR | the panel's `clear` | action | — | Y | Y | — | — | — | R `space.clear_in` (D20: a later round) | no | RQ | P: a MIDI target (OD-23); R the trigger | — |

Ports:
- **Audio inputs and outputs:** `space.filter_in` / `space.filter_out`, `space.delay_in` / `space.delay_out`, `space.reverb_in` / `space.reverb_out`.
- **CV inputs:** the nine above.

### 2.9 Sample-and-hold

The S&H has no knob, parameter or saved choice.

Ports:
- **Inputs:** `sh.signal_in` (CV), `sh.trigger_in` (**trigger**, at least 10 ms apart; PANIC does not hold it, PR-6).
- **Outputs:** `sh.hold_out` (CV, bipolar), `sh.trig_out` (trigger).
- Tests: TG-01, TG-02 (A67).

Coverage is complete for what it is.

### 2.10 DRIFT A and DRIFT B

| Control | ID | Kind | Range, default | SA | PI | Host | MIDI | CV | Trig | Saved | Tests | Recommended | Exclusion |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| SPEED | `drift_X.speed` | continuous | 0–1; 0.38 | Y | Y | Y (7) | Y (A69) | Y `drift_X.speed_in` | — | P, S | DQ-01–19 | — | — |
| RANGE | `drift_X.range` | continuous | 0–1; 0.72 | Y | Y | Y (7) | Y | Y `drift_X.range_in` | — | P, S | as SPEED | — | — |
| OFFSET | `drift_X.offset` | continuous | 0–1; 0.5 | Y | Y | Y (7) | Y | Y `drift_X.offset_in` | — | P, S | as SPEED | — | — |
| MIX | `drift_X.mix` | continuous | −1 to +1; 0 | Y | Y | Y (7) | Y | Y `drift_X.mix_in` | — | P, S | as SPEED | — | — |
| Seed | `drift_X.seed` | value | 0 ≤ s < 1; A 0.374151, B 0.731937 | — | — | — | — | — | R `drift_X.reseed_in` (D20) | **P only** | DQ-06, DQ-12 | P: reseed triggers, and the standalone saving the seeds first | — |

`X` is `a` or `b`.

Ports:
- **Inputs:** `drift_X.in` (CV, the signal MIX blends in).
- **Outputs:** `drift.a_out`, `drift.b_out` (±2), `drift.c_out` (±1), `drift.a_trig_out`, `drift.b_trig_out` (trigger).

**Finding:** the standalone does not save the seeds. Its settings keys hold DRIFT's `param` and `cc` entries but no seed. This is harmless while nothing changes a seed. Once a reseed exists, it would be a bug: a reseeded standalone would come back from its first seeds.

### 2.11 Four-channel mixer

| Control | ID | Kind | Range, default | SA | PI | Host | MIDI | CV | Trig | Saved | Tests | Recommended | Exclusion |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| LEVEL 1–4 | `mixer.level_N` | continuous | 0–1; 0.75. Gain (x / 0.75)² | Y | Y | Y (6) | Y | — | — | P, S | MX-01–04 | P: `mixer.level_N_cv_in` | — |
| PAN 1–4 | `mixer.pan_N` | continuous | 0–1; 0.5, a balance | Y | Y | Y (6) | Y | — | — | P, S | MX-01–03 | P: `mixer.pan_N_cv_in` | — |
| MUTE 1–4 | `mixer.mute_N` | switch | off | Y | Y | Y (6, boolean) | Y (on from CC 64) | — | — | P, S | MX-01 | D: gate inputs `mixer.mute_N_in` (OD-13) | — |
| Meters | — | display | — | Y | Y | — | — | — | — | — | MX-04 | — | — |

Ports:
- **Inputs:** `mixer.in_1` to `mixer.in_4`.
- **Output:** `mixer.mix_out`.

### 2.12 Master and output

| Control | ID | Kind | Range, default | SA | PI | Host | MIDI | CV | Trig | Saved | Tests | Recommended | Exclusion |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| LEVEL | `level` | continuous | 0–1; 0.5 | Y | Y | Y (1) | Y | — | — | P, S | MC-01, RT-38 | D: `master.level_cv_in`, attenuating only (OD-4) | — |
| MASTER IN | `master.audio_in` | audio input | normalled to `mixer.mix_out` (A45) | Y | Y | — | — | — | — | patch | RT | — | — |
| Ceiling, guard, safety clip | fixed | protection | — | — | — | — | — | never | never | — | PX, PI | — | X: output protection |

### 2.13 Global controls

| Control | Kind | SA | PI | Host | MIDI | CV, Trig | Saved | Tests | Exclusion |
|---|---|---|---|---|---|---|---|---|---|
| PANIC | safety action | Y | Y | — | CC 120, never restored as a mapping (MC-08) | never | — | PX, PI, PT | X: safety |
| LEARN | UI mode | Y | Y | — | — | never | the map | MC, PU-05 | X: configuration |
| Patches: CLEAR, NEW, WILDBAND | destructive structure | Y | Y | — | — | never | — | PG, DQ-12 | X: destructive, user only |
| A cable's DEPTH | per cable, −1 to +1 | Y (`depth`) | Y | — | — (a registered gap: "MIDI control of a cable's depth") | — | patch (`cableDepths`, `patch`) | CV-02, CV-03, DepthCheck | D: a MIDI target for the selected cable (later) |
| The audio device | configuration | Y | — | — | — | never | S (`audio`) | — | X: configuration |

### 2.14 The registry, by module

Read from `src/Patch.h`: 83 ports.

| Module | Outputs | Inputs |
|---|---|---|
| RADIO | audio, LEVEL, HITS (CV), HIT> (trigger) | — |
| LOCAL | audio | — |
| MIC | audio, LEVEL, HITS, BRIGHT (CV), HIT> (trigger) | — |
| VOICE (`resonator.`) | OUT | IN, WET (audio); PITCH, SHAPE, TONE, STRIKE, DRIFT, FEEDBACK (CV) |
| RINGS | OUT, ODD, EVEN | IN |
| LOOP | OUT | IN (audio); PLAY (trigger) |
| KORUPT | MIXED, SQUARE, OSC, SUB (audio); LOCK, TRACK, GLITCH (CV) | IN |
| DISSOLVE, DISSOLVE B, REFERENCE | OUT each | IN each |
| VOICE WET | OUT | ENGINE, REF |
| ROOM (`space.`) | FILTER, DELAY, REVERB | FILTER, DELAY, REVERB (audio); 9 CV |
| MIXER | MIX | IN 1–4 |
| MASTER | — | IN |
| S&H | HOLD (CV), TRIG (trigger) | SIGNAL (CV), TRIG (trigger) |
| DRIFT | A, B, C (CV); A>, B> (trigger) | — |
| DRIFT A, DRIFT B | — | IN, SPEED, RANGE, OFFSET, MIX (CV) each |

Totals:
- **Outputs, 37:** 20 audio, 12 CV, 5 trigger.
- **Inputs, 46:** 18 audio, 26 CV, 2 trigger.
- Of the 26 CV inputs, 23 move a control. The other three are signals: `sh.signal_in`, `drift_a.in`, `drift_b.in`.

### 2.15 Planned modules (not built)

| Module | Registered | Controls and ports | Coverage requirement |
|---|---|---|---|
| RADIO B | a second receiver, off by default (MODULATION-AND-PATCH-FIELD.md) | `radio_b.next_in`, `radio_b.prev_in` (R). Its tuner, outputs and RECEIVE are not registered | NEXT and PREV triggers (TG-04 to TG-12). Its continuous controls, when specified, follow this audit's law. **Not started, as instructed** |
| GLUE | owner-approved 2026-12-03 ([GLUE.md](GLUE.md)) | parameter `glue`, `glue.amount_cv_in` (R) | CV, host and MIDI, from the start; after GC-2 |
| WORLD (FIELD, MOTION) | proposed ([PHONE-WORLD-BRIDGE.md](../PHONE-WORLD-BRIDGE.md)) | 17 CV sources and one audio output (§8.2) | Sources only: no destinations proposed |
| SENSE | proposed | calibration utilities | Calibration is configuration: never a destination |
| EARSHOT | the MIC's rename | MIC's ports, IDs unchanged (`room.`) | — |

## 3. Modulation coverage

### 3.1 The count

There are **49 continuous controls:**
- the 45 continuous host parameters (the 50 less MODEL and the four MUTEs);
- three settings of the patch: DISSOLVE A WET, DISSOLVE B WET and VOICE WET LEVEL;
- STRIKE, which has no knob.

**23 have a CV input:**
- PITCH, SHAPE, TONE, STRIKE, DRIFT, FEEDBACK;
- ROOM's nine;
- DRIFT A's and B's four each.

**26 have none:**

| Module | Without CV | Eligible | Owner decision |
|---|---|---|---|
| KORUPT | LEVEL, SQUARE, OSC, SUB, RATE | 5 | — |
| LOOP | LEVEL, SPEED, SIZE, DENSITY, SCAN | 5 | (SPEED's stop band, OD-7; SIZE's mode boundary, OD-6) |
| Mixer | LEVEL 1–4, PAN 1–4 | 8 | — |
| VOICE | MIX (BLEND) | 1 | COUPLE (OD-3) |
| RADIO | STATIC | 1 | TUNE (OD-2) |
| DISSOLVE A, B; VOICE WET | WET A, WET B, LEVEL | 3 | (VOICE WET LEVEL's scale, OD-8) |
| Master | — | 0 | LEVEL (OD-4) |
| **Total** | **26** | **23** | **3** |

**Excluded: none.** No continuous control is excluded to save sockets. The three owner decisions concern how a CV should act on them, not whether to count them. The stepped choices KORUPT had CV for in the original add two more destinations (§3.3).

### 3.2 The proposed law

The law is **L0, as ROOM's nine and DRIFT's four have it today** (`src/Engine.h`; RM-15, DQ-14):

```
s     = clamp (Σ depth_i × source_i, −1, +1)            // up to 4 cables, each depth −1 .. +1 (D2, D4)
value = clamp (knob + COUPLE × s, min, max)              // in the control's own units, once
```

- `s` is smoothed by the input's 20 ms (`aMod`), then by the destination's own smoothing.
- It is evaluated once per control interval (16 samples).
- A full-scale cable at COUPLE 1 moves a 0–1 control over its whole range. On DRIFT MIX's −1 to +1 range it moves half of it, as today (`src/Engine.h:1235`).

**Each proposed destination takes L0 unless listed here:**

| Destination | Proposed ID | Law | Range, clamp | Smoothing | Why it differs |
|---|---|---|---|---|---|
| STATIC | `radio.static_cv_in` | L0 | 0–1 | the tuner's | — |
| MIX (VOICE BLEND) | `resonator.mix_cv_in` | L0 | 0–1 | `aMod`, then the blend's | — |
| KORUPT LEVEL, SQUARE, OSC, SUB, RATE | `korupt.*_cv_in` | L0 in the knob's units, before KORUPT's laws (gain 0.02 + 1.72x, the pot law, RATE's) | 0–1 | KORUPT's (as its knobs) | The original's law is knob + V/10, so 5 V moves 0.5. At depth 0.5 and COUPLE 1, L0 gives the original's span |
| KORUPT OSC and SUB programs | `korupt.osc_program_cv_in`, `korupt.sub_program_cv_in` | **stepped:** round (choice + COUPLE × s × 7), with a hysteresis of ¼ step | 0–7 | none: a step at a control interval | The original's law is round (knob + V × 7 / 10), so 5 V moves 3.5 steps. OD-5 |
| LOOP LEVEL | `loop.level_cv_in` | L0 | 0–1 | LOOP's | — |
| LOOP SPEED | `loop.speed_cv_in` | L0 in the knob's units, before M1 | 0–1 | LOOP's | A CV crossing 0.5 ± 0.01 stops LOOP there, as the knob does. Keep (recommended) or skip the stop band (OD-7). The original's Vari-Speed CV was bipolar ±0.5 per 4 V |
| LOOP SIZE | `loop.size_cv_in` | L0, with a hysteresis on the plain-to-grain boundary (enter grains above 0.015, return below 0.005) | 0–1 | LOOP's | A CV wobbling around 0.01 would switch N1's plain loop and the grains every interval (OD-6) |
| LOOP DENSITY, SCAN | `loop.density_cv_in`, `loop.scan_cv_in` | L0 | 0–1 | LOOP's | — |
| Mixer LEVEL N | `mixer.level_N_cv_in` | L0 in the knob's units, before (x / 0.75)² | 0–1 | the mixer's | Knob and CV act in the same perceptual units |
| Mixer PAN N | `mixer.pan_N_cv_in` | L0, bipolar about the knob | 0–1 | the mixer's | — |
| DISSOLVE A, B WET | `dissolve.wet_cv_in`, `dissolve_b.wet_cv_in` | L0 | 0–1 | `aMode` (as the setting) | — |
| VOICE WET LEVEL | `voice_wet.level_cv_in` | L0 in its units (s = 1 moves 1 of 0–4, as DRIFT's MIX) | 0–4 | `aMode` | Its range is not 0–1. Scaled to the span instead (OD-8)? |
| TUNE | `radio.tune_cv_in` | **within the current slot only:** the detune moves by up to half a slot either way; never into another slot | the slot | the tuner's | Crossing a slot changes the station, which is a network request. NEXT and PREV are the station triggers (OD-2) |
| COUPLE | `resonator.couple_cv_in` | knob + s (**not** × COUPLE) | 0–1 | `aMod` | COUPLE scales every cable. Its own cable must not scale itself (OD-3) |
| Master LEVEL | `master.level_cv_in` | **attenuating only:** knob × clamp (1 + COUPLE × s, 0, 1) | 0 to the knob | the master's | The knob stays the user's loudness ceiling, before the fixed protections (OD-4). L0 instead would let a cable raise it to 1 |

Every new destination needs the following:
- the same PANIC behaviour as today's CV inputs (none: a CV starts no sound by itself);
- no allocation (as KR-10);
- a check that a full-scale cable reaches the clamp and never passes it (as DQ-16).

### 3.3 Discrete controls as destinations

- **KORUPT's OSC and SUB programs:** stepped CV, as in the original (above).
- **KORUPT's roots, its SUB source and its loop mode:** the original has no CV for them, and none is proposed.
- **MODEL:** a step trigger at most (OD-12), not a CV. Whether a model change is click-free is not established.
- **The processor switches and the voicing modes stay the user's (OD-14).** These are KORUPT, ROOM and its three sections, DISSOLVE A and B, FEEDBACK mode and DRIFT mode. They change the patch's structure or voicing, and do not act as a performance gesture.

## 4. Host automation and MIDI

- **Host automation:** 45 of the 49 continuous controls.
  - The four without are STRIKE (CV only, by design) and the three settings of the patch.
  - Settings of the patch are saved with the patch, not automated. Making them host parameters would go through GC-1 to GC-4 (hint 8). This is not proposed: OD-20 proposes MIDI targets instead.
- **MIDI, continuous:** 45 of 49, the same 45.
- **MIDI, discrete:** 17 targets of 32 musical discrete controls.
  - **The 17:** PREV, NEXT, the 6 stations, LOOP's 5 actions, the 4 MUTEs.
  - **The other 15:**
    - MODEL;
    - ROOM CLEAR;
    - OVERDUB (registered, LD16);
    - KORUPT's 5 choices;
    - the 7 processor switches: KORUPT, ROOM, FILTER, DELAY, REVERB, DISSOLVE A, DISSOLVE B.
  - **Proposed:** MODEL (OD-12), ROOM CLEAR (OD-23), OVERDUB (LD16, OD-15).
- **The MIDI target index is an `int8_t`:** 62 targets today, at most 127. The proposals add 3 to 6. GLUE adds 1, and RADIO B's own are unregistered. All fit.

## 5. Discrete actions and triggers

| Action | Today | Class | Recommendation |
|---|---|---|---|
| LOOP slice (the PLAY gate) | **Y** `loop.play_in` | autonomous; starts sound, so PANIC holds it | built (A69, A70) |
| S&H sample | **Y** `sh.trigger_in` | autonomous; moves a value | built (A67) |
| **LOOP NEXT** | R `loop.next_in` | autonomous; moves the position; starts nothing (§5.1) | **mandatory**; first in the sequence |
| LOOP MARK | R `loop.mark_in` | autonomous; changes the splices, not the audio. The editor can undo it | build with NEXT (OD-10) |
| RADIO NEXT, PREV | R `radio.next_in`, `radio.prev_in` | autonomous within the loaded list; a network fetch, rate-limited; never RECEIVE | registered by the owner; **not started**, as instructed |
| ROOM CLEAR | R `space.clear_in` | autonomous; empties ROOM's tails, no user data | registered (D20, a later round) |
| DRIFT A, B reseed | R `drift_X.reseed_in` | autonomous; changes a trajectory | registered (D20); the standalone must save seeds first |
| STRIKE (as a trigger) | — (a trigger output cannot reach `resonator.excite_cv_in`) | autonomous; starts sound, so it needs a PANIC rule | P `resonator.strike_in` (OD-11) |
| MODEL step | — | D: a structural voicing change | OD-12 |
| MUTE 1–4 | — | D: gates (level, not toggles) | OD-13 |
| OVERDUB | — | D: a setting; starts nothing | OD-15 (MIDI target recommended; gate optional) |
| LOOP PLAY (transport) | — | the user's (N4; D14 (B)) | none |
| LOOP CAPTURE | — | **destructive** (replaces the loop off OVERDUB) | user only (OD-15) |
| LOOP CLEAR | — | **destructive** (empties the loop; no undo) | user only (OD-15) |
| KORUPT, ROOM, sections, DISSOLVE A/B on | — | structure | user only (OD-14) |
| Patch CLEAR, NEW, WILDBAND | — | **destructive** | user only |
| RECEIVE | — | **privileged** (network authorization) | **never** a destination (owner) |
| MIC enable, permission | — | **privileged** (privacy) | **never** (owner) |
| PANIC | — | **safety** | **never** (owner) |
| LOCAL restart | — | the PANIC-recovery gesture | never |
| LEARN, the audio device, station addresses, VINTAGE, ENGINE/DRY/REFERENCE | — | configuration or listening comparison | never |

**Autonomous-eligible actions with a trigger input: 2 of 10** (20.0 %).
- **The 10:** the slice, the S&H, LOOP NEXT, LOOP MARK, RADIO NEXT, RADIO PREV, ROOM CLEAR, two reseeds, and STRIKE.
- **Awaiting a decision, and up to 7 more trigger inputs:** MODEL, the four MUTEs, OVERDUB and CAPTURE.

### 5.1 `loop.next_in`: the mandatory contract (proposed for the owner's approval)

**Read in `src/Loop.h` (`next`, `shiftImmediate`, `act`) and `src/Engine.h` (lines 1342–1372). Untested as a trigger.**

**The port**

| | |
|---|---|
| ID, label | `loop.next_in`, NEXT |
| Type | trigger input |
| Cables | one, with no depth (D12), from any trigger output (D9 (b)) |
| Order | appended after `loop.play_in`: the 47th input |
| Capacity | fits today's mask |

**Events**
- Each rising edge is one NEXT.
- Edges at least **20 ms** apart, as the slice trigger's (D11). A sooner edge is dropped, never queued (C5.3, C5.4).

**By LOOP's state**

| State | What a NEXT does |
|---|---|
| EMPTY | Nothing. `shiftImmediate` does nothing without splices |
| STOPPED | The next splice, wrapping; the position goes to its start. **No sound:** `next()` never sets `playing_` (the original's comment: "This also works when stopped"). So **no PANIC hold is needed**. Recommended: not held, as the S&H's (PR-6) |
| PLAYING, the plain loop (SIZE < 0.01), declicking | The shift waits for N3's fade (`pendingNext_`). NEXTs arriving during that fade are absorbed into the one shift |
| PLAYING, grains | Immediate |
| CAPTURING, OVERDUBBING | **Recommended: dropped,** as the slice trigger's (C7). The user's NEXT ends a layer (`endCapture`). A patched NEXT should not end the user's recording |
| A one-shot from the slice trigger | The user's NEXT ends a one-shot, so LOOP plays on (LT-09: NEXT is "the player's"). **Recommended: a patched NEXT moves the splice and leaves the one-shot to end at its gene,** so that a trigger never turns a slice into continuous playback (OD-9) |

**Order and bookkeeping**
- In one control interval, after the user's actions (CLEAR, CAPTURE, MARK, NEXT, PLAY) and **before the slice trigger**. A NEXT and a slice event in the same interval play the new splice.
- Not a PLAY (`loopStarts` unchanged). Not saved. Its cable is saved by the port's ID.

**Tests to write first, and see fail (proposed LT-10 to LT-16)**
- One edge gives one shift; edges 19 ms apart give one.
- STOPPED moves and stays silent.
- EMPTY does nothing.
- CAPTURING and OVERDUBBING drop it.
- In a one-shot, per OD-9.
- After PANIC, silence stays.
- With a slice event in the same interval, the new splice plays.
- The cable is saved and loaded by its ID.
- Plus RT-06's exhaustive edits over the registry.

**`loop.mark_in` (OD-10)** follows the same rules:
- MARK is refused while recording (`markAt`).
- At 16 splices (S2), a further MARK is to be verified, since it was not read.

## 6. What the matrix says about the owner's focus

| Area | Today | Gap |
|---|---|---|
| KORUPT LEVEL, SQUARE, OSC, SUB, RATE | MIDI and host: yes. CV: none | 5 CV inputs, plus 2 stepped program CVs |
| LOOP LEVEL, SPEED, SIZE, DENSITY, SCAN | MIDI and host: yes. CV: none | 5 CV inputs. SPEED and SIZE each have one boundary to settle (OD-6, OD-7) |
| DISSOLVE | It borrows six voice controls, and has CV through them. Its WETs are patch settings: no CV, MIDI or host | WET A and B as CV (and MIDI, OD-20). Its own controls are an owner decision (OD-16) |
| Resonator controls | 5 knobs and STRIKE: CV, MIDI, host | STRIKE as a trigger (OD-11); MODEL without MIDI (OD-12) |
| VOICE blending | MIX: MIDI and host, no CV. VOICE WET LEVEL: none | 2 CV inputs (OD-8) |
| Mixer LEVEL, PAN | MIDI and host, no CV | 8 CV inputs; MUTE gates on OD-13 |
| Tuner and STATIC | MIDI and host, no CV | STATIC: CV. TUNE: OD-2. Stations by NEXT and PREV (registered) |
| LOCAL | Nothing to modulate | OD-22 |

## 7. Parity with the original modules (Tapestry for VCV Rack, `48517c8`)

**Classes**

| Class | Meaning |
|---|---|
| **Implemented** | Carried over |
| **Omitted** | Not carried, by a recorded decision with a reason |
| **Omitted, no reason** | Recorded as not carried, with no reason given |
| **Deferred** | Not carried, with a registered plan or ID |
| **Overlooked** | Neither recorded nor registered |

Nothing is ported in this audit.

### 7.1 KORUPT (the original's Korupt)

| The original | WILDBAND | Class | Basis |
|---|---|---|---|
| AUDIO in (±5 V, ÷5, clamped ±1.5) | `korupt.audio_in` | implemented | [KORUPT.md](../p1/KORUPT.md) |
| SQUARE MIX, OSCILLATOR MIX, SUBHARMONIC MIX, LEVEL, RATE | the five knobs | implemented | KR-06 |
| OSCILLATOR PROGRAM, OSCILLATOR ROOT, SUBHARMONIC PROGRAM, SUBHARMONIC ROOT, FREQ MOD MODE | `korupt.oscProgram`, `oscRoot`, `subProgram`, `subSource`, `mode` | implemented | KR-07 |
| SQUARE MIX CV, OSCILLATOR MIX CV, SUBHARMONIC MIX CV, RATE CV (knob + V/10, clamped 0–1) | none | **deferred** | KORUPT.md: "CV inputs are not ported (the patch field drives the controls)". This inventory: "destinations for KORUPT's continuous controls", open for P2. No IDs were registered: now proposed (§3.2) |
| SUBHARMONIC PROGRAM CV, OSCILLATOR PROGRAM CV (round (knob + V × 7 / 10)) | none | **deferred** | as above |
| LEVEL CV, ROOT CVs, MODE CV | none in the original either | — | LEVEL CV is proposed beyond the original (the owner's list) |
| AUDIO, SQUARE, SUBHARMONIC, OSCILLATOR, LOCK outputs | `korupt.mixed_out`, `square_out`, `subharmonic_out`, `oscillator_out`, `lock_out` | implemented, plus TRACK and GLITCH | KP-1 |
| Polyphony | mono | **omitted** | KORUPT.md: "Mono; the module's polyphony … not ported" |

### 7.2 LOOP (the original's Tapestry)

| The original | WILDBAND | Class | Basis |
|---|---|---|---|
| GENE SIZE, VARI-SPEED, MORPH, SLIDE | SIZE, SPEED, DENSITY, SCAN (C1, M1 corrected) | implemented | LOOP.md §11.6 |
| Their CV inputs and the three attenuverters (GENE SIZE ±8 V, VARI-SPEED ±4 V, MORPH 5 V, SLIDE 8 V) | none | **deferred** | LOOP.md §11.6, "CV inputs for the five: No". This inventory: "no modulation inputs until P2". No IDs: now proposed. An attenuverter's role is a cable's depth |
| S.O.S. (Mix) knob and its CV | none (Mix fixed at 1) | **omitted** | LOOP.md §11.6: "LOOP outputs its playback only" |
| ORGANIZE and its CV (a splice chosen by voltage) | none (inert at 0) | **omitted** | LOOP.md §11.6: "The editor selects a splice by click instead". OD-17 asks whether a CV splice select is wanted after all |
| AUDIO IN and OUT, L and R | `loop.audio_in`, `loop.audio_out` | implemented | — |
| PLAY gate | `loop.play_in`, the slice trigger | implemented, as the owner redefined it (D14 (B)) | A69 |
| REC button and gate | CAPTURE (button, MIDI); no gate | button implemented; gate **omitted** | This inventory: "CAPTURE's arming is never a modulation destination" |
| SPLICE button and gate | MARK (button, MIDI); `loop.mark_in` | button implemented; gate **deferred** | registered |
| SHIFT button and gate | NEXT (button, MIDI); `loop.next_in` | button implemented; gate **deferred, now mandatory** | registered; the owner, 2026-12-11 |
| CLEAR SPLICES button and gate (deletes every marker, keeps the audio) | none. The editor removes markers one at a time; CLEAR empties the loop | button **omitted, no reason** ("Partly", LOOP.md §11.6); gate **overlooked** | Read in the original's `Tapestry.cpp` (`deleteAllMarkers`). No WILDBAND record of the gate |
| SPLICE COUNT TOGGLE button and gate (4, 8, 16) | 16, fixed | **omitted** | S2 |
| OVERDUB toggle | OVERDUB | implemented | LD12 |
| CLK input (clock sync, time stretch) | none | **omitted, no reason** | LOOP.md §11.6 |
| CV OUTPUT (an envelope, 0–8 V) | none | **omitted, no reason** | LOOP.md §11.6. OD-17: a cheap CV source |
| EOSG (end-of-splice gate, a 10 V pulse) | none | **omitted, no reason** | LOOP.md §11.6. OD-17: a natural trigger output, for example clocking the S&H at each splice |
| Auto-level | none | **omitted, no reason** | LOOP.md §11.6 |
| The expander's bitcrusher and filter (7 parameters, 6 CV inputs) | none | **omitted, no reason** | LOOP.md §11.6 |
| Reels: save, load, 32 reels | none | **omitted** | LP-13: nothing of LOOP's audio is saved |

### 7.3 DRIFT (the original's Drift)

| The original | WILDBAND | Class | Basis |
|---|---|---|---|
| OFFSET, SPEED, RANGE, MIX | `drift_X.*` (twice) | implemented | DQ-01–07 |
| SIGNAL input | `drift_X.in` | implemented | DQ-10 |
| CV output (±10 V) | `drift.a_out`, `drift.b_out` (±2, A69) | implemented | DQ-15, DQ-16 |
| No CV inputs for the controls | SPEED, RANGE, OFFSET, MIX CV inputs | beyond the original | C3 |
| No trigger outputs | A>, B>; output C | beyond the original | D5, D10 |
| Lights; the random, mixed and activity results | none | **omitted** | DRIFT-AUDIT.md: "The owner's A, B and C supersede them (C3.4)" |
| No reseed | `drift_X.reseed_in` | beyond the original; deferred | D20 |

DRIFT is the only one of the three with complete parity.

## 8. Capacity and architecture

### 8.1 The limits in the source

| Limit | Where | Today | Its role |
|---|---|---|---|
| Inputs ≤ 64 | `using Mask = uint64_t; static_assert (kNumInputs <= 64)` (`src/Patch.h`) | 46 | One bit per input in plans, hearing sets and `Legacy::normalsOff` |
| Ports ≤ 127 | `static_assert (kNumPorts <= 127)`; `Connection { int8_t from, to }`, `int8_t source[kNumInputs][kMaxFanIn]` | 83 | A port's index in a cable and a plan |
| Cables ≤ 64 | `Graph::kMaxConnections` | the WILDBAND patch uses 22 | One explicit patch |
| Cables per input | `kMaxFanIn` = 4 (audio, CV); 1 (trigger) | — | Per input |
| Steps, nodes ≤ 64 | `static_assert (kNumSteps <= 64 && kNumNodes <= 64)` | 15 steps, 20 nodes | The plan |
| MIDI targets ≤ 127 | `static_assert (kNumTargets <= 127)` (`src/Instrument.h`) | 62 | `ccMap`, `noteMap` |
| Host parameters | GC-1 to GC-4 | 50 | Appended only, a hint each |

### 8.2 The projection

The tiers are cumulative.

| Tier | Adds | Inputs | Outputs | Ports |
|---|---|---|---|---|
| Today | — | 46 | 37 | 83 |
| 1. Mandatory, registered and eligible | `loop.next_in`; `loop.mark_in`, `radio.next_in`, `radio.prev_in`, `space.clear_in`, two reseeds; the 23 eligible CV inputs; KORUPT's 2 program CVs; `resonator.strike_in` | **79** | 37 | 116 |
| 2. The owner's optional items | TUNE, COUPLE, master LEVEL CV (OD-2–4); MODEL step, 4 MUTE gates, an OVERDUB gate, a CAPTURE gate (OD-12, 13, 15); LOOP's envelope and end-of-splice outputs, a GLITCH trigger (OD-17) | **89** | **40** | **129** |
| 3. Planned modules | RADIO B: 2 trigger inputs; 4 outputs, assumed to mirror RADIO A's (not registered). GLUE: 1 CV input | **92** | **44** | **136** |
| 4. WORLD | 17 CV outputs (MAG X, Y, Z, FIELD, CHANGE; ACCEL X, Y, Z, MOTION; ROT X, Y, Z; TILT, ROLL, PITCH; PRESSURE, PRESSURE CHANGE) and FIELD NOISE (audio) | 92 | **62** | **154** |

**What must change before the inventory is built:**
1. **The input mask.**
   - Tier 1 passes 64 inputs at the 19th new input.
   - `Mask` must widen to 128 bits: two words, or `std::bitset<128>`, kept allocation-free.
   - Its users: 16 lines in `src/Patch.h`, 8 in `src/Migrate.h` and 3 in `src/Engine.h`. One of them, `src/Migrate.h:160`, shifts the mask as an integer (`>> … & 7`) and must be rewritten.
   - **No saved format changes:** `normalsOff` is saved as `off|<port ID>` (`src/Migrate.h:53`), and cables by their ports' IDs.
2. **The port index.**
   - Tier 2 passes 127. `int8_t` in `Connection`, the plan's `source` and its `order` must widen to `int16_t`.
   - The plan grows from 4 to 8 bytes per input, about 0.7 KB at 92 inputs.
   - Again no saved format changes.
3. **The cable limit.**
   - 64 is enough for the patches played so far: WILDBAND's uses 22.
   - It is not enough for a patch that uses the instrument: 49 continuous destinations, the audio routing and the triggers come to about 90 cables.
   - Recommended: 128, with PU-08's "largest valid configuration" check moved to the new limit (OD-19).
4. **Unchanged:** steps and nodes (20 nodes of 64, about 23 with RADIO B, GLUE and WORLD); MIDI targets (62, about 70 projected, of 127).

### 8.3 Real-time cost

- **Today's work per input:** each CV input sums at most four cables once per control interval (16 samples), clamps, and feeds one smoother.
  - The work grows with the number of cables, not of sockets.
  - Even 128 cables come to a few hundred multiply-adds per 16 samples.
- **Each new destination adds:**
  - one smoother per sample, about 30 one-pole updates in all;
  - one trigger edge detector per interval.
  - Together this is negligible beside the resonator, the reverb and LOOP. It is an estimate, not a measurement.
- **The real-time risks are behavioural, and are tested per destination:**
  - LOOP's mode boundaries (OD-6, OD-7);
  - KORUPT's stepped programs (OD-5);
  - a TUNE that could fetch (OD-2);
  - the mixer and master at audio-rate modulation, against the existing smoothers;
  - no allocation in any of them (as KR-10).
- **Building the plan** iterates the inputs: its cost grows linearly. Where it runs is unchanged.

### 8.4 Saved state

- **Cables, depths and broken normals** are saved by port ID, so new ports move nothing.
- **Trigger inputs** carry no state.
- **New MIDI targets** are saved by name (`midiTargets`) and appended, so no existing mapping is re-pointed (GC-2 holds).
- **No new host parameter is proposed.** If OD-20 chose host parameters over MIDI targets, they would follow GC-1 to GC-4 (hint 8, migration defaults).
- **The standalone must save `drift_a.seed` and `drift_b.seed`** before a reseed exists (§2.10).
- **An older build** reading a patch with the new ports drops those cables, as it drops any unknown ID. This is to be confirmed by a test when the first new port lands.

### 8.5 The development patch field

- The patch bay shows the 83 sockets today. The tiers take it to 116–154.
- That is a layout question for the patch field (grouping, paging or collapsing per module). **It is not a limit on the inventory** (the owner's rule), and **no UI redesign is proposed here.**

## 9. Proposed implementation sequence

Each step is written test-first, as A66 to A70 were, and is the owner's to start:

1. **`loop.next_in` (mandatory) and `loop.mark_in`.**
   - §5.1's contract, after OD-9 and OD-10.
   - It fits today's capacity (48 inputs).
2. **Capacity, with no behaviour change.**
   - 128-bit input mask, 16-bit port index, 128 cables (OD-19).
   - RT-06 exhaustive, PU-08 at the new limits, and every existing check unchanged.
3. **KORUPT's five CV inputs and two program CVs; LOOP's five CV inputs** (OD-5, OD-6, OD-7).
4. **The voice and the mixer:**
   - STATIC, MIX, the mixer's eight, DISSOLVE A and B WET, VOICE WET LEVEL;
   - then TUNE, COUPLE and the master LEVEL as decided (OD-2 to OD-4, OD-8).
5. **Triggers and MIDI:**
   - STRIKE's trigger (OD-11), `space.clear_in`;
   - the standalone saving DRIFT's seeds, then the reseed triggers;
   - MIDI targets for MODEL, ROOM CLEAR and OVERDUB;
   - the MUTE and MODEL triggers as decided (OD-12, OD-13, OD-23).
6. **RADIO NEXT and PREV:** already registered and sequenced by the owner. Not started.
7. **LOOP's parity outputs** (envelope, end of splice), if OD-17 asks for them.
8. **Later:** RADIO B, GLUE, WORLD, each with its coverage from the start.

The order follows the owner's focus: LOOP NEXT first, then KORUPT and LOOP. Capacity comes second so that no later step stops at 64. Each step ends in the regression checks of the A70 run plus its own.

## 10. Decisions for the owner

| # | Decision | Recommended |
|---|---|---|
| OD-1 | Accept this inventory and L0 (§3.2) for the 23 eligible CV destinations | Yes |
| OD-2 | TUNE: CV within the current slot only; across slots; or none | Within the slot |
| OD-3 | COUPLE: a CV input, not scaled by COUPLE; or none | The input |
| OD-4 | Master LEVEL: attenuating only; L0; or none | Attenuating only |
| OD-5 | KORUPT's programs: full range per unit with a ¼-step hysteresis; or the original's 3.5 steps per 5 V, without hysteresis | Full range, with hysteresis |
| OD-6 | LOOP SIZE: a hysteresis on the plain-to-grain boundary under CV | Yes |
| OD-7 | LOOP SPEED: the stop band under CV kept as the knob's; or skipped | Kept |
| OD-8 | VOICE WET LEVEL (0–4): CV in its units (as DRIFT's MIX); or scaled to the span | In its units |
| OD-9 | `loop.next_in`: (a) in a one-shot, moves the splice and the one-shot still ends; (b) dropped while capturing or overdubbing; (c) 20 ms; (d) not held by PANIC | (a) to (d) as stated |
| OD-10 | `loop.mark_in` built with NEXT, under the same rules | Yes |
| OD-11 | STRIKE as a trigger input, `resonator.strike_in`: a fixed-strength pluck, held by PANIC as the slice trigger is | Yes |
| OD-12 | MODEL: a MIDI target; a step trigger only if model changes prove click-free | The MIDI target now; the trigger after a measurement |
| OD-13 | MUTE 1–4 as gate inputs (level, not toggle) | Owner's call; no recommendation |
| OD-14 | Processor switches and voicing modes stay the user's: no triggers | Yes |
| OD-15 | CAPTURE and CLEAR stay user-only. OVERDUB becomes a MIDI target (LD16), with no gate | Yes |
| OD-16 | DISSOLVE A and B: keep borrowing the voice's controls; or give them their own parameters and CV inputs (new DSP parameters, beyond this audit) | Keep, revisit after P2 |
| OD-17 | LOOP's parity items. Recommended: an envelope CV output and an end-of-splice trigger output. Confirmed omissions: ORGANIZE's CV, the clock, CLEAR SPLICES, the expander | Add the two outputs; confirm the omissions |
| OD-18 | KORUPT stays mono | Yes |
| OD-19 | Widen the input mask, the port index and the cable limit, as step 2 | Yes |
| OD-20 | DISSOLVE A and B WET and VOICE WET LEVEL as MIDI targets (not host parameters) | Yes |
| OD-21 | The standalone saves DRIFT's seeds, before any reseed | Yes |
| OD-22 | LOCAL stays without controls | Yes, for now |
| OD-23 | ROOM CLEAR as a MIDI target | Yes |
| OD-24 | The sequence of §9 | Yes |

**Not decided here, and still open:**
- LI-01, RT-13, A47 and the RECEIVE/CC 120 gap.
- The formal acceptance of p2-modulation-1.
- Whether to clean up DRIFT's two names (the resonator's DRIFT and the DRIFT generators; D7).

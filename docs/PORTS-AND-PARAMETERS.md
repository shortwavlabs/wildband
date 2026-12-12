# WILDBAND — Ports and parameters: the inventory

One list, kept through development (owner, 2026-12-01): a change that adds, removes or re-ranges a port, a parameter, a trigger or a saved choice changes this file too. [Requirements](MODULATION-AND-PATCH-FIELD.md). **Checked against the source of `p2/explicit-patching` at `285b8f8`, whose code is the candidate p2-modulation-1's (`29a1a5c`), on 2026-12-11 (A71).** The complete control matrix, the coverage counts and the proposals: [p2/CONTROL-COVERAGE-AUDIT.md](p2/CONTROL-COVERAGE-AUDIT.md). Earlier checks: `p1/r8-convergence` (2026-12-01); ROOM's entries on `p1/room` and KORUPT's on `p1/korupt` (2026-12-04).

## What every entry records (owner, 2026-12-01)

Existing and future modules alike. An entry is complete when it states: a **stable identifier** (never renamed or reused) and the **module** that owns it; the **signal type** (audio, CV, gate/trigger) and **direction**; for a parameter, its **range and default**, its **migration default** (what a state saved without it restores) and its **host order**; **modulation polarity** and the **combination rule** when several sources meet (with bipolar depth per cable and fan-out of outputs); **smoothing and clamping**; the **modulation rates** it supports; the **audio channel configuration**; whether it is **saved** and whether a host may **automate** it; and what it is **normalled** to. Discrete musical actions have trigger inputs where they mean something. Network authorization, permissions and safety-critical configuration are never open to unrestricted modulation. The tables below are today's entries; the columns grow with them at the control-contract review.

## Ports (`src/Patch.h`)

IDs are what saved patches store: never renamed. Types: audio, CV, trigger and, since A74, gate: an input that acts for as long as a CV cable's level is high (the mixer's MUTEs). Each CV output declares its range; every one is unipolar, 0 to 1, bounded and smoothed by its source (D1, A66), but the sample-and-hold's HOLD OUT, bipolar (C4.1, A67). An audio or CV input takes up to four cables, a CV input hearing the sum of depth times source clamped to −1 to +1 (D2, D4, A66; one cable until A66); outputs fan out. **The trigger type (`PortType::Trigger`, A48) has ports since A67:** HITS's two trigger outputs (below), the sample-and-hold's, DRIFT's two (A68) and LOOP's slice trigger (A69). A trigger is one control interval at 1 (C5.1); a trigger input takes one cable, with no depth (D12), acts once per rising edge and drops, never queues, an edge sooner than its minimum interval (C5.3, C5.4); a cable never crosses types (D9). Since #43 the plug-ins have the patch bay too (MIC's sockets neutral there; [PLUGIN-UI.md](p1/PLUGIN-UI.md)).

| ID | Label | Direction, type | Meaning | Default cable |
|---|---|---|---|---|
| `radio.audio_out` | RADIO AUDIO | out, audio, stereo | The station, detuned; tuner static while it is being fetched | to `resonator.audio_in` |
| `local.audio_out` | LOCAL AUDIO | out, audio, mono | LOCAL, WILDBAND's internal generative source (owner, 2026-12-03); the code still labels it a test source | — |
| `radio.level_out` | RADIO LEVEL | out, CV | Slow level, −50 to −10 dBFS | to TONE and DRIFT, depth 1 |
| `radio.activity_out` | RADIO HITS | out, CV | Transient activity | to STRIKE, depth 1 |
| `room.level_out`, `room.activity_out`, `room.brightness_out` | MIC (to be EARSHOT) LEVEL, HITS, BRIGHT | out, CV | Microphone features; 0 when off, denied or stale (1.5 s). Shown as MIC since ROOM (below) took the name; the IDs keep `room.` | to FEEDBACK, PITCH, SHAPE, depth 1 |
| `radio.hits_trig_out`, `room.hits_trig_out` | HIT> (RADIO, MIC) | out, trigger | An event when that HITS rises, through STRIKE's detector: through 0.35 after falling below 0.2, at least 80 ms apart (C5.2, A67). From the same value as the HITS CV output, so held when it is (MIC by PANIC) | — |
| `resonator.audio_in` | IN | in, audio | Excites the resonator, DISSOLVE and REFERENCE | from RADIO AUDIO |
| `resonator.pitch_cv_in` | PITCH | in, CV | table below | |
| `resonator.shape_cv_in` | SHAPE | in, CV | | |
| `resonator.damp_cv_in` | TONE | in, CV | | |
| `resonator.excite_cv_in` | STRIKE | in, CV | | |
| `resonator.drift_cv_in` | DRIFT | in, CV | | |
| `resonator.feedback_cv_in` | FEEDBACK | in, CV | | |
| `space.cutoff_cv_in`, `space.resonance_cv_in`, `space.time_cv_in`, `space.repeats_cv_in`, `space.age_cv_in`, `space.delay_cv_in`, `space.size_cv_in`, `space.decay_cv_in`, `space.reverb_cv_in` | ROOM CUTOFF, RES, TIME, REPEATS, AGE, DELAY, SIZE, DECAY, REVERB | in, CV | One per ROOM control (RM-15): the knob plus COUPLE × depth × source, clamped to 0–1 once, then smoothed by ROOM (RM-05). Heard only while ROOM is on | — |
| `resonator.wet_in` | WET | in, audio | VOICE BLEND's wet side: MIX blends the voice's dry signal and what this input hears (A51) | the factory patches ([p2/ROUTING.md](p2/ROUTING.md)) |
| `dissolve_b.audio_in`, `dissolve_b.audio_out` | DISSOLVE B IN, OUT | in, out, audio | A second DISSOLVE, on its own switch: DISSOLVE A's controls, its drive fixed at 1 (STRIKE acts on A only) | the factory patches |
| `reference.audio_in`, `reference.audio_out` | REFERENCE IN, OUT | in, out, audio | An ordinary resonant filter into a feedback delay, for A/B listening | the factory patches |
| `voice_wet.engine_in`, `voice_wet.reference_in`, `voice_wet.audio_out` | VOICE WET ENGINE, REF, OUT | in, in, out, audio | The engine, and REFERENCE while its switch is on, × VOICE WET LEVEL | the factory patches |
| `radio.tune_cv_in`, `radio.static_cv_in` | RADIO TUNE, STATIC | in, CV | **Built in A72 (step 5).** **TUNE** (OD-2): moves the detune within the station's slot, by up to half a slot either way at full scale and COUPLE 1, and never past the slot's edge; the station stays the one the dial chose (NEXT and PREV select stations). No cable: the dial's own detune. **STATIC**: L0, the knob plus COUPLE × the cables' sum, 0–1; PANIC's mute of the static still holds until the gap closes (MD-22, MD-23) | |
| `radio.next_in`, `radio.prev_in` | RADIO NEXT, PREV | in, trigger, one cable | **Built in A74** ([the contract](p2/MODULATION-DESIGN-REVIEW.md), §6). An event moves the selection one station on or back in the list, wrapping, as the manual control does: TUNE moves, and is saved. At least 150 ms between events; sooner ones are dropped. RECEIVE off: nothing is asked for. RECEIVE on: the request waits until 1 s after the last one, and for at most 20 in any 60 s; the newest selection replaces one that waits. Never RECEIVE. Not held by PANIC. From any trigger output, RADIO's own HIT> included | |
| `resonator.mix_cv_in`, `resonator.couple_cv_in` | MIX, COUPLE | in, CV | **Built in A72 (step 5).** **MIX** (VOICE BLEND): L0, 0–1. **COUPLE** (OD-3): the knob plus the cables' sum, **not** × COUPLE, 0–1; the COUPLE it makes scales every other cabl. So with a cable in COUPLE's own input, its knob at 0 no longer silences every other cable; RM-15's rule holds while that input is empty. PANIC: COUPLE's input recovers by itself, and STRIKE stays held until the user restarts a source (D21; MD-19, MD-25) | |
| `dissolve.wet_cv_in`, `dissolve_b.wet_cv_in`, `voice_wet.level_cv_in` | DISSOLVE A WET, DISSOLVE B WET, VOICE WET LEVEL | in, CV | **Built in A72 (step 5; OD-20: CV now, host parameters once their production status is settled).** The wets: L0, 0–1, glided as the settings. **VOICE WET LEVEL** (OD-8): in its own units, the setting plus COUPLE × the sum, 0–4: a full-scale cable at COUPLE 1 moves it by 1 (MD-18, MD-21) | |
| `mixer.level_1_cv_in` to `mixer.level_4_cv_in`, `mixer.pan_1_cv_in` to `mixer.pan_4_cv_in` | LEVEL 1–4, PAN 1–4 | in, CV | **Built in A72 (step 5).** L0 in the knobs' units, LEVEL before its (x / 0.75)² law, PAN about the knob; 0–1 (MD-18, MD-21) | |
| `resonator.strike_in` | STRIKE (trigger) | in, trigger | **Built in A72 (step 6; OD-11).** One cable, from a trigger output. A rising edge plucks the resonator once, at one strength, 0.6 since A74 (`Engine::kStrikeTriggerVelocity`: what a full-scale hit into STRIKE's CV gives at COUPLE 0.6; 0.4, at first, was "too soft" in the owner's audition; provisional, for the next one), at least 80 ms apart (STRIKE's own), an earlier edge dropped. COUPLE does not scale it, as it scales no trigger input. Held by PANIC with STRIKE's cable until the user restarts a source (D21, PR-6): an edge while held is dropped, never queued (MD-27 to MD-29) | |
| `space.clear_in` | ROOM CLEAR | in, trigger | **Built in A72 (step 6; D20, OD-23).** One cable, from a trigger output; on DELAY's node. A rising edge is a press of CLEAR: it empties the delay and the reverb while ROOM runs, the same samples as the button in the same block (MD-30). 20 ms apart. It starts no sound, so PANIC holds nothing here (PR-6) | |
| `master.level_cv_in` | MASTER LEVEL | in, CV | **Built in A72 (step 5; OD-4).** Attenuating only: the knob × clamp (1 + COUPLE × the sum, 0, 1). The knob stays the loudness ceiling, before the fixed protections (MD-20) | |

TUNE, STATIC, MIX, COUPLE and the master's LEVEL read their inputs as they stood at the end of the previous control interval (16 samples), as DRIFT's inputs do (C2.8): these knobs are taken before the patch's sources run. The rest read the interval's own.

**The registry today: 126 ports.** 39 outputs (20 audio, 13 CV, 6 trigger) and 87 inputs (18 audio, 54 CV, 11 trigger, 4 gate). Of the 54 CV inputs, 51 move a control and three carry a signal (`sh.signal_in`, `drift_a.in`, `drift_b.in`). KORUPT's, LOOP's, the S&H's, DRIFT's and the routing's ports are in their sections below; the whole registry by module is in [the audit](p2/CONTROL-COVERAGE-AUDIT.md), §2.14. Limits in the source since A72 (OD-19): 128 inputs (the input mask), 32767 ports (a 16-bit index), 128 cables ([the audit](p2/CONTROL-COVERAGE-AUDIT.md), §8).

## What a full-scale source does (`Engine::updateTargets`)

Depth × COUPLE × source, depth −1 to +1 per cable, smoothed over 20 ms; evaluated every 16 samples, the resonator every 24 samples at 48 kHz (interpolated inside).

| Destination | Resonator, depth +1, COUPLE 1 | DISSOLVE, the same cable | Clamp |
|---|---|---|---|
| PITCH | +1 semitone | Time halved | Rings' note range; 0.03 to 1.6 s |
| SHAPE | Structure +0.35 | Echo to cloud +0.5 | 0 to 1 |
| TONE | Brightness +0.5 | Loop damping +3 octaves | 0 to 1; 60 Hz to 0.45 fs |
| STRIKE | The excitation's drive, 1 at rest, rises by up to 5 and is held at 3; meanwhile the steady excitation backs off by up to 70 % (Organic); a rise through 0.35 after below 0.2, at least 80 ms apart, plucks, as strong as its first 4 ms. Negative depth ducks and never plucks | Input drive, as the resonator | 0 to 3 |
| DRIFT | Position +0.5, or movement up to 4 times faster (slower when negative) | Spray +0.5 | 0 to 1 |
| FEEDBACK | Damping +0.3 | Regeneration +0.3 | 0 to 1; 0.95 |

## Parameters (the host's fifty; IDs and order frozen)

**Adding a host parameter (owner, 2026-12-03; [GLUE.md](p2/GLUE.md), GC-1 to GC-4).** These apply to every module, ROOM first:
- **Saved MIDI targets are stable first (GC-2).** The plug-in's `midiMap` stores target numbers, and PREVIOUS, NEXT and the stations are numbered after the parameters, so any new parameter would re-point them. They are replaced by stable semantic identifiers, or an explicitly versioned migration, before any parameter is added. Existing knob, navigation and station mappings keep their meaning, and an older build never reinterprets a newer mapping as an unrelated action.
- **Appended last (GC-1):** after every parameter established at the time, with a version hint above every hint shipped. No position or hint is reserved in advance.
- **An explicit migration default (GC-3):** restoring a state saved without the parameter sets it to that default, even in an instance set otherwise.
- **Both directions between versions (GC-4):** an older build ignores what it does not know.

**The fifty, by version hint:** 1, the ten (`tune` to `static`); 2, `model`; 3, ROOM's nine; 4, KORUPT's five; 5, LOOP's five; 6, the mixer's twelve; 7, DRIFT's eight. The table lists the first twenty-five; LOOP's, the mixer's and DRIFT's are in their sections. All fifty are MIDI targets, `model` since A72 (68 targets with PREVIOUS, NEXT, the six stations, LOOP's five actions and A72's six below). Since A72 a CV input moves each continuous one, TUNE, COUPLE, MIX, LEVEL, STATIC, KORUPT's five, LOOP's five and the mixer's among them (steps 3 to 5; [the audit](p2/CONTROL-COVERAGE-AUDIT.md), §3); KORUPT's two programs are stepped CV destinations.

**MIDI targets added in A72 (step 6; OD-12, OD-15, OD-20, OD-23).** Six, appended after DRIFT's eight (targets 62 to 67), so no saved target moves (GC-2). Saved by name, never by number: the plug-ins' `midiTargets` (`model`, `space.clear`, `loop.overdub`, `dissolve.wet`, `dissolve_b.wet`, `voice_wet.level`); format 1 (`midiMap`, 18 frozen names) cannot name them, so an older build ignores them (MT-4). The standalone's settings: `cc` and the name, and `notespace.clear`.

| Target | What a controller does | Learnt from |
|---|---|---|
| `model` (MODEL) | Picks the model in thirds: 0–42 the first, 43–85 the second, 86–127 the third. The host parameter follows (as a knob's: a host move since the last block wins). No trigger input (OD-12: not until model switching is click-free) | A press on the MODEL box while LEARN is on (the box still opens) |
| `space.clear` (ROOM's CLEAR) | An action, as the button: a controller rising through 64, or a note | The CLEAR button while LEARN is on (armed, not pressed) |
| `loop.overdub` (OVERDUB) | On from 64, off below (LD16) | The OVERDUB switch while LEARN is on (armed, left as it was) |
| `dissolve.wet`, `dissolve_b.wet`, `voice_wet.level` (the patch's three) | Their own units, 0 to 1 and 0 to 4 (OD-8), linear. Settings of the patch, not host parameters: the shell's timer (30 Hz) writes the last value into the patch, which is then held explicit, as the sliders do. PANIC resets no setting: a move made before it is still written | Its slider while LEARN is on |

OD-20's host parameters for the three wait for the owner to establish whether they stay production controls; adding them follows GC-1 to GC-4 above. MD-32 (plug-in) and MD-33 (standalone) check the six.


| ID | Range, default | What it is | Modulation input |
|---|---|---|---|
| `tune` | 0–1, 0.083 | Dial over six station slots; off-centre detunes | TUNE (A72: the detune within the slot) |
| `pitch` | 0–1, 0.33 | Note 36 to 84; DISSOLVE's time | PITCH |
| `shape` | 0–1, 0.40 | Rings' structure; echo to cloud | SHAPE |
| `tone` | 0–1, 0.60 | Rings' brightness; damping | TONE |
| `couple` | 0–1, 0.40 | Master depth of all CV cables | COUPLE (A72: the knob plus its input, not × COUPLE) |
| `drift` | 0–1, 0.20 | Position, or movement; spray | DRIFT |
| `feedback` | 0–1, 0.55 | Rings' damping (decay); regeneration | FEEDBACK |
| `mix` | 0–1, 0.70 | Dry to wet | MIX (A72) |
| `level` | 0–1, 0.50 | Output | MASTER LEVEL (A72: attenuating only) |
| `static` | 0–1, 0.50 | Tuner static | STATIC (A72) |
| `model` | 3 steps, modal | Rings' model (version hint 2) | none |
| `space.cutoff` | 0–1, 1.0 | ROOM's low-pass, 20 Hz × 1000^x | CUTOFF |
| `space.resonance` | 0–1, 0.2 | Its Q, 0.5 × 24^x; above Q 1.9 the output is scaled by 1.9/Q | RES |
| `space.time` | 0–1, 0.686 | The delay, 5 ms × 490^x (to 2.45 s) | TIME |
| `space.repeats` | 0–1, 0.35 | The delay's feedback; 1 holds | REPEATS |
| `space.age` | 0–1, 0.4 | Clean to worn: the delay's absorption and loop filter, the reverb's tone | AGE |
| `space.delay` | 0–1, 0.3 | The delay's equal-power crossfade | DELAY |
| `space.size` | 0–1, 0.45 | The reverb's size, 0.34 to 1.35 of Wyrd's lengths | SIZE |
| `space.decay` | 0–1, 0.45 | The reverb's decay, 1 to 30 s for 80 dB; 1 holds | DECAY |
| `space.reverb` | 0–1, 0.25 | The reverb's equal-power crossfade | REVERB |
| `korupt.level` | 0–1, 0.8 | KORUPT's output, × (0.02 + 1.72x): not silent at 0 | none |
| `korupt.square` | 0–1, 0.7 | The square's share of the mix, × (0.035x + 0.965x²) | none |
| `korupt.oscillator` | 0–1, 0.7 | The loop oscillator's share, the same law | none |
| `korupt.subharmonic` | 0–1, 0.7 | The subharmonic's share, the same law | none |
| `korupt.rate` | 0–1, 0.35 | The loop's speed: GLIDE 0.45 + 95x² Hz; VIBRATO 0.55 + 18x Hz | none |

**ROOM's nine** (docs/p1/ROOM.md, RM-14): version hint 3, after `model`; their defaults are also their migration defaults (a state or settings file without them restores these, ROOM off), provisional until the audition. Hosted order: the VST3 as declared above; the AU in JUCE's order (hint, then hashed ID), frozen in `tools/PluginCheck.cpp`: SIZE, TIME, CUTOFF, RESONANCE, REVERB, AGE, DECAY, DELAY, REPEATS. MIDI-learnable, saved by ID (`midiTargets`, `space.cutoff` …); format 1 (`midiMap`) cannot name them, so an older build never sees them.

**KORUPT's five** (docs/p1/KORUPT.md, KR-06): version hint 4, after ROOM's; upstream's defaults, which are also their migration defaults (KORUPT off). Hosted order: the VST3 as declared above; the AU in JUCE's order, frozen in `tools/PluginCheck.cpp`: LEVEL, RATE, SQUARE, SUB, OSC (names `KORUPT LEVEL` …). MIDI-learnable after ROOM's, saved by ID (`korupt.level` …, KR-09). No CV inputs yet: P2 built KORUPT's audio and CV outputs, not its control inputs. A71 proposes them, with the two program CVs of the original ([the audit](p2/CONTROL-COVERAGE-AUDIT.md), §3).

## Saved choices (not parameters: not automated, not modulated)

| Choice | Values, default for a new instrument | Standalone key | Plug-in state 3 |
|---|---|---|---|
| DISSOLVE's place: the older form of a patch since A51 (read once into cables, `src/Migrate.h`; written for older builds, RT-41; no control sets it) | off, instead, before, after, **half and half** | `dissolve` | `dissolvePlace` |
| FEEDBACK in the sympathetic strings | **as upstream**, damped at the output | `feedbackMode` | `feedbackMode` |
| DRIFT | **a position**, a movement | `driftMode` | `driftMode` |
| MIDI maps (standalone), RECEIVE's control (plug-ins and, since 2026-12-04, the standalone), stations, patch and depths (standalone) | | various | `receiveCc`, `receiveNote` (both formats; RECEIVE itself is never saved) |
| ROOM on/off ([ROOM.md](p1/ROOM.md), RM-16) | **off**; off for anything saved before ROOM | `space`; its nine as `paramCUTOFF` … and `ccCUTOFF` … | `space`; its nine as `space.cutoff` … |
| KORUPT on/off ([KORUPT.md](p1/KORUPT.md), KR-07) | **off**; off for anything saved before KORUPT | `korupt`; its five as `paramkorupt.level` … and `cckorupt.level` … (by ID: its LEVEL is not the instrument's) | `korupt`; its five as `korupt.level` … |
| KORUPT's oscillator: ×n, and the input cycles it locks to | **×1** to ×8 (`korupt.oscProgram` 0–7); **every cycle**, every 2nd, every 4th (`korupt.oscRoot` 0–2) | the same IDs | the same IDs |
| KORUPT's subharmonic: ÷n, and what it divides | **÷2** to ÷9 (`korupt.subProgram` 0–7); **the input**, the oscillator (`korupt.subSource` 0–1) | the same IDs | the same IDs |
| KORUPT's loop | **glide**, vibrato (`korupt.mode` 0–1) | the same ID | the same ID |
| The patch's settings (`PatchState`, `src/Migrate.h`) | DISSOLVE A and B on (per patch); their WET, 0–1, **1**; VOICE WET LEVEL, 0–4, **1**; REFERENCE heard in VOICE WET, **on**; ROOM's FILTER, DELAY and REVERB switches | with the patch | with the patch |
| DRIFT's seeds | A **0.374151**, B **0.731937** | `drift_a.seed`, `drift_b.seed` (since A72, OD-21) | `drift_a.seed`, `drift_b.seed` |

KORUPT's choices are read strictly (decimal digits as written, within range); anything else is the default. ORIGINAL, KORUPT as written (the audition's comparison, KD1), is never saved and never a parameter: off at start-up and after a restore, and PANIC turns it off (KR-08).

Fixed, not choices: STRIKE plucks beside the broadcast, response Organic; the modal centre is stepped over in 5 ms; no output oversampling.

## Not for modulation

**Never a modulation or trigger destination (owner, 2026-12-11):** RECEIVE, MIC's enable and permission, PANIC. Nor: LEARN, LOCAL's restart (the gesture that brings LOCAL back after PANIC), the patches' CLEAR, NEW and WILDBAND, the station addresses, the audio device, VINTAGE (formerly ORIGINAL), ENGINE / DRY / REFERENCE and the REFERENCE switch (listening comparisons), the output's protections. **Proposed to stay the user's** (A71, OD-14, OD-15): KORUPT on/off, ROOM on/off and its three sections, DISSOLVE A and B, the voicing modes, LOOP's CAPTURE and CLEAR. ROOM's CLEAR is a panel button and, since A72, a trigger input (`space.clear_in`). KORUPT's two programs are stepped CV destinations (A72, OD-5).

## The four-channel mixer (built in P2's routing, A45; host parameters with version hint 6)

The 31st to the 42nd host parameters; MIDI targets 42 to 53, saved by ID (RT-11). Their defaults are also their migration defaults. Host names: `MIXER ` and the label (`MIXER LEVEL 1` …). Each LEVEL and PAN has a CV input since A72 (the CV destinations' table), and each MUTE a gate input since A74 (below; OD-13).

| ID | Range, default | Law | Tests |
|---|---|---|---|
| `mixer.level_1` to `mixer.level_4` | 0–1, 0.75 | Gain (x / 0.75)²: 0 dB at 0.75, +5.0 dB at 1, silence at 0 | MX-01, MX-02, MX-04, RT-11 |
| `mixer.pan_1` to `mixer.pan_4` | 0–1, 0.5 | A balance, stereo and mono | MX-01, MX-02, RT-11 |
| `mixer.mute_1` to `mixer.mute_4` | off, on (a host boolean), off | Muted; a controller mutes from 64 | MX-01, RT-11 |

Inputs `mixer.in_1` to `mixer.in_4` (audio, up to four cables each); output `mixer.mix_out`, normalled into MASTER IN (A45).

**Gate inputs `mixer.mute_1_in` to `mixer.mute_4_in`** (labels MUTE 1 to MUTE 4; built in A74 under GD-1 to GD-4, [the audit](p2/CONTROL-COVERAGE-AUDIT.md), §11; tests GT-01 to GT-08):
- **The cable:** one per input, from any CV output. Audio and trigger outputs are refused.
- **The level:** the cable's DEPTH × its source, read once a control interval (16 samples) and not scaled by COUPLE. High from 0.5, and high until it falls below 0.4.
- **What it does:** the channel is muted while its MUTE is on **or** the gate is high, through MUTE's own 5 ms. The gate never moves the switch, its host parameter, its MIDI mapping or its saved state.
- **DEPTH's sign** inverts the signal, not the gate's logic: a source of 0 to 1 at a negative depth never mutes, and one at less than 50 % never reaches 0.5.
- **PANIC** holds nothing here: a gate starts no sound. Unplugging a high gate unmutes.

## DRIFT A and DRIFT B (the owner's, 2026-12-07; built in A68, contract C3 of [MODULATION-DESIGN-REVIEW.md](p2/MODULATION-DESIGN-REVIEW.md), D5, D6, D10; audit [p2/DRIFT-AUDIT.md](p2/DRIFT-AUDIT.md))

Two instances of one port of Tapestry's Drift, sharing nothing. The resonator's DRIFT knob (`drift`, `resonator.drift_cv_in`) is another thing; the name clash is for the control-contract review (D7). `X` is `a` or `b`.

| ID | Label | Direction, type | Meaning |
|---|---|---|---|
| `drift.a_out`, `drift.b_out` | A, B | out, CV, bipolar −2 to +2 | Each generator's output, after RANGE and OFFSET, in units of the original's 5 V: the original's ±10 V, not clipped (A69). An input clamps what its cables bring to ±1 (C2.2) |
| `drift.c_out` | C | out, CV, bipolar −1 to +1 | clamp ((A + B) / √2, −1, +1) (D5) |
| `drift.a_trig_out`, `drift.b_trig_out` | A>, B> | out, trigger | An event at each new random segment, at the rate SPEED sets (D10) |
| `drift_X.in` | IN | in, CV, up to four cables | What MIX blends in (the original's "Signal B"): the clamped sum, unsmoothed. Unplugged, MIX does nothing |
| `drift_a.reseed_in`, `drift_b.reseed_in` | RESEED | in, trigger | **Built in A72 (step 6; D20, after OD-21).** One cable, from a trigger output; on that generator's input node, so its own event output may be cabled in. A rising edge, 20 ms apart, gives the generator the next seed, fract (seed + 0.61803398875), never the same twice in a row, and restarts it from it from that control interval, as a restore does (C3.8): **the output jumps** to the start of a fresh trajectory (0, then the first segment, which every restart shares: −0.21 to 0.34, scaled by RANGE and OFFSET). The new seed is the one both shells save (they ask for no save: the standalone saves it on quitting or with any other change, a host whenever it takes the state; so a crash loses the reseeds since). A restore wins over a reseed in the same callback. PANIC holds nothing here: it starts no sound (PR-6) and keeps the seed. Cabled from its own event output, each event reseeds it one control interval later and every restart replays the first segment: A becomes a short repeating shape, whatever the seed (MD-37) |
| `drift_X.speed_in`, `range_in`, `offset_in`, `mix_in` | SPEED, RANGE, OFFSET, MIX | in, CV, up to four cables | Each control is its knob + COUPLE × its cables' smoothed, clamped sum, within the knob's range (as ROOM's nine) |

**Parameters** (version hint 7, after the mixer's; the 43rd to the 50th in the VST3's order; the AU's order JUCE's, frozen in `tools/PluginCheck.cpp`). The original's ranges and defaults, which are also their migration defaults (GC-3). MIDI targets since A69 (DQ-18): appended after the mixer's and saved by ID, so no saved MIDI target moves (GC-2).

| ID | Host name | Range | Default | Law (the original's) |
|---|---|---|---|---|
| `drift_X.speed` | DRIFT A SPEED, DRIFT B SPEED | 0 to 1 | 0.38 | 0.01 × exp (6.397 × smoothstep (speed)) Hz: 0.01 to 6 Hz; smoothed 18 ms |
| `drift_X.range` | … RANGE | 0 to 1 | 0.72 | smoothstep (range) scales the signal; 12 ms |
| `drift_X.offset` | … OFFSET | 0 to 1 | 0.5 | 2 × (offset − 0.5) added after RANGE; 12 ms |
| `drift_X.mix` | … MIX | −1 to +1 | 0 | \|mix\| crossfades to IN, sign (mix) its polarity; 10 ms |

**Saved, not parameters:** `drift_a.seed`, `drift_b.seed` (0 ≤ seed < 1; A 0.374151, the original's, and B 0.731937 by default). Saved by the plug-ins and, since A72 (OD-21), by the standalone, bit for bit; outside that range, or absent, the default. A restore, or the standalone opening its settings, restarts both generators from them; and RESEED restarts one from its next seed (A72, D20: beyond the original, which has none). Nothing else does: not PANIC, a host's reset, NEW, CLEAR or "WILDBAND" (C3.8, C3.9, D6).

## The sample-and-hold (S&H; the owner's, 2026-12-07; built in A67, contracts C4 and C5 of [MODULATION-DESIGN-REVIEW.md](p2/MODULATION-DESIGN-REVIEW.md), D8, D9, D12)

| ID | Label | Direction, type | Meaning |
|---|---|---|---|
| `sh.signal_in` | SIGNAL | in, CV, up to four cables | What is sampled: the sum of depth × source, clamped to −1 to +1, as any CV input hears it. Unplugged, a trigger samples 0 (C4.5) |
| `sh.trigger_in` | TRIG | in, trigger, one cable | When it samples: once per rising edge, at least 10 ms apart (C5.4). HITS reaches it through `radio.hits_trig_out` or `room.hits_trig_out` |
| `sh.hold_out` | HOLD | out, CV, bipolar −1 to +1 | The value sampled at the last trigger, unsmoothed, held until the next (C4.2). 0 before the first trigger and after a restore (C4.3); kept through PANIC and a host's reset (C4.4); not saved (C4.6) |
| `sh.trig_out` | TRIG | out, trigger | An event each time it samples (D9) |

The S&H has no knob, no parameter and no saved choice. Its trigger input moves a value and starts no sound, so PANIC does not hold it (PR-6).

## Planned: NEXT and PREV trigger inputs on RADIO B (owner, 2026-12-09; not implemented, IDs *proposed*; RADIO A's are built, A74)

| Port | Direction, type | Meaning |
|---|---|---|
| `radio_b.next_in`, `radio_b.prev_in` | in, trigger | RADIO B: the next or previous station of its own list, as RADIO A's do for A's |

Never RECEIVE, and no authority to connect. Requirements, open questions and tests TG-01 to TG-12: [MODULATION-AND-PATCH-FIELD.md](MODULATION-AND-PATCH-FIELD.md). The sample-and-hold's TRIGGER IN is a trigger input ("trigger-driven sample-and-hold modulation", owner, 2026-12-09); HITS reaches it through HITS's trigger outputs (D9, A67).

## Planned: GLUE (owner-approved, 2026-12-03; built with the mixer; *proposed IDs*, final when built)

The master bus compressor after the four-channel mixer ([requirements](p2/GLUE.md)). One knob; nothing else is user-facing.

| Field | GLUE |
|---|---|
| Identifiers, module | Parameter `glue`; CV input `glue.amount_cv_in` (label GLUE); module GLUE. Never renamed after they are built |
| Signal | Stereo audio in from MASTER IN (normalled to the mixer's MIX OUT, A45), stereo out to the output stage (safety clip). No audio sockets: a fixed place on the master path |
| Range, default | 0–1 (0 to 100 %), default **0, true bypass**; migration default 0, for states saved without it (GC-3) |
| Modulation | One destination; bipolar depth per cable; the amount is the knob plus the connections, clamped to 0–1 once |
| Combination | As every destination at the P2 review (several connections add); whether COUPLE scales it is open |
| Smoothing, clamping | Smoothed at the destination (no step from a knob, a cable or a CV jump); clamped to 0–1 |
| Rates | Control rate, as the other destinations; audio-rate CV is not declared |
| Channels | Linked stereo: one gain for both channels |
| Saved, automated | Saved with the project (plug-in state, standalone settings); host-automatable; MIDI-learnable |
| Host order | Appended after every host parameter established when it is built, with a version hint above every hint shipped by then; no position reserved (GC-1). Added only after saved MIDI targets are stable (GC-2) |
| Normalled | Always in the path; at 0 % it is bypassed exactly |
| Indicator | Gain reduction, read-only; not a modulation source (not requested) |
| Not for modulation | Its bypass at 0 % stays exact; it never replaces or moves the output's protections |

## KORUPT's ports (owner, 2026-12-04; built in P2's routing, the IDs final)

The port of Tapestry's Korupt ([KORUPT.md](p1/KORUPT.md)), one mono channel. For its audition it sat in a fixed, temporary place (the excitation, before the resonator; KD2) with no sockets. P2's routing built the ports below, so KORUPT is an independent module (before or after other processors, in parallel, straight to the mixer). **It has no CV input yet** (A71). Its controls, host parameters and saved choices are listed above, with the others.

**Confirmed by the owner (2026-12-05; [KORUPT.md](p1/KORUPT.md) KP-1):** the square, oscillator, subharmonic and mixed outputs are each independently patchable, into other processors and straight into the mixer. The three voices are raw: they carry DC and bypass the mix's clip, DC block, low-passes and LEVEL. Their level and DC are part of P2's gain staging, and every place they can reach is in KQ-11's scope (KP-2).

| Port | Direction, type | Meaning |
|---|---|---|
| `korupt.audio_in` | in, audio, mono | What KORUPT processes, taken as (L + R) / 2; its outputs are the same on both channels. Bypassed, MIXED is its input exactly, stereo (`Engine::koruptNode`) |
| `korupt.mixed_out` | out, audio, mono | The three voices mixed, clipped, filtered and levelled (±1.35 at most) |
| `korupt.square_out` | out, audio, mono | The input's square (its Schmitt trigger), before the mix |
| `korupt.oscillator_out` | out, audio, mono | The loop's VCO, before the mix |
| `korupt.subharmonic_out` | out, audio, mono | The divided subharmonic, before the mix: a square at ÷2, a pulse high for one source cycle in N at ÷3 to ÷9 (read from the code) |
| `korupt.lock_out` | out, CV, unipolar 0–1 | The loop's confidence |
| `korupt.tracking_out` | out, CV, unipolar 0–1 | The input's envelope gate (C2: zero on silence) |
| `korupt.glitch_out` | out, CV, unipolar 0–1 | Derived from LOCK: how much the loop is slipping |
| `korupt.level_cv_in`, `korupt.square_cv_in`, `korupt.oscillator_cv_in`, `korupt.subharmonic_cv_in`, `korupt.rate_cv_in` (LEVEL, SQUARE, OSC, SUB, RATE) | in, CV | **Built in A72 (OD-1).** L0: the knob plus COUPLE × the cables' clamped sum, in the knob's units (0–1), clamped to 0–1, before KORUPT's own laws (LEVEL's gain 0.02 + 1.72x, the pot law, RATE's). Smoothed as the knobs are. Depth 0.5 at COUPLE 1 is the original's knob + V / 10 at 5 V (MD-03, MD-04) |
| `korupt.osc_program_cv_in`, `korupt.sub_program_cv_in` (OSC PRG, SUB PRG) | in, CV | **Built in A72 (OD-5).** Stepped: round (choice + COUPLE × s × 7), within 0–7. A step changes only when the value is a quarter step past the half-way point (hysteresis), so a cable resting near a boundary does not chatter. No cable, or a sum of exactly 0: the choice, exactly. No smoothing of its own: a step at a control interval (MD-05) |

Open, for P2: whether LOCK, TRACKING and GLITCH need more smoothing for use as CV (they are computed every sample: LOCK through its own filter, TRACKING from an envelope, GLITCH from LOCK and the detector's latest activity) and whether GLITCH also needs a trigger form; destinations for KORUPT's continuous controls (proposed in A71, [the audit](p2/CONTROL-COVERAGE-AUDIT.md) §3; **built in A72**, the table above: its five knobs and two programs. KORUPT's own LOCK, TRACKING and GLITCH cannot reach them: no cable stays within one module, the rule every module but DRIFT keeps, C3.7); how a polyphonic or stereo version would be offered. Excluded: nothing of it reaches RECEIVE, permissions or the output protections.

## LOOP (2026-12-05; the parameters and actions final from the audition candidate `p1-loop`; its ports built in P2, MARK's and NEXT's trigger inputs and its five CV inputs in A72)

The port of Tapestry's DSP ([LOOP.md](p1/LOOP.md)): an independent module with its own stereo input and output. For its audition it sat in a fixed, provisional place, the excitation after the cable and before KORUPT (LD3), with no sockets; P2's routing built its ports. Its captured audio, splices and state are never saved; a restore gives EMPTY.

**Parameters** (host parameters, appended after KORUPT's with version hint 5; their defaults are also their migration defaults; smoothed as KORUPT's; no CV inputs yet, proposed in A71). They are the 26th to the 30th host parameters in both formats; the first 25 are unchanged (LI-05). In the AU, JUCE orders them LOOP DENSITY, LOOP SCAN, LOOP SIZE, LOOP LEVEL, LOOP SPEED. That order is frozen from the first LOOP build, as ROOM's and KORUPT's are, since Logic addresses AU parameters by index:

| ID | Range, default | Meaning |
|---|---|---|
| `loop.level` | 0–1, 1 | LOOP's output, × x: 1 is the level it was captured at |
| `loop.speed` | 0–1, 0.75 | Stopped within 0.5 ± 0.01; reverse below, forward above, each from −24 semitones at the stop through unity (0.25, 0.75; a ±0.1 semitone detent) to +12 at the end (M1) |
| `loop.size` | 0–1, 0 | Below 0.01, the plain loop (N1; under a cable, a hysteresis about it: `loop.size_cv_in`). Above, the grain: 1 ms + (1 − x)⁴ × (the splice − 1 ms) |
| `loop.density` | 0–1, 0.3 | The grains' overlap, voices, panning and random pitch, as written |
| `loop.scan` | 0–1, 0 | Where the grains read: x × (the splice − the grain) |

**Actions** (not parameters: not automated, never saved; MIDI-learnable, saved by name): CAPTURE, PLAY, MARK, NEXT, CLEAR LOOP and CLEAR MARKERS, as `loop.capture`, `loop.play`, `loop.mark`, `loop.next`, `loop.clear` and, since A74, `loop.clear_markers` (LI-08). CLEAR LOOP, "CLEAR" until A74, empties LOOP; CLEAR MARKERS removes the markers and keeps the recording ([LOOP.md](p1/LOOP.md), §13). CAPTURE's arming is never a modulation destination.

**A setting** (2026-12-09; [LOOP.md](p1/LOOP.md), §11): OVERDUB, off or on, off by default. It says how CAPTURE records into a loop that is there: on, it adds to the loop, which keeps playing; off, CAPTURE replaces the loop. It is saved (`loop.overdub` in the plug-ins' state, `loopOverdub` in the standalone's settings) and is not a host parameter. The switch alone starts, stops and clears nothing. **A MIDI target since A72 (LD16, OD-15):** `loop.overdub`, on from 64.

**Its ports:**

| Port | Direction, type | Meaning |
|---|---|---|
| `loop.audio_in` | in, audio, stereo | What CAPTURE records. Normalled to the instrument's excitation, as in the provisional place |
| `loop.audio_out` | out, audio, stereo | The playback × LEVEL. Never fed back into `loop.audio_in` without an explicit, bounded, delayed route |
| `loop.env_out` | ENV, out, CV, unipolar 0–1 | **Built in A72 (step 7; OD-17).** The original's CV OUTPUT: an envelope follower of LOOP's playback before LEVEL (the original has no level after it; so ENV into LEVEL's CV closes no loop), the larger of its two sides, 1 ms attack and 100 ms release, every sample at the instrument's rate; 1 is full scale, the original's 8 V, and it is clamped there. STOPPED or EMPTY, it falls by its release. PANIC and a host's reset set it to 0 at once. On a node of its own (`kNodeLoopOut`), as DRIFT's outputs are (C3.7), so it may reach LOOP's own CV inputs: read at the control rate, an interval late, it closes no audio loop |
| `loop.end_trig_out` | END>, out, trigger | **Built in A72 (step 7; OD-17).** The original's EOSG: an event (one control interval at 1, C5.1) in the interval after LOOP played an end. In the grains, a voice's gene ending (the original's endOfGene), so with DENSITY's overlap several a gene; in the plain loop (N1, WILDBAND's, SIZE below 0.01), each end of the splice's period, forward or reverse, and a one-shot's end (which stops before the period wraps: one event, never two). None while STOPPED, EMPTY, CAPTURING with N2, or in SPEED's stop band; PANIC drops an end counted before it. On LOOP's output node, so it may reach LOOP's own NEXT IN, PLAY IN and MARK IN, an interval after the end: into NEXT IN, the original's EOSG-into-SHIFT, it plays the splices in turn, one each |
| `loop.play_in` | in, trigger | **The slice trigger** (owner, 2026-12-10): plays or retriggers the current slice from its start, the original Tapestry's Play Gate preserved; never while capturing or overdubbing; the PLAY button stays a toggle. Contract C7.1 to C7.10 and tests LT-01 to LT-09: [the P2 design review](p2/MODULATION-DESIGN-REVIEW.md), §7; [LOOP.md](p1/LOOP.md), §12. **Built in A69** (label PLAY, one cable, the 46th input, appended): an event plays the current splice once from its start to the end of its gene, then LOOP stops (D14 (B)); at least 20 ms apart (D11); from any trigger output (D9 (b)); held by PANIC until the user's PLAY restarts LOOP or CAPTURE completes a new loop (PR-2, A70; PR-3); it counts in no PLAY (PR-4) |
| `loop.next_in` | in, trigger | **NEXT** (mandatory, the owner, 2026-12-11; OD-9). **Built in A72** (label NEXT, one cable, the 47th input, appended). An event moves to the next splice, wrapping, from its start: at once in the grains and when STOPPED, after N3's fade while the plain loop plays (events in that fade make the one shift). From STOPPED it moves and stays silent, so PANIC does not hold it. EMPTY: nothing. Dropped while CAPTURING or OVERDUBBING (the user's NEXT still ends a layer). In a one-shot of the slice trigger it moves the splice and the one-shot goes on there, one gene from the new splice's start, then STOPPED (the user's NEXT ends a one-shot, LT-09). Read after the user's actions and before the slice trigger: an event into NEXT and one into PLAY in one control interval play the new splice, and so does a slice event while a NEXT or a MARK waits for N3's fade (its fade's end, then the new splice). At least 20 ms apart (D11); from any trigger output (D9 (b)); counts in no PLAY. Tests LT-10 to LT-16 (`RoutingTests.cpp`, `LoopTests.cpp`) |
| `loop.mark_in` | in, trigger | **MARK** (OD-10). **Built in A72** (label MARK, one cable, the 48th input, appended). An event marks the playhead, as the MARK action does: at once in the grains and when STOPPED, after N3's fade while the plain loop plays (the shortened splice then restarts). Refused while CAPTURING or OVERDUBBING, and when EMPTY; at 16 splices, refused (S2); on a boundary or a frame already marked, nothing. Not held by PANIC (it starts no sound). At least 20 ms apart. Read before NEXT: one output into MARK and NEXT cuts the splice and moves on. **No spacing beyond one frame** (as the reference's `addMarker`): MARK keeps the shortened splice current, so repeated events alone cut ever nearer its start (40 events 25 ms apart: splices down to 6 frames in the plain loop, 1 in the grains). Reported to the owner, not changed |
| `loop.clear_markers_in` | in, trigger | **CLEAR MARKERS** (the owner, A74; [LOOP.md](p1/LOOP.md), §13, CM-01 to CM-10). **Built in A74** (label CLR MRK, provisional; one cable, the 81st input, appended). An event leaves one splice, the whole recording, every sample kept; while LOOP plays, the playhead keeps its place (the plain loop behind N3's fades). STOPPED stays STOPPED, so PANIC does not hold it. Nothing without a marker, when EMPTY, or while CAPTURING or OVERDUBBING. Edges 20 ms apart (D11); in one interval it comes before MARK, NEXT and PLAY |
| `loop.level_cv_in`, `loop.speed_cv_in`, `loop.size_cv_in`, `loop.density_cv_in`, `loop.scan_cv_in` (LEVEL, SPEED, SIZE, DENSITY, SCAN) | in, CV | **Built in A72 (OD-1).** The knob plus COUPLE × the sum of its cables (each × its depth, the sum clamped to −1 to +1), clamped to 0–1, in the knob's own units, then glided as the knob is (L0). No cable: the knob, bit for bit (MD-09). **SPEED** (OD-7): the stop band is where the sum lands, 0.5 ± 0.01, as for the knob; a cable through it stops LOOP there (MD-12). **SIZE** (OD-6): while a cable is plugged into its input, N1's boundary has a hysteresis. The plain loop is left above 0.015 and entered below 0.005; between them SIZE is held on the side LOOP is on (just under 0.01, or 0.01). No cable, including once one is unplugged: the boundary is 0.01, as ever (MD-13). Four cables each, LOOP's node, appended. PANIC: LOOP STOPPED and exact silence, the cables kept (MD-14); no allocation (MD-15) |

## P2's audio routing (registered 2026-12-06, before the code; [p2/ROUTING.md](p2/ROUTING.md))

Brought forward by the owner after LOOP's audition. The new ports, their normals and the rules are in ROUTING.md §3 and §4; they join this list as they are built, with these IDs:
- **Audio outputs:** `room.audio_out` (MIC; the standalone only), `resonator.audio_out` (the voice, before LEVEL), `loop.audio_out`, `korupt.mixed_out`, `korupt.square_out`, `korupt.oscillator_out`, `korupt.subharmonic_out`, `dissolve.audio_out`, `rings.audio_out`, `rings.odd_out`, `rings.even_out`, `space.filter_out`, `space.delay_out`, `space.reverb_out`, `mixer.mix_out`.
- **CV outputs:** `korupt.lock_out`, `korupt.tracking_out`, `korupt.glitch_out`.
- **Audio inputs:** `loop.audio_in`, `korupt.audio_in`, `dissolve.audio_in`, `rings.audio_in`, `space.filter_in`, `space.delay_in`, `space.reverb_in`, `mixer.in_1` to `mixer.in_4`, and `master.audio_in` (MASTER IN, A45: normalled to `mixer.mix_out`, a cable overrides it; [p2/ROUTING.md](p2/ROUTING.md) §13).
- **Rules:** a cable replaces its input's normal, and outputs never break one. Up to four audio cables into one input are added; a CV input takes up to four, each with its own depth, their sum clamped to −1 to +1 (A66; one until then). Loops are refused, except into LOOP's input.
- **The mixer's twelve host parameters** (hint 6): `mixer.level_1` to `_4`, `mixer.pan_1` to `_4`, `mixer.mute_1` to `_4`.
- **DRIFT's eight host parameters** (hint 7): `drift_a.speed` to `drift_b.mix` (the DRIFT section above).
- **One saved choice:** `loop.voice`, LOOP's IN VOICE (on). Like KORUPT's `korupt.voice` and DISSOLVE's place, the older form of a patch since A51: read once into cables, written for older builds (RT-41, RT-11); no control sets it.
- **LEVEL** acts on the master, after MASTER IN (A45).
- **Registered here, to be built later in P2:** the trigger ports `loop.play_in` (built in A69), `loop.mark_in`, `loop.next_in` and `space.clear_in` (built in A72), and the destinations of the requirements table (the CV inputs proposed in A71; built in A72).

## Against the requirements, today

| Requirement | Today | Gap |
|---|---|---|
| A destination for every musically meaningful continuous control | 49 of 49: PITCH, SHAPE, TONE, STRIKE, DRIFT, FEEDBACK; ROOM's nine; DRIFT A's and B's four; in A72: KORUPT's five (and its two programs, stepped), LOOP's five, TUNE (within its slot), STATIC, MIX, COUPLE, the master's LEVEL (attenuating), DISSOLVE A's and B's WET, VOICE WET LEVEL, the mixer's LEVEL and PAN | DISSOLVE's own controls: it borrows six knobs, kept so (OD-16, to be revisited at the control-contract review). A71, §3 |
| Two DRIFT generators | Both, with their ports, parameters and panel (A68), MIDI targets (A69), their seeds saved by the standalone too, then RESEED (A72, OD-21, D20) | — |
| Gate/trigger ports | The trigger type, with HITS's two trigger outputs and the sample-and-hold's ports (A67), DRIFT's two (A68) LOOP's slice trigger (A69), LOOP's NEXT and MARK, STRIKE IN, ROOM's CLEAR IN and DRIFT's RESEEDs, and LOOP's END> (A72), LOOP's CLEAR MARKERS, the MUTEs' gates, and RADIO's NEXT and PREV (A74); STRIKE's CV still finds hits in its signal | RADIO B's NEXT and PREV; the model and what is to come. A71, §5 |
| Several sources per destination | Four cables per audio or CV input (A66): audio summed; CV the sum of depth × source, clamped to −1 to +1 (D2, D4) | — (trigger inputs take one, D12) |
| Bipolar depth per connection | Yes | MIDI control of a cable's depth |
| Fan-out | Yes | — |
| Normalled configuration | Yes (the default patch) | What replaces each normal when it is broken |
| Protection | Typed connections, whole plans, clamps, 80 ms between hits; a minimum interval per trigger input, events dropped, never queued (the S&H's 10 ms, C5.4; LOOP's PLAY, NEXT, MARK and CLEAR MARKERS, 20 ms, D11; RADIO's NEXT and PREV, 150 ms, C6.5); a gate's hysteresis (GD-2); a limit on the requests RADIO's events cause (C6.5) | The later trigger inputs' intervals; feedback points |
| Capacity | **Widened in A72 (OD-19), behaviour unchanged:** a set of inputs holds 128 (80 used in A72, 87 since A74), a port index is 16 bits (119 ports in A72, 126 since A74; new ports renumber later ones, and none is saved or hosted by number), a patch takes 128 cables. Saved forms unchanged (by name); an older build keeps a patch's first 64 cables made (RT-45f, in the sealed p2-modulation-1). [Evidence](p2/evidence/A72-capacity.txt) | The planned inventory (79 inputs, 118 ports at A71's count) fits. To be reassessed against RADIO B, WORLD, ATMOSPHERE, GLUE and the rest before feature freeze (the owner, A72) |

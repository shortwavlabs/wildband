# WILDBAND — P2's modular audio routing and the mixer, brought forward: architecture, ports, semantics and acceptance (registered before the code)

**Status:** registered 2026-12-06, before any code, on `p2/routing`. **What asks for it:** the owner's audition of `auditions/p1-loop` (2026-12-06). The patch bay's hardcoded audio routing prevents meaningful independent audition of the modules and their interactions. So P2's modular audio routing and a basic four-channel mixer come forward, ahead of the rest of P2 ([LOOP.md](../p1/LOOP.md) §10, [KORUPT.md](../p1/KORUPT.md) §12). **The decisions below are provisional:** the candidate is built with the first answer of each. RD3 and RD11 go to the owner, and nothing waits for them.

**What this builds on, unchanged:**
- [the modulation requirements](../MODULATION-AND-PATCH-FIELD.md) and [the inventory](../PORTS-AND-PARAMETERS.md), which this document extends (§3);
- [GLUE's requirements](GLUE.md): GLUE follows once the routing and the mixer are qualified;
- PANIC ([PANIC-FIX.md](../p1/PANIC-FIX.md) R1 to R7, [PANIC-INSTRUMENT.md](../p1/PANIC-INSTRUMENT.md) IR1 to IR8);
- RP-21 and P2's exit gate ([ROADMAP.md](../ROADMAP.md), P2);
- GC-1 to GC-4 for any new host parameter.

**Not changed by this work:** any module's DSP (KORUPT's algorithms and VINTAGE, the three Rings models, DISSOLVE, ROOM, LOCAL, LOOP as in `p1-loop`), RECEIVE's authorization, PANIC's semantics, and the sealed candidates.

## 1. What exists (reviewed 2026-12-06, at `a5005fe`)

| | Finding |
|---|---|
| F1 | **One fixed audio path** (`src/Engine.h`): the excitation (the radio, detuned, or LOCAL, chosen by the one audio cable) → LOOP (added) → KORUPT (when on) → DISSOLVE and Rings (DISSOLVE's place) → MIX with the dry excitation (ENGINE, DRY or REFERENCE) → ROOM (when on, the wet part only) → LEVEL → the ceiling. Every stage is inline in one per-sample loop |
| F2 | **The patch graph** (`src/Patch.h`) has two types (audio, CV), inputs of one cable, unlimited fan-out, 16 cables and no cycle rule. A module never connects to itself, which is the only way a cycle could form today, because no module has both audio inputs and outputs. The plan holds one source per input and is handed to the audio thread whole (`PlanMailbox`). Its rules are TALORA's, re-typed ([TALORA-REUSE.md](../p0/TALORA-REUSE.md)) |
| F3 | **The default patch is seven real cables, not normals.** A saved patch without `radio.audio_out → resonator.audio_in` has no excitation. The only audio input is the voice's; everything after it is hardcoded |
| F4 | **Latency:** Rings is `late` samples late (24 at 48 kHz; more elsewhere, through its resamplers). The engine delays the dry excitation and the controls of the mix (MIX, LEVEL, the mode, DISSOLVE's after-place) by `late` to keep them together. The plug-ins report `late`, which depends on the rate only |
| F5 | **What runs:** KORUPT, LOOP, ROOM and both DISSOLVE instances run only while they are heard. Turned off, the output is sample for sample the instrument without them (KR-01, LI-01, RM-01), guarded by digests (`tests/LoopIntegrationDigests.inc`) |
| F6 | **DISSOLVE has two instances.** One is before or instead of the resonator, the other after it; the accepted default (half and half) uses both, with the trims `kTrim` and the knee `kKneeAfter`. DISSOLVE borrows six of the resonator's knobs |
| F7 | **ROOM is one `RoomSection`:** filter → delay → reverb in one call. It has one control clock, one CLEAR fade and one input fade for both loops. The reverb is fed the delays' mid; DELAY and REVERB are each their own stage's dry/wet crossfade |
| F8 | **Rings gives two outputs** (upstream's out and aux, ODD and EVEN on the module); the voice uses them as left and right, × 0.5 |
| F9 | **KORUPT** computes its square, oscillator and subharmonic voices, LOCK, TRACKING and GLITCH every sample (`korupt::Output`); the engine uses `mixed` only |
| F10 | **The microphone's audio goes nowhere** but its analyser (`RoomAnalyser`). The AU is an instrument (`aumu`) with no audio input |
| F11 | **The only path to the device** is the engine's last lines: LEVEL, the ceiling (`kCeiling · tanh`), and the non-finite guard. No port exists after them |
| F12 | **State:** the patch is saved as port IDs: `cables` and `cableDepths` in the standalone's settings, `patch` in the plug-ins' state. An unknown ID is dropped on load, so an older build ignores cables to ports it does not have |

## 2. The architecture

**Modules, each one instance.** RADIO, LOCAL, MIC, VOICE, LOOP, KORUPT, DISSOLVE, RINGS, ROOM FILTER, ROOM DELAY, ROOM REVERB, MIXER, and the MASTER (no sockets). Each keeps its own DSP boundary: its state, controls, processing and reset (owner, 2026-12-04). Nothing is duplicated, so the LOOP that is captured, edited and heard is the one in the patch field.

**The voice is the P1 instrument, as normals.** VOICE is today's `resonator.*` module: the excitation's input (`resonator.audio_in`, still a real cable from RADIO), the six CV inputs, MIX, the mode and DISSOLVE's place. Its stages are modules with their own sockets. **Each new input has a normal:** the signal the hardcoded path gives it today. With no cable, the instrument is `p1-loop`'s, sample for sample (RT-01).

```
RADIO ─cable─▶ VOICE IN ─▶ (+ LOOP) ─▶ (KORUPT) ─▶ (DISSOLVE before) ─▶ RINGS ─▶ (DISSOLVE after) ─▶ MIX ─▶ (FILTER ▶ DELAY ▶ REVERB) ─▶ VOICE OUT ─▶ MIXER 1 ─▶ MASTER: LEVEL ▶ ceiling ▶ out
                 │            │             │                    │
          loop.audio_in  korupt.audio_in  dissolve.audio_in   rings.audio_in      … each such input normalled to the point above it
```

**A module's place in the voice** is its existing switch: KORUPT's ON, ROOM's ON, DISSOLVE's place, and, new, LOOP's IN VOICE (on by default: the P1 instrument). Rings is always the voice's resonator (ENGINE). **A module runs while anything hears it:** its place in the voice, or a cable from one of its outputs into a module that runs. Otherwise, as now, none of it runs.

**The master is fixed, after the mixer:** LEVEL (the instrument's output, moved here from the end of the voice; RD4) → [GLUE, later] → the ceiling → the device. No socket follows the mixer's sum into the master, so no patch reaches the device another way. PANIC clears every module, every cable's memory and the mixer (RT-12).

**Execution, per sample** (as today, so that the normalled path is the same arithmetic):
- **Off the audio thread,** the patch bay builds a plan from the graph and the voice's switches:
  - each input's sources: its cables, or its normal;
  - the modules that run;
  - the order they run in (topological);
  - the back edges (RT-07);
  - each output's latency (RT-09).

  The plan is plain data of fixed size, handed over whole by the three-slot mailbox that exists.
- **On the audio thread,** each sample runs the modules in the plan's order. Each module reads its inputs, the sum of its sources, from one-sample slots, and writes its outputs to its own slots. Nothing allocates, locks or waits. The plan's capacity (64 cables, 4 per audio input) is fixed.

## 3. Ports (registered; the new IDs final when built, then never renamed)

Audio cables carry a stereo pair. A mono output sends the same sample on both sides, and a mono input takes (L + R) / 2, as KORUPT's place does today. CV is as before: unipolar, 0 to 1.

| Module | Inputs (normal) | Outputs |
|---|---|---|
| RADIO | — | `radio.audio_out` (stereo); its two CV outputs, unchanged |
| LOCAL | — | `local.audio_out` (mono) |
| MIC | — | **new** `room.audio_out` (stereo, the device's first two inputs; RD11). The MIC IDs keep `room.` (inventory). Its three CV outputs are unchanged |
| VOICE | `resonator.audio_in` (cable from RADIO by default) and its six CV inputs, unchanged | **new** `resonator.audio_out` (stereo): the voice after MIX and ROOM, before LEVEL **Amended: A42 (§12).** |
| LOOP | **new** `loop.audio_in` (stereo; normal: the excitation from VOICE IN) | **new** `loop.audio_out` (stereo): the playback × LOOP LEVEL. In the voice: added to the excitation |
| KORUPT | **new** `korupt.audio_in` (mono; normal: the excitation after LOOP) | **new** `korupt.mixed_out` (× VINTAGE's trim, as the voice hears it), `korupt.square_out`, `korupt.oscillator_out`, `korupt.subharmonic_out` (raw, KP-1), all mono; CV `korupt.lock_out`, `korupt.tracking_out`, `korupt.glitch_out` (read at the control rate, as the other CV outputs). In the voice: MIXED replaces the excitation (the 20 ms fade of KR-03) **Amended: A42 (§12).** |
| DISSOLVE | **new** `dissolve.audio_in` (stereo; normal: the excitation after KORUPT) | **new** `dissolve.audio_out` (stereo): the grains, before any place's trim (RD3). In the voice: its place |
| RINGS | **new** `rings.audio_in` (mono; normal: the excitation after DISSOLVE before it) | **new** `rings.odd_out`, `rings.even_out` (mono), `rings.audio_out` (stereo: ODD left, EVEN right). All × 0.5, the voice's scale, and `late` samples late. In the voice: the resonator **Amended: A42 (§12).** |
| ROOM FILTER | **new** `space.filter_in` (stereo; normal: the voice's wet, as ROOM hears it today) | **new** `space.filter_out` (stereo) |
| ROOM DELAY | **new** `space.delay_in` (stereo; normal: `space.filter_out`) | **new** `space.delay_out` (stereo): its own dry/wet (DELAY) |
| ROOM REVERB | **new** `space.reverb_in` (stereo; normal: `space.delay_out`) | **new** `space.reverb_out` (stereo): its own dry/wet (REVERB). In the voice (ROOM on): replaces the wet (the 20 ms fade of RM-02) |
| MIXER | **new** `mixer.in_1` (normal: `resonator.audio_out`), `mixer.in_2`, `mixer.in_3`, `mixer.in_4` (stereo; no normal; RD6) | **new** `mixer.mix_out` (stereo): also normalled, fixed, into the master **Amended: A42 (§12). Amended: A45 (§13): normalled into MASTER IN, which a cable overrides.** |

ROOM's nine CV inputs keep their IDs and go with their processor: CUTOFF and RES with the FILTER; TIME, REPEATS, AGE and DELAY with the DELAY; SIZE, DECAY and REVERB with the REVERB. AGE also ages the reverb's tone, as now.

**Registered and not built here** (the modulation increment of P2, which this does not replace; RD14): the trigger type and its inputs: `loop.play_in`, `loop.mark_in`, `loop.next_in` and `space.clear_in`; the signed CV and several cables per CV input; destinations for KORUPT's, LOOP's, the mixer's and DISSOLVE's controls; DRIFT A and B; GLUE.

**Host parameters:** the 30 that exist are unchanged. The mixer's twelve are appended after LOOP's with version hint 6, their defaults also their migration defaults (GC-1 to GC-4):
- `mixer.level_1` to `_4` (0–1, 0.75);
- `mixer.pan_1` to `_4` (0–1, 0.5);
- `mixer.mute_1` to `_4` (off, on; off).

Their AU order is frozen in `tools/PluginCheck.cpp` from the first build. They are MIDI-learnable and saved by ID. **One saved choice:** LOOP's IN VOICE, `loop.voice` (on, off; on; read strictly; on for anything saved before it).

## 4. The rules (each tested in §6)

- **Override (RD1).** A cable into an input replaces its normal; several cables into one audio input replace it together. A cable from an output never removes anything: outputs fan out without limit, and every normal they feed stays. Supplementing a normal is the mixer's job.
- **Summing (RD7).** Up to four cables into one audio input are added, sample by sample, with no scaling and no normalisation. A CV input took one cable until the modulation increment; since A66 it takes four, each with its own depth, and hears their sum of depth times source clamped to −1 to +1 (the owner's D2 and D4, [MODULATION-DESIGN-REVIEW.md](MODULATION-DESIGN-REVIEW.md); §16.19). A trigger input takes one (D12), and so does a gate input (GD-3, A74).
- **Types.** A cable joins an output to an input of its own type; a gate input, which has no output of its own type, takes a CV output with its depth, and refuses a trigger (GD-1, A74).
- **Cables are sanitized (RD12):** non-finite to 0, then an audio cable's read clamped to ±12, a CV or trigger cable's to ±4 (A58; every cable at ±4 before). The engine's own inputs keep ±4. Normals are not, so the normalled path stays the P1 arithmetic.
- **Cycles (RD8).** A cable that closes a loop is refused, except into LOOP's input: LOOP is the one declared feedback point. Its edge is read one sample late, whatever the host's block, and LOOP never plays while it captures, so nothing it records can build up (LI-10's reason, kept). A cable straight from LOOP's output to its input stays refused. A voice place that would close a loop (KORUPT on while the resonator is patched into KORUPT, for example) is suspended while that cable is there, and the panel says so; it comes back when the cable goes. The same rule applies after a restore, so a saved state can never bring a loop.
- **Latency (RD9).** The reported latency stays `late`, for every patch. The mixer aligns its channels to it: a channel whose source never passed through Rings is delayed by `late`, and one that did is not. Nothing else is aligned: paths summed at a module's input arrive as they are, and a path through Rings twice (through the voice and a cable) is `late` later than reported. Each is stated on the patch bay's hover.
- **Repatching (RD10).** The inputs a new plan changes fade out over 5 ms, still reading their old sources; the new plan is adopted at the zero; they fade in over 5 ms. A module that starts being heard starts from its reset. The voice's switches keep their own fades.
- **Protection.** Every patch ends in the master's ceiling, and PANIC reaches every module (RT-12). Nothing a cable carries reaches RECEIVE, permissions or the protections.

## 5. The mixer (MX)

Four stereo channels, each with an input, LEVEL, PAN, MUTE and a meter, into one stereo mix; the master takes the mix.
- **LEVEL:** gain (x / 0.75)², so 0.75 is exactly unity and 1 is +5 dB.
- **PAN** is a balance (RD5): left × min(1, 2(1 − p)), right × min(1, 2p); 0.5 is exactly unity on both sides. A stereo source keeps its image and is attenuated toward the other side. A mono source arrives the same on both sides, so PAN places it, at unity on each side at the centre and on one side alone at the end (no pan law).
- **MUTE** fades over 5 ms.
- **LEVEL and PAN** are smoothed as the other knobs (15 ms).
- **The meter** is the peak after LEVEL, PAN and MUTE, shown and decaying on the panel.
- **A channel with nothing in it adds nothing:** it is skipped, not added as zero.
- Channel 1 at its defaults passes the voice through unchanged, so the master gives what `p1-loop` gave.

GLUE follows the mixer once the routing and the mixer are qualified ([GLUE.md](GLUE.md)); nothing here reserves its parameter.

## 6. Requirements and tests (registered before the code)

| ID | Requirement | Test, and the pass |
|---|---|---|
| RT-01 | **No cable, the P1 instrument (DP-10).** The default patch, and any state saved by `p1-loop`, gives `p1-loop`'s output | LI-01, KR-01, RM-01, the LOOP digests and every existing suite pass **unchanged**, by the code and with states from the sealed candidate's tests: exact, no tolerance |
| RT-02 | **Routing is correct.** Each of the 29 new ports carries what §3 says | For each output: a known signal into the module's input by cable, the output compared with the module's DSP driven directly with that signal. Exact for every module but Rings, whose latency is checked. For each input: the normal heard with no cable, the cable's signal heard with one |
| RT-03 | **Fan-out:** one output into four inputs and into its normal at once | Every destination gets the same samples as with that cable alone |
| RT-04 | **Summing:** two to four cables into one input | The module hears their exact sum; a fifth cable is refused (`FanIn`) |
| RT-05 | **Override:** a cable into a normalled input | The normal's signal is absent from that module's input (exactly), present everywhere else it goes |
| RT-06 | **The graph's rules,** from WILDBAND's requirements (not TALORA's: [TALORA-REUSE.md](../p0/TALORA-REUSE.md) records the departure) | Exhaustive edits over the registry: every verdict as §4 says, the graph always valid, 64 cables and no more; a loaded patch obeys the same rules |
| RT-07 | **Feedback:** every loop refused but through LOOP's input, read one sample late. A voice place that would close a loop is suspended | Every two- and three-module loop refused; a LOOP loop runs at 32 to 4096-sample blocks with the same samples (block-independence). LOOP captures through it and never builds up (its output, 30 s of capture and play cycles, below the input's peak). The suspended place: suspended while the cable is there, back after, in edits and restores alike **Amended: A17, A30.** |
| RT-08 | **Live repatching:** plugging, pulling and moving a cable at each audio input, with a 1 kHz sine and with the radio fixture playing | No click: the output's largest sample-to-sample step during the change at most 1.1 × the steady signal's. No gain jump: the envelope never more than 0.5 dB above the larger of before and after. Nothing non-finite **Amended: A16, A29, A36, A37, A38, A41.** |
| RT-09 | **Latency:** the reported latency, and the mixer's alignment | `late` at every rate for every demo patch. One source through two channels, one through Rings and one not: aligned to the sample **Amended: A35.** |
| RT-10 | **State:** every demo patch saved and restored in both shells; a `p1-loop` state and settings; a P2 state opened by `p1-loop` and `46a5101` | Round trips exact. The old state plays as RT-01. The older builds drop the new cables, play the P1 instrument and keep everything else (as LI-09) |
| RT-11 | **Host parameters:** the 30 unchanged; the mixer's twelve appended, hint 6, AU order frozen; migration defaults; automation | `PluginCheck` and `StateCheck` extended; a state without them restores 0.75, 0.5, off |
| RT-12 | **PANIC:** in every demo patch and in a LOOP feedback patch, from the editor and CC 120 | R3: exact silence within 25 ms; LOOP stopped and kept (IR8); the patch, switches and mixer unchanged (IR5); nothing comes back without its gesture (IR2, IR3) |
| RT-13 | **Real time:** RP-16's limits with the heaviest patch, DP-8 with every module running | 96 kHz / 32: the worst callback at most 12 % of the period, 20 % with a tail ringing; 0 late callbacks; the positive control counted. No allocation (the existing counter), no lock. **A pilot at the end of the routing stage, before the module ports:** if it fails, the design is reviewed, not the limits |
| RT-14 | **Two instances** in one process, different patches and loops | Each instance's output equals that instance alone |
| RT-15 | **Every demo patch plays** (§7) in the standalone, the AU and the VST3 | Rendered offline from its saved state: sound where the patch says, and the mixer's meters agree |
| RT-16 | **Gain staging, measured, not changed (§8)** | The report exists; no DSP or staging change without the owner. **Amended: A31** (the owner's trim on KORUPT's patch outputs) |
| RT-17 | **Qualification through the routing:** RP-21's harness takes a patch | KQ-11 (KORUPT after the resonator) and LOOP after the resonator, measured through real cables. Their failures on record are reproduced or the difference is explained. Not a pass, and thresholds unchanged **Drafted: A40.** |
| MX-01 | Channel defaults are exactly unity; an empty channel adds nothing | Part of RT-01; and a channel at 0.75 / 0.5 passes its input bit for bit |
| MX-02 | LEVEL's and PAN's laws, mono and stereo | Measured at 0, 0.25, 0.5, 0.75, 1 against §5 within 0.01 dB |
| MX-03 | MUTE, LEVEL and PAN moved fast | RT-08's criteria |
| MX-04 | The meters | A known peak reads within 0.1 dB; PANIC clears them |

## 7. The demo patches (DP; saved in `tests/fixtures/patches/`)

Each uses the cables named here, the mixer's channel 1 muted unless said otherwise, and everything else at its default.

| | Patch | Cables |
|---|---|---|
| DP-1 | RADIO → LOOP → mixer | `radio.audio_out → loop.audio_in`, `loop.audio_out → mixer.in_2`; LOOP out of the voice |
| DP-2 | LOCAL → LOOP → ROOM → mixer | `local.audio_out → loop.audio_in`, `loop.audio_out → space.filter_in`, `space.reverb_out → mixer.in_2` |
| DP-3 | RADIO → KORUPT → mixer | `radio.audio_out → korupt.audio_in`, `korupt.mixed_out → mixer.in_2` |
| DP-4 | RADIO → KORUPT → RINGS → mixer, and KORUPT's sub to another channel | `radio.audio_out → korupt.audio_in`, `korupt.mixed_out → rings.audio_in`, `rings.audio_out → mixer.in_2`, `korupt.subharmonic_out → mixer.in_3` |
| DP-5 | LOCAL → RINGS → ROOM → mixer | `local.audio_out → rings.audio_in`, `rings.audio_out → space.filter_in`, `space.reverb_out → mixer.in_2` |
| DP-6 | RADIO → DISSOLVE → ROOM → mixer | `radio.audio_out → dissolve.audio_in`, `dissolve.audio_out → space.filter_in`, `space.reverb_out → mixer.in_2` |
| DP-7 | LOOP → KORUPT → ROOM → mixer | `loop.audio_out → korupt.audio_in`, `korupt.mixed_out → space.delay_in`, `space.reverb_out → mixer.in_2` |
| DP-8 | One source in parallel through several modules | `radio.audio_out` into `korupt.audio_in`, `dissolve.audio_in`, `space.filter_in` and `loop.audio_in`; `korupt.mixed_out → mixer.in_2`, `dissolve.audio_out → mixer.in_3`, `loop.audio_out` and `space.reverb_out` both into `mixer.in_4` (a sum); channel 1 on (the voice as well) |
| DP-9 | LOOP capturing a processed signal | `rings.audio_out → space.delay_in`, `space.reverb_out → loop.audio_in`, `loop.audio_out → mixer.in_2`: LOOP records the resonator through ROOM's delay and reverb, a feedback point (RT-07) |
| DP-10 | The P1 instrument | No cable but the default patch; channel 1 on |
| DP-11 | LOCAL's melodies with the resonator's ambience (A32) | `local.audio_out → mixer.in_2` (dry), `local.audio_out → rings.audio_in`, `rings.audio_out → space.filter_in`, `space.reverb_out → mixer.in_3` |
| DP-12 | KORUPT's sub-oscillator into the mixer (A32) | `radio.audio_out → korupt.audio_in`, `korupt.subharmonic_out → mixer.in_2` |
| DP-13 | LOOP independent of RADIO (A32) | `local.audio_out → loop.audio_in`, `loop.audio_out → mixer.in_2`; LOOP out of the voice; channel 1 on (the voice plays the radio) |
| DP-14 | ROOM and LOOP in feedback (A32) | `radio.audio_out → space.delay_in`, `space.delay_out → loop.audio_in`, `loop.audio_out → space.delay_in` (a sum with the radio), `loop.audio_out → mixer.in_2`; LOOP out of the voice: RT-07's loop through cables alone |

## 8. Gain staging (§4 of the owner's instruction)

**Measured through the routing, not changed:** for each output in §3, with the radio fixture, LOCAL and silence, at the defaults and at each module's loudest settings:
- RMS, peak and DC at the jack;
- where it is clamped or clipped next.

Set against the registered findings: ROOM's input level (up to +2.2 dBFS RMS where it was qualified at −6), KORUPT into the resonator (16 to 24 dB above the radio's staging), and KORUPT's raw voices, which carry DC.
- **The result is a report** (`docs/p2/evidence/`), with proposals for the owner.
- **Nothing is staged in this increment.** A staging change alters an accepted sound, so it is the owner's decision, made through comparative renders.
- **RP-21's maximum reachable drive** is written down again for the new paths before any of them is measured (RP-21's rule).

## 9. Decisions (provisional; built with the first answer)

| | Question | Built with |
|---|---|---|
| RD1 | A cable into a normalled input | **Replaces the normal** (as Moog's semi-modular instruments). Supplementing goes through the mixer **Amended: A42 (§12).** |
| RD2 | How a module leaves the voice | **Its existing switch** (KORUPT on, ROOM on, DISSOLVE's place) and, new, **LOOP's IN VOICE**. A module runs whenever it is heard, in the voice or by cable **Amended: A42 (§12).** |
| RD3 | **DISSOLVE (for the owner)** | **One patchable DISSOLVE:** the instance before (or instead of) the resonator. The one after it stays inside the voice, so its two places and their trims are unchanged. Other answers: the second instance as a second module; or a third instance, independent of the voice (another 1 to 2 MB) |
| RD4 | Where LEVEL acts | **On the master**, after the mixer, as "the output" it has always been called; the default is the same samples |
| RD5 | The mixer's laws | As §5: unity at 0.75, a balance for PAN, mono placed by it |
| RD6 | The mixer's normals | **Channel 1: the voice; 2 to 4: none.** RADIO B and FIELD NOISE, the provisional sources of the earlier plan, do not exist yet **Amended: A42 (§12).** |
| RD7 | Several cables into one input | **Audio: up to four, added.** CV: one, until the combination law |
| RD8 | Loops | **Refused, but through LOOP's input**, one sample late. A bounded feedback point for the other processors (P2's "Bounded feedback routing") is later, with its RP-21 qualification |
| RD9 | Latency | **Reported `late`, always;** the mixer aligns; nothing else does |
| RD10 | A cable change | **5 ms out, adopt, 5 ms in** |
| RD11 | **MIC's audio (for the owner)** | **The standalone only;** silent in the plug-ins, which keep their bus layout: an audio input would change what the hosts see and load. Heard only through a cable (nothing is normalled from it). With speakers, the microphone can feed back acoustically: the ceiling bounds it, PANIC stops it **Amended: A14, A18.** |
| RD12 | Cables' values | **Non-finite to 0; audio cables clamped to ±12, CV and trigger cables to ±4;** the engine's inputs at ±4; normals untouched **Amended: A58 (§16.11).** |
| RD13 | The jacks' scale | **Rings at the voice's × 0.5; KORUPT's three voices raw (KP-1), MIXED with VINTAGE's trim** **Amended: A42 (§12).** |
| RD14 | Scope | **Audio routing, the mixer, and KORUPT's three CV outputs.** Triggers, signed CV, CV fan-in, new destinations, DRIFT A and B and GLUE are the rest of P2 (§3) |
| RD15 | ROOM's three processors | **One module's three sockets pairs, one control clock and one CLEAR:** the code moved into three calls, not rewritten; in the voice's order they are today's call, sample for sample |

## 10. Order of work, branches and resources

1. **This registration** (`p2/routing`, from `p1/loop`; draft PR, base `p1/loop`).
2. **LOOP's waveform and splice editor** (`p1/loop-ui`, from `p1/loop`; its own registration and draft PR).
3. **The routing:**
   - `p1/loop-ui` merged into `p2/routing`, and the PR's base moved to it;
   - the graph's rules, the plan and execution with the existing ports;
   - RT-01, RT-06 to RT-09, and RT-13's pilot.
4. **The ports and normals of §3,** ROOM's split (RD15), RT-02 to RT-05.
5. **The mixer** and the master, MX-01 to MX-04, RT-11.
6. **The rest of the checks:**
   - state, RT-10 and RT-14;
   - the existing CV routing under the new plan (COUPLE, depths, STRIKE's hits unchanged);
   - PANIC, RT-12;
   - gain staging, RT-16;
   - RP-21's hook, RT-17.
7. **The candidate:**
   - regression, RT-13 in full and RT-15;
   - a sealed standalone, AU and VST3 candidate, with a concise audition guide;
   - the patch field large enough for every socket (the prototype interface, not P4's design).

**Resources (estimate, low to high):**

| Item | Estimate | Basis |
|---|---|---|
| Builds | about 15 to 40 incremental builds | Reusing `build/` |
| RP-21 | one full run (≈ 40 min) and the routed runs | |
| Candidate | about 250 MB | `p1-loop`'s 241 MB, its renders reused |
| Disk headroom | to be checked before the seal | |

No paid service and nothing installed. **Stopping points:**
- RT-13's pilot;
- any RT-01 failure that is not a bug in the new code;
- an owner's answer to RD3 or RD11 that changes §3.

## 11. Amendments (2026-12-06, before the routing's code; provisional, built with the first answer)

| | Amends | Decision, and why |
|---|---|---|
| A1 | §4 Cycles, RT-06 | **A cable's validity depends on the set of cables, not on the order they were made in.** `connect` refuses a cable that closes a loop through cables and modules, except a loop that goes through LOOP's input; a module's inputs reach its outputs. **Normals and voice places are resolved in the plan.** Cables come first, then each normal, then each voice place, in the voice's order. A normal or place that would close any other loop is suspended while what causes it is there: the input hears nothing of its normal, or the place is bypassed. The panel says so. Pulling a cable can bring back a normal that closes a loop, so suspending normals is needed in any case. **Why:** a check that included normals would accept or refuse a cable depending on which was made first. A saved patch would then load differently once `disconnect` had reordered it. RT-06 gains "saved, loaded, equal" after every sequence of edits. |
| A2 | §4 Repatching, RD10 | **`resonator.audio_in` keeps P1's crossfade between its sources** (30 ms), generalized to any source plugged into it. RD10's 5 ms out, adopt, 5 ms in applies to every new input. **Why:** RT-01. The swap between RADIO and LOCAL is accepted P1 behaviour. |
| A3 | §2 Execution | **A module that does not run leaves exact zeros at its outputs.** Its outputs are cleared when it stops. `reset()`, PANIC and the non-finite guard clear every output and the mixer's alignment lines. **Why:** each output holds its last sample from one sample to the next; without this, a cable from a module that has stopped would read a frozen value. |
| A4 | §10 Order | **The port registry, as data, comes forward into step 3 with the graph's rules,** so that RT-06 runs over the real registry. RT-07 needs `loop.audio_in` and RT-09 needs the mixer, so they run when those exist: steps 4 and 5. **RT-13's pilot measures the framework's overhead on the full voice:** everything on. Each module exists once, so that is every module running. It does not measure the cables' sanitizing, the fan-in sums or the mixer. RT-13 in full stays at step 7. |
| A5 | RT-01 | **RT-01's oracle is extended before the engine changes.** Digests are rendered from the engine as it is at `7e5afd9`, at 44.1, 48 and 96 kHz, for: LOOP capturing and playing, its knobs moved; a swap to LOCAL and back mid-render; and patches of control cables other than the default. LI-01's digests cover the rest. Each pure refactor passes the oracle before the next starts: ROOM's split, LEVEL to the master, then the voice as nodes. |
| A6 | §2, §4, A1 (2026-12-06, with the rules' code) | **The rules count loops over processors and audio cables.** A processor is a module, except ROOM, whose filter, delay and reverb are three; the voice is one, its input reaching its output. A cable may not join a processor to itself. Control cables close no loop: they are read at the control rate. **LOOP's input closes loops by its normal too:** with `loop.audio_out → resonator.audio_in`, its normal, the excitation, is read a sample late. **The plan depends on the graph alone, not on the switches.** A place is suspended, or not, as if its switch were on, so turning a switch on never closes a loop. As a result, an edge into LOOP's input that closes a loop only through a place is read a sample late even while that place is off. **The plan's steps** are the processors and the voice's stages between them (VOICE IN, after LOOP, after KORUPT, after DISSOLVE, the reference, the wet, VOICE OUT). The master is not a step: it runs last, whatever the plan. **The patch field:** a cable dropped on a taken input replaces what is in it, as in P1; with Shift held, it is summed. **Why:** one reading of "loop" for the rules and the plan. A plan rebuilt at each switch would couple the plan to the host's parameters. |
| A7 | A5 | **LEVEL's move to the master and the voice as steps landed in one commit (`5970111`) and passed the oracle together,** not one after the other: RT-01 11 of 11, LI-01 68 of 68 at three rates, ctest 16 of 16. |
| A8 | §2 Execution, A1, A4 (2026-12-06, with the engine's steps) | **The engine checks a plan where it adopts it, at the control rate.** A plan that is not valid leaves the one before in use. **The voice runs one step at a time, in the voice's order,** with ROOM's clock once a sample before and after its three and the master after them all. A plan's own order waits for the modules to read their inputs from the patch: until then a reordered step would read the voice's path before it is written. The repatching test showed this, with a step of 0.03 or more in the output. **RT-13's pilot** (`wildband_routing_tests --cost`: the full voice at 96 kHz in blocks of 32, KORUPT and ROOM on, LOOP playing with its knobs at 1, DISSOLVE half and half, each resonator model, best of 3, offline on the development Mac). Before the steps: a mean of 11.1 to 11.8 µs per block, 3.3 to 3.5 % of the period. After: 11.8 to 12.5 µs, 3.6 to 3.8 %. The worst block was 35 to 39 µs (about 11 %) both before and after; that figure includes the machine's own interruptions. RP-16's device sweep at the candidate decides against LP-14's limits. **Why:** A1, and an overhead measured, not assumed. |
| A9 | §2, §4, RD12, A1, A3, A5 (2026-12-06, before the modules' ports) | **RT-01's oracle gains two renders,** rendered at `9a0dbf2`, whose ten others are still the same samples: DISSOLVE's places, the mode, KORUPT and ROOM switched mid-render (the resonator resting while DISSOLVE is alone, then returning); and tuner static with retunes and PANIC. **What a suspended place leaves.** LOOP's, KORUPT's and ROOM's: the voice's path passes on unchanged, as with the module's switch off. DISSOLVE's: as with no place (the resonator hears the excitation, and the wet is not DISSOLVE alone; the resonator runs). The resonator's: the wet hears nothing of it. Passing the resonator's input on instead would put it `late` samples ahead of the dry. **RD12 and P1's cable:** RADIO and LOCAL into `resonator.audio_in` keep P1's arithmetic, not sanitized again. RADIO's static is added after its input is sanitized, so it can pass ±4. Every other cable is sanitized where it is read. **Two states per module:** *in the voice* (its place on, or its fade not yet ended, and not suspended) and *runs* (in the voice, or heard by a cable from one of its outputs into a module that runs, at the control rate). The voice's arithmetic follows the first: VOICE OUT takes P1's ROOM-off expressions while ROOM is not in the voice, even while a cable keeps ROOM running. Reset and erase follow the second: KORUPT starts empty, ROOM's tails go and DISSOLVE forgets when it stops running, whether its switch or a pulled cable stopped it. LOOP runs by its own state, capturing or sounding, as in P1. **Each module's step writes its outputs every sample:** zeros when it does not run (A3). The voice's points that are normals' sources (after VOICE IN, after LOOP, after KORUPT, the resonator's excitation, the wet, VOICE OUT) are kept from one sample to the next, so that a read one sample late finds that point and not a later stage. **Why:** A1 said "bypassed" without saying what passes; the resonator's latency makes that a real choice. The rest keeps the normalled path P1's arithmetic. |
| A10 | §4 Repatching, RD10, A8, A9 (2026-12-06, with the modules' ports) | **The modules read their inputs from the patch and run in the plan's order, in one commit with RD10.** The repatching test showed that the plan's order cannot go live without RD10: a cable into a mixer channel or a module's input is otherwise heard at once, a step of up to 0.10. **RD10 as built:** the newest valid plan is the one to adopt. The audio inputs it changes (their cables, or their normal suspended or back) and the places it suspends or brings back fade out over 5 ms, still reading the plan in use. At their zero the plan is adopted, and they fade in. `resonator.audio_in` keeps its own crossfade (A2) and the control inputs their glide, so a plan that changes only those is adopted at once, as before. A newer plan arriving during a fade replaces the one waited for. A new instance's first block, and the first after a reset or PANIC, takes its plan at once. **A suspended place is silenced at the place.** Its module goes on by its own switch, so that its outputs stay available to cables; the fade makes the change. DISSOLVE's suspended place also counts as the choice A9 gives, for its weights and the resonator's rest. **RT-13's pilot after this:** a mean of 13.2 to 13.8 µs per block (3.9 to 4.1 % of the period), the worst 38 to 42 µs (11.5 to 12.6 %). Before the steps it was 3.3 to 3.5 % and about 11 %. That is inside LP-14's 20 % for everything at once; RP-16's device sweep decides. **Not yet built:** a module run because a cable hears it (the running set), LOOP's IN VOICE, MIC's audio, KORUPT's control outputs, RT-07 and RT-08. |
| A11 | §2, RD2, A9, A10 (2026-12-06, the running set) | **The running set as built.** At the control rate, after LOOP's actions, what is heard is found from what runs (the voice's places, the mixer, LOOP while it runs) back through the audio cables, until nothing changes; ROOM's three are one module. A module heard only by a cable starts from its reset with its own knobs (KORUPT empty, ROOM cleared), and stops and forgets when it is neither in the voice nor heard, as A9 says. The resonator resting while DISSOLVE is alone runs again once a cable hears it. **LOOP's IN VOICE** (`Controls::loopVoice`, on by default): off, LOOP's place fades over 20 ms (KORUPT's fade) and the voice is as with LOOP empty, every sample, while LOOP plays at its output. Its saved choice and its control are step 7's. **P1's repatching test** (`tests/Tests.cpp`) draws its cables from P1's ports again, as accepted on `main`. The port registry had widened its draws to every port, and it passed only while a module off was silent. With the running set, KORUPT's square into a mixer channel steps by itself (0.6), which its absolute bound of 0.03 counts as a click. P2's ports are RT-08's, whose bound is relative to the steady signal. **RT-13's pilot after this:** a mean of 3.8 to 4.0 % of the period, the worst 11.7 to 12.3 %, as before. **Not yet built:** RT-07, RT-08, KORUPT's control outputs, MIC's audio. |
| A12 | RT-08 (2026-12-06, measured) | **RT-08 as written is not met. The suite reports it, and the owner decides.** Measured at the master with every module on: each audio input plugged, pulled and moved at 1.5 s, against the render with the plan before and the one with the plan after, over the same 100 ms (for LOOP's input, LOOP's playback of a capture made across the change). Every render has the same plan while LOOP captures. **Worst step over 72 sides, sine / radio fixture:** KORUPT on 1.02 / 1.16 x (`resonator.audio_in` pulled, inside A2's 30 ms crossfade); KORUPT off 1.34 / 1.00 x (`rings.audio_in` pulled). **Worst envelope:** KORUPT on +0.80 / +0.84 dB; off +1.99 / +1.16 dB. **The measure sees a click:** the same changes switched in one sample give 1.68 / 2.06 x with KORUPT on and 7.9 / 19 x with it off, at 0 ms. With both fades 10 times longer (RD10 and A2), no step is above 1.08 x, so the steps are fade length. RD10 alone at 10 or 20 ms still leaves 1.30 x with KORUPT off (`space.filter_in` pulled, at 79 ms, after its fade). **The envelope's excess is not the switch's:** switched in one sample it is the same (+0.87 / +2.33 dB), and with ROOM's delay and reverb at 0 the sine's goes. The old tails and the resonator's ringing sum with the new input after the change, which neither steady render has. **For the owner:** amend RT-08's reference (R3), or lengthen A2's crossfade (P1's accepted sound; RT-01's swaps hold it exact) or RD10's. Until then the suite asserts only that nothing is non-finite and that at each input a change alters the output (LOOP's input otherwise passes vacuously), and prints the bounds. **P2's ports have no click bound in the suite yet:** A11 returned P1's test to P1's ports. |
| A13 | RT-07, RD8, A9 (2026-12-06, measured) | **RT-07 as built.** Every two- and three-module loop, each output into each input (2418), is refused as it closes, and the same loops through LOOP's input are accepted. DP-9 with LOOP in the voice gives the same samples at 32 to 4096-sample blocks: LOOP records the resonator through ROOM's delay and reverb, and plays into the voice before it. **A suspended place is out of the voice**, as A9 says; the first build kept its module running. KORUPT, ROOM and the resonator, suspended and heard by no cable, stop and forget. When the cable goes they run again from their reset, and the place fades in through RD10 and the module's own fade. **The build-up bound is not met, by 2 %, and RD8's reason is incomplete.** LOOP never plays while it captures, but ROOM's delay and reverb carry its last playback into the next capture. Over 30 s of capture and play every 1.5 s with the radio fixture, LOOP's output peaks at 0.418 against the input's 0.408 (+0.19 dB). Per cycle it rises from 0.29 to about 0.39 and stays there (first 15 s 0.408, last 0.418); without the feedback path (LOOP out of the voice) it peaks at 0.374. It converges. **For the owner:** amend RT-07's bound (R3), or change what the feedback point records. Until then the suite reports it and asserts that nothing is non-finite. **Restores** of a suspended place are RT-10's (step 7). **RT-13's pilot after this:** a mean of 3.9 to 4.1 %, the worst 11.7 to 12.1 %. |
| A14 | §3 KORUPT and MIC, RD11, A9 (2026-12-06) | **KORUPT's control outputs as built.** `korupt.lock_out`, `tracking_out` and `glitch_out` carry KORUPT's LOCK, TRACKING and GLITCH every sample (0 while it does not run), as its DSP gives them driven directly (RT-02, exact). The control inputs read them at the control rate, from the same array as the radio's and the room's. A control cable from one wakes KORUPT as an audio cable does: A9's "heard by a cable" is any cable. **MIC's audio is not built: RD11 meets the microphone's isolation.** The instrument declares no microphone use, so macOS never asks it; only the "WILDBAND Room" helper may open the microphone, and no audio leaves it (`src/RoomHelper.mm`; EVIDENCE-LOG, "Microphone prompt"). RD11's "the device's first two inputs" needs one of two changes, each the owner's: the standalone opens an input device and may then cause the prompt; or the helper sends its audio to the instrument, and audio leaves it. Until then `room.audio_out` is silent, as RT-02 says. |
| A15 | RT-08, A12 (2026-12-06, measured) | **A12's "the steps are fade length" is not established: it compared two windows.** Its fades 10 times longer were judged over 1 s, the engine as built over 100 ms. Over the same 1 s the engine as built gives, sine / radio fixture, 1.04 / 1.11 x with KORUPT on and 1.13 / 1.01 x with it off (envelope +0.12 / +0.59 and +1.26 / +1.73 dB), against 1.07 / 1.08 x and 1.01 / 1.01 x (+0.34 / +0.80 and +0.05 / +1.00 dB) with the longer fades. Its worst steps fall 0.5 to 0.8 s after the change, long after either fade: over a long window the measure compares a render whose state has diverged from both steady ones, and the steady signal's largest step grows with the window. **What stands:** switched in one sample the steps are 1.68 to 19 x, so the fades are what keep them near 1; and the envelope's excess is not the switch's. **What changes for the owner:** no measurement now supports lengthening A2's crossfade or RD10; the open question is RT-08's reference (R3), which as written depends on the window it is judged over. **Asserted from now, as a regression guard and not as RT-08 met:** with the 1 kHz sine and KORUPT on, as the suite renders, no change's step above 1.1 x over 100 ms (0 of 72 sides; with KORUPT off over 1 s it fails, 1 side, so it can). |
| A16 | RT-08, A12, A15 (owner's R3 decision, 2026-12-06; registered before its qualification) | **RT-08's method is amended; its bounds are not.** The owner authorized an amendment to how RT-08 measures, not a relaxed threshold: 1.1 x and +0.5 dB stay. The old test conflated a switch's discontinuity with the modules' own evolution, the resonator's ringing and the effects' tails. It becomes three parts. **RT-08a, switching.** Deterministic sines, and windows set by the mechanism, in seconds, the same for a transition and its references: RD10's inputs and places, from the sample the plan is handed over to 15 ms after (5 ms out, 5 ms in, a control tick either side at 44.1 kHz and up); A2's `resonator.audio_in`, 150 ms (its 30 ms one-pole to 1 %: 138 ms); the mixer's MUTE, 15 ms; LEVEL and PAN, 75 ms (15 ms to 1 %: 69 ms). Measured at three points: (1) each audio input as its module reads it, after RD10's gate (for `resonator.audio_in`, the crossfaded excitation; a test reading that changes no sample); (2) `mixer.mix_out` for the paths with no memory between input and mix (`mixer.in_1` to `in_4`) and for the mixer's operations; (3) `mixer.mix_out` for every other input. Pass at each: the largest sample-to-sample step inside the window at most 1.1 x the larger of the before and after renders' over the same window. Domain: sines of 100 Hz and up. A linear fade over T on a sine of frequency f has the step ratio sqrt (1 + (1 / (2 pi f T))^2): with T = 5 ms, 1.1 at 69.5 Hz and 1.05 at 100 Hz. Below that the fade's own slope is the step, which is not a click; at (1) the ratio is that formula by construction, so (1) catches a fade bypassed or a plan adopted off its zero, and (2) and (3) are the evidence that can fail. **Decided before measuring:** a step above 1.1 x at (3) inside the window is a switching finding for the owner, whatever its cause; outside the window it is RT-08b's. A12's 1.34 x with KORUPT off is classified by this rule, not by its size. **Negative control, per case:** the before and after renders spliced at the before render's largest sample in the window must exceed 1.1 x; a case where it does not is reported as vacuous. Coverage: KORUPT on and off; the twelve audio inputs, each plugged, pulled and moved; the mixer's MUTE, LEVEL (0 to 1 and back) and PAN (0 to 1 and back) on each channel (MX-03, with the mixer). The 1 kHz guard at the master over 100 ms (`bd7da40`) stays as it is. **RT-08b, evolution and tails,** at `mixer.mix_out`: for a moved cable, superposition is the reference: the render with the old source faded out alone, plus the one with the new faded in alone, minus the one with neither (exact for a linear path). The transition's 10 ms envelope never more than +0.5 dB above superposition's. A plugged or pulled cable has no such reference: its envelope against the larger of before and after is reported, not bounded. A nonlinear module (KORUPT, DISSOLVE) that departs from superposition is a finding, reported. **RT-08c, gain and protection,** at `mixer.mix_out`, before LEVEL and the ceiling, which would hide it: the 36 changes, one every 250 ms, cycled 20 times, with a second change 3 ms into every fifth one's fade. Each cycle's peak at most +0.5 dB above the first cycle's; the master never above the ceiling; nothing non-finite. PANIC 3 ms into a fade: exact silence at the master within 25 ms (RT-12's bound), and nothing comes back without its gesture. **Development and held-out.** Everything measured so far is development: the 1 kHz sine at 0.5, LOCAL's test source, the radio fixture (the test source at 0.73 fs), the change on a control tick at 1.5 s, 64-sample blocks, 48 kHz, and every figure in A12 and A15. No bound here comes from them. The development cases from now on: RADIO a 1 kHz sine at 0.5, LOCAL a 330 Hz sine at 0.4. Held out, run once, at the candidate's revision: RADIO sines of 157 Hz at 0.8 and 2.93 kHz at 0.25, and 440 Hz with 1.25 kHz at 0.3 each; LOCAL a 523 Hz sine at 0.6; the fixture at 0.61 fs; the change 7 samples after a control tick, and at 1.5 s plus 4999 samples; a second change 3 ms into the first's fade; blocks of 1, 37 and 512 samples; 44.1 and 96 kHz. ctest runs the development cases; `--qualify` runs the whole matrix, and its output goes to `docs/p2/evidence/` with the revision. **The fades are not lengthened** without evidence that a longer one improves a measured or audible switching artifact. |
| A17 | RT-07, A13 (owner's R3 decision, 2026-12-06; registered before its qualification) | **RT-07 distinguishes bounded regeneration from accumulation.** A processed signal above its input's peak is not by itself a failure. **DP-9, the development fixture (A13):** LOOP's output peak at most +1 dB above the input's. Provisional, for DP-9 only, and not a feedback safety criterion. A13 measured +0.19 dB. **Every configuration, against the same one without the feedback path** (LOOP out of the voice, as A13): the radio fixture, capture and play every 1.5 s for 40 cycles. Per cycle, the peak at `loop.audio_out` with the path over the peak without it. That ratio must stop rising: over the last ten cycles at most +0.2 dB above its largest over cycles 11 to 30. The fixture's own variation cancels in the ratio, since both renders hear the same input. Configurations: the fixture at 1.6 (DP-9's), 0.5 and 0.05 (low enough that the loop's saturators work near their linear region, so convergence cannot rest on them; checked when it runs); LOOP LEVEL at its default and at 1; ROOM's REPEATS and DECAY at their defaults and at 1. Also: nothing non-finite; the wires in the loop (`rings.audio_out`, `space.delay_out`, `space.reverb_out`, `loop.audio_out`) never at RD12's clamp of 4; the same samples at 32 to 4096-sample blocks; PANIC mid-cycle gives exact silence at the master and on those wires within 25 ms, LOOP stopped with its loop kept, and nothing back without its gesture; the unsupported loops refused, as before. Development: DP-9's fixture at 0.73 fs. Held out, run once at the candidate's revision: the fixture at 0.61 fs, and at 0.25. ctest runs DP-9 and the low level; `--qualify` the rest. **Tests and documents only:** the sound and LOOP's recording are unchanged. **Corrected: A20.** |
| A18 | RD11, A14 (owner's decision, 2026-12-06) | **MIC's audio: the owner approved option A, the standalone opening an input, with requirements. Its shell part waits on a conflict with the evidence; the engine's part is built.** The requirements: an independent patchable source (a microphone, or a guitar or synthesizer through an interface); explicit activation, as RECEIVE; off by default and after a restart, never saved; no microphone prompt at an ordinary start; the permission declared, and a refusal or a missing input handled clearly; no normal; PANIC silences it and keeps it off until its own gesture; the Room helper's isolation and modulation unchanged; nothing changed in the AU and VST3. **The conflict.** EVIDENCE-LOG ("Microphone prompt at launch", 2026-11-27) established that an app declaring microphone use is shown the prompt as soon as any IO proc is created on a device with input streams, output-only included, and the call waits for the answer; after "Don't Allow" the owner then had no usable output. A standalone that opens an input must declare that use, so on an interface with inputs it would be asked at start while the decision is undetermined. That is why the declaration was removed. My description of option A ("may then" ask) was incomplete. **The engine's part, the same under any answer:** `room.audio_out` carries a stereo stream the shell hands the engine (a mono input on both sides), sanitized as a cable (RD12), only while MIC is on, fading over 5 ms on and off. It is off by default; PANIC turns it off and clears it; the plug-ins hand it nothing. **For the owner:** (a) as approved, accepting the prompt at the first start on an interface with inputs, and testing what "Don't Allow" then does to the output; or (b) a second helper, separate from the Room helper, with its own declaration and permission, started only by MIC's activation, its audio handed to the instrument through shared memory. The instrument would keep declaring nothing; an input on another device than the output would need resampling. |
| A19 | RT-08, A16 (2026-12-06, the development set) | **RT-08 as amended, on the development set; the held-out run is still to come, once, at the candidate's revision.** The probe (`WILDBAND_ENGINE_PROBE`, defined only in the routing tests) reads each input as its module read it, and calls the test after each sample; it changes no sample (RT-01, 12 of 12 exact in the same binary). **RT-08a.** KORUPT on: 100 measures, worst 1.035 x, none above 1.1 x. KORUPT off: 114 measures; at the inputs and on the memoryless paths none above 1.1 x. At the mix through the modules, 7 are above, each inside its window, so by A16's rule they are switching findings for the owner: `korupt.audio_in` plugged 1.13 x (left, 4.7 ms); `rings.audio_in` plugged 1.15 x and pulled 1.32 x (right, 14.9 ms); `space.filter_in` plugged 1.17 x and `space.delay_in` plugged 1.18 x (right, 10.4 ms); `space.reverb_in` plugged 1.12 x (left) and 1.16 x (right, 13.9 ms). Their instant switches give 2.0 to 8.6 x. Six follow the signal's peak: inside the window the peak rises 1.11 to 1.34 x over the larger of before and after, as the old state's tails and the new input overlap where the fade-in ends, and the step rises with it. The seventh is KORUPT's own response to its input fading: the peak is unchanged (0.999 x), and the step in its square-edged output is 1.13 x. None is a discontinuity, but A16 decided beforehand that inside the window they count, so they stay the owner's. The suite records them: none may grow, and no other may appear. **The fades:** with RD10 at 10 ms there are 6 findings (worst 1.32 x); at 20 ms, 4 (worst 1.17 x), partly different ones. No clear improvement, so RD10 stays at 5 ms. **Vacuous:** 38 measures with KORUPT on and 24 with it off have no instant switch above 1.1 x, and the suite lists them. Most are LOOP's input, whose normal is the radio's own excitation, and points at the mix where the modules' memory keeps the two renders close through the window. **RT-08b.** A moved cable against superposition: worst +0.45 dB (KORUPT on, `dissolve.audio_in`) and +0.13 dB (off). Plugged and pulled against the larger of before and after: up to +1.07 dB, reported. **RT-08c.** 720 changes: each cycle's peak within -1.12 to +0.49 dB of the first's, with no trend, so nothing accumulates; the master never above the ceiling; PANIC 3 ms into a fade gives exact silence from 25 ms. The routing suite takes 27 s. |
| A20 | RT-07, A17 (2026-12-06, the development set) | **RT-07 as amended, on the development set. DP-9's provisional bound is met; A17's ratio criterion is not, as registered, and RT-07 is not qualified.** LOOP's output peaks at 0.4176 against the input's 0.4084, +0.19 dB (at most +1 dB). Block independence, the refused loops, nothing non-finite and PANIC mid-play pass: exact silence at the master and on the loop's wires from 25 ms, LOOP stopped with its loop kept. **The ratio:** on DP-9 the last ten cycles' largest is 3.0725 dB against cycles 11 to 30's 2.5215 dB, +0.551 where the bound is +0.2. The low level (0.05) meets it (1.374 against 2.169), as do the four other development configurations (0.5 at the defaults; ROOM's REPEATS and DECAY at 1, at 1.6, 0.5 and 0.05: -0.47 to +0.64 dB against 0.58 to 0.88). **The series is bounded; the statistic is what fails.** Per cycle the ratio rises within two cycles to about +1 to +3 dB, then scatters by about 1 dB with no trend: over cycles 11 to 40 the slope is +0.019 dB per cycle at the peak and +0.014 RMS. A diagnostic over 160 cycles (`--rt07-long`; its reading written down before it ran: about +2 dB by the end if that slope were real) gives means of +1.42, +1.14, +1.45 and +1.11 dB over cycles 11 to 40, 41 to 80, 81 to 120 and 121 to 160, and a slope of -0.0008 dB per cycle over cycles 11 to 160. A comparison of two maxima on a series that scatters this much fails by chance in a fair share of configurations. **Corrections to A17:** (1) the fixture's variation does not cancel in the ratio: the feedback changes what LOOP records, so the two renders' playbacks differ by more than a gain, which is the scatter above; (2) 0.05 is not a linear-region case: KORUPT (on in DP-9), whose MIXED replaces the excitation, gives the same peak whatever it hears (`dissolve.audio_in` 1.350 at 1.6, 0.5 and 0.05, where the excitation is 0.408, 0.128 and 0.013), and at 0.05 LOOP's own playback (0.444) is most of what KORUPT hears; the level axis does not test what A17 says; (3) LOOP LEVEL's default is 1, so its axis was vacuous (the same samples) and is not run. The loop's wires peak at 0.47 to 0.61, under the master's ceiling (0.89) and RD12's clamp (4); whether a saturator inside the loop is what bounds it is not established. **For the owner (R3):** a replacement for the statistic, proposed in the PR. Until it is registered the suite reports every cycle and holds DP-9's excess at its recorded +0.551 dB, so a regression still fails, and **RT-07's held-out cases are not run:** they run once, after the replacement. `--rt07-configs` runs the other development configurations. |
| A21 | A18 (2026-12-06, built) | **MIC's audio, the engine's part, as built.** `Controls::mic` (1 on; anything else off, never saved) and a `process` taking the stream beside the radio's and LOCAL's (the old one hands none: the plug-ins and every shell today). `room.audio_out` carries the stream, sanitized as a cable, only while MIC is on and a stream is handed in, fading over RD10's 5 ms. PANIC turns it off and holds it off until its control is seen off and then on again, at a control tick. Tested in the routing suite: off by default with a stream handed in; on, the stream exactly after the fade, a non-finite sample 0 and 9 clamped to 4; on with none handed in, silent; PANIC's hold; with MIC on and no cable from it, the default patch's output exactly as without MIC. RT-01 stays exact. **No shell sets it yet:** the standalone's part waits on the owner's answer to A18's conflict, and the AU and VST3 hand it nothing (A18). |
| A22 | §5, MX-01 to MX-04, RT-11 (2026-12-06, built; the development set) | **The mixer, as built, on the development set.** Each of the four channels goes through LEVEL ((x / 0.75)²), PAN (§5's balance) and MUTE (RD10's 5 ms glide); LEVEL and PAN are smoothed as the other knobs (15 ms) and start where the first block gives them; a channel with nothing in it is skipped. At their defaults every gain is exactly 1, so channel 1 passes the voice bit for bit and RT-01 stays exact (12 of 12). The meters: each channel's peak after its gains, per block, held and decaying (×exp(−t / 0.3 s), 20 dB in about 0.7 s); PANIC clears them. **Host parameters:** `mixer.level_1..4`, `mixer.pan_1..4`, `mixer.mute_1..4`, hint 6, the 31st to the 42nd, after LOOP's five; LEVEL and PAN knobs at 0.75 and 0.5, MUTE a switch, off. VST3: the declared order. AU: JUCE's order, observed in this first mixer build as LEVEL 1–4, MUTE 1–4, PAN 1–4, and frozen in `PluginCheck`. **State:** the twelve by ID and LOOP's IN VOICE (`loop.voice`, read strictly: "0" alone is off); a state without them gives their defaults and IN VOICE on; nonsense is clamped into 0..1 and MUTE snapped at 0.5. **MIDI:** targets 42 to 53, named `mixer.*`, after LOOP's actions (the 42 before keep their numbers); a controller moves LEVEL and PAN as a knob, MUTE is on from 64. The standalone saves them as `param` and `cc` + their IDs, and `loop.voice`. **The panel:** MIXER after ROOM in both shells (84 px more: 980 × 1098) and IN VOICE on LOOP's panel; not the graphical redesign. **Results:** MX-01 each channel bit for bit at its defaults; MX-02 worst 0.00000 dB from §5 over 299,488 samples, stereo and mono, exact zeros where the gain is 0; MX-03 (RT-08a's method, A16) 48 measures, worst 1.000 ×, the instant switch above 1.1 × in all 48 (none vacuous); MX-04 a known peak within 0.1 dB at LEVEL 0.75 and 1, PANIC clearing every meter. `StateCheck` 85 of 85, `SettingsCheck` 110 of 110, `PluginCheck` 84 of 84 (and 16 of 16 against `p1-korupt-2`), the receive, hosted PANIC, lifecycle and tuner checks unchanged. `EditorCheck`'s layout (UI-01: the size, 119 controls, none missing, outside or overlapping) passes; its mouse-driven checks need an unlocked screen and are still to run. **Corrections during the build:** the standalone showed MUTE only from its timer, so a reopened window showed it off for a moment; found by `SettingsCheck`, fixed in both shells. `PanicCheck`'s LI-04 and PI-03 automate every host parameter but MODEL to 0.8, which now mutes the four channels: LI-04's PLAY was then silent (4 failures), and PI-03's "nothing re-arms" would have been silent for the wrong reason. Both now automate the MUTEs to off; LI-04 and PI-03 pass (15 of 15). The rollback check against `p1r-ui` (LI-09): 25 of 25. **Not yet:** RT-09's alignment lines (a channel whose source does not pass through Rings delayed by Rings's latency) come with RT-09; MX-03's held-out sets run with `--qualify`, once, at the candidate's revision. |
| A23 | RD9, RT-09, RT-02, RT-08 (2026-12-06, built; the development set) | **The mixer's alignment, as built.** A channel whose sources never passed through Rings (its resonator, or the voice after it, traced through every edge of the plan in use) is heard `late` samples later, as the voice is; one that did, or one with nothing in it, is not. `late` is Rings's latency: 102, 24 and 208 samples at 44.1, 48 and 96 kHz. A change of a channel's alignment (a cable moved upstream) crosses over in 5 ms; exactly the line's sample or exactly the input once there. Reset, PANIC and the non-finite guard clear the lines (A3). RT-01 stays exact (12 of 12, the voice's channel is never delayed). **RT-09:** the ten demo patches report `late` by the rate alone; LOCAL through Rings into channel 2 and straight into channel 3 sums to rings.audio_out plus LOCAL exactly `late` later, to the sample, at the three rates; the channels delayed, by demo patch, as §7's cables say (DP-3's 2, DP-4's 3, DP-8's 2 to 4; none in DP-5, DP-9, DP-10). **Expectations that follow RD9, not changed criteria:** MX-01, MX-02 and RT-02's sum compare the mix with the channel's input `late` samples earlier where RD9 delays it. **RT-08, compared with A19:** the alignment delays KORUPT's channel in the `korupt.audio_in` case (its input's normal, the excitation, comes before Rings, so it is delayed before, during and after the change: no alignment crossover happens there). The same plug-in, summed with the voice 24 samples later than before, now measures 1.130 × at L (A19: 1.133 ×) and **1.133 × at R (new above 1.1 ×; at most 1.1 × before)**. A diagnostic holding that channel delayed throughout (not committed) gives the same numbers: the finding is A19's KORUPT finding seen at the other side, not a click of the alignment. It is recorded for the owner with A19's seven (eight now); the 1.1 × threshold is unchanged. Every other RT-08 number as in A19 (worst 1.319 ×, `rings.audio_in` pulled; RT-08b unchanged); RT-08c's cycle peaks move (worst +0.105 dB with KORUPT on, +0.445 dB off; A19: +0.421 and +0.486), all within +0.5 dB. RT-07 unchanged. **Also built:** RT-12 at the engine (the ten demo patches, ROOM and KORUPT on, LOOP playing: exact silence at the master and every audio output from 25 ms after PANIC for 1 s; LOOP stopped, its loop kept; 10 of 10) and RT-14 (DP-1 and DP-9 interleaved in one process: each exactly as alone). The routing tests 99 of 99. |
| A24 | RT-13, RT-16, RT-17, §8 (2026-12-06, registered before the runs it names) | **Written down before measuring.** **RT-16: RP-21's maximum reachable drive for the new paths (§8, RP-21's rule),** from the design and the registered findings, before the report runs. Into any module's audio input through a cable: RD12's clamp, a peak of 4 (+12.0 dBFS), whatever is patched. The registered internal levels can reach it when cabled: up to 10.4 dBFS RMS into the output clip with LOOP and 16.5 at DISSOLVE alone (LQ-12), KORUPT into the resonator 16 to 24 dB above the radio's staging (KORUPT.md §10), ROOM's input up to +2.2 dBFS RMS where RQ-15 qualified it at −6 (ROADMAP, P2's gain-staging review). Into the master: channels 2 to 4 at most the clamp each, at LEVEL 1 (+5.0 dB), a peak of 21.3 (+26.6 dBFS) together; channel 1 the voice by its normal (P1's arithmetic, not clamped), 5 dB above its own level; then the master's tanh ceiling (0.89), past which nothing goes. The report measures each output alone (cabled into channel 2), at the defaults and at its module's knobs at 1 with channel 2's LEVEL at 1; the four-channel sum above is the bound, not a measurement. **RT-13's row for DP-8** (`--measure`, from the candidate's app, after RP-16's and LP-14's rows, which are unchanged): the same settings as LP-14's row with everything at once (two engines, the model switched every second; ROOM at its heaviest; KORUPT at its defaults; LOOP playing at its knobs at 1), through DP-8, the mixer at its defaults. At 96 kHz / 32: the worst callback at most 20 % of the period (a tail always ringing); 0 late callbacks; the positive control counted. The 48 kHz row is reported, not judged. If it fails, the design is reviewed, not the limits (RT-13). **RT-17 is not run in this candidate.** RP-21's harness (`tests/RingsTests.cpp`) drives Rings', KORUPT's and LOOP's DSP itself, not through the engine's plan; taking a patch changes its registered method, so it needs its own registration and run (hours, as LQ-12's 16 341 runs per setting). The failures on record (KQ-11, LQ-11) stand as they are. It stays open, for the owner to schedule. |
| A25 | RT-10, RT-11, RT-12, RT-15, RT-16 (2026-12-06, built; the development set) | **The shells and the built plug-ins.** **RT-10.** Each demo patch (its cables, the mixer, IN VOICE) saved and restored: in the plug-in's state (`StateCheck`), 10 of 10 exact (the state's bytes, the plan the engine plays, the mixer and its host parameters); in the standalone's settings (`SettingsCheck`), 10 of 10, the file saved again unchanged. A P2 state (DP-8's cables; LEVEL 2 0.6, PAN 3 0.3, MUTE 1 on; IN VOICE off; TONE 0.8, MODEL 1, KORUPT on, LOOP's SPEED 0.7) opened by the older builds' VST3 and AU, `p1-loop`, `p1-korupt-2` and `46a5101` (the installed rollback target): each drops DP-8's cables and keeps the default patch's, keeps what it knows and drops what it does not (KORUPT, LOOP), drops the mixer and IN VOICE, and plays 3 s, finite and sounding. Rolled forward, the newer build finds the mixer's defaults, LOOP in the voice and the default patch. 12 of 12 against each. **The old state plays as RT-01:** a state `p1-loop`'s own plug-in wrote (TONE 0.8, MODEL 1, KORUPT on, LOOP's SPEED 0.7), opened by the newer VST3 and AU, renders 3 s at 48 kHz exactly as `p1-loop` renders it, the test input in the radio's place: 0 of 288 768 samples differ in each; the control (MIXER LEVEL 1 at 0.74) changes 288 720. **And the old settings:** `p1-loop`'s settings writer lacks only the keys P2 added (IN VOICE, and the mixer's twelve values and CCs; `saveSettings`, against `9c655b7`), so a file this build writes, less those 25 keys, is in its form. It opens with the mixer at its defaults, LOOP in the voice, and TONE and the patch as saved; saved again it is the same file plus those keys at their defaults, unmapped; it plays. **Corrected before this record:** the first runs never reached RT-10 for `46a5101`, since `PluginCheck` sent a build without KORUPT to the older checks only; and the play check rendered the radio, which is silent offline (it connects in real time, PA-06). It now puts the test input in the radio's place, read as the instruments are made. And with no settings file of its own, the standalone starts from the owner's existing settings (a first-run copy, read only); the standalone checks now start each case from an empty file, so they no longer depend on the machine's settings. **RT-11.** The mixer's twelve are the 31st to the 42nd: the declared order in the VST3, the frozen order in the AU, with their defaults and steps (`PluginCheck`, 84 of 84). A state without them restores 0.75, 0.5 and off (RT-10's roll forward). **RT-12 in the plug-in** (`PanicCheck`, in real time, 48 kHz / 64): DP-8 and DP-9 with LOCAL in the radio's place, LOOP playing, PANIC from the editor's path and from CC 120. 8 of 8: exact silence for 1 s from PANIC's origin, LOOP stopped with its 1.10 s kept, the patch and the mixer unchanged; then notes, controllers and the host's release, prepare and reset bring nothing back for 2 s. The engine's ten demo patches (A23) stand. **Corrected:** the first run waited for sound before LOOP captured, and DP-9 has none until LOOP plays (its only unmuted channel is LOOP's), so its two cases were inconclusive. Moving that wait after LOOP's start then pressed CAPTURE before the host had begun, and all four were inconclusive. The check now lets the host render 0.5 s, captures, and then waits for sound. **RT-15.** Every demo patch plays from its saved state, the test input in the radio's place, LOOP captured and playing. In the plug-in in process (`StateCheck`) and in the standalone (`SettingsCheck`), 10 of 10 each: sound, and each mixer meter above −60 dBFS where the channel has a source and is unmuted, exactly 0 elsewhere. In the built VST3 and AU (`PluginCheck rt15=`), 10 of 10 each: finite, sounding, at most the ceiling, peaks 0.12 (DP-1) to 0.72 (DP-8); the meters are read only in process and in the standalone. The standalone check's window is transient, which sets LEVEL to 0; its render restores LEVEL's default first. **RT-16.** [The report](evidence/RT-16-GAIN.md), measured after A24 wrote the drives down: nothing reaches RD12's clamp; KORUPT's outputs sit 16 to 27 dB above the others; DC on KORUPT's raw square (+0.25) and on LOOP at its knobs at 1 (mostly DC, its registered arithmetic). Three proposals for the owner; nothing staged. **Not done here:** the editor's mouse checks of the mixer and the patch bay (the screen stayed locked: pending, not passed); RT-13 (from the candidate, A24's row); RT-17 (A24). |
| A26 | RT-08, A16, A17 (2026-12-06, the held-out set, run once from the sealed candidate `e9fa44c`) | **RT-08 is not qualified: its held-out set fails, 18 of 174 checks.** Run once, from `auditions/p2-routing`'s own `wildband_routing_tests --qualify` (its SHA256SUMS verified before and after; the demo patches read from the checkout at the same commit, identical to the candidate's copy): [the output, unchanged](evidence/RT-08-QUALIFY.txt). Not run again, and nothing added to the findings. The failures are of four kinds, classified from the output and the code, not yet by experiment. **(1) A click when a mixer channel's last cable is pulled:** `mixer.in_2` to `in_4` pulled, at the mix, 1.36 to 20.75 x (the largest at 96 kHz, 157 Hz at 0.8), and 7.0 and 8.1 x where the second change empties a channel. A defect. When the plan that empties a channel is adopted, the mixer stops reading the channel and zeroes its alignment line (`mixer()`, the empty branch), so the last `late` samples of the fade-out, still in the line, are dropped. At 96 kHz that is 208 of the fade's 480 samples, a jump of up to 0.43 x the signal; at 48 kHz 24 of 240 (0.1 x), under the development set's 1 kHz sine's own step, which is why A19 did not see it. It affects the channels RD9 aligns (sources that never pass through Rings). **(2) The second change is not mid-fade.** Only the 512-sample sets have one, and 3 ms rounded up to the next block is 11.6 ms at 44.1 kHz and 5.3 ms at 96 kHz: after the first fade out, or at its end. So the intermediate patch is heard (for `dissolve.audio_in` with KORUPT on, its normal, KORUPT's square, whose edges are steps), while A16's references are the first and last patches only. Every failure at a module's input (1.42 to 11.1 x) is in these sets. A flaw in the test's design, not evidence of a fade bypassed; the case A16 registered, a change during a fade, was not exercised. **(3) Steps above 1.1 x at the mix through the modules' memory** (ROOM's three inputs, the resonator, KORUPT and the mixer's plugged channels, 1.14 to 1.73 x): the class of A19's development findings, a tail meeting the new input, now on held-out signals and timings, where A16 allows none. **(4) RT-08b's and RT-08c's +0.5 dB:** a moved cable against superposition up to +1.20 dB, and a cycle's peak up to +1.38 dB over the first's (157 Hz at 0.8 at 96 kHz; the two tones at 512-sample blocks). The development set's +0.45 and +0.49 do not generalize. **Passing, in the same run:** RT-08c's PANIC in every held-out set; RT-07's development configurations (A17: the fixture at 1.6, 0.5 and 0.05, REPEATS and DECAY at their defaults and at 1), no accumulation and nothing non-finite in each. RT-07's held-out cases did not run (A20). **For the owner:** (1) is to be fixed: play the line out when a channel empties, or keep the channel running until its line is empty. The fix would be a new candidate, with a new held-out set registered before it runs. (2) needs a corrected registration: the second change placed in samples, inside the fade whatever the block, and the references to include the intermediate patch. (3) and (4) are yours (R3): A16's bounds do not generalize as registered. Whether the class of (3) is accepted, and what (4) should measure, is a decision, not a measurement. The candidate is kept as sealed, for audition; at 48 kHz (1) is at most 0.1 x the signal. |
| A27 | RT-13, A24 (2026-12-07, the sweep run once from the sealed candidate `e9fa44c`) | **RT-13 passes, DP-8's row as A24 registered it.** The sweep ran from `auditions/p2-routing`'s own app (its SHA256SUMS verified before and after) on the MiniFuse 1, the radio live, 19 minutes, with the screen locked: [the output, unchanged](evidence/coreaudio-routing.md). **Judged, at 96 kHz / 32,** DP-8 with everything at once (the model switched every second, ROOM at its heaviest, KORUPT on at its defaults, LOOP playing 100 % of the window, the radio LIVE 100 %): the worst callback 12.2 % of the period (limit 20 %, a tail always ringing); 0 late callbacks; the positive control counted (1). **Reported, not judged:** at 48 kHz / 32, 10.4 %. RP-16's, RQ-11's and LP-14's rows, in the same sweep, reported and not judged here: 0 late callbacks in every row. At 96 kHz / 32, LOOP's rows reach at most 10.7 % (LP-14's limit is 12 %), and the rows without ROOM or LOOP at most 9.5 %. The highest, 12.5 %, is a ROOM row (modal, ROOM at its heaviest; 10.2 % in LP-14's sweep). RQ-11 reports that row's maximum and does not judge it: it judges ROOM's mean cost, here +5.5 to +6.3 µs against its 10.0. The mean callback time is higher than in LP-14's sweep in every paired row, by 3.2 to 4.8 µs at 96 kHz and 3.4 to 9.0 µs at 48 kHz (17 paired rows each): the routing's cost, the machine's state or both; this sweep does not separate them. **No allocation, no lock:** RT-13's "existing counter" had not been run on routed patches. Added to `wildband_routing_tests` (RP-07's and LQ-04's `malloc_logger`, on a thread that never ran the engine): the ten demo patches in turn, every module running, the models switched, the mixer moved, LOOP capturing and playing, PANIC, 3000 blocks of 64 at 44.1, 48 and 96 kHz: 0 allocations at each, the control counted. Run at the next commit, whose engine source is the candidate's (`src/` unchanged since `e9fa44c`); not the candidate's binary. No lock, by reading the code: the engine's headers take none, and the plan comes through `Mailbox`'s atomics. The two audio callbacks (the standalone's in `Instrument.h`, the plug-in's `processBlock`) take none and use no allocating type. The plug-in's receiver and patch locks are taken off the audio thread only, as in P1. **Corrected the same day:** the evidence's header first said that no other work of this session ran during the sweep. Three short commands did, in its first 21 seconds; the header now says so. |
| A28 | §10 (7. the candidate: the regression), A25 (2026-12-07, run from the sealed candidate `e9fa44c`) | **The candidate's regression: 20 steps, 0 failed; the editor and depth checks pass.** Run from inside `auditions/p2-routing` against its own build. Its SHA256SUMS was verified before every step and after the last, and no file was added or removed: [the evidence](evidence/routing-candidate-regression.txt). **The steps:** every test program in ctest, the state check, the settings check (115), the plug-in checks with RT-15's patches and with `p1-loop`, `p1-korupt-2` and `46a5101` (RT-10), the receive check, PANIC in process (217, with RT-12's 8) and hosted (60), the plug-ins' lifecycle and the tuner. **With the screen unlocked:** the editor check passes 23 of 23. These are UI-01 to UI-06, the P1 mouse checks, run on the P2 editor (980 x 1098, 119 controls). The depth check passes 34 of 34 on its fourth run, with the machine untouched. Its first three runs, with the machine possibly in use, crashed once in the selectors' menu and twice failed their own control (inconclusive); all four are kept in the evidence. **Not done by mouse in any check:** the mixer's LEVEL, PAN and MUTE, and a cable into the new audio sockets. UI-01 places them (none missing, outside or overlapping), and RT-11 and the engine's checks cover what they set. Operating them by hand is R2 to R14 of the audition guide. This settles A25's pending mouse checks as far as checks for them exist. |
| A29 | RT-08, A16, A26 (owner's R3 decision, 2026-12-07; registered before its qualification) | **RT-08 after A26: the mixer's click fixed, the second change placed in samples, the modules' paths judged against their own response, accumulation as a trend. The bounds stay: 1.1 x and +0.5 dB.** The owner authorized (R3), for RT-08b and RT-08c: 1.1 x kept for cable transitions and paths without memory; on stateful and nonlinear paths, a switch's discontinuity told apart from the module's natural response by deterministic references and negative controls; superposition only where the system is linear enough; sustained accumulation over repeated repatching instead of every cycle against the first; the finite-sample, ceiling and PANIC guarantees kept. Tails that meet newly routed audio are musically acceptable and are not suppressed. A26's results stand and are not rerun; no bound here comes from them. **The fix (A26's first kind).** A channel whose last cable is pulled reads nothing from the adoption on, but its RD9 line plays out what it holds (`late` samples) and is then left empty. Its alignment is kept while it is empty, so a cable of the same class plugged in before it drains continues it exactly, and one of the other class crosses over in 5 ms, as any change of class. Reset, PANIC and the non-finite guard clear it (A3). RT-01 stays exact. Tested at 44.1, 48 and 96 kHz (RT-09 through a pulled cable): the channel exactly its input `late` samples later through the pull, at 64-sample and odd blocks; plugged again in the same class at moments around the adoption, exactly delayed in every one; plugged from after Rings while the line drains, no step above the input's own plus the crossover's; PANIC at moments of the drain, exact silence from there on. The fades stay 5 ms. **The second change (A26's second kind)** comes at its sample, whatever the block: 3 ms after the first (in its fade-out: the plan waited for is replaced and never adopted) or 7.5 ms after (in its fade-in, after the adoption), the host's block split there, as a host splits a block for a sample-accurate change. The intermediate plan's render is among RT-08a's references. **RT-08a.** At each input as its module reads it, and at the mix for `mixer.in_1` to `in_4` and the mixer's operations (MX-03): A16's method, the largest step in the window at most 1.1 x the largest of the plans' renders' (the intermediate one included), with the spliced negative control. At the mix through the modules (every other input): against the **replay**, the same render with no change at all (the plan with a cable in that input, held), the input reading, through the probe's override (tests only), exactly what it read in the transition. The replay is the modules' own response to what they heard, their tails meeting the new input included, so a step that is also there is not the switch's. It must equal the transition to the sample before the handover, or the case has no reference and fails. The transition's largest step in the window at most 1.1 x the replay's. Where a change touches nothing but what its input reads, the replay equals the transition sample for sample (the suite counts them): there the check at the mix establishes that nothing else in the instrument moved, and the switch itself is judged at the input, where A16's 1.1 x bounds the fade. Where it differs, something else moved with the plan (an alignment crossover, a suspended place, a normal) and the check measures that. Negative control: the replay with the input switched at once (the before render's input, then the after render's, from the before render's largest sample in the window); a case whose control is not above 1.1 x is vacuous, and listed. **RT-08b.** The transition's 10 ms envelope (hop 1 ms) at the mix, over the second from the handover, never more than +0.5 dB above the replay's at the same time, for every change at every input but `mixer.in_1`. Superposition is no longer used: the replay is exact whatever the module, linear or not. `mixer.in_1` has no replay: its normal, the voice, is not aligned, and a cable is, so no plan held reproduces what came before the handover. Its envelope, like every input's, is reported against the largest of the plans' renders (A16), not bounded. A16 bounded a moved cable there against superposition; that is not exact on channel 1 either (the voice enters both halves of the decomposition), so it is not kept. **Negative control, in every run** (added 2026-12-07, after the development set and before any held-out run): the radio plugged into ROOM's delay with the delay's output 1 dB higher from the handover in the transition only; the replay, made from what the input read, does not hold it, so RT-08b must flag it (above +0.5 dB). Without it, the development set's 0.000 dB could not be told from a measure that sees nothing: the replay equals the transition throughout in 30 of 33 cases. **RT-08c.** The 36 changes, one every 250 ms, cycled 20 times, every fifth abandoned at its sample 3 ms into its fade. Per cycle, the peak and RMS at the mix (before LEVEL and the ceiling), in dB from the first cycle's. Sustained accumulation: the least-squares trend projected over the 19 cycles from the first to the last at most +0.5 dB, and the last five cycles' mean at most +0.5 dB above the first five's, for both. Positive control, in every run: KORUPT on and every channel's LEVEL rising 0.1 dB a cycle (1.9 dB in all) must exceed it. The master never above the ceiling; nothing non-finite; PANIC 3 ms into a fade, at its sample: exact silence at the master from 25 ms on, for 1 s. **Development:** A16's development signals (RADIO a 1 kHz sine at 0.5, LOCAL a 330 Hz sine at 0.4) at 48 kHz with 64-sample blocks, without and with each second change (ctest); the same at 44.1 and 96 kHz with 37-sample blocks (with RT-08c), 512-sample blocks and a second change 3 ms in, and 1024-sample blocks and one 7.5 ms in (`--rt08-dev`). **Held out, new** (A16's are spent: A26), chosen before any run: frequencies used nowhere before, none a multiple of another, one low, one high and a pair; levels between the development set's and full scale. RADIO: a 199 Hz sine at 0.7; 3.31 kHz at 0.2; 587 Hz with 1.73 kHz at 0.35 each. LOCAL: 277 Hz at 0.45. Timings: 1-sample blocks, the change 11 samples after a control tick; 29-sample blocks, 3001 samples after one; 256-sample blocks with a second change 3 ms in; 1024-sample blocks with one 7.5 ms in. The twelve sets (three RADIOs by four timings) take 44.1, 48 and 96 kHz in turn; RT-08c and its PANIC run on the third and the tenth; MX-03 on every one. Run once by `--qualify` from the new candidate, its output to `docs/p2/evidence/` with the revision; nothing rerun, nothing added to the findings. **Tests and documents only, but for the fix.** |
| A30 | RT-07, A17, A20 (owner's R3 decision, 2026-12-07; registered before its qualification) | **RT-07: bounded regeneration is desirable, accumulation is not. A17's statistic (two maxima on a scattering series, A20) is replaced by sustained trends over a longer observation.** The owner's decision: longer windows, windowed RMS and peak trends; a positive control for runaway feedback; low, nominal and high excitation; KORUPT on and off; whether boundedness rests on saturation or on the emergency clamp; block independence, the refused loops, finite samples and PANIC kept. **Method.** DP-9's loop (Rings into the delay, the reverb into LOOP, LOOP into channel 2), LOOP capturing and playing in turn every 1.5 s (a cycle: 3 s), against the same patch without the feedback path (LOOP out of the voice, A13). 120 cycles driven by the radio fixture, then 40 with the sources silent. Per cycle, the playback at `loop.audio_out` with the path over without it, as peak and as RMS (the cycle's energy), in dB. **Pass:** over cycles 21 to 120 (the first 20 settle), the least-squares trend projected over the 99 cycles at most +1 dB, and cycles 101 to 120's mean at most +1 dB above cycles 21 to 40's, for the peak and for the RMS; the loop's four wires (`rings.audio_out`, `space.delay_out`, `space.reverb_out`, `loop.audio_out`) never at RD12's clamp of 4, so a loop held only by the emergency clamp fails; nothing non-finite. +1 dB is A17's (DP-9's provisional bound), not a figure taken from A20's results. **Reported, for what bounds the loop:** the free decay (the least-squares slope, dB a cycle, of the level with the path over the silent cycles above -150 dBFS: below 0, the loop's gain at its own level is under unity; near 0, it sustains itself and something level-dependent holds it), the settled level (cycles 21 to 120, dBFS RMS) and the wires' peaks. **Excitation:** the fixture at 0.16 (-20 dB), 1.6 (DP-9's) and 4 (+8 dB, about full scale at the input), KORUPT on and off. **What bounds the loop (development).** Observed: in DP-9 the level with the path settles at about -20 dBFS RMS whatever the excitation (0.16, 1.6 or 4) and KORUPT, and does not decay over the 40 silent cycles (free decay -0.009 to +0.005 dB a cycle); the loop's wires stay at or below 0.61, far from the clamp. A gain at `loop.audio_in` (x 1.06, x 2) scales LOOP's output by exactly that gain and leaves `rings.audio_out`, `space.delay_out` and `space.reverb_out` unchanged (0.346, 0.482, 0.454 at x 1 and x 2): the gain does not recirculate. Inferred, from the code, not tested apart: the element that holds the level is Rings's own output limiter (`rings/dsp/part.cc`, `limiter_.Process`), part of the voice's sound. The emergency clamp is not what bounds it. Contrast: the loop through cables alone (LOOP into ROOM's delay, the delay into LOOP, LOOP out of the voice; no Rings). At ROOM's defaults it is bounded by its own loss: with the path it is within +0.1 dB of the render without, and it falls to silence within a few cycles once the sources stop (free decay -22 dB a cycle), because LOOP captures and plays in turn and only the delay's tail crosses from one to the other. With REPEATS and DECAY at 1 the delay sustains itself (+0.008 dB a cycle), held by ROOM's own saturation (its wires at most 1.2), not by the clamp. **Positive controls** (`--rt07-configs` and `--qualify`), calibrated on the development set; their thresholds are RT-07's own. The first design, x 10^((0.5 - d) / 20) at `loop.audio_in` in DP-9 from its free decay d (x 1.060), ran on the development set and was **not flagged**: its statistics were identical to the configuration without it, for the reason above. It is replaced by two. **1, the statistic:** DP-9 at 0.16, KORUPT off, with what `loop.audio_in` reads rising 0.03 dB a cycle in the render with the path only (+2.97 dB over cycles 21 to 120, through LOOP's output, which follows that gain exactly); RT-07's statistic must exceed +1 dB. **2, a runaway:** the loop through cables alone, the fixture at 0.0016, x 40 at `loop.audio_in` (its gain round the loop above unity: on the development set it climbs from about -50 to -9 dBFS in some 25 cycles, then is held at RD12's clamp, `loop.audio_out` 8.8); RT-07's criteria must flag it (a statistic above +1 dB, the wires at the clamp, or a non-finite sample). The gains are the probe's override, in the tests only, never in the instrument. **Development:** the fixture at 0.73 fs. DP-9 at 1.6, KORUPT on and off (ctest); 0.16 and 4, KORUPT on and off, REPEATS and DECAY at 1 at 1.6, KORUPT on and off, and the loop through cables alone at 1.6, ROOM at its defaults and at 1 (`--rt07-configs`). **Held out (A17's, never run):** the fixture at 0.61 fs and at 0.25 fs, each at 0.16, 1.6 and 4, KORUPT on and off: twelve cases, run once by `--qualify` from the new candidate. Block independence (32 to 4096-sample blocks), the refused loops, the suspended place and PANIC mid-cycle as A17. A20's hold of DP-9's excess at +0.551 dB goes with the statistic it held. **Tests and documents only.** **Corrected: A57** (RD12's result, §16.10): control 2 is not held at RD12's clamp. Its wires' peak and statistic are the same with no limit; a processor holds it. |
| A31 | §8, RT-16, RT-17, A24 (owner's decision, 2026-12-07; built and measured) | **KORUPT's four patch outputs leave through a cable 18 dB lower; its place in the voice is not trimmed.** The owner's decision: a fixed trim of about −18 dB on KORUPT's patchable audio outputs, a starting point for a comparative audition; KORUPT's internal sound (VINTAGE, the normalled voice path) and its oscillators untouched; DC blockers on KORUPT's and LOOP's routed outputs evaluated, with level-matched renders before any irreversible decision. **As built:** `korupt.mixed_out`, `square_out`, `oscillator_out` and `subharmonic_out` carry `kKoruptOutTrim` (0.12589254, 10^(−18/20)) times what they carried; what the voice hears from KORUPT is unchanged. RoutingTests (`koruptTrim`): KORUPT on and off, VINTAGE off and on, each patch output exactly the trim times the untrimmed render's, every other output bit-identical; RT-01's digests exact; RT-12 (PANIC) passes. **Control depth:** none changes. KORUPT's audio outputs are not control sources (a control input reads only the control outputs). **What it changes that was accepted:** the patches through a KORUPT output play quieter at the master, DP-3, DP-4 and DP-7 by 14 to 17 LU, DP-8 by 7.8 (its voice and other paths are on); DP-3 sits at −22.4 LUFS beside DP-1's −23.4. DP-4 drives the resonator 18 dB less, and the resonator is not linear: its timbre changes, which the owner judges by ear. The trim is one gain, so the outputs' shape, transients and low end are A's at a lower level. **The DC blockers, evaluated, not built:** a one-pole high-pass at 5 Hz on KORUPT's four patch outputs and LOOP's, in the lab only (`wildband_voice_lab ... routing-gain`, through the probe's output hook). It is not transparent on the squares: each edge passes whole, and where the square holds longer than the filter's 32 ms the edge reaches twice the square's peak. The square output's peak rises +5.4 dB for the same RMS, the master's up to +2.5 dB, and the sub-oscillator's crest from 0.7 to 3.3 dB, its waveform tilted. After the trim, the master's DC is at most 0.0028. **On LOOP's output** it is transparent in this measure: at LOOP's defaults there is no DC to remove; at its knobs at 1, where DENSITY and SIZE replay the same few milliseconds, the output is mostly DC (−0.017 against −34.8 dBFS RMS), and the blocker takes the master's DC to zero and its peak down 5.6 dB, without overshoot; what it removes there is LOOP's own near-static output. **Proposed: no blocker on KORUPT's outputs; on LOOP's, the owner's choice** (it changes LOOP's sound at its extreme settings only). The owner decides with the renders. **Renders:** each patch untrimmed (A: this engine with the trim at 1, KORUPT's patch outputs as `e9fa44c` gave them), trimmed (B, as built) and trimmed with the blockers (C), and DP-1 with LOOP's knobs at 1, matched at −23 LUFS, in each candidate's `renders/gain/`; the measurements in [RT-16-TRIM](evidence/RT-16-TRIM.md). **DISSOLVE:** one independently patchable instance for P2, its internal before/after behaviour kept (the owner's decision; nothing changes). **RT-17:** after this design is settled and before P2's final DSP qualification; its routed-path method registered first, with KORUPT and LOOP after the resonator and the maximum reachable drives; RP-21's thresholds and failures as they stand. |
| A32 | §7, RT-09, RT-10, RT-12, RT-13, RT-15 (owner's decision, 2026-12-07) | **Four demo patches more, the owner's: DP-11 to DP-14 (§7).** LOCAL's melodies with the resonator's ambience, dry and wet on two channels; KORUPT's sub-oscillator straight into the mixer; LOOP on LOCAL, independent of the radio the voice plays; ROOM and LOOP in a loop through cables. Every check that runs "the demo patches" runs the fourteen (RT-09's `late`, RT-10's save and reopen in the state and the standalone's settings, RT-12's PANIC, RT-13's no-allocation, RT-15's play in the plug-in and the standalone); their criteria are unchanged. **DP-14 at the defaults** is RT-07's loop through cables alone (A30): at ROOM's defaults it decays some 22 dB a cycle, an echo that dies; with REPEATS and DECAY up it regenerates, at 1 held by ROOM's own saturation. The patch files name no module knob (§7's rule), so the audition guide says which to turn. **Tests and fixtures only.** |
| A33 | UI-01 to UI-07 (docs/p1/PLUGIN-UI.md), R12 to R16 (owner's decision, 2026-12-07; registered before it runs) | **The editor check gains UI-08, routing by mouse** (UI-07 is PLUGIN-UI.md's source check), in the real processor and its editor (`wildband_editor_check`, hands off, as UI-02): the mixer's LEVEL and PAN by mouse, each one gesture on its host parameter; MUTE on and off, the parameter and the button together; audio cables from module outputs straight into the mixer's channels (KORUPT SUB into channel 2; LOCAL, then DISSOLVE summed with shift, into channel 3), the processor's patch the patch bay's, and the engine hearing them (channel 3's meter above −60 dBFS); a cable moved by its input end from channel 2 to 4, then dropped in space and pulled out, the others kept; the state saved and opened in a second instance, its engine's patch, its patch bay, its mixer's parameters and MUTE buttons as the first's; PANIC (CC 120 from the host) in the block after a cable is lifted from its input, while it is dragged to another (the engine's plan changing): sound before it, the drag completing as patched, the patch and the mixer otherwise unchanged, exact silence after it; and the patch, the mixer and LOCAL left as the check found them. The owner's R12 to R16 by ear stay theirs. **Tests only.** |
| A34 | RT-07, RT-08, RT-13, A29, A30, A32, A33 (2026-12-07, the second candidate `4c68d34`, its checks run from it once) | **The second candidate, `auditions/p2-routing-2`,** sealed from `4c68d34` (231 files), the first kept as it was. **Its regression passes,** every suite run from inside it against its own build/, its SHA256SUMS verified before every step and after the last: [the summary lines](evidence/routing-candidate-2-regression.txt). That includes RT-13's allocation check over the fourteen demo patches, this time from the candidate's own binary: 0 allocations at 44.1, 48 and 96 kHz, the control counted. **RT-13 passes, DP-8's row as A24 registered it,** from the candidate's own app on the MiniFuse 1, the radio live, 19 minutes, no other command of this session meanwhile: [the output, unchanged](evidence/coreaudio-routing-2.md). At 96 kHz / 32 the worst callback is 11.1 % of the period (limit 20 %), with 0 late callbacks and the positive control counted (1). At 48 kHz / 32, 11.3 %, reported. Every row has 0 late callbacks. The highest row, 11.9 %, is one of LP-14's (the inharmonic string, DISSOLVE half and half, LOOP playing, 96 kHz / 32; LP-14's limit is 12 %), reported and not judged here, as in A27. **The held-out sets, run once** (`--qualify`, from the candidate, its SHA256SUMS verified before and after, the patches read from the checkout at the same commit, identical to the candidate's): [the output, unchanged](evidence/RT-08-QUALIFY-2.txt), 305 checks, 10 failed. Not run again; nothing added. First, `--rt08-dev` from the same candidate, a development set and rerunnable: 209 checks, 0 failed, RT-08b's negative control flagged in all 18 sets (0.63 to 1.79 dB). It had fired only at 48 kHz / 64 until then. **RT-07 qualifies (A30):** 12 of 12 held-out configurations (two rates, three levels, KORUPT on and off; 24 checks, each with nothing non-finite and the loop's wires below the clamp). The largest trend is +0.83 dB RMS (+0.50 peak; the fixture at 0.61 fs, at 4.00, KORUPT on), against +1 dB. **RT-08 is not qualified.** RT-08a passes in every held-out set (24 of 24), as do MX-03 (12), nothing non-finite (24), RT-08c's ceiling and positive control, and PANIC. The ten failures are of three kinds, classified from the output and the code, not by experiment. **(1) RT-08b's gain, 5 failures, the worst in each at `mixer.in_2` plugged** (the check prints the worst only; `in_3` and `in_4` work the same way): +0.51 to +1.01 dB above the replay, all at 44.1 or 96 kHz, none at 48. In the development set the same case was already the worst, with the same split: at most +0.09 dB at 48 kHz, up to +0.46 at 44.1 and 96. The cause, read from the code: a channel that has never held a cable keeps its class, not aligned (A29: an empty channel keeps its own), so the radio plugged into it crosses over in 5 ms from the undelayed input to the aligned line. The new cable is heard up to `late` samples early, while the replay, the cable held throughout, is aligned from the start. This is also why `mixer.in_2` to `in_4` plugged are the three replays that differ from their transition. It is not a click (RT-08a passes there). **Proposed:** a channel whose line is empty (never filled, or drained) takes its new class at once, having nothing to cross from, so that a plug into an empty channel is exactly its replay. **(2) RT-08b's negative control, 4 failures:** with 3.31 kHz at 0.2 and KORUPT on, ROOM's delay output 1 dB higher shows at the mix only +0.26 to +0.37 dB. So in those four sets RT-08b's gain verdict has no working control: inconclusive, though the gain checks themselves pass. A fixed +1 dB on one module's output reaches the mix in proportion to that module's share of it, which depends on the signal. **(3) RT-08c, 1 failure** (199 Hz at 0.7, 96 kHz / 256, KORUPT off): the trend over the 20 cycles is +0.12 dB (peak; RMS −0.11), inside +0.5, but the last five cycles over the first five reach +0.75 dB (peak; RMS +0.27). The cycles' peaks swing from −2.74 to +0.15 dB around the first's in a slow period, and the first five fall in a trough: by our reading, the cycle's length beating against the radio's 199 Hz and LOCAL's 277 Hz, not accumulation. Both measures are A29's, and this one fails. **For the owner:** (1), the fix proposed above, in a third candidate, with a new held-out set registered before it runs. It changes what an empty channel does when plugged, so it waits for your word. (2) and (3) are R3, best decided before that held-out set, which would otherwise meet the same control and the same measure: a control scaled to the share of the mix it acts on, or measured where it acts; and whether the end-over-start comparison stays beside the trend. The failures stand as recorded. **By mouse, from the candidate, the owner hands off** ([both attempts](evidence/routing-candidate-2-gui.txt)): the first attempt was inconclusive. The depth check's control found the harness's events were not delivered, and the editor check failed every check made by mouse (14 of 31) and passed the others; why is not established. Run again, the windows' positions logged: the depth check 34 of 34, the editor check 31 of 31, UI-08 included. UI-07 is read from the source, which a candidate does not hold, so it is not run there (A33: passed from the checkout). |
| A35 | RT-08b, RT-09, A29, A34 (owner's decision, 2026-12-07: the correction proposed in A34 authorized, its cause to be confirmed by experiment first, regression tests written first) | **A mixer channel whose alignment line is empty takes its new class at once.** The owner's decision: "A genuinely empty mixer channel should adopt the incoming signal's latency-alignment class immediately, without crossfading from a nonexistent signal path"; one still draining its previous line is told apart; A29's drain, rapid repatching, the alignment crossover and PANIC kept. **The cause, confirmed first** ([the experiment](evidence/RT-08-EMPTY-CHANNEL.md), at `f3a1997`, development evidence on the development set and A29's spent held-out sets). Two copies of the engine, differing in that one line, driven by RT-08's own renders. The engine as it was reproduces A34's five gain failures to the third decimal (1.013, 0.509, 0.534, 0.666 and 0.631 dB). At the handover the plugged channel's weight is 0 in the transition and 1 in the replay, its line empty; the transition differs from its replay in every plugged case (78 of 78), and only from 5.00 to 10.42 ms after the handover (RD10's fade, then the crossover). With the change, every plugged transition equals its replay at the mix, sample for sample (78 of 78); RT-08b's excess is 0.000 dB in all 234 cases; pulled and moved are unchanged (156 of 156). `late` is 24 samples at 48 kHz (0.5 ms), which is why no 48 kHz set failed. **Tests first** (RT-09, `draining()`, at 44.1, 48 and 96 kHz): the radio plugged into channel 3, never used, at 11 moments and blocks, exactly its input `late` samples later from its first sample; `rings.audio_out` plugged into channel 3 after its line has drained, at 8 moments, the radio exactly delayed before and `rings.audio_out` exactly at once after. Before the fix these six failed and nothing else did (149 checks, 6 failed); after it, 149 checks, 0 failed. **The fix** (`Engine.h`, `updateTargets`): at the adoption, a channel that has a source and whose `drain` is 0 sets its weight to its new target. A channel still draining keeps A29's behaviour, and every existing check of it passes unchanged: a pulled channel plays out its `late` samples; plugged again in the same class before it drains, it continues exactly; in the other class, it crosses over in 5 ms; the second change at its sample; PANIC at every moment of the drain, exact silence from there. The full suite 16 of 16; `--rt08-dev` with A29's methods 215 checks, 0 failed, RT-08b's worst 0.000 dB; the development replays 33 of 33 equal to their transitions (30 before). RT-01's digests exact. **What it changes that was accepted:** a cable plugged into an empty channel is heard in its own alignment from its first sample, instead of crossing over in 5 ms from the unaligned input. A34's failures stand as recorded. In candidate three, qualified by A38. |
| A36 | RT-08b, A29, A34 (owner's R3 decision, 2026-12-07; the +0.5 dB threshold unchanged; registered before its qualification) | **RT-08b's negative control: a calibrated fault at the measurement point, a separate end-to-end control through a module, and a control not met invalidates the verdict.** The owner authorized an R3 amendment to the negative-control method, not to the threshold: "Introduce a calibrated fault at the actual measurement point, before master gain and saturation, and verify that the detector identifies it independently of source contribution. Retain a separate end-to-end module-level fault test with a predictable contribution to the mix. Any failed control invalidates the associated qualification result." **Why:** A29's control put +1 dB on ROOM's delay output, which reaches the mix in proportion to that module's share of it. With 3.31 kHz at 0.2 and KORUPT on, it showed only +0.26 to +0.37 dB (A34 (2)). **At the measurement point.** RT-08b compares at `mixer.mix_out`, before the master's LEVEL and the ceiling. For the plug at every input that has a replay, the transition is rendered again with that point 1 dB higher from the handover (the probe's output hook) and measured against the replay by RT-08b's own measure. The control is met at an input when it reads above +0.5 dB and the input read is unchanged, so the replay is still its reference; it must be met at every one. **End to end.** ROOM's delay output cabled alone into channel 2, channel 1 muted; its input moved from LOCAL to the radio (the channel's class kept); the delay output 1 dB higher from the handover in the transition only. The replay, made from what the input read, does not hold it, so the prediction is +1.000 dB at the mix: the control is met when it reads above +0.5 dB and within 0.05 dB of the prediction. **Invalidation:** a set's gain verdict requires both controls met; otherwise it fails, marked "INVALID: a control was not met (A36)". 1.1 x and +0.5 dB unchanged. **Development:** `--rt08-dev`, 233 checks, 0 failed: in all 18 sets both controls met, the one at the measurement point reading +1.00 dB at each of the 11 plugged inputs, the end-to-end one 1.000 dB; RT-08b's worst excess 0.000 dB in every set (A35). The spent sets (`--spent`, development evidence only), 341 checks, 0 failed: both controls met in all 24, including the four with 3.31 kHz at 0.2 and KORUPT on, where A29's control had read +0.26 to +0.37 dB; RT-08b's worst excess 0.000 dB in all 24, A34's five gain failures gone with A35. The outputs, unchanged: [development](evidence/RT-08-AMENDED-DEV.txt), [spent](evidence/RT-08-AMENDED-SPENT.txt); run from this commit's source, two of the test file's comments edited after. |
| A37 | RT-08c, A29, A34 (owner's R3 decision, 2026-12-07; the +0.5 dB threshold unchanged; registered before its qualification) | **RT-08c: sustained accumulation judged over 64 cycles by the trend and by halves; A29's five-cycle windows reported, not judged; a calibrated accumulating-gain control, which invalidates the set when not seen.** The owner's decision: investigate the slow-beat hypothesis on the spent fixture as development evidence, the observation extended and the sources' phase, the repatching's timing and the cycle's length varied; keep the trend and phase-balanced window comparisons, the +0.5 dB threshold and a genuine accumulating-gain positive control; "Do not simply remove the statistic that failed"; register the method and fresh held-out fixtures before qualification; preserve all historical failures. **The investigation** ([the evidence](evidence/RT-08C-PERIODIC.md), development only; A34's failure stands). Over 64 cycles, the spent configuration's swing is periodic: about 8 cycles (72 s), 1.35 dB in amplitude (peak). It does not grow: the trend is 0.00 dB (peak) and +0.04 (RMS), and the halves agree within 0.01 dB. Moving the sources' phases or the repatching's start leaves the statistics within 0.02 dB. The period follows the cycle's length (5.8 cycles at 9.36 s, 12.8 at 8.64 s) and the radio's frequency (3.6 at 200 Hz). It needs both LOOP playing and the repatching: without either, the amplitude falls from 1.35 to 0.05 dB. **A34's reading is corrected:** the swing is not the cycle beating against the radio's 199 Hz and LOCAL's 277 Hz; a 9 s cycle holds whole numbers of both periods. Inferred, not tested apart: LOOP's replay of a captured fragment slides in phase against the live radio from one cycle to the next. A29's five-cycle windows read −1.26 to +0.76 dB without any growth, and −0.80 dB with the control's growth: they follow the swing's phase. **The method.** The same 36 changes and timing, 64 cycles (A29: 20), 2304 changes a set. Judged, for the peak and for the RMS at the mix: the least-squares trend projected over the 63 cycles at most +0.5 dB, and the mean of the last 32 cycles at most +0.5 dB above the first 32's. Each half spans two periods or more of any variation with a period up to 16 cycles (the development configurations' ran from 2.4 to 12.8); a slower one is not told from growth here, and fails. In the investigation's configurations without growth, the trend stayed within ±0.13 dB and the halves within ±0.14 dB. A29's two statistics over the first 20 cycles are printed, reported and not judged. **Positive control:** KORUPT on, each change leaving every channel's LEVEL higher, compounding to +1.9 dB over the 63 cycles (A29's total, as a ramp over the changes instead of a step a cycle). All four statistics (trend and halves, peak and RMS) must exceed +0.5 dB. In the investigation: trends +1.80 to +2.03 dB, halves +0.90 to +1.08 dB. **Invalidation:** a set whose control is not seen fails its accumulation verdicts, marked "INVALID: its positive control was not seen (A37)". The ceiling, nothing non-finite and PANIC as A29. **Development:** `--rt08-dev`, its three accumulation sets (48 kHz / 64, 44.1 and 96 kHz / 37), KORUPT on and off: trends −0.23 to +0.12 dB, halves −0.10 to +0.04 dB; the control seen in each, trends +1.79 to +2.02 dB, halves +0.87 to +1.00 dB. The spent sets' two accumulation sets (the one A34 failed, 199 Hz at 0.7, 96 kHz / 256; and 587 Hz with 1.73 kHz, 44.1 kHz / 29), KORUPT on and off: trends −0.25 to +0.16 dB, halves −0.14 to +0.07 dB; the control seen in each, trends +1.65 to +1.92 dB, halves +0.82 to +0.99 dB. The set A34 failed still reads, by A29's five-cycle windows, +0.75 dB (peak) as recorded, now reported and not judged. |
| A38 | RT-08, A29, A34 to A37 (2026-12-07; registered before it runs) | **RT-08's third held-out set: its signals in none of the earlier sets, development or held out; its timings new but the 1-sample blocks (now 5 samples after a control tick); the same three rates.** Twelve sets, each with KORUPT on and off. The radio: 113 Hz at 0.75; 4.73 kHz at 0.15; 311 Hz and 2.09 kHz at 0.32 each. LOCAL: 389 Hz at 0.5. Per radio, four timings: 1-sample blocks, the change 5 samples after a control tick; 43-sample blocks, 2003 samples after one; 480-sample blocks, a second change 2 ms in (the first's fade-out); 2048-sample blocks, a second change 8.5 ms in (its fade-in). The rates 44.1, 48 and 96 kHz in turn; RT-08c in the third and the tenth sets. Judged by RT-08's criteria as amended by A29, A36 and A37 (RT-08c's observation by A41), the bounds unchanged (1.1 x, +0.5 dB); a control not met invalidates that set's verdict. **`--qualify` runs this set only.** The sets already run, RT-07's (A30) and RT-08's second (A29), run with `--spent`, development evidence only, never a qualification; their recorded failures stand. RT-08's first held-out set (A16, run in A26) left the code at `4c68d34`; its output is kept ([RT-08-QUALIFY.txt](evidence/RT-08-QUALIFY.txt)). **When:** once, from candidate three's own binary, its SHA256SUMS verified before and after; not run again, nothing added. Candidate three follows the owner's audition of `auditions/p2-routing-2` (`4c68d34`). **RT-07 is not qualified again:** its method is unchanged and A35 does not change it. Its held-out set, run again with A35's fix as development evidence (`--spent`), prints its 48 lines identical to A34's record. Candidate three's regression must show RT-07's development lines equal to the second candidate's; otherwise RT-07 is qualified again, on a fresh set. Carrying its qualification over is the owner's to accept. |
| A39 | §8, RT-16, A18, A21, A31 (owner's decisions, 2026-12-07) | **Gain staging, until the owner's audition:** KORUPT's −18 dB patch-output trim (A31) kept, provisionally; no DC blocker on KORUPT's outputs (the oscillator's and the sub-oscillator's character kept); LOOP's DC blocker not built until the owner has listened to the comparative renders; the accepted normalled voice unchanged; DISSOLVE one patchable instance. This increment changes none of them. **MIC** (A18): the helper continues on its own draft PR; MI-03's conversion-quality criterion is reviewed against its intended use and a suitable reference before implementation, not relaxed in advance; MIC does not hold back the routing's candidate. **RT-17** drafted now (A40), its drives registered once these decisions are settled; RP-21's thresholds and recorded failures kept. **Candidate three** after the owner's audition of `4c68d34` and A35 to A37; both earlier candidates kept intact, both PRs drafts. **The schedule:** UI requirements finalized by December 24, then production UI and the remaining DSP work in parallel ([ROADMAP.md](../ROADMAP.md)). Photorealism stays a requirement: pre-rendered enclosure assets with interactive JUCE controls are an acceptable technique, a generic flat interface is not the intended final design. |
| A40 | RT-17, §8, A31, A39 (2026-12-07; a draft registration, the owner's: "Prepare RT-17's registration now, but finalize the applicable drive measurements once the gain-staging decisions are settled") | **RT-17, drafted: not run, and not final until its drives are registered.** **What it measures:** RP-21's harness, criterion and amended method as KQ-11 and LQ-11 registered them ([KORUPT.md](../p1/KORUPT.md) §7, [LOOP.md](../p1/LOOP.md) §7: ½ s of silence first, M1 to M4, onsets and sustain apart, both outputs where there are two, 20 Hz to 19.5 kHz), with RP-21's registered set (Rings' output as converted, and the same without alias and image), the processor fed through real cables: KORUPT's audio input from `rings.audio_out` (KQ-11's place) and, by KP-2's approved scope (KORUPT.md §10), from every other processed output that can reach it, the list fixed with the drives; LOOP's audio input from `rings.audio_out` (LQ-11(a)'s place). **Thresholds unchanged:** −90 dB at the default drive, −80 dB at the maximum reachable drive. **Registered before any run, after A39's decisions:** the maximum reachable drives through the routing (RP-21's rule, §8), and where KORUPT's output is read, before or after its trim (A31), which the owner's audition may change. **On record, kept:** KQ-11's 24 failing lines, LQ-11(a)'s 9 at the maximum drive and LQ-11(b)'s 32. RT-17 reproduces them through the cables or explains the difference; a result through the routing replaces none of them. **Cost:** hours, as KQ-11's and LQ-11's runs. |
| A41 | RT-08c, A37, A38 (2026-12-07, before its qualification; within the owner's R3 decision of 2026-12-07 recorded in A37: "I authorize revising the observation-window methodology to distinguish sustained growth from periodic variation. Retain the trend and appropriately phase-balanced window comparisons, the existing +0.5 dB threshold and a genuine accumulating-gain positive control.") | **RT-08c observed over 256 cycles instead of 64.** **Why:** A37 registered that a swing slower than 16 cycles is not told from growth over 64 cycles, and fails; how often that happens was not measured. Development runs around the spent configuration ([the evidence](evidence/RT-08C-LENGTH.md); nothing held out, A38's fixtures not run), the radio from 195 to 205 Hz in 0.1 Hz steps, without growth: over 64 cycles 5 of the 101 frequencies fail; over 128 cycles none (the worst +0.46 dB); over 256 none (the worst +0.32 dB). **A37's reasoning was incomplete:** a slow swing explains one of the five (200.4 Hz, the halves +1.29 dB peak and +1.48 RMS, a swing of about 43 cycles). The other four fail by the peak's trend alone, +0.50 to +0.75 dB: the least-squares trend over 64 cycles scatters with the peak's cycle-to-cycle variation (single cycles from −3.49 to +0.70 dB at 201.7 Hz). A37 weighed the halves' window against slow swings, not the trend's own scatter. At those five frequencies, with the radio's or LOCAL's phase moved, the cycle at 8.64 or 9.36 s, or the repatching 1001 samples later (25 runs, 256 cycles): none fails; the worst +0.35 dB, a drift slower than the run resolves. Such a failure would be the method's, not the instrument's. **The method:** as A37, over 256 cycles, 9216 changes a set: the least-squares trend projected over the 255 cycles and the mean of the last 128 cycles over the first 128's, for the peak and the RMS at the mix, each at most +0.5 dB. Each half spans two periods or more of a swing up to 64 cycles; a slower one is still not told from growth, and still fails. A29's statistics over the first 20 cycles are reported, not judged. **Positive control:** A37's ramp, +1.9 dB over the 255 cycles, so each change's step is a quarter of A37's; all four statistics must exceed +0.5 dB, or the set's verdicts are invalid (A37). In development, at 199, 200.4 and 203.6 Hz: trends +1.88 to +1.94 dB, halves +0.95 to +0.97 dB. **A38's sets** (RT-08c in its third and tenth) are judged by this. **Development:** `--rt08-dev` 233 checks and `--spent` 341 checks, 0 failed, the same counts as under A37 ([RT-08-A41-DEV.txt](evidence/RT-08-A41-DEV.txt), [RT-08-A41-SPENT.txt](evidence/RT-08-A41-SPENT.txt)). Their RT-08c sets, KORUPT on and off: trends −0.13 to +0.08 dB, halves −0.07 to +0.02 dB; the control seen in each, trends +1.88 to +1.98 dB, halves +0.91 to +0.98 dB. The set A34 failed (199 Hz, KORUPT off): trend −0.05 dB and halves −0.01 dB (peak); by A29's windows still +0.75 dB, reported. A37's 64-cycle outputs are kept unchanged ([RT-08-AMENDED-DEV.txt](evidence/RT-08-AMENDED-DEV.txt), [RT-08-AMENDED-SPENT.txt](evidence/RT-08-AMENDED-SPENT.txt)). **Cost:** RT-08c's buffers are now streamed a block at a time (at 256 cycles and 96 kHz, whole buffers would hold about 3.5 GB); both outputs are identical with and without the streaming. `--rt08-dev` took 825 s and `--spent` 1325 s here (`nice`), each at most 0.29 GB resident. The default run, which ctest runs, holds the 48 kHz development set's RT-08c, three runs of 256 cycles. **For the owner (R3):** a swing slower than the observation fails here, as in A37; reporting it as inconclusive instead is the owner's decision, not made. |
| A42 | RD1, RD2, RD6, RD13; §3's VOICE, KORUPT, RINGS and MIXER rows; §7's DP-3, DP-4, DP-7, DP-8 and DP-12; RT-02, RT-13, RT-15 (the owner's audition of `4c68d34`, 2026-12-07; registered before the code) | **The routing's semantics revised: §12.** Each finding was measured first (§12.1, F13 to F18). KORUPT's switch becomes a bypass, and its place in the voice gets its own IN VOICE. Every normal can be disconnected, explicitly and persistently. The voice and the resonator are named for what they are. RT-18 to RT-23 and UI-09 are registered (§12.3). The owner: "Address these findings before sealing candidate three or consuming the third held-out qualification set." |
| A43 | PA-06 ([PLUGIN-ARCHITECTURE.md](../p1/PLUGIN-ARCHITECTURE.md)), LP-13 ([LOOP.md](../p1/LOOP.md)); the plug-in check (2026-12-07, registered with the change, in one commit, `2e24409`; a limit of the harness, no registered criterion changed) | **PA-06's hosted state checked by its property, not by a byte count.** PA-06 registers "no audio in the state". The plug-in check has evidenced it, since its first commit (`ee4c4f0`), by the state as the host stores it being under 2048 bytes, a number no document registers (P1's evidence: 479 and 530 bytes). The state grows with the settings: a build of 2026-12-06 measured 2047 bytes (VST3) and 1963 (AU); A42's build 2069 and 1980, 22 and 17 bytes more, the AU's 17 being ` korupt.voice="1"` (A42, S1). So the check failed by settings, not audio, and the next setting would fail it again. **The check now:** in a second instance in each format, LOOP's capture mapped to CC 60 through the state, the state as the host stores it is byte for byte the same before and after 3 s played with LOCAL into the resonator and CC 60 pressed twice (RT-15's sequence: capture, then play), with sound; its size is reported, not judged. That the hosted LOOP captured is not observed here; LP-13 observes it in process. **Unchanged:** LP-13, in process: a run of the captured frames searched for in the plug-in's own state, byte for byte, and its bound there (under 2048 bytes). **On record:** the failing line, 2069 bytes, in [PLUGIN-CHECK-A42-DEV.txt](evidence/PLUGIN-CHECK-A42-DEV.txt). |
| A44 | RT-07, RT-08, A38, A42, A43 (2026-12-07, the third candidate `44c662f`, its checks run from it; A38 run once) | **The third candidate, `auditions/p2-routing-3`,** sealed from `44c662f` (231 files; standalone, AU and VST3), the earlier six kept as they were. **Its regression passes,** every suite run from inside it against its own build/, its SHA256SUMS verified before every step and after the last, every step 0 failed, the older candidates' states opened read only and verified unchanged: [the summary lines](evidence/routing-candidate-3-regression.txt). **A38's held-out set, run once** (`--qualify`, from the candidate, after its regression; 2026-12-07T19:50:02Z to 20:04:53Z): [the output, unchanged](evidence/RT-08-QUALIFY-3.txt), 333 checks, 0 failed, exit 0. Not run again; nothing added. The 144 held-out checks pass: 132 of RT-08 and 12 of MX-03. Every control is met or seen: RT-08b's at the measurement point and end to end (24 of 24 each, the latter 1.000 dB as predicted), RT-08c's positive control in both accumulation sets (trends +1.82 to +1.95 dB). RT-08a's worst step 1.030 x (1.1 x); RT-08b's gain worst 0.000 dB over the replay (+0.5 dB); RT-08c's trends over the 256 cycles −0.08 to +0.05 dB, the halves −0.04 to +0.03 dB (+0.5 dB); MX-03's worst 1.000 x; PANIC, the ceiling and nothing non-finite pass. **RT-08 qualifies on A38's set,** within its scope (§12.5): cable changes, with KORUPT on or bypassed as a set's fixed setting; live normal disconnection, KORUPT switching and IN VOICE rest on development tests (RT-20(f), RT-18). **Reported, not judged:** RT-08b's envelope over the larger of the plans' renders reaches at most +2.18 dB (`resonator.audio_in` pulled, KORUPT off, 4.73 kHz at 0.15, 48 kHz, 1-sample blocks); the second candidate's held-out maximum was +1.25 dB. RT-08b's judged measure is the gain against the replay, 0.000 dB there. **RT-07 is not run again. A38's condition is met:** the 19 RT-07 development lines in candidate three's output are byte for byte, in the same order, those in the second candidate's ([RT-08-QUALIFY-2.txt](evidence/RT-08-QUALIFY-2.txt), [RT-08-QUALIFY-3.txt](evidence/RT-08-QUALIFY-3.txt)), and its 48 held-out lines under `--spent` are the second candidate's (§12.5). Carrying its qualification over is the owner's to accept (A38). **By mouse, from the candidate, the owner hands off** (2026-12-07, 20:56 to 20:58Z, run once; its SHA256SUMS and file list verified before and after): [the output](evidence/routing-candidate-3-gui.txt). The depth check 34 of 34; the editor check 36 of 36, with UI-08's 8 and UI-09's 5 (a double-click disconnecting and connecting channel 1's normal; the dashed normal dragged from IN 1 to IN 2; KORUPT's IN VOICE and switch; saved and opened in a second instance; left as found). UI-07 is read from the source, not run there (A33). **Not yet run:** RT-13 on the audio interface for this candidate (A42 changed the setup of DP-8, RT-13's judged row; its last pass is the second candidate's, A34). Not installed; PR #52 stays a draft. |
| A45 | RD4, S6, §3's MIXER row, RT-19b, RT-23; [GLUE.md](GLUE.md) §2 (the owner's request, 2026-12-07; registered before the code) | **MASTER IN, normalled to MIX OUT: §13.** The owner's words: "Add an independently patchable stereo MASTER IN, normalled to MIXER OUT. An explicit connection overrides the normal. Keep ROOM's three processors independently patchable and retain their internal normals. This allows ROOM or other processors to be inserted between the mixer and GLUE, before the master safety stage." **Found first (F19):** the master has not always heard MIX OUT. When MIX OUT feeds the voice and the voice does not feed the mixer, the plan runs VOICE OUT after the mixer, and the master plays the voice (§13.1). MASTER IN's normal reads MIX OUT itself, which corrects it. **The semantics** (S7, §13.2): a new port, `master.audio_in`, of a new module, MASTER; the master is MASTER IN, then LEVEL, then GLUE's place (not built), then the ceiling; ROOM unchanged. **Tests** (§13.3): RT-24 (a) to (j) and UI-10, written first; one existing assertion changes, RT-19b's, listed there. **Development evidence only** (§13.5): A38 is spent and covers no MASTER IN. A fresh held-out set and a candidate four are the owner's to ask for. |
| A46 | §12.6, §13, A30, A34, A38, A44, A45; RT-07, RT-13 (the owner's decisions, 2026-12-07) | **The owner's decisions after MASTER IN.** The owner's words: "Accept MASTER IN's design and preserve all existing sealed candidates." "Carry RT-07's qualification forward for the previously qualified configurations, given the identical regression evidence. Do not extend that qualification to new feedback configurations that were not tested." "Run RT-13 on the next sealed candidate rather than repeating the hardware sweep on a candidate that is already superseded." **Recorded:** (1) **S7 is accepted as built** (`6825d7c` to `6263075`, §13.5). Every sealed candidate is kept as it is, for comparison and rollback: `p1-korupt`, `p1-korupt-2`, `p1-loop`, `p1r-ui`, `p2-routing`, `p2-routing-2`, `p2-routing-3`. (2) **RT-07's qualification is carried forward** for the configurations it was qualified on (A34): A30's twelve held-out configurations, DP-9's loop driven by the fixture at 0.61 fs and at 0.25 fs, at 0.16, 1.6 and 4, KORUPT on and off. It carries to candidate three, whose RT-07 lines are byte for byte the second candidate's (A44, §12.5), and, by this record's reading of "given the identical regression evidence" (not the owner's words), to a later candidate under the same condition: its 19 development lines and 48 held-out lines byte for byte those; if any differ, nothing is carried and RT-07 is qualified again on a fresh set (A38's rule). The owner may correct that reading. **Not extended** to any feedback configuration not in A30's set, among them the path A42 opened (LOOP OUT into KORUPT IN, KORUPT bypassed, into LOOP IN; §12.5, reported only) and loops through MASTER IN's inserts (none can close: MASTER IN has no output, S7). (3) **RT-13 on the audio interface is not run on candidate three;** it runs on the next sealed candidate. (4) **Held-out coverage** for MASTER IN and the newer routing semantics: A47 (§14). (5) **The architecture audit** the owner asked for before further DSP modules: [ARCHITECTURE-AUDIT.md](ARCHITECTURE-AUDIT.md). Its finding is not only localized corrections, so no candidate four is prepared before the owner's review of it. (6) Recorded in [ROADMAP.md](../ROADMAP.md) (v1.16): DRIFT's increment (A, B and C, and a sample-and-hold accepting HITS), and AUX SEND/RETURN as post-contest. **Documents only.** |
| A47 | RT-07, RT-08, RT-12, RT-18, RT-20, RT-21, RT-24, A30, A38, A46 (the owner's request, 2026-12-07; registered before any harness code and before any run) | **Held-out coverage for MASTER IN and the routing semantics since A42: §14.** The owner's words: "Register independent held-out coverage for MASTER IN and the newer routing semantics, including live normal disconnection, KORUPT bypass, IN VOICE changes, master inserts, PANIC and different plan execution orders. Preserve all existing thresholds and historical evidence." Seven groups, H1 to H7, written in the instrument's terms (switches, normals, cables, the master), so they hold whichever architecture the owner chooses ([ARCHITECTURE-AUDIT.md](ARCHITECTURE-AUDIT.md)). **No new threshold:** each check cites an existing criterion. Signals, block sizes, change instants, fixture rates and the order seed are in no earlier set. **Run once,** from the next sealed candidate's own binary. A38's and A30's sets stay spent; every recorded result stands. **Documents only.** |
| A48 | §15; ARCHITECTURE-AUDIT.md §8 and §9 (D1 to D7); RT-01, RT-07, RT-13, RT-19b, A47 (the owner's decisions, 2026-12-07; registered before the code) | **Option 2, staged: §15.** The owner's words: "Accept Option 2 from the architecture audit. Do not seal candidate four before the architectural changes. The objective is a fully modular routing architecture within a curated instrument, retaining the existing routing engine." Their seven decisions, D1 to D7, are recorded in §15.1 in their words. **Stage 1** (§15.2): RADIO's shared-buffer defect, the routing fields at 64 bits, and the trigger type. Its tests are RT-25 to RT-27, written first. No port changes and no sample moves (RT-01). **Stage 2** (VOICE's sends, returns and places in the graph; the factory and empty patches; bypass; LEVEL) is registered on its own, before its code, as A49 (§15.3). **Open for the owner with Stage 2:** RT-19b, if its ports must move existing indices; and A47's H1, whose "all 9 normals" will not describe that graph. §14 is unchanged. **Not consumed:** A47's held-out set, until the final architecture and its development evidence are settled. **Timebox:** 2 to 4 working days from 2026-12-07. |
| A49 | A48, §15.3; D3, D5, D6; ARCHITECTURE-AUDIT.md §5 and §8; RT-01, RT-19b, A47 (the owner's clarification, 2026-12-07; a plan, nothing built) | **Every connection a cable: [EXPLICIT-PATCHING.md](EXPLICIT-PATCHING.md).** The owner's words: "Think of WILDBAND as a preconfigured Eurorack system with a curated collection of modules already installed." "There should be no underlying normalled wiring between modules." "Removing a cable disconnects the signal. It must never restore an implicit connection." "Do not introduce a new system of normals to replace the existing hardcoded paths." **Revised:**<br>• A48's Stage 2 (§15.3) and the audit's factory-patch sketch (its §5) are withdrawn.<br>• The nine normals, the places, IN VOICE and S3's normal gestures are to be removed; DISSOLVE's place selector is removed or becomes an explicit switching node (Q2).<br>• VOICE's functions are assigned to cables, to modules' own DSP, or to two new utility nodes, VOICE WET and VOICE BLEND (that document's §1).<br>• D6's EMPTY PATCH becomes three configurations: Clear all cables, New patch and Factory patches. **Stage 1 (§15.2) is unaffected.** **Waiting for the owner:**<br>• the plan and its schedule, 5 to 6.5 working days against Option 2's 2 to 4, reported before the refactor expands;<br>• its eleven questions (that document's §8), among them DISSOLVE's placement, RT-19b (R3), A47's H1 to H3, and rollback. |
| A50 | A49, [EXPLICIT-PATCHING.md](EXPLICIT-PATCHING.md) §8 and §9; RT-01, RT-10, A47 (the owner's decisions, 2026-12-07) | **Stage 1 accepted; Stage 2 approved: EXPLICIT-PATCHING.md §9.** The owner's words: "Stage 1 accepted. Proceed with the revised Stage 2 architecture and approve the proposed 5–6.5 working-day estimate." "Every inter-module signal path must be represented by an explicit patch cable. No normals, hidden voice paths or fallback routing." **Recorded:**<br>• Q1 to Q10 as recommended.<br>• DISSOLVE A and B keep independent DSP state; their shared panel controls are documented as intentional macro mappings.<br>• The New patch's provisional source is LOCAL, since RADIO needs RECEIVE.<br>• Clear all cables gives exact silence at the master.<br>• Loading a patch never authorizes the network or the microphone.<br>• **Q11 is revised:** no silent replacement by the default instrument; a disconnected, silent legacy fallback is investigated; the original patch is preserved; the limitations are documented; and normals are not brought back.<br>• The qualification list is extended. Evidence comes before any R3 re-baseline, and A47's affected cases are re-registered before they are consumed. |
| A51 | A50, §16; [EXPLICIT-PATCHING.md](EXPLICIT-PATCHING.md) §1, §6 and §10; RT-01, RT-07, RT-10, RT-18 to RT-24, RT-26, DP-10, A2, UI-09, UI-10, A47 (registered before the code) | **Stage 2's requirements and tests: §16.** **Measured first:** the forms grid (rows 1, 3, 4 and 9 exact; rows 2 and 6 one ULP at peak), and RT-01's renders kept as samples with 54 the oracle lacks. **Registered:** RT-28 to RT-41, RT-26's end-to-end proof, RT-08 on the new inputs and UI-11. **The alignment rule** (RT-38): RINGS, VOICE WET and VOICE BLEND align; the waits stay where `voiceWait` puts them today, before ROOM. **The existing criteria's disposition** (§16.2): each stands, is restated by migration or by the owner's approved words, or is withdrawn with the normals, citing them. RT-10's restatement and the re-registration of A47's H1 to H6 are the owner's (R3). **RT-01 and LI-01 are red by design** in the cases §16.2 names, and measured by §16.3's fixed classes before any re-baseline is proposed. |
| A52 | A43, A51, §16.1, §16.2; RT-10, RT-30, PU-08 ([PLUGIN-UI.md](../p1/PLUGIN-UI.md)), LP-13 ([LOOP.md](../p1/LOOP.md)), UI-11; EXPLICIT-PATCHING.md §9.3 (the owner's decisions after step 2b, 2026-12-08; registered before any assertion changes) | **§16.5.** **RT-30 revised (R3):** restoring a state never authorizes or turns on RECEIVE or MIC, and the stricter rule that a restore turns RECEIVE off stands. **RT-10 revised (R3)** into five obligations, A to E, and **RT-42** added: the precedence between the two representations. **PU-08 and LP-13:** the 2048-byte bound, which no document registers, gives way to direct checks of the property and to a structural bound. This also revises A43's "Unchanged" clause. **Q11:** the limitations are accepted and documented, and a bounded investigation is registered with its cap and stopping condition. **UI-11** is restated from the owner's list for step 2c. The earlier rows and their failing lines stay on record. |
| A53 | A52, §16.5 (UI-11), §16.2; RP-12's editor lines, PU-03, PU-04, UI-09, UI-10; [EXPLICIT-PATCHING.md](EXPLICIT-PATCHING.md) §3, §9.5 (step 2c's design, 2026-12-08; registered before its tests) | **§16.6.** UI-11 (g) decided: DISSOLVE's place becomes DISSOLVE A's and B's on/bypass, ROOM's switch the on/bypass of its three processors; both IN VOICE switches go. One edit path: every gesture edits the patch the engine plays and holds it explicit. Cables are keyed by both ends. CLEAR, NEW and "WILDBAND" are commands. The shells' checks worded around the removed controls are restated or withdrawn as listed there, before the tests change. |
| A54 | A52, A53, §16.3, §16.5, §16.6; RT-10, RT-32, RT-41, RT-42 (the RT-41 checkpoint, 2026-12-08; registered before the renders) | **§16.7.** What each old-to-new render is compared against, and how Q11's investigation is run. Found first: sealed standalones keep `explicitPatch` (a `PropertiesFile`, and the same default profile), so RT-42 (b) and the `off|` gap are reachable in the standalone. Notes correct §16.5 and EXPLICIT-PATCHING.md §9.3; the originals stand. |
| A55 | A52 (RT-10, PU-08), A53 (§16.6, the shells' checks), A54 (the owner's window, 2026-12-08; registered before the corrections) | **§16.8.** The window checks' first run after Stage 2, recorded, and their corrections registered before they are made. Three stale readings are corrected, each line asserting what it asserted: DepthCheck's aiming, the processor's patch read as played, ROOM's switch read from the patch. Two SettingsCheck lines are restated under A52's RT-10 (B) and its decision to write `explicitPatch` always. |
| A56 | A31, A52 (the `off\|` fingerprint), A54, A55, §16.2, §16.3; RT-02, RT-03, RT-08, Q5, D2, D4, D7, A47 (the owner's decisions after A55, 2026-12-08; registered before any assertion changes) | **§16.9.** Step 2d: the `off\|` gap accepted as a documented limitation; Q5's staging kept, with no migrated LEVEL and compensated versions as new fixtures; A31's four lines revised narrowly to the Q5 output contract (R3, the owner's); the disposition matrix of A54's 62 lines; RT-02's, RT-03's and RT-08's setups restated in explicit terms; UI-12, the development controls; D7's causes and the listening pack; D2, D4, and A47's re-registration plan. **Results ([DISPOSITIONS.md](DISPOSITIONS.md)):** 44 of the 62 lines red, as at A56, each dispositioned; 18 pass. **One actual regression found, RT-24f, fixed test-first** (`56f2197`, `4a538da`); its remainder, a processor heard again ringing from rest, is proposed for R3. D7's 21 changes in sound: Q5 (12; A31's trim put back on the test's side brings all 12 to rounding level), RD10's transition (3), KORUPT's state after it (3), and rt01-10 (3), whose cause is not identified: unresolved. The compensated DP-3 and DP-8 are rounding-level; DP-4 and DP-7 are not compensable downstream. The fix changes none of D7's 90 renders. **Corrections:** rt01-6 is not louder after the swap back; it is anti-correlated at the same level. rt01-10 was put under RD10's transition (`4fd7a5a`), then under a state that follows it (`b5757bb`); neither held. A controlled discriminator (`809226e`) excludes RINGS's restart from rest, and nothing measured here identifies the cause (DISPOSITIONS.md section 3). |
| A57 | RT-24b, RT-24f, RT-38, RP-05, RT-01, RD12, D4, A47 H1 to H7, KI-01, RQ-01, LI-01 (the owner's decisions after step 2d, 2026-12-08; registered before any assertion changes) | **§16.10.** RT-24f restated: RT-08's bounds where no processor becomes active again; where one does, the equivalent cold start at 8 input phases, with the envelope, master protection and an input guard kept, and two negative controls. LOOP's start evaluated by the same rule. RT-24b's clause as "MIX OUT, heard elsewhere, unchanged". RT-38 by the main response's arrival, pre-ringing reported apart, with an excess-delay control. RP-05's transitions restored with an oracle of its own and a misalignment control. RT-01's six rounding-level rows re-baselined last, in a table of their own. D4 kept. The historical engines measured in one temporary worktree, timeboxed. RD12's limit investigated in the probe's builds only. A47's H1 to H6 re-registered. *Results (§16.10): RT-24b, RT-24f and RT-38 pass restated; LOOP's start a regression, fixed; RP-05 passes at four rates, red at 88.2 kHz (unresolved); the historical engines measured (rounding-level but RD12's clamp; rt01-10's cause found); RD12: 12 proposed, production at ±4; RT-01's six rows re-baselined; A47's harness on development rows, held-out entry waiting on the owner.* |
| A58 | RD12, RQ-01, KI-01, LI-01, RT-01 rows 5, 6 and 10, RP-05, A47 item 15 (the owner's R3 decisions after A57, 2026-12-08) | **§16.11.** RD12 at 12 for audio cable reads (`123f6e6`); CV and trigger cables, non-finite samples, the engine's inputs and every protection as before. RQ-01's 3, KI-01's 19 and LI-01's 38 configurations re-baselined where each render at 12 is byte-identical to one A57 measured rounding-level, the historical tables kept; LI-01's PANIC and tail renders not (never measured). RT-01 rows 5, 6 and 10 wait on the owner's audition; RP-05 at 88.2 kHz unresolved; A47 item 15 deferred. *Results (§16.11): RD12 at 12 GREEN test-first; the full suite 13 of 16, 19 lines red and none new (RP-05 at 88.2 kHz, RT-01 rows 5, 6 and 10, LI-01's 15 PANIC and tail lines); RQ-01 and KI-01 green; the fourth candidate, `auditions/p2-routing-4`, sealed for audition, not qualification.* |
| A59 | The owner's audition of `p2-routing-4` (2026-12-09): RT-01 rows 5, 6 and 10, RP-05, LI-01, UI-12; MIX, VOICE, REFERENCE (RT-43, RT-44); LOOP's OVERDUB (LD12 to LD16); KORUPT's output levels (Q5); the patch field's gestures (PG-01 to PG-11) | **§16.12.** The owner's dispositions recorded as audition dispositions, not as numerical equivalence. MIX a UX clarification, REFERENCE as expected, VOICE documented ([VOICE.md](VOICE.md)). OVERDUB built test-first ([LOOP.md](../p1/LOOP.md) §11). Cables made, moved and pulled out from either end (G1). KORUPT's levels measured, nothing changed. Undo, randomization and presets registered ([EDITING-AND-PRESETS.md](EDITING-AND-PRESETS.md)). 19 FAIL lines, each with A58's text. *(This row was added with A60: A59 was recorded in §16.12 without one.)* |
| A60 | A59, §16.12; PG-01 to PG-12, UI-11e, UI-02, RT-01 rows 5, 6 and 10, Q5, LD12 to LD16, VOICE, UI-12 (the owner's dispositions after A59, 2026-12-09; G2's tests before its code, RT-01's restatement registered before its assertion) | **§16.13.** G2: a plain drag from an occupied output is a new cable, and a cable's output end is carried only once the cable is clicked. K1 provisionally: nothing changed. LD12 to LD15 approved as built; OVERDUB registered as a future MIDI-mappable control. VOICE's DSP kept; VOICE, BLEND and STATIC's place registered as production UI decisions, nothing redesigned. **RT-01 rows 5 and 6 restated (R3)** to the engine auditioned in `p2-routing-4`, the oracle kept and still reported; not sample equivalence. Row 10, RP-05, LI-01's PANIC and tail comparisons, RT-13 and A47 stay open. The fifth candidate, `auditions/p2-routing-5`., sealed from `ebe6484` (139 files). |
| A61 | A60, §16.13; PG-01 to PG-13, LD14, the development controls (UI-12), RT-01 row 10, RP-05, VOICE (the owner's audition of `p2-routing-5`, 2026-12-09; the gestures' tests before their code) | **§16.14.** The owner's passes recorded as audition passes, not numerical qualification: LOOP's overwrite and overdub, the overdub's edges (LD14, closed as built), accumulation and feedback, the development controls. LOOP's DSP unchanged. **A cable's plug carries it, with no click first:** reproduced by mouse (a press just outside an input's socket only selected, 0 of 22), corrected test-first (13 of 35 failed before), verified by mouse at three window sizes. G2's click-to-arm withdrawn. VOICE blending, row 10 and RP-05 not tested: open. A three-way DISSOLVE row for the next checklist. |
| A62 | A61, §16.14; PG-01 to PG-13, UI-02, RT-01 row 10, TG-03 (the owner's dispositions after A61, 2026-12-09) | **§16.15.** A61 provisionally accepted. EditorCheck on the final build, then the sixth candidate, `p2-routing-6`, sealed. The owner's audition of DISSOLVE before the resonator, after it and both: all three worked, recorded as an audition, not as numerical qualification of row 10. The next checklist is about patching alone; the owner's manual acceptance of the patching interaction is a mandatory gate before the remaining P2 features. TG-03's timing provisional |
| A63 | A62, §16.15; PG-04, PG-08, PG-14 (new), DepthCheck 4d, PluginCheck's hosted editor (the owner's audition of `p2-routing-6`, 2026-12-10: REJECTED) | **§16.16.** Eight interactions passed; Shift-patching, Escape and the cable attenuverter failed. Shift reproduced (read at the slop and the release only) and corrected: once seen it counts for the gesture, and a carried cable is left in place for a new one. Escape with no modifier cancels where the field holds the keyboard; the owner's cause (in the standalone) not established. Before the correction Escape failed with Shift held (observed) and with the keyboard held elsewhere (modelled: a host's view, a button); both caught by a monitor armed from the press to the release; after, every window check passed. DEPTH not reproduced (standalone and JUCE-hosted, and by the system's mouse); the owner's "nothing on screen" reached as designed by selecting another cable; no change. The owner's answers: Shift over a moved cable makes a new cable (as A63); "i guess i don't understand what `escape` does" (§16.16 §4). A reading withdrawn and restored; a run of mine corrected. No engine change; no candidate |
| A64 | A63, §16.16; ROUTING-AUDITION.md (the owner's approval, 2026-12-10: "seal p2-routing-7 for the next patching audition") | **§16.17.** The seventh candidate, from the sources of A63: Shift for the whole gesture, Escape from the press to the release. The checklist says where DEPTH is (G7) and that Escape acts only while the button is held (G13), splits the refusals (G12) from Escape, and adds Shift with a plug (G14) and DEPTH on two cables, kept across a reopening (G15); G1 to G12 kept. DEPTH's discoverability registered for the production UI review (ROADMAP). Sealed from `b399584`; its window and script checks passed except the hosted VST3 editor's, which failed 3 then 2 checks at different places (unresolved; the AudioUnit passed); the suite's 17 failures are A63's. No DSP or UI change; nothing installed or merged Investigated at A65 (§16.18) |
| A65 | A64, §16.17; the owner's verdict on `p2-routing-7` and the observation on DEPTH (2026-12-10); A64's hosted-editor failures | **§16.18.** **The standalone patching acceptance gate passed:** "Owner audition verdict: ACCEPTED — p2-routing-7." Owner usability acceptance in the standalone, not cross-format qualification. DEPTH acting on CV cables only accepted as designed; a production UX requirement registered (ROADMAP). The hosted editor check's intermittent failures associated with real mouse input during the runs; the one failure reproduced was the AU's; the mechanism read from JUCE's code; no product defect indicated ([A65-vst3.txt](evidence/A65-vst3.txt)). Harness only: an event trace, off unless asked. No DSP, routing or UI change; nothing sealed, installed or merged |
| A66 | A65, §16.18; MODULATION-DESIGN-REVIEW.md D1 to D20 (the owner's decisions and implementation authorization, 2026-12-10); RT-06, PG-04, DepthCheck 4e, EditorCheck, PluginCheck | **§16.19.** The decisions recorded (review §11); PANIC's re-arming policy and tests registered before trigger code (§7.4; D21 for the owner); the hosted check requires explicit bundles and reports interrupted runs inconclusive ([A66-harness.txt](evidence/A66-harness.txt)); step 1, CV polarity and four cables per control input, test-first ([A66-step1.txt](evidence/A66-step1.txt)): the 17 FAIL lines of A63, unchanged |
| A67 | A66, §16.19; MODULATION-DESIGN-REVIEW.md C4, C5, PR-1, PR-4, PR-6 (D8, D9, D11, D12, D21); TG-01 to TG-03, PT-05, PT-06, CV-01, UI-11a, RT-26, PG-11 | **§16.20.** The trigger type's first ports (HITS's trigger outputs) and the sample-and-hold, test-first in two cycles ([A67-step2.txt](evidence/A67-step2.txt)): A63's 17 FAIL lines unchanged, and PG-11 new and left red (the denser field; the owner's call) |
| A68 | A67, §16.20; the owner's review of A67 (dispositions 1 to 5); MODULATION-DESIGN-REVIEW.md C3, C5.2, PR-4 (D5, D6, D10, D21); DQ-01 to DQ-13, TG-02, PT-05, PT-06, PG-11 | **§16.21.** A67's review: RADIO's HITS trigger broadcast-only, PLAY's release only when it restarts LOOP, RECEIVE against CC 120 in a fixed order (a8c1b61); then step 3, DRIFT A and B, audited and ported ([DRIFT-AUDIT.md](DRIFT-AUDIT.md), [A68-step3.txt](evidence/A68-step3.txt)). A63's 17 FAIL lines unchanged; PG-11 and TG-02 pass |
| A69 | A68, §16.21; the owner's review of step 3 (DRIFT's range, controls and MIDI); MODULATION-DESIGN-REVIEW.md C2.2, C3 (D5); DQ-11, DQ-14 to DQ-19 | **§16.22.** DRIFT's A and B in the original's ±2, every input clamping what its cables bring to ±1, one cable as several; DRIFT's eight knobs in both editors and as MIDI targets ([A69.txt](evidence/A69.txt)). A63's 17 FAIL lines unchanged |
| A70 | A69, §16.23; the owner's review of A69: the capture rearm, a shell-level PANIC check, row B, the scratch folder, the candidate; PR-2, PR-3; PT-04, PT-09, PT-10, DQ-16 | **§16.24.** A completed new capture rearms LOOP's slice trigger after PANIC; PT-10 checks it in the plug-in's processor. The candidate `p2-modulation-1` ([A70.txt](evidence/A70.txt), [A70-seal.txt](evidence/A70-seal.txt)) |
| A69, step 4 | §16.22; the owner: "proceed with step 4, LOOP's slice-playback trigger, including the previously approved PANIC rearming policy"; MODULATION-DESIGN-REVIEW.md C7 (D9 (b), D11, D14 (B), D15), PR-2 to PR-4; LT-01 to LT-09, PT-01 to PT-04, PT-08 | **§16.23.** `loop.play_in`, LOOP's slice trigger: the splice once to the end of its gene, then STOPPED; held by PANIC until the user's PLAY restarts LOOP. The 46th input; each window 30 px wider ([A69.txt](evidence/A69.txt) §10 to §13) |

## 12. The routing's semantics after the owner's audition of `4c68d34` (2026-12-07; registered before the code, A42)

**What asks for it.** The owner's musical audition of `auditions/p2-routing-2` (`4c68d34`): "The objective is to make WILDBAND genuinely semi-modular, rather than retaining a hardcoded signal path underneath an additional patch bay." Their findings are to be addressed before candidate three is sealed and before A38's held-out set is used. **Nothing here relaxes a threshold or changes RT-01's oracle.**

### 12.1 What was found, by experiment, before anything was changed

The scratch diagnostic was run on `e4ae849`, whose engine is `4c68d34`'s plus A35's empty-channel fix. Its source and output are kept: [AUDITION-3-DIAG.cpp](evidence/AUDITION-3-DIAG.cpp) and [AUDITION-3-DIAG.txt](evidence/AUDITION-3-DIAG.txt). It used 48 kHz, the test source as the radio (left ≠ right) and 0.4 × it at 0.73 fs as LOCAL. For LOOP's cases it captured the radio, then silenced it while LOOP played.

| | Finding | Measured |
|---|---|---|
| F13 | **KORUPT's switch is its place in the voice, not a bypass.**<br>- A cable from any KORUPT output starts its DSP, whatever the switch says (the running set, A9, A11). This is the owner's "KORUPT OUT → MIXER IN 1 continues producing the processed effect".<br>- With the switch off and nothing cabled from KORUPT, nothing reads `korupt.audio_in`. This is the owner's "LOOP OUT → KORUPT IN produces no audible output". | **Off, LOOP into KORUPT, MIXED into channel 2:** MIXED is processed (up to 0.20 away from LOOP × the trim), and SUB sounds (−18.0 dB).<br>**Off, LOOP into KORUPT, nothing taken from it, LOOP out of the voice:** the master is the same samples with and without the cable. |
| F14 | **The labels are wrong, not the ports.**<br>- `resonator.*` is the voice, shown as RESONATOR.<br>- The resonator alone is `rings.*`, shown as RINGS, with IN, ODD, EVEN and OUT.<br>- Patched alone, the resonator hears its cable exactly, and its outputs do not move with KORUPT, LOOP, DISSOLVE's places or ROOM.<br>- There is one resonator, so a cable into its input is also what the voice's resonator hears. | RINGS IN from LOCAL, its OUT into channel 2: the input is LOCAL exactly. OUT gives the same samples with KORUPT on, with LOOP capturing in the voice, with DISSOLVE before, instead of and half and half, with ROOM on, and with all of these at once.<br>The voice, with the cable against the default patch, differs (up to 0.34). |
| F15 | **Channel 1's normal comes back when its last cable is pulled** (RD1, RD6). With the voice also cabled to channel 2, that makes two copies. | +5.9 dB at the master. |
| F16 | **LOOP's jack does not depend on IN VOICE.** The louder LOOP is LOOP heard twice: once through its place in the voice (on channel 1, where it also excites the resonator) and once through its cable. That is duplicate routing, added at the mixer, with the voice's own processing on one copy. It is not LOOP's gain. | `loop.audio_out`: −24.36 dB with IN VOICE on and off.<br>LOOP cabled to channel 2, channel 1 on: the master is −28.00 dB with IN VOICE off and −24.54 dB with it on.<br>Channel 1 muted: −30.41 dB both ways. |
| F17 | **The mixer's four inputs behave the same, and the voice by normal and by cable gives the same samples.** The quieter sources are their modules' own levels:<br>- KORUPT's patch outputs are 18 dB lower than its place in the voice (A31, provisional).<br>- The resonator's jacks carry the voice's × 0.5 wet alone.<br>- LOCAL plays at its own level. | LOCAL into each input alone: identical (±0.0000 dB).<br>The voice into IN 1 by normal and by cable: 0 samples differ.<br>KORUPT on the radio: −24.65 dB by cable, −16.88 dB in the voice. |
| F18 | **MIX OUT is the mixer's sum before the master.** The master is LEVEL, then the ceiling.<br>- The mixer's own inputs refuse MIX OUT; every other audio input accepts it.<br>- A voice place it would close a loop through is suspended (A1).<br>- LOOP's input is the one feedback point (RD8). | The master equals the ceiling of 2 · LEVEL² · MIX OUT, to 7.5 × 10⁻⁹. |

### 12.2 The semantics (amending RD1, RD2, RD6 and RD13)

**S1. KORUPT: bypass, participation, execution and outputs, kept apart.**
- **Its switch (ON) is a bypass.**
  - On: KORUPT processes what its input carries.
  - Off: MIXED carries its input, in stereo, at unity, untouched by VINTAGE's trim and by A31's −18 dB. SQUARE, OSC and SUB are silent, and LOCK, TRACKING and GLITCH are 0: these are generated signals, not paths.
  - The change is KR-03's 20 ms crossfade, both ways, on MIXED and on the three voices alike.
  - The switch keeps its ID, `korupt`, and its saved values.
- **IN VOICE is its participation in the normalled voice.** It is new: `korupt.voice`, on or off, on by default, read strictly, and on for anything saved before it, as LOOP's is.
  - On: the voice's excitation after LOOP is replaced by KORUPT's MIXED at the voice's scale: VINTAGE's trim when on, never A31's. That is the processing when on and its input when bypassed.
  - Off: the voice goes round KORUPT.
  - It fades over 20 ms, as LOOP's does.
- **Execution.** KORUPT's DSP runs while it is on (or fading) and heard: in the voice, or by a cable from one of its outputs into a module that runs.
  - Bypassed and faded, the DSP does not run; switched on, it starts from its reset (KR-05).
  - While bypassed and heard, MIXED carries its input, and what feeds KORUPT's input is heard through it.
  - A cable never turns KORUPT on or off.
- **What follows, registered.**
  - With no cable into `korupt.audio_in`, the voice is exactly as before, switch on or off. RT-01 and A9's switched render guard this.
  - KORUPT in the voice, bypassed, with a cable in its input: the voice hears that cable in the excitation's place. The cable breaks the normal into KORUPT, and KORUPT's output stays normalled into the voice, as on a semi-modular instrument. Switched on, the voice hears KORUPT's processing of the cable, as now.
  - **The demo patches with KORUPT on a cable** (DP-3, DP-4, DP-7, DP-8, DP-12) were processed only because a cable started KORUPT (F13). They now say `korupt=1` and `korupt.voice=0`: KORUPT on and out of the voice, as they sounded.
  - A state saved by the second candidate with KORUPT off and a cable from it now bypasses. That is the owner's decision.
  - **Test expectations this changes,** each listed with its old and new form in the commit that changes it: those that assumed a cable runs KORUPT whatever its switch (A9's and A11's running set, RT-02's KORUPT rows, RT-13's DP-8 row, RT-15, `StateCheck`'s demo states).

**S2. VOICE and RESONATOR: labels only, IDs unchanged (F14).**
- The voice (`resonator.*`) is shown as **VOICE**: **VOICE IN**, and **VOICE OUT**, the complete normalled instrument before the mixer. VOICE OUT moves to the end of the output row, after ROOM's outputs.
- The voice's six control inputs stay the voice's: they move its knobs.
- The resonator alone (`rings.*`) is shown as **RESONATOR**, with IN, ODD, EVEN and OUT.
- There is one resonator. A cable into RESONATOR IN is also what the voice's resonator hears (its normal into the voice's wet stays); the voice's dry is the excitation, as before. To hear the resonator without the voice, disconnect channel 1's normal (S3) or mute channel 1.

**S3. Normals: connected, or disconnected by an explicit gesture, and saved (RD1 and RD6 amended).** Every normalled audio input has a normal that is either connected (as in the default patch) or disconnected. These are LOOP IN, KORUPT IN, DISSOLVE IN, RESONATOR IN, ROOM's FILTER, DELAY and REVERB inputs, and the mixer's IN 1.
- **Cables.** A cable into an input replaces its normal (RD1, unchanged). Pulling the last cable brings the normal back only if it is connected. A disconnected normal stays disconnected until it is reconnected, through cables plugged and pulled, saves and restores.
- **Channel 1.** Its normal is the voice (RD6), connected by default. Disconnecting it removes the voice from channel 1 alone. A cable into IN 1 is heard whether that normal is connected or not.
- **Fan-out stays.** The voice cabled into IN 2 with channel 1's normal connected plays in both channels, deliberately.
  - Nothing is made exclusive.
  - Nothing disconnects a normal but its gesture. In particular, a normal does not break automatically when its source is cabled elsewhere: the owner asked for an explicit, persistent disconnection and no exclusivity.
- **Live changes.** Disconnecting or reconnecting is a plan change: RD10's 5 ms out, adopt, 5 ms in. A reconnected normal that would close a loop is suspended, as A1 says, until the loop goes.
- **Saved** as entries `off|<input>` in the patch's text: the plug-ins' `patch`, the standalone's `cables`, the demo patches' `cables`. Older builds, both sealed P2 candidates included, find no port named `off` and drop these entries, so they play the normal (RT-10).
- **Shown in the patch field, apart from cables.** A prototype, not P4's design.
  - An active normal is a thin dashed line from its source where that is a socket: VOICE OUT into IN 1, FILTER into DELAY, DELAY into REVERB. Otherwise it is a marker on the input.
  - A disconnected normal is marked crossed.
  - Double-click an input to disconnect or reconnect its normal.
  - Drag the dashed line's input end to move it. The normal is disconnected; dropped on another input, a cable from its source is made there; dropped in space, the normal is only disconnected.
  - Each module's place in the voice is named on the patch field: LOOP's and KORUPT's IN VOICE, ROOM's ON, DISSOLVE's place.
  - *Superseded in both editors by step 2c (§16.6, A53, 2026-12-08): the normals, their marks and gestures, the IN VOICE switches and DISSOLVE's place selector are gone; every connection is a cable drawn as the engine plays it. Kept as the record of the P2 candidates.*

**S4. LOOP (F16).**
- IN VOICE stays the explicit control of LOOP's participation in the voice, unchanged.
- LOOP OUT carries the same samples whatever IN VOICE says. RT-21 tests this.
- Nothing is normalized. A cabled LOOP with IN VOICE on is two paths, now shown on the patch field (S3).

**S5. The mixer (F17).**
- No change: unity on all four inputs, normal and cable alike.
- KORUPT's −18 dB trim on its patch outputs stays provisional (A39), and it does not touch the bypass (S1).

**S6. MIX OUT (F18).**
- MIX OUT is the mixer's sum, before the master's LEVEL, before GLUE when GLUE is built, and before the ceiling.
- GLUE will sit in the master, between LEVEL and the ceiling ([GLUE.md](GLUE.md)). MIX OUT stays before it, and no socket follows it, so nothing patched reaches the device but through the ceiling.
- **Amended: A45 (§13, S7).** MIX OUT reaches the master by MASTER IN's normal, which a cable overrides. Still no socket follows the master, so nothing patched reaches the device but through the ceiling.

### 12.3 Requirements and tests

These are registered before the code. Each case the owner reported is reproduced first, failing on `e4ae849` where it is a defect.

| ID | Requirement | Test, and the pass |
|---|---|---|
| RT-18 | **KORUPT's bypass, participation and execution (S1)** | (a) KORUPT off, a stereo source cabled in (the radio, left ≠ right), MIXED into channel 2:<br>- MIXED equals its input on both sides, sample for sample, with VINTAGE on and off;<br>- SQUARE, OSC and SUB are 0, and LOCK, TRACKING and GLITCH are 0;<br>- KORUPT's DSP does not run.<br>(b) The owner's first case: LOOP OUT into KORUPT IN, KORUPT off and in the voice. The resonator's input is LOOP's output, sample for sample.<br>(c) The owner's second case: KORUPT's MIXED into IN 1, KORUPT off. Channel 1 hears KORUPT's input.<br>(d) KORUPT on: MIXED is KORUPT's DSP driven directly with that input, × VINTAGE × A31 (RT-02's row).<br>(e) IN VOICE off: the master is the instrument without KORUPT, with KORUPT on or off.<br>(f) Switched on and off, in the voice and by cable: RT-08's criteria (1.1 ×, +0.5 dB, finite).<br>(g) PANIC in a bypass patch: exact silence within 25 ms; the switch, IN VOICE and the patch unchanged.<br>(h) RT-01 unchanged. |
| RT-19 | **The resonator alone, and the labels (S2)** | (a) RESONATOR IN from LOCAL, OUT into channel 2:<br>- the input it hears is LOCAL exactly;<br>- ODD, EVEN and OUT give the same samples with KORUPT on and off, LOOP capturing in the voice, DISSOLVE in each place, and ROOM on and off.<br>(b) The registry: every ID as at `4c68d34`; the patch field names VOICE IN, VOICE OUT and RESONATOR's four sockets. |
| RT-20 | **Normals (S3)** | (a) The owner's case: KORUPT into IN 1, VOICE OUT into IN 2, channel 1's normal disconnected, KORUPT's cable pulled. Channel 1 is silent, and the master carries the voice once.<br>(b) Channel 1's normal disconnected: the voice is gone from channel 1 alone, and a cable into IN 1 is heard.<br>(c) Fan-out: VOICE OUT into IN 2 with the normal connected. Channels 1 and 2 give the same samples.<br>(d) Each normalled input, disconnected: its module hears exact zeros with no cable, and its cable with one.<br>(e) Saved and restored through `savePatch` and `loadPatch`, the plug-in's state, the standalone's settings and a demo patch:<br>- a `4c68d34` patch loads with every normal connected;<br>- the older builds drop `off|` (RT-10's run).<br>(f) Disconnected and reconnected live: RT-08's criteria.<br>(g) PANIC leaves the normals as they are.<br>(h) A reconnected normal that closes a loop is suspended, and back when the loop goes. |
| RT-21 | **LOOP's jack and IN VOICE (S4)** | - `loop.audio_out` gives the same samples with IN VOICE on and off, LOOP capturing and playing.<br>- With channel 1's normal disconnected and LOOP cabled to channel 2, the master is the same with IN VOICE on and off. |
| RT-22 | **The mixer's staging (S5)** | (a) The same source into each of the four inputs, at the same LEVEL, PAN and MUTE: the same samples.<br>(b) The voice into IN 1 by normal and by cable: the same samples.<br>(c) Swapped live both ways: RT-08's criteria, and RD10's 10 ms dip reported.<br>(d) The report: each output's level into IN 1 against the voice's, with the radio fixture and LOCAL at the defaults, each difference attributed. |
| RT-23 | **MIX OUT (S6)** | (a) `mixer.mix_out` is the mixer's sum; the master is the ceiling of 2 · LEVEL² · MIX OUT, at two LEVELs.<br>(b) Its verdicts:<br>- refused into the mixer;<br>- accepted into LOOP's input, and read one sample late;<br>- accepted into a voice module, with that module's place suspended while it closes a loop.<br>(c) PANIC with MIX OUT into LOOP: exact silence within 25 ms. |
| UI-09 | **The patch field (S2, S3), by mouse,** in `wildband_editor_check` (UI-08's harness, hands off) | - Channel 1's normal disconnected by a double-click, and the engine's plan following it.<br>- The dashed normal moved from IN 1 to IN 2: a cable made there, the normal disconnected.<br>- KORUPT's IN VOICE and its switch, by mouse.<br>- Saved and opened in a second instance, the same as the first. |

### 12.4 Order, qualification and the candidate

1. This registration. Then the RED tests, committed with their failing output as evidence.
2. One finding per commit. RT-01's oracle and the routing suite run after each.
3. Development runs: `--rt08-dev` and `--spent`, development evidence only.
   - RT-07: its development lines are compared with the second candidate's 48.
   - If any differ, a fresh set is registered before anything runs, and RT-07 is qualified again. Carrying its qualification over is the owner's to accept.
4. Candidate three is sealed (standalone, AU and VST3, in `auditions/p2-routing-3`) and its regression run. Then A38's held-out set is run once, from its binary.
5. UI-08 and UI-09 need the owner's hands-off window. They are asked for once, and they do not hold up the engine's work.

### 12.5 Development evidence (2026-12-07, before sealing)

- **Built** one finding per commit after the RED tests (`e466d39`): S3's model (`5fa969b`), S2's names (`a5668e3`), S1's bypass and IN VOICE (`a554601`), S3's patch field (`16a6c59`). Then the shells' checks: RT-15 and RT-20e hosted (`08da281`), A43 (`2e24409`), UI-09 (`6fc46f8`, not run), and RT-22(d)'s report.
- **A42's tests** (`--a42`): 34 checks, 0 failed: RT-18 to RT-23, the RED set now passing. RT-01's oracle unchanged and passing: off, the bypass keeps P1's arithmetic in the voice, and a cable at KORUPT's full enable uses the same form, so RT-08's replays stay exact.
- **Setups that changed with S1** (assertions unchanged, listed in `a554601`): A9's four KORUPT checks and A31's "out of it" pair now set KORUPT on and out of the voice, which is what off meant before; DP-3, DP-4, DP-7, DP-8 and DP-12 say `korupt=1 korupt.voice=0`.
- **RT-08, development only:** `--rt08-dev` 267 checks and `--spent` 375 checks, 0 failed, at `16a6c59` ([RT-08-A42-DEV.txt](evidence/RT-08-A42-DEV.txt), [RT-08-A42-SPENT.txt](evidence/RT-08-A42-SPENT.txt)). A41's were 233 and 341: the 34 more in each are A42's tests, which these modes also run. RT-08a's sets with KORUPT off have 4 to 6 more measures each that are not vacuous, because off is now a bypass (MIXED its input at unity), no longer silent. A38's fixtures were not run.
- **RT-07:** the 48 held-out lines `--spent` gives are byte for byte the second candidate's ([RT-08-QUALIFY-2.txt](evidence/RT-08-QUALIFY-2.txt)): A42 changed nothing on the held-out fixtures' paths. No fresh set is needed. Carrying RT-07's qualification over to candidate three rests on this identity, and is the owner's to accept (§12.4). It says nothing of paths A42 opened.
- **A path A42 opened, reported (development):** a cable from LOOP OUT straight to LOOP IN is refused, but through KORUPT it is accepted, and bypassed it is now a unity wire, where on it is KORUPT's processing 18 dB down. LOOP OUT into KORUPT IN, MIXED and the radio into LOOP IN, CAPTURE at 1 s, play from 6 s, 12 s: bypassed and on give the same samples at LOOP's output and the master, finite, LOOP's peak 0.45 to 0.47 a second while it plays. LOOP's output is silent while it captures, and LOOP does not hear its input while it plays, so the wire cannot accumulate (`--a42`, reported).
- **A38's scope:** RT-08's change lists move cables; KORUPT on or off is a set's fixed setting. A38's held-out set exercises the bypass under cable changes (its KORUPT-off sets), but no live normal disconnection, KORUPT switching or IN VOICE change. Those rest on development tests: RT-20(f) for normals, RT-18 for the switch and IN VOICE.
- **RT-22(d), reported** (the radio fixture and LOCAL at the defaults; each output alone into IN 1, against the voice by its normal, −25.9 dBFS RMS). RT-22(a) and (b) show the four inputs and the normal at unity, so each difference is the source's own level:
  - RADIO +4.0 dB (the radio as received; the voice is the resonator's response to it, mixed with it); LOCAL −10.3 dB (its own level, F17); MIC silent (no shell turns it on).
  - KORUPT on, out of the voice: MIXED +1.5 dB, SQUARE, OSC and SUB +1.9 dB each, after the −18 dB trim (A31, provisional).
  - The RESONATOR's jacks, its own output × 0.5, the wet alone: OUT +1.7 dB, ODD +4.6 dB, EVEN −19.0 dB. The voice mixes the wet at MIX with the dry excitation, at its own gains (`voiceOut`). EVEN's level is not attributed further here.
  - At their defaults, on what their normals bring: LOOP +1.0 dB (capturing, then playing), DISSOLVE −3.8 dB, ROOM's FILTER +1.7, DELAY +2.1 and REVERB +0.4 dB.
  - Attributed only as far as stated: RT-22(d) asks for each difference attributed; EVEN's and these last five are attributed to their modules, not further.
- **UI-09 without a window (development):** in `wildband_settings_check`, the standalone's patch field's own mouse handlers called as a window would: a double-click on IN 1 disconnects its normal and another connects it; the dashed normal dragged from IN 1 to IN 2 cables VOICE OUT into IN 2 and disconnects channel 1's; DELAY's dropped in space is disconnected, and FILTER cabled into DELAY by hand leaves it so; KORUPT's two buttons move the instrument; the plan follows each (4 checks, 119 of 119).
- **Not yet run:** UI-08 and UI-09 proper (real events through a window, the owner's hands-off window). The shells' checks, all suites and the older candidates' compatibility run from candidate three in its regression.

### 12.6 Candidate three (2026-12-07)

Sealed at `44c662f` in `auditions/p2-routing-3`; its regression passes and A38's held-out set passes, run once (A44). The audition guide is [ROUTING-AUDITION.md](ROUTING-AUDITION.md). UI-08 and UI-09 pass by mouse from it (A44). RT-07's carry-over is accepted for the configurations qualified (A46). RT-13 on the audio interface is not run on it: it runs on the next sealed candidate (A46). Still open: the owner's audition.

## 13. MASTER IN (2026-12-07, the owner's request; registered before the code, A45)

The owner's words: "Add an independently patchable stereo MASTER IN, normalled to MIXER OUT. An explicit connection overrides the normal. Keep ROOM's three processors independently patchable and retain their internal normals. This allows ROOM or other processors to be inserted between the mixer and GLUE, before the master safety stage."

### 13.1 Found before anything was changed

**F19. The master has not always heard MIX OUT.**
- **Measured** at `da6f4f9`, whose `src/` is candidate three's (`44c662f`), with RT-24(i) written first. Two patches:
  - channel 1's normal disconnected, the radio into IN 2, MIX OUT into ROOM's FILTER IN;
  - LOCAL into IN 1, MIX OUT into KORUPT's input.
  - In both, the master is the ceiling of 2 · LEVEL² · VOICE OUT, sample for sample: 35976 of 35976 samples differ from MIX OUT's, 0 from VOICE OUT's.
- **The cause, read from the code:** `voiceOut` and `mixer` both write the frame's sum, and `master` takes whichever ran last. When MIX OUT feeds a voice module and the voice does not feed the mixer, nothing makes VOICE OUT run before the mixer, and the voice's order puts it after.
- **Scope:** the second patch needs nothing A42 added. The first two candidates' `master` and `mixer` read the same way (`e9fa44c`, `4c68d34`), so they have the same fault: inferred from the code, not run. It contradicts S6 ("MIX OUT is the mixer's sum, before the master"). RT-23(a) did not see it: its patch has no voice module after the mixer.
- **Kept as found:** every sealed candidate is left as it is. The correction is MASTER IN's normal, below.

### 13.2 The semantics (S7; amending RD4's master, S6 and §3's MIXER row)

**S7. MASTER IN.**
- **The port:** `master.audio_in`, new, stereo, labelled IN, of a new module, MASTER. Both are appended, so every existing port and module keeps its ID and its index (RT-19b).
  - Its own processor. It has no output, so no cable into it closes a loop: every audio output is accepted, up to four summed (RD7); a control output is refused (audio and control do not mix).
- **Its normal is MIX OUT,** connected by default.
  - A cable overrides it, as every normal is overridden (§3, A1). Pulling the last cable out brings it back.
  - It can be disconnected by S3's gesture, saved as `off|master.audio_in`. With nothing cabled, the master is then silent.
- **The master, in order:** MASTER IN, then LEVEL (RD4), then GLUE's place (S6, [GLUE.md](GLUE.md); not built here), then the ceiling.
  - It runs after every step of the plan, so it hears each output's sample of the same instant. By its normal it reads MIX OUT's own output, whatever order the plan runs in (F19).
  - Nothing follows the ceiling, and no socket follows MASTER IN. PANIC is unchanged.
- **No alignment at MASTER IN:** only the mixer aligns (RD9). A cable is heard as its source is.
- **A change at MASTER IN is RD10's:** 5 ms out, adopt, 5 ms in. The whole output dips over it; the dip is reported.
- **ROOM, unchanged.**
  - FILTER, DELAY and REVERB are each patchable, and their normals are kept: FILTER IN the voice's wet, DELAY IN FILTER OUT, REVERB IN DELAY OUT.
  - ROOM runs while it is in the voice, or while a cable from it reaches a module that runs (A9). MASTER IN always runs.
  - **The insert:** MIX OUT into FILTER IN (or into DELAY IN or REVERB IN, to start later), and REVERB OUT (or the last stage wanted) into MASTER IN.
    - ROOM off: ROOM processes the mix; the voice is not through ROOM.
    - ROOM on: the cable closes a loop through ROOM's place in the voice, so that place is suspended (A1). ROOM is one instance: it processes the mix, and the voice goes round it.
- **What it changes that was accepted:** nothing in the default patch, nor in any patch whose master already heard MIX OUT (RT-01's oracle). In F19's patches, the master now hears MIX OUT, as S6 says, instead of the voice.
- **Older builds** know no `master.audio_in` and drop `off|`: they play the mix.

### 13.3 Requirements and tests

Registered before the code. RT-24(i) reproduces F19 and fails on `da6f4f9`; the others fail there because the port does not exist.

| ID | Requirement | Test |
|---|---|---|
| RT-24 | **MASTER IN (S7)** | (a) By its normal: the default patch is RT-01's oracle, exactly; the master is the ceiling of 2 · LEVEL² · MIX OUT at two LEVELs, and the same with MIX OUT cabled into MASTER IN.<br>(b) A cable overrides the normal: LOCAL alone into MASTER IN, the master is the ceiling of 2 · LEVEL² · LOCAL, from its first sample (no alignment), MIX OUT unchanged; LOCAL and MIX OUT both cabled, their sum.<br>(c) Its normal disconnected, nothing cabled: exact silence at the master, MIX OUT still sounding; saved as `off\|master.audio_in` and restored the same.<br>(d) The insert, MIX OUT into FILTER IN and REVERB OUT into MASTER IN. ROOM off: the master is the ceiling of 2 · LEVEL² · REVERB OUT, exactly; REVERB OUT differs from MIX OUT; FILTER IN hears MIX OUT; DELAY IN's and REVERB IN's normals in the plan. ROOM on: accepted, ROOM's place suspended, the master again REVERB OUT's, VOICE OUT the voice without ROOM. One processor alone: MIX OUT into DELAY IN and DELAY OUT into MASTER IN, the master DELAY OUT's.<br>(e) Verdicts: every audio output accepted into MASTER IN in the default patch, every control output refused; MIX OUT still refused into the mixer's own inputs.<br>(f) Live, at the master: the normal swapped for the insert's cable and back, and for LOCAL and back. RT-08a's switching bound (1.1 x), RT-22c's measure; RD10's dip reported. The same changes made instantly, by the probe, must step above 1.1 x, or that measure is reported vacuous (RT-08a's control).<br>(g) The ceiling: the radio, LOCAL, MIX OUT and KORUPT's SQUARE (on) all into MASTER IN, LEVEL at its top: never above the ceiling, nothing non-finite.<br>(h) PANIC: with the insert, DELAY's REPEATS at its top, and in the middle of a MASTER IN change: exact silence at the master and every audio output from 25 ms after.<br>(i) F19: in §13.1's two patches, the master is the ceiling of 2 · LEVEL² · MIX OUT.<br>(j) State: a cable into MASTER IN and, apart, its normal disconnected, in the plug-in's state and the standalone's settings, restored the same; an older P2 build (`auditions/p2-routing-3`, read only) drops both and plays the mix. |
| UI-10 | **MASTER IN in the patch field (S7),** in `wildband_settings_check` (headless, development), by mouse in `wildband_editor_check` when the owner hands off | MASTER's socket named on the field, its normal dashed from MIX; disconnected by a double-click and connected by another; a cable from REVERB OUT into it by a stroke; the engine's plan following each. |

**An existing assertion that changes (RT-19b):** "every port ID as at 4c68d34, in its place" required the registry to have exactly 4c68d34's 52 ports. It becomes: 4c68d34's 52 IDs in their places, and after them only the ports appended since, now `master.audio_in`. The requirement it checks, that no existing ID is renamed or moved, is unchanged.

### 13.4 Order and evidence

1. This registration. Then the RED tests, committed with their failing output.
2. The change: the port and its module (`Patch.h`), the master reading MASTER IN (`Engine.h`), the socket (`InstrumentUI.h`), the inventory ([PORTS-AND-PARAMETERS.md](../PORTS-AND-PARAMETERS.md)) and GLUE's place ([GLUE.md](GLUE.md) §2). Added after the RED run, not named above: LEVEL's alignment line starts at LEVEL (§13.5).
3. Development evidence:
   - the full suite;
   - `--a42`;
   - `--rt08-dev` and `--spent`: their RT-07 and RT-08 lines byte for byte A42's ([RT-08-A42-DEV.txt](evidence/RT-08-A42-DEV.txt), [RT-08-A42-SPENT.txt](evidence/RT-08-A42-SPENT.txt)), since MASTER IN by its normal changes nothing they render.
4. **No held-out set:** A38 is spent and covers no MASTER IN. A fresh held-out set and a candidate four are the owner's to ask for.
5. UI-10 by mouse needs the owner's hands-off window, asked once.

### 13.5 Development evidence (2026-12-07)

- **RED** (`ee58300`, [A45-RED.txt](evidence/A45-RED.txt)): RT-24's sixteen checks and RT-19b failed on candidate three's `src/`, RT-24(j) in the state, settings and plug-in checks, and UI-10 without a window. Nothing else failed.
- **Built:** the port and its module (`Patch.h`); the master reading MASTER IN, the mixer no longer writing the frame (`Engine.h`); the socket, its dashed normal from MIX, and the row's last name kept inside the field (`InstrumentUI.h`); the inventory and GLUE's place.
- **LEVEL's alignment line starts at LEVEL** (not named in §13.4 before the code; added after RT-24(b) failed on the first build).
  - Found: with LOCAL alone into MASTER IN, the master was silent for its first 24 samples (`late`, at 48 kHz). LEVEL is aligned with the voice (RD9), and its line started at 0. Before MASTER IN nothing showed it, because MIX OUT is silent for those samples too.
  - Changed: the line starts where LEVEL is, as DISSOLVE's controls already did at the first block. RT-24(b)'s assertion is unchanged.
  - Gated on no accepted sample moving: RT-01's digests are unchanged and the full suite passes; the RT-07 and RT-08 lines below are byte for byte A42's.
- **A changed setup (RT-24(f)'s control, assertion unchanged):** the probe's instant switches first fell on whole periods of both sines, so the control stepped 1.00 x (0.82 to 1.07 x) and said nothing. They now fall on MIX OUT's largest sample in the 40 ms after each change: 1.22 x and 6.63 x for the insert, 2.53 x and 4.86 x for LOCAL.
- **A45's tests** (`--a45`): 16 checks, 0 failed. **`--a42`**: 34 checks, 0 failed.
- **The full suite** (`ctest`): 16 of 16 passed, among them `wildband_routing_tests` (RT-01's oracle and digests) and `wildband_state_check` (RT-24(j)). `wildband_settings_check`: 122 checks, 0 failed (RT-24(j) and UI-10 without a window). `wildband_plugin_check`: 84 checks, 0 failed; against `auditions/p2-routing-3` (RT-24(j), read only) 14 checks and against `auditions/p2-routing-2` 6 checks, 0 failed.
- **RT-08, development only:** `--rt08-dev` 283 checks and `--spent` 391 checks, 0 failed ([RT-08-A45-DEV.txt](evidence/RT-08-A45-DEV.txt), [RT-08-A45-SPENT.txt](evidence/RT-08-A45-SPENT.txt)). A42's were 267 and 375: the 16 more in each are RT-24, which these modes also run. Their RT-07 and RT-08 lines (207 and 391) and their RT-01 lines are byte for byte A42's, and RT-07's 48 held-out lines are still the second candidate's ([RT-08-QUALIFY-2.txt](evidence/RT-08-QUALIFY-2.txt)). A38's fixtures were not run.
- **Reported:**
  - RD10's dip at the master (RT-24(f)): −7.0 dB swapping in the insert, −2.7 dB swapping in LOCAL. The live swaps pass RT-08's bounds (0.97 x and 0.87 x; 0.97 x and 1.00 x).
  - RT-24(g): the largest sample 0.8605 against the ceiling 0.89.
  - A source cabled into MASTER IN that is not aligned with the voice gets LEVEL's moves 24 samples (0.5 ms) late.
  - A double-click on MASTER IN silences the instrument (S3's gesture, by design). Inserting ROOM with ROOM on takes ROOM out of the voice (§13.2).
- **UI-10 by mouse** (the owner's hands-off window, 2026-12-07T22:07:41Z to 22:08:32Z, one attempt, from the checkout's build): `wildband_editor_check` 37 checks, 0 failed. MASTER's socket named, its normal dashed from MIX; a double-click disconnects it and another connects it; a stroke cables REVERB OUT into it; the processor's patch, its patch bay and the engine's plan follow each; UI-08 and UI-09 pass again with it ([master-in-gui.txt](evidence/master-in-gui.txt)).

## 14. Held-out coverage for MASTER IN and the routing semantics since A42 (2026-12-07; registered before any harness code, A47)

The owner's words: "Register independent held-out coverage for MASTER IN and the newer routing semantics, including live normal disconnection, KORUPT bypass, IN VOICE changes, master inserts, PANIC and different plan execution orders. Preserve all existing thresholds and historical evidence."

### 14.1 What it covers

Written in the instrument's terms: a switch, a normal, a cable, the master. Under the audit's Option 2 ([ARCHITECTURE-AUDIT.md](ARCHITECTURE-AUDIT.md) §5), an IN VOICE switch becomes a return's normal; the gesture and what is heard are the same, so each check still applies.

| Group | What changes, live | Judged by (existing criteria only) |
|---|---|---|
| **H1** Normals disconnected and reconnected | Each of the nine normals in turn (`normalOf`): LOOP IN's, KORUPT IN's, DISSOLVE IN's, RINGS IN's, FILTER IN's, DELAY IN's, REVERB IN's, channel 1's (VOICE OUT) and MASTER IN's (MIX OUT). Disconnected, then reconnected; the module running (in the voice, or heard by a cable); ROOM on for FILTER IN's, DELAY IN's and REVERB IN's | **The measure RT-18(f), RT-20(f), RT-22(c) and RT-24(f) apply (`switchClean`):** at the master, the largest step in the 40 ms after each change at most 1.1 x the larger of the steps in the 100 ms before it and in the 100 ms from 60 ms after it; the 10 ms envelope in those 40 ms at most +0.5 dB above the larger of theirs; nothing non-finite. After each adoption, **RT-20(d)**'s identity: exact zeros at the input while disconnected, its normal exactly once reconnected. MASTER IN disconnected: exact silence at the master (**RT-24(c)**) |
| **H2** KORUPT's switch | On and off: (i) in the voice, by its normal; (ii) LOCAL cabled into KORUPT IN, in the voice; (iii) the same, MIXED cabled into IN 2, out of the voice | **RT-18(f)**'s measure (as H1's), at the master, on and off. Once faded off, **RT-18(a)**'s identity: MIXED equals its input on both sides; SQUARE, OSC, SUB and the control outputs 0. At MIXED and VOICE OUT, the same measure is reported, not judged |
| **H3** IN VOICE | LOOP's (LOOP playing) and KORUPT's (KORUPT on, then bypassed), each off and on | H1's measure at the master (RT-18(f)'s, applied to IN VOICE as RT-18(f) applies it to the switch). Once faded: **RT-18(e)** (the master is the instrument without KORUPT's place) and **RT-21** (LOOP's jack the same with IN VOICE on and off). At VOICE OUT, reported, not judged |
| **H4** Master inserts | Swapped in and out against MASTER IN's normal: (i) MIX OUT into FILTER IN, REVERB OUT into MASTER IN, ROOM off; (ii) the same, ROOM on; (iii) MIX OUT into DELAY IN, DELAY OUT into MASTER IN; (iv) LOCAL into MASTER IN; (v) MIX OUT into KORUPT IN (on), MIXED into MASTER IN; (vi) MIX OUT into DISSOLVE IN, DISSOLVE OUT into MASTER IN | **RT-24(f)**'s measure (as H1's) at the master, with its instant control (§14.3); RD10's dip reported. After adoption, **RT-24(d)**'s identity: the master is the ceiling of 2 · LEVEL² · the insert's output, exactly. **RT-24(g):** never above the ceiling, nothing non-finite |
| **H5** PANIC during a change | PANIC 3.25 ms after the change (in RD10's fade-out) and, apart, 6.75 ms after it (in its fade-in); for a 20 ms switch, 3.25 ms and 14.5 ms after. The changes: channel 1's normal disconnected (H1); KORUPT switched on in the voice (H2 (i)); LOOP's IN VOICE off, LOOP playing (H3); the insert H4 (i) swapped in | **RT-12** (R3): exact silence at the master and every audio output within 25 ms; the patch, the switches, the normals and the mixer unchanged (**RT-20(g)**); nothing comes back without its gesture |
| **H6** Plan orders | The patches of H1 to H4 after their changes; MIX OUT into each of LOOP IN, KORUPT IN, DISSOLVE IN, RINGS IN and FILTER IN (F19's kind); and LOCAL into VOICE IN with the radio cabled nowhere (the audit's §2.5). Each rendered with its own plan, and with 16 other orders consistent with every declared edge (the probe's override; the tests only, never the instrument) | Exact identity, as **RT-01** and **RT-02**: every audio output and the master the same, sample for sample, under every order. The master the ceiling of 2 · LEVEL² · MASTER IN's source (**RT-24(a)** and **(i)**). The last patch fails on the code of `6263075` (measured, the audit's §2.5) unless corrected first |
| **H7** The feedback path A42 opened | LOOP OUT into KORUPT IN, KORUPT's MIXED into LOOP IN, the radio fixture also into LOOP IN, LOOP out of the voice; KORUPT bypassed, and apart, on (§12.5). **Without the path:** the same patch without the cable from MIXED into LOOP IN | **RT-07** as A30 registered it: LOOP capturing and playing in turn every 1.5 s; 120 cycles driven, 40 silent; per cycle, the playback at `loop.audio_out` with the path over without it; the trend over cycles 21 to 120 and cycles 101 to 120 against 21 to 40, peak and RMS, each at most +1 dB; nothing non-finite. **The loop's wires:** `loop.audio_out` and `korupt.mixed_out` (A30's four were DP-9's), never at RD12's clamp. A30's positive control 1, the same ramp (0.03 dB a cycle at `loop.audio_in`, in the render with the path), must be flagged, or the set's verdict is invalid. A pass qualifies this path only; nothing is extended to other feedback configurations (A46) |

RT-08c (A41's method: 256 cycles, the trend and the halves at most +0.5 dB at the mix, its positive control) runs in one H1 set, channel 1's normal disconnected and reconnected, repeated; judged at the mix, its own point. H4 (i) swapped in and out repeatedly is measured the same way at the master and reported, not judged: RT-08c has never been applied there.

### 14.2 Signals, timings and rates (none in an earlier set, development or held out)

- **The radio, by set in turn:** 151 Hz at 0.6; 3.67 kHz at 0.2; 251 Hz and 1.61 kHz at 0.3 each. **LOCAL:** 467 Hz at 0.5. **H7:** the radio fixture at 0.53 fs and at 0.86 fs, each at A30's three levels (0.16, 1.6 and 4).
- **Blocks and change instants:** 11-sample blocks, the change 11 samples after a control tick; 59-sample blocks, 1009 samples after one; 613-sample blocks, a second change 1.25 ms after the first (in its fade-out); 1531-sample blocks, a second change 6.25 ms after the first (in its fade-in). A second change is the first's reverse (reconnected, switched back, swapped back).
- **For a switch that fades over 20 ms (H2, H3):** in the 613-sample timing, the switch reversed 12 ms after the first change, mid-fade; in the 1531-sample timing, 26.25 ms after it, once faded. Each pair is judged as one change: the measure's 40 ms window from the first change, its steady references the 100 ms before the first and the 100 ms from 60 ms after the second. With no plan change, there is no replay: the measure's references are the same render's.
- **The rule for instants does not depend on the signal:** each change comes at its sample, counted from the start of the render and from the control tick, whatever the signal does there.
- **Rates:** 44.1, 48 and 96 kHz in turn, as A38.
- **KORUPT on and off** as a set's fixed setting wherever KORUPT is not what changes (H1, H4, H6).
- **H6's orders:** drawn from a generator seeded with 2026120747 (development used 12345).

### 14.3 Controls

- **The step's control, where the change is a plan change (H1, H4)** (RT-24(f)'s setup, A45): the same change made instantly by the probe, at the sample of the largest absolute value at the master in the 40 ms after the measured change. It must step above 1.1 x.
- **H2 and H3 change no plan:** as in RT-18(f), there is no instant control; their verdicts say so.
- **The envelope part of the measure** has no control in the tests it comes from (RT-18(f), RT-20(f), RT-22(c), RT-24(f)); none is added here.
- **RT-08c's** and **RT-07's positive controls** as A41 and A30.
- **A control not met invalidates that set's verdict** (A38). It is recorded, not rerun.

### 14.4 When, and how

- **Once,** from the next sealed candidate's own binary, its SHA256SUMS verified before and after. Not run again, and nothing added after a result. Failures stand as recorded.
- **The harness is written and checked on development signals only:** the development sets of §12.5 and §13.5, and the audit's experiment (seed 12345). The values of §14.2 are entered last, in their own commit before the candidate is sealed. Their first run is the qualification.
- **Cost (planning estimate):** about 30 to 90 minutes under `nice`, from A44's held-out run (15 min for twelve RT-08 sets) and A30's RT-07 runs.
- **A38's and A30's sets stay spent** and run only as development evidence (`--spent`). Every historical output is kept.

## 15. Option 2, staged (2026-12-07, the owner's decisions; registered before the code, A48)

### 15.1 The owner's decisions, in their words

- **D1, architecture:** "Proceed with Option 2, staged. First: Fix RADIO's shared-buffer execution-order defect. Widen the applicable routing fields to 64 bits, auditing every mask, shift and boundary condition. Introduce the trigger type required by the upcoming modulation increment. Then migrate the VOICE sends, returns and places into the authoritative routing graph. Preserve the necessary internal mixing, blending and alignment arithmetic. The default instrument becomes an inspectable, editable factory patch."
- **D2, KORUPT's gain:** "The long-term objective is one consistent processed-output gain, independent of the destination. However, do not finalize the −18 dB trim or change the accepted default voice without comparative audition evidence." The comparisons distinguish the current normalled voice staging, the current patch-output staging, and a consistent staging design.
- **D3, bypass:** "Adopt consistent true bypass semantics for effects processors." Enable and bypass, graph connectivity, DSP execution and lifecycle, and generated outputs are separate. "An audio-processing effect's main output should pass its input through when bypassed. Generated-only outputs require an appropriate explicit contract." LOOP's transport is kept, sources get no effects-style bypass, and DISSOLVE's placement and blending are retained. Its two instances and ROOM's processors are audited for hidden duplication.
- **D4, LEVEL:** "LEVEL belongs to the MASTER, not VOICE. Preserve existing timing behavior initially where necessary for compatibility." Investigate an independent master-control path and quantify the effect of removing the voice's alignment at each rate. "Do not silently change the accepted timing contract."
- **D5, switching:** "Keep the existing 20 ms fades for the processor and voice participation transitions. Retain RD10's existing cable-change behavior. Do not unify these mechanisms merely for implementation convenience unless evidence establishes equivalent behavior."
- **D6, the empty patch:** "FACTORY PATCH: the familiar playable instrument, expressed by explicit graph connections and editable normals. EMPTY PATCH: all inter-module connections and processor-return normals disconnected, except MIX OUT → MASTER IN. EMPTY PATCH must be silent until the musician connects and activates sources." RECEIVE's authorization and PANIC are kept.
- **D7, RT-01:** "Prefer an authoritative, explicit graph over hidden inter-module coupling introduced solely to preserve bit-identical floating-point results. First attempt to preserve the existing arithmetic using declared, graph-managed inputs and outputs." If identity cannot be kept:
  - preserve the original oracle and its failures;
  - isolate and quantify the difference, distinguishing rounding from gain, timing, transient or spectral differences;
  - provide level-matched renders where musically relevant;
  - propose an R3 re-baseline only when the evidence supports it.
- **Qualification:** stable port IDs, host parameter identities, MIDI targets, saved-state migration and rollback are preserved. Tested: independence from the order of execution, independent processors, master routing, the factory and empty patches, live reconnection, feedback and PANIC. RT-07 carries forward only where the qualified configurations are demonstrably equivalent; otherwise the affected configurations are qualified again. RT-13 runs on the new sealed candidate.

### 15.2 Stage 1: requirements and tests

Registered before the code. RT-25 reproduces the audit's defect and fails at `4c0a8a6`; RT-26 and RT-27 fail there because what they check does not exist. No port is added or moved: RT-19b is untouched and RT-01's oracle stays exact.

| ID | Requirement | Test |
|---|---|---|
| RT-25 | **No step depends on anything but the plan's declared edges** (the audit's §2.5). RADIO keeps its working values to itself and writes only its outputs. | The audit's 23 cases, under its development conditions: its signals, 48 kHz, 64-sample blocks, 1.6 s, order seed 12345. Each is rendered with the plan's order, then with 12 random orders consistent with every declared edge, late edges excepted. Every audio output and the master must match sample for sample, exactly. It fails at `4c0a8a6` in the two cases with RADIO cabled nowhere, or not into VOICE IN. |
| RT-26 | **The routing fields at 64 bits:** the normals' mask, the plan's step masks, the graph's node masks and the engine's mask of steps after RINGS. Every shift is 64-bit. The bounds are asserted at 64 inputs, steps and nodes, and port indices stay within `int8_t` (at most 127 ports). | The bit helpers at bits 0, 31, 32 and 63, and each field's width. RT-01 and every suite unchanged. **End-to-end proof at an input index of 32 or more arrives with Stage 2's ports;** there are 28 inputs today. |
| RT-27 | **The trigger type:** `PortType::Trigger`.<br>• A trigger output connects only to a trigger input (`TypeMismatch`, as for audio and CV).<br>• A trigger cable has no depth, and a trigger input takes one cable.<br>• It is read at the control rate, as CV, so it closes no loop.<br>• Its detector is STRIKE's: a rise through 0.35 after the signal has been below 0.2, at least 80 ms after the previous rise. It is extracted from STRIKE, and STRIKE uses it. | The detector's checks: the hysteresis, the 80 ms hold-off at control-rate steps, and reset. STRIKE's samples unchanged (RT-01, LI-01 and the existing STRIKE tests). **No trigger port exists yet:** the graph's checks come with the first one, the sample-and-hold's. |

**Order:** this registration; then RT-25's RED test, committed with its failing output; then one commit each for RT-25, RT-26 and RT-27, each with the full suite. The development evidence goes in §15.4.

### 15.3 Stage 2, registered on its own (A49)

**Revised by A49:** the owner's clarification removes every normal and the places. The plan is [EXPLICIT-PATCHING.md](EXPLICIT-PATCHING.md). What follows is A48's original registration, kept as it was; the measurements still apply.

VOICE's sends, returns and places, the factory and empty patches, D3's bypass and D4's LEVEL are registered before their code, as A49. Two measurements come first:

- **LOOP's place keeps its arithmetic only in one expression.** The build allows the compiler to fuse a multiply and an add (Apple clang's default). Measured in development, the voice's `x += level · playback` fuses. With the product computed in a separate statement, about 20 % of results differ. With the playback carried raw through a port and the return written as one expression, none differ.
- **KORUPT's place.** Its voice arithmetic has four forms: its normal, and three for a cable. Each is checked against a declared return.

**Open for the owner, with A49:**
- RT-19b, if the new outputs must be laid out before the inputs and so move existing indices.
- A47's H1 ("all 9 normals"), which will not describe that graph.

The patch text saves cables and normals by port ID, not by index, so moving indices changes no saved state. That is checked again in A49.

**The timebox:** 2 to 4 working days of implementation from 2026-12-07. Elapsed time is reported when Stage 1 lands and at Stage 2's RT-01 gate.

### 15.4 Development evidence

- **RT-25, RED** (`2640859`, [A48-RED.txt](evidence/A48-RED.txt)): the audit's two cases failed, 5 of 12 orders each, first at the same value and order as the audit's. The other 21 cases and the 14 demo patches' loads passed.
- **RT-25, fixed:** RADIO kept its working values in the frame's excitation, which VOICE IN writes. When RADIO is cabled nowhere, or not into VOICE IN, no edge orders it before VOICE IN, so it could overwrite VOICE IN's excitation before LOOP's place read it. It now keeps them to itself and writes only its output, with the same arithmetic. `--a48`: 37 checks, 0 failed. The full suite (`ctest`): 16 of 16 passed, RT-01's oracle and digests among them, exactly.
- **RT-26:**
  - **RED:** its checks did not build at `a8d5904` (`Mask`, `maskBit` and `inMask` undeclared).
  - **Built:** one mask type for every set of inputs, steps and nodes (`Patch.h`), with 64-bit shifts and the lowest member found by `std::countr_zero`.
  - **Where:** the graph's normals and node search; the plan's edges, order and validation; the engine's steps after RINGS; and a test's search.
  - **Bounds:** asserted at 64 inputs, steps and nodes, and at 127 ports (a port is an `int8_t` in a cable and in a plan).
  - **Unchanged:** the patch text names ports and normals by ID, so no saved state changes.
  - **Results:** `--a48`, 41 checks, 0 failed. `ctest`, 16 of 16 passed.
  - **Two membership tests missed by the first search** (`>> s) & 1u`, in the mixer's alignment) were correct at 64 bits. They are written with `inMask` in RT-27's commit.
- **RT-27:**
  - **RED:** its checks did not build at `379f6e0` (`PortType::Trigger` undeclared).
  - **Built:** `PortType::Trigger` and `TriggerDetector` (`Patch.h`), which is STRIKE's detector extracted. STRIKE now uses it, its state renamed, with the same arithmetic in the same order.
  - **A trigger input takes one cable,** in the plan's check as in the graph's.
  - **The registry accepts no trigger port until one has a section:** a port of another type in an audio or control section now fails `registryLaidOut`, where a trigger port would have passed as audio.
  - **Results:** `--a48`, 51 checks, 0 failed. `ctest`, 16 of 16 passed, STRIKE's tests, RT-01 and LI-01 among them.

## 16. Stage 2: every connection a cable (2026-12-07; registered before the code, A51)

The plan is [EXPLICIT-PATCHING.md](EXPLICIT-PATCHING.md), approved with the owner's refinements of its §9 (A50). Two things come before the engine changes:
- **The forms grid** (its §10): rows 1, 3, 4 and 9 of VOICE's arithmetic hold exactly as cables; rows 2 and 6 differ by one ULP at peak.
- **RT-01's renders kept as samples** ([A51-oracle-renders.txt](evidence/A51-oracle-renders.txt)): the oracle's 36, each checked against its digest, and 54 it does not cover (DISSOLVE's four places held; the 14 demo patches as saved). D7's figures are measured against them. The files stay local; their sha256 are committed.

### 16.1 Requirements and tests

Registered before the code. Each fails at `c223746`: what it checks does not exist, or (RT-28's runtime half, RT-29) a normal still answers.

| ID | Requirement | Test |
|---|---|---|
| RT-28 | **No hidden paths.** Every inter-module signal is a cable: no normal, place, IN VOICE, VOICE IN or fallback. Removing a cable never restores another path. | **Structural, by the build:** `read` takes no normal; the engine's normal sources and the frame fields one step writes for another are removed; `normalOf` is gone.<br>**At run time,** every source sounding (the radio fixture, LOCAL, the microphone's audio, LOOP playing), at 44.1, 48 and 96 kHz: every input with no cable hears exact zeros (the probe). A cable pulled: from the end of RD10's 5 ms fade, the input hears exact zeros, or exactly its other cables. |
| RT-29 | **Clear all cables is silent.** | Clear, with every source sounding and LOOP holding a loop: the master and every processor's audio output exact zeros for 2 s, at the three rates. (The sources' own outputs, RADIO's, LOCAL's, MIC's and LOOP's, carry their signals: corrected before the code, A51.) PANIC, the ceiling and RECEIVE's authorization unchanged. |
| RT-30 | **Loading authorizes nothing.** *(Revised by A52: §16.5. This text, and its red line at `495262d`, stay on record.)* | Clear, New, "WILDBAND", every demo patch and a saved state, each loaded with RECEIVE unauthorized and MIC off, and again with both on: both stay as they were. |
| RT-31 | **The New patch sounds** (provisional, LOCAL-based, EXPLICIT-PATCHING.md §9.2). | Its cables are exactly §9.2's six. RECEIVE unauthorized, MIC off, LOCAL playing: the master's RMS over each 100 ms from 100 ms to 2 s above −60 dBFS; finite; never above the ceiling. |
| RT-32 | **"WILDBAND", the reconstruction, against RT-01's oracle (D7).** The default patch's meaning as cables (EXPLICIT-PATCHING.md §4), built by the migration of RT-41. | RT-01's twelve configurations at the three rates, each switch made as its cables or bypass, against A51's samples. **Exact** where §10 of the plan predicts it: no control cable, the microphone moving, and tuner static with PANIC. **Elsewhere** (LOOP playing, ROOM on, the swap, `kMoves`): kept red with the oracle, and measured by §16.3. |
| RT-33 | **Independent module routing.** A module's output depends only on its own inputs, controls and state. A module runs only where a cable hears it (D3). | Each processor (LOOP, KORUPT, DISSOLVE A and B, the resonator, REFERENCE, FILTER, DELAY, REVERB, VOICE WET, VOICE BLEND) cabled alone, LOCAL in and its output into channel 2: the master the same, sample for sample, alone and with every other module cabled elsewhere to other signals. With nothing cabled into a module or from it, its DSP does not run. |
| RT-34 | **Multiple inputs and fan-out** (RD7). | Two, three and four cables into one input: it hears their sum, each sanitized, exactly (the probe); a fifth is refused (`FanIn`). One output into four inputs: each hears the same samples. |
| RT-35 | **Bypass and switching (D3, D5).** KORUPT, DISSOLVE A and B, FILTER, DELAY, REVERB and REFERENCE. | Bypassed and faded, at the three rates: the main output equals its input, sample for sample, in stereo; the generated outputs zero; the DSP not running. Switched each way: RT-08's criteria (1.1 ×, +0.5 dB, finite), over 20 ms. KORUPT's MIXED is `in + e · (y − in)` at every `e`, 1 included, without A31's trim (Q5). |
| RT-36 | **Feedback over the new graph.** Every loop refused, but through LOOP IN, read one sample late. | RT-06's exhaustive method over the new registry: every two- and three-module loop refused, the new nodes among them. A LOOP loop through DISSOLVE B and VOICE BLEND: RT-07's development criteria (block independence from 32 to 4096 samples, no build-up). |
| RT-37 | **DISSOLVE A and B, independent state**, and the panel's macro mappings (EXPLICIT-PATCHING.md §9.5). | A and B on different signals: each one's output the same, sample for sample, as with the other uncabled. Either bypassed and faded (its state cleared): the other's samples unchanged. Both follow the panel as §9.5 says; B's drive 1 and its knee as declared. |
| RT-38 | **Alignment** (RD9, extended). **The aligning nodes:** RINGS, VOICE WET and VOICE BLEND. A step is *aligned* if it is one, or is downstream of one. An input of VOICE WET, VOICE BLEND or a mixer channel waits `late` samples if it has cables and none comes from an aligned step (the mixer's rule today). The controls of VOICE WET, VOICE BLEND and DISSOLVE B wait `late`, as `voiceWait` does now. LEVEL keeps D4's contract. ROOM's controls do not wait. | An impulse from LOCAL, at the three rates. Through the resonator: its first sample at the master at `late` or later, and before `2 · late`. Through DISSOLVE A into VOICE WET (DISSOLVE instead), REFERENCE alone, LOCAL into VOICE WET with no resonator, and LOCAL straight into a channel: at exactly `late`. None delayed twice. |
| RT-39 | **Order independence over the new graph** (RT-25). | Clear, New, "WILDBAND" with each of its switches, every demo patch migrated and RT-33 to RT-37's patches: 12 orders each, consistent with every declared edge (seed 12345); every audio output and the master the same, sample for sample. |
| RT-40 | **PANIC** (RT-12's criteria, R3). | In Clear, New, "WILDBAND", every demo patch, a LOOP feedback patch, mid-bypass and mid-cable-change: exact silence at the master and every audio output from 25 ms; the patch and the switches unchanged. |
| RT-41 | **Migration and rollback** (EXPLICIT-PATCHING.md §5, §9.3). | **Old to new:** a `p1-loop` state, an A42-era state with `off\|` normals, an A45 state with MASTER IN, and the 14 demo patches each become the explicit patch they meant. Rendered, each against A51's samples, as RT-32 judges.<br>**New to new:** saved and restored in both shells, exactly.<br>**Rollback:** each sealed build (`auditions/`, read only) opening new-format states. Pass: none plays the default instrument for a patch the old format cannot express; the new-format patch survives where the build keeps unknown attributes; what each build does, and what re-saving there loses, is documented. A build that cannot be kept from the default instrument is reported to the owner, not passed. |
| RT-26 | **(Its end-to-end proof, deferred by A48, is due:** the new inputs take the count to 33, so index 32 exists.) | A cable into the input at index 32: accepted, in the plan, heard (the probe); RT-25's orders over it. |
| RT-08 | (Development, its criteria unchanged.) | The new inputs (DISSOLVE B, REFERENCE, VOICE WET's two, VOICE BLEND's WET): plugged, pulled and moved live, with the 1 kHz sine and the radio fixture. |
| UI-11 | **The patch field** (UI-08's harness, by mouse in the owner's hands-off window; headless in `wildband_settings_check`). *(Restated by A52: §16.5. Its (g) decided by A53: §16.6.)* | The new modules and sockets drawn and named; no dashed normal anywhere; Clear, New and "WILDBAND" as commands; each followed by the engine's plan. |

### 16.2 What happens to the existing criteria

Criteria written in terms this architecture removes are listed here, before the code. **The owner's words that remove them:** "No normals, hidden voice paths or fallback routing." "Eliminate the distinction between normalled voice participation and independent patching." Q9 and Q10 (A50).
- **No assertion is edited in the commit that turns it red.**
- **A withdrawn check** keeps its last passing output at `c223746` as evidence (§16.4). Its requirement, where it outlives its terms, is carried by the new ID named.
- **A setup restated by migration** keeps its assertion: the test builds its old configuration through RT-41's migration, the production code.

| Criterion | Disposition |
|---|---|
| RT-01 | **Stands.** Its renders use "WILDBAND", by migration. **Red by design in 9 of 12 configurations:** LOOP playing (row 2), ROOM on (row 10), the swap (A2's crossfade goes with VOICE IN) and `kMoves` (the selector). Kept red with A51's samples, measured by §16.3; a re-baseline is proposed only on that evidence (R3). |
| LI-01 | **Stands, setup by migration.** Red by design where DISSOLVE is instead (row 6) or ROOM is on (row 10); exact elsewhere. The same treatment as RT-01. |
| Every other check of the engine's suites (KI-01, KR-01 to KR-05, KR-10, KR-11, LI-02 to LI-10, LP-04, LQ-04, the ROOM section's RQ checks, MX-01, and the routing suite's own) | **Stand, setup by migration** wherever it uses a removed setting (a place, IN VOICE, DISSOLVE's selector, ROOM's switch in the voice). Expected to hold (inferred). Any that turns red is reported with §16.3's measures, not edited. |
| DP-10 ("no cable, the P1 instrument") | **Withdrawn:** no cable is now silence (RT-29). The P1 instrument is "WILDBAND" (RT-32). |
| A2 (the 30 ms crossfade at `resonator.audio_in`) | **Withdrawn with VOICE IN.** A swap is cable moves on RD10's 5 ms (Q7). Its digests are measured under RT-32. |
| RT-07 | **Stands,** but for the suspended place, which goes with the places. Carried over the new graph by RT-36. |
| RT-10 | **Restated by the owner's Q11 words:** a P2 state of this architecture opened in an older build no longer "plays the P1 instrument" where the old format cannot express it. The wording comes with RT-41's investigation, for the owner (R3). *(Revised by A52 into obligations A to E: §16.5. RT-10's earlier evidence stands for the earlier candidates.)* |
| RT-18 | (a), (c), (f), (g) and (h) **stand** in cable terms. (b) **restated by migration.** (d) **restated by Q5:** without A31's trim. (e) IN VOICE **withdrawn.** |
| RT-19 | (a) **restated:** DISSOLVE cabled in each of its old places. (b) **restated by Q9:** every ID kept; the field's names follow the new modules (UI-11). |
| RT-20 (normals) | **Withdrawn.** (c) fan-out → RT-34; (d) exact zeros → RT-28; (e) older builds → RT-41; (f) live → RT-08; (g) PANIC → RT-40; (h) a suspended normal has no successor. |
| RT-21 (IN VOICE) | **Withdrawn.** LOOP's jack carrying LOOP's output whatever else is cabled → RT-33. |
| RT-22 | (a), (c) and (d) **stand** (the voice is VOICE BLEND OUT). (b) "by normal" **withdrawn.** |
| RT-23 | (a) and (c) **stand.** (b) "into a voice module, its place suspended" **withdrawn:** refused as a loop, but through LOOP IN (RT-36). |
| RT-24 | (b), (e), (g), (h) and (i) **stand.** (a) **restated:** MIX OUT → MASTER IN is "WILDBAND"'s cable. (c) **restated:** no cable into MASTER IN is silence (RT-29). (d) and (f) **restated:** the normals and ROOM's place in them become cables. (j) **restated** by RT-41. |
| UI-09, UI-10 | **Withdrawn** with the dashed normals. Their mouse gestures for cables → UI-11. |
| A47 H1 to H7 | **Re-registered before they are consumed** (Q10). Q10 named H1 to H3. **H4 to H6 also use removed terms:** H4 swaps against MASTER IN's normal; H5's first and third changes are H1's and H3's; H6 renders H1 to H4's patches and LOCAL into VOICE IN. Their re-registration is proposed to the owner with H1 to H3's (R3). H7 holds in cable terms. |

**So the full suite will not pass 16 of 16** when the engine lands: RT-01 and LI-01 are red by design in the cases named, until the owner decides on §16.3's evidence.

### 16.3 D7's measures, fixed before the renders

For each configuration and rate where RT-32's or LI-01's samples differ from A51's:
- **Where:** the first sample that differs, and the share of samples that differ.
- **How much:** the difference's peak and RMS, in dBFS and relative to the signal's RMS.
- **Gain:** the gain that best matches new to old (least squares), in dB, and the residual after it.
- **Timing:** the lag of the cross-correlation's peak, in samples.
- **Transients:** the 10 ms windows where the difference's RMS rises above −60 dB relative to the signal's, and when.
- **Spectrum:** the residual's third-octave spectrum against the signal's.

**Each case is labelled by fixed classes:**
- **Rounding-level:** lag 0, gain within ±0.01 dB, and the residual's RMS at least 90 dB below the signal's.
- **Otherwise, a change in sound,** reported with level-matched renders for listening.

The classes describe; they decide nothing. The re-baseline is the owner's (R3).

### 16.4 Order and evidence

1. This registration.
2. The full suite at `c223746`, every check's output kept: the last pass of every withdrawn check.
3. The RED tests, committed with their failing output.
4. The engine, test-first: the new ports and nodes, the bypasses, the alignment rule; then the normals, places and VOICE's steps removed; then the existing suites' setups through migration.
5. Migration, rollback (RT-41's investigation) and the three configurations.
6. The patch field (UI-11).
7. D7's measures (§16.3), the development evidence, the draft PR.

### 16.5 The owner's decisions after step 2b (2026-12-08; registered before any assertion changes, A52)

The owner reviewed step 2b's report and its correction (`b828635`). Their decisions are recorded here before any check changes.
- **What stays on record:** the earlier rows above, and the failing lines at `495262d` ([A51-2b-GREEN.txt](evidence/A51-2b-GREEN.txt)) with their rationale. RT-30 failed with RECEIVE and MIC on; PU-08 measured 2726 bytes and LP-13 2680, each against 2048.
- **What is not changed:** nothing here applies retroactively to an earlier candidate.

#### RT-30, revised (R3)

**The owner's words:** "restoring a saved state must never authorize or activate RECEIVE or MIC." "Preserve the existing stricter rule that restoring saved state disables RECEIVE. Preserve MIC's existing authorization and lifecycle contract."

| ID | Requirement | Test |
|---|---|---|
| RT-30 | **Loading authorizes nothing.** No saved state, preset, factory patch or migration starts external streaming or microphone capture without the user's explicit authorization. | **(a)** Each of these is loaded with RECEIVE unauthorized and MIC off: Clear, New, "WILDBAND", every demo patch, a saved state, and a legacy-format state (no `explicitPatch`, read by migration). Both stay off, and the radio is never asked: its connection count is unchanged, as in PU-07.<br>**(b)** The same loads again with both on. A factory or demo patch leaves both as they were. A saved or legacy-format state turns RECEIVE off, as [PLUGIN-RECEIVE.md](../p1/PLUGIN-RECEIVE.md)'s revocation rule requires, and leaves MIC to its own contract. In the plug-in, which has no microphone, MIC is unchanged. Nothing loaded turns either on.<br>**The standalone's MIC** is checked in the owner's hands-off window (`wildband_settings_check`), and is not claimed by the in-process check. |

#### RT-10, revised (R3), and RT-42

**The owner's words:** "Approve an R3 revision separating the following compatibility obligations." RT-10's earlier evidence stands for the earlier candidates.

| | Obligation | Tests |
|---|---|---|
| A | **Current to current:** the explicit patch, the supported persistent settings and the host parameters are restored exactly. Runtime state that is deliberately not saved is excluded (RECEIVE, LOOP's audio). | RT-41 new to new (the engine); the plug-in's round trips (the state check); PU-08's largest configurations; the standalone's round trip (`wildband_settings_check`, in the window). |
| B | **Legacy to current:** supported legacy configurations are translated faithfully into explicit cables, with no hidden runtime normal. Musical equivalence is qualified by D7, and the differences are recorded. | RT-41 old to new, rendered against A51's samples as RT-32 judges, with differences measured by §16.3. A migration that cannot keep a cable (a full graph at `kMaxConnections`, a loop) reports it in `dropped`. That count is recorded as a B finding. |
| C | **Current to legacy, representable:** an older build restores the equivalent legacy form, within what that build supports. **"Representable" means held in its older form:** a patch loaded from a legacy form ("WILDBAND", a demo patch, a legacy state) and not edited since. After step 2c, any edit in the patch field makes the patch explicit, even one the older format could express, because no explicit-to-legacy inverse exists. None is built. | RT-41's rollback: patches held in their older form, played by the builds that keep a patch. |
| D | **Current to legacy, not representable:** a best-effort silent fallback that older builds can read. Exact silence is claimed only for the builds, patches and conditions measured. | RT-41's rollback ([A51-RT41-rollback-2.txt](evidence/A51-RT41-rollback-2.txt): 9 builds, VST3 and AudioUnit, 3 s at 48 kHz with the test input), plus the conditions Q11's investigation adds. |
| E | **Documented limitations:** builds that keep no patch, and re-saves in older builds that drop the explicit patch. | EXPLICIT-PATCHING.md §9.3. |

| ID | Requirement | Test |
|---|---|---|
| RT-42 | **The two representations' precedence.** | In the routing tests (`restorePatch`) and the state check (the plug-in):<br>**(a)** The older form unchanged: the explicit patch is restored exactly.<br>**(b)** A meaningful edit to the older form wins, and the older form is restored as edited. An edit is a cable added, removed or moved, a depth, or one of the four switches. No tested sealed build reaches this case, because none keeps `explicitPatch`. It is simulated only. *(Corrected by A54, §16.7: reachable in the standalone, whose sealed builds keep the attribute.)*<br>**(c)** Differences of serialization or order alone keep the explicit patch: cables in another order, depths in another notation, `off\|` entries dropped.<br>**(d)** Empty, malformed and unsupported representations give the same result every time and never crash:<br>• `explicitPatch` empty, or not reading (a missing setting, a bad `beside`, a broken entry);<br>• unknown ports;<br>• the `patch` attribute absent or malformed.<br>A state written by this architecture (one with `explicitPatch`) never restores the default instrument unless its older form is "WILDBAND". If `explicitPatch` reads and there is no `patch` attribute, the explicit patch is restored, because no older form exists to have been edited. If `explicitPatch` does not read and there is no `patch` attribute, Clear is restored.<br>**(e)** An explicitly empty patch (Clear) restores Clear: with its older form, without it, and with its `off\|` entries dropped. |

**Decided with RT-42:**
- **`off|` entries stay out of the fingerprint, deliberately:** builds before A42 drop them. The consequence: a build that kept `explicitPatch` and only reconnected a normal would not be detected. No tested build keeps the attribute, so this is hypothetical. *(A54, §16.7: reachable with p2-routing-3's standalone; reported to the owner.)*
- **The fingerprint becomes independent of the cables' order.** This changes `beside` for states saved since `495262d`. Those are development states only, and none was released. Such a state restores as its older form once.

#### PU-08 and LP-13: the property, not a byte count

**The owner's words:** "Serialization size is not a reliable proxy for that requirement as the instrument's configuration grows." "Keep the explicitPatch representation even when the older representation is equivalent."

**Where the 2048-byte bound lives:**
- No document registers it as a requirement.
- [PLUGIN-UI.md](../p1/PLUGIN-UI.md) lists "version 3 and the state's size" among PU-01 to PU-08's checks, with no number. The state check's `< 2048` is the harness's.
- [LOOP.md](../p1/LOOP.md) registers LP-13 as a byte search: "Not found". A43 recorded LP-13's in-process bound ("under 2048 bytes") as unchanged.
- **Both bounds are harness proxies.** This revises them, and A43's "Unchanged" clause with them. The hosted check A43 introduced stays as it is.

| ID | Test (the state check, in process; the standalone's LP-13 in `wildband_settings_check`, in the window) |
|---|---|
| LP-13 | **(a)** The plug-in's state is byte for byte the same before LOOP captures, after it captures, and after it plays (A43's property, in process).<br>**(b)** A run of the captured frames is searched for, byte for byte, and not found.<br>**(c)** A restore of the state taken while LOOP plays gives EMPTY, with no frames held.<br>**(d)** No attribute names a reel, a splice or a loop position.<br>**Negative controls,** each through the same predicate as its check:<br>• the captured run appended raw to a copy of the state: (b) finds it;<br>• the run written as text in an attribute: (a) finds the difference, and (b) does not, which is why (a) is needed;<br>• a LOOP knob moved between the snapshots: (a) finds the difference;<br>• without the restore, the loop still plays. |
| PU-08 | **(a)** Version 3 (unchanged).<br>**(b)** The largest valid configurations, each with every MIDI target mapped:<br>• an explicit patch of 64 cables (the graph's limit), whose older form is the silent one;<br>• a legacy patch of 64 cables with every normal disconnected, so that both attributes hold 64 cables;<br>• a legacy patch whose cables and normals migrate to more than 64, with the dropped cables reported (RT-10 B).<br>Each restores exactly (the patch the engine plays, and the held patch) and re-saves byte for byte. Each size is reported.<br>**(c)** Bounded, structurally:<br>• the same configuration gives the same bytes after any audio history (LP-13 a) and after three save and restore cycles;<br>• every state is at most the same instance's state holding Clear, plus 128 · E, plus 9 · 16 bytes for the explicit settings. E is the longest entry one cable can write: two of the registry's longest port IDs (24 characters, `resonator.feedback_cv_in`), two bars, 15 characters of depth and a separator, so 66 bytes. 128 is two attributes of 64 cables each.<br>The bound is fixed here, before measuring. `explicitPatch` is always written.<br>**Amended 2026-12-11 (A72, OD-19):** the graph's limit is now 128 cables. Each configuration holds 128, or migrates past 128. The bound's 128 becomes 2 × 128 = 256, two attributes at the graph's limit, by the rule above. E is computed from the registry's longest ID, as defined: 66 today. |

#### Q11: the limitations accepted, and a bounded investigation

**The owner's words:** "Accept that older sealed development builds cannot provide complete backward compatibility with the explicit architecture." "Do not introduce ambiguous heuristics that could misinterpret legitimate historical saved states as failed rollback states."

**Decided:**
- No sealed build is modified.
- **Documented** (EXPLICIT-PATCHING.md §9.3):
  - the seven builds that keep no patch;
  - the loss of the explicit patch when an older build re-saves;
  - the advice that users keep their original current-format projects before opening and re-saving them in older development builds.
- **Three things are kept apart:**
  - **an empty patch:** Clear, no cable;
  - **a reconstructed patch:** cables nobody made, from a re-save in an older build read back here;
  - **a patch that rendered silence:** under the conditions measured, and no others.

**The investigation:**
- **When:** at the RT-41 checkpoint, with the old-to-new renders.
- **Cap:** two hours of work.
- **The deciding question:** does any build that keeps a patch preserve, when it re-saves, a datum that no legitimate historical state can contain?
  - Its evidence is the capability table: which attributes each build writes back.
  - If none does, there is no reliable marker. No heuristic is added, the limitation is documented, and the work stops.
- **Renders, recorded and not judged.** They cover the silent form in each older build, and the reconstructed chain here. The conditions:
  - LOOP captured and playing;
  - KORUPT on;
  - the resonator excited, where a build can excite it without a cable;
  - tails: "WILDBAND" sounding, then the state set mid-stream.

#### UI-11, restated for step 2c (the owner's list)

This supersedes §16.1's UI-11 text. Out of scope: production visual design and Blender assets. The field's model (what it draws, and what its gestures and commands do) is checked in process. The mouse is checked in the window.

| ID | Requirement and test |
|---|---|
| UI-11 | **(a)** Every module and port of the registry is drawn, by its stable ID. Audio and control (CV) are drawn differently. No trigger port exists, and none is added for this.<br>**(b)** No dashed normal, normal mark, or gesture for IN VOICE or DISSOLVE's place.<br>**(c)** The cables drawn are exactly those of the patch the engine plays (`playedOf`), both ways, after every edit and command.<br>**(d)** Every cable can be removed by mouse. Removing one never adds another, and the input then hears exact zeros (RT-28).<br>**(e)** Clear, New and "WILDBAND" are three commands:<br>• Clear gives an empty graph, and exact zeros at the master after RD10's fade (RT-29);<br>• New sounds with LOCAL, RECEIVE and MIC off (RT-31);<br>• "WILDBAND" gives RT-32's patch;<br>• each stays editable.<br>**(f)** The field refuses what the graph refuses (fan-in, a loop except through LOOP IN, a duplicate). RD10's fades, PANIC and the ceiling are unchanged (RT-40). Port IDs stay stable.<br>**(g)** While an explicit patch is held, the legacy switches (DISSOLVE's place, ROOM, KORUPT's and LOOP's IN VOICE) must not silently do nothing. What each becomes is decided in step 2c's design and recorded in EXPLICIT-PATCHING.md §3 and §9.5 before it is built. |

#### Order

1. This registration.
2. RT-30, PU-08 and LP-13's assertions changed to §16.5, with RT-42's tests. A test of current behaviour may pass at once; a RED is committed with its failing output.
3. The fixes to `restorePatch` and the fingerprint.
4. Step 2c, test-first.
5. At the RT-41 checkpoint, in one hands-off window where practical: the old-to-new renders, Q11's investigation, and the standalone's and GUI checks.

### 16.6 Step 2c's design (2026-12-08; registered before its tests, A53)

The owner authorized step 2c on 2026-12-08: "Prioritize functionality rather than production visual design." "The current development UI is sufficient." UI-11 (§16.5) is its requirement. This records what UI-11 (g) left to the design, and what becomes of the shells' checks written around the removed controls.

#### UI-11 (g): what each of the older switches becomes

| Control before | In the editors after step 2c | Why |
|---|---|---|
| DISSOLVE's place (a selector of five) | **Removed.** Two switches, **DISSOLVE A** and **DISSOLVE B**, turn each instance on or bypass it (D3). | Where DISSOLVE sits is now its cables. A module cabled in from New (both off) must be able to be turned on. |
| ROOM's switch | **The on/bypass of ROOM's three processors together** (FILTER, DELAY and REVERB). Shown on when all three are on. | ROOM's place is now its cables. "WILDBAND" cables ROOM with its three bypassed, as the older form's ROOM off meant. |
| KORUPT's IN VOICE, LOOP's IN VOICE | **Removed.** | What they did is a cable: in "WILDBAND", LOOP OUT → KORUPT IN and KORUPT's MIXED into the voice. Removing that cable by mouse is the new gesture. |
| KORUPT's ON | **Unchanged.** | It is a module setting outside the patch, saved as before. |

Not given a control in step 2c, and kept exactly as loaded and saved: DISSOLVE A's and B's wets, VOICE WET's LEVEL, and REFERENCE's switch. This is a limit, for the owner's later design.

#### One edit path

- **The field draws the patch the engine plays** (`playedOf`), and every gesture edits it: a cable, a depth, a module switch.
- **An edit holds the patch explicit.** A patch loaded in its older form ("WILDBAND", a demo patch, a legacy state) becomes explicit at its first edit, even where the older format could express it. No explicit-to-legacy inverse is built. This is RT-10's obligation C: such a patch is no longer representable, so an older build reads the silent form (obligation D).
- **The older form's four settings** (DISSOLVE's place, ROOM's switch, both IN VOICE) stay in the state for older builds and for migration. Nothing in the editors shows or writes them.
- **A cable is keyed by both its ends.** Selection and removal act on one cable, including where several share an input. In migrated "WILDBAND", RADIO and LOOP both feed KORUPT IN.
- **Removing a cable:** double-click it, or drag it off its input and drop it in space. The normals' double-click is gone.
- **CLEAR, NEW and "WILDBAND"** are buttons beside the field, in both shells. "WILDBAND" loads in its older form, which stays representable until it is edited.
- **The field's refusals** are the graph's. Dropping on a full input without Shift replaces its cable, as before; with Shift, a fifth audio cable is refused.

#### The shells' checks written around the removed controls

| Check | Disposition |
|---|---|
| The state check's editor lines for the three P1 choices ("the editor shows them", "its selectors act", "a state restored under it is shown") | **Restated to two selectors.** FEEDBACK's and DRIFT's selectors stand. DISSOLVE's place selector is withdrawn by UI-11 (b). The place a state restores is still checked in the instrument (`choices`). |
| PU-03 and PU-04 | **Stand, as the processor's load path:** `setPatch` with a graph, which the tools' setups use. The editor's own path is UI-11 (c) and (d). A field edit telling the host there is something to save is checked with UI-11. |
| The state check's setups through `setSpace`, `setLoopVoice` and `setKoruptVoice` (ROOM's state, RT-20e, the mixer's block, RT-10) | **Stand.** They set an older form's switches through the processor, as a load does. The editors no longer call them. |
| EditorCheck, SettingsCheck and DepthCheck (the owner's window) | Their lines on the normals' gestures, IN VOICE and the place selector are **withdrawn**, with UI-09 and UI-10 (§16.2) and UI-11 (b). Their other lines stand. They are edited only to build and to drive the new gestures, and they run in the window. |

#### Where UI-11 is tested

- **In process, in the state check:** the plug-in's editor, with the field driven by synthesized mouse events. It covers what the field draws, its gestures, its commands and its switches.
- **The standalone** shares the field (`PatchBay`) and the edit helper. Its own wiring is checked in the window (SettingsCheck, EditorCheck).
- **The mouse itself,** through a real window, is checked in the window.

**For the RT-41 checkpoint:** the standalone's settings file may keep keys it does not know. If so, an older standalone would keep `explicitPatch` where the plug-ins drop it, and RT-42 (b) and the `off|` gap would be reachable there. Verify this before any document calls them hypothetical beyond the plug-ins.

### 16.7 The RT-41 checkpoint: what each render is compared against (2026-12-08; registered before the renders, A54)

This registers the RT-41 checkpoint's comparisons, and one finding made before any render. No new tolerance becomes a pass criterion. §16.3's classes describe; they decide nothing.

#### Found before the renders: the standalone keeps `explicitPatch`

§16.6 asked for this to be verified. It is, from the sealed sources and binaries, read only:
- **Sealed standalones keep keys they do not know.** p1-loop (`9c655b7`) and p2-routing-3 (`44c662f`) save through a JUCE `PropertiesFile`. They set the keys they know and leave the others as loaded.
- **They share this build's settings file.** Each of the nine sealed `WILDBAND.app` builds that keep a patch carries the default profile `integration` (its strings, read), as this build does (`WILDBAND-integration.settings`). `--profile=` changes it.

**What follows, correcting earlier statements** (the originals stand; notes mark them):
- **RT-42 (b) is reachable in the standalone,** not "simulated only". An older standalone's edit to the older form wins over `explicitPatch` on reopening here, as designed. The plug-ins still drop the attribute (A51-RT41-rollback-2.txt).
- **The `off|` gap is reachable with p2-routing-3's standalone,** the one sealed build that knows `off|` (p2-routing and p2-routing-2 predate A42). A normal reconnected there, and nothing else, is not detected. This build then restores the explicit patch over that change. **Reported to the owner, not changed:** leaving `off|` out of the fingerprint is A52's decision, and including it would discard the explicit patch whenever a P1 standalone merely re-saves.
- **E's "re-saves in older builds drop the explicit patch"** holds for the plug-ins. In the standalone, the older build keeps it. This is inferred from the sources and not yet observed: a window check is added below.

#### Old to new (RT-41, obligation B)

- **A51's samples first.** Before any comparison, each file under `renders/a51-rt01` is checked against what A51-oracle-renders.txt records: RT-01's against the oracle's digests, DISSOLVE's and the demo patches' against their recorded digests. A file that does not match is reported, not used.
- **The 14 demo patches and DISSOLVE's four places, at the three rates:** `--dump-oracle` at this revision, into a new local folder (`renders/a54-old-to-new`, never `a51-rt01`). Each is compared with A51's file of the same name by §16.3's measures. The setups are migrate's, the production code. The same dump's RT-01 configurations are measured too: RT-32's numbers, which step 2d reuses.
- **The three historical states:**
  - **p1-loop's own state:** RT-10's hosted check (`oldStatePlays`). p1-loop and this build render it, 3 s at 48 kHz with the test input in the radio's place, and are compared sample by sample. If they differ, §16.3 measures the difference.
  - **An A42-era state:** the default patch, LOCAL into IN 2, channel 1's and DELAY's normals disconnected, KORUPT on with its IN VOICE off. This is `normalsCompat`'s state. p2-routing-3, which knows `off|`, renders it as it re-saves it; this build renders the same bytes. Hosted, as above.
    - **Control:** "WILDBAND" rendered in p2-routing-3 and here.
    - **If the control is not exact or rounding-level,** this comparison is reported as not evaluable.
  - **An A45 state (REVERB OUT into MASTER IN):** no sealed build has MASTER IN, and A51 has no sample of it. Its meaning is RT-24's restated lines, built through migration. It is rendered here and recorded, not compared.

#### Q11's investigation (§16.5), as run

- **The capability table:** for each of the nine builds that keep a patch (VST3), what it writes back after reading a state that carries every attribute this build writes:
  - the attributes' names;
  - whether `off|` entries, `explicitPatch`, and a MIDI mapping to a target no build has, survive.
- **The deciding question** is answered from that table, and the owner's own question with it: for each condition below that is not silent, could any datum an older build reads silence it, without:
  - touching a sealed build;
  - using a setting the current format also reads (the mixer, LEVEL: either would break obligation A);
  - misreading a legitimate historical state.
- **Renders, recorded and not judged** (VST3, 48 kHz, the test input in the radio's place). The silent form in each of the nine builds, and the reconstructed chain here (the state an older build re-saved, read back):
  - **(a)** LOOP's CAPTURE mapped to CC 60, pressed at 0.25 s and 1.25 s, 3 s (builds with LOOP);
  - **(b)** KORUPT on, 3 s;
  - **(c)** a MIDI note every 0.5 s, 3 s (where a build answers notes);
  - **(d)** tails: "WILDBAND" for 2 s, then the silent state set mid-stream, then 2 s more: the peak after the set, and the time of its last non-zero sample.
- **Stopping:** the two-hour cap of §16.5. Whatever is not done by then is listed as not done.

#### Added to the owner's window

- **An older standalone (p2-routing-3) opening this build's settings,** under a test profile (`--profile=`), never the owner's:
  - it plays the silent form;
  - it re-saves;
  - this build reopens: `explicitPatch` is kept, and the explicit patch is restored.

#### Results (A54, as run; recorded, not judged)

- **Old to new, rendered against A51's samples** ([A54-old-to-new.txt](evidence/A54-old-to-new.txt)). A51's 90 samples were checked first: 0 mismatches. Of the 90 renders, 45 are exact, 24 rounding-level and 21 a change in sound.
  - **RT-01:** rows 7, 9 and 11 equal the oracle at the three rates, where RT-32 predicts. Rows 0 to 4 and 8 are rounding-level. Rows 5, 6 and 10 are a change in sound; §16.2 keeps all three red by design.
  - **DP-3, DP-7 and DP-8:** about 17 dB louder. Each cables KORUPT's MIXED out of the voice, and MIXED no longer carries A31's trim, as Q5 decided (approved with A50). Q5 says that trim "then comes from a mixer LEVEL"; the migration sets none. Whether it should, and A31's four failing lines, are the owner's.
  - **DP-4:** MIXED into RINGS, by the same cause.
- **p1-loop's own state** plays here exactly as p1-loop plays it: 0 of 288768 samples differ ([A54-hosted.txt](evidence/A54-hosted.txt) §1).
- **The A42-era state,** as p2-routing-3 re-saves it, plays here exactly as there: 0 of 288768 samples differ, and the "WILDBAND" control is exact too. The A45 state was rendered here and recorded (§2).
- **Q11** ([A54-hosted.txt](evidence/A54-hosted.txt) §3), all nine builds, about 20 minutes of the two-hour cap:
  - **The capability table:** every build keeps `patch`, and drops `explicitPatch` and a MIDI target it does not know. Only p2-routing-3 keeps `off|`. Every attribute any of them keeps is one the current format reads.
  - **Exact zeros** in every build where each condition applies: plain; (a) LOOP's CAPTURE; (b) KORUPT on; (c) notes. Each stimulus was shown live in that build by a control. The same holds here when this build reopens each build's re-save.
  - **Not silent after sound** in the eight builds before A42, there and here. "WILDBAND" ran 2 s, then the silent form was set mid-stream. The processors' tails then play on: peak 0.13 after the set, decaying to about −131 dBFS 8 s later, not exactly zero within the 8 s measured. p2-routing-3 fades to exact zeros in 10.3 ms. In the five of them with KORUPT (three with LOOP), set instead while KORUPT plays after LOOP's CAPTURE, with KORUPT off or on in the silent form, the tails decay the same way, to −106 dBFS or below at 9–10 s, with nothing sustained (§5 and §5.1 of the same record; LOOP still playing at the set is inferred).
  - **The deciding question:** no reliable datum. The six P1 builds can hold no cable that reaches the voice's chain after the resonator. In p2-routing and p2-routing-2, cables from MIC's AUDIO OUT could break the normals, but that is silent only while MIC stays off. It would carry the microphone once MIC is on, and would come back here as cables carrying it. Not pursued. The limitation stands: EXPLICIT-PATCHING.md §9.3.

### 16.8 The window checks after Stage 2 (2026-12-08; registered before their corrections, A55)

The owner's window ran on 12868f8 ([A55-window.txt](evidence/A55-window.txt) §1). RT-41's standalone round trip, RT-41 with p2-routing-3's standalone, and RT-30's standalone lines pass. EditorCheck fails 8 of 31, DepthCheck 16 of 33 and SettingsCheck 4 of 118. Each failure was traced to the code before anything was changed:

| Failures | Cause | Disposition |
|---|---|---|
| DepthCheck: "no point of this cable can be hit" (6), and the 10 lines after it, which act on a selection never made | Since 353ac46 the field's `cableAt` returns the cable's index in the graph, because several cables may enter one input. The check's aiming helper compares it with an input's number. | **Aiming corrected:** the helper takes a point whose cable is the one into that input. Each line asserts what it asserted. |
| EditorCheck: RADIO HITS > SHAPE and its DEPTH; UI-08's audio cables, the cable moved, the second instance, PANIC during a drag, "left as found"; UI-05's two instances | They read "the processor's patch" as `patch()`, which since 495262d (step 2b) is the older form: silent, so empty, for an explicit patch. The editor showed the edit (its screenshot: −45 % on RADIO HITS > SHAPE), and the engine played the mixer's cables (channel 3's meter). | **Reading corrected:** the patch played, `playedOf (heldPatch())`, as UI-03's lines already read it (A53). "Left as found" restores the held patch, not its older form. |
| EditorCheck: ROOM on by mouse. SettingsCheck: RM-16's two lines | Since 353ac46 (A53) ROOM's switch edits the played patch's `spaceOn`; `instrument.spaceOn` follows only an older form held. The engine plays `spaceOn` from the patch (Engine.h). | **Reading corrected:** ROOM on and off are read from the patch played, all three of FILTER, DELAY and REVERB. |
| SettingsCheck: "as saved (LAB voice 4, Rings sympathetic): 22 cables", 7 expected | The fixture is an older form with 7 cables. The field shows the patch played, its migration (RT-10 obligation B, A52): 22 cables. | **Restated under A52's RT-10 (B):** the older form held keeps its 7 cables, and the field shows exactly its migration. The depths line stands. |
| SettingsCheck: "RT-10 saved again" | The check makes p1-loop's form by removing this build's newer keys; `explicitPatch` (A51) was never added to that list. The file then opens with an explicit patch whose older form no longer matches, and the re-save writes a new one. | **Restated under A52:** p1-loop's form has no `explicitPatch` either. Saved again, it is the same file plus both IN VOICE keys at 1, the mixer's twelve at their defaults and unmapped, and `explicitPatch`, which is written always (A52, PU-08). |

The first run's failures stay recorded. The corrected checks run again in the same window.

**Added after the second run (A55, registered before the change).** On afab9ee, 27 of the 28 failures are gone; UI-05 still fails ([A55-window.txt](evidence/A55-window.txt) §2 and §3). Every part of its line holds except one. Read as played, the first instance's cable into the resonator's IN is KORUPT's MIXED: its voice chain migrated (RADIO > LOOP > KORUPT > the resonator), where the older form had RADIO AUDIO into IN with the IN VOICE normals hidden. The line's property, the first instance untouched by the second, stands. **Disposition:** the first instance's patch played after the second instance acted equals the patch it played before, the whole patch rather than its one cable into IN.

**Result (A55):** on 7935820 every window check passes, from a clean tree, in one run: EditorCheck 31/0, DepthCheck 33/0, SettingsCheck 118/0 and RT-41 with p2-routing-3's standalone 3/0 ([A55-window.txt](evidence/A55-window.txt) §4). The first run's 28 failures and the second's one stay recorded (§1 to §3).


### 16.9 Step 2d: the owner's decisions and the integrated qualification (2026-12-08; registered before any assertion changes, A56)

The owner accepted A55's results and UI-05's restatement. Their decisions are recorded here before anything is changed. Nothing here applies retroactively to an earlier candidate.

#### The `off|` gap: a documented limitation

**The owner's words:** "Accept the documented limitation. Keep off| entries out of the fingerprint." "Prioritize preservation of the explicit patch when an older standalone re-saves settings without recognizing the newer architecture." "Do not introduce speculative heuristics, modify sealed builds or spend further development time trying to solve this historical compatibility ambiguity."
- **Unchanged:** the fingerprint (A52, RT-42).
- **Documented** in EXPLICIT-PATCHING.md §9.3, standalone and plug-in apart.
- **Q11's bounded investigation is complete.** It is accepted as evidence of the limitations measured, not as a guarantee of silence.

#### Q5: KORUPT's MIXED and the mixer's LEVEL

**The owner's words:** "Retain KORUPT's approved untrimmed MIXED output staging." "Do not automatically change users' saved mixer LEVEL parameters during general legacy migration." "No hidden gain compensation, automatic mixing heuristics or new DSP utility modules in this step." "Do not interpret this as musical acceptance of the louder renders."
- **Migration changes no saved mixer parameter.** This is as built: `migrate` touches no host parameter.
- **A31's four lines, revised (R3, narrow).** The owner's words: "The four A31 assertions concerning MIXED's former trim can be revised under R3 narrowly to reflect the already approved Q5 output contract." In each of the four configurations (KORUPT in the voice and out of it, VINTAGE and not):
  - **SQUARE, OSC and SUB:** exactly the trim times their untrimmed render's samples. This is A31, unchanged for them.
  - **MIXED:** the same samples in both renders, because Q5 gives it no trim.
  - **The line beside it stands:** "the voice and every other output the same to the bit".
  - **The trim's own line stands:** −18 dB.
  - **On record:** the four lines' failing output at `9538d7d` ([A54-failing-lines.txt](evidence/A54-failing-lines.txt)).
- **The compensated versions** are new fixtures under `tests/fixtures/patches-q5/`, named as the patches they compensate. DP-1 to DP-14, their files and A51's renders are unchanged.
  - **Where MIXED is the only signal on a mixer channel** (DP-3 and DP-8, channel 2): that channel's LEVEL is set so that its gain is A31's −18 dB below the original's. By §5's law, (x / 0.75)² = 10^(−18/20), so x = 0.26611 where the original is 0.75. This is verified by render against A51's samples, by §16.3's measures.
  - **Where MIXED feeds a processor** (DP-4 into RINGS; DP-7 into DELAY, then REVERB), downstream attenuation is not assumed to reproduce upstream behaviour. The same LEVEL is rendered and measured against A51's samples. Where it does not come to rounding level, the difference is reported as not compensable without changing KORUPT's output, and no other compensation is attempted.
  - A compensated channel attenuates everything on it. Each fixture states what else that channel carries.

#### Step 2d: the disposition matrix

[DISPOSITIONS.md](DISPOSITIONS.md) has one row for each of the 62 failing lines of A54's full run. Each row gives:
- the criterion, and its original requirement;
- the measured failure, and the cause;
- the class, one of the owner's six: **obsolete requirement**, **stale harness**, **numerical difference**, **intentional architectural change**, **actual regression**, or **unresolved**;
- the corrective action, and whether R3 or musical acceptance is needed.

A cause given in `3f4571c`'s message is REPORTED until it is measured at this revision. A row whose cause is not measured is classed **unresolved**.

#### Setup restatements

Each of these lines' assertions keeps its text and what it compares. Only the setup changes, as A55 did. A restated line that still fails is a finding: it is reported in the matrix, and not changed again.

| Line | Why the setup no longer tests the property | Restated setup |
|---|---|---|
| RT-02, ROOM's FILTER, DELAY and REVERB | LOCAL is cabled into each of the three, but no cable hears FILTER's or DELAY's output. By RT-33 (A50, D3: a module runs only where a cable hears it), they do not run. | Each of the three outputs is also cabled into a mixer channel, muted. |
| RT-03, DISSOLVE | In the fan-out setup, LOCAL's cable into RINGS IN replaces DISSOLVE's old normal, so no cable hears DISSOLVE's output, and DISSOLVE does not run. | In the single-cable and fan-out setups alike, DISSOLVE's output is also cabled into a muted channel. The other modules' lines are unchanged. |
| RT-08a and RT-08b (development) | The graphs are older forms, migrated. In an older form, a cable replaces an input's normal, so "plugged" also changes which modules the voice's chain reaches. The replay (A29) must differ from the change only in what one input reads, but at the four inputs that carried the voice's normals it differs before the handover. | **Explicit graphs.** The base is the explicit patch the harness migrates now, with KORUPT on or off as now. For each input, g0 is the base with every cable into that input removed, g1 is g0 plus RADIO AUDIO into it, and g2 is g0 plus LOCAL into it. "Plugged" is g0 to g1, "pulled" g1 to g0, "moved" g1 to g2, and the second changes are as now.<br>**Unchanged:** the replay, the instant splice, every measure, the bounds (1.1 ×, +0.5 dB) and the 1 dB negative controls.<br>**Added,** as §16.1's RT-08 row registers and the harness has not yet run: DISSOLVE B's IN, REFERENCE's IN, VOICE WET's ENGINE and REFERENCE, and VOICE BLEND's WET. |

#### Proposed, not changed (R3, the owner's)

Each of these stays red, with its evidence and a recommendation in DISPOSITIONS.md:
- RP-05's transitions (5 lines), whose oracle read VOICE's removed internals;
- RT-38 (2 lines);
- RT-24b's clause "MIX OUT unchanged", since §16.2 says RT-24 (b) stands;
- KI-01's, RQ-01's and LI-01's exactness, where the difference is rounding-level;
- RT-01 (D7);
- ~~RT-24f;~~ measured as a regression and fixed test-first (below);
- RD12's clamp on what were VOICE's internal paths.

#### RT-24f: a regression in Stage 2, fixed test-first (registered before the code)

**Measured** ([A56-matrix-evidence.txt](evidence/A56-matrix-evidence.txt) §5, `--resume`):
- RD10 fades MASTER IN out over 5 ms, adopts the plan at the next control tick (5.33 ms here), and fades it in.
- KORUPT, DISSOLVE, the resonator and the mixer are heard again only from that adoption, and they start there.
- Their own input cables did not change, so nothing fades them. KORUPT (bypassed) and DISSOLVE step from zero to the sine at 5.33 ms, 6.63 × their steady. The resonator, struck by that step, rings 11.51 × its steady.
- The master's largest step, 1.54 ×, comes at 10.48 ms, as MASTER IN's fade-in ends.

**Class:** actual regression. RT-24 (f) stands, restated in cable terms (§16.2), with RT-08's bounds. Before Stage 2 these processors always ran. D3 itself stands: a processor runs only where a cable hears it.

**The fix:**
- When a plan change makes a processor heard that was not, its cabled audio inputs fade in over RD10's 5 ms, as a changed input does.
- Unchanged, sample for sample: the first block of a prepare, PANIC, a patch that does not change, and LOOP starting to run. LOOP's start is not a plan change. A processor heard again only through LOOP starts as before, and that remains a known limit. *(A57: measured red, the same mechanism, and fixed test-first: §16.10, LOOP's start.)*

**Its development check (RT-24f, A56):** in RT-24f's two swaps, KORUPT's MIXED and DISSOLVE's output, both bypassed. Their largest step in the 40 ms after the swap back must be at most 1.1 × their steady (RT-08's bound). The resonator is not held to 1.1 ×: from rest, its onset alone reaches 4.06 × at a cold start (§5).

**Result** ([A56-renders.txt](evidence/A56-renders.txt) §1 and §2):
- Red at `56f2197` (6.63 × and 6.63 ×). Green at `4a538da` (1.00 × and 1.00 ×).
- The full ctest at `4a538da` fails the same 44 lines as at A56, and no other. RT-01's rows 7, 9 and 11 stay exact. D7's 90 renders are bit-identical before and after the fix. PANIC, receive and plugin checks pass.
- **RT-24f stays red at 1.34 ×** (1.54 × before). The remainder is the resonator's onset from rest, below its own cold start (1.34 × against 1.87 ×; RINGS' paths 2.83 × against 4.06 ×). D3 makes it start from rest. Its disposition and the options are DISPOSITIONS.md's G8 (R3, the owner's).

#### UI-12: the development controls (the owner's list)

These are functional development controls, not production design. They are tested in process in the state check (the plug-in's editor). The standalone's editor gets the same controls; its window check runs in the owner's next window, and until then it is built and not run.

The controls take one row of their own under MODE, so both editors grow 28 px, to 980 × 1126, and the patch field keeps its size. UI-01's size line in the editor check follows the standalone's, as it did when the mixer was added (A22: 84 px more). It changes before the editors do, and runs in the owner's next window.

| ID | Requirement and test |
|---|---|
| UI-12 | **(a)** The editor shows:<br>• DISSOLVE A's and DISSOLVE B's wet amounts (the patch's `wetA` and `wetB`, 0 to 1);<br>• VOICE WET's LEVEL (`voiceLevel`, 0 to 4, the engine's range, which holds the migrated trims from 1 to 1.58);<br>• REFERENCE's switch (on, or bypassed);<br>• FILTER's, DELAY's and REVERB's switches, each its own.<br>**(b)** Each shows the patch played's value exactly, after every load, command and restore (a migrated 0.5 or 1.39 as such). A restore under the editor writes nothing back, and tells the host nothing.<br>**(c)** Each edit changes only its own setting in the patch played. It holds the patch explicit, tells the host there is something to save, and reaches the engine (the patch mailbox).<br>**(d)** Moving a wet amount or LEVEL leaves the plan's cables unchanged, so no cable fades. The engine glides the value, as it does now.<br>**(e)** ROOM's switch stays a convenience. It shows on when all three are on, off when none is, and mixed otherwise. Pressed when all three are on, it bypasses all three; otherwise it turns all three on. The three switches act independently of it.<br>**(f)** MODE (ENGINE, DRY, REFERENCE) is labelled as VOICE's. It acts on VOICE WET and VOICE BLEND only, not on the whole instrument.<br>**(g)** No host parameter, parameter ID or MIDI target is added or changed: still 42 parameters, the same IDs. |

#### D7: the changes in sound, by cause, and the listening pack

- **The 21 changes in sound** (A54-old-to-new.txt) are grouped by root cause, not by rate or fixture.
  - Where an experiment is cheap, it confirms the cause: for example, a trim or a configuration applied on the test's side that brings the residual to rounding level.
  - Each group is labelled measured or inferred.
  - RD12's clamp events are counted for each render.
- **The listening pack:** representative, musically meaningful differences, each pair A51's render and this one:
  - DISSOLVE's configurations and their switching;
  - ROOM;
  - KORUPT's gain staging;
  - the Q5 compensated versions;
  - any remaining difference from the accepted voice.

  **Level matching:** by RMS over the render, not by least-squares gain. Where gain itself is the subject, each pair is also given at its original level. The WAV files stay local and ignored. Their sha256 and the gains applied are committed.
- **Unchanged:** RT-01's oracle.

#### D2, D4, A47 and RT-13

- **D2 (KORUPT's staging):** for DP-3, DP-4, DP-7 and DP-8, renders of the three stagings the owner named:
  - the normalled voice staging: KORUPT in "WILDBAND"'s voice, untrimmed then as now;
  - the patch-output staging: A51's samples, with A31's trim;
  - the staging now: untrimmed MIXED, and its compensated version.

  Their levels go in the listening pack.
- **D4 (LEVEL aligned with the voice):** measured on the test's side at each rate, with no engine change. For LEVEL automated (a ramp, and steps), the master with LEVEL as aligned now, against LEVEL applied `late` samples earlier. Reported: the difference's peak and RMS against the signal's.
- **A47:** a re-registration plan for H1 to H7 in explicit terms (DISPOSITIONS.md). It touches no held-out signal and adds no harness.
- **RT-13:** kept for the next sealed candidate.

#### Order

1. This registration.
2. A54's 62 lines preserved: [A54-failing-lines.txt](evidence/A54-failing-lines.txt).
3. A31's revision and the setup restatements, each in its own commit, with its run.
4. The matrix.
5. Any product regression it finds, fixed test-first.
6. UI-12, test-first.
7. The renders: D7's groups, the Q5 versions, D2, D4 and the pack.
8. A47's plan, the documents, the draft PR, and the readiness report.

### 16.10 The owner's decisions after step 2d (2026-12-08; registered before any assertion changes, A57)

The owner reviewed the disposition matrix, A56's evidence and the draft PR at `f5047fe`. Step 2d is acknowledged; the architecture is not yet qualified. **No candidate is sealed or installed, no held-out signal is run, and the PR stays a draft.** Each change below is registered before its test or code, and lands in its own commit with its run.

#### RT-24f, restated (R3, approved with safeguards)

**The owner's words:** "Preserve RT-08's existing bounds for continuously active outputs." "Evaluate legitimate processor onset against an equivalent cold start, using the same input amplitude, waveform, onset conditions and multiple representative input phases." "Do not turn the cold-start exception into a general exemption from transient or click qualification." "Preserve D3's processing lifecycle."

- **Which rule applies.** At each change, the test reads `Engine::running` for every processor and prints three sets:
  - *running throughout* the change;
  - *active again:* ran earlier, not running just before the change, running after its adoption;
  - *first start:* never ran before.

  An output is *downstream* of a processor active again when, in the plan after the change, a chain of cables leads from that processor's output to it.
- **Outputs not downstream of a processor active again:** RT-08's bounds, unchanged: the largest step in the 40 ms after the change at most 1.1 × the steady, the envelope at most +0.5 dB. A first start keeps these bounds; it is not exempted.
- **Outputs downstream of a processor active again** (in RT-24f, the master after the swap back from LOCAL), at each of 8 input phases:
  1. **The step:** at most 1.1 × the same output's largest step, in the same 40 ms, of the equivalent cold start at the same phase.
  2. **The envelope:** at most +0.5 dB against the steady (RT-08's, unchanged).
  3. **Master protection:** every sample finite, none above the ceiling.
  4. **The input guard,** which keeps the exception from being an exemption: every cabled audio input of a processor active again, whose cables all come from processors running throughout (or from sources), steps at most 1.1 × its steady in the 40 ms from the processor's first running sample (the probe's `heard`; before that sample the input counts as zero, since a node that does not run reads nothing). Only the processor's own response from rest is compared with a cold start; what it is given must enter faded. A56's development check (KORUPT's MIXED and DISSOLVE, bypassed) stays as it is.
- **The equivalent cold start:** a fresh engine with the same sources and controls, playing from its first sample the patch the change leaves (LOCAL into MASTER IN), and making the same change back at the same sample. Its processors start there for the first time; in the swap they start again.
  - The same by construction: input amplitude, waveform and phase; the plan change; RD10's adoption tick and fades.
  - The only difference is the processors' history before they stopped, which D3 discards. A difference there is a finding.
  - Also reported, not judged: a fresh engine's first sample on the patch after the change (a prepare, no fade), as A56 reported it.
- **Phases:** k = 0 to 7. The radio's 1 kHz sine and LOCAL's 440 Hz sine each start 2πk/8 later in their cycle, in both runs. Phase 0 is A56's setup. The parts under RT-08's bounds run at phase 0, as now.
- **Negative controls; each must be detected, or RT-24f fails:**
  - **(n1)** The swap back made instantly by the probe at MASTER IN (A56's existing control): the master's step must exceed 1.1 × the cold start's at every phase where the instant switch's own jump (MIX OUT's value against LOCAL's at that sample) is more than 1.1 × the cold start's step (printed), and at one phase at least.
  - **(n2)** One input under the guard, read ungated by the probe (its source's value, past RD10's gate) for the 40 ms after the change: the guard must flag it at every phase where an ungated start is by itself a step of more than 1.1 × the steady (the source's value at the adoption over its steady step, printed), and at one phase at least.
- **Unchanged:** D3 (a processor runs only where a cable hears it, and starts from rest); the engine; the insert's swap (RT-08's bounds at both changes).
- **Corrected before its first green run** (both forms in [A57-evidence.txt](evidence/A57-evidence.txt) §3):
  - **The sets are read from D3's hearing of the plans in force** (backward from MASTER, and LOOP while it runs, through every cable), not from `Engine::running` alone. `Engine::running` reports a bypassed processor's DSP, which does not run while its output carries its input (RT-35). Read that way, KORUPT and DISSOLVE, bypassed, were in no set, and the guard had no input: the first run failed on that, not on a measure. `Engine::running` is printed beside the sets.
  - **The guard's window starts at the plan's adoption** (the first sample at which a processor's `Engine::running` changes), for the same reason: a bypassed processor never reports running. An input whose node does not run keeps its last read, which nothing hears; it counts as zero before the adoption.

#### LOOP's start: evaluated (development, A57)

A56 left one case unchanged: a processor heard only through LOOP starts, without a plan change, when LOOP starts to run (`loopRuns`, D3). It is evaluated by the same rule:
- **Setup, a restart, so that RT-24f's sets apply:** the radio's 1 kHz sine at 0.5 into RINGS IN, RINGS' output into LOOP IN and into a muted mixer channel, LOOP OUT uncabled, LOCAL into MASTER IN. RINGS runs, heard by the muted channel. At 0.2 s that cable is removed (a plan change), and RINGS stops. CAPTURE, pressed at 0.4 s at the 8 phases, makes it active again through LOOP alone.
- **The development check:** RT-24f's input guard (4) at RINGS IN, from RINGS' first running sample after LOOP starts, with RT-24f's control (n2).
- **Reported:** RINGS' output step from its start (what LOOP records), against the same patch where RINGS runs throughout (its output also cabled into a muted channel: the condition before Stage 2).
- **If the guard is red,** the mechanism is RT-24f's, and the case is an actual regression. **The fix, test-first:** a processor LOOP's start makes heard starts with its cabled audio inputs fading in over RD10's 5 ms, as after a plan change. Unchanged, sample for sample: the first block after prepare and after PANIC, and a LOOP start that makes nothing newly heard. Its effect on D7's renders is measured and reported, render by render.
- **Result (A57):** red at the engine as it was (RINGS IN stepped up to 7.66 × its steady; RINGS' output from its start up to 13.98 ×), so an actual regression. Fixed test-first: the guard now 1.00 × at all 8 phases, (n2) detected at the 6 phases where it must be, RINGS' output from its start at most 2.16 × (0.95 × where it runs throughout). D7's 90 renders byte-identical before and after (in RT-01's LOOP rows, MASTER already hears what LOOP hears). The routing suite otherwise unchanged, line for line ([A57-evidence.txt](evidence/A57-evidence.txt) §4 and §5).

#### RT-24b, restated (R3, approved)

**The owner's words:** "Restate the clause as MIX OUT, heard elsewhere, unchanged. Retain the independent mixer behavior test with a legitimate downstream connection. Do not require an otherwise unused mixer to continue processing."
- **Unchanged:** "LOCAL alone into MASTER IN: the master is the ceiling of 2 LEVEL² LOCAL from its first sample", and the sum line.
- **The clause, its own setup** *(corrected before its first green run; the registered form below it)*: "WILDBAND" as cables with LOOP out of the voice, MIX OUT also into LOOP IN, CAPTURE pressed at the second sample. At 0.25 s, MASTER IN's cable moves from MIX OUT to LOCAL; from then on only LOOP hears the mixer (D3).
  - MIX OUT: the same samples, every sample, as the same patch without the LOOP IN cable, heard by MASTER IN.
  - The mixer running every sample, and LOOP from its press on (`Engine::running`), so that the clause cannot pass on a mixer that is not heard.
  - The master: the ceiling of 2 LEVEL² LOCAL from 0.375 s, so that MIX OUT is shown to have left MASTER IN.
  - **Why corrected:** (1) a press in the first block is not one (LP-04), so LOOP cannot hear MIX OUT from the first sample; MASTER IN's move keeps the mixer heard throughout instead. (2) With LOOP in the voice, MIX OUT into LOOP IN closes a loop through LOOP, and the voice's inputs after LOOP stop waiting (RT-38's rule): MIX OUT differed from its first sample (72 000 of 72 000 samples, the first run, [A57-evidence.txt](evidence/A57-evidence.txt) §1). LOOP is therefore out of the voice in both renders. That effect of RT-38's rule is reported to the owner (§16.10's results), not changed.
  - *Registered form, not run:* LOCAL into MASTER IN, and MIX OUT into LOOP IN, CAPTURE pressed at the first sample; MIX OUT the same samples as RT-24a's render from the first sample; LOOP running from the first block.

#### RT-38, restated (R3, approved)

**The owner's words:** "the first sample within 20 dB of the impulse-response peak, and the peak before twice the expected latency." "Clearly distinguish main-response arrival from the first mathematically nonzero sample."
- **Through the resonator, the assertion:** the main response arrives at exactly `late` (its first sample at least 0.1 × the peak, both sides' larger: DISPOSITIONS.md G9's proposal, which A56 measured at every rate), and the peak comes before `2 · late`.
- **Reported apart, as pre-ringing:** the first nonzero sample, its level under the peak, and where it comes within 60 dB.
- **Unchanged:** the five other paths, "exactly the latency", by the first nonzero sample.
- **The negative controls:** the same impulse, with channel 2's input read later by the probe: by one sample (the smallest excess delay), and by `late` samples (the double wait RT-38 guards against). The restated assertion must fail both at every rate.

#### RP-05's transitions, restored in explicit terms (R3, approved)

**The owner's words:** "Preserve the −60 dB tolerance, the 18 changes and the five sample rates." "Ensure the replacement oracle is sufficiently independent to detect alignment errors." "RP-05 is not qualified until the revised check has actually run successfully."
- **Unchanged:** the 18 changes of model and DISSOLVE's place, every 60 ms; DISSOLVE at its shortest time; Rings handing its input through; −60 dB of error energy against the signal; the five rates.
- **Compared at** VOICE WET's and VOICE BLEND's outputs, where alignment is decided, and at the master, the old check's point: computed from the oracle's VOICE BLEND output as the old check computed it (LEVEL as sent, `late` samples earlier: D4), the mixer at its defaults passing it bit for bit (MX-01).
- **The oracle computes, from what the test itself records:**
  - each aligned input's signal: its sources' outputs, as the live plan cables them, each sanitized, summed, times RD10's gate;
  - RINGS' output as RINGS IN's signal, `late` samples earlier (Rings handing its input through: the old oracle's model). It never reads RINGS' output;
  - each input's wait from the test's own reading of the rule (RT-38: `late` if it has cables and none comes from RINGS, VOICE WET, VOICE BLEND or after them; else 0), not from the engine's.
- **Taken from the engine** (values, not alignment): the live plan's cables, RD10's gate, and the alignment's crossfade weight while a wait changes. **VOICE WET's and VOICE BLEND's weights** are recorded where the engine computes them, before their wait, and delayed `late` samples by the test, as the old oracle did with its records: so a control that waits wrongly is an error too.
- **The negative controls:** the probe delays one waiting input by one sample (VOICE BLEND's DRY); and, apart, the test reads the weights one sample late. The check must fail each at all five rates.
- **Corrected before the assertion was committed (A57),** from the first runs ([A57-evidence.txt](evidence/A57-evidence.txt) §6):
  - **MIX at 0.5,** which the registration did not state. At MIX 1, DRY carries nothing, and the DRY control could not be seen. MIX 0.5 dilutes the wet's error at VOICE BLEND and the master by about 8 dB, so the master is also reported at MIX 1, as the old check computed it.
  - **The oracle's pass-through stages,** not listed. In the migrated patch, VOICE WET's output reaches VOICE BLEND's WET through ROOM's FILTER, DELAY and REVERB (ROOM off: each bypassed), and RINGS' output reaches VOICE WET's ENGINE through DISSOLVE B (off: bypassed). The oracle takes each as its input where it is heard. If one of them runs, or a source after the resonator is not modelled, the run counts as failed.
  - **The second control.** Weights read one sample late cannot reach −60 dB of error energy, because the weights glide (30 ms one-pole; 20 ms linear). Measured at VOICE WET: −67.4, −85.3, −59.0, −65.2 and −61.8 dB at the five rates, against the primary's −67.4, −165.4, −58.9, −65.0 and −61.7. At 48 kHz it shows, 80 dB above the primary, but 25 dB inside the bound. It stays reported, as the measure's resolution. **Restated:** the weights read without their wait, which is what a control that does not wait would give. Measured at VOICE WET: −44.3, −57.7, −44.8, −44.9 and −44.9 dB.
  - **What counts as detected:** at one of the three points, the control's error reaches −60 dB and stands at least 10 dB above the primary's there. This judges each control by its effect, as RT-24f's n1 and n2 are judged.
  - **Reported beside the primary:** how well "Rings handing its input through" holds (the model against RINGS' output, which the oracle does not use), and a replica: the oracle's RINGS IN fed to a RingsPath of the test's own, with the engine's parameters and rest, against RINGS' output.
- **Result (A57):** green at 44.1, 48, 96 and 192 kHz; **red at 88.2 kHz** (VOICE WET −58.9 dB, VOICE BLEND and the master −66.9). Both controls are detected at all five rates (DRY one sample late: −10.2 to −22.6 dB at VOICE BLEND; the weights without their wait: −44.3 to −57.7 dB at VOICE WET). The replica is exact (−300 dB) at all five. The 88.2 kHz error sits in the two changes that restart DISSOLVE A before the resonator: it rests, starts again empty, and steps from exact silence to its delayed signal at about 45.7 ms, a step the converters around the resonator band-limit and the pass-through model cannot follow. Not an alignment error (the replica is exact); classed **unresolved**. Changing the model, the tolerance or the points is the owner's (R3). Whether the old engine restarted DISSOLVE A in this sequence is rt01-10's hypothesis (b), for the historical engine. [A57-evidence.txt](evidence/A57-evidence.txt) §6 and §7. RP-05 is **not qualified**.

#### RT-01: six rows re-baselined (R3, partial)

- **Re-baselined:** the six rounding-level rows only (DISPOSITIONS.md G5).
- **Kept:** the oracle (`RoutingOracleDigests.inc`, byte for byte), its historical digests and A51's samples. The new digests go in a table of their own, which names the revision they were rendered at.
- **When:** last, after LOOP's start is settled. D7 is run again at that revision; a row re-baselines only if it is still rounding-level there.
- **Open, for musical acceptance:** rows 5, 6 and 10; row 10 also needs the historical investigation.
- **Unchanged:** Q5's decision. The compensated DP-3 and DP-8 stay new fixtures; their numerical result is no musical acceptance of other KORUPT configurations.
- **Result (A57):** D7 at `7cb0b8f` against A51's samples (90 of 90 as recorded): rows 0 to 4 and 8 still rounding-level at all three rates, so they re-baseline; 7, 9 and 11 exact; 5, 6 and 10 a change in sound. The 18 digests are in `tests/RoutingOracleA57.inc`, which names the revision; the oracle is unchanged. The suite reports the oracle for the six rows (0 of 3 rates) and checks the new table (3 of 3). The routing suite went from 9 to 3 failures, rows 5, 6 and 10; every other line is byte-identical ([A57-rt01.txt](evidence/A57-rt01.txt)).

#### D4: kept

LEVEL's current alignment stays. No DSP change for D4. D2's shared-voice deviation is accepted as a limitation of that comparison.

#### The historical engines (authorized; timeboxed)

**The owner's words:** "Do not re-baseline RQ-01, KI-01 or LI-01 based solely on inferred numerical differences." "Authorize one temporary isolated historical Git worktree, reused for the required revisions." "Verify historical builds against the registered digests before relying on their newly generated samples." "Timebox the initial historical investigation to approximately four working hours."
- **The worktree:** one, detached, outside the checkout, reused for each revision. Its build directory inside it, test targets only (never a plug-in or app target, never `cmake --build .`), with the project's pinned JUCE and eurorack sources. Disk: at most 10 GiB, measured.
- **Its own edits** (dump modes, probes) are saved as patch files in the checkout before each switch. Its evidence is written to the checkout, under new folder names. It is removed with a plain `git worktree remove` once the evidence is preserved and no process uses it.

| Comparison | Historical engine | Its digests' commit | Measured |
|---|---|---|---|
| RQ-01 (3 configurations) | `488987a` | `e15f3dc` | D7's measures (§16.3), at the four rates |
| KI-01 (19) | `e33e4d3` | `ddc9961` | the same, at the three rates |
| LI-01 (38 unresolved, and the 22 that differ with and without the clamp, compared unclamped) | `f273d37` | `f3f379b` | the same |
| RT-01 row 10 (rt01-10) | A51's engine (`7acef6b`) | row 10's, `9a0dbf2` (A9); A51's sha256 | probes at the first divergent transition |

- **Verification first.**
  - RQ-01, KI-01 and LI-01: `git diff <engine> <digests' commit> -- src/` must be empty, and the historical binary must pass its own digest check.
  - rt01-10: row 10's digest was rendered at `9a0dbf2` (A9), so no source diff applies. The worktree's binary (built at `7acef6b`, A51's commit) must reproduce row 10's registered digest, and its dumps A51's sha256 (A51-oracle-renders.txt).
  - Every dump is checked against its registered digest before it is written. A dump that does not match is not used.
- **The new engine's side:** the same configurations, rendered by today's binaries in the same file format. They are compared by `tools/d7_measures.py`.
- **A rounding-level result reclassifies a line; it re-baselines nothing.** RQ-01, KI-01 and LI-01 are reported with a recommendation, for the owner.
- **rt01-10, before any probe run:**
  - the mapping of the old engine's points (after VOICE IN, after LOOP, after KORUPT, the resonator's excitation, the wet, VOICE OUT) to today's ports;
  - the competing explanations and what each predicts at the first divergent transition (0.6 s):
    - (a) RD10's transition against A2's crossfade: the first divergence within that transition's 5 ms, then decaying;
    - (b) D3's rest: the first divergence where a processor starts again;
    - (c) a control or trim the migration sets (`wetA`, `wetB`, VOICE WET's LEVEL): a gain-like difference from the first move into that place, persisting while it holds;
    - (d) DISSOLVE's state split between A and B: the first divergence where DISSOLVE B starts (2.005 s), not at 0.6 s.
  - **The method:** the mapped points must agree to rounding before 0.6 s. They are walked in signal-flow order to the first that diverges, and when. A probed historical build must still reproduce row 10's digest. Then one controlled experiment for each explanation still standing, each printing proof that its intervention landed (L40).
- **rt01-6, where useful:** the same probes, to check A56's cause (C) against the historical engine. Sensitivity in the new engine alone is no proof of the historical cause.
- **The timebox:** about four working hours from the first historical build, logged. What is still unexplained then is reported with its evidence and a recommendation.
- **Result (A57)** ([A57-historical/](evidence/A57-historical/README.txt); every historical binary passed its own digest check, and every historical dump matched its registered digest as it was written):
  - **RQ-01:** its 3 configurations at the four rates against `488987a`'s own samples: 12 of 12 rounding-level (−147.8 to −151.9 dB re signal, lag 0, no window over −60 dB).
  - **KI-01:** its 19 configurations at the three rates against `e33e4d3`'s: 57 of 57 rounding-level (−133.1 to −170.1 dB).
  - **LI-01:** its 42 differing configurations, and configuration 0 as the control, against `f273d37`'s:
    - unclamped (RD12's limit off, the probe's build): 114 rounding-level (−132.6 to −175.0 dB) and 15 exact, of 129;
    - clamped (the product's ±4): 102 rounding-level, 3 exact (the control) and **20 changes in sound**, of 125: configurations 35, 40, 45, 50, 57 and 62 at the three rates, and 52 at 44.1 and 48 kHz, all KORUPT on; residual −36.1 to −81.5 dB.
    
    So **RD12's clamp is LI-01's only change in sound**; its other differences are rounding-level.
  - **rt01-10** (48 kHz; the probed historical build reproduced row 10's digest and A51's sha256 first):
    - The mapped points are bit-identical or rounding-level until 0.5973 s, the block of the first move (DISSOLVE INSTEAD). There RINGS IN, ROOM's input and VOICE OUT diverge at the same sample, RINGS OUT 24 samples later. KORUPT IN never differs.
    - At that move, A51's engine kept RINGS running on the fading excitation until 0.876 s (A2's 30 ms crossfade); today's rests it at 0.603 s, after RD10's 5 ms fade-out (D3). At the next move RINGS starts again at 1.2960 s in A51's engine and 1.3013 s in today's: RD10 adopts the plan one block later.
    - **The controls, each printing that it landed (L40):**
      - (a) RINGS IN replaced by A51's: RINGS OUT −14.1 dB re its RMS;
      - (c) the moves that restart RINGS one block earlier: −11.3 dB;
      - (a) and (c) together: RINGS IN and OUT bit-identical over 1.296 to 4.10 s;
      - (r) ROOM's FILTER IN replaced by A51's: the master below −60 dB from 0 to 2.7 s.
    - Experiment (b) (RINGS kept heard by a muted cable) did not land: RD10 adopts the plan after its fade whatever hears RINGS, so its restart stayed at 1.3013 s and the render was unchanged. It is recorded as a null that excludes nothing, and was replaced by (c).
    - **Cause, MEASURED** at 48 kHz from 0 to 4.1 s: the moves' transitions, where RD10's transition and D3's rest replace A2's crossfade. The differences that persist between moves are carried by memory: RINGS' resonance after it starts again, and ROOM's DELAY and REVERB.
    - **The explanations:**
      - (a) holds for the first divergence;
      - (b) is part of the mechanism: RINGS rests 273 ms earlier and starts one block later;
      - (c) is excluded where controlled: with A51's inputs, RINGS and the master are A51's, so no gain or control differs;
      - (d) is excluded: the first divergence is at 0.597 s, not 2.005 s.
    - **Not measured:** 4.8 s on (the restart there was not aligned) and 44.1 and 96 kHz. The same mechanism there is INFERRED.
    - **Class: intentional architectural change**, as rows 5 and 6. Given A51's inputs and start, RINGS, ROOM and KORUPT give A51's samples, so no module's DSP differs. **Row 10 stays open for musical acceptance.**
  - **rt01-6, cause (C), against the historical engine:**
    - KORUPT IN differs from A51's only in the swap's two transitions (2.0 to 2.2 s and 4.0 to 4.2 s).
    - KORUPT's output (with A31's trim) differs from 2.0 s to the end while its input is identical.
    - With A51's KORUPT IN, KORUPT's output, ROOM's input and the master are A51's throughout (below −60 dB; ROOM's input bit-identical).
    - **(C) confirmed.**
  - **Recommendation, for the owner (R3; nothing re-baselined here):** re-baseline RQ-01's 3 and KI-01's 19 configurations, and LI-01's except the 7 RD12 decides, keeping the historical digests and tables beside the new ones. LI-01's 7 follow RD12's decision. *Decided (A58): re-baselined where measured at 12, §16.11.*
  - **The worktree:** removed at 12:17 CST by the system clock (the first historical configure was at 11:58), with a plain `git worktree remove`. Before that, its local patch was reverted (the patch is committed), it was clean, and the in-use check was CLEAR. Its build went with it. The evidence is in the checkout (`78dac34`); the dumps and binaries stay in the session's scratch, regenerable from the commits and patches. The timebox was not reached.

#### RD12: internal audio headroom (investigation; production unchanged)

**The owner's words:** "The explicit-routing architecture should not introduce unnecessary signal clipping merely because formerly internal paths became cables." "Do not introduce exceptional hidden routing or per-module clamp workarounds."
- **The variation:** in the probe's builds only, the limit on an audio cable's read becomes a value the test sets. The product's builds keep the constant ±4, sample for sample. The limits: 4, 6, 8, 12, 16, and none (non-finite to 0 only), for reference.
- **CV and trigger inputs keep ±4** in every variant: audio protection and control handling are reported apart.
- **Written before the measurements:** RT-16's maximum reachable drive (A24's analysis), restated for explicit routing: the paths that were VOICE's internals, fan-in (four cables into one input), and the feedback paths through LOOP IN.
- **Measured at each limit:**
  - each wire's peak, and the reads at the limit (clamp events), for RT-01's configurations, the 14 demo patches, LI-01's 60 renders and the feedback patches (RT-07's DP-9, the cables-only loop, H7's topology on its development signals);
  - finite samples; the master never above the ceiling; PANIC's exact silence (RT-12, RT-40); A30's runaway control still flagged;
  - the real-time cost;
  - LI-01's affected renders against the historical engine's samples (above), and a representative musical example per path, level-matched.
- **The proposal:** the smallest limit at which no legitimate musical signal of that corpus reaches it, with every protection above holding. It is proposed to the owner as an R3 decision; production does not change until then.

**RT-16's maximum reachable drive, restated for explicit routing** (A57; written before any measurement at another limit; L is the limit on an audio cable's read):
1. **One cable:** an audio input reads at most L in magnitude from each cable, and 0 for a non-finite sample.
   - **Fan-in:** an input sums at most four cables (`kMaxFanIn`), then RD10's gate (at most 1). So any audio input, from any patch, reads at most 4L: 16 (+24.1 dBFS) at L = 4 and 64 (+36.1 dBFS) at 16. With no limit, the routing bounds nothing; only the sources and the processors do.
2. **The voice's former internal paths,** now cables, are each read at L. Before Stage 2 they were P1's arithmetic, not limited. The registered levels on them (A24, REPORTED from LQ-12 and KORUPT.md §10):
   - DISSOLVE alone up to +16.5 dBFS RMS. That is above 4 (+12.0 dBFS), so the limit is reachable from DISSOLVE's output.
   - KORUPT into the resonator, 16 to 24 dB above the radio's staging.
   - VOICE WET at its largest LEVEL (1.39): its output reaches 4 × 1.39 = 5.56 where its input is at the limit (A56).
   - A56 measured reads beyond ±4 on three of these paths, all with KORUPT on (DISPOSITIONS.md G4): DISSOLVE into VOICE WET's ENGINE, REFERENCE into its REFERENCE input, and DISSOLVE into RINGS.
3. **Downstream of a larger limit,** a processor receives up to 4L. How each processor behaves with more input:
   - DISSOLVE's regeneration, ROOM's DELAY feedback and KORUPT's transfer saturate (tanh).
   - RINGS' resonator, ROOM's FILTER and its REVERB scale with their input.
   
   No processor's DSP changes. RP-21's qualified ranges are not extended by this investigation, and the corpus decides what level is legitimate; it is not assumed.
4. **Feedback** is possible only through LOOP IN (§4, RT-06). LOOP's output is silent while it captures, and LOOP does not hear its input while it plays (A42). So no loop accumulates within a cycle; across cycles, RT-07's statistic judges it.
   - The limit bounds each wire of a runaway loop at L. With a larger L, a runaway grows larger before it is bounded. With none, only the processors' saturation bounds it, or a non-finite sample read as 0.
   - **A30's runaway control** (×40 at LOOP IN) must be flagged at every limit: by the statistic, by a non-finite sample, or by a wire at the limit. Which one flags it is reported. RT-07's "below RD12's clamp" is read at each limit as below L.
5. **The master** reads at most 4L at MASTER IN, times 2 · LEVEL² (at most 2), then `kCeiling · tanh (x / kCeiling)`. It is never above 0.89 and finite for any finite input, whatever L, and a non-finite read is 0 at any limit. PANIC silences the sources and clears the processors' state (RT-12, RT-40). Neither depends on L by construction; both are measured anyway.
6. **CV and trigger inputs** are read at ±4 in every variant (`cable`'s control branch). That is a limit on control values, not on audio. It is unchanged, and reported apart.
7. **One limit for every audio cable.** No per-module, per-path or hidden exception (the owner's words).

**Predictions (written before the measurements):**
- **At 4:** A56's reads beyond the limit, and LI-01's 20 changes in sound against the historical engine.
- **At a limit above the corpus's largest legitimate read:** no read beyond it, and LI-01 rounding-level against the historical engine. A56 found the 8 renders the clamp alone changed exact at ±16.

**Legitimate** means the corpus without A30's two positive controls, which exist to be flagged.

**The proposal** is the smallest such limit among 6, 8, 12 and 16 with every protection holding. If there is none, the evidence is reported without a proposal.

**The instrument:**
- A census in the probe's build only (`Engine::census`, off by default, so no other test counts). For each audio input: its largest cable value before the limit, the cable reads beyond it, its non-finite reads, and its summed read's peak.
- One report mode, `wildband_routing_tests --rd12`, which renders the corpus at each limit and prints them. Every render's master is checked finite and at most the ceiling.
- LI-01's renders against the historical samples are compared by `tools/d7_measures.py`, from `wildband_loop_integration_probe`'s dumps at each limit.

**Result (A57; [A57-rd12.txt](evidence/A57-rd12.txt), probe builds only):**
- **The corpus** (98 renders at 48 kHz: RT-01's 12, DISSOLVE's four places, the 14 demo patches and LI-01's 68; "60" above was a miscount). Its largest legitimate read is 8.946, at `voice_wet.reference_in` (LI-01 61). Reads beyond the limit:
  - at 4: 223 562 reads, in 34 renders, on six inputs;
  - at 6: 12 043, in 14;
  - at 8: 612, in 3, all at `voice_wet.reference_in`;
  - at 12, 16 and none: 0.
  
  Nothing non-finite, and every master finite and at most the ceiling, at every limit.
- **LI-01's seven configurations against the historical engine** (21 renders):
  - 4: 20 changes in sound;
  - 6: 10;
  - 8: none (19 rounding-level, worst −97.5 dB re signal; 2 exact);
  - 12 and 16: none (worst −132.6 dB).
  
  The predictions held.
- **Feedback,** at every limit:
  - RT-07's 16 legitimate configurations, H7's development topology included, are within its criteria, with every statistic identical across limits.
  - Both of A30's controls are flagged by the statistic. Control 2 is also flagged by its wires at the limit at 4, 6 and 8.
  - PANIC: 0 failed.
- **H7 (for A47):** at the fixture at 4, `voice_wet.reference_in` reads 4.72. That is the voice's dry reference, outside the loop: 4 872 reads beyond ±4, none from 6 up. Its RT-07 statistic is the same at every limit, so no limit changes H7's development behaviour as RT-07 judges it.
- **Real time:** the 98 renders, serial, twice: 8.42 to 8.57 s at 4, 12 and none. The limits differ by less than the repetitions.
- **Proposed (R3): 12,** by the rule above. 12 is the smallest point of the registered grid that meets it; any limit above 8.946 would.
  - 8 restores LI-01's sound, but three legitimate renders still reach it.
  - **What a larger limit changes (corrected after `db9737e`,** which said "a runaway's wires reach L before the limit bounds them": point 4's expectation, not a measurement):
    - **The limit never bounded control 2's loop.** Its wires' peak (8.787) and its statistic (+1.132 dB) are the same at every limit, none included; a processor holds it. A30's "held at RD12's clamp" was wrong for the same reason (corrected in A30's row).
    - **From 12 up, no control reaches the limit,** so RT-07's "wires at the limit" criterion is not exercised there. Control 2 is then caught by the statistic alone, 0.13 dB over its +1 dB threshold. At 4, 6 and 8 the wires also flag it.
    - Control 2 reads 13.8 at MASTER IN at 12 and with none; the master stays finite and under its ceiling.
  - **Fan-in, measured:** the corpus's inputs read at most two cables (KORUPT IN's two in "WILDBAND", and five other inputs in a few renders), summed at most 0.742 in the renders and 2.361 in the feedback configurations (H7's LOOP IN). So 4L is a bound from the routing, not a level the corpus reaches.
  - **What a decision of 12 would move:**
    - RT-01: of the 36 renders (12 rows, 3 rates), only row 10's three differ between ±4 and 12. The six rounding-level rows are byte-identical, so their re-baseline does not depend on RD12.
    - LI-01: 30 of its 204 renders (13 configurations) differ between ±4 and 12: the seven configurations that change in sound and six whose difference is below hearing. LI-01's re-baseline should follow RD12's decision, or be done twice.
    - RQ-01's and KI-01's renders were not in the census. Whether they move at 12 is not measured.
  - Production stays at ±4 until the owner decides. *Decided (A58): 12 for audio cable reads, §16.11.*

#### A47: H1 to H6 re-registered (R3, approved)

DISPOSITIONS.md §5's table is the re-registration, with these changes:
- **H1 and H3 (multiple cables into one input):** removing one cable removes its contribution. While it is removed, the input hears exactly the sum of its remaining cables, which is exact zeros only if none remains. Restored, the removed cable's source comes back exactly once, on top of the others.
- **H1, H3, H4 and H6 judged by the restated RT-24f:** RT-08's bounds where no processor becomes active again; the equivalent cold start and the input guard where one does (H4 (iv) included).
- **H7:** topology and criteria unchanged. If an authorized staging or clamp change (RD12) alters its development behaviour, that is documented before qualification.
- **The harness** is written after this registration, on development signals only (§12.5, §13.5, seed 12345), with its negative controls. §14.2's held-out values are entered last, in their own commit, before a candidate is sealed. Their first run is the qualification.

**Addendum (A57; registered before the harness's code):**
- **H3's instants.** H3 is now a plan change: the return cable is removed and restored. So it takes §14.2's plan-change timings, as H1 does, not the 20 ms switch's. H5's PANIC during H3's change comes at the plan-change instants (in RD10's fade-out, and apart in its fade-in). The switch's timings stay for H2 alone.
- **A row with one change** (no second change in its fade): the reverse follows 0.5 s later, at the same offset from its control tick, and is judged as a change of its own. So H1's and H3's cables are removed and restored, H4's inserts swapped in and out, in every row.
- **A change and its reverse (a pair)** is judged as one change, from the first:
  - the measure's window is the 40 ms from the first change; its steady references are the 100 ms before the first and the 100 ms from 60 ms after the second.
  - **What the engine adopts decides the class,** not what was requested. RD10: a reverse arriving in the first change's fade-out replaces the plan waited for, so the plan in between is never adopted. One arriving in its fade-in follows that plan, adopted.
  - A processor heard before and after the pair is **active again** where the plan the engine adopted in between does not hear it. The harness reads the adopted plan through the probe, and prints, row by row, whether the plan in between was adopted and which branch judged the change.
  - No processor active again: RT-08's bounds. One active again: the restated RT-24f. Its equivalent cold start, for a pair, holds the plan in between from the start and requests the final plan at the sample where the measured render requests it. The input guard runs from that plan's adoption.
- **Inputs with more than one cable (H1, H3).** In "WILDBAND", KORUPT IN reads two cables: the excitation (RADIO) and LOOP OUT, since LOOP's place comes before KORUPT's (`migration::build`; RD12's census counts two cables there, [A57-rd12.txt](evidence/A57-rd12.txt)). The harness prints the cables it removes.
  - Removing one, the input hears exactly the other's source; restored, the removed source comes back exactly once, on top.
  - **Its control:** the same identity, computed as if the removed cable still contributed, must fail.
- **One table of sets drives one judge.**
  - Each row gives the signals, the block size, the change instants, the rate, KORUPT on or off, and the seed. The held-out rows are added in their own commit, with no change to code.
  - The development rows cover every shape §14.2 names, with values of their own, none of §14.2's: a change off the control tick, a reverse in the fade-out, a reverse in the fade-in, H2's switch reversed mid-fade and once faded, odd block sizes, a two-tone radio, the three rates.
  - `--qualify` with no held-out rows entered says so and fails; it never passes.
- **Every control shown firing on development signals before held-out entry:**
  - the instant step for H1, H3 and H4;
  - RT-24f's (n1) and (n2) where a processor is active again;
  - RT-08c's;
  - RT-07's control 1 on H7's topology;
  - the multi-cable identity's.
  
  A control not met invalidates its set (§14.3).

**Result (A57, development rows only; nothing held out entered or run)** ([A57-a47-dev.txt](evidence/A57-a47-dev.txt), at `7cb0b8f`):
- **Calibration:** on RT-24f's and RT-18f's own cases, the judge gives the original tests' figures where they overlap. It also judges the right side and LOOP playing, which those tests do not: RT-24f's case is +2.47 dB on the right, in its cold start as well, and KORUPT switched back on with LOOP playing is 1.12 ×.
- **The development rows:** 351 checks, 86 failed. H5, H6 and H7 pass (32, 48, 13). The identity passes 70 of 72. RT-08's branch fails 43 of 78, RT-24f's 27 of 30, H2 10 of 57, RT-08c 2 of 5.
- **Not every control fires, so held-out entry waits:**
  - the instant step is met in 39 of 78: for deep changes the voice smooths the un-faded step below 1.1 × before the master, or no path reaches it within 40 ms;
  - RT-24f's (n1) is short in 23 of 30;
  - the multi-cable identity's control cannot fail in H3, since D3 stops the removed source.
  
  The points that need the owner's decision first are in the evidence's §6, gathered as DISPOSITIONS.md §6, item 15. Among them: RT-08a's "vacuous" treatment for the instant control and (n1), and H2's pair measure, which judges an on-state against off-state steadies.
- **Findings kept visible:**
  - ROOM's FILTER IN or DELAY IN removed: +0.76 dB on the left;
  - the input guard at 1.19 to 1.44 × in the KORUPT-on rows;
  - 15 of RT-08c's 256 cycles with the mix silent throughout, cause not yet isolated. Without them there is no accumulation.


- **Two lessons,** in the private engineering retrospective:
  - a diagnostic must show that its intervention reaches the hypothesized mechanism; a null result without a control excludes nothing;
  - an artifact is immutable once its checksum is recorded; a revision gets a distinct versioned file name.
  
  The corrections and historical checksums stay; missing copies are not reconstructed.
- **UI-12's standalone checks** are prepared for the next hands-off window, built and not run: operation, state restoration, ROOM's mixed state, and the independent bypass controls.
  - **Prepared (A57):** `SettingsCheck`'s UI-12 cases, on the standalone's own window (`MainComponent`). (a) the seven controls visible; (b) shown after WILDBAND, NEW and CLEAR, then edited, saved and reopened: the same patch exactly, the engine handed it, nothing left to save; (c) and (d) each control changes only its own setting, keeps the patch explicit, reaches the engine and marks the settings to save, and 20 moves of a wet amount or LEVEL leave the cables unchanged; (e) ROOM's mixed state, by StateCheck's sequence of presses. Built, not run: they run with `tools/run_window_checks.sh` in the next window.

#### Order

1. This registration.
2. RT-24b, RT-38 and RT-24f restated, each with its controls; LOOP's start, and its fix if it is a regression.
3. RP-05's oracle, with its control.
4. The historical engines (timeboxed).
5. RD12's investigation.
6. A47's harness, development only.
7. UI-12's window checks, prepared.
8. RT-01's six rows, after D7 again.
9. The full suite on the final code revision; the matrix, the documents, the draft PR and the report.

### 16.11 The owner's R3 decisions after A57, and the fourth candidate (2026-12-08, A58)

**The owner's words:**
- "Approve RD12 at ±12 for audio cable reads. Retain existing CV/trigger limits, finite-value safeguards, feedback protections, PANIC and master protection."
- "Approve RQ-01, KI-01 and LI-01 re-baselines where the measured evidence establishes numerical equivalence at the chosen limit. Preserve the historical digest tables. Do not silently accept additional differences."
- "RT-01 rows 5, 6 and 10 remain pending my manual audition."
- "Keep RP-05 at 88.2 kHz unresolved. Do not create another historical worktree to investigate it at this stage."
- "Defer A47 item 15. Do not enter or consume held-out fixtures. This audition is not formal qualification."
- "Authorization to seal applies only to this audition build. No production installation, merge or release."
- "Do not generate listening packs, persistent diagnostic audio renders, additional archives or historical builds. Automated tests may process audio in memory."

**RD12, as built** (`123f6e6`):
- `Engine::cable` limits an audio cable's read to ±`kAudioCableLimit`, which is 12. A CV or trigger cable's read stays at ±4, and a non-finite sample reads 0 at any limit.
- The engine's own inputs (MIC, LOCAL and the host's) keep `sanitize`'s ±4.
- The probe's variable `cableLimit` defaults to the product's limit.
- Test-first: `rd12Limit` (`--a58`) failed 2 of 4 checks at 4 and passes 4 of 4 at 12.
- RT-07 keeps its stricter test of the loop's wires, "below 4". The master's ceiling, PANIC, the refused loops and A30's controls are unchanged.

**The re-baselines** ([A58-rebaseline.txt](evidence/A58-rebaseline.txt)):
- **Method:** each suite at 12 hashed, in memory, every render whose digest moved, and wrote no audio. Every such render is byte-identical to a render A57 measured rounding-level against its historical engine. The hashes were 12 of 12 for RQ-01, 57 of 57 for KI-01, and 114 of 114 of LI-01's whole renders (against A57's unclamped set).
- **Re-baselined:** exactly those renders, in tables of their own (`kBaselineA58`, `kBeforeA58`, `kPlainA58`). The configurations whose digests moved are exactly the listed ones: RQ-01's 3, KI-01's 19 and LI-01's 38.
- **Kept:** the historical tables, byte for byte. They are still reported.
- **Measured at 12, not before:** RQ-01's and KI-01's renders are the same at ±4 and at 12.
- **Not re-baselined: LI-01's renders with PANIC and from PANIC on.** A57 measured whole renders only, and a historical build is not made. LI-01's combined check is split into three, whole, PANIC and tail, so that what is re-baselined shows apart. Its 15 PANIC and tail lines stay red: 30 of 68 identical at each rate.
  - LI-01's control "a loop heard (N changed the output)" compares against `kPanic` with `!=`. For those 38 configurations it passes whatever the loop does. This is recorded, not changed.
- **Wording:** the MIC check no longer calls MIC's sanitizing "as a cable", and RT-07's message no longer calls 4 "RD12's clamp".

**The regression checks after the change:** the full suite at `123f6e6` ([A58-ctest.txt](evidence/A58-ctest.txt)), 13 of 16 passing.
- **Green now:** RQ-01 (86 checks, 0 failed) and KI-01 (35, 0 failed). LI-01's "CAPTURE, then CLEAR" also passes.
- **19 lines red, none new:**
  - RP-05 at 88.2 kHz (1);
  - RT-01's rows 5, 6 and 10 (3);
  - LI-01's PANIC and tail lines (15): the same checks as at A57, 30 of 68 at each rate at 12 against 27 to 29 at ±4.
- The six RT-01 rows re-baselined in A57 still pass at 12, and RT-07's loop wires stay below 4 (largest 0.511).
- A57's final run had 30 lines red. They are compared line by line in the evidence's section 3.

**Kept open:**
- RT-01's rows 5, 6 and 10 wait on the owner's audition, and their three lines stay red.
- RP-05 at 88.2 kHz stays unresolved.
- A47's item 15 is deferred: nothing held out is entered or run, and RT-13 is not run.

**The candidate:**
- `auditions/p2-routing-4`, sealed by `tools/make_candidate.sh` from the commit that records this section. Its guide is [ROUTING-AUDITION.md](ROUTING-AUDITION.md).
- `make_candidate.sh` no longer writes audio renders into a candidate.
- A musical audition build, not qualification. Nothing is installed, merged or released.
- **Sealed** from `12a10f6`: 139 files, SHA256SUMS verified; the app, the AU and the VST3 each carry that commit and pass `codesign --verify --deep`; no audio file in it.
- **The window checks, run against the candidate's own build** ([A58-window.txt](evidence/A58-window.txt)): EditorCheck 31, DepthCheck 33 and SettingsCheck 123 checks (UI-12 (a) to (e) among them), and RT-41 with `p2-routing-3`'s standalone (3 checks), each with 0 failed. This closes A57's "built, not run".

### 16.12 The owner's audition of `p2-routing-4`, and what followed (2026-12-09, A59)

**Decided since:** the questions of "For the owner" below were answered on 2026-12-09. The answers, and what was built for them, are §16.13 (A60). This section is kept as it was written.

**The verdict, in the owner's words:** "The verdict is conditional acceptance of the routing architecture, not acceptance of P2 as complete." "Record these as owner audition dispositions. Do not treat subjective acceptance as proof of numerical equivalence or full qualification."

**The candidate:** `auditions/p2-routing-4`, sealed from `12a10f6`; the standalone, by hand. It is unchanged: its 139 files verify against its own `SHA256SUMS`, checked again on 2026-12-09 after every build and run of this work. Four `.DS_Store` files in its folders are dated 2026-12-09 17:38, before this work began; they are Finder's, and the seal does not count them.

#### The dispositions

| Item | The owner | What that settles, and what it does not |
|---|---|---|
| Default instrument and explicit patching | **PASS** | By hand and ear |
| RT-01 row 5 | **PASS** | By ear. Its numerical line stays red: no R3 restates it |
| RT-01 row 6 | **PASS** | The same |
| KORUPT, and RD12's revised audio clamp (±12) | **PASS** | By ear |
| LOOP's start and restart | **PASS** | By ear |
| Feedback and PANIC | **PASS** | By hand. LI-01's PANIC and tail comparisons stay unmeasured |
| State restoration | **PASS** | In the standalone |
| RT-01 row 10 | "remains a concern" | Open. Red |
| The development controls (UI-12) | "failed their audition" | Open. They are development UI; the automated UI-12 checks pass, which is not the same thing |
| RP-05 at 88.2 kHz | "was not tested" | Open. Red |
| Overall | "Overall musical acceptance remains conditional" | Not qualification, not a release decision |

The disposition matrix's rows are updated in [DISPOSITIONS.md](DISPOSITIONS.md), §8.

#### 1. MIX, VOICE and REFERENCE

- **MIX is a UX clarification, not a defect.** The owner's words, after the investigation began: "It was a user misunderstanding of the current signal topology, not an established DSP defect." "Do not redesign the MIX behavior or VOICE architecture to address the original report. Preserve the current behavior, document the explanation and record the finding as a UX clarification."
- **What was established** is in [VOICE.md](VOICE.md), §3: MIX is VOICE's dry/wet, exact at both ends in WILDBAND and in NEW; it has nothing to act on where no cable passes through VOICE; not a regression (RT-43, 8 checks).
- **VOICE as built, and a naming proposal** for the control-contract review: [VOICE.md](VOICE.md), §1, §2 and §5. No DSP is changed.
- **REFERENCE's silence is expected** from the cables and MODE: [VOICE.md](VOICE.md), §4 (RT-44, 5 checks). It is development-only and is kept while the tests use it.
- **One wording corrected:** the hint under the field named RESONATOR IN for VOICE's IN.
- RT-43 and RT-44 describe the engine as built. They passed when written, because nothing was changed: they are records of behaviour, not tests written first.

#### 2. LOOP's OVERDUB

Ported and built test-first: [LOOP.md](../p1/LOOP.md), §11 (the audit of the original, N5, LP-15, LI-11, LI-12, LQ-01 (8), the questions LD12 to LD16 and the parity table).

#### 3. KORUPT's output levels (measured; a decision for the owner, nothing changed)

**The owner's words:** "The owner confirms that MIXED is noticeably louder than the individual outputs." "Do not silently migrate saved mixer levels or compensate by modifying unrelated downstream processors."

**Measured** in memory, 30 cases ([A59-korupt-levels.txt](evidence/A59-korupt-levels.txt); `build/wildband_routing_tests --korupt-levels`): five inputs from −23 to −3 dBFS RMS, six settings of KORUPT, at each output.

| Output | RMS, dBFS | Peak, dBFS | Depends on the input's level | Depends on LEVEL, SQUARE, OSC, SUB |
|---|---|---|---|---|
| SQUARE, OSC, SUB | −18.1 to −18.0 | −17.3 | No | No: they are the raw voices (RD13) at A31's −18 dB |
| MIXED | −0.9 to +2.5 | +2.3 to +2.7 | No | Yes, within that range |

- **MIXED is 17.1 to 20.5 dB above the loudest single voice output.** 18.0 dB of that is the trim the three carry and MIXED does not (Q5). The rest is MIXED's own sum.
- **MIXED's level does not follow its input:** a −23 dBFS radio and a −3 dBFS one give the same MIXED. KORUPT's voices are generated.
- **MIXED peaks above full scale** at its socket, in every case.
- **RD12 does not act on it:** a cable's limit, ±12, is 18.9 dB above MIXED's largest peak.
- **At the master** (computed from the engine's laws, not measured): with the channel's LEVEL at its default (0.75, unity; pan centre is unity) and the master's LEVEL at its default (0.5, −6 dB), MIXED alone reaches the ceiling at about −3.4 dBFS peak, where the ceiling's curve already takes about 1.5 dB off. With the master's LEVEL at unity it would reach it at +2.6 dBFS, 3.6 dB over the ceiling's −1 dBFS. One voice output arrives about 20 dB lower and the ceiling does not touch it.

**A policy, for the owner.** The consistent rule would be: *an audio output meant for a mixer channel sits at one nominal level, the voices' −18 dBFS RMS.* MIXED is the one output that breaks it, by Q5, because the accepted sound is made with MIXED at that level: in WILDBAND it feeds VOICE IN (the dry), DISSOLVE A and through it RESONATOR, and REFERENCE.

| | Policy | Cost |
|---|---|---|
| **K1** | **Keep Q5; name the two levels.** The port inventory says SQUARE, OSC and SUB are at the nominal level and MIXED at "through" level. The guide says: MIXED straight into the mixer wants its channel's LEVEL near 0.27, where the voices sit at 0.75 (Q5's compensated fixtures) | Nothing changes. MIXED stays loud at the mixer until the fader is moved |
| **K2** | **One level at the socket:** MIXED takes A31's trim too | Reverses Q5 (R3). Every patch where MIXED feeds a processor changes. In WILDBAND the dry, DISSOLVE A, RESONATOR and REFERENCE are all driven 18 dB lower, which Q5's own measurement found is not compensable downstream. WILDBAND's accepted sound changes |
| **K3** | **A second socket:** MIXED as it is, and beside it the same signal at the nominal level | One more port (its ID at the end of the list). No existing patch or saved level changes |
| K4 | Raise the three voices to MIXED's level | Not proposed: A31 was decided against exactly that |

- **Recommended: K1 now, and K3 if MIXED is wanted on the mixer beside its own voices without a trip to the fader.** K2 is the only one that changes the accepted sound.
- **No code is changed, no saved level is migrated, and nothing downstream is touched.**

#### 4. The patch field's gestures (PG-01 to PG-11)

**The owner's words:** "Cable creation and disconnection must work from either endpoint."

**The rules** (`src/PatchEdit.h`, without JUCE, as `src/LoopEdit.h` is):

| Gesture | Where | Result |
|---|---|---|
| Click | A cable | Selects it |
| Click | A socket with cables | Selects the cable on top at it; again, the next one down, and around |
| Click | A free socket; empty space | Nothing; deselects |
| Drag | From a free socket, output or input | A new cable from it |
| Drag | From a socket with cables | Picks up the selected cable if it ends there, else the one on top, by that end |
| Shift-drag | From a socket with cables | A new cable beside them |
| Release | On a socket | The cable is made, or moved there with its depth. Its input end on a taken input replaces what is in it, or with Shift (audio) is summed, up to four (RD7) |
| Release | On a socket `Graph::check` refuses | Nothing changes, and a carried cable stays where it was. The status line says why |
| Release | On the cable's own socket | Nothing |
| Release | In empty space | A carried cable is removed. A new one is nothing |
| Escape | During a press or a drag | Cancelled; nothing changes |
| Double-click | A cable | Removes it |

**What changes for the hand, against `p2-routing-4`:**

1. A cable can be started from an input.
2. A cable can be picked up by its output end, and moved to another output.
3. **A plain drag from an output that already has a cable now carries that cable.** Before, it always started another. To add one: Shift-drag, or start from the free input.
4. **Nothing is unplugged during a drag.** Before, picking a cable up removed it at once, so a move was two changes and two fades; it is one. A release on a socket that refuses the cable used to lose it; it now stays.
5. Escape cancels.
6. A click on a socket with several cables steps through them.
7. A cable pulled out says so in the status line.

**Kept:** signal types, the loop rule and LOOP's input (RD8), fan-in, depth, a cable's identity by both its ends, the transition and its fade (`editPatch`), and what is saved. All are `Graph`'s and the shells', which the gestures only call (PG-08, PG-10). A moved cable goes to the end of the list and is drawn on top, as before.

| ID | Requirement | Where | Result |
|---|---|---|---|
| PG-01 | A new cable from either end; the same graph either way | `wildband_patch_edit_tests` | pass |
| PG-02 | A cable moved by either end, its depth kept; put back, nothing | same | pass |
| PG-03 | Pulled out from either end, and only it | same | pass |
| PG-04 | Shift: a second cable from an output, a second into an audio input; replace or sum at the release; the fifth, and a control input's second, refused | same | pass |
| PG-05 | Escape, pending or carried, from each end | same | pass |
| PG-06 | Double-click | same | pass |
| PG-07 | Selection at a socket with several cables; which one a drag carries | same | pass |
| PG-08 | Each refusal of `Graph::check` stands from either end and changes nothing; a move is judged on the patch without the cable moved | same | pass |
| PG-09 | What a drag offers is what its release does, for every socket (1464 releases) | same | pass |
| PG-10 | No gesture changes the patch before its release; each leaves a patch that builds in another order (A1) | same | pass |
| PG-11 | In the windows: the standalone's (a new cable from an input, a move by the output end, Escape through the window, a pull-out) and the plug-in's editor (a plain drag from an occupied output carries; Shift adds) | `wildband_depth_check` 4b; `wildband_state_check`; EditorCheck's two revised lines | pass |

- PG-01 to PG-10 were written first and seen failing against a stub (22 of 25). PG-11's lines were written after the wiring and were not seen failing.
- **Three existing checks' gestures are revised, by the owner's rule.** None is a re-baseline of an unresolved failure: each encoded the rule the owner replaced, and no product code changed for them.
  - **UI-11e** (`wildband_state_check`) dragged a new cable from LOCAL OUT after NEW, where LOCAL OUT has cables. That drag now carries a cable (rule 3), so the check starts from the free input, MIXER IN 2. What it asserts is unchanged: the cable is added and nothing else changes.
  - **UI-02's cable** (EditorCheck) was one plain drag from RADIO HITS, which has a cable, to SHAPE. That drag now carries the cable, and SHAPE refuses an output's end. The check asserts that the plain drag changes nothing, then makes the cable with Shift. What it asserts of the cable and its DEPTH is unchanged.
  - **UI-08's PANIC line** (EditorCheck) asserted that a cable lifted from a channel is unplugged while it is dragged. Nothing is unplugged until the release (rule 4); the check asserts that, and expects the cable the rule carries. PANIC, the completed drag, the mixer and the exact silence are asserted as before. PANIC inside a plan's fade stays covered by the engine's RT-08c.
  - **These two were found late:** the editor check was not run when the gestures were committed (`6ff844f`). Its first run afterwards failed both lines ([A59-window.txt](evidence/A59-window.txt)).
- **Escape in a host is not verified.** The field takes the key only during a press or a drag and leaves every other key alone. Whether Logic or Live passes Escape to the plug-in's window is for the owner's hand.

#### 5. Still open (the owner's words: "Do not rebaseline unresolved failures merely to obtain green tests")

| Item | State |
|---|---|
| RT-01 row 10 | Red. The owner's concern |
| RT-01 rows 5 and 6 | Passed by ear. Their lines stay red until an R3 restates them |
| RP-05 at 88.2 kHz | Red, unresolved, not tested by the owner |
| LI-01's PANIC and tail comparisons (15 lines) | Red: not measured, so not re-baselined |
| RT-13 | Not run |
| A47's held-out qualification | Not entered; nothing consumed. Item 15 deferred |

#### 6. New requirements (the owner's addendum, 2026-12-09)

Undo and redo, randomization and production preset management are registered in [EDITING-AND-PRESETS.md](EDITING-AND-PRESETS.md) and on the [roadmap](../ROADMAP.md). Nothing of them is built. Undo and redo are designed first.

#### 7. What ran

- **The suite** (code at `dafb8b6`; [A59-ctest.txt](evidence/A59-ctest.txt)): 17 tests, the same 3 failing. **19 FAIL lines, each with A58's text, none new and none re-baselined:** RP-05 at 88.2 kHz (1), RT-01's rows 5, 6 and 10 (3), LI-01's PANIC and tail comparisons (15).
- **New since A58, all passing:** `wildband_patch_edit_tests` (25 checks); RT-43 and RT-44 (13); LP-15 and upstream's overdub tests (22, in `wildband_loop_tests`); LI-11 (6); LQ-01 (8); LI-12 and PG-11 in `wildband_state_check` (4).
- **The window checks** ([A59-window.txt](evidence/A59-window.txt)):
  - EditorCheck: 31 checks, 0 failed, **after two of its gestures were revised** (§4 above). Its first run failed those two lines.
  - SettingsCheck: 126 checks, 0 failed.
  - DepthCheck: sections 1 to 5 pass (33 lines, PG-11's four among them). Its last section, the selectors' menus, was inconclusive twice because the machine was in use. It ran complete, 37 checks and 0 failed, earlier the same day. **It needs one hands-off run.**
- **The script checks outside ctest,** against the local test server ([A59-window.txt](evidence/A59-window.txt), §5): PANIC in the plug-in, 217 checks, 0 failed; the RECEIVE lifecycle with the VST3 and the AU as built, 41 and 52, 0 failed; the tuner, 28, 0 failed.
- **After the suite:** `143515e` corrects two comments and `5d9c229` the editor check. Under `src/` nothing but one comment changed after `dafb8b6`; the suites it touches were run again and pass.
- **Not run:** RT-13; A47's harness and its held-out set; RT-41's round trip with an older sealed standalone; auval (RX-21), which needs the AU installed; the hosted PANIC check (PX-07, PI-06).
- **Not done:** no sealed candidate, no install, no merge. PR #58 stays a draft. Nothing was rendered to disk.

#### 8. For the owner

1. **KORUPT's levels:** K1, K2 or K3 (§3 above).
2. **OVERDUB off:** replace, as built and as the original, or a punch-in that keeps the loop's length (LD12). And LD13 to LD16.
3. **The gestures:** rule 3 in particular, at the next audition.
   - **G1, as built:** a plain drag from a socket with cables carries a cable; Shift-drag adds one. This is how the owner's list reads ("Moving an existing cable from either endpoint", "Shift-drag for additional connections").
   - **G2, the alternative:** a plain drag from an occupied *output* adds a cable, since one output often feeds several inputs, and its end is carried only once the cable is selected. Inputs stay as G1.
   - Under G1 the commonest old gesture, an occupied output dragged to an input, is now refused with a message. Two existing checks did exactly that.
4. **VOICE's name:** N1 or N2 ([VOICE.md](VOICE.md), §5), with the control-contract review.
5. **RT-01 rows 5 and 6:** whether to restate their lines under R3 now that they pass by ear.
6. **RT-01 row 10 and the development controls:** what was wrong, in the owner's words, so that it can be registered before anything is changed.
7. **A new sealed candidate** for the next audition: not made. It needs the owner's approval.
8. **One hands-off window** for DepthCheck's last section (`sh tools/run_window_checks.sh`), before or with the next candidate.

### 16.13 The owner's dispositions after A59, and the fifth candidate (2026-12-09, A60)

**The owner's words:** "A59 is provisionally accepted. Complete the following bounded changes and prepare the next musical audition candidate." "This remains an audition candidate, not qualification." "No unapproved re-baselines." "No installation, merge or release."

#### The decisions

| # | The owner, 2026-12-09 | Here |
|---|---|---|
| 1 | "Patching: adopt G2. A plain drag from an occupied output creates a new cable. An existing cable remains movable or removable by either endpoint through explicit cable selection. Preserve input-side behavior, Shift, Escape, depth, refusal handling and transactional graph edits. Update the interaction tests accordingly." | Built, tests first: §1 |
| 2 | "KORUPT: adopt K1 provisionally. Keep Q5 and the accepted RD12 behavior. Do not trim MIXED or add a nominal-level socket at this stage. Revisit gain staging during the final control-contract review." | Nothing changed: §2 |
| 3 | "LOOP: approve LD12–LD15 as built". "For LD16, register OVERDUB as a future MIDI-mappable control." | Recorded, nothing built: §3 |
| 4 | "VOICE: retain the existing DSP without modification. Independent dry and wet sources are an intentional creative feature. The preferred production UI terminology is VOICE for the section and BLEND for the crossfader. STATIC belongs in RADIO. Register these as production UI decisions, without implementing the visual redesign now." | Registered; no label, ID or layout changed: §4 |
| 5 | "RT-01 rows 5 and 6: approve an R3 restatement accommodating the intentional routing transitions accepted by ear. Preserve the original numerical comparisons and digests. Do not represent the audition as proof of sample equivalence." | Restated: §5 |
| 6 | "RT-01 row 10: remains unresolved pending another focused audition." | Open, red: §6 |
| 7 | "Development controls: MIX and REFERENCE were clarified as user misunderstandings, not established DSP defects. Retest the remaining development controls individually during the next audition. Do not manufacture a more specific failure description than the owner supplied." | Nothing changed; a checklist row each: §6 |
| | The design direction: "accepted as a provisional brief. Keep it separate from the current DSP implementation." "Do not begin production UI work, Blender asset production or final layout decisions." | Recorded with the brief, on its own branch. Nothing of it is in this one |

#### 1. The patch field: G2 (PG-01 to PG-12)

**The rule, as built** (`src/PatchEdit.h`). These rows replace the two "from a socket with cables" rows of §16.12's table; every other row there stands.

| Gesture | Where | Result |
|---|---|---|
| Drag | From an **input** with cables | As before: the selected cable if it ends there, else the one on top, picked up by that end |
| Shift-drag | From an input with cables | As before: a new cable beside them (an audio input sums four, RD7) |
| Drag | From an **output** with cables | **A new cable beside them.** Shift is not needed, and changes nothing here |
| Drag | From an output whose cable was **clicked** | That cable is picked up by its output end. On another output it is moved, with its depth. In empty space it is removed. On an input it is refused, and it stays where it was |
| Shift-drag | From an output whose cable was clicked | A new cable all the same |
| Click | A cable, or a socket with cables | Selects it, as before. That cable is now **the one clicked**, until another is clicked or empty space is |

**"Explicit cable selection", as read here.** *Derived here, to be confirmed at the audition.*

- The field selects a cable when it is made or moved, so that DEPTH is ready. If that selection let a drag carry the cable's output end, the second plain drag from one output would carry the first cable, and the input would refuse it: fan-out would fail at the second cable.
- So only a selection made **by a click** lets a drag carry a cable's output end: a click on the cable, or on one of its sockets.
- A cable just made is selected, but was not clicked. The next drag from its output is another cable.
- A clicked cable stays the one clicked through its own moves, so it can be moved again or pulled out.
- A new cable, another cable's move, the clicked cable's removal, or a click on empty space ends it.
- **A white dot on an output socket** says that a drag from it will carry the clicked cable. It is development UI.

**What changes for the hand:**

- **Against §16.12's build**, which was never sealed: a plain drag from an occupied output adds a cable again. To carry a cable's output end, click the cable first.
- **Against `p2-routing-4`:** §16.12's list, with its item 3 gone and its item 2 needing the click.

**Kept, as the owner listed them:** the input side, Shift, Escape, depth, the refusals, and one edit on release (`Graph::check`, `editPatch`; PG-04, PG-05, PG-08, PG-10).

| ID | What it asserts now | Result |
|---|---|---|
| PG-02, PG-03 | An output's cable is moved or pulled out once clicked, and stays the one clicked through its move. Not clicked, the same drag is a new cable: dropped in space, nothing | pass |
| PG-05 | Escape, from each end; a clicked cable stays clicked | pass |
| PG-07 | Which cable a drag carries. An input's: the selected one, else the one on top. An output's: the one clicked, and only it | pass |
| PG-08 | The refusals, two of them new in their wording: a clicked cable's output end on an input; a new cable from an occupied output on a second output | pass |
| PG-09 | For every socket, what a drag offers is what its release does, with and without a click first (2928 releases; 1464 before) | pass |
| PG-12, new | Two and three cables from one output by plain drags, the cable just made selected and not carried. The same drag into space removes nothing. Clicked, the cable is carried, an input refuses it and it stays; Shift adds all the same. A new cable is never the one clicked; the click follows its cable's move; it ends with a click on space or the cable's removal | pass (5 lines) |
| PG-11, in the windows | **The plug-in's editor** (`wildband_state_check`, through the field's own selection): after NEW, two plain drags from LOCAL OUT add two cables; the same drag into space removes nothing; once a cable is clicked, a drag from LOCAL OUT into space pulls that one out. **The standalone** (`wildband_depth_check` 4b): a drag from a new cable's output to another output changes nothing until the cable is clicked; clicked, it moves; after its move it is pulled out | pass |

- **Tests first.** The revised lines and PG-12 were written before the code and run against §16.12's code, with a stub for the one new query: 11 of 32 failed. With G2: 32 of 32. PG-11's window lines were written after the code; the lines they replace asserted the opposite.
- **Two of the three gestures revised at A59 go back:**
  - UI-11e (`wildband_state_check`) drags its cable from LOCAL OUT again, as before A59;
  - UI-02's cable (EditorCheck) is one plain drag from RADIO HITS to SHAPE again, and it now also asserts that STRIKE's cable is left alone;
  - UI-08's PANIC line (EditorCheck) is unchanged: it carries a cable from an input, and nothing is unplugged during a drag.
- **Read from the code, not measured:** between A59 and A60, UI-11f's "a loop, MIX OUT > RESONATOR IN" was refused as an output's end on an input, not as a loop, because MIX OUT has a cable in NEW. It is a new cable again, and the loop rule refuses it.
- **Escape in a host** is still not verified (§16.12).

#### 2. KORUPT: K1, provisionally

Nothing is changed. Q5 stands, RD12 is as accepted, MIXED is not trimmed and no socket is added. MIXED into a mixer channel still wants a LEVEL of about 0.27 to sit with the voices (§16.12, §3). Gain staging returns at the final control-contract review; the [roadmap](../ROADMAP.md) carries it.

#### 3. LOOP: LD12 to LD16

| | The owner | State |
|---|---|---|
| LD12 | "OVERDUB OFF followed by CAPTURE replaces the entire recording." "OVERDUB ON retains additive recording." | Approved as built |
| LD13 | "No new musical limiter, normalization or feedback coefficient." "Preserve finite-value protection, cable bounds, master protection and PANIC." | Approved as built. The four protections are unchanged |
| LD14 | "Retain current recording-edge behavior pending audition." | As built, pending the audition |
| LD15 | "Defer latency compensation." | Deferred |
| LD16 | "register OVERDUB as a future MIDI-mappable control." | Registered ([PORTS-AND-PARAMETERS.md](../PORTS-AND-PARAMETERS.md), the roadmap). Not built: OVERDUB has no MIDI target today |

[LOOP.md](../p1/LOOP.md) §11.5 carries the same.

#### 4. VOICE, BLEND and STATIC: production UI decisions

- **The DSP stays.** "Independent dry and wet sources are an intentional creative feature."
- **Registered for the production UI:**
  - **VOICE** is the section's name;
  - **BLEND** is the crossfader's name (today's MIX knob and the processor it moves, VOICE: IN, WET → OUT);
  - **STATIC** belongs in RADIO.
- **Not done now:** no label, ID, socket name or layout is changed. The development UI still says MIX and VOICE, and STATIC is still among the panel's ten knobs.
- **Left to the control-contract review** *(derived here)*: the production names of BLEND's sockets, and of VOICE WET and its controls. [VOICE.md](VOICE.md) §5 had proposed BLEND as the processor's name with VOICE gone; the owner keeps VOICE as the section.

#### 5. RT-01 rows 5 and 6, restated (R3)

**The rows:** "a swap to LOCAL and back", and the same with ROOM and KORUPT on. A57 classed both a change in sound against the oracle: an intentional architectural change, with no module's DSP differing. The owner passed both by ear in `p2-routing-4`.

**The restatement.** Each row is now judged against the digest of **the engine the owner auditioned**:

- printed by `p2-routing-4`'s own test program, `wildband_routing_tests --print-digests` (sha256 `eb6942c8…68fdc2`, as in its `SHA256SUMS`; the seal verified before and after the run);
- the same from the tree this was written on: all 36 of RT-01's digests are equal between the two, so the engine's RT-01 renders have not changed since the candidate;
- kept in a table of their own, `tests/RoutingOracleA60.inc`.

| Rate | Row 5 | Row 6 |
|---|---|---|
| 44.1 kHz | `e27daf61c1f44fa7` | `bae1b560582af336` |
| 48 kHz | `3b33f2a1b90a530b` | `7382f6c94a04d525` |
| 96 kHz | `62c22acb7b2341ee` | `bb0d63011fd16d0d` |

**Preserved:** the oracle, `tests/RoutingOracleDigests.inc`, byte for byte. The suite still reports both rows against it (0 of 3 rates), as it does A57's six. A51's samples and D7's measures of both rows stand ([A57-rt01.txt](evidence/A57-rt01.txt)).

**What this is not.** It is not sample equivalence with the engine before the routing, and the audition proves none. The owner heard the transition by hand, as three edits at the device's rate; the test makes one plan change at three rates. The restated lines say that these renders are the engine's as auditioned, so that a later change to these transitions shows. They say nothing more.

**Registered before the assertion changes.** Expected afterwards: 17 FAIL lines, each with A59's text: RP-05 at 88.2 kHz (1), RT-01 row 10 (1), LI-01's PANIC and tail comparisons (15).

**Result** ([A60-rt01.txt](evidence/A60-rt01.txt)): `wildband_routing_tests`, 481 checks, 1 failed (3 before): row 10.

- Both restated lines pass at 3 of 3 rates, and each run still reports them at 0 of 3 against the oracle.
- They were not seen failing in their new wording. Their comparison is the one that fails row 10 and that A57's six rows use.
- The control's wording and count (7 of 7) are unchanged. For these two rows it now compares the render without the swap with the restated digest.
- **Inferred, not measured:** that A57's measures of both rows (at `7cb0b8f`) describe these renders. The digests are equal before that revision (`dd65e3d`) and after it (`12a10f6`); they were not recorded at it, and no render is written now to measure again.

#### 6. Row 10 and the development controls

- **RT-01 row 10** is red and unresolved. It is not restated. It has a row of its own in the checklist.
- **The development controls.** MIX and REFERENCE are clarified (§16.12, §1). Of the others, the record holds the owner's words of A59 and no more: "The development controls failed their audition." Each remaining control has a checklist row of its own: DISSOLVE A WET, DISSOLVE B WET, VOICE WET LEVEL, and FILTER's, DELAY's and REVERB's switches. Nothing is changed in them.

#### 7. Still open

| Item | State |
|---|---|
| RT-01 row 10 | Red. "remains unresolved pending another focused audition" |
| RP-05 at 88.2 kHz | Red, unresolved; a checklist row |
| LI-01's PANIC and tail comparisons (15 lines) | Red: not measured, so not re-baselined |
| RT-13 | Not run |
| A47's held-out qualification | Not entered; nothing consumed. Item 15 deferred |
| LD14, LD15 | Pending the audition; deferred |
| Escape in the hosts | Not verified |

#### 8. What ran

- **The suite** at `ff59ce1` ([A60-ctest.txt](evidence/A60-ctest.txt)): 17 tests, the same 3 failing. **17 FAIL lines, none new and none re-baselined** (16 with A59's text; RP-05's the same as far as A59's record kept the line, which it cut)**:** RP-05 at 88.2 kHz (1), RT-01 row 10 (1), LI-01's PANIC and tail comparisons (15). A59's other two, RT-01's rows 5 and 6, pass as restated (§5).
  - `wildband_patch_edit_tests` 32 checks, `wildband_routing_tests` 481 (1 failed), `wildband_state_check` 133.
- **The window checks** ([A60-window.txt](evidence/A60-window.txt)):
  - **At `ff59ce1`:** EditorCheck 31 checks, DepthCheck 37 and SettingsCheck 126, each with 0 failed. DepthCheck ran complete, its last section included: this closes A59's "needs one hands-off run".
  - **A first run at `ff59ce1` is not a result:** the screen was locked. EditorCheck's 21 lines that use the mouse failed and DepthCheck's own control ended it as inconclusive. That the lock was the cause is inferred. The owner unlocked the screen, and the same binaries passed.
  - **Before the commit,** on the tree committed as `2e42950`: EditorCheck 31 and DepthCheck 37, 0 failed.
- **The script checks outside ctest** (binaries of `ff59ce1`): PANIC in the plug-in, 217 checks; the RECEIVE lifecycle, 41 and 52; the tuner, 28. Each with 0 failed.
- **Not run:** RT-13; A47's harness; auval and the hosted PANIC check, which need an installed build; RT-41's round trip with an older standalone. Nothing was rendered to disk.

#### 9. The fifth candidate

`auditions/p2-routing-5`, sealed from `ebe6484` by `tools/make_candidate.sh`: 139 files, and its `SHA256SUMS` verifies. `ebe6484` differs from `ff59ce1` in two documents only.

- **On its own build, from inside the folder:** EditorCheck 31 checks, DepthCheck 37 (complete) and SettingsCheck 126, each with 0 failed. The seal verifies afterwards.
- **Its own routing tests and state check:** 481 checks with 1 failed, RT-01's row 10, and 133 checks with 0 failed. The whole suite was not run again on the candidate's rebuild.
- **The earlier candidates are untouched:** the listing of every other file under `auditions/` is identical before and after, and `p2-routing-4`'s `SHA256SUMS` verifies.
- **Its checklist** is [ROUTING-AUDITION.md](ROUTING-AUDITION.md): the patch gestures with fan-out, LOOP's overwrite and overdub, accumulation and feedback, VOICE blending two sources, RT-01 row 10, the development controls one at a time, RP-05 at 88.2 kHz.
- **An audition candidate, not qualification.** Nothing is installed, merged or released.


### 16.14 The owner's audition of `p2-routing-5`, and the plugs (2026-12-09, A61)

**The owner's words:** "Record these as owner audition passes, not numerical qualification. Preserve the accepted LOOP DSP." "Bidirectional patching remains unintuitive." "Make this a bounded interaction correction."

#### The dispositions

| Checklist rows ([ROUTING-AUDITION.md](ROUTING-AUDITION.md) of `p2-routing-5`) | The owner, 2026-12-09 | Here |
|---|---|---|
| "LOOP: overwrite and overdub" (L1 to L6) | "LOOP overwrite", "LOOP overdub": accepted | **Audition pass,** as a section. Not numerical qualification |
| L5 (LD14), in that section | "Overdub recording edges": accepted | **Audition pass.** LD14's "pending audition" is closed: the edges stay as built |
| "Accumulation and feedback" (F1 to F4) | "Accumulation and feedback": accepted | **Audition pass.** No measurement is attached; LD13 is unchanged |
| "The development controls" (D1 to D6) | "Development controls": accepted | **Audition pass** |
| G1 to G6 | "Bidirectional patching remains unintuitive." | **Corrected:** §1 |
| V1 to V5 | "VOICE blending … not tested in this audition" | Open; in the next checklist |
| R1a to R1e | "RT-01 row 10 … not tested in this audition" | Open, red; in the next checklist |
| P1 | "RP-05 at 88.2 kHz … not tested in this audition" | Open, red; in the next checklist |
| | "a simpler DISSOLVE test using three configurations: before the resonator, after the resonator, and both together" | In the next checklist: §3 |

- **The rows as read here** (corrected after `670534e`, which read "overwrite" as L2 and "overdub" as L3 alone, and recorded no result for L1, L4 and L6): the owner's five items are the checklist's own sections, "LOOP: overwrite and overdub", "Accumulation and feedback" and "The development controls", with the recording edges (L5) named apart. Each section is recorded as accepted, in the owner's words; no result is recorded for any row on its own.
- **The LOOP DSP is as accepted.** Since `p2-routing-5`'s commit (`ebe6484`), the only sources changed are `src/PatchEdit.h` and `src/InstrumentUI.h`, the patch field. LOOP, VOICE, KORUPT, the mixer and the engine's transitions are the same code.

#### 1. The patch field: a cable's plugs (PG-01 to PG-13)

**The owner's observation:** "I can just click an output to move it; for inputs, I have to first select the cable and then drag the input."

**Reproduced by mouse, before any change** (`wildband_depth_check`, at `e35c35d`, events through the window's peer; nothing selected; each of WILDBAND's 22 cables, from each end, dragged into empty space; [A61-patch.txt](evidence/A61-patch.txt)):

| Press | Carried and pulled out | Under the press (the field's hit test) |
|---|---|---|
| An input's socket | 21 of 22 | Its socket, 22. The 22nd input has two cables; the one on top was carried |
| The cable, 18 px from its input | **0 of 22**: each only selected a cable | The cable 15, **another cable 7** |
| An output's socket | 0 of 22: G2, a new cable dropped in space | Its socket, 22 |
| The cable, 18 px from its output | 0 of 22 | The cable 18, another cable 4 |
| An output's socket, clicked, then dragged | 18 of 22 | |

- **The cause, measured:** a socket's hit reached 14.5 px at the default size. Just beyond it, where a cable is seen to leave its input, a press found the cable's body, which only selects. For 7 of 22 cables it found another cable.
- **Inferred, not measured:** the owner's "first select the cable and then drag the input" fits that: a press on the cable's end selected it, and the next press found the socket. "Click an output to move it" is G2's click before the drag (§16.13).

**The rule, as built** (`src/PatchEdit.h`; the field, `src/InstrumentUI.h`). A cable has a **plug** at each end: its path from just outside the socket's ring to 32 px along (at most half the cable), drawn as a solid sleeve.

| Gesture | Where | Result |
|---|---|---|
| Drag | From an empty socket, output or input | A new cable from it |
| Drag | From an **output's socket** with cables | A new cable beside them, with or without Shift, clicked or not |
| Drag | From an **input's socket** with cables | As before: the selected cable if it ends there, else the one on top, picked up by that end |
| Drag | From a **plug** | **That cable, by that end, with no click first and whatever is selected.** On a socket: moved there with its depth. In empty space: pulled out. Refused by `Graph::check`: it stays where it was |
| Shift-drag | From a socket or a plug | A new cable from that socket, beside the others |
| Click | A plug or a cable | Selects that cable (for DEPTH). A socket: steps through its cables, as before |
| Double-click | A cable or a plug | Removes it |
| Escape | During a press or a drag | Cancelled: nothing changes |

**What the pointer finds,** in this order:
1. a socket: its ring and glow, 15 px at most (22 px before, at wide windows; 14.5 px at the default size, as before);
2. a control cable's badge;
3. a plug, within 10 px: the plug nearest the pointer. Where other plugs at that socket overlap it (within 2 px, narrower than a plug is drawn), the selected cable's, else the one drawn on top;
4. a cable's body, within 10 px: the one drawn on top.

**Withdrawn from G2:** the click before a drag from an output, the state that remembered it (`armed`, `noted`), and the white dot. An output's socket always starts a new cable, as G2 has it.

**Derived here, to be confirmed at the audition:** where a plug starts and ends (15 to 32 px), its reach (10 px), and the 2 px within which overlapping plugs defer to the selection.

**Kept:** one edit, on release, through `Graph::check` and `editPatch`; a cable's depth through its moves; the refusals; Escape; Shift; the engine's transitions (no engine source changed). PG-01, PG-04, PG-06 and PG-10 are unchanged and pass.

| ID | What it asserts now | Result |
|---|---|---|
| PG-02 | A cable moved from an input's socket, or from either plug, with no click; its plug goes with it; a control cable keeps −40 % moved by either end; put back on its own socket: nothing | pass |
| PG-03 | Pulled out by an input's socket or by either plug. From an output's socket, clicked or not, the drag is a new cable: in space, nothing | pass |
| PG-05 | Escape, from either socket and from either plug | pass |
| PG-07 | An output's socket with several cables is a new cable, whichever is selected; a plug carries its own cable, whichever is selected | pass |
| PG-08 | The refusals, from a plug at either end: a cable's output end on an input; its input end on an output | pass |
| PG-09 | For every socket, what a drag offers is what its release does: from six sockets and three plugs, with and without a click first, with and without Shift (4392 releases; 2928 at A60) | pass |
| PG-12, revised | Fan-out by plain drags from an output's socket; a click first changes nothing; a plug at a fan-out output moves that cable alone; Shift from it is a new cable | pass |
| PG-13, new | A click on a plug selects its cable and changes nothing; at an input with two cables a plug carries its own; a double-click on a plug removes its cable | pass |
| PG-11, in the windows | **The standalone** (`wildband_depth_check` 4b and 4c): below. **The plug-in's editor** (`wildband_state_check`): after NEW, drags from LOCAL OUT's socket add cables, clicked first or not; from MIXER IN 3's plug at LOCAL OUT into space, that cable is pulled out; from MIXER IN 2's plug at its input onto MIXER IN 4, moved | pass |

- **Tests first.** The headless lines were written before the code and run against the old gestures, with only the hit's new field added: **13 of 35 failed**. With the plugs: 35 of 35.
- **The window lines were written after the code.** What they assert failed by mouse at `e35c35d`: the reproduction above.
- **Three of the window checks' own faults were found and corrected** while they were being written:
  - "empty space" at (4, 100) lay on the first input's socket at the smallest window;
  - 1600 x 1000 is below the window's minimum height, so 1600 x 1200 is used;
  - a click point chosen by the cable's body alone could lie on another cable's plug.
- **One fault in the code was found by them:** a plug was first chosen as the one on top within 10 px, which took a neighbouring input's plug for 3 of 22 cables. It is now the plug nearest the pointer, as listed above.

**By mouse, in the standalone's window** (DepthCheck 4c; every cable of WILDBAND from each end, nothing selected, dragged into empty space). A pass: one cable pulled out at that socket, and the one pressed wherever it is the only one there; from an output's socket, nothing changed:

| Window | Input's socket | Plug at the input | Output's socket | Plug at the output | Overlapping plugs at RADIO OUT |
|---|---|---|---|---|---|
| 860 x 1086, the smallest | 22 of 22 | 22 of 22 | 22 of 22 a new cable, nothing changed | 22 of 22 | On top, or the selected one: pass |
| 980 x 1126, the first | 22 of 22 | 22 of 22 | 22 of 22 | 22 of 22 | pass |
| 1600 x 1200, the largest | 22 of 22 | 22 of 22 | 22 of 22 | 22 of 22 | pass |

- **4b, the owner's list in one sequence:** an empty socket to an output makes a cable; an occupied output's socket refuses an output and adds a second cable to an input; the new cable's plug at its output, with no click, moves it to another output and leaves the first alone; its plug at the input dropped on an output is refused; Escape while carried; Shift from the plug sums a second cable into the input; each pulled out by a plug, back to WILDBAND exactly. Each passes.

**How much of a plug a press finds** (DepthCheck's notes, the field's own hit test, every 1 px of the 18 px drawn):

| Window | At inputs, on average | At inputs, the fewest | At outputs, on average |
|---|---|---|---|
| 860 x 1086 | 8 px | 3 px | 16 px |
| 980 x 1126 | 13 px | 7 px | 17 px |
| 1600 x 1200 | 17 px | 17 px | 16 px |

- **At the smallest window** the field is 148 px high. A long cable runs along the input row, over its neighbours' sockets, and a socket comes first: those plugs are short targets. The input's socket carries its cable at every size.
- **At outputs, the fewest is 0 px at every size:** RADIO OUT's cables to LOOP IN and KORUPT IN overlap within 2 px along their whole plugs. There the selected one is carried, else the one on top. To move the other by that end: click it first; or move it by its input end.
- **Escape in Logic and Live** is still not verified.

#### 2. LOOP

The owner's passes are recorded above, and in [LOOP.md](../p1/LOOP.md) §11.5. LD14 is closed by the audition, as built. Nothing in LOOP is changed.

#### 3. DISSOLVE: before, after, both

In the next checklist, three configurations of WILDBAND's own cables, by the two switches:

- **Before the resonator:** DISSOLVE A on, DISSOLVE B bypassed;
- **After:** DISSOLVE A bypassed, DISSOLVE B on;
- **Both:** both on, as WILDBAND loads.

**From the code** (`src/Migrate.h`, `src/Engine.h`): WILDBAND loads both on, each at WET 0.5, and VOICE WET's LEVEL at 1.58. The older builds' places were BEFORE with WET 1 at 1.16, and AFTER with WET 1 at 1.43; WILDBAND keeps one LEVEL for all three. The row asks for each WET at 1, so that each DISSOLVE is heard whole. It is a listening test, not a measurement, and it is not RT-01's row 10.

#### 4. Still open

| Item | State |
|---|---|
| RT-01 row 10 | Red. Not tested in this audition |
| RP-05 at 88.2 kHz | Red. Not tested in this audition |
| VOICE blending (V1 to V5) | Not tested in this audition |
| LI-01's PANIC and tail comparisons (15 lines) | Red: not measured, so not re-baselined |
| RT-13 | Not run |
| A47's held-out qualification | Not entered; nothing consumed. Item 15 deferred |
| LD15 | Deferred |
| Escape in the hosts | Not verified |
| The plugs' sizes | Derived here, to be confirmed at the audition |

#### 5. What ran

- **The suite** at `4b96ac0` ([A61-ctest.txt](evidence/A61-ctest.txt)): 17 tests, the same 3 failing. **17 FAIL lines, each with A60's text: none new, none re-baselined.** RP-05 at 88.2 kHz (1), RT-01 row 10 (1), LI-01's PANIC and tail comparisons (15).
  - `wildband_patch_edit_tests` 35 checks (32 at A60), `wildband_routing_tests` 481 (1 failed, as at A60), `wildband_state_check` 133. Every other suite's totals are A60's.
- **The window checks** ([A61-patch.txt](evidence/A61-patch.txt)): DepthCheck 55 checks (37 at A60: 4b and 4c rewritten), 0 failed, on the final code.
  - **Corrected after `670534e`:** EditorCheck's 31 and StateCheck's first 133, each with 0 failed and quoted in `4b96ac0`'s message, came from binaries built before the last two changes to the plugs' hit test. StateCheck ran again in the suite, on this build: 133, 0 failed. EditorCheck is to run again on this build, which needs the screen unlocked. (Run at A62: 31 checks, 0 failed; §16.15.)
- **The checks outside ctest:** SettingsCheck 126 (rebuilt first: the build of all targets leaves it out); PANIC in the plug-in, 217; the RECEIVE lifecycle, 41 and 52; the tuner, 28. Each with 0 failed.
- **Storage:** no run added to the project's size; the build and every run under the storage guard.
- **Not run:** RT-13; A47's harness; auval and the hosted PANIC check, which need an installed build. Nothing was rendered to disk.
- **Not pressed through a window: the plug-in editor's plugs.** It is the same `ui::PatchBay`, at the standalone's default size (980 × 1126), which 4c sweeps in the standalone. EditorCheck's strokes start at sockets, and StateCheck sends its events to the component. The checklist's G rows press them in Logic and Live.

#### 6. For the owner

**Seal a sixth candidate, `p2-routing-6`?** It would be sealed from this branch, for the checklist in [ROUTING-AUDITION.md](ROUTING-AUDITION.md). Nothing is sealed until you approve it, and nothing is installed, merged or released. (Answered in §16.15: sealed once EditorCheck passed on the final build.)

### 16.15 The owner's dispositions after A61, and the sixth candidate (2026-12-09, A62)

**The owner's words:** "A61 is provisionally accepted." "Run EditorCheck against the final build. If it passes, seal one candidate, p2-routing-6." "Manual acceptance of the patching interaction remains a mandatory gate before proceeding to the remaining P2 features." "No installation, merge or release."

| Item | The owner, 2026-12-09 | Here |
|---|---|---|
| A61: the plugs and their record | "provisionally accepted" | **Provisionally accepted.** The patching interaction awaits the owner's manual acceptance |
| EditorCheck on the final build | "Run EditorCheck against the final build. If it passes, seal one candidate" | **31 checks, 0 failed** (§16.15, What ran), then sealed |
| DISSOLVE before the resonator, after it, and both | "auditioned … All three configurations worked. This is not numerical qualification of RT-01 row 10." | **Recorded as the owner's audition.** Row 10 stays open and red. The checklist's three DISSOLVE rows are not repeated. The owner's message does not name the build used |
| The audio DSP | "Preserve the accepted audio DSP." | **Unchanged.** Since `ebe6484` (`p2-routing-5`) only `src/PatchEdit.h` and `src/InstrumentUI.h`, the patch field, changed |
| The remaining failures | "Keep the remaining qualification failures explicitly open." | **Open:** RT-01 row 10, RP-05 at 88.2 kHz, LI-01's PANIC and tail comparisons (15), RT-13, A47's held-out set; VOICE blending not auditioned |
| TG-03's timing | "provisional pending the modulation design review" | **Marked so** in [MODULATION-AND-PATCH-FIELD.md](../MODULATION-AND-PATCH-FIELD.md) |
| The next audition | "concentrate on cable creation, fan-out, direct endpoint manipulation, disconnection and overlapping plugs" | **[ROUTING-AUDITION.md](ROUTING-AUDITION.md): G1 to G12** under those five headings, then refusals and Escape. VOICE, row 10 and RP-05 are listed as open, not in it |
| The gate | "Manual acceptance of the patching interaction remains a mandatory gate before proceeding to the remaining P2 features." | **Registered** here, in [DISPOSITIONS.md](DISPOSITIONS.md) and in the [roadmap](../ROADMAP.md). The trigger and receiver work (TG-01 to TG-12) waits behind it |


#### What ran ([A62-seal.txt](evidence/A62-seal.txt))

- **The gate:** EditorCheck against the final build, 31 checks, 0 failed. Its binary was built from `4b96ac0`'s tree after the last change to the hit test; no source, test or tool changed since. It replaces A61's figure, which came from an older binary.
- **The candidate:** `auditions/p2-routing-6`, sealed from `85d1637` (documents only since `4b96ac0`) by `tools/make_candidate.sh`, 139 files. Its digests verify. Every other file under `auditions/` is unchanged, `p2-routing-5` included.
- **From inside the candidate, on its own build:** EditorCheck 31, DepthCheck 55 (complete; 4b and 4c are the plugs) and SettingsCheck 126, each with 0 failed. Its state check 133, 0 failed. Its routing tests 481 with 1 failed, RT-01 row 10, and the same bytes as `p2-routing-5`'s routing test program. The folder verifies afterwards.
- **Storage:** the seal +0.114 GB; the project 3.02 GB of its 10 GB. Nothing rendered; `build/` reused.
- **Not run on the candidate:** the whole suite (A61's ran at the same sources), the script checks, auval and the hosted PANIC check. Nothing is installed, merged or released.

### 16.16 The owner's audition of `p2-routing-6`: Shift, Escape and DEPTH (2026-12-10, A63)

**The owner's words:** "Owner verdict: REJECTED." "The eight accepted interactions must be preserved." "Do not change the routing engine's signal semantics to solve an interaction problem." "Add regression coverage that reproduces the failures before correcting them, where possible. Exercise actual mouse and keyboard events through the visible editor, rather than relying exclusively on direct calls to gesture handlers or synthetically supplied modifier flags." "Manual owner acceptance of the patching interaction remains mandatory before proceeding with the remaining P2 features."

#### The audition

| Interaction (the owner's) | Rows of [ROUTING-AUDITION.md](ROUTING-AUDITION.md) | The owner, 2026-12-10 | Here |
|---|---|---|---|
| Create cables from an output | G1 | PASS | Kept |
| Create cables from an input | G2 | PASS | Kept |
| Fan out without Shift | G4 | PASS | Kept |
| Move a cable directly by its output plug | G6, G7's move | PASS | Kept |
| Move a cable directly by its input plug | G5 | PASS | Kept |
| Disconnect from either end | G8 to G10 | PASS | Kept |
| Manipulate overlapping cables | G11 | PASS | Kept |
| Shift-patch multiple sources | G3 | FAIL | **Reproduced and corrected:** §1 |
| Reject invalid connections without losing cables | G12, its first two drags | PASS | Kept |
| Cancel a gesture with Escape | G12, its third | FAIL | **The owner's cause not established. Before the correction Escape failed with Shift held (observed) and with the keyboard elsewhere (modelled); corrected:** §2 |
| Cable attenuverter accessibility | G7, "set its DEPTH" | FAIL, "reported by owner, cause unverified" | **Not reproduced; nothing changed:** §3 |

**Kept** means: without Shift and without Escape, every gesture is what `p2-routing-6` had. PG-01 to PG-13 pass, with two clauses about Shift during a move rewritten (§1). The window checks of the eight are listed in What ran.

**Why the checks passed and the hands did not.** Every check before A63 gave the gestures their modifiers as fixed flags: the gesture tests passed Shift as a constant for the whole drag; DepthCheck's strokes held the modifiers from the press to the release and set JUCE's modifier state directly; its Escape step, when the window did not take the key, gave it to the field directly. None let Shift go before the button, pressed it after the drag began, or put the keyboard anywhere but the field. A63's window checks send AppKit events posted to the application's queue ([tools/NativeInput.mm](../../tools/NativeInput.mm)), as the hardware's arrive: Shift as flags-changed events and in each mouse event's flags, Escape as key events to whatever holds the keyboard. They are still the check's own events, posted inside its process, and another hand on the machine disturbs them: three runs made while the owner was using the machine disagreed and are set aside ([A63-patch.txt](evidence/A63-patch.txt) 2a). The system's own mouse, through computer-use, made cables in both standalones, but its Shift did not reach the application and it cannot press a key during a drag (2d): Shift and Escape from a real keyboard have been pressed in these builds only by the owner.

#### 1. Shift (G3): read at two moments only

**The cause.** The gestures read Shift at the slop (6 px), to decide whether a press on a taken input's socket or on a plug carries that cable or starts a new one, and at the release, to decide whether a taken audio input's cable is replaced or summed. A hand that lets Shift go a moment before the button gets a replacement; one that presses Shift after the drag has begun, from a taken input's socket or a plug, carries the existing cable instead of adding one.

**Reproduced before any change:** PG-14 ([tests/PatchEditTests.cpp](../../tests/PatchEditTests.cpp), new), 6 of its 6 checks failed; DepthCheck 4d by AppKit events, 2 failed: RESONATOR OUT onto MIXER IN 3 with Shift held from before the press and let go just before the button (replaced, not summed), and from MIXER IN 3's own socket with Shift pressed after three moves, up to LOOP OUT (no third source).

**Corrected** ([src/PatchEdit.h](../../src/PatchEdit.h)). Once Shift is seen, at the press, at any drag event or at the release, it counts for the whole gesture. Seen while a cable is carried, it leaves that cable where it was, with its depth, and starts a new cable from the same socket, as Shift from the press always did. What the field shows during the drag asks what the release would do with Shift as it is then.

**Changed with it.** A carried cable is no longer summed by Shift at its drop: Shift makes a new cable instead. PG-04's clause "moved onto a taken input: replaced, or summed with Shift" keeps its first half; PG-08's loop case is now a plain move into RESONATOR IN, still refused (a loop). G3 uses new cables only. **For the owner:** whether a cable moved onto a taken audio input with Shift should be summed, as in `p2-routing-6`.

**Unchanged:** `Graph::check` and its refusals (a fifth cable into an audio input, a second into a control input, an audio output onto STRIKE, a loop), every cable's depth unless edited, cable identities, and the engine. **Not covered:** Shift pressed and let go while the pointer is still, with no mouse event between; the field sees Shift only in mouse events. Nor a real keyboard's Shift, which only the owner has pressed in these builds (2d).

#### 2. Escape (G12): where the keyboard is

**Where the field holds the keyboard, Escape with no modifier cancels,** before the correction and after (AppKit events posted to the queue): the standalone's window, from a socket and from a plug; and the editor hosted by JUCE's hosting code, VST3 and AU, between two control drags that each made their cable. **With Shift held, before the correction, it does not:** during a Shift-drag from LOCAL OUT's socket the release made the cable (2b). *Corrected:* this paragraph said "also with Shift held", from a run that dispatched its events with `[NSApp sendEvent:]` (1b); posted to the queue, as the hardware's arrive, Escape with Shift was not taken.

**Two readings from the source, before the runs.** That the VST3 wrapper's `windowIgnoresKeyPresses` keeps every key from the plug-in: withdrawn, as the JUCE-hosted VST3 took Escape. That Escape with Shift held is ignored because `KeyPress`'s comparison with a key code requires no modifiers: withdrawn after 1b, where the key reached the field twice, the second time without Shift, and was taken; **restored** after 2b, where, posted to the queue, it was not taken. Where 1b's second delivery came from is not established: I attributed it to AppKit's command path (`cancelOperation:`), and that attribution is withdrawn.

**The cause of the owner's failure is not established.** The owner auditioned in the standalone (2026-12-10). There a press in the field gives it the keyboard (JUCE takes it on a click in a window that takes keys), and Escape with no modifier cancelled in every run with nothing else using the input. Two conditions made it fail before the correction. A modifier held with Escape: observed (2b). The keyboard held by something else during the drag, so that the field cannot see the key and the release makes the cable: **modelled**, not observed in a DAW or in the owner's hands. In the hosted VST3 and AU, the host's own view was made first responder during the drag, as a host that keeps the keyboard would (its key commands; a plug-in view that does not take it, which the VST3 wrapper asks for with `windowIgnoresKeyPresses`). In the standalone, a button was given the keyboard during the drag; nothing in the standalone does that by itself. Whether either condition was the owner's is not known. **Before the correction** (2b, 2c): the standalone, 3 of 77 failed (Escape with Shift held; Escape with a button holding the keyboard; the third counts the key that reached that button); the hosted VST3 and AU, with the host's view holding the keyboard, 2 of 28.

**Corrected for both** ([src/KeyWatch.h](../../src/KeyWatch.h), [src/KeyWatch.mm](../../src/KeyWatch.mm), new; the field, [src/InstrumentUI.h](../../src/InstrumentUI.h)). From the field's press to its release, a local event monitor sees each key before the window it goes to: the earliest point inside the process. It takes Escape, whatever modifiers are held, only when there is a press or a drag to cancel, and no other key. It is removed at the release, so outside a gesture every key goes where it went before. The field's own Escape handling is unchanged. It sees only the keys of WILDBAND's own process: with another application in front, Escape goes to that application. **After** (2b, 2c, the final build): 77 of 77 and 28 of 28; the monitor took Escape only during a gesture.

**Not verified:** Logic and Live. Whether they consume Escape before the plug-in's monitor sees it (their own monitor first, or the plug-in hosted in another process), or route it as the harness models, is not known: the harness is JUCE's hosting code, not a DAW. The owner's failure was in the standalone.

#### 3. DEPTH (G7): not reproduced

Exercised through the windows: HITS > STRIKE made by a drag and selected, its DEPTH set, a second control cable set apart, the first cable's plug moved, a move cancelled by Escape, and the state saved and restored. In the standalone (DepthCheck 4d): the strip shows at once, −50 % by a drag on the slider, +30 % on RADIO LEVEL > SHAPE, each kept; the move keeps −50 %, and so does the cancelled move. In the hosted VST3 and AU (2c), all passed: the strip clicked at its middle (0 %), its left end (−100 %) and, on the second cable, its right end (+100 %); the move, Escape and a saved and restored state each keeping it. G7 by the system's mouse in both standalones: §4.

No line of either editor that names the strip or the selection has changed since `353ac46` (A53) (`git diff 353ac46 b7c5002 -- src/Main.cpp src/Plugin.cpp`). A61 changed what a press in the field finds and selects; the standalone's G7 above passes through it. **No production change for DEPTH.** The owner auditioned in the standalone, which leaves out two of the three hypotheses first recorded here (a host restoring the state after an edit, hiding the strip; a host keeping the keyboard from the value box). One remains, not verified: the strip is the thin row above the field, shared with the hint and three buttons, and may not read as the cable's. The box on the cable shows its amount and is not a control: clicking or dragging it changes nothing (DepthCheck section 2, before A61 as now). **Asked of the owner:** what was on screen once the cable was selected, and where the control was looked for.

#### What ran ([A63-patch.txt](evidence/A63-patch.txt), [A63-ctest.txt](evidence/A63-ctest.txt))

- **Gestures' tests** (wildband_patch_edit_tests): 41 checks; before the correction, PG-14's 6 failed; after, 0 (1a).
- **The full suite** at the final sources: the same 17 failures as A61, none new, none re-baselined (A63-ctest.txt).
- **Before the corrections, by AppKit events:** DepthCheck, 2 Shift checks failed (1b); the hosted editor, Escape cancelled where the plug-in's view held the keyboard (1c, run 2).
- **Set aside:** three DepthCheck runs while the owner was using the machine (2a).
- **Before the key monitor, after the Shift correction, nothing else using the input:** DepthCheck 77, 3 failed; the hosted editor 28, 2 failed: the Escape checks only (2b, 2c).
- **The final build:** DepthCheck 77, 0 failed; the hosted editor (VST3 and AU) 28, 0 failed; EditorCheck 31, SettingsCheck 126, PANIC 217, RECEIVE 41 and 52, the tuner 28, each 0 failed (2b, 2c, 2e). The eight accepted interactions, and which events drove each: 2f.
- **The system's own mouse** (computer-use), both standalones: G1 and G3's first drag made; its Shift did not reach the application, and it cannot press a key during a drag (2d). Later, G1 to G7 in order in `p2-routing-6`, and G7 in the final build: §4 (3a).
- **Not run:** Logic and Live; a real keyboard's Shift or Escape in these builds, except the owner's.

#### 4. After the owner's answers (2026-12-10)

The owner, verbatim: "tested in the standalone build"; "shift did nothing"; on Escape, "i guess i don't understand what `escape` does"; on DEPTH, "there was nothing on screen; the depth value was not displayed on the cable and the slider to change it was not visible"; on Shift over a moved cable, "start a new cable".

- **Shift over a moved cable: decided, a new cable,** as A63 already does (§1). No change.
- **Escape** acts only during a press or a drag, while the button is held: the cable carried goes back, and the release then changes nothing. Once the button is up there is nothing for it to cancel, and the key is left to the host, as A63's own requirement asks. The owner's answer leaves open whether the key was pressed with the button up; the failures before the correction (Shift held, the keyboard elsewhere) remain corrected (§2). The checklist's G12 says "press Escape before releasing", and not that it does nothing after.
- **DEPTH, by the system's mouse** (A63-patch.txt 3a), 17:12 to 17:18 UTC, from NEW: in `p2-routing-6`, G1 to G7 in order, and after G7 the strip ("DEPTH RADIO HITS > STRIKE", 100 %) and the box "+100 %" on the cable; in the final build, the same, and the slider dragged to −49 % with the box following. Then, in `p2-routing-6`, a click a little to the right of the new cable landed on LOCAL > RESONATOR IN and selected it: the strip gave way to the hint "Audio cables have no depth. Select a round (control) cable.", and the control cable, at +100 % and not selected, carried no box. A click on the control cable brought both back. **That is the state the owner describes, reached as designed**: the box is drawn on the selected control cable and on any not at +100 %, the strip only while a control cable is selected. Whether the owner reached it this way is not established. The checklist's G7 says "set its DEPTH" and not where DEPTH is, or that it shows only while the cable is selected. **No production change.**
- **For the next checklist, when a candidate is authorized:** G7 to say that DEPTH is the strip in the row above the field, left of CLEAR, NEW and WILDBAND, shown while a round (control) cable is selected, with the cable's amount in a box on it; that a click on another cable or on empty space hides both, and a click on the control cable brings them back. G12 to say that Escape works only while the mouse button is still held.

### 16.17 The seventh candidate, `p2-routing-7` (2026-12-10, A64)

The owner, 2026-12-10: "Approved: seal p2-routing-7 for the next patching audition", with the corrected Shift and Escape, where DEPTH appears and how to reach it, the DEPTH discoverability concern documented for the production UI review, every accepted interaction kept in the checklist, and the candidate's own regression and window checks. "No additional DSP changes, UI redesign, installation or merge." Patching remains the gate before DRIFT, sample-and-hold, trigger routing and the second receiver.

**Its sources** are A63's (§16.16): no line of `src/` changes after `0c1d3c8`.

**The checklist** ([ROUTING-AUDITION.md](ROUTING-AUDITION.md)):
- G1 to G12 as in `p2-routing-6`, except G3, G7 and G12. **G3** asks for Shift held before the press, then pressed only once the cable moves (RESONATOR EVEN, a third source on MIXER IN 2). **G7** says where the strip is and that it shows without a click. **G12** keeps the refusals only.
- **G13**, Escape while the button is held: a new cable, a control cable's plug at −50 %, and with Shift held; in the standalone with the keyboard first given to the stream address box.
- **G14**, Shift on a plug, from the press and pressed during the drag (the owner's decision: a new cable).
- **G15**, DEPTH on two cables, at 0 % and both signs, selected by their boxes, and kept across quitting and reopening (a saved project in a DAW).
- **The gestures** say where DEPTH is, that its box is not a control, that a click elsewhere hides it, and that a double-click on a cable removes it.

**For the production UI review:** DEPTH's discoverability ([ROADMAP](../ROADMAP.md), beside the owner's DEPTH requirements of 2026-11-30).

#### What ran ([A64-seal.txt](evidence/A64-seal.txt))

- **The seal:** `auditions/p2-routing-7` from `b399584` (sources `e619d9d`'s), 139 files, its digests verified; the other candidates' files unchanged, `p2-routing-6`'s digests verified before and after.
- **From inside the folder:** EditorCheck 31, DepthCheck 77, SettingsCheck 126, PANIC 217, RECEIVE 41 and 52, the tuner 28, each 0 failed.
- **The hosted editor (PluginCheck), unresolved** (investigated at A65, §16.18): on the candidate's bundles, 28 checks, 3 failed, then, run again, 2 failed: the VST3 only, each time at different checks (first the control of the Escape checks, so those two are not established; then the two Shift checks). The AudioUnit passed every check in both. Two runs of the VST3 alone passed. On A63's build, the same sources, it passed twice. The cause, the check's timing or the VST3 editor's handling of the events, is not established; no check changed, nothing re-baselined.
- **The suite,** on the candidate's own test programs: A63's 17 failures in the same three suites, none new.
- **Not run:** auval and the hosted PANIC check (nothing installed); Logic and Live; a real keyboard (the owner's).
- **Storage:** the seal +0.132 GB allocated; the project 3.14 GB of 10 GB.

### 16.18 The owner's acceptance of `p2-routing-7` (2026-12-10, A65)

**The owner's words:** "Owner audition verdict: ACCEPTED — p2-routing-7." "I confirm that Shift-patching, Escape cancellation and DEPTH all work correctly in the standalone." "Record the standalone patching interaction acceptance gate as passed, retaining the previously accepted interactions and documenting the distinction between owner usability acceptance and formal cross-format qualification." And, as a separate observation: "DEPTH works correctly but applies only to CV cables. This is acceptable behavior, not a defect." "This observation does not affect the patching acceptance verdict."

#### What is accepted, and what is not

| | Status |
|---|---|
| **The patching interaction, in the standalone, by the owner's hand** | **Accepted** (the gate of A62, "a mandatory gate before proceeding to the remaining P2 features", passed): Shift-patching, Escape cancellation and DEPTH, with the eight interactions accepted at A63 retained |
| DEPTH acting on control (CV) cables only | Accepted as designed. Audio cables have no depth; no per-cable audio gain is requested |
| **Formal cross-format qualification** | **Not established, and not claimed:** the AU and the VST3 by hand in Logic and Live; auval and the hosted PANIC check on an installed candidate; a real keyboard in a host's editor. What the automated checks cover is theirs (§16.17), with the hosted editor check's caveat below |
| Kept open, none re-baselined | RT-01 row 10, RP-05 at 88.2 kHz, LI-01's PANIC and tail comparisons, RT-13 and A47's held-out qualification |

#### The hosted editor check's failures (A64), investigated ([A65-vst3.txt](evidence/A65-vst3.txt))

Within the owner's 30 minutes, harness only. An event trace of the check's own process showed **system mouse events (the physical cursor moving, a click) dequeued for the editor's window between the check's posted events.** In seven runs on the candidate's bundles the one failure was the AudioUnit's, not the VST3's, at the one cable-making drag those events crossed; runs with no system mouse movement passed. That JUCE ended the drag at a mouse-moved event is read from its code, not observed. A real hand cannot produce the condition: no mouse-moved event comes while the hand holds the button. **Finding: an association shown and a mechanism read, pointing to the check's environment; no product defect indicated.** No VST3 failure was reproduced; A64's two were not traced, and this cause is consistent with them, not shown. A confirming test (one posted mouse-moved event inside a control drag) is recommended, not run. Changes: `tools/` only (`trace=`, off unless asked, and one line saying which control drag made its cable). For the owner (not done): whether the check reports a crossed drag as "not established" rather than a failure.

#### Next

The owner: "prepare the next P2 design review", contracts and outstanding decisions before any implementation: [MODULATION-DESIGN-REVIEW.md](MODULATION-DESIGN-REVIEW.md). It includes LOOP's slice trigger, which the owner added the same day, to be built with the trigger routing.

### 16.19 The owner's decisions on the modulation design review, and step 1 (2026-12-10, A66)

**The owner:** "Approve the proposed contracts in MODULATION-DESIGN-REVIEW.md, with the following dispositions and refinements", D1 to D20, recorded in the review's §11, with an implementation sequence of six steps, "test-first implementation, proportionate evidence and focused checkpoints".

- **PANIC and autonomous triggers:** the re-arming policy (PR-1 to PR-6) and its tests (PT-01 to PT-08) are registered in the review's §7.4 before any trigger code. One new decision for the owner, D21: STRIKE's cable plucks held by PANIC until the user restarts a source.
- **The hosted editor check:** explicit bundles are now required, a run crossed by physical input is INCONCLUSIVE (exit 3, D19), and the interference is reproduced under control ([A66-harness.txt](evidence/A66-harness.txt)). The A64 VST3 failures are **not** conclusively explained; Logic, Live, auval and the hosted PANIC check stay required.
- **Step 1, CV polarity and several cables into a control input (D1 to D4),** test-first ([A66-step1.txt](evidence/A66-step1.txt)):
  - Each CV output declares its polarity; every one so far is unipolar.
  - A control input takes four cables, each with its own depth. It hears their sum of depth times source, clamped to −1 to +1; STRIKE hits on that sum.
  - One cable is today's, bit for bit; DEPTH acts on the selected cable.
  - The full suite has the same 17 FAIL lines as A63, none re-baselined.
  - EditorCheck on its final binary: interrupted by the screen lock, inconclusive (D19); rerun with the screen unlocked, 32 checks, 0 failed.

### 16.20 Step 2: the trigger type's first ports, and the sample-and-hold (2026-12-10, A67)

The owner's step 2, "Typed trigger infrastructure and sample-and-hold", test-first, in two cycles ([A67-step2.txt](evidence/A67-step2.txt)):

- **The ports:**
  - RADIO's and MIC's HITS each have a trigger output, firing through STRIKE's detector on the HITS value (C5.2).
  - The sample-and-hold has SIGNAL IN (CV, four cables), TRIGGER IN (trigger, one cable, 10 ms), HOLD OUT (bipolar CV) and its own trigger output (D9, D12).
  - 67 ports, 35 inputs; saved IDs unchanged.
- **Behaviour:**
  - HOLD OUT takes SIGNAL IN's clamped sum at each event and keeps it.
  - It is 0 before the first event and after a restore.
  - PANIC and a host's reset keep it, and a HITS held high across them is no new edge.
  - PANIC does not hold the S&H's trigger (PR-6).
- **Tests:**
  - TG-01, TG-02, TG-03, and PT-05's S&H half in the PANIC check, all seen red, then green.
  - TG-01's depth expectation, UI-11a and RT-26 were corrected or updated after red; each is recorded.
- **The suite:** A63's 17 FAIL lines unchanged, none re-baselined, and one new failure, PG-11, left red.
  - In the plug-in's editor, the plug point PG-11 grabs is now 0.02 px inside the neighbouring socket's reach. It was 0.50 px outside with 33 inputs.
  - The plug's free part measures 7.25 px now, against 7.50 px before.
  - For the owner: move PG-11's grab into that part, or change the field.
- **Outside ctest:** SettingsCheck 126, DepthCheck 79, EditorCheck 32, PANIC 219, lifecycle 41 and 52, tuner 28; each 0 failed.
- **After a completion review, PR-4 (D21) built in this step** ([A67-step2.txt](evidence/A67-step2.txt), section 8):
  - HOLD OUT cabled into STRIKE plucked it after PANIC, as the S&H's kept value came back in. Seen red in PT-05 (1 s of sound after PANIC) and in PT-06's S&H form (two plucks).
  - PANIC now holds STRIKE's plucks until the user restarts a source: LOCAL, MIC (ROOM's helper), RECEIVE turned on (`ReceiverControl::grants`), or PLAY (its button or MIDI action). Edges while held are consumed, never queued. A restore releases nothing (PR-3).
  - The hold is the instrument's (`Instrument::strikeHeld`, carried by `Controls::strikeHeld`), not `Engine::panic()`'s. Every engine-level test and render runs with it off and is unchanged.
  - RECEIVE's release first watched the radio's state, which passes through Connecting as a revocation ends. One PANIC case failed on that; the grants replaced it (RX-04b).
  - After a second review (section 9): PANIC outranks a gesture made before it that the audio thread has not seen yet (PLAY and CC 120 in one host block, RECEIVE and the editor's PANIC in one step), as it outranks every toggle in its block. Seen red, then green. The shells publish RECEIVE's grants at once and before PANIC.
- **A contract-versus-code finding, for the owner (C5.2):** the tuner's static is added to RADIO's signal before its followers, so RADIO's HITS and LEVEL rise with it, and RADIO's HITS trigger fires on it. The same order is on main. `docs/MODULATION-AND-PATCH-FIELD.md` calls "broadcast-only" already required. Not changed: the default patch cables RADIO's HITS into STRIKE and its LEVEL into the resonator, so a fix would change what every retune plays (inferred from the cables and the code's order, not measured). TG-02's static check is left red.
- **Final, with PR-4:** the suite as at A63, plus PG-11 and TG-02's static check, both left red, none re-baselined. Outside ctest: PANIC 294, SettingsCheck 126, DepthCheck 79, EditorCheck 32, lifecycle 41 and 52, tuner 28; each 0 failed.

### 16.21 A67's review, and step 3: DRIFT A and B (2026-12-10, A68)

The owner's five dispositions of A67's review, then step 3 ([A68-step3.txt](evidence/A68-step3.txt), [DRIFT-AUDIT.md](DRIFT-AUDIT.md)):

- **Dispositions 2, 4 and 5** (a8c1b61), each seen red, then green: RADIO's HITS trigger output hears the broadcast before the tuner's static (TG-02), its AUDIO, LEVEL and HITS CV unchanged; only a PLAY that restarts LOOP releases STRIKE's hold (PT-06); RECEIVE against CC 120 in a fixed order at both shells (PT-06), the remaining gap registered.
- **Disposition 3:** the S&H's value is kept through PANIC, CLEAR, NEW and "WILDBAND"; a restore sets it to 0 (DQ-12; the state check, red when NEW clears it).
- **Disposition 1, PG-11:** its grab point is now found on the cable (16 to 30 px from the socket), where the field reports that cable's end and no socket, and required. It passes. The editor is 1260 px wide and the standalone's minimum 1100 px, so that DRIFT's 15 sockets leave the reach of each as before (13.7 and 11.9 px).
- **DRIFT:**
  - The original at `48517c8`, by digest; the core ported expression for expression and compared with the original compiled beside it, bit for bit (DQ-01).
  - Two generators sharing nothing; outputs A, B and C = clamp ((A + B) / √2); a trigger output each, one event at each new segment (D10).
  - Each knob a host parameter (hint 7) and each a CV input through COUPLE; an input MIX blends in.
  - Evaluated once a control interval, each reading the interval before (C2.8). Seeds saved; a restore restarts both; nothing else does. DRIFT moves through PANIC, and STRIKE fed by DRIFT is held by it (PT-05, PT-06).
  - 82 ports, 45 inputs; saved IDs and existing parameters unchanged.
- **Tests:** DQ-01 to DQ-13 and PT-05, PT-06's DRIFT forms. Which were seen red, and how the others were shown sensitive, is in the evidence.

### 16.22 A68's review: DRIFT's range, controls and MIDI (2026-12-10/11, A69)

The owner: "preserve the original DRIFT A and B output range of ±2 ... expose SPEED, RANGE, OFFSET and MIX for both
DRIFT generators ... Register DRIFT's controls for MIDI mapping" ([A69.txt](evidence/A69.txt), [DRIFT-AUDIT.md](DRIFT-AUDIT.md)):

- **The range:** A and B are the original's, ±2 (1 = 5 V), not clipped; C = clamp ((A + B) / √2, −1, +1) of them.
- **C2.2 for one cable:** every control input now clamps what one cable brings to ±1, as it did several cables' sum;
  within ±1 the expression is the one it was (rewritten, its rounding changed: RT-01 failed). STRIKE's back-off and
  its pluck velocity read their source at most at 1. So nothing past 1 reaches a destination.
- **Controls:** a row of eight ordinary knobs in the plug-in's editor (1260 x 1198) and the standalone's window; the
  patch field unchanged. MIDI targets 54 to 61, saved by ID.
- **Tests:** DQ-14 to DQ-19, each seen red but where the evidence says otherwise.

### 16.23 Step 4: LOOP's slice trigger (2026-12-11, A69)

The owner: "After these corrections, proceed with step 4, LOOP's slice-playback trigger, including the previously
approved PANIC rearming policy" ([A69.txt](evidence/A69.txt) §10 to §13; [LOOP.md](../p1/LOOP.md) §12):

- **The port:** `loop.play_in` (PLAY), LOOP's trigger input of one cable, appended: the 46th input, 83 ports. Any
  trigger output reaches it (D9 (b)); a CV or audio output is refused.
- **An event** plays the current splice from its start, faded in (after a fade out while PLAYING), to the end of the
  current gene, then LOOP stops (D14 (B)); at least 20 ms apart (D11); never queued, but for an event in a one-shot's
  own closing fade, which plays the splice again at that fade's end.
- **PANIC** holds it until a PLAY that restarts LOOP (PR-2, PR-3, the conservative reading; widened by the owner in
  A70, §16.24); its starts count in no PLAY (PR-4).
- **The field:** each window 30 px wider (the editor 1290 x 1198; the standalone 1290 by default, 1130 at the
  smallest), so a socket's reach stays as accepted.
- **Tests:** LOOP's LT-02 to LT-06 and LT-09; the engine's LT-01, LT-06, LT-08, PT-01 to PT-04 and PT-08; each seen red
  before its code. LT-07 is the suites, unchanged. The window checks pass on it (A69.txt §15).

### 16.24 A69's review: the capture rearm and the candidate (2026-12-11, A70)

The owner approved one more rearming gesture for LOOP's slice trigger after PANIC: "successfully completing a
deliberate new capture that produces a playable loop" ([A70.txt](evidence/A70.txt)):

- **Built:** the user's CAPTURE that completes a new loop's capture, leaving LOOP PLAYING, rearms it. No PLAY is
  counted, so STRIKE's hold is not released by it (PR-4). A capture's start, a capture ended by PANIC, CLEAR, a retune
  or the reel's end, and a layer's end do not; a CAPTURE in PANIC's block is absorbed by PANIC.
- **Tests:** PT-04 loses its new-capture item (the owner's change); PT-09 in the engine and PT-10 in the PANIC check,
  the plug-in's processor in real time, both seen red; DQ-16 counts the input's clamp (row B).
- **The candidate:** `auditions/p2-modulation-1` ([A70-seal.txt](evidence/A70-seal.txt)).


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
| VOICE | `resonator.audio_in` (cable from RADIO by default) and its six CV inputs, unchanged | **new** `resonator.audio_out` (stereo): the voice after MIX and ROOM, before LEVEL |
| LOOP | **new** `loop.audio_in` (stereo; normal: the excitation from VOICE IN) | **new** `loop.audio_out` (stereo): the playback × LOOP LEVEL. In the voice: added to the excitation |
| KORUPT | **new** `korupt.audio_in` (mono; normal: the excitation after LOOP) | **new** `korupt.mixed_out` (× VINTAGE's trim, as the voice hears it), `korupt.square_out`, `korupt.oscillator_out`, `korupt.subharmonic_out` (raw, KP-1), all mono; CV `korupt.lock_out`, `korupt.tracking_out`, `korupt.glitch_out` (read at the control rate, as the other CV outputs). In the voice: MIXED replaces the excitation (the 20 ms fade of KR-03) |
| DISSOLVE | **new** `dissolve.audio_in` (stereo; normal: the excitation after KORUPT) | **new** `dissolve.audio_out` (stereo): the grains, before any place's trim (RD3). In the voice: its place |
| RINGS | **new** `rings.audio_in` (mono; normal: the excitation after DISSOLVE before it) | **new** `rings.odd_out`, `rings.even_out` (mono), `rings.audio_out` (stereo: ODD left, EVEN right). All × 0.5, the voice's scale, and `late` samples late. In the voice: the resonator |
| ROOM FILTER | **new** `space.filter_in` (stereo; normal: the voice's wet, as ROOM hears it today) | **new** `space.filter_out` (stereo) |
| ROOM DELAY | **new** `space.delay_in` (stereo; normal: `space.filter_out`) | **new** `space.delay_out` (stereo): its own dry/wet (DELAY) |
| ROOM REVERB | **new** `space.reverb_in` (stereo; normal: `space.delay_out`) | **new** `space.reverb_out` (stereo): its own dry/wet (REVERB). In the voice (ROOM on): replaces the wet (the 20 ms fade of RM-02) |
| MIXER | **new** `mixer.in_1` (normal: `resonator.audio_out`), `mixer.in_2`, `mixer.in_3`, `mixer.in_4` (stereo; no normal; RD6) | **new** `mixer.mix_out` (stereo): also normalled, fixed, into the master |

ROOM's nine CV inputs keep their IDs and go with their processor: CUTOFF and RES with the FILTER; TIME, REPEATS, AGE and DELAY with the DELAY; SIZE, DECAY and REVERB with the REVERB. AGE also ages the reverb's tone, as now.

**Registered and not built here** (the modulation increment of P2, which this does not replace; RD14): the trigger type and its inputs: `loop.play_in`, `loop.mark_in`, `loop.next_in` and `space.clear_in`; the signed CV and several cables per CV input; destinations for KORUPT's, LOOP's, the mixer's and DISSOLVE's controls; DRIFT A and B; GLUE.

**Host parameters:** the 30 that exist are unchanged. The mixer's twelve are appended after LOOP's with version hint 6, their defaults also their migration defaults (GC-1 to GC-4):
- `mixer.level_1` to `_4` (0–1, 0.75);
- `mixer.pan_1` to `_4` (0–1, 0.5);
- `mixer.mute_1` to `_4` (off, on; off).

Their AU order is frozen in `tools/PluginCheck.cpp` from the first build. They are MIDI-learnable and saved by ID. **One saved choice:** LOOP's IN VOICE, `loop.voice` (on, off; on; read strictly; on for anything saved before it).

## 4. The rules (each tested in §6)

- **Override (RD1).** A cable into an input replaces its normal; several cables into one audio input replace it together. A cable from an output never removes anything: outputs fan out without limit, and every normal they feed stays. Supplementing a normal is the mixer's job.
- **Summing (RD7).** Up to four cables into one audio input are added, sample by sample, with no scaling and no normalisation. A CV input takes one cable until the modulation increment.
- **Cables are sanitized (RD12)** as the engine's own inputs are: non-finite to 0, then clamped to ±4. Normals are not, so the normalled path stays the P1 arithmetic.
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
| RT-07 | **Feedback:** every loop refused but through LOOP's input, read one sample late. A voice place that would close a loop is suspended | Every two- and three-module loop refused; a LOOP loop runs at 32 to 4096-sample blocks with the same samples (block-independence). LOOP captures through it and never builds up (its output, 30 s of capture and play cycles, below the input's peak). The suspended place: suspended while the cable is there, back after, in edits and restores alike |
| RT-08 | **Live repatching:** plugging, pulling and moving a cable at each audio input, with a 1 kHz sine and with the radio fixture playing | No click: the output's largest sample-to-sample step during the change at most 1.1 × the steady signal's. No gain jump: the envelope never more than 0.5 dB above the larger of before and after. Nothing non-finite |
| RT-09 | **Latency:** the reported latency, and the mixer's alignment | `late` at every rate for every demo patch. One source through two channels, one through Rings and one not: aligned to the sample |
| RT-10 | **State:** every demo patch saved and restored in both shells; a `p1-loop` state and settings; a P2 state opened by `p1-loop` and `46a5101` | Round trips exact. The old state plays as RT-01. The older builds drop the new cables, play the P1 instrument and keep everything else (as LI-09) |
| RT-11 | **Host parameters:** the 30 unchanged; the mixer's twelve appended, hint 6, AU order frozen; migration defaults; automation | `PluginCheck` and `StateCheck` extended; a state without them restores 0.75, 0.5, off |
| RT-12 | **PANIC:** in every demo patch and in a LOOP feedback patch, from the editor and CC 120 | R3: exact silence within 25 ms; LOOP stopped and kept (IR8); the patch, switches and mixer unchanged (IR5); nothing comes back without its gesture (IR2, IR3) |
| RT-13 | **Real time:** RP-16's limits with the heaviest patch, DP-8 with every module running | 96 kHz / 32: the worst callback at most 12 % of the period, 20 % with a tail ringing; 0 late callbacks; the positive control counted. No allocation (the existing counter), no lock. **A pilot at the end of the routing stage, before the module ports:** if it fails, the design is reviewed, not the limits |
| RT-14 | **Two instances** in one process, different patches and loops | Each instance's output equals that instance alone |
| RT-15 | **Every demo patch plays** (§7) in the standalone, the AU and the VST3 | Rendered offline from its saved state: sound where the patch says, and the mixer's meters agree |
| RT-16 | **Gain staging, measured, not changed (§8)** | The report exists; no DSP or staging change without the owner |
| RT-17 | **Qualification through the routing:** RP-21's harness takes a patch | KQ-11 (KORUPT after the resonator) and LOOP after the resonator, measured through real cables. Their failures on record are reproduced or the difference is explained. Not a pass, and thresholds unchanged |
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
| RD1 | A cable into a normalled input | **Replaces the normal** (as Moog's semi-modular instruments). Supplementing goes through the mixer |
| RD2 | How a module leaves the voice | **Its existing switch** (KORUPT on, ROOM on, DISSOLVE's place) and, new, **LOOP's IN VOICE**. A module runs whenever it is heard, in the voice or by cable |
| RD3 | **DISSOLVE (for the owner)** | **One patchable DISSOLVE:** the instance before (or instead of) the resonator. The one after it stays inside the voice, so its two places and their trims are unchanged. Other answers: the second instance as a second module; or a third instance, independent of the voice (another 1 to 2 MB) |
| RD4 | Where LEVEL acts | **On the master**, after the mixer, as "the output" it has always been called; the default is the same samples |
| RD5 | The mixer's laws | As §5: unity at 0.75, a balance for PAN, mono placed by it |
| RD6 | The mixer's normals | **Channel 1: the voice; 2 to 4: none.** RADIO B and FIELD NOISE, the provisional sources of the earlier plan, do not exist yet |
| RD7 | Several cables into one input | **Audio: up to four, added.** CV: one, until the combination law |
| RD8 | Loops | **Refused, but through LOOP's input**, one sample late. A bounded feedback point for the other processors (P2's "Bounded feedback routing") is later, with its RP-21 qualification |
| RD9 | Latency | **Reported `late`, always;** the mixer aligns; nothing else does |
| RD10 | A cable change | **5 ms out, adopt, 5 ms in** |
| RD11 | **MIC's audio (for the owner)** | **The standalone only;** silent in the plug-ins, which keep their bus layout: an audio input would change what the hosts see and load. Heard only through a cable (nothing is normalled from it). With speakers, the microphone can feed back acoustically: the ceiling bounds it, PANIC stops it |
| RD12 | Cables' values | **Sanitized like the engine's inputs;** normals untouched |
| RD13 | The jacks' scale | **Rings at the voice's × 0.5; KORUPT's three voices raw (KP-1), MIXED with VINTAGE's trim** |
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

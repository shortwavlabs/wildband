# P2 design review: modulation, DRIFT, the sample-and-hold, triggers, the receivers' NEXT and PREV, LOOP's slice trigger, and undo

**Status:** **approved by the owner, 2026-12-10 (A66),** with the dispositions and refinements of §11, which take precedence over any row they change. Implementation proceeds in the order of §9, test-first, with a report at each checkpoint. Written for the owner's review at A65, after the owner accepted the patching interaction in the standalone ([ROUTING.md](ROUTING.md), §16.18).

**How to read it.** Each row's source is one of:
- **Owner**: the owner's words or decision, linked.
- **Exists**: read from the code at `a7d5416`.
- **Proposed**: the agent's, to be confirmed or struck.

The decisions the owner is asked for are numbered **D1 to D20** and gathered in §10, each with a recommendation.

**The requirements are not restated here.** They live in:
- [MODULATION-AND-PATCH-FIELD.md](../MODULATION-AND-PATCH-FIELD.md): combination, triggers, TG-01 to TG-12, DRIFT in the field;
- [EDITING-AND-PRESETS.md](EDITING-AND-PRESETS.md): the instrument state, UN-1 to UN-10, randomization, presets;
- [PORTS-AND-PARAMETERS.md](../PORTS-AND-PARAMETERS.md): the planned ports;
- [ROADMAP.md](../ROADMAP.md): DRIFT's increment, the triggers, LOOP's slice trigger.

## 0. What must not change

| # | Invariant | Source | How it is shown |
|---|---|---|---|
| I1 | **Accepted DSP is preserved.** A patch made only of today's kinds of cable (at most one per control input, unipolar sources, depths as saved) plays the same samples as now | Owner ("Preserve accepted DSP and patching behavior") | The existing reference digests and suites, unchanged and not re-baselined, after every step |
| I2 | **Accepted patching is preserved:** the gestures accepted at A63 and A65 (making, fan-out, moving by either end, pulling out, Shift, Escape, DEPTH) | Owner | PG-01 to PG-13, PatchEdit's tests, EditorCheck and DepthCheck, unchanged |
| I3 | **Saved states and IDs:** every saved patch and state loads as before; no port ID is renamed or reused | Owner (2026-12-01) | The state and settings checks; the fixtures of `tests/fixtures` |
| I4 | **The guarantees:** PANIC, the master's ceiling, RECEIVE's authority and MIC's permission are never destinations and are never changed by a cable | Owner | Their existing checks, plus TG-10 |
| I5 | **The open items stay open:** RT-01 row 10, RP-05 at 88.2 kHz, LI-01's comparisons, RT-13 and A47's held-out qualification. None is re-baselined | Owner | — |

## 1. Bipolar CV and several sources per destination

**What exists:**
- CV outputs are unipolar, 0 to 1, bounded and smoothed by their source (`src/Patch.h`, the `Port` enum).
- A control input takes **one** cable, with a depth from −1 to +1 (`Graph::connect`, `validDepth`). An audio input takes up to four, summed.
- At each control interval (16 samples) the engine forms `m += aMod × (depth × source − m)` per control input, a one-pole of 20 ms (`src/Engine.h`, the patch section).
- A destination then reads its knob plus COUPLE × `m`, clamped to its range: ROOM's nine as `clamp01 (knob + COUPLE × m)`.

| Contract | Source |
|---|---|
| **C1.1 Polarity.** Every CV output declares its range: **unipolar** (0 to 1) or **bipolar** (−1 to +1). Today's outputs stay unipolar and give the same values. DRIFT's A, B and C and the sample-and-hold's HOLD OUT are bipolar | Proposed (the owner's "signed CV", ROADMAP) |
| **C1.2 Several sources.** A control input takes up to **four** cables, as an audio input does. Each cable keeps its own depth, −1 to +1. Fan-out is unchanged | Proposed (the owner's "several sources per destination") |
| **C1.3 The gestures.** Making a second cable into a control input uses the accepted gestures: a plain drag onto a taken input replaces its cable, and **Shift adds one**, as for audio inputs (A61, A63). DEPTH acts on the selected cable | Proposed (I2) |
| **C1.4 What a destination hears.** A missing, stale or denied source contributes exactly 0, at any depth | Owner's direction (2026-12-01), as written |

**Capacity, counted** (`kNumPorts − kFirstInput` in `src/Patch.h`): today 61 ports, 33 of them inputs. The limits are 127 ports and 64 inputs (`static_assert`s), with 64 cables in a patch. Everything in this review adds about 20 inputs and 12 outputs: **about 53 of 64 inputs** and about 93 ports. That leaves little room for later modules, which bears on **D2** (64 cables, four per control input) and **D12** (cables per trigger input); widening the input field again is mechanical, as the 64-bit widening was (Stage 1).

## 2. Combination, scaling, smoothing and clamping

| Contract | Source |
|---|---|
| **C2.1 Combination:** a control input's value is the sum of its cables' `depth × source` | Owner's direction (proposed there, 2026-12-01) |
| **C2.2 Clamping the sum:** the sum is clamped to −1 to +1 before it is used, so that four cables at full depth reach no further than one. A destination's law then never depends on how many cables it has | Proposed (the direction's "does not depend on how many connections") |
| **C2.3 Smoothing:** once, on the clamped sum, with today's 20 ms one-pole, at the control rate. A cable plugged, pulled or moved never steps (RD10's fades for audio; this smoother for CV). **I1 is a requirement the digests must show, not a property assumed from the arithmetic:** today's update is one expression, `m += aMod × (depth × cv − m)`, which the compiler may contract. Forming the sum and clamping it first splits that expression, and a split of this kind measured one-ULP differences in the forms grid ([EXPLICIT-PATCHING.md](EXPLICIT-PATCHING.md), §10, rows 2 and 6). So either the one-cable case keeps today's expression as written, or any difference is measured and brought to the owner before any re-baseline | Proposed |
| **C2.4 Scaling:** COUPLE stays the master depth of every control cable. The destination reads `clamp (knob + COUPLE × smoothed sum)` to its own range, once, as ROOM's nine do now. What depth +1 of a full-scale source does is stated per destination in its own unit, and is today's for every existing destination | Owner's direction; Exists for ROOM |
| **C2.5 Rates:** every destination is evaluated at the control rate (every 16 samples). No audio-rate modulation is added | Exists; proposed to keep |
| **C2.6 STRIKE** (`resonator.excite_cv_in`) is special: it detects hits on its source, and its back-off reads `max (0, depth)`. With several cables, hits are detected on the clamped sum and the back-off reads the sum's positive part | Proposed. **D3** |
| **C2.7 The resonator's six inputs** keep P1-R's laws. A bipolar source into them moves the parameter both ways around the knob, as a negative depth already does | Exists for negative depth |
| **C2.8 Order of evaluation.** DRIFT and the sample-and-hold are the first modules that are both a CV destination and a CV source. At each control interval: (1) the world's and the modules' existing CV outputs are read, as now; (2) DRIFT A and B and the sample-and-hold compute from inputs formed of the **previous** interval's DRIFT and HOLD values and this interval's other sources; (3) every destination's sum is formed. When a sample-and-hold's signal and trigger change in the same interval, it holds the signal as formed in that interval. Every existing source-to-destination path keeps today's timing (I1); only paths from or through the new modules carry the one interval (16 samples) | Proposed |

## 3. DRIFT A and B, and output C

**The owner's increment (2026-12-07, [ROADMAP.md](../ROADMAP.md), DRIFT):**
- two independent generators, A and B, derived from Tapestry's Drift;
- three simultaneous outputs: A, B and C, C being "the normalized sum of A and B";
- each generator's musically meaningful controls are destinations, the other generator's included;
- no clock or sequencer.

**The original (read, not yet audited for porting):** the Rack module Drift in `shortwavlabs/vcv-tapestry` at `48517c8` (`src/Drift.hpp`, a Vult-generated core). It has:
- the controls OFFSET (−5 to +5 V), SPEED (0 to 100 %), RANGE (0 to 10 Vpp) and MIX, a signed attenuverter for its one input "Signal B";
- one output, "Random CV".

**Before the port**, an audit like LOOP's L0 ([LOOP-L0.md](../p1/LOOP-L0.md)): the pinned source, what is ported as written, the corrections, and a reference test against the original in the same binary.

| Contract | Source |
|---|---|
| **C3.1 Two instances of one implementation,** sharing nothing: own state, seed, controls and outputs | Owner |
| **C3.2 Controls:** SPEED, RANGE, OFFSET and MIX per generator, as the original's, each a host parameter and each a destination (`drift_a.speed_in` and so on). Their laws are the original's, mapped to −1 to +1 | Proposed (names in [PORTS-AND-PARAMETERS.md](../PORTS-AND-PARAMETERS.md)) |
| **C3.3 The external input** (`drift_X.in`) is what MIX blends in, as the original's "Signal B" | Proposed |
| **C3.4 Outputs:** `drift.a_out`, `drift.b_out` and `drift.c_out`, bipolar, after RANGE and OFFSET. Of the per-generator outputs proposed earlier (`random_out`, `mixed_out`, `activity_out`), none is kept: the owner's A, B and C supersede them | Proposed (Owner's three outputs) |
| **C3.5 C, normalized:** `C = clamp ((A + B) / √2, −1, +1)`. Two independent generators are uncorrelated, so this keeps C's typical swing that of A or B; the clamp bounds the rare peaks when they agree | Proposed. **D5** |
| **C3.6 Rate:** evaluated once per control interval | Proposed |
| **C3.7 Modulating each other:** each generator reads the other's outputs, and its own, from the previous control interval. That is a delay of 16 samples, and the loop is bounded by C2.2 | Proposed |
| **C3.8 Seed and recall:** each generator's seed is saved with the project and with a preset, so that a session comes back moving as it was saved. Loading restarts the trajectory from the saved seed. A bounce from the start is repeatable only while nothing external or live modulates DRIFT: a performance modulated by the radio, MIC or a host is not claimed reproducible (owner, D6) | Owner (D6) |
| **C3.9 PANIC** stops sound, not modulation: DRIFT keeps moving through PANIC | Proposed. **D6** |
| **C3.10 The name clash:** the resonator's DRIFT knob and the generators share a name | Owner: open since 2026-12-01. **D7** |
| **C3.11 Labelled as internal:** DRIFT is the instrument's own randomness, shown as such beside the world's inputs | Owner (2026-12-01) |

**Built in A68** ([DRIFT-AUDIT.md](DRIFT-AUDIT.md); DQ-01 to DQ-13, PT-05 and PT-06's DRIFT forms): C3.1 to C3.9 as stated. The knobs keep the original's ranges (MIX −1 to +1, the others 0 to 1); a cable reaches a control through COUPLE, as ROOM's nine do. C3.10 (D7) and C3.11 wait for the panel: no production UI in this step. **A69** (the owner's review of A68): A and B in the original's ±2 (1 = 5 V), unclipped, C from them; every input clamps one cable to ±1 as it clamps several (C2.2), so nothing past 1 reaches a destination (DQ-14 to DQ-17). Eight ordinary knobs in both development editors and MIDI targets 54 to 61 (DQ-18, DQ-19); C3.10 and C3.11 still wait for the production panel ([A69.txt](evidence/A69.txt)).

## 4. The sample-and-hold

**The owner:** "one sample-and-hold utility with SIGNAL IN, TRIGGER IN and HOLD OUT, which accepts HITS (RADIO's and MIC's) as a trigger source" (2026-12-07); "Support trigger-driven sample-and-hold modulation" (2026-12-09).

| Contract | Source |
|---|---|
| **C4.1 Ports:** `sh.signal_in` (CV, up to four cables as C1.2), `sh.trigger_in` (trigger), `sh.hold_out` (CV, bipolar); under D9 (b), also `sh.trig_out`, an event each time it samples | Owner's three; IDs and the fourth proposed |
| **C4.2 On each trigger accepted** (§5), HOLD OUT takes SIGNAL IN's clamped sum at that control interval, unsmoothed, and keeps it unchanged until the next. A destination smooths it as any cable (C2.3), so a held step arrives in 20 ms, not as a click | Proposed (TG-02) |
| **C4.3 Before the first trigger,** and after a load: HOLD OUT is 0, so it changes nothing until something has triggered it | Proposed. **D8** |
| **C4.4 PANIC** keeps the held value (PANIC is about sound, C3.9) | Proposed. **D8** |
| **C4.5 SIGNAL IN unplugged** samples 0: no hidden noise source inside it. DRIFT C is the patched way to sample randomness | Proposed. **D8** |
| **C4.6 Not saved:** the held value is not part of the saved state or a preset (it is motion, not a setting) | Proposed |

## 5. Trigger semantics

**What exists:**
- `PortType::Trigger`: no depth, one cable per input, closes no loop, and an output connects only to an input of its own type (RT-27, A48). **No port uses it yet.**
- `TriggerDetector` hears a rise through 0.35 after the signal has been below 0.2, at least 80 ms after the previous one. STRIKE uses it on its CV.
- RADIO's HITS (`radio.activity_out`) and MIC's HITS (`room.activity_out`) are CV outputs.

**The question at the root (D9):** how HITS and DRIFT, which are CV, reach a trigger input. Two ways:

| | (a) Trigger inputs accept CV, through the detector | (b) Sources gain trigger outputs; across types stays refused |
|---|---|---|
| What changes | The refusal across types, accepted by the owner at A48, is lifted for CV into trigger inputs | New outputs: RADIO A's and B's HITS, MIC's HITS, and DRIFT A's and B's events |
| Where detection is | At each trigger input | At each source, once |
| The cables | A CV cable into a trigger input: what it is drawn as is unclear | A trigger cable is always a trigger cable: the owner's new UX requirement to tell audio, CV and trigger apart (A65) |
| Any CV as a trigger | Yes (LEVEL, BRIGHT, DRIFT's motion) | Only what declares a trigger output |
| Ports | None added | About five |

**Recommended: (b).** It keeps a type distinction the owner accepted and asks to make visible. It also matches the owner's words "compatible trigger sources" (LOOP, 2026-12-10). The cost is a handful of ports.

| Contract | Source |
|---|---|
| **C5.1 A trigger is an event,** carried as one control interval at 1 and otherwise 0. A trigger output fans out | Proposed |
| **C5.2 Trigger outputs, under (b):** `radio.hits_trig_out` and `room.hits_trig_out` fire through STRIKE's detector on their HITS (0.35 and 0.2, 80 ms), so they hear what STRIKE hears. `drift.a_trig_out` and `drift.b_trig_out` fire when their output's random segment starts a new target (the original's "interpolated random segments"). The static never fires one: **RADIO's HITS trigger output is broadcast-only** | Proposed; the static rule is Exists ([WORLD-RADIO-CATALOG.md](../WORLD-RADIO-CATALOG.md)). **D9, D10.** A67 found the rule not met: the tuner's static reaches RADIO's followers, so the trigger fired on it. **The owner (A67's review, 2):** "Preserve the existing RADIO AUDIO, LEVEL and HITS CV behavior. For the new RADIO HITS trigger output, derive events from the broadcast signal independently of synthesized tuner static." **Built in A68:** the trigger output has its own followers, on the broadcast before the static; RADIO's AUDIO, LEVEL and HITS CV are unchanged and still carry the static (the **legacy CV**, which every accepted patch uses: the default's HITS into STRIKE). TG-02: no trigger from 2 s of static, the CV still rising with it (a pin), and without static the two followers equal bit for bit |
| **C5.3 Once per rising edge:** an input acts once per event. A level held high fires once | Owner (item 4) |
| **C5.4 A minimum interval per input:** an event sooner than its interval after the last one accepted is dropped, never queued. The sample-and-hold 10 ms; LOOP's slice trigger 20 ms (§7); NEXT and PREV, §6 | Proposed. **D11** |
| **C5.5 One cable per trigger input,** as now | Exists. **D12** asks whether to allow several, joined (any event fires) |
| **C5.6 Loops:** a trigger cable closes no audio loop. A trigger path back to its own source (a receiver's HITS into its own NEXT) is allowed, and bounded by C5.4 and §6's rate | Exists (closes no loop); TG-12 |

## 6. RADIO A's and B's NEXT and PREV trigger inputs

**The owner's twelve requirements and TG-01 to TG-12** are in [MODULATION-AND-PATCH-FIELD.md](../MODULATION-AND-PATCH-FIELD.md). **RADIO B does not exist yet** (one receiver today; the second is P3's, essential). Its two inputs, and TG-04's and TG-07's B halves, are built with it.

| Contract | Source |
|---|---|
| **C6.1 Ports:** `radio.next_in` and `radio.prev_in` (RADIO A, the existing `radio.` IDs); `radio_b.next_in` and `radio_b.prev_in` | Owner (item 3); IDs Proposed |
| **C6.2 The same mechanism as the manual control:** an accepted event adds one step, forward or back, to that receiver's pending navigation. The message thread applies it through `navigate` and `selectStation`, as a MIDI-mapped NEXT does now (`Instrument::navSteps`, `src/Plugin.cpp`). The audio thread only counts, into an atomic per receiver and direction | Owner (items 6, 8); the path Exists for MIDI |
| **C6.3 Wrapping** in the receiver's loaded list. A list of one stays and requests nothing; an empty list does nothing | Owner (item 5); the edge cases Proposed |
| **C6.4 The request follows the selection, at a bounded rate:** a newer selection supersedes and cancels a pending request. A burst ends on the station it counted to. Requests never exceed the rate | Owner (item 8); Proposed in the requirements |
| **C6.5 The numbers:** each NEXT and PREV input accepts at most one event per **150 ms** (C5.4). Each receiver makes at most one network request per **1 s**, and at most **20 per minute**; past that, the selection still moves, and the request waits for the budget | Proposed. **D13** |
| **C6.6 No authority:** with RECEIVE off, an event moves the selection as the manual control does and connects nothing. No event switches RECEIVE on | Owner (item 9) |
| **C6.7 The static:** the manual change's static, only during the actual buffering, none added per event | Owner (item 10) |
| **C6.8 Independence:** A's events touch nothing of B's, and the reverse | Owner (item 7) |
| **C6.9 Not undoable:** a station change by trigger, like streaming, is not an undo step and not in the instrument state (UN-2, ES §2) | Owner's exclusions |

**Built for RADIO A (2026-12-11, A74),** tests first. Figures: [evidence/A74.txt](evidence/A74.txt), section 5. Not auditioned.
- **The engine** counts the accepted events of `radio.next_in` and `radio.prev_in` and does nothing else (`Engine::radioSteps`). The two ports are on a graph node of their own, so RADIO's HIT> may reach them (C5.6).
- **Each shell's timer** takes the count and selects the station by the path a MIDI-mapped NEXT takes: TUNE in the plug-in (`tuneToStation`), `selectStation` in the standalone. A step counted just before a state is restored is dropped. One counted just before PANIC is not: it still moves the selection, as PR-6 allows, and asks for nothing.
- **The limit** is `RequestBudget` in `src/ReceiverControl.h`. It can only delay a request; RECEIVE alone allows one.

**Read into C6.5 while building it, provisional, for the owner:**
- **A change the user makes never waits.** It counts in the budget, so it can make a trigger's request wait. So does RECEIVE's own first connection.
- **The limit is on station requests, not on connections.** A station whose address is a playlist or a redirect takes a second connection, and the receiver's own retries of a station that fails are as before.
- **A steady stream of events uses the 20 in about 20 s,** then the station playing stays for about 40 s while the selection moves on. The dial then shows a station that is not yet the one heard.
- **The plug-in also waits for TUNE to rest 250 ms,** as it always has (a host may automate TUNE). Events less than 250 ms apart therefore change the station only once they pause. In the standalone they change it about once a second.
- **An event changes something saved.** It moves TUNE, as the manual control does (TG-06), and TUNE is in the project and in the standalone's settings. So a steady stream keeps marking the host's project as changed, and the standalone's settings are rewritten while it runs. C6.9 keeps stations out of undo and of the instrument state; whether a triggered one should also stay out of what is saved is the owner's call.

**Tests:** TG-04, TG-06 and TG-08 to TG-12 for RADIO A, and PT-07. **Not covered:** TG-05 for lists of one to five stations and for an empty one (the list is always six today; it waits for the user's presets), and everything of RADIO B's (TG-04's and TG-07's other halves, and A into B).

## 7. LOOP's slice trigger (owner, 2026-12-10)

**The owner:** "Preserve the slice-playback trigger functionality from the original Tapestry VCV Rack module." "Expose a dedicated trigger input for playing/retriggering a slice." "Audit the original module's behavior before porting, including slice selection, retriggering and behavior during existing playback." "Support triggers from RADIO HITS, MIC HITS, DRIFT and other compatible trigger sources." "Preserve existing playback, splice editing, overwrite and overdub behavior." "Implement this alongside P2 trigger routing, not as a separate development cycle now."

### 7.1 The original, audited (`shortwavlabs/vcv-tapestry` at `48517c8`, read in place)

| | The original | Where |
|---|---|---|
| The input | "Play Gate" (`PLAY_INPUT`): high at 2.5 V or more, tested every sample. **Normalled high** when nothing is patched | `src/Tapestry.cpp` 487–496; `tapestry-core.h` `kGateTriggerThreshold` |
| A rising edge | **Retriggers:** every grain voice is reset and the first starts again at the current splice's start, offset by Scan (`retrigger (slide)`); playback is on. The same from stopped and **during playback**, with no fade | `tapestry-dsp.h`, `onPlayGate`; `tapestry-grain.h`, `retrigger` |
| The gate low | Playback goes on to the end of the current gene, then stops. **So a short trigger plays the slice once (one gene), and a gate held high loops it** | `tapestry-dsp.h`, the end-of-gene branch |
| Which slice | The current splice: chosen by NEXT (SHIFT, the "Next Gate") and by the Select CV (ORGANIZE). A splice change waiting for the end of a gene is applied there, and retriggers if the gate is high | `tapestry-dsp.h`, `onShiftTrigger` and the end of gene |

**In WILDBAND's port** ([LOOP.md](../p1/LOOP.md)):
- PLAY is normalled high, as written.
- PLAY is a toggle (N4).
- Gestures fade over 5 ms (N3).
- ORGANIZE is at 0, so the current splice is chosen by NEXT and MARK only.
- The gene is the whole splice in the plain loop (N1).

### 7.2 The contract

| Contract | Source |
|---|---|
| **C7.1 The port:** `loop.play_in`, a trigger input: "play the current slice from its start". It takes the ID already planned for LOOP's PLAY input, which no patch has saved yet. The PLAY button and its MIDI action stay the toggle they are (N4) | Owner (the input); Proposed (its ID and meaning) |
| **C7.2 An accepted event, while PLAYING:** the current splice restarts from its start (plus SCAN's offset, as the original's Scan), after N3's 5 ms fade out, with N3's fade in. The original restarts with no fade; the fade is WILDBAND's correction, so a retrigger never clicks | Owner ("retriggering"); the fade Proposed (N3) |
| **C7.3 While STOPPED:** it starts the current splice from its start, with N3's fade in | Owner (play); Proposed |
| **C7.4 After the event,** the splice either **loops** (A: as WILDBAND plays now; a later event retriggers it) or **plays once and stops** (B: the original's behaviour with a short trigger, the gate being low). | **D14** |
| **C7.5 While EMPTY, CAPTURING or OVERDUBBING:** nothing. A capture and an overdub keep their own course, and their write position is never moved by an event | Proposed (the owner's "Preserve ... overwrite and overdub behavior") |
| **C7.6 Which slice:** the current one, chosen as now (NEXT, MARK, the editor). The original's Select CV is not ported. `loop.next_in` and `loop.mark_in` stay planned trigger inputs, not part of this requirement. **Built in A72** (2026-12-11; OD-9, OD-10): read after the user's actions and before the slice trigger, so a NEXT and a slice event in one interval play the new splice | Proposed; A72 |
| **C7.7 Its minimum interval** is 20 ms: two N3 fades, out then in (C5.4) | Proposed. **D11** |
| **C7.8 Its sources:** any trigger output: RADIO's and MIC's HITS and DRIFT's events under D9 (b), the receivers and any later one | Owner |
| **C7.9 Nothing patched, nothing changes:** with no cable into `loop.play_in`, LOOP plays bit for bit as now: LQ-01's reference, LI-01 and the loop suites unchanged | Owner (preserve); the test Proposed |
| **C7.10 PANIC** stops LOOP as now (IR8). After PANIC the slice trigger is **held**: an event does nothing until the user's own PLAY gesture, or a new capture the user completes, rearms it (§7.4, PR-2) | Exists (IR8); Owner (A66; the capture: A69's review, built in A70) |

### 7.3 Acceptance tests (registered here, written and seen failing before the code)

| ID | Asserts |
|---|---|
| LT-01 | `loop.play_in` is a trigger input with a stable ID; only a trigger output connects to it; saved and restored by ID |
| LT-02 | From STOPPED, an event starts the current splice at its start (plus SCAN), with a 5 ms fade in and no sample above the fade's envelope |
| LT-03 | While PLAYING, an event restarts the current splice at its start, after a 5 ms fade out and a 5 ms fade in: no step at the junction |
| LT-04 | D14 as decided: the splice loops, or plays once and stops |
| LT-05 | EMPTY, CAPTURING, OVERDUBBING: an event changes nothing; the capture's and the overdub's samples are identical with and without the events |
| LT-06 | Events closer than the minimum interval are dropped; a burst into the input never stacks fades or makes a click |
| LT-07 | With nothing patched into it, LOOP's reference and suites are unchanged (C7.9) |
| LT-08 | From RADIO's HITS, MIC's HITS and DRIFT's events (as D9 decides), each retriggers the splice |
| LT-09 | The splice editor, MARK, NEXT, CLEAR, OVERDUB and PANIC behave as their existing tests say, with events arriving between them |

**Built in A69** ([A69.txt](evidence/A69.txt) §10 to §13): D14 (B), the splice once to the end of its gene; D11's 20 ms; D15's ID. After review, an event in a one-shot's own closing fade plays the splice again at that fade's end, rather than being dropped. LT-01 to LT-09 written and seen failing before the code, then passing.

**Corrected 2026-12-11 (A72, OD-9):** an event while a NEXT or a MARK waits for N3's fade is no longer dropped. At that fade's end it plays the splice they leave current, as a one-shot. A CLEAR, an edit, a retrigger already waiting, or a stop the player asked for still drop it. As A69 built it, such an event did nothing. Tests LT-14 (`LoopTests.cpp`, `RoutingTests.cpp`) and PT-11, PANIC in that fade.

### 7.4 PANIC and autonomous triggers (owner, 2026-12-10, A66; registered before any trigger code)

**The owner:** "Review the interaction between PANIC, continuously running DRIFT generators, sample-and-hold and LOOP's new trigger input. Autonomous triggers must not defeat emergency silence by immediately restarting LOOP after PANIC. Register an explicit rearming policy and regression tests before implementing this behavior. Preserve RECEIVE and MIC authorization boundaries."

**What PANIC does today** (Exists: `Instrument::requestPanic`, `Engine::panic`, `Loop::panic`):
- It revokes RECEIVE everywhere.
- It holds LOCAL until LOCAL is pressed, and MIC until its control is seen off and then on (A18).
- It stops LOOP, kept and STOPPED until PLAY (IR8), and clears every processor's audio state.

So every source of sound is held, and each is released only by **the user's own gesture on it**. After P2, two things keep moving through PANIC: DRIFT (D6) and the sample-and-hold's value (D8). Their events would be the first that could start sound with no one touching the instrument.

| Rule | Policy | Source |
|---|---|---|
| **PR-1** | PANIC stops sound, not modulation: DRIFT moves, the sample-and-hold keeps its value, and CV cables keep acting on parameters. A parameter moving cannot start sound by itself while every source is held | Owner (D6, D8) |
| **PR-2** | **LOOP's slice trigger is held by PANIC.** An event into `loop.play_in` after PANIC does nothing. It is not queued: an event while held never acts later. The trigger is rearmed only by the user's next PLAY gesture (the button or its MIDI action) that restarts LOOP, the gesture IR8 already asks for, or **(the owner, A69's review; A70) by a deliberate new capture the user completes**: CAPTURE ending a new loop's capture and leaving a loop playing. Starting a capture does not; events while capturing or overdubbing stay ignored; an empty or aborted capture does not (ended by PANIC, CLEAR, a retune or the reel's end), nor a layer's end (A70's reading). PANIC outranks earlier gestures and pending events. After it, events act as §7.2 says | Owner (the requirement; the capture gesture, A70) |
| **PR-3** | **Nothing else rearms:** no other event, cable made or moved, state or preset load, undo or redo, host automation or reset. A held trigger stays held until its gesture, as LOCAL and MIC do. The owner (A70): "Autonomous events, state restoration, automation and cable edits never rearm the trigger" | Owner (A70) |
| **PR-4** | **STRIKE's plucks** (`resonator.excite_cv_in`) are held by PANIC in the same way, until the user restarts a source (LOCAL, RECEIVE on, MIC on, or PLAY). Today nothing that can feed STRIKE moves after PANIC (its sources are held); DRIFT and the sample-and-hold would. Whether a pluck sounds with no input is shown by PT-06, not assumed | **Accepted by the owner (D21, 2026-12-10):** "Yes, hold them". **Built in A67,** with the sample-and-hold, the first STRIKE source kept through PANIC ([A67-step2.txt](evidence/A67-step2.txt), sections 8 and 9). **A68 (the owner, A67's review, 4):** PLAY releases it only when it restarts LOOP: the engine counts PLAY presses (button or MIDI) that start LOOP playing (`Engine::loopStarts`), so PLAY on an empty LOOP releases nothing. Step 4's trigger must not raise that count, nor LOOP's PLAY action, nor release the hold by itself. **RECEIVE against CC 120 (5):** a RECEIVE turned on after a CC 120 and before the shell's timer applies it is revoked by that PANIC; the timer now holds STRIKE again when its PANIC revokes RECEIVE (`Instrument::holdStrike`; PT-06, at both shells, in a fixed order). **Registered, not excluded:** from that grant to the timer's pass (at most one pass, 33 ms) the hold is released, so a pluck can sound until that pass's PANIC silences the engine; and a LOCAL, MIC or PLAY restart made in that same interval while RECEIVE was on is held again (held longer) |
| **PR-5** | **Authority is unchanged:** no event turns RECEIVE or MIC on, before or after PANIC. NEXT and PREV move the selection and connect nothing while RECEIVE is off (C6.6), and make no static then | Owner (C6.6, item 9) |
| **PR-6** | Every later trigger input that can start sound (a module's PLAY, a strike) follows PR-2 and PR-3; one that only moves a value (the sample-and-hold's, NEXT and PREV) is not held | Proposed |

**Regression tests,** registered now, written and seen failing with the trigger code (steps 2 to 5):

| ID | Asserts |
|---|---|
| PT-01 | After PANIC, events into `loop.play_in` from a running source leave LOOP STOPPED and its output exactly silent, for every event over 10 s |
| PT-02 | The user's PLAY after PANIC starts LOOP (IR8) and rearms the trigger: the next event retriggers the slice |
| PT-03 | Events while held are dropped: after the rearming PLAY, none of them acts |
| PT-04 | A state load, a preset, undo, redo, a cable made or moved and host automation each leave the trigger held |
| PT-05 | Through PANIC, DRIFT keeps moving and the sample-and-hold keeps its value; the instrument's output stays exactly silent while every source is held (the sample-and-hold's half in A67, HOLD OUT into STRIKE among its cables; DRIFT's in A68, A into STRIKE and B into CUTOFF) |
| PT-06 | STRIKE fed by DRIFT after PANIC: no pluck, and silence, until the user restarts a source (D21) (its sample-and-hold form written and passing in A67; DRIFT's in A68: four rises through 0.35 in 2.85 s of PANIC, no pluck; plucks again after LOCAL's gesture; 3 plucks with the hold removed) |
| PT-07 | No event (NEXT, PREV, the sample-and-hold's, DRIFT's, LOOP's) turns RECEIVE or MIC on; after PANIC, with RECEIVE revoked, triggered NEXT and PREV make no sound |
| PT-08 | PANIC during a capture or an overdub, then events: what was captured is kept (IR8), and no event acts until PLAY |
| PT-09 | (A70) After PANIC, a capture started holds the trigger while it records; the user's CAPTURE completing it rearms it, no PLAY counted; PANIC holds it again. A capture ended by CLEAR, PANIC, a CAPTURE in PANIC's block or a retune, and a layer's end, leave it held |
| PT-10 | (A70) The shell: the plug-in's processor in real time, PANIC from the editor's path and by CC 120, DRIFT A's events into LOOP's PLAY: exact silence and LOOP STOPPED after PANIC; the user's PLAY rearms; PANIC again, then a completed capture rearms |

**PT-01 to PT-04 and PT-08 built in A69**, red before the code, then green. In A69, PR-2's gesture was read conservatively: only a PLAY that restarts LOOP rearmed the trigger. A new capture, PLAY on an empty LOOP and a PLAY that stops LOOP did not. **The owner widened it in A69's review: a completed new capture rearms too** (A70: PT-04 loses its new-capture item, PT-09 and PT-10 built, each seen red; [MODULATION-AUDITION.md](MODULATION-AUDITION.md) row H). A PLAY made before PANIC in its block does not rearm it either.

## 8. The instrument state, transactions, and undo and redo

**The owner's order** ([EDITING-AND-PRESETS.md](EDITING-AND-PRESETS.md)): the state as one value first, then undo and redo, then randomization and presets. Below, the answers proposed to that document's six design questions (§3).

| # | Question | Proposed answer |
|---|---|---|
| 1 | What a step stores | **Whole states.** One instrument state is small: the parameters (some tens of floats), the explicit patch (at most 64 cables of two ends and a depth, `PatchState` bit for bit, ES-2), the switches and selections. A few kilobytes. A step is the state before and after one transaction |
| 2 | Host parameters | An undo applies each changed host parameter as a gesture does (begin, set, end). While it applies, recording is suspended, so the host's echo is not recorded twice |
| 3 | The host's own undo | The instrument does not report its steps to the host. Its keys are taken only while its editor has the keyboard (UN-8). **D16** |
| 4 | Where edits enter | One place on the message thread opens and closes a transaction: `begin (name)` and `end()`. Every editor gesture passes it: a knob drag, a DEPTH drag, a cable gesture (already one edit, PG-10), a switch, CLEAR, NEW, WILDBAND, a randomization and a preset load. The patch keeps entering through `editPatch`; the panels' direct writes are routed through it |
| 5 | The bound | **100 steps,** the oldest dropped; a few hundred kilobytes. **D17** |
| 6 | Session restoration | A restored session starts with an empty history (as proposed there) |

| Contract | Source |
|---|---|
| **C8.1 Not steps:** automation from the host, MIDI controllers, modulation by cables (DRIFT, the sample-and-hold, HITS), triggered station changes and LOOP's transport. They are performance or motion, not edits | Proposed (UN-2 extended); **D18** for MIDI controllers |
| **C8.2 Not in the state:** modulated values, held values (C4.6), DRIFT's current position (its seed is, C3.8), the station selected, streaming, RECEIVE, MIC, LOOP's audio and transport, PANIC | Owner (ES §2), extended here |
| **C8.3 Applying a state** uses an edit's own paths: parameters through their smoothing, the patch through `editPatch` with RD10's fades and C2.3's smoothing. No second path into the engine | Owner (ES-3, UN-5) |
| **C8.4 Real-time safety:** the history lives on the message thread. The audio thread sees only what an ordinary edit publishes | Proposed (UN-10) |
| **C8.5 Undo and redo across a structural change:** a step that restores a cable into a port that does not exist (a future build reading an older history) cannot happen: the history is never saved (UN-6) | Derived |

**Not in this round** (proposed): `drift_X.reseed_in` and `space.clear_in`, the other trigger inputs planned in the inventory. They wait for the trigger type's first users to be accepted. **D20.**

## 9. Order of work (proposed)

Each step's tests are written and seen failing before its code. Each step ends with I1 to I5 shown. No candidate is sealed unless the owner asks for one.

| Step | What | Depends on |
|---|---|---|
| 1 | **CV core:** polarity per output, several cables per control input, clamped sum, one smoother (§1, §2). I1 shown by the existing digests | D1 to D4 |
| 2 | **Triggers:** trigger outputs or the detector (D9), events and intervals (§5); the sample-and-hold (§4) | 1; D8 to D12 |
| 3 | **DRIFT A and B:** the audit (as LOOP's L0), the port, outputs A, B and C (§3) | 1, 2; D5 to D7 |
| 4 | **LOOP's slice trigger** (§7), with step 2's trigger routing, not as a separate cycle | 2; D14 |
| 5 | **RADIO A's NEXT and PREV** (§6). B's two inputs with the second receiver | 2; D13 |
| 6 | **The instrument state and undo** (§8); then randomization and presets, after it | D16 to D18 |

## 10. Decisions for the owner

| # | Decision | Recommended |
|---|---|---|
| D1 | Polarity declared per CV output (today's unipolar, DRIFT and HOLD bipolar), or every CV bipolar | **Per output**: today's values stay exactly (I1) |
| D2 | Up to four cables per control input; the patch's 64 cables enough | **Four; 64 kept** until the inventory is final |
| D3 | STRIKE with several cables: hits on the clamped sum, back-off on its positive part | **Yes** |
| D4 | The sum clamped to ±1 before COUPLE and the knob (C2.2) | **Yes** |
| D5 | C = (A + B) / √2 clamped to ±1; or (A + B) / 2 (never clips, quieter); or another meaning of "normalized" | **(A + B) / √2, clamped** |
| D6 | DRIFT's seed saved with the project and presets, the trajectory restarted from it on load; DRIFT keeps moving through PANIC | **Both yes** |
| D7 | The name clash: the generators "DRIFT A" and "DRIFT B" and the resonator's knob renamed, or the generators renamed | **For the control-contract review**; no rename now |
| D8 | The sample-and-hold: 0 before its first trigger and after a load; PANIC keeps the held value; an unplugged SIGNAL IN samples 0 | **As stated** |
| D9 | How HITS and DRIFT reach a trigger input: (a) trigger inputs accept CV through the detector, or (b) trigger outputs, across types still refused. **Under (b), TG-12 as registered does not hold:** it has the sample-and-hold driving NEXT and PREV, and HOLD OUT is CV. Choosing (b) means either amending TG-12 (the owner's) or giving the sample-and-hold a trigger output (an event each time it samples) | **(b), with a trigger output on the sample-and-hold**, so TG-12 stands as registered |
| D10 | DRIFT's trigger: an event at each new random segment | **Yes**, confirmed by the audit of step 3: a new segment begins at each phase wrap and only there, `speed_hz` times a second ([DRIFT-AUDIT.md](DRIFT-AUDIT.md) §2) |
| D11 | Minimum intervals: the sample-and-hold 10 ms, LOOP's slice trigger 20 ms | **As stated** |
| D12 | One cable per trigger input (as now), or several joined | **One**, as now |
| D13 | NEXT and PREV: one event per 150 ms per input; per receiver one request per second, twenty per minute | **As stated**, revisable after use |
| D14 | LOOP's slice trigger: the splice **loops** after an event (A), or **plays once and stops** (B, the original's behaviour with a short trigger). Under (B), "once" is the original's: to the end of the current gene. In the plain loop (N1, the default) the gene is the whole splice; with SIZE up, it is one grain's length, so a trigger plays a short burst, as the original does | **(B):** it preserves the original's slice playback, which is what the owner asked to keep; the PLAY toggle stays for looping |
| D15 | `loop.play_in` takes the slice trigger's meaning (its planned ID, never saved yet), the PLAY toggle staying a button and MIDI action | **Yes** |
| D16 | The instrument's undo kept apart from the host's: no steps reported to the host | **Yes** |
| D17 | The history's bound | **100 steps** |
| D18 | Whether a MIDI controller's moves are undo steps | **No:** they are performance, like automation |
| D19 | The hosted editor check: a drag crossed by real mouse input reported "not established" rather than a failure ([A65-vst3.txt](evidence/A65-vst3.txt)) | **Yes:** it says what the run could not establish, and changes no assertion about the product |
| D20 | `drift_X.reseed_in` and `space.clear_in` left for a later round | **Yes** |
| D21 | STRIKE's cable plucks held by PANIC until the user restarts a source (§7.4, PR-4) | **Yes**: the one trigger already in the instrument that DRIFT could fire after PANIC. **The owner, 2026-12-10: "Yes, hold them"** |

## 11. The owner's decisions (2026-12-10, A66)

**The owner:** "Approve the proposed contracts in MODULATION-DESIGN-REVIEW.md, with the following dispositions and refinements." Each row below is the owner's; where it refines a contract, the refinement governs.

| # | The owner's disposition | What it changes here |
|---|---|---|
| D1 | Per-output CV polarity | C1.1 as written |
| D2 | Four cables per CV input; 64 cables in all, provisionally. "Reassess capacity against the complete port inventory before feature freeze" | C1.2; a capacity reassessment is registered before feature freeze |
| D3 | Accept. "Preserve existing single-cable STRIKE behavior" | C2.6, with one cable exactly as today |
| D4 | Accept | C2.2 |
| D5 | (A + B) / √2, clamped to ±1. "Include correlated and cross-modulated generators in the tests and musical audition" | C3.5; DRIFT's tests and its audition include A and B correlated and modulating each other |
| D6 | Saved independent seeds, the trajectory restarted on load; DRIFT moves through PANIC. "Do not claim deterministic reproduction of externally modulated or live-source performances" | C3.8 and C3.9, C3.8 reworded |
| D7 | Naming deferred to the control-contract review | C3.10 |
| D8 | Accept | C4.3 to C4.5 |
| D9 | (b), with the sample-and-hold's trigger output. "Preserve strict distinctions between audio, CV and trigger cables" | C4.1, C5.2; TG-12 stands |
| D10 | Accept, subject to the original DRIFT's audit | C5.2's DRIFT events |
| D11 | The intervals, provisionally | C5.4, C7.7 |
| D12 | One cable per trigger input | C5.5 |
| D13 | The navigation and request limits, provisionally | C6.5 |
| D14 | (B), one-shot, preserving the original's gene-length behaviour | C7.4: an event plays to the end of the current gene and stops |
| D15 | Accept. "The manual PLAY button and its MIDI action remain toggles" | C7.1 |
| D16 | An independent instrument undo. "Preserve correct notifications to host parameters, automation compatibility and keyboard focus ownership" | §8, rows 2 and 3 |
| D17 | 100 transactions | §8, row 5 |
| D18 | MIDI performance, host automation and modulation are not undo steps. "Ensure unrelated undo transactions do not inadvertently rewind live performance state" | C8.1, C8.2: an undo restores only what its transaction changed |
| D19 | Inconclusive for demonstrably interrupted runs. "Require uninterrupted reruns rather than treating inconclusive results as passes" | The hosted check reports such a run inconclusive and fails its run: only an uninterrupted rerun passes |
| D20 | Deferral accepted | — |

**The owner's additional requirements:**
- **PANIC and autonomous triggers:** §7.4, registered before the trigger code. D21, asked afterwards: "Yes, hold them" (PR-4).
- **Built:** step 1 (C1, C2: [A66-step1.txt](evidence/A66-step1.txt)); step 2, C4 and C5 for HITS's trigger outputs and the sample-and-hold, with PR-4 ([A67-step2.txt](evidence/A67-step2.txt)). C5.2's static rule is not met: the tuner's static reaches HITS (A67, for the owner).
- **The hosted check:**
  - Record the evidence of interference without claiming that the original VST3 failures are explained.
  - Where feasible, reproduce the interference under control.
  - Require explicit candidate bundle paths.
  - Keep the formal Logic and Live qualification ([A66-harness.txt](evidence/A66-harness.txt)).
- **The sequence:** §9's six steps, in that order. Randomization and presets come only after the transaction foundation is accepted. Accepted patching, existing DSP, saved states and parameter identities are kept throughout (I1 to I5).

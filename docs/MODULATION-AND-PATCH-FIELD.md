# WILDBAND — Modulation and the patch field: requirements

**Status:** owner's direction, 2026-12-01 (product architecture clarification). Requirements for P2 and for every DSP module from now on; nothing here is implemented by this document, and no production UI or Blender work starts from it. What is marked *proposed* is the agent's, for the P2 design review and the control-contract review. What exists today: [inventory](PORTS-AND-PARAMETERS.md).

## Direction (owner)

Every musically meaningful parameter of every production module is designed for modulation **from the outset**. The eventual interface has **one consolidated patch field, inspired by Moog's semi-modular instruments**, extending the patch bay that exists. It may be large: **no limit on sockets is set before the functionality is complete and the control contract has been reviewed.** Its layout and socket geometry are decided then, not now.

| Requirement | Meaning |
|---|---|
| Typed, stable ports | Audio, CV and gate/trigger. An ID, once saved in a patch, is never renamed or reused |
| A destination for every musically meaningful continuous control | Of every module, existing ones included |
| Trigger inputs | For discrete musical actions (a strike, a model step, a station hop, a LOOP slice) |
| Several sources per destination | With defined combination, scaling, smoothing and clamping |
| Independent bipolar depth | Per connection, not per input |
| Fan-out | Of audio and of modulation outputs |
| Grouped by module | Inputs and outputs plainly told apart |
| A compelling normalled configuration | The instrument plays without a cable |
| Protection | Against unsafe feedback, uncontrolled event rates and invalid routing |
| **Never modulated** | Network authorization, permissions and safety-critical controls |

## What each new module has to bring (owner)

Part of its implementation contract, reviewed before its code, and entered in the [inventory](PORTS-AND-PARAMETERS.md) in the same change:

| | To state |
|---|---|
| Parameters | ID, range, default, law, unit, smoothing, whether the host sees it, whether it is saved |
| Modulation destinations | One per musically meaningful continuous parameter; what full depth does in each direction; where it clamps |
| Triggers | The action, its threshold and re-arm, its highest rate, what happens above that |
| Audio ports | In and out, channels, what each is normalled to, delay |
| Control outputs | Meaning, range, how it is smoothed, what it reads when there is nothing to read |
| Supported rates | At which rate a destination is evaluated, and what a faster source becomes |
| What is excluded | And why |

## Semantics to settle at the P2 design review (*proposed*)

**The review's proposed contracts and the owner's outstanding decisions (2026-12-10):** [p2/MODULATION-DESIGN-REVIEW.md](p2/MODULATION-DESIGN-REVIEW.md).

- **Combination:** a destination adds its connections, each `depth × source`, depth −1 to +1; COUPLE stays the master depth of all of them; the sum is scaled by the destination's own law and clamped to its range once, after the knob. A source that is missing, stale or denied contributes exactly 0, at any depth, so that nothing changes when it goes.
- **Scaling:** what depth +1 of a full-scale source does is stated per destination in its own unit (semitones, octaves, seconds), and a destination's law does not depend on how many connections it has.
- **Smoothing:** once, at the destination, with a stated time; a cable plugged, pulled or moved never steps. Audio-rate modulation only where a module declares it.
- **Gates and triggers:** their own type. A CV into a trigger input becomes one through a threshold with hysteresis, as STRIKE does today, stated in the contract. A trigger output into a CV input is not a connection.
- **Rates:** every trigger input has a minimum interval; an action that costs the network (a station hop), the disk or another process has a far longer one and a budget per minute, whatever its sources do.
- **Routing:** checked off the audio thread, published whole; the audio thread never sees half a patch. A loop through audio processors exists only where a declared, delayed and bounded feedback point carries it; RP-21 applies to it, by its amended method, with the loop settled. PANIC clears every path.
- **Capacity:** fixed, sized at the review from the finished inventory.
- **Audio routing (registered 2026-12-06, brought forward by the owner):** its semantics (normals, override, summing, loops, latency, repatching) are in [p2/ROUTING.md](p2/ROUTING.md). What is above for modulation stays proposed for the control-contract review.

**Never a destination** (decided in substance by the owner; the list *proposed*): RECEIVE and any authorization to connect; station addresses, catalog and provider settings; microphone, location and phone permissions and pairing; PANIC; the output ceiling and other protections; MIDI LEARN; audio device settings; saving and loading; LOOP's capture arming, unless the contract says otherwise. Tuning among stations already authorized, and hopping within a rate limit, are musical and may be destinations.

## Triggers, the sample-and-hold and the receivers' NEXT and PREV (owner, 2026-12-09; registered before any code)

**The owner's requirements, for the remaining P2 modulation and dual-receiver work** ("a roadmap and requirements addition, not a request to interrupt the current patching interaction corrections"):

1. "Introduce a distinct trigger signal type alongside audio and continuous CV."
2. "Support trigger-driven sample-and-hold modulation."
3. "Expose independent NEXT and PREV trigger inputs on both RADIO A and RADIO B."
4. "Respond once per rising edge."
5. "Wrap station selection around each receiver's loaded station list."
6. "Use the same station-selection mechanism as the manual NEXT and PREV controls."
7. "Preserve independent receiver state."
8. "Handle rapid triggers, asynchronous station requests, cancellation and request rate limiting without blocking the audio thread."
9. "Trigger inputs must never enable RECEIVE or independently authorize network access."
10. "Preserve the existing tuner static behavior during triggered station changes."
11. "Support cross-patching between modulation generators and receivers."
12. "Register regression tests for these behaviors."

**What exists today** (read from the code, 2026-12-09):
- `PortType::Trigger` is defined beside Audio and CV (`src/Patch.h`; RT-27, A48): no depth, one cable per input, closes no loop, an output connects only to an input of its own type. **No port uses it yet.**
- `TriggerDetector` (`src/Patch.h`): a rise through 0.35 after the signal was below 0.2, at least 80 ms after the previous one. STRIKE uses it.
- RADIO's HITS and MIC's HITS are CV outputs. There is one receiver; RADIO B is P3's ([ROADMAP.md](ROADMAP.md), RADIO).
- The manual PREVIOUS and NEXT, by button or MIDI, go through `navigate` and `selectStation` in both shells (`src/Main.cpp`, `src/Plugin.cpp`). A station is requested only after RECEIVE.

**Derived here, to be confirmed at the control-contract review** (none of it is the owner's yet):
- Each edge the trigger input accepts moves that receiver's selection by one station. The network request follows the selection, at a bounded rate: a newer selection supersedes and cancels a pending one, so a burst ends on the station it counted to, and no edge is answered twice.
- A list of one station: NEXT and PREV stay on it and request nothing. An empty list: nothing.
- RADIO A keeps the `radio.` IDs, which are never renamed; RADIO B's are new ([planned ports](PORTS-AND-PARAMETERS.md)).

**Open, to be settled with the tests and before the code:**
- How a CV source reaches a trigger input. The code refuses a cable across types; the semantics above propose that a CV into a trigger input becomes one through a threshold with hysteresis. The owner's sample-and-hold "accepts HITS", and HITS are CV. Either HITS (and DRIFT, for item 11) gain trigger outputs, or trigger inputs accept CV through the detector.
- The sample-and-hold's value before its first trigger, and after PANIC and a load.
- The request rate's numbers (the minimum interval and the budget per minute) for a station change, per receiver.

**Already required, and kept:** each receiver connects only after its own RECEIVE, never restored ([ROADMAP.md](ROADMAP.md), RADIO); RECEIVE is never a destination (above); RADIO's HITS trigger output is broadcast-only, so the static fires no trigger ([WORLD-RADIO-CATALOG.md](WORLD-RADIO-CATALOG.md)); RADIO's AUDIO, LEVEL and HITS **CV** outputs keep carrying the static, as they always have and as every accepted patch uses them (the owner, A67's review; built in A68, C5.2); at most two live stream sessions; the static fills only an actual buffering gap.

**Registered regression tests** (TG-01 to TG-12; written and seen failing before the code they test). **RADIO A's inputs are built (A74),** with the questions above settled in [the design review](p2/MODULATION-DESIGN-REVIEW.md), §6: TG-04, TG-06 and TG-08 to TG-12 pass for A. TG-05 is met for today's list of six only. RADIO B's halves, and TG-07, wait for RADIO B:

| ID | Asserts | Item |
|---|---|---|
| TG-01 | The trigger type: a trigger output connects to a trigger input; across types, as settled above (refused, or through the detector); no depth; one cable per input; closes no loop; saved and restored by ID | 1 |
| TG-02 | The sample-and-hold: on each trigger, HOLD OUT takes SIGNAL IN's value and keeps it, unchanged, until the next; its value before the first trigger and after PANIC and a load as settled | 2 |
| TG-03 | Once per rising edge: a signal held high fires once; a falling edge and a level fire nothing; a rise closer than the minimum interval fires nothing. **The timing is provisional, pending the modulation design review** (owner, 2026-12-09); the interval is proposed, under Rates above, not the owner's | 4 |
| TG-04 | Four trigger inputs, NEXT and PREV on RADIO A and on RADIO B; each moves only its own receiver, in its own direction | 3, 7 |
| TG-05 | Wrapping: NEXT on the last loaded station gives the first, PREV on the first gives the last, for lists of each length from one to six; the empty list does nothing | 5 |
| TG-06 | The same mechanism: a triggered NEXT or PREV gives the same selection, request, TUNE position and saved state as the manual control, in the standalone and the plug-in | 6 |
| TG-07 | Independence: triggers into A change nothing of B (selection, request, buffer, static, RECEIVE), and the reverse | 7 |
| TG-08 | Rapid triggers: a burst ends on the station counted; superseded requests are cancelled; requests never exceed the rate limit; RECEIVE switched off cancels a pending one | 8 |
| TG-09 | The audio thread: no lock, allocation, wait or network call is made on it for a trigger or a request, under bursts into all four inputs | 8 |
| TG-10 | No authority: with RECEIVE off, no trigger connects or makes a network request, and none switches RECEIVE on; with it on, a trigger makes no request that the manual control would not | 9 |
| TG-11 | The static: during a triggered change, the static is the manual change's, at the same STATIC, only during the actual buffering, and none is added per trigger | 10 |
| TG-12 | Cross-patching: generator to receiver (DRIFT and the sample-and-hold into NEXT and PREV), receiver to generator (HITS and LEVEL into the sample-and-hold), A's HITS into B's NEXT and B's into A's, and a receiver into its own NEXT: each works, bounded by the rate limit, with no trigger from the static | 11 |

## DRIFT's two generators in the field (essential, 2026-12-01; the engine, ports and parameters built in A68, the panel not yet)

Two instances of one implementation, `drift_a` and `drift_b` ([their ports](PORTS-AND-PARAMETERS.md), [the audit](p2/DRIFT-AUDIT.md)): each gives CV outputs that fan out to any destination, and each of its continuous controls (SPEED, RANGE, OFFSET, MIX) is a destination, the other generator's included; both have an input the MIX control blends in. Grouped as a module of their own, outputs and inputs plainly told apart. The CV type carries sign (A66), and the seeds are saved and restored as D6 decided (C3.8). Their excluded destinations are the general ones.

## What this changes in what exists (*proposed*, for P2)

P1-R's interfaces stay as they are and are not reopened: six CV inputs on the resonator, one cable each, unipolar sources. P2 adds, without renaming anything: several connections per input; destinations for MIX, LEVEL, STATIC, TUNE (bounded) and DISSOLVE's own time, density, spray, regeneration, damping and place blend; a trigger input beside STRIKE's CV; a trigger for the model; the mixer's channels and sends; GLUE's amount, after the mixer ([GLUE](p2/GLUE.md)). DISSOLVE borrows the resonator's knobs today; whether it gets its own is for the control-contract review.

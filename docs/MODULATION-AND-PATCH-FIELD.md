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

- **Combination:** a destination adds its connections, each `depth × source`, depth −1 to +1; COUPLE stays the master depth of all of them; the sum is scaled by the destination's own law and clamped to its range once, after the knob. A source that is missing, stale or denied contributes exactly 0, at any depth, so that nothing changes when it goes.
- **Scaling:** what depth +1 of a full-scale source does is stated per destination in its own unit (semitones, octaves, seconds), and a destination's law does not depend on how many connections it has.
- **Smoothing:** once, at the destination, with a stated time; a cable plugged, pulled or moved never steps. Audio-rate modulation only where a module declares it.
- **Gates and triggers:** their own type. A CV into a trigger input becomes one through a threshold with hysteresis, as STRIKE does today, stated in the contract. A trigger output into a CV input is not a connection.
- **Rates:** every trigger input has a minimum interval; an action that costs the network (a station hop), the disk or another process has a far longer one and a budget per minute, whatever its sources do.
- **Routing:** checked off the audio thread, published whole; the audio thread never sees half a patch. A loop through audio processors exists only where a declared, delayed and bounded feedback point carries it; RP-21 applies to it, by its amended method, with the loop settled. PANIC clears every path.
- **Capacity:** fixed, sized at the review from the finished inventory.
- **Audio routing (registered 2026-12-06, brought forward by the owner):** its semantics (normals, override, summing, loops, latency, repatching) are in [p2/ROUTING.md](p2/ROUTING.md). What is above for modulation stays proposed for the control-contract review.

**Never a destination** (decided in substance by the owner; the list *proposed*): RECEIVE and any authorization to connect; station addresses, catalog and provider settings; microphone, location and phone permissions and pairing; PANIC; the output ceiling and other protections; MIDI LEARN; audio device settings; saving and loading; LOOP's capture arming, unless the contract says otherwise. Tuning among stations already authorized, and hopping within a rate limit, are musical and may be destinations.

## DRIFT's two generators in the field (*proposed*; essential, 2026-12-01)

Two instances of one implementation, `drift_a` and `drift_b` ([planned ports](PORTS-AND-PARAMETERS.md)): each gives CV outputs that fan out to any destination, and each of its continuous controls (SPEED, RANGE, OFFSET, MIX) is a destination, the other generator's included; both have an input the MIX control blends in. Grouped as a module of their own, outputs and inputs plainly told apart. Two questions for the control-contract review: **the CV type must carry sign** (today's is 0 to 1), and how a trajectory is seeded, saved and reset. Their excluded destinations are the general ones.

## What this changes in what exists (*proposed*, for P2)

P1-R's interfaces stay as they are and are not reopened: six CV inputs on the resonator, one cable each, unipolar sources. P2 adds, without renaming anything: several connections per input; destinations for MIX, LEVEL, STATIC, TUNE (bounded) and DISSOLVE's own time, density, spray, regeneration, damping and place blend; a trigger input beside STRIKE's CV; a trigger for the model; the mixer's channels and sends; GLUE's amount, after the mixer ([GLUE](p2/GLUE.md)). DISSOLVE borrows the resonator's knobs today; whether it gets its own is for the control-contract review.

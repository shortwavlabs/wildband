# WILDBAND — Saved MIDI targets by name (GC-2): requirements and regression (registered before the change)

**Status:** registered 2026-12-03, before any code.
- **The owner's direction (same day):** GC-2 of [GLUE.md](../p2/GLUE.md) is a prerequisite for adding **any** host parameter, ROOM's included.
- **Where the rules live:** the [inventory](../PORTS-AND-PARAMETERS.md) carries them for every future parameter.

## The defect, in the source as it is

`main` at the integration, whose source is `46a5101`'s.

- **The plug-in's state 3 carries an optional `midiMap`**, for example `c21=3 n60=14`: a controller or note number, then the **target number**.
- **Targets are positions, not names:**
  - 0 to 9 are the ten knobs, in `Param` order.
  - The actions are numbered from `kNumParams`: PREVIOUS is 10, NEXT 11, and the six stations 12 to 17 (`src/Instrument.h`).
- **So one more parameter re-points every saved action:**
  - A saved PREVIOUS (10) would move the new parameter's knob.
  - A saved NEXT (11) would read as PREVIOUS.
  - Each station would read as the one before it, and the first as NEXT.
  - Nothing reports it.
- **The standalone is not affected.** It saves a knob's controller under the knob's name (`ccTUNE`), and an action under its place among the actions (`ccAction0` is PREVIOUS). A new parameter moves neither. It is not changed here.

## Requirements

| | Requirement |
|---|---|
| MT-1 | **Saved by name.** A target is saved by a stable identifier, never renamed or reused:<br>• a knob by its parameter ID: `tune`, `pitch`, `shape`, `tone`, `couple`, `drift`, `feedback`, `mix`, `level`, `static`;<br>• an action by `previous`, `next`, `station1` to `station6` |
| MT-2 | **Earlier states keep their meaning.** A `midiMap` written by an earlier build is **format 1**. Its numbers are read through a frozen table: the numbering of `46a5101`, as listed above. They are never read through the current enumeration |
| MT-3 | **An older build never reinterprets a newer mapping.**<br>• The named map is a new optional attribute, `midiTargets`, which older builds ignore.<br>• For them, `midiMap` is still written in format 1, for exactly the targets format 1 can name.<br>• A target format 1 cannot name (a parameter added later) is left out of `midiMap`, never given a number |
| MT-4 | **Reading:**<br>• With `midiTargets` present, it is read and `midiMap` is ignored.<br>• An unknown name (a newer build's target) is skipped, never mapped elsewhere.<br>• Malformed words are skipped, as today |
| MT-5 | **Nothing else in the state changes:** version 3, the parameters' IDs and order, the patch and RECEIVE's mapping |
| MT-6 | **Format 1's table is fixed at 18 targets,** checked when the code compiles. Adding a parameter changes neither it nor the meaning of a saved map |

## Tests (registered before the change)

| | Case | Passes when |
|---|---|---|
| MC-01 | Every target mapped, by controller, and the actions also by note; saved and restored into a new instance | The same map comes back |
| MC-02 | **Format-1 states, as `46a5101` writes them:**<br>• in process, each target number 0 to 17, by controller;<br>• the actions also by note | Each restores to the target of the same name. PREVIOUS stays PREVIOUS, station 6 stays station 6 |
| MC-03 | **What the new build writes:**<br>• `midiTargets` with names;<br>• `midiMap` in format 1, equal word for word to what `46a5101` writes for the same map | Both present; `midiMap` equal |
| MC-04 | **An older build reads a new state:**<br>• the sealed `46a5101` VST3 (`auditions/p1r-ui`), loaded in this process;<br>• it restores the new build's state with every target mapped, then writes its state back | Its `midiMap` is the same map, in format 1: nothing reinterpreted. The candidate's checksums are verified before and after |
| MC-05 | **Unknown and malformed words:**<br>• `midiTargets` with an unknown name (`glue`), a malformed word, and a valid one;<br>• a state with both attributes, which disagree | The valid one is mapped, nothing else. With both present, `midiTargets` wins |
| MC-06 | **Restoring replaces the whole map:** an instance with a map, restored with a state that has none | No mapping remains (as today: PU-02) |

**The negative control** is run before the change, on the source of `46a5101`:
- **MC-03 fails:** there is no `midiTargets`.
- **MC-05 fails:** `midiTargets` is ignored, so its valid word is not mapped.
- **The hazard itself cannot be run on the original,** because it needs a parameter that does not exist yet. It is shown by reading the source, above. MT-6's compile-time check is what keeps it from returning.

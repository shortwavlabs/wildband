# WILDBAND — Saved MIDI targets by name (GC-2): requirements and regression (registered before the change)

**Status:** registered 2026-12-03, before any code.
- **The owner's direction (same day):** GC-2 of [GLUE.md](../p2/GLUE.md) is a prerequisite for adding **any** host parameter, ROOM's included.
- **Where the rules live:** the [inventory](../PORTS-AND-PARAMETERS.md) carries them for every future parameter.
- **Implemented the same day,** tests first (tests `cef8d84`, change `aedb8ce`); the negative control and regression are in [the evidence](evidence/midi-targets.txt).
- **Strict parsing (the owner's review, 2026-12-04):** MT-7 to MT-9 registered below before the change; tests `47c6fe3`, change `1c4effe`; the negative control failed as registered, then MC-01 to MC-10 pass, and the full regression passes on #48's head `00c3999`, which contains it ([evidence](evidence/midi-targets.txt)). Development integration authorized by the owner (2026-12-04). Not installed; no host qualification claimed.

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

## Strict parsing (the owner's review of #47, 2026-12-04; registered before the change)

**The defect, in the source as it is (`fec6a98`):** the number in a saved word is read with JUCE's `getIntValue`, which reads what digits it finds and gives 0 for none.
- **So a malformed word becomes a mapping:** `cx=tone`, `c=tone` and `cc21=tone` each map **CC 0** to TONE. `c21x=tone` maps CC 21. A format-1 number too long for an `int` wraps.
- **The same reading** is used for RECEIVE's saved controller and note (`receiveCc="x"` maps RECEIVE to CC 0) and for the standalone's settings (`ccTUNE=""` maps CC 0 to TUNE).
- **CC 120 is PANIC** (All Sound Off). The plug-in takes it before any mapping and LEARN never captures it, but a saved map that names CC 120 is restored as a mapping that can never fire.

| | Requirement |
|---|---|
| MT-7 | **Syntax.** A saved word is `c` or `n`, then a controller or note number, `=`, and a target. The number is decimal, 0 to 127, in the form this build writes: digits only, no sign, no leading zero (`0` itself is valid). In format 1, the target number is the same, 0 to 17. A note maps only an action, as LEARN does. Any other word is skipped whole: it never maps CC 0, note 0 or anything else, and the valid words beside it are still read |
| MT-8 | **CC 120 is never a mapping.** A saved word for CC 120 is skipped, in either attribute and in the standalone's settings. Only 120 is reserved: the other controllers are read as before. Note 120 is a note like any other |
| MT-9 | **The same reading everywhere a MIDI number is restored:** RECEIVE's `receiveCc` and `receiveNote` (anything but a valid number is no mapping; RECEIVE's controller stays 0 to 119, as today), and the standalone's `ccTUNE`…, `ccAction0`… and `noteAction0`… |

| | Case | Passes when |
|---|---|---|
| MC-07 | **Malformed words in a state:**<br>• `midiTargets` with `cx=`, `c=`, `cc21=`, `c21x=`, `c+22=`, `c-1=`, a leading zero, `c128=`, `n128=`, a note on a knob, and two valid words;<br>• `midiMap` (format 1) with the same kinds of word, a target number with a leading zero, one too long for an `int`, and one valid word | Only the valid words are mapped; CC 0 and note 0 stay unmapped |
| MC-08 | **CC 120 in a state:** `c120=` in `midiTargets` and in `midiMap`, beside `c121=` and `n120=` | CC 120 is not mapped; CC 121 and note 120 are |
| MC-09 | **RECEIVE's mapping in a state:** `receiveCc` and `receiveNote` malformed (`x`, empty, a leading zero), then 120, then valid | No mapping for the first two; the valid pair restores |
| MC-10 | **The standalone's settings** (`wildband_settings_check`): malformed, out-of-range and CC 120 values for knobs and actions, beside valid ones including CC 0 and note 0 | Only the valid ones are mapped, CC 0 and note 0 among them |

**The negative control** is run before the change, on `fec6a98`:
- **MC-07, MC-08 and MC-10 fail:** malformed words map CC 0 (and others); CC 120 is mapped.
- **MC-09 fails** on its malformed values (RECEIVE on CC 0); its CC 120 and valid cases pass, since RECEIVE's controller is already bounded to 0–119.

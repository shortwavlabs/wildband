# WILDBAND — P2, every connection a cable: the sixth routing candidate (audition, installation and rollback)

**Prepared for a sixth candidate, `auditions/p2-routing-6`, which is not sealed yet: sealing it awaits your approval.** Once sealed, its commit is in `COMMIT` and its files are in `SHA256SUMS`. It is a musical audition build, **not qualification**:
- RT-01's row 10 is unresolved, and red (row R1 below);
- RP-05 at 88.2 kHz is unresolved, and red (row P1);
- LI-01's comparisons with PANIC, and from PANIC on, are open: not measured, and red;
- RT-13 is not run;
- no held-out fixture is entered or run (A47).

The build installs nothing; installing is your step (section 3). The earlier candidates are kept as they were. `p2-routing-5` (`ebe6484`) is the "before" for comparison.

**What changed since `p2-routing-5`** ([ROUTING.md](ROUTING.md) §16.14):
- **A cable's plugs.** Each cable has a plug at each end: the solid part just outside the socket. Drag a plug to move that end, or into empty space to pull the cable out. No click first. The gestures are listed before the checklist.
- **G2's click before a drag from an output is gone,** and so is its white dot. An output's socket always starts a new cable.
- **No sound is changed.** Only the patch field's code changed: LOOP, VOICE, KORUPT, the mixer and the engine are as you auditioned them in `p2-routing-5`.

Run the commands from inside `auditions/p2-routing-6`, with **Logic and Live closed** until section 4.

## 1. Before

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
tools/installed_identity.sh ../p2-routing-5/build
```

The build marked MATCHES is your rollback target. If nothing matches, give the folder of the build you last installed instead.

## 2. The standalone needs no installation

```bash
open build/WILDBAND_artefacts/Release/WILDBAND.app
```

If the window says NO AUDIO DEVICE, choose the interface under **AUDIO…**, Output. The radio waits for **RECEIVE**; LOCAL plays without it.

## 3. Installing the plug-ins (your step)

Move `~/Library/Audio/Plug-Ins/Components/WILDBAND.component` and `~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3` to the Trash, then:

```bash
ditto build/WILDBAND_Plugin_artefacts/Release/AU/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto build/WILDBAND_Plugin_artefacts/Release/VST3/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

```bash
tools/installed_identity.sh
```

```bash
auval -strict -v aumu Wldb SwLb
```

```bash
tools/run_plugin_lifecycle_check.sh build
```

```bash
tools/run_panic_check.sh --hosted $HOME/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3 $HOME/Library/Audio/Plug-Ins/Components/WILDBAND.component build
```

Each command should end without FAIL.

## 4. The checklist: in the standalone, then in Logic (AU) and Live (VST3)

**Setup:** 48 kHz, 64 samples, unless a row says otherwise. **Turn the output down before patching.** NEW plays LOCAL without RECEIVE; WILDBAND needs the radio.

**The gestures:**
- **A plug** is the solid part of a cable just outside its socket, at either end.
- **Make a cable:** drag from an output's socket to an input, or from an input's socket to an output.
- **From an output that already has cables:** a drag from its socket adds another cable. Shift is not needed.
- **Onto an input that already has a cable:** the new cable replaces it. With Shift, an audio input sums them (up to four).
- **Move or pull out, by either end:** drag the cable's plug at that end. Onto another socket to move it, into empty space to remove it. No click first. An input's socket does the same for its cable.
- **Where plugs overlap** (several cables from one output): the plug nearest the pointer is taken; where they lie on top of each other, the selected cable's, else the one on top. Click a cable to select it.
- **Double-click** a cable or a plug removes it. **Escape** cancels a drag.

For each row: pass or not, and for anything wrong, what you did and what you heard, in your words.

### Patch gestures

Start from **NEW**: LOCAL → RESONATOR IN and VOICE IN; RESONATOR OUT → VOICE WET ENGINE; VOICE WET OUT → VOICE's WET; VOICE OUT → MIXER IN 1; MIX OUT → MASTER IN.

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| G1 | **Fan-out.** Drag from LOCAL OUT's socket to MIXER IN 2, then to MIXER IN 3, then to MIXER IN 4. No Shift, no click between them | Three more cables. LOCAL's two cables and each new one stay. LOCAL is heard dry on each channel | | | |
| G2 | **From the input.** Drag from LOOP IN's socket up to LOCAL OUT | A cable LOCAL OUT → LOOP IN, as if dragged the other way | | | |
| G3 | **The input end.** Drag the plug of MIXER IN 4's cable, just above MIXER IN 4, onto DISSOLVE IN: the cable moves. Drag its plug at DISSOLVE IN into empty space: it is gone | Moved, then removed, with no click. Nothing else changes | | | |
| G4 | **The output end.** Drag the plug just below RESONATOR OUT onto LOCAL OUT: VOICE WET's engine now hears LOCAL. Drag the same plug, now at LOCAL OUT, back onto RESONATOR OUT | Moved, then back, with no click. After its move the cable is selected, so at LOCAL OUT, where the plugs lie on top of each other, it is the one taken | | | |
| G5 | **Where plugs overlap.** Click MIXER IN 3's cable. Drag from just below LOCAL OUT's socket, where its plugs lie on top of each other, into empty space | MIXER IN 3's cable, the one selected, is pulled out, and LOCAL's other cables stay. Without the click, the plug nearest the pointer is taken, else the one on top | | | |
| G6 | **An output's socket.** Drag from LOCAL OUT's socket itself into empty space | Nothing changes: from an output's socket, a drag is a new cable | | | |
| G7 | **Refusals and Escape.** Drag the plug of MIXER IN 2's cable, at MIXER IN 2, onto any output. Drag MIX OUT → RESONATOR IN. Start any drag and press Escape | Each is refused or cancelled: the patch is unchanged, and a cable carried stays where it was | | | |
| G8 | **Shift, and DEPTH.** Shift-drag RESONATOR OUT → MIXER IN 1. Drag RADIO HITS → STRIKE, set its DEPTH, then drag its plug at RADIO HITS onto RADIO LEVEL | MIXER IN 1 sums VOICE and the resonator. The control cable keeps its DEPTH after the move | | | |

**LOOP and the development controls** passed at your audition of `p2-routing-5` and are not changed: their rows are not repeated here.

### VOICE: blending two sources

VOICE's knob is **MIX** (BLEND in the production UI): `OUT = (1 − MIX) × IN + MIX × WET`. IN and WET may come from anywhere.

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| V1 | **NEW as it is** (press NEW). MIX at 0, at 1 and between | 0: LOCAL alone. 1: the resonator alone. Between: both, in time with each other | | | |
| V2 | **Another dry.** Drag LOCAL OUT → LOOP IN and capture a loop. Drag LOOP OUT onto VOICE IN: it replaces LOCAL's cable. Or use RADIO OUT, with RECEIVE on. Sweep MIX | 0: the loop (or the radio) alone. 1: the resonated LOCAL alone. Between: a crossfade of two different signals | | | |
| V3 | **Another wet.** Drag LOCAL OUT → KORUPT IN and switch KORUPT on. Drag KORUPT MIXED onto VOICE's WET: it replaces VOICE WET OUT's cable. Sweep MIX | 0: VOICE IN's source alone. 1: KORUPT alone, and loud (MIXED is untrimmed). The resonator is no longer heard | | | |
| V4 | **MODE DRY,** with V3's patch | The dry stays at full level, and MIX adds KORUPT to it. (A wet that comes through VOICE WET is silent in MODE DRY, as before) | | | |
| V5 | **Nothing through VOICE.** Double-click VOICE OUT → MIXER IN 1, and drag RESONATOR OUT → MIXER IN 1 | MIX does nothing, as intended: it is VOICE's, and nothing passes through VOICE | | | |

### RT-01 row 10 (unresolved)

In **WILDBAND**, with the radio playing. One change at a time, about a second apart. Note the letter of any transition that is not acceptable.

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| R1a | Drag DISSOLVE OUT (DISSOLVE A's; the field says DISSOLVE) onto VOICE WET ENGINE: it replaces DISSOLVE B's cable, and the resonator is no longer heard. Then drag DISSOLVE B OUT onto VOICE WET ENGINE: back | Each cable change fades over 5 ms. The resonator rests when nothing hears it, and starts again from rest | | | |
| R1b | DISSOLVE A's switch, and back. Then DISSOLVE B's switch, and back | A processor switched on starts from rest; bypassed, it passes its input | | | |
| R1c | KORUPT on, then off | | | | |
| R1d | ROOM on, then off | | | | |
| R1e | MODE to REFERENCE, to ENGINE, to DRY, and back to ENGINE | A change of MODE crossfades | | | |

Measured, against the engine before Stage 2: the resonator rests about 270 ms earlier and starts one block later (A57). The test makes these changes at fixed times, in one render; by hand they are separate edits.

### DISSOLVE: before the resonator, after it, and both

In **WILDBAND**, with the radio playing. WILDBAND's cables stay as they are: DISSOLVE A is cabled before the resonator, DISSOLVE B after it. First set **DISSOLVE A WET and DISSOLVE B WET to 1**, so that each is heard whole. Only the two switches change between the rows.

| # | Configuration | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|---|
| X1 | **Before** | DISSOLVE A on, DISSOLVE B bypassed | The resonator is struck by DISSOLVE A's grains. Its sound reaches VOICE as it is | | | |
| X2 | **After** | DISSOLVE A bypassed, DISSOLVE B on | The source reaches the resonator whole. The resonator's sound is cut into DISSOLVE B's grains | | | |
| X3 | **Both** | Both on | Grains into the resonator, and its sound in grains again | | | |

VOICE WET's LEVEL stays at WILDBAND's 1.58 in all three: the older builds set it by DISSOLVE's place (1.16 before, 1.43 after). Afterwards press WILDBAND to get its WETs of 0.5 back. This row is a listening test. It is not RT-01's row 10.

### RP-05 at 88.2 kHz (unresolved)

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| P1 | Set the device or the project to 88.2 kHz. In WILDBAND, where DISSOLVE A is cabled before the resonator, switch DISSOLVE A from bypassed to on while it plays. Several times | A small step may be heard. Measured at −58.9 dB against a limit of −60 dB; the other four rates pass. Audible or not, by ear | | | |

Write down the host versions and anything surprising. For a crash, note the row and keep the report.

## Known limitations

- **Open, and red in the tests:** RT-01 row 10 (R1), RP-05 at 88.2 kHz (P1), and LI-01's 15 comparisons with PANIC and from PANIC on, which were never measured against the engine before LOOP.
- **Not run:** RT-13, and A47's held-out qualification.
- **RT-01 rows 5 and 6** are restated to the renders of the engine you auditioned in `p2-routing-4`, by your approval. Against the oracle they still differ, and each test run reports it.
- **The plugs' sizes were chosen here** (from just outside the ring to 32 px along the cable; reached within 10 px). Say if they should be otherwise.
- **At the smallest window,** a long cable runs along the input row, so its plug at the input is a short target. The input's socket carries its cable there too.
- **Where several cables from one output lie on top of each other,** the plug drag takes the selected one, else the one on top: click the cable first.
- **Escape during a drag** is not verified in Logic or Live.
- **The plugs in the plug-ins' editor** have not been pressed through a window by a check: the same patch field, at the standalone's default size, is. The G rows in Logic and Live are the first time.
- **OVERDUB:**
  - no limiter, normalization or feedback coefficient (LD13);
  - a layer played to what is heard arrives late by the interface's round trip, which is not compensated (LD15, deferred);
  - it has no MIDI target yet (LD16, registered).
- **KORUPT's MIXED is untrimmed** (K1, provisional). Into a mixer channel it wants a LEVEL of about 0.27 to sit with the voices.
- **The names are the development UI's.** VOICE's knob says MIX, and STATIC is among the panel's knobs. BLEND, and STATIC in RADIO, are for the production UI.
- **The resonator rings from rest** when a plan change or LOOP's start makes it heard again. Its inputs fade in over 5 ms, but its output is not faded.
- **Older builds:**
  - an older build ignores OVERDUB's saved setting (read from the code, not run);
  - a patch that only the explicit form can express is written for older builds as a silent fallback, and in the builds before A42 tails play on (EXPLICIT-PATCHING.md §9.3);
  - re-saving in an older build loses an explicit patch: keep a copy of your project before you open it in an older build;
  - an older standalone shares the settings file and keeps `explicitPatch`.

## Rollback, at any time

Close the hosts and move the two installed bundles to the Trash. Then restore your rollback target, here `p2-routing-5` (otherwise use its folder in place of `../p2-routing-5/build`):

```bash
ditto ../p2-routing-5/build/WILDBAND_Plugin_artefacts/Release/AU/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto ../p2-routing-5/build/WILDBAND_Plugin_artefacts/Release/VST3/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

```bash
tools/installed_identity.sh ../p2-routing-5/build
```

Projects saved with this candidate open in older builds as described under Known limitations.

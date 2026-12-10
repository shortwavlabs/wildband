# WILDBAND — P2, every connection a cable: the fifth routing candidate (audition, installation and rollback)

**For the candidate in `auditions/p2-routing-5`.** Its commit is in `COMMIT` and its files are in `SHA256SUMS`. It is a musical audition build, **not qualification**:
- RT-01's row 10 is unresolved, and red (row R1 below);
- RP-05 at 88.2 kHz is unresolved, and red (row P1);
- LI-01's comparisons with PANIC, and from PANIC on, are open: not measured, and red;
- RT-13 is not run;
- no held-out fixture is entered or run (A47).

The build installs nothing; installing is your step (section 3). The earlier candidates are kept as they were. `p2-routing-4` (`12a10f6`) is the "before" for comparison.

**What changed since `p2-routing-4`** ([ROUTING.md](ROUTING.md) §16.12 and §16.13):
- **Cables from either end (G2).** The gestures are listed before the checklist.
- **LOOP's OVERDUB switch,** beside LOOP's CLEAR ([LOOP.md](../p1/LOOP.md) §11). Off, CAPTURE replaces the loop. On, CAPTURE adds to it while it plays.
- **The hint under the field** names VOICE IN, MIX's dry side, when nothing is patched there. It said RESONATOR IN.
- **No other sound is changed.** VOICE, KORUPT's levels (Q5, RD12 at ±12) and the mixer are as in `p2-routing-4`.
- **In the tests only:** RT-01's rows 5 and 6, which you passed by ear, are now judged against this engine's renders. That is not sample equivalence with the engine before the routing.

Run the commands from inside `auditions/p2-routing-5`, with **Logic and Live closed** until section 4.

## 1. Before

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
tools/installed_identity.sh ../p2-routing-4/build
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

**The gestures (G2):**
- **Make a cable:** drag from an output to an input, or from an input to an output.
- **From an output that already has cables:** a plain drag adds another cable. Shift is not needed.
- **Onto an input that already has a cable:** the new cable replaces it. With Shift, an audio input sums them (up to four).
- **Move or pull out by the input end:** drag from the input. Drop it on another input to move it, in empty space to remove it.
- **Move or pull out by the output end:** click the cable first, or one of its sockets. A white dot marks its output. Then drag from that output: onto another output to move it, into empty space to remove it.
- **Where several cables share a socket:** click the socket again to step to the next one.
- **Double-click** a cable removes it. **Escape** cancels a drag.

For each row: pass or not, and for anything wrong, what you did and what you heard, in your words.

### Patch gestures

Start from **NEW**: LOCAL → RESONATOR IN and VOICE IN; RESONATOR OUT → VOICE WET ENGINE; VOICE WET OUT → VOICE's WET; VOICE OUT → MIXER IN 1; MIX OUT → MASTER IN.

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| G1 | **Fan-out.** Drag LOCAL OUT → MIXER IN 2, then LOCAL OUT → MIXER IN 3, then LOCAL OUT → MIXER IN 4. No Shift, no click between them | Three more cables. LOCAL's two cables and each new one stay. LOCAL is heard dry on each channel | | | |
| G2 | **From the input.** Drag from LOOP IN up to LOCAL OUT | A cable LOCAL OUT → LOOP IN, as if dragged the other way | | | |
| G3 | **The input end.** Drag from MIXER IN 4 onto DISSOLVE IN: the cable moves. Drag from DISSOLVE IN into empty space: it is gone | Moved, then removed. Nothing else changes | | | |
| G4 | **The output end.** Click MIXER IN 3's socket, or its cable: a white dot on LOCAL OUT. Drag from LOCAL OUT onto RESONATOR OUT: the cable now comes from RESONATOR OUT. Drag from RESONATOR OUT into empty space: it is gone | Moved with its click kept, then removed. Without the click, the same drags start a new cable, and one dropped in space leaves everything as it was | | | |
| G5 | **Refusals and Escape.** Click MIXER IN 2's socket, then drag from LOCAL OUT onto any input. Drag MIX OUT → RESONATOR IN. Start any drag and press Escape | Each is refused or cancelled: the patch is unchanged, and the clicked cable stays where it was | | | |
| G6 | **Shift, and DEPTH.** Shift-drag RESONATOR OUT → MIXER IN 1. Drag RADIO HITS → STRIKE, set its DEPTH, click it, then move it by its output end onto RADIO LEVEL | MIXER IN 1 sums VOICE and the resonator. The control cable keeps its DEPTH after the move | | | |

### LOOP: overwrite and overdub

Press **NEW** again, then drag LOCAL OUT → LOOP IN and LOOP OUT → MIXER IN 2.

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| L1 | **The switch alone.** Move OVERDUB while LOOP is EMPTY, PLAYING and STOPPED | Nothing starts, stops or clears | | | |
| L2 | **Overwrite.** OVERDUB off. CAPTURE, about 4 s, CAPTURE: it plays. CAPTURE again, about 1 s, CAPTURE | The second capture replaces the whole recording. The loop is the new, shorter one, and nothing of the first remains | | | |
| L3 | **Overdub.** OVERDUB on, the loop playing. CAPTURE: OVERDUBBING. One pass or less later, CAPTURE | The loop keeps playing and keeps its length. What LOCAL played is added where it was played, and the first layer is still there | | | |
| L4 | **Into an empty loop.** LOOP's CLEAR, then CAPTURE and CAPTURE with OVERDUB on. LOOP's CLEAR again, and the same with it off | The same first recording either way | | | |
| L5 | **The edges.** Start and stop a layer while LOCAL is loud | A layer starts and stops at once, so a step may be heard at its two edges. Acceptable or not, by ear (LD14) | | | |
| L6 | **Transport during a layer.** While OVERDUBBING: PLAY; then again with NEXT, LOOP's CLEAR and PANIC | Each ends the layer at once. PLAY stops the loop, LOOP's CLEAR empties it, and PANIC silences and keeps it | | | |

### Accumulation and feedback

**Turn the output down.** LOOP has no limiter (LD13): a layer left running adds its input again on every pass.

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| F1 | **Accumulation.** A loop of about 1 s. OVERDUB on, CAPTURE, and leave the layer running for 8 passes or more. CAPTURE to stop | The loop gets louder and denser with each pass. The master stays under its ceiling. Afterwards the loop plays back as loud as it was built | | | |
| F2 | **Layers, one at a time.** From a fresh loop: five separate layers, each started and stopped by hand | Each is added to those before. None is lost, and the loop's length does not change | | | |
| F3 | **Feedback.** DELAY on (ROOM's switch, or DELAY's own). Drag LOOP OUT → DELAY IN, then Shift-drag DELAY OUT → LOOP IN, so that LOOP hears LOCAL and its own delayed output. OVERDUB on, CAPTURE, a few passes, CAPTURE | The loop builds on itself. A cable into LOOP carries ±12 at most, and the master has its ceiling, so it should stay finite and bounded at the output. No test measures this patch: say what you hear | | | |
| F4 | **Recovery.** With F3 loud: PANIC. Then OVERDUB off and a new CAPTURE, or LOOP's CLEAR | PANIC: silence at once, and the layer ends. The new capture replaces everything | | | |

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

### The development controls, one at a time

In **WILDBAND**, with the radio playing. MIX and REFERENCE are not in this list: both were clarified at the last audition.

| # | Control | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|---|
| D1 | **DISSOLVE A WET** | DISSOLVE A on. Sweep 0 to 1 | 0: the source reaches the resonator without grains. 1: the grains alone. Nothing else moves | | | |
| D2 | **DISSOLVE B WET** | DISSOLVE B on. Sweep 0 to 1 | 0: the resonator without grains. 1: its grains alone | | | |
| D3 | **VOICE WET LEVEL** | MODE ENGINE, MIX at 1, the output down. Sweep 0 to 4 | 0: the wet is silent. 1: unity. 4: 12 dB above unity | | | |
| D4 | **FILTER's switch** | ROOM on, then FILTER off and on | FILTER alone is bypassed (it passes its input) and comes back. DELAY and REVERB stay as they were | | | |
| D5 | **DELAY's switch** | DELAY off and on | DELAY alone. FILTER and REVERB stay as they were | | | |
| D6 | **REVERB's switch** | REVERB off and on | REVERB alone. FILTER and DELAY stay as they were | | | |

Each is saved with the patch, and none moves a cable.

### RP-05 at 88.2 kHz (unresolved)

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| P1 | Set the device or the project to 88.2 kHz. In WILDBAND, where DISSOLVE A is cabled before the resonator, switch DISSOLVE A from bypassed to on while it plays. Several times | A small step may be heard. Measured at −58.9 dB against a limit of −60 dB; the other four rates pass. Audible or not, by ear | | | |

Write down the host versions and anything surprising. For a crash, note the row and keep the report.

## Known limitations

- **Open, and red in the tests:** RT-01 row 10 (R1), RP-05 at 88.2 kHz (P1), and LI-01's 15 comparisons with PANIC and from PANIC on, which were never measured against the engine before LOOP.
- **Not run:** RT-13, and A47's held-out qualification.
- **RT-01 rows 5 and 6** are restated to this engine's renders, by your approval. Against the oracle they still differ, and each test run reports it.
- **"Explicit cable selection" is a click.** A cable just made is selected for DEPTH, but a drag from its output adds another cable until the cable is clicked. This reading was made here, so that fan-out works; say if it should be otherwise.
- **Escape during a drag** is not verified in Logic or Live.
- **OVERDUB:**
  - no limiter, normalization or feedback coefficient (LD13);
  - a layer's edges are immediate (LD14, pending this audition);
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

Close the hosts and move the two installed bundles to the Trash. Then restore your rollback target, here `p2-routing-4` (otherwise use its folder in place of `../p2-routing-4/build`):

```bash
ditto ../p2-routing-4/build/WILDBAND_Plugin_artefacts/Release/AU/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto ../p2-routing-4/build/WILDBAND_Plugin_artefacts/Release/VST3/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

```bash
tools/installed_identity.sh ../p2-routing-4/build
```

Projects saved with this candidate open in older builds as described under Known limitations.

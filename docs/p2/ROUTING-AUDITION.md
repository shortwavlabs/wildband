# WILDBAND — P2, every connection a cable: the seventh routing candidate (audition, installation and rollback)

**The seventh candidate, `auditions/p2-routing-7`.** Its commit is in `COMMIT` and its files are in `SHA256SUMS`.

**This audition is about patching only:** making cables, fan-out, moving a cable by either end, pulling cables out, overlapping plugs, and this time Shift, Escape and DEPTH, which failed in `p2-routing-6`. **Your manual acceptance of the patching interaction is a mandatory gate before the remaining P2 features** (your words, 2026-12-09).

It is an audition build, **not qualification**:
- RT-01's row 10 is unresolved, and red;
- RP-05 at 88.2 kHz is unresolved, and red;
- LI-01's comparisons with PANIC, and from PANIC on, are open: not measured, and red;
- RT-13 is not run;
- no held-out fixture is entered or run (A47).

The build installs nothing; installing is your step (section 3). The earlier candidates are kept as they were. `p2-routing-6` (`85d1637`) is the "before" for comparison.

**What changed since `p2-routing-6`** ([ROUTING.md](ROUTING.md) §16.16):
- **Shift counts whenever it is down during a drag:** held before you press, pressed while the cable is moving, or let go a moment before the button. Before, it was read only as the drag began and at the release, so a hand that pressed it late or let it go early got a replacement (your G3).
- **Shift on a cable's plug starts a new cable** from that plug's socket, and the cable stays where it is (your decision, 2026-12-10).
- **Escape cancels while the mouse button is held,** also with Shift down and wherever WILDBAND's keyboard is. After the release there is nothing to cancel: Escape does nothing, and every other key goes where it went before.
- **DEPTH is unchanged.** G7 and G15 now say where it is and how to reach it.
- **No sound is changed.** Only the patch field's code changed: LOOP, VOICE, KORUPT, the mixer and the engine are as you auditioned them in `p2-routing-5` and `p2-routing-6`.

Run the commands from inside `auditions/p2-routing-7`, with **Logic and Live closed** until section 4.

## 1. Before

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
tools/installed_identity.sh ../p2-routing-6/build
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

**Setup:** 48 kHz, 64 samples. **Turn the output down before patching.** Press **NEW**: LOCAL → RESONATOR IN and VOICE IN; RESONATOR OUT → VOICE WET ENGINE; VOICE WET OUT → VOICE's WET; VOICE OUT → MIXER IN 1; MIX OUT → MASTER IN. The rows build on each other: go in order, in each host from NEW.

**The gestures:**
- **A plug** is the solid part of a cable just outside its socket, at either end.
- **Make a cable:** drag from an output's socket to an input, or from an input's socket to an output.
- **From an output that already has cables:** a drag from its socket adds another cable. Shift is not needed.
- **Onto an input that already has a cable:** the new cable replaces it. With Shift, an audio input keeps both and sums them (up to four). Shift counts if it is down at any moment of the drag; press it while the pointer moves, not while it stands still.
- **Shift on a plug:** that cable stays where it is, and a new cable starts from the plug's socket.
- **Move or pull out, by either end:** drag the cable's plug at that end. Onto another socket to move it, into empty space to pull it out. No click first. An input's socket does the same for its cable.
- **Where plugs overlap** (several cables from one output): the plug nearest the pointer is taken; where they lie on top of each other, the selected cable's, else the one on top. Click a cable to select it.
- **DEPTH** (round, control cables only): while a control cable is selected, the row just above the patch field, left of CLEAR, NEW and WILDBAND, shows **DEPTH**, the cable's route (for example `RADIO HITS > STRIKE`), a slider from −100 % to +100 % and its value. Drag the slider, or type in the value box; double-click the slider for 0 %. The cable carries a small box with its amount: on the selected cable, and on any cable not at +100 %. The box shows the amount and is not a control; a click on it selects its cable. A click on another cable or on empty space hides the strip: click the round cable itself to bring it back. An audio cable has no depth: selecting one says so in that row.
- **Double-click** a cable or a plug removes it, so do not double-click a cable to reach its DEPTH.
- **Escape** cancels a drag while the mouse button is still held: the cable goes back, and releasing then changes nothing.

For each row: pass or not, and for anything wrong, what you did and what you saw or heard, in your words. **Say also what felt awkward, even where the row's Expect was met.**

### Making cables

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| G1 | **From an output's socket.** Drag from LOCAL OUT's socket to MIXER IN 2 | A new cable, selected. LOCAL's other two cables stay. LOCAL is heard dry on channel 2 | | | |
| G2 | **From an input's socket.** Drag from LOOP IN's socket up to LOCAL OUT | A cable LOCAL OUT → LOOP IN, as if dragged the other way | | | |
| G3 | **Onto an input that has a cable, then beside it.** Drag from RESONATOR OUT's socket onto MIXER IN 2. Then hold Shift **before** you press, and drag from LOCAL OUT's socket onto MIXER IN 2. Then drag from RESONATOR EVEN's socket, press Shift only **once the cable is moving**, and release on MIXER IN 2 | First the resonator replaces LOCAL on channel 2. Then LOCAL is added beside it, then RESONATOR EVEN: three cables into MIXER IN 2, all heard, summed. RESONATOR OUT's cable to VOICE WET ENGINE stays | | | |

### Fan-out

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| G4 | Drag from LOCAL OUT's socket to MIXER IN 3, then to MIXER IN 4. No Shift, no click between them | Two more cables. Every cable LOCAL already had stays. LOCAL is heard on channels 3 and 4 | | | |

### Moving a cable by either end

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| G5 | **The input end.** Drag the plug just above MIXER IN 4 onto DISSOLVE IN. Then drag from DISSOLVE IN's socket itself back onto MIXER IN 4 | Moved, then back, with no click. Nothing else changes | | | |
| G6 | **The output end.** Drag the plug just below VOICE OUT onto LOOP OUT: channel 1 now hears LOOP (silent without a loop). Drag the same plug, now below LOOP OUT, back onto VOICE OUT | Moved, then back, with no click. VOICE is heard on channel 1 again | | | |
| G7 | **A control cable keeps its DEPTH.** Drag from RADIO HITS's socket to STRIKE. Without clicking anything, look at the row just above the patch field: DEPTH, `RADIO HITS > STRIKE` and a slider at 100 %. Drag the slider to about −50 %. Then drag the cable's plug at RADIO HITS onto RADIO LEVEL | The strip shows as soon as the cable is made, and the cable carries a box with its amount, following the slider. After the move the cable comes from RADIO LEVEL, at the same −50 %, and the strip names it | | | |

### Pulling cables out

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| G8 | **By either end.** Drag the plug just above MIXER IN 3 into empty space. Then drag G7's plug at RADIO LEVEL into empty space | Each is pulled out, and only it | | | |
| G9 | **By a double-click.** Double-click MIXER IN 4's cable anywhere along it | It is removed, and only it | | | |
| G10 | **Not from an output's socket.** Drag from LOCAL OUT's socket itself into empty space | Nothing changes: from an output's socket, a drag is a new cable | | | |

### Overlapping plugs

LOCAL OUT now has cables to RESONATOR IN, VOICE IN, LOOP IN and MIXER IN 2, and their plugs lie on top of each other just below it.

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| G11 | Click LOCAL's cable to LOOP IN. Then drag from just below LOCAL OUT's socket into empty space. Then, with no click, drag from the same place onto LOOP OUT | First LOOP IN's cable, the one selected, is pulled out, and LOCAL's others stay. Then one of LOCAL's cables (the nearest the pointer, else the one on top) comes from LOOP OUT instead. Note which, and whether you could have foreseen it | | | |

### Refusals

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| G12 | Drag the plug just above VOICE IN onto any output. Drag from MIX OUT's socket to RESONATOR IN | Each is refused: the patch is unchanged, and a cable carried stays where it was | | | |

### Escape: only while the button is held

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| G13 | (1) In the standalone, first click in the stream address box (it takes the keyboard). Drag from LOCAL OUT's socket toward MIXER IN 3 and, **still holding the button**, press Escape; then release over MIXER IN 3. (2) Drag from RADIO HITS's socket to STRIKE and set its DEPTH to about −50 %. Drag its plug at RADIO HITS toward RADIO LEVEL, press Escape with the button held, then release over RADIO LEVEL. (3) Hold Shift, drag from LOCAL OUT's socket toward MIXER IN 3, press Escape with both still held, then release | (1) and (3): the cable being drawn goes at Escape, and the release makes nothing. (2): the cable is back at RADIO HITS at Escape, still at −50 %, and the release changes nothing. Once the button is up, Escape does nothing | | | |

### Shift on a plug

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| G14 | Hold Shift and drag the plug just above MIXER IN 1 onto LOCAL OUT. Then drag the plug just below VOICE OUT, press Shift once it is moving, and release on MIXER IN 3 | First VOICE's cable to MIXER IN 1 stays, and a new cable LOCAL OUT → MIXER IN 1 is added beside it: channel 1 hears both. Then VOICE's cable to MIXER IN 1 still stays, and a new cable VOICE OUT → MIXER IN 3 is made: channel 3 hears VOICE | | | |

### DEPTH: two cables, both ways, kept

| # | Do | Expect | Standalone | Logic | Live |
|---|---|---|---|---|---|
| G15 | G13 left RADIO HITS → STRIKE at about −50 %. Drag from RADIO LEVEL's socket to SHAPE: its strip shows +100 %. Double-click the slider (0 %), then drag it to about +30 %. Click the HITS cable's box, then the SHAPE cable's box. Then, in the standalone, quit WILDBAND and open it again; in Logic and Live, save the project, close it and open it again | Each click shows that cable's own DEPTH in the strip, and both cables carry their boxes (about −50 % and +30 %). After reopening, both cables are there with the same amounts | | | |

**Accepting the patching interaction.** If every row passes in all three and the gestures feel right, say so: that is the gate. Write down the host versions and anything surprising. For a crash, note the row and keep the report.

### Not in this audition, and still open

- **VOICE blending:** not auditioned yet.
- **RT-01's row 10:** red in the tests. You auditioned DISSOLVE before the resonator, after it, and both together, and all three worked (2026-12-09). That is not numerical qualification of row 10.
- **RP-05 at 88.2 kHz:** red in the tests.
- **LOOP, accumulation and feedback, and the development controls** passed at your audition of `p2-routing-5`; no sound has changed since.

## Known limitations

- **Open, and red in the tests:** RT-01 row 10, RP-05 at 88.2 kHz, and LI-01's 15 comparisons with PANIC and from PANIC on, which were never measured against the engine before LOOP.
- **Not run:** RT-13, and A47's held-out qualification.
- **RT-01 rows 5 and 6** are restated to the renders of the engine you auditioned in `p2-routing-4`, by your approval. Against the oracle they still differ, and each test run reports it.
- **The plugs' sizes were chosen here** (from just outside the ring to 32 px along the cable; reached within 10 px). Say if they should be otherwise.
- **At the smallest window,** a long cable runs along the input row, so its plug at the input is a short target. The input's socket carries its cable there too.
- **Where several cables from one output lie on top of each other,** the plug drag takes the selected one, else the one on top: click the cable first.
- **Escape during a drag** is not verified in Logic or Live. It is caught from the press to the release only while WILDBAND is the application in front.
- **Shift and Escape on a real keyboard** have been pressed in these builds only by you: the checks post the keys' events inside WILDBAND.
- **Shift is seen with the pointer's movement:** pressed and let go while the pointer stands still, it is not seen.
- **In the plug-ins' editor,** a check drove sockets, plugs, the DEPTH strip and Escape through the editor's window, hosted by JUCE's own hosting code (A63); not in Logic or Live. Rows G1 to G15 in Logic and Live are the first time.
- **DEPTH's place is the development UI's:** a strip in the hint's row above the field, shown only while a control cable is selected, away from the cable. How it is found is registered for the production UI review ([ROADMAP](../ROADMAP.md)).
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

Close the hosts and move the two installed bundles to the Trash. Then restore your rollback target, here `p2-routing-6` (otherwise use the folder that section 1 marked MATCHES in place of `../p2-routing-6/build`):

```bash
ditto ../p2-routing-6/build/WILDBAND_Plugin_artefacts/Release/AU/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto ../p2-routing-6/build/WILDBAND_Plugin_artefacts/Release/VST3/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

```bash
tools/installed_identity.sh ../p2-routing-6/build
```

Projects saved with this candidate open in older builds as described under Known limitations.

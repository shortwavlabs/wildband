# WILDBAND — P2, every connection a cable: the fourth routing candidate (audition, installation and rollback)

**For the candidate in `auditions/p2-routing-4`.** Its commit is in `COMMIT` and its files are in `SHA256SUMS`. It is a musical audition build, **not qualification**:
- no held-out fixture is entered or run (A47's item 15 is deferred);
- RT-13 is not run;
- RT-01's rows 5, 6 and 10 wait on this audition (rows A4 to A6 below).

The build installs nothing; installing is your step (section 3). **Corrected after sealing (A58):** rows A4, A6, A8 and A15 are worded here against the cables WILDBAND actually makes. The copy sealed in the candidate has the first wording; this one supersedes it. The earlier candidates are kept as they were. `p2-routing-3` (`44c662f`) is the nearest "before" for comparison.

**What changed since `p2-routing-3`** ([ROUTING.md](ROUTING.md) §15 and §16, [EXPLICIT-PATCHING.md](EXPLICIT-PATCHING.md)):
- **Every connection is a cable.** There are no normals, no IN VOICE switches and no DISSOLVE place selector. The patch field draws the patch the engine plays, and every gesture edits that patch. Removing a cable disconnects its signal; nothing comes back on its own.
- **Three commands beside the field:**
  - **CLEAR:** no cable, so the master is exactly silent;
  - **NEW:** LOCAL through the resonator to the master, sounding at once without RECEIVE;
  - **WILDBAND:** the P1 instrument rebuilt as cables, sample for sample as before the routing (RT-01).
- **Switches:**
  - DISSOLVE A and DISSOLVE B, each on or bypassed wherever it is cabled;
  - ROOM's switch turns FILTER, DELAY and REVERB on or off together, and each also has its own switch;
  - REFERENCE, on or bypassed;
  - KORUPT's ON, as before.
- **Development controls (UI-12):** DISSOLVE A WET, DISSOLVE B WET and VOICE WET LEVEL. They are development UI, not the production design.
- **MASTER IN:** the master hears whatever is cabled into MASTER IN. In WILDBAND and NEW, that is MIX OUT.
- **KORUPT's MIXED is untrimmed (Q5).** SQUARE, OSC and SUB keep −18 dB. A patch with MIXED into the mixer plays louder than in `p2-routing-3`, and no saved LEVEL is changed.
- **Fades:**
  - a cable change fades its inputs out and in over 5 ms (RD10);
  - a processor heard again after a plan change, or by LOOP's start, fades in (A56, A57).
- **RD12 at ±12 (A58):**
  - an audio cable's read is clamped at ±12 (it was ±4);
  - CV and trigger cables stay at ±4;
  - a non-finite sample reads 0;
  - the master's ceiling, PANIC and the refused loops are unchanged.

Run the commands from inside `auditions/p2-routing-4`, with **Logic and Live closed** until section 4.

## 1. Before

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
tools/installed_identity.sh ../p2-routing-3/build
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

**Setup:** 48 kHz, 64 samples, unless a row says otherwise. **Turn the output down before patching.**

**Gestures:**
- drag from an output to an input to patch;
- Shift adds a second cable to an input;
- double-click a cable to remove it, or drag it off its input and drop it in space.

| # | Do | Listen for | Standalone | Logic | Live |
|---|---|---|---|---|---|
| A1 | Press **WILDBAND** | The P1 instrument, as `p2-routing-3`'s default | | | |
| A2 | **CLEAR**, then **NEW** | CLEAR: silence after a 5 ms fade, with RECEIVE unchanged. NEW: LOCAL through the resonator at once | | | |
| A3 | In WILDBAND, while it plays: add, move and remove cables, twice in quick succession too | Each change fades over 5 ms: no click, and nothing reconnects by itself | | | |
| A4 | **RT-01 row 5:** WILDBAND as it opens (ROOM and KORUPT off), with the radio playing. RADIO OUT feeds two inputs there: LOOP IN, and KORUPT IN beside LOOP OUT. Patch LOCAL OUT onto LOOP IN, which replaces RADIO's cable. Double-click RADIO OUT → KORUPT IN, then Shift-patch LOCAL OUT → KORUPT IN so that LOOP's cable stays. Two seconds later, do the reverse. By hand these are three edits; the test makes one plan change | The two transitions (RD10's fades; a bypassed processor rests and restarts from rest). Accept or not by ear | | | |
| A5 | **RT-01 row 6:** A4 with ROOM and KORUPT on | As A4. The swap back was measured anti-correlated at the same level, not louder (A56) | | | |
| A6 | **RT-01 row 10:** while WILDBAND plays, make one change about a second apart. First patch DISSOLVE A OUT onto VOICE WET ENGINE, replacing DISSOLVE B's cable; this is DISSOLVE "instead", and the resonator is no longer heard. Then put B OUT → ENGINE back. Then DISSOLVE A, then B, bypassed and on again; KORUPT on, then off; ROOM on, then off; MODE to REFERENCE, ENGINE and DRY | Each transition. The resonator rests when nothing hears it and restarts from rest: it rests about 270 ms earlier and starts one block later than before Stage 2, as in `p2-routing-3` (A57). Accept or not by ear | | | |
| A7 | **RD12:** in WILDBAND, KORUPT on, its LEVEL up, with a loud radio; then CAPTURE, CAPTURE, so that LOOP plays into KORUPT (WILDBAND cables LOOP OUT → KORUPT IN) | No added hard clipping. At ±4, seven KORUPT-on renders clipped; at 12 they match the engine before LOOP to rounding level or better | | | |
| A8 | **Feedback:** in WILDBAND, switch ROOM on (its three processors are bypassed there), then patch RESONATOR OUT onto DELAY IN, REVERB OUT onto LOOP IN, and LOOP OUT → MIXER IN 2. Each replaces the cable at that input; DELAY → REVERB is already cabled. CAPTURE repeatedly, then turn REPEATS and DECAY up | It settles and holds, never runs away, and the master stays under its ceiling | | | |
| A9 | **PANIC** (the button; CC 120 in the hosts) with LOOP playing | Silence at once. LOOP stops with its loop kept, and the patch is unchanged | | | |
| A10 | LOOP: CAPTURE, CAPTURE, PLAY | What LOOP's start makes heard fades in, with no click | | | |
| A11 | KORUPT's MIXED into a mixer channel; then SQUARE, OSC and SUB | MIXED louder than in `p2-routing-3` (Q5); set LEVEL by ear. The other three at −18 dB | | | |
| A12 | The UI-12 controls: the WETs, VOICE WET LEVEL, REFERENCE, FILTER, DELAY and REVERB | Each changes only its own setting, and the cables stay as they were | | | |
| A13 | Save, close and reopen a patched project. In the standalone, quit and restart | The patch, the switches and the mixer come back. LOOP's content does not (EMPTY) | | | |
| A14 | **Hosts only:** two instances with different patches | Each plays its own patch | | | |
| A15 | **At 88.2 kHz:** in WILDBAND, where DISSOLVE A is cabled before the resonator, switch DISSOLVE A from bypassed to on while it plays | Known limitation (RP-05): a small step may be heard, measured at −58.9 dB against −60 dB | | | |

Write down the host versions and anything surprising. For a crash, note the row and keep the report.

## Known limitations

- **RP-05 at 88.2 kHz:** unresolved, and a regression is not excluded (row A15). The other four rates pass.
- **RT-01 rows 5, 6 and 10:** their checks stay red until your audition decides them.
- **LI-01's renders with PANIC, and from PANIC on, after RD12:** not re-baselined. They were never measured against the engine before LOOP, so they stay red (A58).
- **Rendered silence after sound in an older build:** a patch that only the explicit form can express is written for older builds as a silent fallback. In the builds before A42, it is not silent after sound: tails play on (EXPLICIT-PATCHING.md §9.3).
- **Re-saving in an older build loses an explicit patch.** Keep a copy of your current project before you open it in an older build.
- **Older standalones share the settings file.** An older standalone keeps `explicitPatch`. In `p2-routing-3`'s standalone, an edit that only reconnects or disconnects a normal is ignored when this build reopens the file (A56, accepted).
- **The resonator rings from rest** when a plan change or LOOP's start makes it heard again. Its inputs fade in over 5 ms, but its output is not faded. After LOOP's start, the output reaches 2.16 × its steady level (reported, A57).
- **The controls are development UI.** DISSOLVE's and VOICE WET's other settings, and the final factory patches, are later work.

## Rollback, at any time

Close the hosts and move the two installed bundles to the Trash. Then restore your rollback target, here `p2-routing-3` (otherwise use its folder in place of `../p2-routing-3/build`):

```bash
ditto ../p2-routing-3/build/WILDBAND_Plugin_artefacts/Release/AU/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto ../p2-routing-3/build/WILDBAND_Plugin_artefacts/Release/VST3/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

```bash
tools/installed_identity.sh ../p2-routing-3/build
```

Projects saved with this candidate open in older builds as described under Known limitations.

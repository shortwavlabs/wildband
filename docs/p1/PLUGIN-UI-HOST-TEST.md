# WILDBAND — the plug-ins with the prototype interface: installation, rollback and the owner's hands-on test

**For the candidate in `auditions/p1r-ui`.** Its commit is in `COMMIT` there, and its files are listed in `SHA256SUMS`.
- **What it adds:** the standalone's prototype interface in the AU and VST3 editors ([what and why](PLUGIN-UI.md)), on top of the PANIC correction (#40).
- **What it is not:** the production interface (P4).

Commands run from inside `auditions/p1r-ui`, with **Logic and Live closed** until section 4.

## 1. Before

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
tools/installed_identity.sh ../p1r-panic/build
```

Expected: the installed AU and VST3 are `9a78854`, each marked MATCHES, and that is the rollback target.

## 2. Install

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

## 3. Checks on the installed plug-ins (each ends without FAIL)

**Strict `auval`:**

```bash
auval -strict -v aumu Wldb SwLb
```

**RECEIVE and lifecycle:**

```bash
tools/run_plugin_lifecycle_check.sh build
```

**PANIC through the installed bundles:**

```bash
tools/run_panic_check.sh --hosted $HOME/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3 $HOME/Library/Audio/Plug-Ins/Components/WILDBAND.component build
```

**The installed editor through hosting.** This writes the PNGs of its interface:

```bash
build/wildband_plugin_check_artefacts/Release/wildband_plugin_check editor=1 shots=$PWD/installed-editor vst3=$HOME/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3 au=$HOME/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

## 4. The owner's hands-on test, Logic Pro (AU) and Live (VST3)

**Setup:** as before (48 kHz, 64 samples). WILDBAND on a software-instrument (Logic) or MIDI (Live) track, the track armed or selected so that the host sends it MIDI. Open WILDBAND's window; everything below is in it.

| # | Do | Expected | Logic | Live |
|---|---|---|---|---|
| U1 | Open the plug-in's window | The whole instrument in one window, 980 × 672: TUNE and nine knobs, the station strip with < >, RECEIVE, ENGINE / DRY / REFERENCE, MIDI LEARN, the patch bay. The title shows the candidate's commit | | |
| U2 | Turn knobs; record automation of two of them; play it back | Each knob is heard. The host's automation shows the same parameters and moves the knobs on playback | | |
| U3 | RECEIVE on. Click a station in the strip; use < and >; turn TUNE | The station follows after a short rest. The strip lights the station that is playing, and the status line names it | | |
| U4 | MODEL; DISSOLVE's place; FEEDBACK's and DRIFT's modes | Each is heard. MODEL can be automated; the three choices cannot, by design | | |
| U5 | MIDI LEARN: touch a knob, then move a controller. The same for >, and for a station | The knob, > and the station answer the controller. The control's number shows under the knob or on the button | | |
| U6 | Patch bay: drag a cable (for example RADIO HITS into SHAPE), select it, set its DEPTH; pull one out; try LOCAL into IN | Heard. The badge and the strip show DEPTH. LOCAL is WILDBAND's internal generative source, not radio (its status line still says "test source": [owner's decision](PLUGIN-UI-OWNER-QUALIFICATION.md#local-an-instrument-source-owners-decision-2026-12-03)). ROOM's sockets are marked neutral: nothing comes from them in the plug-in | | |
| U7 | ENGINE / DRY / REFERENCE | DRY: the station alone; REFERENCE: an ordinary filter and delay on the same knobs; ENGINE: WILDBAND. These are not saved with the project | | |
| U8 | Save the project, close it, open it again | Knobs, MODEL, the three choices, the patch with its depths, and the MIDI map are as left. **RECEIVE is off**, by design | | |
| U9 | A second WILDBAND on another track | Each window and each sound is its own | | |
| U10 | Close and reopen the plug-in's window several times, while playing | Nothing stops or jumps; the window shows the current state | | |
| P1–P7 | **The PANIC rows** of `PANIC-HOST-TEST.md` (in `auditions/p1r-panic`), now with the full interface: PANIC at maximum FEEDBACK, CC 120, during a retune, repeated, RECEIVE again, real-time recording through the DAW (played back with WILDBAND disabled), and Logic's Realtime bounce on its own | As written there | | |

**Not in the plug-ins (the standalone has them):** ROOM (microphone), AUDIO settings, typing a station's address. The window says so.

Write down the host versions, and anything surprising. For a crash, note which row and keep the report.

## Rollback, at any time

Hosts closed. Move the two installed bundles to the Trash, then:

**To `9a78854`** (the PANIC candidate):

```bash
ditto ../p1r-panic/build/WILDBAND_Plugin_artefacts/Release/AU/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto ../p1r-panic/build/WILDBAND_Plugin_artefacts/Release/VST3/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

```bash
tools/installed_identity.sh ../p1r-panic/build
```

**Further back:** the same with `../p1r-candidate/build/...` (`9a1bb13`), or `../w3-final/plugin/...` (W3).

**Projects saved with this candidate open in `9a78854`:** the patch and the MIDI map are ignored there, and the default patch plays.

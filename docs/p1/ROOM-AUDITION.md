# WILDBAND — ROOM, the development candidate: what to listen for, installation and rollback

**For the candidate in `auditions/p1-room-2`.** Its commit is in `COMMIT` there, and its files are listed in `SHA256SUMS`.
- **It replaces `auditions/p1-room`** (`302f7a7`), the first seal: the one change is a label in the standalone's audio settings, which now calls the microphone's input MIC, not ROOM (RM-17). The sound is the same.
- **What it adds:** ROOM, the filter, delay and reverb after the voice ([ROOM.md](ROOM.md): the eight decisions, the requirements, the tests), in the standalone, the AU and the VST3. The microphone, which the standalone called ROOM, is now **MIC**.
- **What it is not:** musical acceptance. The technical qualification ([ROOM.md](ROOM.md), sections 4 to 6) says ROOM is bounded, stable, silent when it should be, saved and restored, and real time. Whether it sounds right, and its defaults (decision 8), are the owner's to decide here.
- **Off by default.** A new instrument, and every project or setting saved before ROOM, opens with ROOM off, sample for sample the sound of `488987a`.

Commands run from inside `auditions/p1-room-2`, with **Logic and Live closed** until section 4.

## 1. Before

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
tools/installed_identity.sh ../p1r-ui/build
```

Expected: the installed AU and VST3 are `46a5101`, each marked MATCHES, and that is the rollback target.

## 2. The standalone needs no installation

```bash
open build/WILDBAND_artefacts/Release/WILDBAND.app
```

If the window says NO AUDIO DEVICE, choose the interface under **AUDIO…**, Output; it is remembered.

## 3. Installing the plug-ins (the owner's step)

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

**Checks on the installed plug-ins** (each ends without FAIL):

```bash
auval -strict -v aumu Wldb SwLb
```

```bash
tools/run_plugin_lifecycle_check.sh build
```

```bash
tools/run_panic_check.sh --hosted $HOME/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3 $HOME/Library/Audio/Plug-Ins/Components/WILDBAND.component build
```

## 4. Listening, in the standalone and in Logic (AU) and Live (VST3)

**Setup:** as before (48 kHz, 64 samples). The window is now 980 × 788: ROOM is the new section at the bottom.

| # | Do | Expected | Standalone | Logic | Live |
|---|---|---|---|---|---|
| R1 | Open the window | The ROOM section: the ROOM button, CLEAR, and nine knobs, CUTOFF, RESONANCE, TIME, REPEATS, AGE, DELAY, SIZE, DECAY, REVERB. ROOM is off; the sound is as before | | | |
| R2 | ROOM on, then off, while playing | The voice (not the dry station) goes through the filter, then the delay, then the reverb; on and off fade over 20 ms, without a click. **Level-matched:** at the defaults, ROOM on is within 1 dB of off (RQ-18), so judge the character, not the loudness | | | |
| R3 | CUTOFF and RESONANCE | A low-pass (a state-variable filter, no ladder). Above a moderate resonance the level drops as resonance rises, about 16 dB at its end, so that it never screams: is that the right trade? | | | |
| R4 | TIME, REPEATS, AGE, DELAY | A tape-like delay (Wyrd's): TIME from 5 ms to 2.45 s, the right side 3 % longer; REPEATS longer and longer; AGE wears it (darker, a little noise and wobble); DELAY how much is heard | | | |
| R5 | SIZE, DECAY, REVERB | The reverb (Wyrd's): SIZE its room, DECAY from 1 s to 30 s, REVERB how much is heard. Its wet is quieter than what goes in, so ROOM gets a little quieter as REVERB rises (its default moved from 0.3 to 0.25 to keep ROOM within 1 dB of off: RQ-18). Is that right, or should the reverb come back at the level it was fed? | | | |
| R6 | **The hold:** REPEATS, then DECAY, fully up; play, stop playing; then turn them down | At the top each loop holds what it has, steady, never growing; playing more adds to it under a ceiling. Turned down, it dies away within 30 s | | | |
| R7 | CLEAR; then PANIC (the button, and CC 120 in the hosts) | CLEAR empties ROOM only, within 50 ms; the voice plays on. PANIC silences everything, ROOM included; ROOM stays on, emptied | | | |
| R8 | Automate a ROOM knob; MIDI LEARN one | The host lists ROOM's nine after MODEL, by name. Automation and the controller move the knob. ROOM on/off and CLEAR are not parameters, by design | | | |
| R9 | Patch bay: a cable into one of ROOM's nine (for example RADIO HITS into DECAY); change COUPLE | The knob moves with it. **COUPLE scales ROOM's cables as it scales every other cable** (it is the master depth of the patch field). This was decided during implementation and is reversible: say if ROOM's cables should ignore COUPLE | | | |
| R10 | Save, close, reopen. Open a project saved with `46a5101` | ROOM on/off and the nine come back. The older project opens with ROOM off, as it sounded | | | |
| R11 | Standalone only: MIC | The microphone, as before, under its new name | | | |

**Decisions for the owner (musical acceptance):** the defaults of a new instrument (provisional: CUTOFF 1, RESONANCE 0.2, TIME 0.686, REPEATS 0.35, AGE 0.4, DELAY 0.3, SIZE 0.45, DECAY 0.45, REVERB 0.25); the filter's character and its resonance trade; the hold; AGE's amount; whether ROOM's cables follow COUPLE.

**Still open from before, not blocked by ROOM:** Logic's P1 and P7, Live's CC 120, and the RECEIVE mapping (the host rows of `PANIC-HOST-TEST.md` and `PLUGIN-UI-HOST-TEST.md`).

Write down the host versions, and anything surprising. For a crash, note which row and keep the report.

## Rollback, at any time

Hosts closed. Move the two installed bundles to the Trash, then, **to `46a5101`** (the plug-in interface candidate):

```bash
ditto ../p1r-ui/build/WILDBAND_Plugin_artefacts/Release/AU/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto ../p1r-ui/build/WILDBAND_Plugin_artefacts/Release/VST3/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

```bash
tools/installed_identity.sh ../p1r-ui/build
```

**Projects saved with ROOM open in `46a5101`** with their first eleven parameters, patch and MIDI map; ROOM's nine, ROOM on/off and any cable into ROOM are ignored there (RQ-12).

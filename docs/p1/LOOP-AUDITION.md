# WILDBAND — LOOP, the development candidate: what to listen for, installation and rollback

**For the candidate in `auditions/p1-loop`.** It holds its commit in `COMMIT` and its files in `SHA256SUMS`.
- **What it adds:** LOOP, a stereo capture-and-replay looper with grains, ported from Tapestry ([LOOP.md](LOOP.md): the audit, the decisions, the requirements, the tests). It is in the standalone, the AU and the VST3, in a provisional place: the excitation after the cable, before KORUPT (LD3). LOOP is built as a module with its own stereo input and output, so P2 can patch it anywhere.
- **What it is not:** musical acceptance. The technical qualification says LOOP is bounded, exact where it should be, silent when it should be, never saved, never self-recording, and free of allocation on the audio thread ([LOOP.md](LOOP.md)). Its timing on the audio interface (LP-14) is measured from this candidate after it is sealed; the result is in LOOP.md §8. **Whether it belongs in WILDBAND, and how, is the owner's to decide here** (L5).
- **Ephemeral by design.** LOOP is EMPTY at every start, after every restore and after a sample-rate change. Nothing of what it captured is ever saved, in a project, a preset or the standalone's settings. A loop is kept only by recording WILDBAND's output in the host.
- **Nothing changes until CAPTURE.** While LOOP is EMPTY or STOPPED the instrument is sample for sample the instrument before LOOP (LI-01). KORUPT and ROOM are as in `auditions/p1-korupt-2`.
- **RP-21 with LOOP ([LOOP.md](LOOP.md) §7): 410 checks, 47 fail, every failure recorded, thresholds unchanged.** It ran at `63aa248`. Since then the only product code changed is the standalone's `--measure` sweep (LP-14's rows), which RP-21 does not use; the voice lab gained the renders in `renders/loop`.
  - **Where the candidate plays it** (on the excitation, before KORUPT and the resonator), every connected and held line passes, ROOM and KORUPT off and on.
  - **Five lines fail there:** a sustained case that already fails on record without LOOP; the output clip at 16.5 dBFS RMS in two onset windows (KORUPT's own 16.4 line, 0.1 dB louder); and M4 on the worst connected case, played with ROOM and KORUPT on and off.
  - **LOOP alone** (after the resonator, which only P2 can patch) passes at its defaults and fails 9 lines at its knobs at 1 (SCAN 0.25).
  - **Its varispeed against a band-limited read** fails 32 of 40 lines, as expected (×2 and ×−2 pass at 96 and 192 kHz, which was not). The cubic read is not band-limited. At speeds other than ×1 and in the grains it differs from a band-limited read, and at ×2 at 44.1 and 48 kHz that difference is aliasing (inferred).

## The owner's verdict (2026-12-06)

- **LOOP is functional and musically promising, but difficult to control with the current interface. It is provisionally accepted,** pending a waveform and splice editor and P2's modular audio routing, brought forward ([LOOP.md](LOOP.md) §10).
- **The patch bay:** its hardcoded audio routing prevents meaningful independent audition of the modules and their interactions.
- **KORUPT is accepted:** it works as expected ([KORUPT.md](KORUPT.md) §12).
- This candidate stays sealed, for comparison and rollback. LOOP's DSP here is the baseline the next candidate is compared with.

## 1. Before

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
tools/installed_identity.sh ../p1r-ui/build
```

Expected: the installed AU and VST3 are `46a5101`, each marked MATCHES. That is the rollback target; the KORUPT candidates were not installed.

## 2. The standalone needs no installation

```bash
open build/WILDBAND_artefacts/Release/WILDBAND.app
```

If the window says NO AUDIO DEVICE, choose the interface under **AUDIO…**, Output; it is remembered. The radio waits for **RECEIVE**, as in `p1-korupt-2`: choose a station, then press RECEIVE. LOCAL and MIC play without it.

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

**Setup:** as before (48 kHz, 64 samples). The window is now 980 × 926: LOOP is the new section above KORUPT, as in the signal. **LEVEL 1 plays the loop back at the level it was captured at**, added to the live excitation, so the instrument gets louder when LOOP plays over a source that is still sounding.

| # | Do | Expected | Standalone | Logic | Live |
|---|---|---|---|---|---|
| L1 | Open the window | The LOOP section: CAPTURE, PLAY, MARK, NEXT, CLEAR; LEVEL, SPEED, SIZE, DENSITY, SCAN; the status says EMPTY. The sound is as before | | | |
| L2 | The radio (or LOCAL). **CAPTURE**, wait a few seconds, **CAPTURE** again | While capturing, the status counts the seconds (of 8) and LOOP is silent. On the second press the loop plays at once from its start, with a 5 ms fade in, at the pitch it was captured at, beside the live source. It goes through what follows: KORUPT if on, the resonator or DRY, ROOM | | | |
| L3 | Let a capture run past 8 s | It stops by itself at 8 s and plays | | | |
| L4 | **SPEED**: from 0.75 (the default) to 1, then down through 0.5 to 0 | 0.75 is unity, with a small detent. 1 is ×2 (+12 semitones). Toward 0.5 it slows to −24 semitones, then stops around 0.5. Below 0.5 it plays in reverse: unity at 0.25, ×2 at 0 | | | |
| L5 | **SIZE** above 0 | Above about 0.01 the grains take over from the plain loop, abruptly (N1: an audition item). Larger SIZE is a shorter grain, down to 1 ms at 1 | | | |
| L6 | With SIZE up, **DENSITY** from 0 to 1 | Up to 0.15, one grain at a time moves through the loop, with gaps that close toward 0.15. Above, the grains overlap in place: one voice, two from 0.35, three panned from 0.5, and from 0.7 four panned voices with random pitches of ×1 to ×2 | | | |
| L7 | With SIZE up, **SCAN** from 0 to 1 | Where in the loop the grains read: above DENSITY 0.15 they stay at SCAN's point. Near SIZE 1, at SCAN 1, they replay the loop's first milliseconds (the original's arithmetic, kept) | | | |
| L8 | **MARK** while it plays, then **NEXT** | MARK cuts the loop at the playhead into splices (up to 16); the status shows splice k of n. NEXT moves to the next splice, from its start. On the plain loop both act after a 5 ms fade, without a click | | | |
| L9 | **PLAY** while playing, then again | STOP after a 5 ms fade; PLAY starts again at the splice's start | | | |
| L10 | **CLEAR** | A 5 ms fade, then EMPTY | | | |
| L11 | **CAPTURE** while a loop plays | The old loop stops at once and the new capture replaces it. The new one holds only the live input, never LOOP's own output (LI-10) | | | |
| L12 | **PANIC** (the button, and CC 120 in the hosts), LOOP playing; then PLAY | Silence at once; STOPPED; the loop is kept. Nothing but PLAY brings it back (not notes, automation, the transport or the editor). PLAY plays it again | | | |
| L13 | Change station (a retune) during a capture, and while a loop plays | During a capture: it stops and plays what it has. A playing loop plays on. If the tuner's static was captured, the status says so | | | |
| L14 | LOOP with KORUPT on, in DRY and ENGINE, with ROOM | LOOP feeds KORUPT and the resonator, as the radio does | | | |
| L15 | Automate a LOOP knob; MIDI LEARN a knob and an action (CAPTURE on a pad or a CC) | The hosts list LOOP's five after KORUPT's five, by name (LOOP LEVEL, LOOP SPEED …; Logic in its own order). The actions are not host parameters, by design: automation never captures | | | |
| L16 | Save, close, reopen. Recall a preset while a loop plays. Open a project saved with `p1-korupt-2` or `46a5101` | The five knobs and the MIDI mappings come back; the loop does not: EMPTY. A recall while playing empties it too (LD9). An older project opens with LOOP at its defaults, EMPTY | | | |
| L17 | **Hosts only:** start and stop the transport with a loop playing; then change the project's sample rate | Whether the host resets the plug-in at the transport is not yet known (LD11); LOOP keeps its loop through a reset either way (LD8). Does the loop survive start and stop? A sample-rate change empties it, and the status says "emptied: the sample rate changed" | | | |
| L18 | Offline: `renders/loop/` (and its `REPORT.md`) | LOOP alone, as written against what the candidate plays, on the same knobs and gestures, matched by loudness (LD5). As written plays while it captures, its SPEED law is the original's, SIZE 0 is a whole-loop grain rather than the plain loop, and its gestures click | | | |

**Decisions for the owner** ([LOOP.md](LOOP.md) §5; the candidate is built with the first answer of each):
- **LOOP in WILDBAND at all**, and with which controls (LD4).
- **The corrections (LD5):** the candidate plays C1, M1, M2 and N1 to N4. As written is heard only in the renders (L18).
- **The cap (LD2):** 8 s, or 4 or 12.
- **Retune during a capture (LD7):** it stops the capture. **The host's reset (LD8):** the loop is kept. **A restore while playing (LD9):** the loop empties. **The editor's size (LD10):** 980 × 926. **The transport (LD11):** observed in L17.
- **The original's authorship (LD1):** the licence does not depend on it; the record waits for the owner's confirmation.
- **RP-21:** defer LOOP's failures to P2, with KORUPT's (the candidate assumes this), or ask for a band-limited varispeed now, a design change that would need its own run and a new candidate. Thresholds are unchanged and nothing is reclassified.

**Still open from before, not blocked by LOOP:** KORUPT's P2 decisions (VINTAGE persistence, default LEVEL, trim, band-limiting) and P2's gain staging; ROOM's own audition; the host rows of `PANIC-HOST-TEST.md` and `PLUGIN-UI-HOST-TEST.md`.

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

**Projects saved with this candidate open in the earlier candidates.** LOOP's knobs and mappings are ignored there, and everything else is kept:
- in `p1-korupt-2`, both formats (LI-09);
- in `46a5101` (`p1r-ui`): the state and the MIDI map checked with its VST3, the parameter lists in both formats.

Rolled forward again, LOOP opens at its defaults.

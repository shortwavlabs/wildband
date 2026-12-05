# WILDBAND — KORUPT, the development candidate: what to listen for, installation and rollback

**For the candidate in `auditions/p1-korupt`.** Its commit is in `COMMIT` there, and its files are listed in `SHA256SUMS`.
- **What it adds:** KORUPT, the CMOS/PLL processor ported from Tapestry ([KORUPT.md](KORUPT.md): the decisions, the requirements, the tests), on the excitation before the resonator, in the standalone, the AU and the VST3; and **RECEIVE in the standalone** ([STANDALONE-RECEIVE.md](STANDALONE-RECEIVE.md)): the standalone no longer connects to the radio by itself.
- **What it is not:** musical acceptance. The technical qualification says KORUPT is bounded, silent when it should be, saved and restored, and real time ([KORUPT.md](KORUPT.md) §7). Whether it belongs in WILDBAND, in which version, at which level, is the owner's to decide here.
- **RP-21 with KORUPT ([KORUPT.md](KORUPT.md) §7, the results): 382 checks, 28 fail.** *KQ-12, what this candidate plays* (KORUPT before the resonator): every connected, sustained and held line passes, ROOM off and on; three lines fail, the output clip alone at 16.4 dBFS RMS in two onset windows (−77.5 and −75.5 dB against −80; a level only DISSOLVE alone reaches, and the same line fails without KORUPT at 11.7) and M4's margin on the worst connected case with ROOM on. *KQ-11* (KORUPT after the resonator, which only P2 can patch; nothing here plays it) **fails in all 24 lines**, as stated before the run. One more is the method's own M4 case, failing as on record.
- **Off by default.** A new instrument, and every project or setting saved before KORUPT, opens with KORUPT off, sample for sample the sound before KORUPT (KR-01). ROOM is as in `auditions/p1-room-2`.
- **It is loud.** At its defaults KORUPT is about 9 dB louder than the radio it replaces in ENGINE and 17 dB in DRY: **turn the output down before turning KORUPT on.** Whether its default LEVEL should be lower is one of the decisions below.

## Addendum, 2026-12-05: after the candidate was sealed

The copy of this guide inside the candidate is sealed and stays as it was. This addendum is in the repository's copy only. Nothing in the candidate changed. Details are in [KORUPT.md](KORUPT.md) §9.

- **The level-matched comparison: `auditions/p1-korupt-ab`.** ORIGINAL and corrected through the instrument, both at −23 LUFS, in DRY and ENGINE. Sources: speech-like, music, percussion, static, the radio's stand-in and LOCAL's generator. Check the folder with `shasum -a 256 -c --quiet SHA256SUMS` from inside it. Its README says how to listen.
- **For K3, the live ORIGINAL toggle is not loudness-neutral.** Its +0.06 dB trim was measured on sustained tones. On the comparison's material ORIGINAL is louder than corrected by:
  - **+3.1 LU (DRY) and +2.5 LU (ENGINE) on percussion**;
  - about +0.8 LU on speech and LOCAL;
  - +0.2 to +0.3 LU on music and the radio stand-in.

  On static it is 0.4 LU quieter. On silence it plays and the corrected version does not (F3). Judge character with the matched files, or allow for this on the toggle. The trim is unchanged: no sonic change before your audition.
- **In the matched percussion pair,** ORIGINAL's peaks are 3.0 dB (dry) and 2.4 dB (engine) below corrected's. At equal loudness the corrected version's hits stand out more. In every other pair the peaks are within 1 dB.
- **KR-12 passes:** RATE's knob by mouse, KORUPT on, and the rest of the editor check, 20 of 20 (a third run, with the display kept awake).
- **Rollback with KORUPT on is now checked (KR-13), in the AU and the VST3.** `46a5101` opens a project saved with KORUPT on:
  - it keeps its first eleven parameters, the patch and the MIDI map (a KORUPT MIDI learn maps nothing there);
  - it plays with KORUPT absent.

  **If the older build saves that project again, KORUPT's settings are lost:** this candidate then opens it with KORUPT off.
- **Decided, and moved to P2's exit gate ([roadmap](../ROADMAP.md)):** KQ-11 (KORUPT after the resonator), as a qualification gate for flexible audio routing, its failures kept. ROOM's input level goes to P2's gain-staging review. Both items below are therefore no longer open here.
- **RECEIVE in the standalone is in this candidate** (§2). A note for your judgement of "explicit authorization": the command-line option `--receive` turns RECEIVE on at start-up. It is a test aid for the measuring harnesses, given by whoever launches the app, and never a setting.

Commands run from inside `auditions/p1-korupt`, with **Logic and Live closed** until section 4.

## 1. Before

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
tools/installed_identity.sh ../p1r-ui/build
```

Expected: the installed AU and VST3 are `46a5101`, each marked MATCHES, and that is the rollback target (ROOM's candidate, `auditions/p1-room-2`, was not installed).

## 2. The standalone needs no installation

```bash
open build/WILDBAND_artefacts/Release/WILDBAND.app
```

If the window says NO AUDIO DEVICE, choose the interface under **AUDIO…**, Output; it is remembered. **The radio now waits for RECEIVE:** choose a station, then press **RECEIVE** (as in the plug-ins). Without it the standalone never connects; LOCAL and MIC play as before. RECEIVE is not saved: press it again after each start.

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

**Setup:** as before (48 kHz, 64 samples). The window is now 980 × 838: KORUPT is the new section between the buttons and ROOM. **Output down before KORUPT goes on** (it is loud at its defaults).

| # | Do | Expected | Standalone | Logic | Live |
|---|---|---|---|---|---|
| K1 | Open the window | The KORUPT section: ON, ORIGINAL, five knobs (LEVEL, SQUARE, OSC, SUB, RATE) and five choices (OSC ×1 to ×8, OSC ROOT, SUB ÷2 to ÷9, SUB SOURCE, MODE). KORUPT is off; the sound is as before | | | |
| K2 | The radio (RECEIVE in the standalone), then KORUPT on and off while it plays | KORUPT turns the excitation into its squares before the resonator; on and off fade over 20 ms, without a click. Much louder than the radio: judge the character first, then the level (K12) | | | |
| K3 | **ORIGINAL** on and off (the corrected version is what ON plays) | The original as written, at the corrected version's level (+0.06 dB). Stop the source: the original keeps sounding on silence; the corrected version falls silent within a few seconds. ORIGINAL is never saved and is off at every start | | | |
| K4 | Radio **speech**, then **music** | How it tracks: the loop hunts, jumps octaves and glitches, more on complex material. That is its character (not a pitch tracker): is it wanted, and where? | | | |
| K5 | **LOCAL** (and MIC in the standalone) | The same, on a steadier source | | | |
| K6 | **Sustained and complex** material: a held chord, a pad, tuner static | Tracking on dense spectra; what the subharmonic does with them | | | |
| K7 | **MODE** glide, then vibrato; **RATE** from 0 to 1 | Glide: the oscillator slides toward what the loop finds, faster as RATE rises (RATE also speeds the loop itself). Vibrato: the oscillator follows at once, with a triangle vibrato from 0.55 Hz (RATE 0) to 18.5 Hz (RATE 1) | | | |
| K8 | **The three voices:** SQUARE alone, OSC alone, SUB alone (the other two at 0), then mixed; OSC ×1 to ×8 and OSC ROOT; SUB ÷2 to ÷9 and SUB SOURCE | SQUARE: the input made square. OSC: the loop's oscillator, a multiple of what it tracks. SUB: a divided square, of the input or of the oscillator | | | |
| K9 | **Direct and through the resonator:** DRY, then ENGINE (MODEL, DISSOLVE's places) | DRY is KORUPT alone, without the resonator or ROOM; ENGINE is KORUPT exciting the resonator | | | |
| K10 | **With ROOM** on | KORUPT, the resonator, then ROOM | | | |
| K11 | **PANIC** (the button, and CC 120 in the hosts), KORUPT on, either version | Silence at once; ORIGINAL turns off; KORUPT stays on, empty | | | |
| K12 | **Level:** KORUPT's LEVEL at its default (0.8), then lower | Its default comes from the original module. Is a lower default, or a fixed trim, wanted? | | | |
| K13 | Automate a KORUPT knob; MIDI LEARN one | The host lists KORUPT's five after ROOM's nine, by name (KORUPT LEVEL, KORUPT SQUARE …; Logic in its own order). ON, ORIGINAL and the choices are not parameters, by design; ON and the choices are saved with the project | | | |
| K14 | Save, close, reopen. Open a project saved with `46a5101` | KORUPT on, its five and its choices come back; ORIGINAL does not. The older project opens with KORUPT off, as it sounded | | | |
| K15 | Offline: `renders/` beside `../p1-lab/voice-lab/korupt-unverified/` | The original's reference renders (preserved, 27 November) and the port's, as written and corrected, on the same fixtures at the same level. The port as written matches eight of the twelve; on sine-220 and speech-like the old renders' harness made one extra edge at the start, so they differ from there ([evidence](evidence/korupt-reference-renders.txt)) | | | |

**Measured, for listening (KORUPT.md §7):** quiet input fades rather than gating (tracking 0.46 at −50 dBFS, 0.14 at −60); after loud input stops, **a tail of up to about 1.5 s**; gaps up to about 0.77 s (speech pauses) are bridged. The loop hunts (over 2 s the oscillator spans a median 1.5 to 1.9 octaves; octave jumps up to about 95 per second in the worst settings; glitches up to 13.5 per second). The voices alias like naive squares (non-harmonic energy −21 to −30 dB at 44.1 kHz).

**Decisions for the owner (musical acceptance):**
- **KORUPT in WILDBAND at all**, and in which version: the corrected one is what ON plays; whether to keep the original (ORIGINAL) permanently is not decided (KD1).
- **Its level:** upstream's default LEVEL (0.8) makes the instrument about 9 dB louder in ENGINE and 17 dB in DRY on the radio stand-in, and drives the resonator about 18 dB harder. A lower default, a fixed trim, or as it is (K12).
- **Band-limiting (KD4):** not done in this candidate, to keep the CMOS character; band-limiting would remove at least 17.6 dB of the aliasing and change the sound.
- **RP-21:** KQ-11's failures (KORUPT after the resonator, P2's place): deferred to P2, or a change in the design. KQ-12's three: the clip at 16.4 dBFS RMS (and 11.7 without KORUPT) at the onset, and M4's margin. Thresholds are unchanged and nothing is reclassified.
- **ROOM's level (a finding, not a KORUPT result):** ROOM alone was qualified with the voice at −6 dBFS RMS; by the engine's code the voice reaches ROOM at up to +0.2 dBFS RMS without KORUPT (+0.9 with it, +2.2 with DISSOLVE alone). ROOM in the engine is in RP-21's connected lines either way.

**Still open from before, not blocked by KORUPT:** ROOM's own audition (`auditions/p1-room-2`); Logic's P1 and P7, Live's CC 120, and the RECEIVE mapping (the host rows of `PANIC-HOST-TEST.md` and `PLUGIN-UI-HOST-TEST.md`).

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

**Projects saved with this candidate open in `46a5101`** with their first eleven parameters, patch and MIDI map; ROOM's controls are ignored there (RQ-12). KORUPT's are **expected** to be ignored in the same way (new attributes, and a MIDI learn of a KORUPT knob is saved only by name, which `46a5101` does not read): inferred, not checked with KORUPT on. *(2026-12-05: now checked in both formats, KR-13. See the addendum at the top.)*

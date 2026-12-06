# WILDBAND — KORUPT, the development candidate: what to listen for, installation and rollback

**For the candidates in `auditions/p1-korupt`** (sealed: the accepted musical baseline) **and `auditions/p1-korupt-2`** (the refinement: the next section). Each holds its commit in `COMMIT` and its files in `SHA256SUMS`.
- **What it adds:** KORUPT, the CMOS/PLL processor ported from Tapestry ([KORUPT.md](KORUPT.md): the decisions, the requirements, the tests), on the excitation before the resonator, in the standalone, the AU and the VST3; and **RECEIVE in the standalone** ([STANDALONE-RECEIVE.md](STANDALONE-RECEIVE.md)): the standalone no longer connects to the radio by itself.
- **What it is not:** musical acceptance. The technical qualification says KORUPT is bounded, silent when it should be, saved and restored, and real time ([KORUPT.md](KORUPT.md) §7). Whether it belongs in WILDBAND, in which version, at which level, is the owner's to decide here.
- **RP-21 with KORUPT ([KORUPT.md](KORUPT.md) §7, the results): 382 checks, 28 fail.** *KQ-12, what this candidate plays* (KORUPT before the resonator): every connected, sustained and held line passes, ROOM off and on; three lines fail, the output clip alone at 16.4 dBFS RMS in two onset windows (−77.5 and −75.5 dB against −80; a level only DISSOLVE alone reaches, and the same line fails without KORUPT at 11.7) and M4's margin on the worst connected case with ROOM on. *KQ-11* (KORUPT after the resonator, which only P2 can patch; nothing here plays it) **fails in all 24 lines**, as stated before the run. One more is the method's own M4 case, failing as on record.
- **Off by default.** A new instrument, and every project or setting saved before KORUPT, opens with KORUPT off, sample for sample the sound before KORUPT (KR-01). ROOM is as in `auditions/p1-room-2`.
- **It is loud.** At its defaults KORUPT is about 9 dB louder than the radio it replaces in ENGINE and 17 dB in DRY: **turn the output down before turning KORUPT on.** Whether its default LEVEL should be lower is one of the decisions below.

## The owner's acceptance (2026-12-05)

- **The refinement and the sub-oscillator investigation are accepted.** KORUPT is musically approved for permanent inclusion in WILDBAND.
- **Kept:** both algorithms and the VINTAGE toggle. The sub-oscillator's DSP is not modified.
- **P2:**
  - The gain-staging investigation is approved for KORUPT, Rings, DISSOLVE and ROOM. Any change to the accepted sound is evaluated through comparative renders and the owner's audition.
  - KORUPT's four audio outputs stay independently patchable (KP-1).
- **Deferred to P2:** VINTAGE persistence, the default LEVEL, VINTAGE's trim and band-limiting (KD4). The current behaviour stays until then.
- **RP-21:** every failure stays recorded, with unchanged thresholds and qualification requirements.
- **Kept, with their evidence:** both sealed candidates, `auditions/p1-korupt` and `auditions/p1-korupt-2`.
- **Next: LOOP.** It is not blocked on the deferred P2 decisions or on pending host qualification; those requirements stay open.
- **Confirmed (2026-12-06, in LOOP's audition of `auditions/p1-loop`):** KORUPT works as expected; its musical acceptance is confirmed ([KORUPT.md](KORUPT.md) §12).

## The refinement candidate, `auditions/p1-korupt-2` (2026-12-05)

**Your verdict:** KORUPT stays in WILDBAND permanently, with ORIGINAL kept as **VINTAGE** ([KORUPT.md](KORUPT.md) §10). This candidate is that refinement. `auditions/p1-korupt` stays sealed as the accepted baseline, and nothing in it changed.

**What changed:** the ORIGINAL button reads **VINTAGE**, with a tooltip, in the standalone, the AU and the VST3. Everything else is as in `auditions/p1-korupt`:
- KORUPT's sound;
- the corrected version as the default (what ON plays);
- VINTAGE's trim;
- the safeguards: VINTAGE is never saved, is off at every start, and PANIC turns it off;
- the parameter IDs, their order, and the saved state.

`src/` differs from the sealed candidate's by the label, its tooltip and their comments. Where the addendum below says ORIGINAL, that is VINTAGE in this candidate.

**VINTAGE resets on reopen:** a project reopens with the corrected version even if VINTAGE was on. Saving VINTAGE would change the saved state, which is your decision.

**The sub-oscillator (KS; [KORUPT.md](KORUPT.md) §10, the results).** The installed VCV module itself was measured against WILDBAND, stage by stage, on the same inputs.
- **KORUPT's sub is the module's,** in every measure: frequency, division, duty, harmonics, level and tracking. KORUPT's output in WILDBAND is the module's AUDIO (within 0.06 dB).
- **To hear KORUPT as in Rack, use DRY.** At LEVEL 0.5 it plays at Rack's scale, within 0.5 dB; the difference is the output ceiling softening the peaks.
- **The difference is where KORUPT meets the resonator:**
  - **With the resonator** (MIX 0.7), KORUPT is heard only through MIX's 0.3 dry share: all of KORUPT, the sub included, about 10 dB below DRY. The resonator is fed 16 to 24 dB above the radio's level, limits, and adds little.
  - **Instead of the resonator,** you hear KORUPT through DISSOLVE's grains: louder, but an echo or a cloud of KORUPT, not KORUPT itself.
- **Not found:** the sub losing ground against the rest of KORUPT. Its share of what you hear is its share of KORUPT's output.
- **The module's own behaviour, the same in Rack:**
  - On broadcast material the sub divides the input's zero-crossing rate, about 1.1 to 1.3 kHz on speech, so it is often not a bass. With a pitched source it is a sub-octave.
  - With SUB SOURCE set to the oscillator, VINTAGE divides its frozen oscillator: about 378 Hz from a 110 Hz input.
- **So nothing in KORUPT was corrected or boosted.**

**Listening:** `auditions/p1-korupt-sub`, level-matched, by group:
- the module against DRY;
- DRY against the resonator and against DISSOLVE instead;
- VINTAGE against corrected;
- the staging control.

Its README says how to listen.

**Decisions for you:**
1. **The sub, in P2's gain staging (a proposal; nothing built):** bring KORUPT's output into the resonator and DISSOLVE at the radio's level, so that the resonator answers KORUPT instead of limiting it. This changes the accepted sound of KORUPT with the resonator, so it would come with renders. P2's SUB output (KP-1) will give the raw voice, as the module's SUBHARMONIC jack does.
2. **Still open:**
   - VINTAGE's trim (the live toggle is up to +3.1 LU louder on percussion: the addendum below);
   - KORUPT's default LEVEL (K12);
   - band-limiting (KD4);
   - KQ-12's three failing lines.

**RP-21 and the regression** ran on this candidate's own binaries after it was sealed. Their results are here and in [KORUPT.md](KORUPT.md) §10, not in the sealed copy. Evidence: [evidence/korupt-2-regression.txt](evidence/korupt-2-regression.txt).
- **RP-21:** 382 checks, 28 fail. The output is line for line `auditions/p1-korupt`'s, at the same thresholds.
- **Every regression suite passes:** KQ-01, state (KR-13 in both formats), PANIC, real time and settings (KV-1).
- **The window checks** passed on their second run, with the screen unlocked: editor 21 of 21 (VINTAGE and KORUPT by mouse), depth 33 of 33. The first run, with the screen locked, got no events and stays on record.

Commands below run from inside the candidate's folder: `auditions/p1-korupt-2` for the refinement.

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

Commands run from inside the candidate's folder, with **Logic and Live closed** until section 4.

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
| K1 | Open the window | The KORUPT section: ON, VINTAGE (ORIGINAL in `p1-korupt`), five knobs (LEVEL, SQUARE, OSC, SUB, RATE) and five choices (OSC ×1 to ×8, OSC ROOT, SUB ÷2 to ÷9, SUB SOURCE, MODE). KORUPT is off; the sound is as before | | | |
| K2 | The radio (RECEIVE in the standalone), then KORUPT on and off while it plays | KORUPT turns the excitation into its squares before the resonator; on and off fade over 20 ms, without a click. Much louder than the radio: judge the character first, then the level (K12) | | | |
| K3 | **VINTAGE** (ORIGINAL in `p1-korupt`) on and off (the corrected version is what ON plays) | The original as written, at the corrected version's level (+0.06 dB). Stop the source: the original keeps sounding on silence; the corrected version falls silent within a few seconds. VINTAGE is never saved and is off at every start | | | |
| K4 | Radio **speech**, then **music** | How it tracks: the loop hunts, jumps octaves and glitches, more on complex material. That is its character (not a pitch tracker): is it wanted, and where? | | | |
| K5 | **LOCAL** (and MIC in the standalone) | The same, on a steadier source | | | |
| K6 | **Sustained and complex** material: a held chord, a pad, tuner static | Tracking on dense spectra; what the subharmonic does with them | | | |
| K7 | **MODE** glide, then vibrato; **RATE** from 0 to 1 | Glide: the oscillator slides toward what the loop finds, faster as RATE rises (RATE also speeds the loop itself). Vibrato: the oscillator follows at once, with a triangle vibrato from 0.55 Hz (RATE 0) to 18.5 Hz (RATE 1) | | | |
| K8 | **The three voices:** SQUARE alone, OSC alone, SUB alone (the other two at 0), then mixed; OSC ×1 to ×8 and OSC ROOT; SUB ÷2 to ÷9 and SUB SOURCE | SQUARE: the input made square. OSC: the loop's oscillator, a multiple of what it tracks. SUB: a divided square, of the input or of the oscillator | | | |
| K9 | **Direct and through the resonator:** DRY, then ENGINE (MODEL, DISSOLVE's places) | DRY is KORUPT alone, without the resonator or ROOM; ENGINE is KORUPT exciting the resonator | | | |
| K10 | **With ROOM** on | KORUPT, the resonator, then ROOM | | | |
| K11 | **PANIC** (the button, and CC 120 in the hosts), KORUPT on, either version | Silence at once; VINTAGE turns off; KORUPT stays on, empty | | | |
| K12 | **Level:** KORUPT's LEVEL at its default (0.8), then lower | Its default comes from the original module. Is a lower default, or a fixed trim, wanted? | | | |
| K13 | Automate a KORUPT knob; MIDI LEARN one | The host lists KORUPT's five after ROOM's nine, by name (KORUPT LEVEL, KORUPT SQUARE …; Logic in its own order). ON, VINTAGE and the choices are not parameters, by design; ON and the choices are saved with the project | | | |
| K14 | Save, close, reopen. Open a project saved with `46a5101` | KORUPT on, its five and its choices come back; VINTAGE does not. The older project opens with KORUPT off, as it sounded | | | |
| K15 | Offline: `renders/` beside `../p1-lab/voice-lab/korupt-unverified/` | The original's reference renders (preserved, 27 November) and the port's, as written and corrected, on the same fixtures at the same level. The port as written matches eight of the twelve; on sine-220 and speech-like the old renders' harness made one extra edge at the start, so they differ from there ([evidence](evidence/korupt-reference-renders.txt)) | | | |

**Measured, for listening (KORUPT.md §7):** quiet input fades rather than gating (tracking 0.46 at −50 dBFS, 0.14 at −60); after loud input stops, **a tail of up to about 1.5 s**; gaps up to about 0.77 s (speech pauses) are bridged. The loop hunts (over 2 s the oscillator spans a median 1.5 to 1.9 octaves; octave jumps up to about 95 per second in the worst settings; glitches up to 13.5 per second). The voices alias like naive squares (non-harmonic energy −21 to −30 dB at 44.1 kHz).

**Decisions for the owner (musical acceptance):**
- **KORUPT in WILDBAND at all**, and in which version: *decided 2026-12-05:* KORUPT stays, the corrected version is the default, and the original stays as VINTAGE (§10).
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

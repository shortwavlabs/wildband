# WILDBAND — P2 routing, the second development candidate: what to listen for, installation and rollback

**For the candidate in `auditions/p2-routing-2`.** It holds its commit in `COMMIT` and its files in `SHA256SUMS`. The first, `auditions/p2-routing` (`e9fa44c`), is kept as it was, for comparison and rollback.
- **What it is:** audio patching between the modules ([ROUTING.md](ROUTING.md): the design, the rules, the tests, the amendments). RADIO, LOCAL, LOOP, KORUPT, DISSOLVE, RINGS, ROOM's FILTER, DELAY and REVERB, and a four-channel **MIXER** (LEVEL, PAN, MUTE and a meter per channel) each have audio sockets in the patch bay. A module runs whenever a cable hears it, in the voice or not (RD2). LOOP has an **IN VOICE** switch; KORUPT's LOCK, TRACKING and GLITCH are CV outputs. Standalone, AU and VST3.
- **What changed since `p2-routing`, at your decisions of 2026-12-07:**
  - **The mixer's click, fixed on the development set** (A26's first kind, A29): pulling a channel's last cable lets what its alignment line holds play out, also when another change comes before it has. The held-out set runs from this candidate.
  - **KORUPT's four patch outputs leave 18 dB lower** (A31): `korupt.mixed_out`, `square_out`, `oscillator_out` and `subharmonic_out`, through a cable only. KORUPT in the voice, VINTAGE and its oscillators are as before. **A project saved with `p2-routing` that cables a KORUPT output plays that path 18 dB quieter.** No DC blocker was built; the comparison is under "Gain" below.
  - **Four demo patches more** (A32), DP-11 to DP-14, below.
  - **RT-07 and RT-08 measured as you decided** (A29, A30), and the editor checked by mouse through the mixer and the patch bay (A33).
- **Nothing changes until you patch.** A new instrument opens with the default patch, and a project or setting saved before opens with its own patch; both with the mixer at unity and LOOP in the voice, playing sample for sample as `p1-loop` does (RT-01, exact; a state `p1-loop` saved: RT-10).
- **What it is not:** musical acceptance. See "Not qualified" below.
- **Latency:** the plug-ins report the same latency as before for every patch. The mixer delays a channel whose sound never went through RINGS by that latency, so it lines up with the voice (RD9).

**Not qualified, on record:**
- **RT-07 and RT-08's held-out sets** run once, from this candidate's own test program, after sealing; their results are in the branch's ROUTING.md, not in this copy.
- **MIC as an audio source:** the engine carries it (A21), but **no shell turns it on in this candidate**. Option B, the dedicated input helper, is its own draft work and does not hold this audition back. `room.audio_out` is silent here.
- **RT-17** (RP-21's harness through a patch) is registered after the gain design is settled, before P2's final DSP qualification (A31); it is not run in this candidate.

Commands run from inside `auditions/p2-routing-2`, with **Logic and Live closed** until section 4.

## 1. Before

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
tools/installed_identity.sh ../p1r-ui/build
```

Expected: the installed AU and VST3 are `46a5101`, each marked MATCHES. That is the rollback target; the KORUPT and LOOP candidates were not installed.

## 2. The standalone needs no installation

```bash
open build/WILDBAND_artefacts/Release/WILDBAND.app
```

If the window says NO AUDIO DEVICE, choose the interface under **AUDIO…**, Output. The radio waits for **RECEIVE**, as before. LOCAL plays without it.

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

**Setup:** as before (48 kHz, 64 samples). The window is 980 × 1098: the MIXER is the new section after ROOM. **Turn the output down before patching:** a channel added to the mix adds its level to the voice's, and LEVEL 1 is +5 dB.

**The demo patches** are patched by hand, from the default patch, in the patch bay (drag from an output to an input; a cable into an input replaces what it heard by default). **Mute channel 1** (the voice) unless the row says otherwise, to hear the patch alone.

| # | Do | Expected | Standalone | Logic | Live |
|---|---|---|---|---|---|
| R1 | Open the window, change nothing | The default patch and the mixer at unity: the sound as `p1-loop`. Channel 1's meter moves; 2 to 4 are empty | | | |
| R2 | DP-1: `radio.audio_out → loop.audio_in`, `loop.audio_out → mixer.in_2`; LOOP IN VOICE off. CAPTURE, CAPTURE | The loop plays on channel 2 only, not in the voice | | | |
| R3 | DP-2: `local.audio_out → loop.audio_in`, `loop.audio_out → space.filter_in`, `space.reverb_out → mixer.in_2`. CAPTURE, CAPTURE | LOCAL's loop through ROOM's three, on channel 2. ROOM's switch can stay off: the cable runs it | | | |
| R4 | DP-3: `radio.audio_out → korupt.audio_in`, `korupt.mixed_out → mixer.in_2` | KORUPT on the radio, outside the voice, 18 dB below `p2-routing`'s R4 (A31): about −22 LUFS, near DP-1's | | | |
| R5 | DP-4: `radio.audio_out → korupt.audio_in`, `korupt.mixed_out → rings.audio_in`, `rings.audio_out → mixer.in_2`, `korupt.subharmonic_out → mixer.in_3` | KORUPT exciting a second RINGS input path; the sub on channel 3, both 18 dB lower than in `p2-routing`; the resonator, driven 18 dB less, sounds different (it is not linear): compare with `p2-routing`'s R5 | | | |
| R6 | DP-5: `local.audio_out → rings.audio_in`, `rings.audio_out → space.filter_in`, `space.reverb_out → mixer.in_2` | LOCAL through RINGS and ROOM | | | |
| R7 | DP-6: `radio.audio_out → dissolve.audio_in`, `dissolve.audio_out → space.filter_in`, `space.reverb_out → mixer.in_2` | DISSOLVE's grains of the radio, through ROOM | | | |
| R8 | DP-7: `loop.audio_out → korupt.audio_in`, `korupt.mixed_out → space.delay_in`, `space.reverb_out → mixer.in_2`. CAPTURE, CAPTURE | The loop through KORUPT and ROOM's delay and reverb | | | |
| R9 | DP-8, channel 1 **on**: `radio.audio_out` into `korupt.audio_in`, `dissolve.audio_in`, `space.filter_in` and `loop.audio_in`; `korupt.mixed_out → mixer.in_2`, `dissolve.audio_out → mixer.in_3`, `loop.audio_out` and `space.reverb_out` both into `mixer.in_4` | Every module at once; four meters move (4 once LOOP plays). The heaviest patch for the CPU | | | |
| R10 | DP-9: `rings.audio_out → space.delay_in`, `space.reverb_out → loop.audio_in`, `loop.audio_out → mixer.in_2`. CAPTURE, CAPTURE, repeatedly | LOOP records the resonator through ROOM: a feedback point. It settles and holds its level, even with the sources silent: 40 silent cycles in the tests, held, by our reading of the code, by RINGS' own limiter (A30). RT-07's development set shows no build-up over 120 cycles; its held-out set runs from this candidate. Listen for build-up anyway | | | |
| R11 | DP-10: unpatch everything back to the default; channel 1 on | The P1 instrument again | | | |
| R12 | **Repatch while it plays:** plug, pull and move cables at each input, also twice in quick succession | Each change fades out and in over 5 ms. No click, also when the last cable leaves a mixer channel (A26's click, fixed on the development set: A29). Where a new input meets a module's own tail (RINGS, ROOM, KORUPT), the two overlap: that is the module's response, which you judged musical (A29) | | | |
| R13 | Patch `korupt.mixed_out → dissolve.audio_in`, then try `dissolve.audio_out → korupt.audio_in` | The second cable is refused (it would close a loop), the patch unchanged. Only LOOP's input accepts a loop | | | |
| R14 | The mixer: LEVEL, PAN, MUTE on each channel, by mouse, automation and MIDI LEARN | LEVEL 0.75 is unity, 1 is +5 dB; PAN is a balance; MUTE fades over 5 ms; the meters follow. The hosts list the twelve after LOOP's five (MIXER LEVEL 1 …); Logic in its own order | | | |
| R15 | **PANIC** (the button, and CC 120 in the hosts) in a patch with LOOP playing | Silence at once at every output; LOOP stopped, its loop kept; the patch and the mixer unchanged. Nothing comes back without its gesture | | | |
| R16 | Save, close, reopen a patched project (and in the standalone, quit and restart) | The cables, the mixer and IN VOICE come back; LOOP's content does not (EMPTY) | | | |
| R17 | Open a project saved with this candidate in `p1-loop` or `46a5101` | The cables to the new sockets are dropped, the default patch's are kept, the P1 instrument plays; the mixer is not there. Reopened here, the mixer is at its defaults | | | |
| R18 | **Hosts only:** two instances, different patches | Each plays its own patch | | | |
| R19 | DP-11 (A32): `local.audio_out → mixer.in_2`, `local.audio_out → rings.audio_in`, `rings.audio_out → space.filter_in`, `space.reverb_out → mixer.in_3` | LOCAL's melodies dry on channel 2, their resonance through ROOM on channel 3: balance the two with LEVEL and PAN. The radio is not heard | | | |
| R20 | DP-12 (A32): `radio.audio_out → korupt.audio_in`, `korupt.subharmonic_out → mixer.in_2` | KORUPT's sub-oscillator alone, following the radio; unmute channel 1 to put the voice over it. Listen to the low end and the edges | | | |
| R21 | DP-13 (A32), channel 1 **on**: `local.audio_out → loop.audio_in`, `loop.audio_out → mixer.in_2`; LOOP IN VOICE off. CAPTURE, CAPTURE | The voice plays the radio on channel 1; LOOP loops LOCAL on channel 2, independent of it | | | |
| R22 | DP-14 (A32): `radio.audio_out → space.delay_in`, `space.delay_out → loop.audio_in`, `loop.audio_out → space.delay_in` (hold shift to add a second cable to an input), `loop.audio_out → mixer.in_2`; LOOP IN VOICE off. CAPTURE, CAPTURE. Then turn ROOM's REPEATS and DECAY up | ROOM and LOOP feeding each other. At ROOM's defaults an echo that dies within a few cycles; with REPEATS and DECAY up it regenerates, and at 1 it sustains, held by ROOM's own saturation (A30) | | | |
| R23 | **Gain:** the files in `renders/gain/`, each patch as A (KORUPT untrimmed, as in `p2-routing`), B (trimmed, as built) and C (trimmed, with DC blockers), at one loudness, and DP-1 with LOOP's knobs at 1; and `evidence/RT-16-TRIM.md` | Whether −18 dB is right, and whether C's blockers sound better than B; C's square edges reach twice their height (A31) | | | |

**Decisions for the owner:**
- **KORUPT's trim** (A31, R23): keep −18 dB, another value, or none. The renders are matched by loudness; the report gives the levels.
- **DC blockers** (A31, R23): proposed none on KORUPT's outputs: on its squares a blocker is not transparent (edges +5.4 dB, the sub's crest +2.6 dB), and after the trim the master's DC is at most 0.003. On LOOP's, your choice: at its knobs at 1 its output is mostly DC, which the blocker removes without overshoot, but that is LOOP's own near-static sound at that setting (`DP-1-loop-at-1` in `renders/gain/`).
- **RT-07 and RT-08's held-out results**, once run from this candidate (the branch's ROUTING.md).
- **DP-14's settings:** the demo patches name no knob, so DP-14 opens at ROOM's defaults, where its feedback dies. Whether the patch should say REPEATS and DECAY.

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

**Projects saved with this candidate open in `p2-routing` and the earlier builds** (RT-10; in `p2-routing`, a KORUPT output's cable plays 18 dB louder): the new cables and the mixer are dropped, everything they know is kept, and they play the P1 instrument. Rolled forward again, the mixer opens at its defaults.

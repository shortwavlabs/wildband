# WILDBAND — P2 routing, the third development candidate: what to listen for, installation and rollback

**For the candidate in `auditions/p2-routing-3`.** It holds its commit in `COMMIT` and its files in `SHA256SUMS`. The earlier two, `auditions/p2-routing` (`e9fa44c`) and `auditions/p2-routing-2` (`4c68d34`), are kept as they were, for comparison and rollback.
- **What it is:** audio patching between the modules ([ROUTING.md](ROUTING.md): the design, the rules, the tests, the amendments; this candidate's changes are its section 12). RADIO, LOCAL, LOOP, KORUPT, DISSOLVE, the VOICE, the RESONATOR, ROOM's FILTER, DELAY and REVERB, and a four-channel **MIXER** (LEVEL, PAN, MUTE and a meter per channel) each have audio sockets in the patch bay. Standalone, AU and VST3.
- **What changed since `p2-routing-2`, at your audition of `4c68d34` (A42, ROUTING.md section 12):**
  - **KORUPT's switch is a bypass.** On, KORUPT processes what its input brings. Off, MIXED is its input at unity, in stereo, untouched (VINTAGE and the −18 dB trim do not touch it); SQUARE, OSC and SUB are silent, and LOCK, TRACKING and GLITCH are 0. A cable never turns it on. Switching is click-free; PANIC as before.
  - **KORUPT's place in the voice has its own IN VOICE** (on by default, as LOOP's). Off, KORUPT is heard only through its patch outputs, and the voice is as without it.
  - **The voice and the resonator are named apart:** VOICE (`resonator.*`, its OUT is the voice) and RESONATOR (`rings.*`: IN, ODD, EVEN, OUT). Names only: every port ID, and so every saved project, is kept.
  - **Normals can be disconnected, explicitly and persistently.** Double-click an input to disconnect or reconnect its normal. An active normal is a thin dashed line from its source where that is a socket (VOICE OUT into IN 1, FILTER into DELAY, DELAY into REVERB), a dot on its input otherwise; a disconnected one is crossed. Drag the dashed line's input end to move it: the normal is disconnected, and dropped on another input a cable from its source is made there. Disconnected normals are saved with the patch. Nothing is made exclusive: a cable from VOICE OUT into IN 2 with channel 1's normal connected plays the voice on both channels, deliberately.
  - **The patch field names each module's place in the voice:** LOOP's and KORUPT's IN VOICE (and KORUPT on or bypassed), ROOM on or off, DISSOLVE's place.
  - **Unchanged:** LOOP's IN VOICE and jack, the mixer at unity on all four inputs, MIX OUT (the mixer's sum, before the master's LEVEL and the ceiling), KORUPT's −18 dB on its patch outputs (provisional, A39), the output protection and PANIC.
- **A project saved with `p2-routing-2` with KORUPT off and a KORUPT output cabled** now hears the bypass there: MIXED unprocessed, SQUARE, OSC and SUB silent. Switch KORUPT on to hear its processing again. KORUPT on, in the voice, plays as before.
- **Disconnecting a normal into the voice silences what follows it.** For example, KORUPT IN's normal disconnected while KORUPT is in the voice: KORUPT hears nothing, so the resonator is excited by nothing (RT-20(d)). Reconnect it, cable something into KORUPT IN, or take KORUPT out of the voice.
- **Nothing changes until you patch.** A new instrument opens with the default patch, every normal connected, LOOP and KORUPT in the voice (KORUPT bypassed), the mixer at unity, playing sample for sample as `p1-loop` does (RT-01, exact).
- **What it is not:** musical acceptance. See "Not qualified" below.
- **Latency:** as before for every patch (RD9).

**Not qualified, on record:**
- **RT-08's third held-out set** (A38) runs once, from this candidate's own test program, after sealing; its results are in the branch's ROUTING.md, not in this copy.
- **RT-07:** its development lines compared with the second candidate's; the result and whether its qualification carries over are in the branch's ROUTING.md.
- **UI-08 and UI-09** (the patch bay, the normals and KORUPT's IN VOICE by mouse, in the editor check) need your hands-off window; not run on this candidate before you have given it.
- **MIC as an audio source:** not in this candidate (its own draft PR). `room.audio_out` is silent here.
- **RT-17** (RP-21's harness through a patch) is not run in this candidate (A40).

Commands run from inside `auditions/p2-routing-3`, with **Logic and Live closed** until section 4.

## 1. Before

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
tools/installed_identity.sh ../p1r-ui/build
```

Expected: the installed AU and VST3 are `46a5101`, each marked MATCHES. That is the rollback target. If you installed a P2 candidate since, give its folder instead (`../p2-routing-2/build`); that one is then your rollback target.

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

**The demo patches** are patched by hand, from the default patch, in the patch bay (drag from an output to an input; a cable into an input replaces what it heard by default), with KORUPT's switch and IN VOICE as the row says. The RESONATOR's sockets are `rings.*`, the VOICE's `resonator.*`. **Mute channel 1** (the voice) unless the row says otherwise, to hear the patch alone.

| # | Do | Expected | Standalone | Logic | Live |
|---|---|---|---|---|---|
| R1 | Open the window, change nothing | The default patch and the mixer at unity: the sound as `p1-loop`. Channel 1's meter moves; 2 to 4 are empty | | | |
| R2 | DP-1: `radio.audio_out → loop.audio_in`, `loop.audio_out → mixer.in_2`; LOOP IN VOICE off. CAPTURE, CAPTURE | The loop plays on channel 2 only, not in the voice | | | |
| R3 | DP-2: `local.audio_out → loop.audio_in`, `loop.audio_out → space.filter_in`, `space.reverb_out → mixer.in_2`. CAPTURE, CAPTURE | LOCAL's loop through ROOM's three, on channel 2. ROOM's switch can stay off: the cable runs it | | | |
| R4 | DP-3: `radio.audio_out → korupt.audio_in`, `korupt.mixed_out → mixer.in_2`; KORUPT **on**, its IN VOICE **off** | KORUPT on the radio, outside the voice, 18 dB below `p2-routing`'s R4 (A31): about −22 LUFS, near DP-1's | | | |
| R5 | DP-4: `radio.audio_out → korupt.audio_in`, `korupt.mixed_out → rings.audio_in` (RESONATOR IN), `rings.audio_out` (RESONATOR OUT) `→ mixer.in_2`, `korupt.subharmonic_out → mixer.in_3`; KORUPT **on**, its IN VOICE **off** | KORUPT exciting the RESONATOR outside the voice; the sub on channel 3, both 18 dB lower than in `p2-routing`; the resonator, driven 18 dB less, sounds different (it is not linear): compare with `p2-routing`'s R5 | | | |
| R6 | DP-5: `local.audio_out → rings.audio_in`, `rings.audio_out → space.filter_in`, `space.reverb_out → mixer.in_2` | LOCAL through RINGS and ROOM | | | |
| R7 | DP-6: `radio.audio_out → dissolve.audio_in`, `dissolve.audio_out → space.filter_in`, `space.reverb_out → mixer.in_2` | DISSOLVE's grains of the radio, through ROOM | | | |
| R8 | DP-7: `loop.audio_out → korupt.audio_in`, `korupt.mixed_out → space.delay_in`, `space.reverb_out → mixer.in_2`; KORUPT **on**, its IN VOICE **off**. CAPTURE, CAPTURE | The loop through KORUPT and ROOM's delay and reverb | | | |
| R9 | DP-8, channel 1 **on**: `radio.audio_out` into `korupt.audio_in`, `dissolve.audio_in`, `space.filter_in` and `loop.audio_in`; `korupt.mixed_out → mixer.in_2`, `dissolve.audio_out → mixer.in_3`, `loop.audio_out` and `space.reverb_out` both into `mixer.in_4`; KORUPT **on**, its IN VOICE **off** | Every module at once; four meters move (4 once LOOP plays). The heaviest patch for the CPU | | | |
| R10 | DP-9: `rings.audio_out → space.delay_in`, `space.reverb_out → loop.audio_in`, `loop.audio_out → mixer.in_2`. CAPTURE, CAPTURE, repeatedly | LOOP records the resonator through ROOM: a feedback point. It settles and holds its level, even with the sources silent: 40 silent cycles in the tests, held, by our reading of the code, by RINGS' own limiter (A30). RT-07's development set shows no build-up over 120 cycles; its held-out set runs from this candidate. Listen for build-up anyway | | | |
| R11 | DP-10: unpatch everything back to the default; channel 1 on | The P1 instrument again | | | |
| R12 | **Repatch while it plays:** plug, pull and move cables at each input, also twice in quick succession; disconnect and reconnect normals by double-click | Each change fades out and in over 5 ms. No click, also when the last cable leaves a mixer channel (A26's click, fixed on the development set: A29). Where a new input meets a module's own tail (RINGS, ROOM, KORUPT), the two overlap: that is the module's response, which you judged musical (A29) | | | |
| R13 | Patch `korupt.mixed_out → dissolve.audio_in`, then try `dissolve.audio_out → korupt.audio_in` | The second cable is refused (it would close a loop), the patch unchanged. Only LOOP's input accepts a loop | | | |
| R14 | The mixer: LEVEL, PAN, MUTE on each channel, by mouse, automation and MIDI LEARN | LEVEL 0.75 is unity, 1 is +5 dB; PAN is a balance; MUTE fades over 5 ms; the meters follow. The hosts list the twelve after LOOP's five (MIXER LEVEL 1 …); Logic in its own order | | | |
| R15 | **PANIC** (the button, and CC 120 in the hosts) in a patch with LOOP playing | Silence at once at every output; LOOP stopped, its loop kept; the patch and the mixer unchanged. Nothing comes back without its gesture | | | |
| R16 | Save, close, reopen a patched project (and in the standalone, quit and restart) | The cables, the disconnected normals, the mixer, KORUPT's switch and both IN VOICEs come back; LOOP's content does not (EMPTY) | | | |
| R17 | Open a project saved with this candidate in `p2-routing-2` (or `p2-routing`), then in `p1-loop` or `46a5101` | In the P2 builds: the cables kept, the disconnected normals and KORUPT's IN VOICE dropped (every normal plays; KORUPT in the voice when on). In the P1 builds: the cables to the new sockets dropped, the default patch's kept, the P1 instrument plays; no mixer. Reopened here: every normal connected, KORUPT in the voice, the mixer at its defaults where it was dropped | | | |
| R18 | **Hosts only:** two instances, different patches | Each plays its own patch | | | |
| R19 | DP-11 (A32): `local.audio_out → mixer.in_2`, `local.audio_out → rings.audio_in`, `rings.audio_out → space.filter_in`, `space.reverb_out → mixer.in_3` | LOCAL's melodies dry on channel 2, their resonance through ROOM on channel 3: balance the two with LEVEL and PAN. The radio is not heard | | | |
| R20 | DP-12 (A32): `radio.audio_out → korupt.audio_in`, `korupt.subharmonic_out → mixer.in_2`; KORUPT **on**, its IN VOICE **off** | KORUPT's sub-oscillator alone, following the radio; unmute channel 1 to put the voice over it. Listen to the low end and the edges | | | |
| R21 | DP-13 (A32), channel 1 **on**: `local.audio_out → loop.audio_in`, `loop.audio_out → mixer.in_2`; LOOP IN VOICE off. CAPTURE, CAPTURE | The voice plays the radio on channel 1; LOOP loops LOCAL on channel 2, independent of it | | | |
| R22 | DP-14 (A32): `radio.audio_out → space.delay_in`, `space.delay_out → loop.audio_in`, `loop.audio_out → space.delay_in` (hold shift to add a second cable to an input), `loop.audio_out → mixer.in_2`; LOOP IN VOICE off. CAPTURE, CAPTURE. Then turn ROOM's REPEATS and DECAY up | ROOM and LOOP feeding each other. At ROOM's defaults an echo that dies within a few cycles; with REPEATS and DECAY up it regenerates, and at 1 it sustains, held by ROOM's own saturation (A30) | | | |
| R23 | **Gain:** the files in `renders/gain/`, each patch as A (KORUPT untrimmed, as in `p2-routing`), B (trimmed, as built) and C (trimmed, with DC blockers), at one loudness, and DP-1 with LOOP's knobs at 1; and `evidence/RT-16-TRIM.md` | Whether −18 dB is right, and whether C's blockers sound better than B; C's square edges reach twice their height (A31) | | | |
| R24 | **KORUPT bypassed** (A42, S1): R4's patch with KORUPT **off**; then `korupt.square_out → mixer.in_3`; then VINTAGE on and off. Switch KORUPT on and off while it plays | Off: channel 2 is the radio itself, unprocessed, at unity and in stereo; channel 3 silent; VINTAGE changes nothing. On: KORUPT's processing, 18 dB lower (A31). No click either way | | | |
| R25 | **KORUPT's IN VOICE** (S1): the default patch, KORUPT on; IN VOICE off, then on | Off: the voice as with KORUPT bypassed (the P1 instrument with KORUPT off). On: KORUPT in the voice, as P1 with KORUPT on | | | |
| R26 | **Your first case** (RT-18b): `loop.audio_out → korupt.audio_in`; KORUPT off and in the voice. CAPTURE, CAPTURE | The resonator excited by LOOP's output, unprocessed: no fuzz, no level change | | | |
| R27 | **Your second case** (RT-20a): `korupt.mixed_out → mixer.in_1`, VOICE OUT (`resonator.audio_out`) `→ mixer.in_2`; double-click IN 1 (its normal crossed), then pull KORUPT's cable from IN 1 | Channel 1 silent; the voice once, on channel 2. Double-click IN 1 again: the voice on both channels | | | |
| R28 | **Fan-out** (RT-20c): from the default patch, VOICE OUT `→ mixer.in_2`, channel 1's normal connected | The voice on channels 1 and 2, the same, deliberately (nothing is exclusive) | | | |
| R29 | **Moving a normal** (S3): drag the dashed line's end from IN 1 to IN 2; then drag a dashed line and drop it back on its own input | IN 1 crossed and a cable VOICE OUT → IN 2: the voice on channel 2 alone. Dropped back: connected again, as before | | | |
| R30 | **LOOP's two paths** (S4, RT-21): `loop.audio_out → mixer.in_2`, IN VOICE on, then off. CAPTURE, CAPTURE. Then disconnect channel 1's normal and switch IN VOICE again | Channel 2 the same either way. With IN VOICE on the loop is also in the voice, deliberately (two paths, not normalized). With channel 1's normal disconnected, IN VOICE changes nothing at the master | | | |
| R31 | **Normals saved** (S3): double-click DELAY's input (ROOM) and IN 1; save, close, reopen (and quit and restart the standalone) | Both crossed again, the sound as before saving | | | |

**Decisions for the owner:**
- **Section 12 as built** (R24 to R31): whether the bypass, KORUPT's IN VOICE, the names and the normals behave as you asked.
- **KORUPT's trim** (A31, A39, R23): kept at −18 dB provisionally; keep it, another value, or none. The renders are matched by loudness; the report gives the levels.
- **LOOP's DC blocker** (A39, R23): not built until you have listened: at its knobs at 1 its output is mostly DC, which the blocker removes without overshoot, but that is LOOP's own near-static sound at that setting (`DP-1-loop-at-1` in `renders/gain/`). None on KORUPT's outputs (A39).
- **RT-08's held-out result**, once run from this candidate, and **RT-07's**, whether its qualification carries over (the branch's ROUTING.md).
- **DP-14's settings:** the demo patches name no knob, so DP-14 opens at ROOM's defaults, where its feedback dies. Whether the patch should say REPEATS and DECAY.

Write down the host versions, and anything surprising. For a crash, note which row and keep the report.

## Rollback, at any time

Hosts closed. Move the two installed bundles to the Trash, then, **to `46a5101`** (the plug-in interface candidate), or to `p2-routing-2` by the same three commands with `../p2-routing-2/build` in place of `../p1r-ui/build`:

```bash
ditto ../p1r-ui/build/WILDBAND_Plugin_artefacts/Release/AU/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto ../p1r-ui/build/WILDBAND_Plugin_artefacts/Release/VST3/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

```bash
tools/installed_identity.sh ../p1r-ui/build
```

**Projects saved with this candidate open in the earlier builds** (RT-10, RT-20e): in `p2-routing-2` and `p2-routing` the disconnected normals and KORUPT's IN VOICE are dropped and every normal plays (in `p2-routing`, a KORUPT output's cable plays 18 dB louder; in both, KORUPT off and cabled runs KORUPT's processing, as they did); in the P1 builds the new cables and the mixer are dropped too, and they play the P1 instrument. Rolled forward again, every normal is connected, KORUPT is in the voice, and the mixer opens at its defaults where it was dropped.

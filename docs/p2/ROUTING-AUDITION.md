# WILDBAND — P2 routing, the development candidate: what to listen for, installation and rollback

**For the candidate in `auditions/p2-routing`.** It holds its commit in `COMMIT` and its files in `SHA256SUMS`.
- **What it adds:** audio patching between the modules ([ROUTING.md](ROUTING.md): the design, the rules, the tests, the amendments). RADIO, LOCAL, LOOP, KORUPT, DISSOLVE, RINGS, ROOM's FILTER, DELAY and REVERB, and a four-channel **MIXER** (LEVEL, PAN, MUTE and a meter per channel) each have audio sockets in the patch bay. A module runs whenever a cable hears it, in the voice or not (RD2). LOOP has an **IN VOICE** switch; KORUPT's LOCK, TRACKING and GLITCH are CV outputs. Standalone, AU and VST3.
- **Nothing changes until you patch.** A new instrument opens with the default patch, and a project or setting saved before opens with its own patch; both with the mixer at unity and LOOP in the voice, playing sample for sample as `p1-loop` does (RT-01, 12 of 12 exact; a state `p1-loop` saved: 0 samples differ, RT-10).
- **What it is not:** musical acceptance, and not every routing requirement is met. See "Not qualified" below.
- **Latency:** the plug-ins report the same latency as before for every patch. The mixer delays a channel whose sound never went through RINGS by that latency, so it lines up with the voice (RD9).

**Not qualified, on record:**
- **RT-07, feedback through LOOP:** bounded on DP-9 (+0.19 dB over the input's peak, the provisional +1 dB allowance), PANIC, block size and refused loops pass; **A17's statistic fails as registered** (A20). Its replacement is the owner's decision; the held-out configurations wait for it.
- **RT-08, live repatching:** A16's method on the development set: no switching discontinuity, and eight findings inside its windows, for you (below). The held-out set runs once, from this candidate's own test program after sealing; its result is in the branch's ROUTING.md (A26), not in this copy.
- **MIC as an audio source:** the engine carries it (A21), but **no shell turns it on yet**. The standalone part waits on the owner's answer to A18's conflict (the microphone prompt at start). `room.audio_out` is silent in this candidate.
- **RT-17** (RP-21's harness through a patch) is not run in this candidate (A24). **RT-13's DP-8 row** runs from this candidate's app after sealing (A24's limits; the result in the branch's ROUTING.md). **The editor's mouse checks** of the mixer and the patch bay are pending: the screen stayed locked.

Commands run from inside `auditions/p2-routing`, with **Logic and Live closed** until section 4.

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
| R4 | DP-3: `radio.audio_out → korupt.audio_in`, `korupt.mixed_out → mixer.in_2` | KORUPT on the radio, outside the voice. **Loud:** KORUPT's level as in its own audition | | | |
| R5 | DP-4: `radio.audio_out → korupt.audio_in`, `korupt.mixed_out → rings.audio_in`, `rings.audio_out → mixer.in_2`, `korupt.subharmonic_out → mixer.in_3` | KORUPT exciting a second RINGS input path; the sub, raw, on channel 3 (KORUPT's raw voices are full scale and carry DC: RD13, RT-16) | | | |
| R6 | DP-5: `local.audio_out → rings.audio_in`, `rings.audio_out → space.filter_in`, `space.reverb_out → mixer.in_2` | LOCAL through RINGS and ROOM | | | |
| R7 | DP-6: `radio.audio_out → dissolve.audio_in`, `dissolve.audio_out → space.filter_in`, `space.reverb_out → mixer.in_2` | DISSOLVE's grains of the radio, through ROOM | | | |
| R8 | DP-7: `loop.audio_out → korupt.audio_in`, `korupt.mixed_out → space.delay_in`, `space.reverb_out → mixer.in_2`. CAPTURE, CAPTURE | The loop through KORUPT and ROOM's delay and reverb | | | |
| R9 | DP-8, channel 1 **on**: `radio.audio_out` into `korupt.audio_in`, `dissolve.audio_in`, `space.filter_in` and `loop.audio_in`; `korupt.mixed_out → mixer.in_2`, `dissolve.audio_out → mixer.in_3`, `loop.audio_out` and `space.reverb_out` both into `mixer.in_4` | Every module at once; four meters move (4 once LOOP plays). The heaviest patch for the CPU | | | |
| R10 | DP-9: `rings.audio_out → space.delay_in`, `space.reverb_out → loop.audio_in`, `loop.audio_out → mixer.in_2`. CAPTURE, CAPTURE, repeatedly | LOOP records the resonator through ROOM: a feedback point. It stays bounded (RT-07's provisional allowance); listen for build-up over many cycles | | | |
| R11 | DP-10: unpatch everything back to the default; channel 1 on | The P1 instrument again | | | |
| R12 | **Repatch while it plays:** plug, pull and move cables at each input | Each change fades out and in over 5 ms. No click. Where a new input meets a module's own tail (RINGS, ROOM, KORUPT), the moment the two overlap can be a little louder: the eight places measured (A19, A23) are yours to judge by ear. | | | |
| R13 | Patch `korupt.mixed_out → dissolve.audio_in`, then try `dissolve.audio_out → korupt.audio_in` | The second cable is refused (it would close a loop), the patch unchanged. Only LOOP's input accepts a loop | | | |
| R14 | The mixer: LEVEL, PAN, MUTE on each channel, by mouse, automation and MIDI LEARN | LEVEL 0.75 is unity, 1 is +5 dB; PAN is a balance; MUTE fades over 5 ms; the meters follow. The hosts list the twelve after LOOP's five (MIXER LEVEL 1 …); Logic in its own order | | | |
| R15 | **PANIC** (the button, and CC 120 in the hosts) in a patch with LOOP playing | Silence at once at every output; LOOP stopped, its loop kept; the patch and the mixer unchanged. Nothing comes back without its gesture | | | |
| R16 | Save, close, reopen a patched project (and in the standalone, quit and restart) | The cables, the mixer and IN VOICE come back; LOOP's content does not (EMPTY) | | | |
| R17 | Open a project saved with this candidate in `p1-loop` or `46a5101` | The cables to the new sockets are dropped, the default patch's are kept, the P1 instrument plays; the mixer is not there. Reopened here, the mixer is at its defaults | | | |
| R18 | **Hosts only:** two instances, different patches | Each plays its own patch | | | |

**Decisions for the owner:**
- **RT-07's replacement statistic** (A20 proposes: over 160 cycles, the mean of cycles 121 to 160 within +0.5 dB of cycles 11 to 40's, and/or a slope within ±0.005 dB per cycle). The held-out cases run once it is registered.
- **RT-08's findings** (A19, A23): eight steps above 1.1 x inside A16's windows, 1.12 to 1.32 x, where their instant switches give 2.0 to 8.6 x. Six are a module's tail overlapping the new input as the fade-in ends; the seventh and eighth are KORUPT's own response to its input fading (left and right). Longer fades did not reduce them (A19). Accept them as not switching artifacts, or ask for a remedy.
- **MIC (A18):** (a) as approved, accepting the microphone prompt at the first start on an interface with inputs; or (b) a second helper, separate from the Room helper, opening the input only on MIC's own gesture.
- **DISSOLVE (RD3):** one patchable instance (built), or a second or third instance.
- **Gain staging (RT-16):** the measured report is `evidence/RT-16-GAIN.md` here (and in `docs/p2/evidence/` on the branch); nothing was staged. Nothing reaches the cables' clamp. KORUPT's outputs sit 16 to 27 dB above the others, so one on a channel at unity drives the master's ceiling (R4, R5, R8: turn down first). KORUPT's raw square and LOOP at its knobs at 1 carry DC. The proposals: (a) a trim on KORUPT's patch outputs, (b) DC blockers on those outputs and on LOOP's, (c) nothing.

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

**Projects saved with this candidate open in the earlier builds** (RT-10): the new cables and the mixer are dropped, everything they know is kept, and they play the P1 instrument. Rolled forward again, the mixer opens at its defaults.

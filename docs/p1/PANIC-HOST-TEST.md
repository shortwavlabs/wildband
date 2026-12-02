# PANIC correction — installation, rollback and the owner's focused host test

**For the candidate in `auditions/p1r-panic`.** Its commit is in `COMMIT` there, and its files are listed in `SHA256SUMS`. It is the PANIC correction of PR #40 ([what and why](PANIC-FIX.md)), built from clean sources. **Nothing here is installed until the owner authorizes it.**

Everything below runs from inside `auditions/p1r-panic`, with Logic and Live closed until step 5.

## 1. Before: what is installed now

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
tools/installed_identity.sh ../p1r-candidate/build
```

Expected: the candidate is intact, and the installed AU and VST3 are `9a1bb13`, each marked **MATCHES the build**. This is the rollback target.

## 2. Install (only with the owner's authorization)

Move `~/Library/Audio/Plug-Ins/Components/WILDBAND.component` and `~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3` to the Trash (Finder), then:

```bash
ditto build/WILDBAND_Plugin_artefacts/Release/AU/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto build/WILDBAND_Plugin_artefacts/Release/VST3/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

## 3. What is installed is this candidate

Expected: both are marked **MATCHES the build**, with no PROBLEM line.

```bash
tools/installed_identity.sh
```

## 4. Checks on the installed plug-ins (each must end without FAIL)

**Strict `auval`:**

```bash
auval -strict -v aumu Wldb SwLb
```

**RECEIVE and lifecycle**, with `auval`'s connection count, against the installed AU:

```bash
tools/run_plugin_lifecycle_check.sh build
```

**PANIC through the installed bundles:**

```bash
tools/run_panic_check.sh --hosted $HOME/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3 $HOME/Library/Audio/Plug-Ins/Components/WILDBAND.component build
```

## 5. The owner's focused test, Logic Pro (AU) and Live (VST3)

**Setup.** As in the P1-R host test: 48 kHz, 64-sample buffer. In each host: WILDBAND on a track, RECEIVE on, a station playing, FEEDBACK at its maximum (1.0) through the host's parameter view. Only the rows below; the P1-R audition and the host rows that passed before are not repeated.

| # | Do | Expected | Logic | Live |
|---|---|---|---|---|
| P1 | **Editor PANIC at maximum FEEDBACK.** Let the station ring for a few seconds, then press PANIC in the plug-in's panel. | Silence at once: no tail, no click storm. RECEIVE shows off. Still silent after 10 s. | | |
| P2 | **MIDI CC 120** (All Sound Off). Sent from a region or clip (controller 120, any value) or from a hardware control set to send CC 120, while the station rings. | As P1, from the moment the controller arrives. | | |
| P3 | **PANIC during retuning.** Move TUNE to another station and press PANIC within a second, during the static. | Silence: no static, no old or new station. RECEIVE off. | | |
| P4 | **Repeated PANIC.** Press PANIC three times quickly, then send CC 120. | Silence throughout; nothing stuck or crashing. | | |
| P5 | **RECEIVE again.** After any of the above, press RECEIVE. | The station under TUNE returns within about 2 s, and sounds as before. | | |
| P6 | **Real-time recording through the DAW.** **Logic:** set WILDBAND's output to Bus 1, then record 30 s on an audio track whose input is Bus 1. **Live:** record onto an audio track with *Audio From* set to WILDBAND (Post FX) or to *Resampling*, *Monitor* Off. During the take, retune once, press PANIC, then RECEIVE. | The recording holds the whole performance, continuously: the station, the retune, the silence from PANIC, and the station returning. No gaps or dropouts you did not play. | | |
| P7 | **Logic only:** File ▸ Bounce ▸ Project or Section with **Mode: Realtime**, over a part where the station plays. | The bounce contains the station (an offline bounce would not: expected, documented). | | — |

Write down the host versions as shown, the interface, and anything surprising. A crash: which row, and keep the report.

## Rollback, at any time

Hosts closed. Move the two installed bundles to the Trash, then:

**To `9a1bb13`**, the P1-R candidate:

```bash
ditto ../p1r-candidate/build/WILDBAND_Plugin_artefacts/Release/AU/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto ../p1r-candidate/build/WILDBAND_Plugin_artefacts/Release/VST3/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

```bash
tools/installed_identity.sh ../p1r-candidate/build
```

**Further back, to W3:** the same two `ditto` commands, from `../w3-final/plugin/WILDBAND.component` and `../w3-final/plugin/WILDBAND.vst3`.

Neither candidate's folder is changed by any of this.

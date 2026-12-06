# WILDBAND

**A live instrument for playing the world.**

Wildband is an exploratory Shortwav Labs project: a macOS-first electronic performance instrument driven by live internet radio, the performer's surroundings, and hands-on interaction.

This repository holds a **development prototype**: a macOS standalone instrument and a first AU and VST3 plugin, built and tested from `main`. It is not a product. No platform, host or release is qualified, the musical design is still being chosen, and no release is committed.

## Design position

- **An instrument, not a recording utility.** Music is experienced in the moment; recording, sampling, and export are not required product workflows.
- **The performer participates.** Gesture, listening, improvisation, and learned technique matter more than autonomous randomization.
- **The world participates.** Live broadcasts and optional environmental sensors influence sound and modulation; live conditions can change from one performance to the next.
- **Musical agency first.** Environmental inputs can be shaped, attenuated, and bypassed; uncertainty is not an excuse for uncontrollable sound.
- **Mac first.** macOS standalone, AU and VST3 are the targets. Windows remains a later decision.

## What exists today

| | Standalone | AU / VST3 |
|---|---|---|
| Live internet radio (MP3, AAC; http and https), six stations, tuner static while a station really arrives, off-centre tuning. Optional: everything else plays without it | Yes, **only after an explicit RECEIVE** (off whenever it opens and after PANIC) | Yes, **only after an explicit RECEIVE**; plain http inside a host is unverified |
| Rings (Emilie Gillet, MIT) as the resonator, excited by the broadcast: modal, sympathetic strings, inharmonic string | Yes | Yes |
| DISSOLVE, a granular delay: off, instead of, before, after, or half before and half after the resonator | Yes | Yes |
| Patch bay with a signed depth per cable | Yes | Not yet |
| ROOM (microphone features, through a separate helper app) | Yes, off by default | Not yet |
| MIDI: learn, notes, station navigation, a RECEIVE control | Yes | Notes and a RECEIVE control; eleven host parameters |

Checked automatically: engine, receiver, tuner, concurrency, build identity, and both plugin bundles headless, with `auval`. **Not
done:** Logic, Live or any other host; physical and reliability checks; signing and notarisation. The owner's listening results
are in [`docs/p0/OWNER-FIRST-AUDITION.md`](docs/p0/OWNER-FIRST-AUDITION.md) and
[`docs/p0/OWNER-SECOND-AUDITION.md`](docs/p0/OWNER-SECOND-AUDITION.md), the resonator's in [`docs/p1/OWNER-R6-AUDITION.md`](docs/p1/OWNER-R6-AUDITION.md) and
[`docs/p1/OWNER-R7-AUDITION.md`](docs/p1/OWNER-R7-AUDITION.md) and [`docs/p1/OWNER-R8-REVIEW.md`](docs/p1/OWNER-R8-REVIEW.md). What comes next, and every open gate:
[`docs/ROADMAP.md`](docs/ROADMAP.md).

## Building

Requirements: Apple Silicon, Xcode command-line tools, CMake 3.22 or later. Builds are compiled for **macOS 12 or later** (the minimum
recorded in every binary, with no API used that is newer and unguarded); they have only been **run** on macOS 26, so nothing older is
qualified. CMake fetches JUCE 9.0.5 and the Rings sources (MIT) at pinned commits and verifies them. Offline, give local checkouts of
those commits: `-DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE` and `-DEURORACK_DIR=/path/to/eurorack`. No other dependency: streams are
decoded by macOS.

```bash
cmake -S . -B build
```

```bash
cmake --build build -j
```

```bash
ctest --test-dir build
```

```bash
open build/WILDBAND_artefacts/Release/WILDBAND.app
```

Every build carries its source commit (window title, plugin panel, `Contents/Resources/BUILD.txt`); the version number does not
identify a build. `tools/installed_identity.sh` tells whether the installed AU and VST3 are the ones just built.

The build puts `WILDBAND.app` and `WILDBAND Room.app` side by side; keep them together. WILDBAND Room is the small
helper that holds the microphone permission for the optional ROOM feature. The instrument itself never asks for the
microphone.

Other tools: `build/wildband_radio_probe_artefacts/Release/wildband_radio_probe <url>...` tests stream addresses
without an audio device; `WILDBAND.app/Contents/MacOS/WILDBAND --measure=FILE` runs the muted CoreAudio timing
sweep (it changes the output device's sample rate and puts it back); `--receive` turns RECEIVE on at start-up, for test runs that need the radio; `--mute` runs silently without touching saved
settings; `--probe=FILE` logs which CoreAudio operation, if any, makes macOS ask for the microphone. The Blender knob is rebuilt with the two commands at the top of `assets/blender/knob.py`.

## Licence

WILDBAND is free software under the **GNU Affero General Public License, version 3.0 only** (`AGPL-3.0-only`):
see [`LICENSE`](LICENSE). Copyright © 2026 Stephane P. Pericat. It is built with JUCE under JUCE's AGPLv3 option.
Third-party components and their licences are listed in [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md); what
has been reused from other projects, and what distributing a build obliges you to do, is in
[`docs/LICENSING.md`](docs/LICENSING.md). Anyone who distributes a WILDBAND binary must offer its complete
corresponding source under the same licence. The licence covers the code; it grants no rights to the Shortwav Labs or
WILDBAND names, logos or visual identity.

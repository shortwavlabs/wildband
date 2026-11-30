# Logic Pro — owner checklist for the integrated build

About 15 minutes. Musical questions already answered are not asked again (`../p0/OWNER-SECOND-AUDITION.md`). Nothing below
has been run in Logic or Live by anyone; auval and the headless checks are not host validation.

## First: is it the right build?

```bash
tools/installed_identity.sh
```

It must end without a PROBLEM line, with **MATCHES the build** for AU and VST3. The commit is the integrated `main` commit named in
the W3 closure report (this file is part of it, so it cannot contain its own number). Without the script:
`Contents/Resources/BUILD.txt` inside the installed bundle names the commit. In Logic, open the plugin (Software Instrument → AU
Instruments → Shortwav Labs → WILDBAND): the second line of its panel must show the same commit. If it does not, quit Logic,
then Logic → Settings → Plug-in Manager → select WILDBAND → Reset & Rescan. **Version 0.0.1 identifies nothing.** Stop here
if the commit is different.

| # | Do this | Expect | Result / notes |
|---|---|---|---|
| 1 | Insert it on an instrument track. Do not touch RECEIVE. Play the project for 20 s | Status "RECEIVE off - no network"; no sound | |
| 2 | Press RECEIVE while Logic plays or the track is input-monitored | On within about a second: a station, buffering in silence first | |
| 3 | Stop the transport; start again. Close and reopen the plugin window | It goes on while Logic keeps processing; otherwise it lets go after 5 s and comes back by itself | |
| 4 | Automate TUNE across two stations (dwell at least half a second) | Station change with static | |
| 5 | Stations 3 and 4 (WFMU, BBC), which are plain `http://` | They play, or the status says why not | |
| 6 | Play notes; automate LEVEL and FEEDBACK; bypass and return | Pitch follows; no clicks, no stuck sound | |
| 7 | LEARN, press a **button** on the controller. Press it again, twice | The learning press changes nothing; each later press toggles RECEIVE | |
| 8 | With RECEIVE on: save, close, reopen the project | RECEIVE is **off**; knobs and the LEARN mapping are back; one press turns it on | |
| 9 | Two instances on two tracks, RECEIVE on one, then on both | Each follows only its own RECEIVE | |
| 10 | RECEIVE on, then bounce offline | No crash; the bounce holds tails, then silence (a live broadcast cannot be rendered offline); afterwards it plays again | |
| 11 | PANIC | Silence, RECEIVE off | |
| 12 | CPU meter with one instance receiving | Note the figure and the buffer size | |

Known, do not report: LEARN with a **fader** may turn RECEIVE on while it is being taught, and a mapped fader resting above
half may do so at its first nudge (P5 requirements). The plugin has no patch bay, no ROOM, no voice selection yet: its voice
is still the original resonator, which P1-R replaces with Rings. The panel is temporary.

Write down: Logic version, Mac, interface and buffer size, and anything that surprised you.

To go back to the AU that was installed before: quit Logic, remove `WILDBAND.component` and `WILDBAND.vst3` from
`~/Library/Audio/Plug-Ins/Components` and `~/Library/Audio/Plug-Ins/VST3`, then copy
`auditions/rollback-2026-11-30-pre-w3/WILDBAND.component` into `Components`. (No VST3 was installed before W3.)

# Host qualification — procedure for the R8 build

Nothing below has been run in Logic, Live or any other host by anyone; auval and the headless checks are not host validation. **Installing needs the owner's explicit authorization**; part A is then run by the agent or by hand, parts B to D by the owner. About 30 minutes. Musical questions are not asked here ([R8-LISTENING.md](R8-LISTENING.md)).
The exact bytes are in `auditions/p1r-r8/plugin/`, with `auditions/p1r-r8/SHA256.txt`.

## A. Installation and `auval` (needs authorization; hosts quit)

1. Check what is installed now is what can be put back: both must print `identical`.

```bash
diff -rq auditions/w3-final/plugin/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component && echo identical
```

```bash
diff -rq auditions/w3-final/plugin/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3 && echo identical
```

2. Move the two installed bundles to the Trash, then copy the candidate (`ditto` keeps the bundle whole):

```bash
ditto auditions/p1r-r8/plugin/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto auditions/p1r-r8/plugin/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

3. What is installed is the candidate, byte for byte (both must print `identical`):

```bash
diff -rq auditions/p1r-r8/plugin/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component && echo identical
```

```bash
diff -rq auditions/p1r-r8/plugin/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3 && echo identical
```

4. `auval` and the RECEIVE suite against the **installed** AU (RX-10 to RX-32; its VST3 is the one in `build/`, built from the same sources), then `auval` strictly, then the headless check of the installed AU and the candidate VST3. Each must end without FAIL. (`tools/installed_identity.sh` compares with `build/`, which holds a later commit: not used here.)

```bash
tools/run_plugin_lifecycle_check.sh
```

```bash
auval -strict -v aumu Wldb SwLb
```

```bash
build/wildband_plugin_check_artefacts/Release/wildband_plugin_check vst3=$PWD/auditions/p1r-r8/plugin/WILDBAND.vst3 fixtures=$PWD/tests/fixtures/pre-rings-state
```

**Rollback**, at any time: quit hosts, move the two bundles to the Trash, `ditto` them back from `auditions/w3-final/plugin/`, and repeat step 1.

## B. Logic Pro: is it the right build, and is it whole?

Software Instrument → AU Instruments → Shortwav Labs → WILDBAND: the last line of its panel must show the commit named in `SHA256.txt`. If not: Logic → Settings → Plug-in Manager → WILDBAND → Reset & Rescan. Stop if it differs.

| # | Do this | Expect | Result / notes |
|---|---|---|---|
| 1 | Insert it. Do not touch RECEIVE. Play 20 s | "RECEIVE off - no network"; no sound | |
| 2 | RECEIVE while Logic plays or the track is input-monitored | A station within about a second, buffering in silence first | |
| 3 | Stop and start the transport; close and reopen the window | Goes on while Logic processes; otherwise it lets go after 5 s and comes back | |
| 4 | Automate TUNE over two stations | Station change with static | |
| 5 | Stations 3 and 4 (plain `http://`) | They play, or the status says why not | |
| 6 | **MODEL**: in the automation menu it is the eleventh parameter, after the ten. Automate it through its three values while a station plays, write, read back, and bounce in real time | The model changes where written, the old sound rings out, no click. Reading back sounds as written | |
| 7 | Automate LEVEL, FEEDBACK, PITCH, DRIFT as **ramps and as steps**; play notes; bypass and return | Follows; no zipper, no click, no stuck sound | |
| 8 | The panel's **DISSOLVE, FEEDBACK and DRIFT** selectors: change each; the project must show it has something to save (the close button's dot). Save, close, reopen | All three, MODEL and the ten are back; RECEIVE is off | |
| 9 | A **project saved with the installed build of before** (W3), opened with this one | Its ten values; modal; DISSOLVE off; it sounds different, by decision | |
| 10 | LEARN, press a **button**; press it twice more | The learning press changes nothing; each later press toggles RECEIVE | |
| 11 | Two instances, RECEIVE on one, then both | Each follows its own | |
| 12 | RECEIVE on, bounce offline | No crash; tails, then silence; afterwards it plays again | |
| 13 | Let FEEDBACK hold at 100 %, stop the transport; PANIC | Logic's stop may silence it (that is the host's reset: say whether it does); PANIC: silence, RECEIVE off | |
| 14 | CPU meter, one instance, DISSOLVE half and half | Figure and buffer size | |

## C. Latency compensation (RP-05 in a host)

The plug-in reports 24 samples at 48 kHz (0.5 ms), 102 at 44.1 kHz (2.3 ms), 191 / 208 / 416 at 88.2 / 96 / 192 kHz.

1. Project at 44.1 kHz. Track 1: WILDBAND, RECEIVE on, a station, MIX 0, LEVEL automated as a step from 0 to 100 % at bar 3. Track 2: an audio region with one click exactly at bar 3.
2. Logic → Settings → Audio → General → Plug-in Latency Compensation **All**. Bounce both tracks in real time, each to its own file.
3. Compare: WILDBAND's onset against the click. Expect it within one I/O buffer plus 16 samples (hosts apply automation per buffer; the plug-in one control tick after it), and **not** 102 samples further away than with compensation **Off**: switch it off, bounce again, and the click (not WILDBAND) must have moved by 102 samples, ±1.
4. Change MODEL and DISSOLVE while it plays: the reported latency (Logic's latency display in the mixer, where shown) must not change.

## D. A VST3 host (Live, Reaper or Cubase)

Scan, insert, rows 1 to 4, 6 to 9 and 12 above; generic parameter list shows the ten and MODEL; opening and closing the editor ten times.

Known, do not report: LEARN with a **fader** may turn RECEIVE on while it is being taught, and a mapped fader resting above half may do so at its first nudge (P5 requirements). The plug-in has no patch bay and no ROOM. The three selectors are configuration: saved, not automated. The panel is temporary.

Write down: host and version, Mac, interface and buffer size, and anything that surprised you.

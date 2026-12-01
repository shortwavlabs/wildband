# Host qualification — procedure

Nothing below has been run in Logic, Live or any other host by anyone; `auval` and the headless checks are not host validation. **Installing needs the owner's explicit authorization** (the R8 listening is done: accepted, 2026-12-01). Part 0 installs nothing. Part A then, by the agent or by hand; parts B to D by the owner. About 40 minutes. Musical questions are not asked here ([R8-LISTENING.md](R8-LISTENING.md)).

**Everything comes from one folder.** The plug-ins, the test programs, their fixtures and scripts are copied together from one clean commit, with their digests. Every command of parts 0 to C is run **from inside that folder**, so nothing of a later build can slip in. Only what is in it is qualified; a rebuilt byte is another candidate. (`auditions/p1r-r8/plugin` was for the listening build; it is not the candidate.)

## 0. The candidate (agent; installs nothing)

1. On the final commit, clean. Everything is built anew. It refuses a dirty tree, a bundle whose build record or executable does not carry the commit, or an invalid signature:

```bash
tools/make_candidate.sh auditions/p1r-candidate
```

```bash
cd auditions/p1r-candidate
```

2. The folder is whole (prints nothing), and the commit is the one under review:

```bash
shasum -a 256 -c --quiet SHA256SUMS && cat COMMIT
```

3. The headless checks on these very bundles, the AU loaded in process. Each must end without FAIL:

```bash
build/wildband_plugin_check_artefacts/Release/wildband_plugin_check vst3=$PWD/build/WILDBAND_Plugin_artefacts/Release/VST3/WILDBAND.vst3 au=$PWD/build/WILDBAND_Plugin_artefacts/Release/AU/WILDBAND.component fixtures=$PWD/tests/fixtures/pre-rings-state
```

```bash
build/wildband_state_check_artefacts/Release/wildband_state_check
```

```bash
tools/run_plugin_lifecycle_check.sh --built build
```

4. The latency tool tells what moved, on synthetic bounces:

```bash
python3 -I tools/latency_onsets.py --self-test
```

## A. Installation and `auval` (needs authorization; hosts quit)

1. **What can be put back, before anything is replaced.** The kept bundles are whole, signed, and identical to what is installed now. Stop if any of these prints a difference or a failure.

```bash
(cd ../w3-final && shasum -a 256 -c --quiet ../w3-final.sha256 && echo "kept bundles whole")
```

```bash
codesign --verify --deep ../w3-final/plugin/WILDBAND.component ../w3-final/plugin/WILDBAND.vst3 && echo "kept signatures valid"
```

```bash
diff -rq ../w3-final/plugin/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component && echo identical
```

```bash
diff -rq ../w3-final/plugin/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3 && echo identical
```

(Checked read-only on 2026-12-01: 82 of 82 digests, both signatures, both identical; AU `7168dce8…`, VST3 `a5ffbce4…`. Check again on the day.)

2. Move the two installed bundles to the Trash (Finder), then copy the candidate:

```bash
ditto build/WILDBAND_Plugin_artefacts/Release/AU/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto build/WILDBAND_Plugin_artefacts/Release/VST3/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

3. What is installed is the candidate (ends without a PROBLEM line, **MATCHES the build** for both):

```bash
tools/installed_identity.sh
```

4. The RECEIVE suite and `auval` against the **installed** AU, `auval` strictly, and the headless check of both installed plug-ins. Each must end without FAIL:

```bash
tools/run_plugin_lifecycle_check.sh build
```

```bash
auval -strict -v aumu Wldb SwLb
```

```bash
build/wildband_plugin_check_artefacts/Release/wildband_plugin_check vst3=$HOME/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3 fixtures=$PWD/tests/fixtures/pre-rings-state
```

**Rollback**, at any time: quit hosts, move the two bundles to the Trash, `ditto` them back from `../w3-final/plugin/`, and repeat the last two commands of step 1.

## B. Logic Pro: is it the right build, and is it whole?

Software Instrument → AU Instruments → Shortwav Labs → WILDBAND: the last line of its panel must show the commit in the candidate's `COMMIT`. If not: Logic → Settings → Plug-in Manager → WILDBAND → Reset & Rescan. Stop if it differs.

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
| 15 | A rhythmic station: the same sound as the standalone with the same ten values, model and choices, hits in STRIKE included (the plug-in's patch is the default one) | The same, by ear; the response to hits swells in and eases out (Organic) | |

## C. Latency compensation: what the host really does (RP-05 in a host)

The plug-in reports 24 samples at 48 kHz, **102 at 44.1 kHz**, 191 / 208 / 416 at 88.2 / 96 / 192 kHz, whatever the voice, the place of DISSOLVE or any parameter. What a host does with it is *its* choice: it may delay the other tracks, start the instrument earlier, or nothing. So both tracks are measured against the place they were written to, and only the difference between two bounces is read.

1. Project at 44.1 kHz, 60 bpm, smallest I/O buffer (write it down), Logic's *Sample Accurate Automation* for plug-in parameters on (write down what is there). RECEIVE on, a station with steady sound.
   Track 1: WILDBAND, panned **hard right**, MIX 0 %, the panel else at its defaults. LEVEL automated: 0 % until bar 2; then, 32 times, a step up to 50 % exactly on the beat and down to 0 % half a beat later.
   Track 2: an audio region, panned **hard left**: one single-sample click exactly on each of those 32 beats.
2. Bounce **in real time** to a 24-bit stereo WAV three times, changing nothing but Settings → Audio → General → *Plug-in Latency Compensation*: `off.wav`, `instruments.wav` (Audio and Software Instrument Tracks), `all.wav`. Then `off2.wav` again, to see how repeatable it is.
3. `--first` is the time of the first of the 32 beats in the file, in seconds:

```bash
python3 -I tools/latency_onsets.py --first 4 --every 1 --count 32 off.wav instruments.wav all.wav off2.wav
```

It prints where the click is (to the sample) and where the plug-in is (with its standard error, from the mean power over the 32 gates), and, against the first file, **how much each of the two moved and the plug-in relative to the click**.

4. Read it like this, whichever track moved:

| Seen | Means |
|---|---|
| `off2` against `off`: both within the stated error | The measurement repeats. Otherwise it is inconclusive, whatever else it says |
| `instruments` or `all` against `off`: the plug-in stands **−102** samples relative to the click, within the stated error | That setting compensates the reported latency, by delaying the click (+102), by advancing the plug-in (−102), or some of each: write down which |
| 0 within the error | That setting does not compensate this plug-in: a finding about that host and setting, not a pass |
| Anything else | A finding: write down the numbers |
| INCONCLUSIVE | More gates, or a steadier station; nothing is concluded |

The plug-in's own figure is not its latency (LEVEL is smoothed over 15 ms, and a host may place automation per buffer): only differences count.

5. Repeat at 96 kHz (208 samples) if 44.1 kHz was conclusive. Change MODEL and DISSOLVE while it plays: the latency the host shows for the plug-in must not change.
6. The same in the VST3 host of part D.

## D. A VST3 host (Live, Reaper or Cubase)

Scan, insert, rows 1 to 4, 6 to 9 and 12 above; generic parameter list shows the ten and MODEL; opening and closing the editor ten times.

Known, do not report: LEARN with a **fader** may turn RECEIVE on while it is being taught, and a mapped fader resting above half may do so at its first nudge (P5 requirements). The plug-in has no patch bay and no ROOM. The three selectors are configuration: saved, not automated. The panel is temporary.

Write down: host and version, Mac, interface and buffer size, and anything that surprised you.

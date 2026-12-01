# Host test — for the owner (Logic Pro and Ableton Live)

For the candidate `9a1bb13`, **installed on 2026-12-01** ([what was checked](P1R-FINAL.md), section 7). Nothing on this sheet has been run by anyone. About 40 minutes. Not a listening test: musical questions are settled.
The rows and their numbers are those of [LOGIC-OWNER-CHECKLIST.md](LOGIC-OWNER-CHECKLIST.md), parts B to D; this sheet adds what is specific to the two hosts on this Mac (Logic Pro 13.0, Live 12 Suite 12.4.16) and the place to write results. Menus may be named differently in these versions: write down what you find.

**Before you start.** The panel's last line must show `9a1bb13`. If it does not, stop: Logic → Settings → Plug-in Manager → WILDBAND → Reset & Rescan; Live → Settings → Plug-ins → Rescan (hold Option for a full one). If it still differs, stop and write down what it shows.

**Put back what was there before**, at any time, hosts closed: move `~/Library/Audio/Plug-Ins/Components/WILDBAND.component` and `~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3` to the Trash, then, from `auditions/p1r-candidate`:

```bash
ditto ../w3-final/plugin/WILDBAND.component ~/Library/Audio/Plug-Ins/Components/WILDBAND.component
```

```bash
ditto ../w3-final/plugin/WILDBAND.vst3 ~/Library/Audio/Plug-Ins/VST3/WILDBAND.vst3
```

## 1. Logic Pro (the AU)

Part B of the checklist, rows 1 to 15, as written. If time is short, in this order: **1, 2, 6, 7, 8, 9, 13**, then the rest.

| Row | Result (as expected / what happened) |
|---|---|
| 1 inserted, RECEIVE off | |
| 2 RECEIVE | |
| 3 transport, window | |
| 4 TUNE automated | |
| 5 plain `http://` | |
| 6 MODEL automated, read back, real-time bounce | |
| 7 ramps and steps; notes; bypass | |
| 8 three selectors saved with the project | |
| 9 a project saved with W3 | |
| 10 LEARN | |
| 11 two instances | |
| 12 offline bounce | |
| 13 hold, stop, PANIC | |
| 14 CPU (figure, buffer) | |
| 15 same as the standalone | |

## 2. Ableton Live (the VST3)

Plug-ins → VST3 → Shortwav Labs → WILDBAND on a MIDI track. Rows **1 to 4, 6 to 9 and 12** of part B, with Live's words: automation lanes instead of Logic's menu; "save, close, reopen" the Set; row 9 needs a Set saved with the older build (if there is none, write "no such Set": the state itself is checked headless, RP-12); row 12 is Export Audio/Video, which renders offline.

| Row | Result |
|---|---|
| Scan; found once; the generic parameter list has the ten and MODEL | |
| 1 to 4 | |
| 6 MODEL automated and read back | |
| 7 ramps and steps; notes; device off and on | |
| 8 selectors saved with the Set | |
| 9 older Set | |
| 12 offline export | |
| Editor opened and closed ten times | |

## 3. Latency: what the host really does

**Two different things.** *Headless, done:* the plug-in reports 24 / 102 / 191 / 208 / 416 samples (48 / 44.1 / 88.2 / 96 / 192 kHz), and its sound is that late, in the AU and the VST3. *In a host, only here:* whether the host makes up for it, and how. The headless result says nothing about the second.

**Logic:** part C of the checklist.

**Live:** an export renders offline, and the radio plays in real time only, so record instead. Set the Set to 44.1 kHz, 60 bpm. The two tracks of part C (WILDBAND hard right, LEVEL gated by 32 steps exactly on the beats; a click on each beat hard left). A third audio track: Audio From *Resampling*, monitoring Off, armed; record one take from bar 1. Two takes with **Options → Delay Compensation on** (`on.wav`, `on2.wav`) and one with it **off** (`off.wav`), nothing else changed; *Reduced Latency When Monitoring* off. Export each recorded clip alone (Normalize off, warp off).

```bash
python3 -I tools/latency_onsets.py --first 4 --every 1 --count 32 off.wav on.wav on2.wav
```

Read both hosts with the table of part C. In short: the plug-in **−102** samples against the click, compared with the setting off, within the printed error: that setting compensates. **0** within the error: it does not, for this plug-in. `on2` (or `off2`) must agree with its twin, or the measurement does not repeat and **nothing is concluded: write INCONCLUSIVE**. An error as large as the 102 samples in question is also INCONCLUSIVE: do not read a trend into it.

| Host | Buffer | Setting | Click moved | Plug-in moved | Relative, with error | Repeats? | Conclusion |
|---|---|---|---|---|---|---|---|
| Logic | | off / instruments / all | | | | | |
| Live | | off / on | | | | | |

## 4. Write down

Host versions as shown, Mac, interface, buffer, and anything that surprised you. A crash: which row, and keep the report. Then stop; nothing has to be decided from this sheet.

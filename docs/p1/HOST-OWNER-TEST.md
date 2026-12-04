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
| 1 inserted, RECEIVE off | **PASS** |
| 2 RECEIVE | **PASS** (live radio) |
| 3 transport, window | **PASS** (transport and editor lifecycle) |
| 4 TUNE automated | Not reported separately (parameter automation passed, row 7) |
| 5 plain `http://` | Not reported |
| 6 MODEL automated, read back, real-time bounce | **PASS** (MODEL automation) |
| 7 ramps and steps; notes; bypass | **PASS** (parameter automation) |
| 8 three selectors saved with the project | **PASS** (session persistence) |
| 9 a project saved with W3 | **Not applicable**: no older project available. State migration is covered headless only (RP-12) |
| 10 LEARN | **PASS** |
| 11 two instances | **PASS** |
| 12 offline bounce | **Expected behaviour** (offline contract): the DISSOLVE tail, then silence. **Recovery afterwards: PASS.** The "real-time bounce" reported as failing was Bounce in Place and a Stereo Output bounce: both render offline here (see below), so the same result is expected. A **real-time recording** is not shown yet |
| 13 hold, stop, PANIC | FEEDBACK maximum: **PASS** (through the host's controls). PANIC: **pass with observations** by the owner (an audible DISSOLVE tail remains, found musically pleasant); diagnosed as **a defect** against PANIC's silence contract (below) |
| 14 CPU (figure, buffer) | Moderate with two instances, no glitch or dropout; **no figure measured** |
| 15 same as the standalone | **PASS WITH OBSERVATIONS**: the musical experience is positive; a full comparison is hard with the temporary editor |

### Results, both hosts (the owner, 2026-12-01; follow-up and Live the same evening)

48 kHz, 64-sample buffer, Arturia MiniFuse 1; Logic Pro 13.0 (AU) and Live 12 Suite (VST3); the installed candidate `9a1bb13`. Figures behind the findings below: [evidence](evidence/p1r-host-findings.txt).

**Rendering: what each mode is, and what it should give.** RECEIVE is never granted by an offline render and the receiver never connects during one; the render holds what the instrument was already making, then silence. Apple's Logic guide: *Bounce in Place* is performed offline for software-instrument tracks with internal sources; *Bounce Project or Section* (the Stereo Output bounce) has Automatic, Offline and Realtime modes, and Automatic chooses offline unless a channel needs real time. Live's *Export Audio/Video* renders offline. **So every bounce tried so far was an offline render, and "the DISSOLVE tail, then silence" is what the contract says it gives:** not a DSP failure, and nothing to work around by connecting offline (not done: RECEIVE stays explicit).
The two Bounce in Place files in the project agree: one is all zeros, the other starts with a tail at −27 dBFS that decays to zeros at 8.4 s, no broadcast in either. That the second begins with the live session's tail suggests that Logic rendered with the **same instance**, not reset at the bounce's start, rather than a new one; inferred from the file, not seen. **Recovery after an offline render: PASS in Logic; not separately confirmed in Live** (headless, RX-24: RECEIVE connects again in real time afterwards).

**A real-time recording, both hosts (proposed workflow; not yet confirmed by the owner):**
- *Logic:* either **File ▸ Bounce ▸ Project or Section with Mode set to Realtime** (not Automatic), or record the instrument into an audio track: set WILDBAND's channel output to a bus (Bus 1), create an audio track with input Bus 1, record-enable it, play and record. The bus recording also captures what MIX, LEVEL and automation do.
- *Live:* create an audio track with *Audio From* set to WILDBAND's track (Post FX) or to *Resampling*, *Monitor* Off, armed; record in the Arrangement; then export that recorded clip (an export of a recording has nothing live left to lose).
- Expect up to about 2.5 s at the start without radio if the receiver is not already playing: 1.5 s of real-time rendering before it connects, then about 0.75 s of buffering (the receiver lifecycle).

**MODEL in Live.** JUCE describes MODEL to a VST3 host as discrete (a step count of 2 for three models) and the plug-in rounds a normalised value to the nearest model. Live stored MODEL in the Set as a continuous parameter (float, 0 to 1, no quantisation) with breakpoints 0 → 0.64 → 1.0, and draws a ramp between them; the model then changes where the ramp crosses the middle of a step, which is what was heard. **This is how Live treats the parameter, not a fault in the plug-in's conversion**; Logic, which the AU tells MODEL is indexed, steps (row 6 passed there). Workaround in Live: draw MODEL's automation as steps (two breakpoints at the same moment, or the draw mode on the grid). The parameter stays an `AudioParameterChoice`, discrete, with its ID and index; whether a VST3 list flag would make Live step it is a question for review, not a change made.

**PANIC: a defect, and why the tail is heard.** Neither buffered host audio nor an intended fade: **the processor goes on producing sound.** PANIC in the plug-in resets the engine (exact silence) and revokes RECEIVE, which makes the radio fade out over its usual 20 ms; but the engine applies the reset *before* it reads the radio, so those last 20 ms of the station enter the cleared Rings and DISSOLVE and ring. In a simulation with the candidate's engine: at FEEDBACK 0.55 a tail from −22 dBFS that decays over several seconds; **at FEEDBACK 1.0 a hold at about −21 to −34 dBFS**. PANIC is the emergency recovery, so this is recorded as **a confirmed defect** of the plug-in's PANIC (the standalone's PANIC silences the resonators and leaves the radio on, by design). Smallest correction, **proposed, not made:** after a PANIC the plug-in feeds the engine silence instead of the radio until the radio's fade has ended (25 ms), keeping the immediate revocation of RECEIVE; a test plays the radio at FEEDBACK 1.0, presses PANIC and requires exact silence within 25 ms. A gentle musical stop, which the owner liked, is a separate idea for the performance-control review.

**Latency compensation in a host: NOT TESTED in either host.** Headless RP-05 stands (reported and real latency agree, 5 rates). **Proposed:** the host measurement moves into P2's qualification, with the expanded routing and the output stage's latency contract. It is not claimed verified.


### The owner's dispositions (2026-12-01, with the merge authorization)

| Finding | Disposition |
|---|---|
| Offline bounces and exports give the tail, then silence | Consistent with the RECEIVE contract. Explicit authorization is kept; nothing connects offline. The limitation is documented with the offline-rendering contract ([RECORDING-AND-RENDERING.md](../RECORDING-AND-RENDERING.md)). |
| Real-time recording | Must be demonstrated in Logic and in Live before release qualification, with the hosts' own routing and resampling, never an internal recorder: **a release gate** (roadmap P5, P7). |
| MODEL in Live | Recorded. Live interpolates MODEL's automation; stepped automation is the workaround, for the field guide. Whether a VST3 list flag changes it is deferred. |
| Latency compensation in a host | **Deferred to P2's exit gate, approved, unverified.** |
| PANIC | A confirmed defect, **corrected**. **Since 2026-12-03 the correction is in `main`** ([#40](https://github.com/shortwavlabs/wildband/pull/40), merge `170d682`). It was installed as `9a78854` and then `46a5101`, and qualified in Logic (P3–P6) and reported in Live, with the gaps of [the qualification record](PLUGIN-UI-OWNER-QUALIFICATION.md). Its tests were registered first and failed on this candidate; the correction was revised twice after review. (At P1-R's integration on 2026-12-01 it was not merged, not installed and not qualified in a host, and `main` and `9a1bb13` had the defect.) PANIC with LOCAL patched is a separate gap, decided by the owner and registered in [PANIC-INSTRUMENT.md](PANIC-INSTRUMENT.md). The gentle, decaying stop the owner liked is a separate future performance control, not part of PANIC. |
| RP-21 | The deferral to P2's exit gate, its thresholds and its failures are kept as they are. |
| The standalone's PANIC | Different by design until 2026-12-03: it silenced the resonators and left the radio playing, because it has no RECEIVE. **Superseded by the owner's instrument-wide contract:** the standalone follows the same PANIC ([PANIC-INSTRUMENT.md](PANIC-INSTRUMENT.md), IR7), qualified before the next playable candidate. Implemented and tested in process (`8d91658`, not integrated); the owner's qualification is pending. |

### Logic's first results (the owner, 2026-12-01)

Logic Pro 13.0, 48 kHz, 64-sample buffer, Arturia MiniFuse 1; the installed candidate `9a1bb13`. **Build identity: PASS** (the panel showed the candidate's commit). Latency compensation (section 3) and Live (section 2) are still to be done.

**Row 12, the silent offline bounce: what the contract says, and what is still to be seen.** The documented offline contract ([receiver lifecycle](PLUGIN-RECEIVER-LIFECYCLE.md)): an offline render never activates the receiver, a live session that switches to offline is suspended, and *the render contains the instrument's own response to whatever is already in the engine and ring (tails, then silence); a live broadcast cannot be rendered faster than it arrives.* In the code: offline blocks run the engine normally with no radio input; tuner static sounds only while the receiver is active; a host's `reset()` (stop, move) clears every sound at the next block; the plug-in reports a 10 s tail. So **a bounce that starts from rest is expected to be silent**, and a bounce started while something rings should contain that ring and then silence, unless the host resets the instrument first (whether Logic does at a bounce's start is not known). Not yet seen, and needed before row 12 is a pass:

1. that the bounce **completed** (its file exists, with the region's length plus the tail Logic adds);
2. **recovery:** after the bounce, press play without touching RECEIVE. By the contract RECEIVE stays on, and the station returns once real-time playback has run for about 1.5 s, then buffers. Headless, on the installed AU: no connection during an offline render (RX-18), and RECEIVE connects again in real time afterwards (RX-24) ([evidence](evidence/p1r-installed.txt)). Those checks count connections; **no existing check looks at the audio of an offline render**;
3. (only if wanted) tails: play with FEEDBACK high until it rings, then bounce. Silence there means Logic reset the instrument at the bounce's start, which the contract allows.

To record a station, bounce in **real time** (row 6 did).

**Row 13, FEEDBACK at 100 %: found.** The plug-in's temporary panel has **no knobs at all**: RECEIVE, LEARN, PANIC, MODEL and the three selectors; its own note says the ten parameters are in the host's parameter view. FEEDBACK is a host parameter from 0 to 1 (the installed AU tells `auval` *Minimum 0, Default 0.55, Maximum 1.0000000*, rampable, writable), and the plug-in passes the host's value to the instrument unchanged; at 1.0 the engine holds (RP-09). So **host automation can reach the maximum**, as far as the code and the AU's description go; no existing check drives it to exactly 1.0 through a host (the automation check stops at 0.99). To finish row 13 in Logic: open the plug-in's generic controls (*View ▸ Controls* in the plug-in window) and drag FEEDBACK to its end (1.00), or draw its automation at the top; let it ring, stop the transport (say whether the stop silences it: that is the host's reset), then PANIC (silence, RECEIVE off).

**Development-stage limitation, recorded.** The plug-ins' editor is temporary and much smaller than the standalone (no knobs, no patch bay; the plug-ins play the default patch). **Full musical functionality and patching parity between the standalone, the AU and the VST3 are required for the finished instrument** (roadmap). It is why row 15 could not be a full comparison.

## 2. Ableton Live (the VST3)

Plug-ins → VST3 → Shortwav Labs → WILDBAND on a MIDI track. Rows **1 to 4, 6 to 9 and 12** of part B, with Live's words: automation lanes instead of Logic's menu; "save, close, reopen" the Set; row 9 needs a Set saved with the older build (if there is none, write "no such Set": the state itself is checked headless, RP-12); row 12 is Export Audio/Video, which renders offline.

| Row | Result |
|---|---|
| Scan; found once; the generic parameter list has the ten and MODEL | **PASS** (identity and discovery) |
| 1 to 4 | **PASS** (RECEIVE and radio; transport and editor) |
| 6 MODEL automated and read back | **Pass with observations**: MODEL's automation looks continuous, and the model changes halfway between two points instead of stepping. Diagnosed: how Live treats this parameter, not a conversion in the plug-in (below) |
| 7 ramps and steps; notes; device off and on | **PASS** (automation; device bypass) |
| 8 selectors saved with the Set | **PASS** (session persistence) |
| 9 older Set | Not reported |
| 12 offline export | **Expected behaviour**: the DISSOLVE tail, then silence (Live's export renders offline). Recovery afterwards **not separately confirmed** |
| Editor opened and closed ten times | Not reported separately (transport and editor: PASS). Also: musical experience **PASS**, CPU and stability **PASS** (no figure) |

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
| Logic | 64 | **NOT TESTED** | | | | | |
| Live | 64 | **NOT TESTED** | | | | | |

## 4. Write down

Host versions as shown, Mac, interface, buffer, and anything that surprised you. A crash: which row, and keep the report. Then stop; nothing has to be decided from this sheet.

# WILDBAND — P1-R R8: convergence and qualification

Branch `p1/r8-convergence`, on `p1/r7-ranges`. Assignment: [the owner's R7 results](OWNER-R7-AUDITION.md); [plan](RINGS-PRODUCTION-PLAN.md) section 12. **R8 stops here, at its final review.** [Preliminary technical review](#7-preliminary-technical-review-2026-12-01) received; stopped pending the owner's listening. Not merged, not installed. Audition build: `auditions/p1r-r8` (`6f7fef9`), [focused comparison](R8-LISTENING.md). `auditions/p1r-r6` and `p1r-r7` unchanged.

> **Accepted by the owner, 2026-12-01** ([review](OWNER-R8-REVIEW.md)), and finished in [P1R-FINAL.md](P1R-FINAL.md): STRIKE's response is Organic in all formats, the crossing of STEP OVER meets its check at 5 ms, the LAB is gone, and what RP-21's failing lines are is explained there (what this record says about the loop's sensitivity is **superseded**). What follows is R8 as it was.

**Status in four words, kept apart:** PASS (a registered gate met), EXCEPTION PROPOSED (a registered gate not met to the letter; a narrow disposition is proposed and *not* taken), OWNER (a musical decision), OUTSTANDING (not done, with its procedure).

## 0. What is played

| Subject | Configuration | From |
|---|---|---|
| Resonator | Rings only; three models, modal by default; tails kept across a switch; R7's resampler | R4 to R7 |
| STRIKE | The pluck beside the broadcast, always. Between hits the broadcast is sample-identical to the resonator alone. A hit is as strong as its peak, times DEPTH, times COUPLE; none, 0 or a negative DEPTH plucks nothing; Rings is told nothing of it (RP-02) | R7 |
| DISSOLVE | Five places; **a new instrument opens half before, half after.** R6's levels, and one change: the loop after the resonator saturates at a quarter instead of 1 | R6; section 2 |
| FEEDBACK in the sympathetic strings | As upstream (default), or damped. **The damping is a gain on the strings' output that follows the energy put into them; the strings' own decay inside Rings is not changed** (so a soft passage after a loud one starts lower for a second: [R7](RINGS-R7.md), section 4). The other models are not touched | R7 |
| DRIFT | A position (default), or a movement around a fixed position | R6, R7 |
| Modal centre | STEP OVER (0.04) | R6 |
| Output | The safety clip as it was; no oversampling (P2) | R6 |

Gone: FILL, the position that moves, R7's staging, the STRIKE options of the LAB. Their evidence is in R6's and R7's records and audition builds. Upstream's own pluck and the untouched centre stay in the adapter only as what the gates compare with; no shell offers them.
The LAB (standalone, never saved) keeps the two comparisons this review may still want (DISSOLVE's loop as at R6; the centre stepped over only at rest) and the older STRIKE response A/B/C.

**In the shells.** Standalone: three selectors under the title, saved (`dissolve`, `feedbackMode`, `driftMode`). AU and VST3: the same three in the temporary panel, saved in **state version 3** (`dissolvePlace`, `feedbackMode`, `driftMode`); changing one tells the host that there is something to save. **They are configuration, not host parameters:** the eleven parameters, their IDs, order, ranges, defaults and automation are untouched, and P2's patch field and the control-contract review stay free to decide what they become.

**What opens how** (RP-12, each row checked; what is loaded in the plug-ins is judged by its samples):

| Saved by | Model | DISSOLVE | FEEDBACK, DRIFT |
|---|---|---|---|
| Nothing: a new instrument | modal | half and half | as upstream; a position |
| Plug-in state 1 (`main`, the original resonator) | modal | off: it had none | same |
| Plug-in state 2 (R5 to R7, never released) | its own | off | same |
| Plug-in state 3 | its own | its own | its own |
| Standalone before P1-R (`labVoice`) | as R5 decided | as R5 decided (0, or 2 for "Dissolve into it") | same |
| Standalone of R5 to R7 (`dissolve`) | its own | its own | same; R7's LAB choices are comparisons and left behind |
| A value out of range | modal | off | as upstream; a position |

The other way: the installed `main` AU and VST3 read a version 3 state with their ten knobs, and ignore the rest.

**What sounds different on purpose, in any session saved before:** the resonator is Rings instead of the original (timbre, decay and pitch response of every control, no self-oscillation: section 6 of the plan); the modal model and DISSOLVE off; RADIO HITS into STRIKE (the plug-in's fixed patch has that cable) plucks; DRIFT is a position, not a wander; 0.5 ms of latency at 48 kHz, up to 2.3 ms elsewhere, reported.

## 1. Criteria for DISSOLVE's levels, registered before the change

They replace R7's targets, which judged loudness relative to DISSOLVE off; by the owner's decision those do not outrank the accepted experience, and R7's results stay in [its record](RINGS-R7.md). **Chosen after the [pilot](evidence/r8-pilot.txt)**, in the production configuration (the pluck beside the broadcast, the centre stepped over), before any code:

| | Criterion | R6's levels in the pilot |
|---|---|---|
| L1 | *Character.* DISSOLVE alone and before the resonator: R6's samples. After it and half and half: on four stations, three models, default patch and COUPLE, within 0.5 dB RMS of R6's levels up to FEEDBACK 0.8, within −2.0 to +0.5 dB at the stop | — |
| L2 | *Regeneration.* 1, 3 and 6 s after a station stops, FEEDBACK 0.55, 0.8 and 1.0: within 1.5 dB of R6's levels, where those are above −80 dBFS | — |
| L3 | *The safety clip is not what holds the sound down.* At LEVEL 0.5, MIX 1.0, hits in STRIKE, COUPLE 0.4 and 1.0, the default patch and one with every radio control plugged in, nine sources, FEEDBACK 0.55, 0.8, 1.0: before, after and half and half lose at most 1.0 dB RMS in the clip | **2.9 dB (after), 2.3 dB (half and half; 100 % of samples beyond half the ceiling): not met** |
| L4 | *Sustained, not accumulating.* 120 s of noise or a tone, then 120 s of silence, over TONE and PITCH: with FEEDBACK up to 0.8 no 20 s of silence is louder than the 20 s before; at the stop, where it is meant to go on by itself, at most −8 dBFS RMS into the clip at LEVEL 0.5 | **−4.2 dBFS (half and half): not met** |

Listed, not judged: DISSOLVE alone, whose level of R6 is restored on purpose (on loud stations 0.5 to 1.6 dB of clip at default COUPLE, up to 2.8 at COUPLE 1.0); growth in silence at the stop; R7's targets on R8's levels; the drive into the clip at LEVEL 1.0.

**RP-21's drive, registered now, before the products are measured:** the most that reaches the clip with Rings in the path over 12 600 settings of the production configuration with hits, COUPLE 0, 0.4 and 1.0 and three patches. In the pilot, with the change below, +5.8 dBFS RMS (half and half, COUPLE 1.0); R6's levels gave +11.8. DISSOLVE alone, where Rings rests and nothing is converted, reaches +11.7.
The isolated clip is measured at the registered +6.2 (R6's, which covers it) and at +11.7 as well.

## 2. DISSOLVE's levels: what was found, and the one change

[Pilot](evidence/r8-pilot.txt), [before](evidence/r8-levels-before.txt), [now](evidence/r8-levels.txt).

- **What cost the presence in R7** were the level taken off with regeneration (up to 4 dB), the smaller regeneration after the resonator, and the trim of DISSOLVE alone (12.5 dB): half and half was 1 dB lower on stations at FEEDBACK 0.55, 2.5 at 0.8 and 5.7 at the stop. All three are gone.
- **What gave the headroom** was almost only the loop's saturation after the resonator. Kept alone, stations stay within 0.4 dB of R6 up to FEEDBACK 0.8 and 1.6 dB at the stop; off, alone and before are **R6's samples** (against R6's own sources: [18 cases, 0 differ](evidence/r8-parity-with-r6.txt); and with the LAB at R6's loop all places, 90 cases, 0 differ).
- **What it is for:** with the default patch, COUPLE at 1.0 and FEEDBACK high, R6's loop after the resonator lives in the safety clip: up to 100 % of samples beyond half the ceiling, 2.3 to 2.9 dB taken off at LEVEL 0.5. Now 0.3 (after) and 0.7 dB (half and half). Of the saturation levels tried (1, 1/2, 1/3, 1/4, 1/5) a quarter is the highest that keeps what reaches the clip, hits and COUPLE included, inside RP-21's registered drive (5.8 against 6.2 dBFS RMS; a third gives 6.6).

| | Result |
|---|---|
| L1 | PASS |
| L2 | PASS, but for one case: **the sympathetic strings, half and half, FEEDBACK at the stop: 2.4 to 3.7 dB below R6 (limit 1.5). NOT MET.** There the strings and two loops go on by themselves and R6's grow louder after the station has stopped; L2 and L4 ask for opposite things and no saturation level meets both (a half still misses by 0.5). Not tuned; listed in the suite. EXCEPTION PROPOSED; listening row 2 |
| L3 | PASS: 0.11, 0.27 and 0.67 dB at most (before, after, half and half) |
| L4 | PASS: no growth in silence up to FEEDBACK 0.8; at the stop −8.5 dBFS RMS at most into the clip (R6 −4.2) |

**Sustained, or accumulating?** ([long runs](evidence/r8-long-runs.txt)) DISSOLVE's own loop decays at every FEEDBACK up to 0.99 and **goes on by itself at the stop** (alone: 15 of 18 settings; a cable into FEEDBACK gets there below the stop). With Rings, from 0.93 to 0.95 up one or two settings of 18 hold because Rings does.
At the stop it has a level of its own and may grow towards it from a quiet start for more than two minutes (8 to 10 dB in 20 s at most), bounded by its own saturation, −8.5 dBFS RMS at most into the clip at LEVEL 0.5, and ended by PANIC, a host's reset or FEEDBACK. That is R6's behaviour, kept. It is bounded: 10 minutes of hostile input per model and rate stay finite and under the ceiling (RP-10).
But it is *sensitive*: section 4, RP-21.

**DISSOLVE alone** has its R6 level again, on purpose (the assignment ranks the accepted experience over relative loudness): 8 to 16 dB over the resonator; on loud stations the clip takes 0.5 to 1.5 dB off at default COUPLE, up to 3.0 at COUPLE 1.0. OWNER: listening row 3.

**R7's targets on these levels**, for the record ([output](evidence/r8-r7-targets.txt)): 10 of 22 lines not met in the gates' configuration, 8 as played (before, after and half and half rise 12.5, 15.4 and 16.9 dB over off on sustained sounds at the stop, against 9, 9 and 12; alone is 7 to 16 dB over off on stations, against 4). Superseded by the owner's decision of 2026-12-01, not met.

## 3. Found on the way, and fixed

**A reset was not a new engine** (RP-09; since P0). STRIKE's back-off of the steady excitation survived `reset()`, PANIC and `prepare()`: hits from before dimmed the first moments after. A movement in DRIFT also began from the old knob. Found because a state check prepared an instance twice. Now after any of the three the engine's samples are a new engine's: 30 configurations, three ways, two rates, 0 differ (red first: all of them differed).

## 4. Gates

On `6f7fef9` (source) and `cf55dac` (tests; the suites of ctest and the headless checks again at `4ae5ec6`); evidence in `evidence/`. **Both suites were also run with the engine's defaults set to what is played** ([1048 + 575 checks, 0 failed](evidence/r8-suites-as-played.txt)): the pluck beside the broadcast and the stepped-over centre in both; half and half as the default place too in `wildband_tests` (`wildband_rings_tests` names DISSOLVE's place itself, so there a second run says nothing more). STRIKE response A throughout (section 6).

| Gate | Status | Result |
|---|---|---|
| RP-01, RP-18, RP-20 | PASS | ctest (pins, manifest); no product target or menu has the original resonator; macOS 12.0 in all four Mach-O headers |
| RP-02 | PASS | Bit for bit, 60 s, three models, now also with the pluck beside the broadcast: Rings is told nothing of it, only its input has it (deliberate fault caught) |
| RP-03 | As recorded | Resampler unchanged since R7; met in the accepted form |
| RP-04, RP-05, RP-07, RP-22 | PASS | All choices and kinds in the block and allocation runs |
| RP-06 | PASS | ThreadSanitizer 0 reports, also with plucks and damping; control reports 1 |
| RP-08 | PASS | Also as played |
| RP-09 | PASS | Below −90 dBFS and staying there for every place, model, mode, FEEDBACK up to 0.9, TONE 0.1 to 1.0 (at most 18 s at FEEDBACK 0.1, 21 at 0.55, 114 at 0.8, 288 at 0.9, the longest the modal model with TONE open); at the stop, where it holds, exact silence after a host's reset and after PANIC; with live input, section 3. [Figures](evidence/r8-rp09-rp10.txt) |
| RP-10 | PASS | Ten minutes per model and rate, 15 runs: peak 0.8900, 0 not finite, 0 faults; the end of a decay costs 0.94 to 1.04 of noise. No record of it at its registered length was found from before R8 |
| RP-11, RP-12, RP-15 | PASS | Order, IDs and defaults unchanged; migration above; each of the 60 combinations of model, place and modes is the engine's own samples in the plug-in, the new instance and both old states in the built AU and VST3 |
| RP-13 | PASS | As played, with both alternatives, and the LAB's centre: 60 checks |
| RP-14 | PASS | Unit suite, also as played |
| RP-16 | PASS | CoreAudio, MiniFuse 1, radio live and muted, the audition build ([evidence](evidence/coreaudio-rings-r8.md)). 96 kHz / 32: worst callback 5.7 % of the period with DISSOLVE off, **6.4 % half and half** (limit 12); **7.3 % with the model switched every second, two Rings engines and two DISSOLVEs** (limit 20). 48 kHz / 32: 6.6 % at most. 28 configurations, 0 late callbacks, 0 underruns, 0 faults, positive control detected. (Test programs of mine ran during its first minute, so at 44.1 kHz; its figures there are not higher for it) |
| RP-17 | See below | Every changed test accounted for |
| RP-19 | **EXCEPTION** (20 named settings, accepted in principle); **the crossing NOT MET** | Below; section 7 |
| RP-21 | **EXCEPTION** (two named historical cases, accepted on conditions); **one connected case at hold, open** | Below |
| Suites | PASS | `wildband_tests` 1048, `wildband_rings_tests` 575 (570 since section 7: the five lines of the crossing that are not met are listed, no longer counted as checks), state 14, settings 46, general (built AU and VST3, and again the very bundles in `auditions/p1r-r8/plugin`) 104, tuner 28, RECEIVE 38 + 52 (AU as built), ctest 6 of 6; 0 failed |
| DEPTH interaction | PASS (automatic) | [37 checks](evidence/r8-depth-and-selectors.txt) with real mouse events in the real window: cables, badge, strip, value box, three window sizes; and every entry of the new selectors and the LAB menu |

**RP-17.** Restated: the DISSOLVE level gate (R7's targets replaced by L1 to L4, by the owner's decision); RP-13's settings (what is played, its alternatives); as-played runs now play the pluck beside the broadcast. Retired with what they tested: FILL in RP-19's table, the position that moves, the LAB settings of R7. Added: production, likeNew, quiet, hostile, centreInMotion, dissolveLevels, `wildband_state_check`, the selectors. Nothing else changed.

### RP-19: what remains, and the proposed disposition

Selected configuration, STEP OVER, registered fixture and beyond ([figures](evidence/r8-modal-centre.txt)). Sympathetic strings and inharmonic string meet everything. Modal:

| Criterion | Result |
|---|---|
| No channel more than 24 dB below the other (625 settings) | **20 beyond: not met.** 16 at position 0.50: 13 at TONE 0 (all below −46 dBFS) and three at SHAPE 1.0, TONE 0.25 (26.7, 28.1, 30.1 dB; louder channel −25, −42, −32 dBFS). Four at TONE 0, positions 0.25 and 0.75: upstream's own, 24.5 and 26.8 dB, −54 dBFS and below |
| Between the grid's positions (0.40 to 0.60 by 0.0025) | TONE 0.5 and up: none, 13 dB at most. TONE 0.25: 45 of 405, 29.5 dB at most, with SHAPE high. TONE 0: 237 of 405 |
| Level step per 0.01, at rest | 4.7 dB (6): met |
| Mono; character | −0.62 dB (−6); unchanged: met |
| **Moving through the middle** (by hand 0.25 to 8 s, DRIFT as movement, a cable) | One side 24 dB down: TONE 0.5 and up at most 1.5 % of the time (upstream's centre: up to 9); TONE 0.25 up to 25 %; TONE 0 most of the time, as anywhere in that model. Largest change per 50 ms 5 to 16 dB (upstream's 7 to 23) |
| **Crossing the middle makes a tick** | The position jumps 0.08 within half a millisecond. Rings' own output, a 220 Hz tone: the steepest sample step rises by 0.061 to 0.079 (RP-08's limit is 0.03 there: **not met**). At the engine's output, as played, tones of 110 to 440 Hz ([figures](evidence/r8-crossing.txt)): **LEVEL 0.5: 0.022 (DISSOLVE off), 0.035 (before), 0.034 (after), 0.017 (half and half); LEVEL 1.0 four times that.** Upstream's movement: 0.003 to 0.008. It was in the R6 build too. **Correction:** this record first said "met at LEVEL 0.5"; that came from one tone with DISSOLVE off, and the check had been restated to that after failing on Rings' own output. It is back on Rings' own output and listed as not met. LEVEL is no remedy |

**Disposition, as narrowed by the preliminary review** (accepted in principle, for these settings only; the measurements above stand, the criterion is unchanged for every other model, setting, configuration and later change):

| Modal, STEP OVER, registered fixture: structure / brightness / damping / position | Balance, dB | Louder channel, dBFS |
|---|---|---|
| 0.25 / 0.00 / 0.75 and 1.00 / 0.50 | 26.1, 26.6 | −47.9, −46.8 |
| 0.50 / 0.00 / 0.75 and 1.00 / 0.50 | 29.5, 29.1 | −47.9, −46.6 |
| 0.75 / 0.00 / 0.25, 0.50, 0.75 and 1.00 / 0.50 | 25.7, 34.4, 39.4, 36.5 | −62.8, −53.9, −48.0, −47.0 |
| 1.00 / 0.00 / 0.00, 0.25, 0.50, 0.75 and 1.00 / 0.50 | 38.9, 44.3, 52.3, 52.2, 45.3 | −68.7, −63.2, −53.9, −48.0, −47.0 |
| 1.00 / 0.25 / 0.25, 0.50 and 0.75 / 0.50 | 28.1, 30.1, 26.7 | −41.5, −31.7, −24.9 |
| 1.00 / 0.00 / 0.25 / 0.25 and 0.75 (upstream's own) | 24.5, 24.5 | −63.3, −63.3 |
| 1.00 / 0.00 / 0.50 / 0.25 and 0.75 (upstream's own) | 26.8, 26.8 | −54.0, −54.0 |

Twenty, by name. The denser positions and the moving position are measurements, not gates; nothing is claimed for them beyond the figures. (The first version of this disposition spoke of "TONE at 0.25 and below" as a property: too wide, withdrawn.) The tick is not part of this exception: section 7.

### RP-21: a correction, what remains, and the proposed disposition

**Correction.** R7's records say the failing line has "2 near-silent cases". It has two cases, **only one of which is near-silent** ([by name](evidence/r8-rp21-cases.txt)). Both are the same setting (modal, structure 0.5975, brightness 0.9231, damping 0.9640, **position 0.4966**, pink noise, right channel, DISSOLVE alone, 44.1 kHz, default drive): note 72, reference −61.2 dBFS, product −146.6 dBFS (limit −150); and note 60, reference −50.2 dBFS, product −137.4 dBFS, so **−87.1 dB against −90**. The owner's assignment took "two near-silent" from that record.

| | Result ([all lines](evidence/rp21-gate-r8.txt)) |
|---|---|
| As registered (36 lines) | 35 pass; the line above fails with those two, as since R7 |
| The loop as it now is after the resonator, centre as upstream | the same two |
| **The same, centre stepped over as played** | **All pass, −107.3 dB or better: the two cases do not exist in what is played** |
| Connected as played, COUPLE 0 (20 lines) | All pass, −94.0 or better |
| Drive with hits, COUPLE and cables (written down first) | **+5.8 dBFS RMS with Rings in the path** (12 600 settings over 4 s, and 2520 of half and half with the model switched every second while it rings; over 120 s +5.6 at most, after the resonator 2.1 and still creeping up); registered +6.2. DISSOLVE alone +11.7, where Rings rests |
| The isolated clip at +5.8 and even at +11.7 | All pass: −86.9 and −83.5 at worst |
| Connected as played with hits, COUPLE and every radio control (20 lines) | 19 pass. **One fails: half and half, 44.1 kHz, LEVEL 1.0, FEEDBACK at the stop with a cable in it: −78.1 against −80, 1 of 1920 cases** (modal, note 78, sweep) |

**What is known about that one** ([figures](evidence/r8-rp21-cases.txt)). It needs the pluck, the PITCH cable (which moves DISSOLVE's time) and FEEDBACK at the stop. The difference the converter makes at Rings' output is −107 dB; the loop turns it into −78. The two other converters of the investigation give −78.4 and −78.3. A change of one float step on Rings' output (−141 dB), which is no conversion, gives −77 to −82 there: **the loop is sensitive to any perturbation.**
**What that does not show:** that conversion contributes nothing. The perturbation is of another kind and the loop's response is not linear in it; the figures say that the loop amplifies, not how much of −78 is the converter's. (An earlier version of this record concluded "not attributable to conversion": more than the evidence says, withdrawn.)
Exploratory, 2688 further settings at 44.1 kHz (7 other notes, 32 settings, 4 signals; not the registered set): 4 of 5376 cases above −80, all modal with the sweep, **−68.3 at worst** (note 79). With R6's loop and Rings' own pluck, as auditioned at R6: 57 of 7296 and −54.

**Dispositions** (thresholds unchanged; everywhere else a failing case is a failure):
1. *The two named cases of the registered set* (DISSOLVE fed by Rings with the centre as upstream, 44.1 kHz, default drive): accepted by the preliminary review as exceptions of that historical configuration, **provided it is not exposed in production and the played configuration passes there.** It passes: all lines with the centre stepped over, −107.3 dB or better. Exposure: the AU and VST3 have no way to it. The standalone's LAB has two comparisons that come near it (the centre as upstream *while moving*; the loop as at R6), never saved: **they leave the product with the final candidate**, and the gate's centre-as-upstream lines stay as the historical record.
2. *The connected configuration at hold* (FEEDBACK at the stop with a cable in it, half and half, 44.1 kHz, LEVEL 1.0): **potentially acceptable as a narrow exception for intentional regeneration; not accepted yet.** What it would cover: that one registered case, and the exploratory ones are on record beside it (−68.3). What it would not: FEEDBACK below the stop, the default patch, any other rate, or DISSOLVE elsewhere, where all pass.

### Output stage: saturation and aliasing, apart from conversion

[Measured](evidence/r8-output-stage.txt) on a station at −10 dBFS RMS, MIX fully wet, as played. The clip's intrinsic aliasing into the audible band, worst: LEVEL 0.5 −58 / −55 / −124 dB at 44.1 / 48 / 96 kHz; 0.75 −45 / −43 / −106; 1.0 −37 / −36 / −87; in nine of ten cases −74 or better at LEVEL 0.5. (Worst at 48 kHz now with half and half and the model switched while FEEDBACK is at the stop: R6's regeneration is back.) Twice oversampling would give −85 dB or better. Deferred to P2's mixer and output stage by decision; no qualification blocker asks for it here.

## 5. Outstanding, with its procedure

Nothing here was done, and none of it is implied by what was:

| What | Needs | Procedure |
|---|---|---|
| Installed AU and VST3, `auval`, RX-21, installed identity | **The owner's authorization to install**; hosts quit; rollback `auditions/w3-final/plugin` verified identical to what is installed today | [Host procedure](LOGIC-OWNER-CHECKLIST.md), part A, exact commands |
| Logic Pro: automation (MODEL, ramps and steps), state, migration from a W3 project, host reset on stop, CPU | The owner | part B |
| Latency compensation in a host | The owner | part C |
| A VST3 host | The owner | part D |
| DEPTH by the owner's hand and ear; its musical audition | The owner | [DEPTH record](../p0/DEPTH-INTERACTION.md) |
| The focused comparison | The owner, 15 minutes | [Sheet](R8-LISTENING.md) |
| macOS 12 to 15 in execution; signing, notarization; physical checks | Later phases | roadmap |

## 6. For the review

1. DISSOLVE's one unmet case (L2) and the level of DISSOLVE alone (rows 2 and 3 of the sheet).
2. Whether a new instrument opens half and half (as here, from "preferred provisional normalled configuration") or with DISSOLVE off; older sessions are off either way.
3. The tick (row 4; section 7). 4. RP-21's connected case at hold. 5. Authorization for part A.

6. **Which STRIKE response.** No response was ever accepted (P0); A (Held) is the default, and it is what the plug-ins play and every gate here measured. The owner's own standalone profile is set to **C (Organic)**, so the auditions were heard with C. It is still a LAB choice of the standalone, not offered in the plug-ins. If C is meant, the plug-ins do not play what was heard; nothing was changed.

Also: the check of the crossing was restated after it failed, and has been put back (section 4, RP-19). The level criteria are mine, chosen after the pilot and before the code. The RP-21 gate's own description of "near-silent" stands; only R7's sentence about it was wrong. The first attempt to commit was made from a script and refused by the coordination check (rightly). `wildband_depth_check` took the screen for a minute; the app in the background cannot open menus, so the selectors were operated by that check's mouse, not by a person.

**P2 stays as recorded:** the four-channel Field Kit-inspired patchable mixer is **essential P2 functionality** (roadmap v1.4 and [FIELD-KIT](../FIELD-KIT-INSPIRED-UTILITIES.md), on draft PR #32, checked there on 2026-12-01); ROOM, Korupt, LOOP, EARSHOT, FIELD NOISE, MOTION, ATMOSPHERE, DRIFT (the Tapestry generator) and TOUCH as decided there. Nothing of them is changed here, issue #2 is untouched. The roadmap there does not yet carry the R7 decisions (oversampling with P2's mixer and output stage, the selected behaviours): they are in [the owner's results](OWNER-R7-AUDITION.md). After P1-R's acceptance, ROOM.

## 7. Preliminary technical review (2026-12-01)

Of PR #38 at `6f0af96`; paraphrased. **The convergence is accepted in principle; stopped pending the owner's listening.**

| Subject | Review |
|---|---|
| RP-16 for the tested configuration, hostile input, state migration, the reset and PANIC correction, the automatic DEPTH interaction | Accepted as reported |
| New instrument: modal, half and half; older plug-in sessions with DISSOLVE off | Recommended default, pending the owner |
| STRIKE response A, B, C | Open until the listening. **The one selected must then be available, saved and qualified the same in all three formats** (today B and C are the standalone's LAB only) |
| RP-19 | Balance: narrow, named exceptions accepted in principle, as section 4 now has them. The tick: a short, smooth transition to be investigated if needed; lowering LEVEL resolves nothing |
| RP-21 | Section 4: the two named cases accepted on their conditions; the connected case at hold open |
| L2's case, the level of DISSOLVE alone | The owner's listening |
| Saturation; oversampling | As it is; P2 |
| Host procedure | To be tied to the exact final candidate, with rollback verified first, and to measure what a host really does |

**Done since, without touching the product:**

- **The host procedure** ([LOGIC-OWNER-CHECKLIST.md](LOGIC-OWNER-CHECKLIST.md)): plug-ins, test programs, fixtures and scripts now come from one folder, made from one clean commit with its digests (`tools/make_candidate.sh`, which refuses anything else), and every command runs inside it. Rollback: checked read-only (82 of 82 digests, signatures valid, identical to what is installed), and first again on the day. Latency: both tracks measured against where they were written, three compensation settings and a repeat, only differences read (`tools/latency_onsets.py`, self-tested on bounces where the click moved, the plug-in moved, both, and neither).
- **A smooth crossing for STEP OVER, measured in a scratch copy** ([figures and the variant](evidence/r8-crossing.txt)): gliding from one edge of the hole to the other in **5 ms** instead of jumping.

| | Jump (as built) | 2 ms | **5 ms** | 10 ms | 20 ms | As upstream |
|---|---|---|---|---|---|---|
| Step over elsewhere, LEVEL 1.0, worst place | 0.141 | 0.040 | **0.024** | 0.024 | 0.024 | 0.032 |
| The same at LEVEL 0.5 | 0.035 | 0.011 | **0.006** | 0.006 | 0.006 | 0.008 |
| Deepest dip of a side while crossing, over its surroundings | 10.6 dB | 10.6 | **10.6** | 12.3 | 24.9 | 77 |

  At 5 ms it is at or below upstream's own movement at every place and LEVEL, under 0.03 also at LEVEL 1.0, and no side dips deeper than with the jump. At rest, and everywhere outside the hole, it is sample-identical. All of `wildband_rings_tests` passes on the variant (575), and the crossing meets 0.03 on Rings' own output (0.0013 at most). **Recommended if the tick is to go, and it should: the jump is over the limit at LEVEL 0.5 too. Not applied:** it waits for the listening, like everything else.

**After the listening**, in this order: only the concrete blockers it leaves (the crossing, STRIKE's response in all formats, the levels of rows 2 and 3, the LAB's removal from the candidate); the suites and RP-16 and RP-21 again for what changed; `tools/make_candidate.sh`; then authorization for part A.

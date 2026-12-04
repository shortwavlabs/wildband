# WILDBAND — P1-R R7: levels, STRIKE, FEEDBACK, DRIFT, the modal centre, the output stage: for the owner's ears

Branch `p1/r7-ranges`, on `p1/r7a-resampler` (RP-21, its own PR). [Plan](RINGS-PRODUCTION-PLAN.md) section 12; assignment: [R6's results](OWNER-R6-AUDITION.md). The listening sheet is [R7-LISTENING.md](R7-LISTENING.md).
**Listened to by the owner, 2026-12-01: accepted selectively** ([results](OWNER-R7-AUDITION.md)); what became of it: [R8](RINGS-R8.md). One statement below was wrong: RP-21's two failing cases are not both near-silent ([correction](RP-21-INVESTIGATION.md)).
**Not decided here:** what FEEDBACK and DRIFT mean, which pluck STRIKE keeps, the modal centre (RP-19), DISSOLVE's routing. R7 stops at the owner's listening.

What a new instrument opens with: the modal model, DISSOLVE off, Rings' own pluck and the stepped-over centre (R6's preferences), R7's DISSOLVE levels. Everything else is a LAB choice, standalone only, no parameter and no state.
**The plugin has no LAB, so it too plays Rings' own pluck and the stepped-over centre:** a session saved with it sounds darker than on `main` (section 3 says by how much). Nothing is installed; whether that stays is the owner's call.
Every R6 sound is still there to compare: with the LAB at R6's settings the engine is identical, sample for sample, to `0f2633a` (R6 plus the approved resampler change): 120 of 120 cases (five places, three models with switches, three centres, nothing or Rings' own pluck, 44.1, 48, 96 kHz). That is a scratch comparison of the two source trees at `a8aab7f`, not a test in the suite ([output](evidence/r7-parity.txt)).
A saved LAB choice of the old noise burst (`labStrum` 2) now means the pluck beside the broadcast; only R6's audition profile could hold one.

**Two configurations.** Gates are run as registered: nothing plucks, the centre as upstream. "As played" is what the instrument opens with. Rings' own pluck keeps upstream's internal exciter on, which changes how the broadcast excites (section 3), so what matters to the ear is measured in both. **"As played" has the exciter on but, but for the programme lines, COUPLE at 0: no hit plucks in it.** DISSOLVE's gates (RP-05, RP-09, RP-14 and the rest) now run with R7's levels, the engine's default; only RP-21 also pins R6's, which otherwise the comparison above covers.

## 1. Gain staging and DISSOLVE's regeneration

**Found.** DISSOLVE's loop saturates at an amplitude of 1. A broadcast reaches it 15 to 20 dB below that, Rings' halved output 25 dB below, so a sustained sound had all that room to build up in, and the two halves of "half and half" multiplied (and were raised by their trim).
Over 108 corners (white noise and a steady tone, three models, TONE, PITCH, SHAPE) at FEEDBACK 1.0: before +12.5 dB over off, after +17.1, half and half **+22.3**, up to −5.2 dBFS RMS into the clip at LEVEL 0.5. (R6's record says 13 and 15 dB: it looked at fewer corners. The higher figure replaces it.)
On ordinary stations the rise was never more than 6 dB, at the stop. DISSOLVE *instead* of the resonator was 7 to 16 dB louder than the resonator on programme, with 19 % of samples beyond half the ceiling.

**Changed** (`Engine::kTrim`, `kKneeIn`, `kKneeAfter`, `kRegenAfter`, `kRegenLevel`, `Dissolve::Params::knee`). No limiter, compressor or filter; FEEDBACK still reaches the same regeneration at DISSOLVE's input (0.95). The targets are exactly met in one place: half and half at 12.0 against 12.

- The loop saturates from the level of what it is given: at a half before the resonator, at a quarter after it. It saturates earlier and more audibly at high FEEDBACK. That is the intended saturation, moved to where the signal is.
- After the resonator, which rings by itself, 85 % of the regeneration.
- The wet level falls with regeneration by (1 − r²)^0.2: 0.55 dB at the default FEEDBACK, 4 dB at the stop. A loop raises sustained sound by (1 − r²)^−0.5; about 40 % of that is taken back, so that FEEDBACK lengthens more than it loudens. Not for DISSOLVE alone, whose own saturation holds it.
- Trims: instead 1.39 → 0.33, half and half 1.58 → 1.5.

Targets set after those pilot measurements and before the change ([before](evidence/r7-levels-before.txt): 11 of 22 fail; [after](evidence/r7-levels.txt): all pass in the gates' configuration; [both levels, both configurations](evidence/r7-levels-r6-and-r7.txt)). They are engineering targets of this phase, for review:

| | Target | R6 | R7 |
|---|---|---|---|
| Sustained, FEEDBACK 1.0: before / after / half and half over off | 9 / 9 / 12 dB | 12.5 / 17.1 / 22.3 | 8.3 / 8.1 / 12.0 |
| the same, loudest into the clip at LEVEL 0.5 | within 8 dB of the loudest off (−22.1) | −15.5 / −7.3 / −5.2 dBFS | −19.7 / −17.7 / −14.3 |
| Sustained, FEEDBACK 0.55 | 7 dB | 6.0 / 7.9 / 8.4 | 5.3 / 6.4 / 6.5 |
| Programme (four stations, three models, FEEDBACK 0.3 to 1.0), any place | −6 to +4 dB of off; 0.1 % beyond half the ceiling | instead +7 to +16.4, half and half to +6.4; 19.6 % | −5.5 to +3.9; 0 % |

That table is in the gates' configuration. **As played, with the same targets:**

| | Target | R6's levels | R7's |
|---|---|---|---|
| Sustained, FEEDBACK 1.0: before / after / half and half over off, anywhere | 9 / 9 / 12 dB | 18.7 / 21.8 / **33.3** | **14.2 / 8.2 / 17.6: before and half and half NOT MET** |
| the same with TONE at 0.4 and above | | 8.8 / 21.8 / 20.1 | 5.1 / 4.8 / 6.2 |
| the same, loudest into the clip | within 8 dB of the loudest off (−22.0) | −15.5 / −8.8 / −5.3 dBFS | −19.7 / −20.1 / −14.3: met |
| Sustained, FEEDBACK 0.55 | 7 dB | 10.8 / 7.9 / 8.2 | **10.3** / 6.4 / 6.5: **before NOT MET** |
| Programme, any place | −6 to +4; 0.1 % | not measured | −5.9 to +3.6; 0 %: met |

The misses are at TONE 0.1 (and one at TONE 1.0: 8.9, a steady tone into the sympathetic strings at a low note), where Rings' own pluck leaves the resonator alone at −33 to −73 dBFS and DISSOLVE's low-passed loop gathers lows that its filter lets through.
They are listed, not tuned away: the level into the clip is within its target, and a dark drone that grows with FEEDBACK may be what is wanted. In the suite the rise is judged in the gates' configuration and listed as played.

**Where it stands:** half and half at FEEDBACK 1.0 with a sustained sound, TONE at 0.1 and high notes is still 12 dB above DISSOLVE off (17.6 as played, where R6's levels give 33.3), in corners where off is −28 to −37 dBFS. The documented 15 (in truth 22, as played 33) dB build-up is brought down by 10 to 16 dB and the level into the clip is within its target; it is not gone. Whether what is left is right, the ear decides (listening 1).
An exact "no louder than off" needs either the full (1 − r²)^0.5 compensation, which makes ordinary stations 6 to 10 dB quieter at the stop, or a limiter. Neither is proposed.

**Combined levels in model-tail transitions.** Two engines sum: a switch every second adds 1 to 3 dB to the median into the clip and nothing to the loudest (−17.4 against −16.2 dBFS at LEVEL 0.5, [evidence](evidence/r7-output-stage.txt)). Maximum reachable drive (LEVEL 1.0, hardest of 405 settings, gates' configuration): **−4.1 dBFS RMS, −3.6 with a switch while ringing; with R6's levels +5.6 and +6.2.** Where DISSOLVE is off it is −8.8, unchanged.

## 2. The output stage: is oversampling justified?

A station at −10 dBFS RMS, MIX fully wet, 288 settings per rate; the clip's own aliasing into 20 Hz to 19.5 kHz, relative to its output ([evidence](evidence/r7-output-stage.txt)). This is the clip's intrinsic nonlinearity, not conversion (RP-21).

| LEVEL | Beyond half the ceiling, worst | 44.1 kHz: median / 1 in 10 / worst | 48 kHz | 96 kHz |
|---|---|---|---|---|
| 0.5 (default) | 0 % | −128 / −81 / −59 dB | −140 / −86 / −66 | −149 / −146 / −124 |
| 0.75 | 15 % | −116 / −67 / −45 | −131 / −72 / −52 | −149 / −145 / −109 |
| 1.0 | 77 % | −106 / −57 / −37 | −124 / −62 / −43 | −149 / −137 / −90 |

(the worst of each is the modal model, TONE 1.0, high notes, with or without a switch). That is in the gates' configuration; as played the worst figures at LEVEL 1.0 are −36 / −41 / −86 dB (at 0.75: −45 / −50 / −105, at 0.5: −58 / −64 / −124), and the medians lower still. Twice oversampling brings every one of them to −85 dB or better.

**Recommendation: not now.** At the default LEVEL nothing reaches the clip's curve after section 1, and at 96 kHz nothing aliases. What is left is a modal sound with TONE open, at 44.1 or 48 kHz, on a loud station, above LEVEL 0.75, where the clip is also plainly audible as saturation.
Oversampling by two is enough if it is wanted: two channels, up and down, about 20 to 30 samples more latency for everything, and every sample-identity gate re-run. P2's mixer will move the output stage, so the place to add it is there, once. If the owner hears it now (listening 6), it can be done in R7's remainder.

## 3. STRIKE

**Rings' own pluck stays**, as preferred, exactly upstream's (RP-02 extended: 60 s with a hit every 0.37 s, three models, 0 samples differ from `rings::Part`). What was found while refining it:

- **It has one strength.** Upstream's pluck is fixed; COUPLE and DEPTH only switched it on and off (a depth of 0.3 never plucked at all). Darkening it for half a millisecond, the one handle upstream offers, changes its level by less than 1 dB in half the cases and not in order: rejected.
- **Its flag changes the broadcast.** Already said in R6's sheet ("it changes the sound even without hits"), now measured ([figures](evidence/r7-pluck-and-broadcast.txt), three notes, a scratch program): at TONE 0.6 the broadcast is as loud (within about 1 dB; −5.3 at low notes in the modal model) but 1 to 16 dB darker; at TONE 0.2 it is 1 to 22 dB quieter; at TONE 1.0 equal in level, 0 to 11 dB darker. In the sympathetic model the broadcast then drives the first string and the others answer.

**The alternative (LAB "the same pluck beside the broadcast"):** upstream's own `Plucker`, or in the modal model its filtered pulse, into the external input, so that the broadcast sounds as it does without hits, sample for sample. As strong as the hit's peak in its first 4 ms, times DEPTH, times COUPLE: each step of 0.1, 0.25, 0.5, 1.0 is at least 3.1 dB louder in the modal model, 5.2 in the string, 3.6 in the sympathetic one.
At full strength within 0.2 dB (modal, 18 settings; 4.2 over the wider set) and 2.8 dB (string; 4.7) of upstream's own. **In the sympathetic model it is another sound:** all strings are struck, upstream's own strikes the first; 0 to 16 dB softer, kept below Rings' limiter (at upstream's level all of it hit the limiter, and a harder hit was no louder). Listed, not tuned away.
With COUPLE 0, DEPTH 0, a negative DEPTH (which ducks, as before) or a source that reads zero, nothing plucks; a start, a switch or a tail is never plucked; reset in mid-pluck leaves silence. The LAB's noise burst, not preferred, is gone.

Its thresholds (0.35 up, 0.2 to re-arm, 80 ms) are still first guesses. STRIKE's meaning, and Wyrd's activation and excitation, stay with their own study.

## 4. FEEDBACK

Seconds to −60 dB of what a burst leaves ringing (three times the time to −20), note 48, the rest of the panel at its defaults ([evidence](evidence/r7-feedback-drift.txt), notes 36 and 72 there):

| FEEDBACK | 0.10 | 0.25 | 0.40 | 0.55 | 0.70 | 0.85 | 1.00 |
|---|---|---|---|---|---|---|---|
| modal | 0.12 | 0.24 | 0.90 | 3.5 | 13.7 | 49 | hold |
| string | 0.72 | 1.0 | 2.0 | 3.5 | 5.0 | 6.7 | hold |
| sympathetic | 7.4 | 8.3 | 9.0 | 10.1 | 10.3 | 11.7 | hold |
| sympathetic, damped (LAB) | 0.24 | 0.54 | 1.3 | 3.4 | 9.2 | 11.7 | hold |
| *as played:* modal | 0.12 | 0.24 | 0.84 | 2.6 | 8.0 | 32 | hold |
| *as played:* string | 0.72 | 1.0 | 2.0 | 3.4 | 4.6 | 5.7 | hold |
| *as played:* sympathetic | 13 | 10 | 12 | 14 | 18 | 25 | hold |
| *as played:* sympathetic, damped (LAB) | 0.24 | 0.60 | 1.6 | 4.6 | 16.4 | 25 | hold |

In the modal model FEEDBACK is a decay from a click to a minute, in the string from 0.7 to 7 s, and both hold at the stop, musical and left alone. (At notes 36 and 48 the modal model's stop is 40 to 135 s, not endless; at 72, and the two others at every note, it holds.) **In the sympathetic strings it does almost nothing until hold:** upstream pulls seven of eight strings' damping to 0.95.
The LAB alternative ("it damps them") follows the energy of what excites the strings twice, as it dies away by itself and as the modal model would, and takes the difference off the output: nothing inside Rings changes. As played the strings ring up to 25 s by themselves, not the 10 the follower supposes, so at FEEDBACK 0.7 they are damped to 16 s instead of 9 (a factor of 1.8; the target was 1.6: NOT MET there, listed). A steady broadcast keeps its level (−0.1 dB); after a passage 10 dB louder the next one is 5 dB lower for a second and back within three (its ring is damped, and it with it: the price of doing this at the output). Hits are heard as ever.
FEEDBACK also is DISSOLVE's regeneration, with the levels of section 1. A cable into FEEDBACK at the stop has no room upwards: unchanged, as in the contract (DEPTH −100 % pulls it out of hold).

An "equal decay in every model" law was measured and rejected: the string rings at most 7 s short of hold, so a common law leaves a third of its knob dead.

## 5. DRIFT

With Rings, DRIFT is position: a place, static; the older instrument's drift (and the DEPTH contract's "up to four times faster") had no counterpart. Three readings in the LAB: **a position** (as at R6), **a movement around a fixed position** (the knob: how wide, up to ±0.28, and how fast), **a position that moves a little** (±0.12). In the last two a cable makes it move up to 4 times faster, or slower when negative. Sine on sine (0.13 and 0.083 Hz at the knob's 0.32), no steps (2·10⁻⁴ per 16 samples). DISSOLVE's spray is as before.

## 6. The modal centre

STEP OVER, as preferred, is what it opens with. **Both treatments without another control** (LAB "as upstream while it moves, stepped over where it rests"): position is upstream's, sample for sample, while it moves (faster than 0.02 a second, by hand, cable or DRIFT); where it has rested in the hole (0.44 to 0.56) for 150 ms it glides to the nearer edge in about 100 ms, and back when it moves.
RP-19's registered fixture (a resting position; [evidence](evidence/r7-modal-centre.txt)):

| Modal | Settings beyond 24 dB (625) | Level step per 0.01, at rest (6) | Mono | Character |
|---|---|---|---|---|
| As upstream | 129 | 59.4 | −0.62 | reference |
| Stepped over (0.04) | 20 | 4.7 | −0.62 | unchanged |
| Filled | 4 | 12.9 | −0.62 | unchanged |
| Stepped over at rest (0.06) | **16, all at TONE 0 and below −46 dBFS** | 2.5 | −0.62 | unchanged |

**RP-19 is still not met and stays open.** Twelve of the sixteen are at 0.5, where at TONE 0 one output stays weak far from the centre (at 0.1 away still 18 of 250 settings beyond 24 dB); four are upstream's own, away from the centre. The step figure is for resting positions: *moving* through the centre is upstream's, with upstream's silence in it, on purpose.
The registered grid's positions never fall inside a hole but at 0.5; between them, positions 0.40 to 0.60 in steps of 0.0025 (405 per TONE: 5 structures, damping 0.6), beyond 24 dB:

| TONE | 0 | 0.25 | 0.5 | 0.75 | 1.0 | Largest change of a channel per 0.0025, TONE 0.25 and up |
|---|---|---|---|---|---|---|
| As upstream | 263 | 89 | 35 | 21 | 17 | 40.0 dB |
| Stepped over | 237 | 45 (worst 29.5 dB) | 0 | 0 | 0 | 2.0 |
| Filled | 156 | 18 (worst 30.2) | 0 | 0 | 0 | 5.6 |
| Stepped over at rest | 237 | **0** (worst 23.0) | 0 | 0 | 0 | 0.9 |

Above TONE 0 the hole is gone at rest with the wider step; at TONE 0 only the lowest partial sounds and the model is one-sided over most of that range whatever is done. Making it symmetrical there would be imposing symmetry.

**A live cable counts as movement.** Position is DRIFT plus its cable, and the default patch (and the owner's) has the radio's level in DRIFT at +100 %. [Through the engine](evidence/r7-centre-through-the-engine.txt), DRIFT at 0.5: at COUPLE 0.24 and above the cable holds position at 0.58 and more, outside the hole altogether; at 0.1 it may rest inside and be stepped over, or keep moving and not; at 0 it rests. At most one change in 19 s: it does not flicker.
With "a position that moves" (section 5) it is inside the hole about 35 % of the time and always moving, so as upstream, right output missing there. So the new choice can be heard only with the cable out of DRIFT, or COUPLE at 0.

## 7. Gates

All on `a8aab7f`, the commit of the audition build, clean, unless said otherwise. `b1a9bbd` after it changes tests only.

| Gate | Result |
|---|---|
| **RP-16** (CoreAudio, MiniFuse 1, radio live and muted, the audition build; [evidence](evidence/coreaudio-rings-r7.md)) | **Met.** 96 kHz / 32: worst callback 5.5 % of the period with DISSOLVE off, **6.3 % half and half** (limit 12); **7.3 % with the model switched every second, two Rings engines and two DISSOLVEs** (limit 20). 28 configurations, 0 late callbacks, 0 underruns, positive control detected. Other models and half and half at 48 kHz: 5.1 % at most |
| **RP-21** ([evidence](evidence/rp21-gate-r7.txt)) | Registered configuration, drives and cases unchanged: 35 of 36 lines pass, **the recorded failure is still there** (DISSOLVE alone, 44.1 kHz, default drive, 2 near-silent cases of 6144 at the modal centre). Added: DISSOLVE with R7's levels alone (the same 2 cases, −88.6 dB), and connected as played, off and half and half, 20 lines, all pass. **Not met to the letter, as before; not closed by the stepped-over centre.** Maximum drive measured with COUPLE at 0 |
| **RP-13** ([evidence](evidence/r7-destinations.txt)) | Every destination, three models, in the gates' configuration, as played and in R7's alternatives (DRIFT as movement too): depth 0, COUPLE 0 and a silent source neutral, depths in order, no click. 60 checks |
| RP-08 | Again as played (Rings' own pluck on, stepped over): all pass |
| RP-02 | Extended to Rings' own pluck: 0 samples differ from `rings::Part` |
| RP-14 | Unit suite, with staging, pluck, decay and drift in the hostile runs: pass |
| RP-15 | The plugin's samples against the engine as it is played: pass, AU and VST3, three rates |
| RP-19 | **Open** (section 6) |
| Suites | `wildband_tests` 1048; `wildband_rings_tests` 512 on `a8aab7f`, 553 on `b1a9bbd`; ctest 5 of 5; tuner 28; general 96; settings 27; RECEIVE 38 + 52: 0 failed |
| Deliberate faults | 11 tried: 10 caught (one only after a test was added for it: the hit's peak); the eleventh changes nothing (a negative DEPTH already plucks nothing) |
| Installed AU and VST3 | Untouched, not checked here. `auval` not run |

## For review

- The gain-staging targets (section 1), the 6 dB kinship of the pluck and the factor of 1.6 of the damped strings are mine, set before the change they judge. The first pluck criterion was set for all three models; in the sympathetic one it cannot hold (section 3), so there it is listed instead of judged. Nothing registered was changed.
- **Targets missed as played:** the rise of *before* and *half and half* with TONE at 0.1 (section 1), and the damped strings at FEEDBACK 0.7 (section 4). They were found when the Advisor asked for the as-played configuration; the first results here were all in the gates' own.
- RP-15's check failed after the instrument's defaults changed: its reference played the engine's defaults, not the instrument's. The reference was corrected (one source for those values); it still compares every sample.
- The LAB's menu as rewritten has not been operated by hand; what it stores and loads is checked.
- The LAB's menu and settings and the CoreAudio sweep's new columns were written without a failing test first (the settings check covers the choices now).
- RP-21's maximum reachable drive was measured with COUPLE at 0 and without plucks; what hits add to it is not measured.
- The first version of all of this was written before its tests. It was set aside as a patch at the Advisor's review and redone one feature at a time, each test seen failing first; three parts did not survive that (the pluck's velocity as brightness, a common decay law, a hole width that followed SHAPE).
- The modal centre's step-over of R6 is untouched; the new width (0.06) is only in the new alternative.
- Not done here: RP-09's level after decay with FEEDBACK at hold; real-host automation and latency compensation; installed AU and `auval`; the DEPTH window; hosts' use of `reset()` (R8).

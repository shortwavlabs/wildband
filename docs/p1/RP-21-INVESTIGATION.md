# WILDBAND — RP-21: what the converters' alias and images become downstream

**Status:** investigation asked for by the R4 to R6 review (2026-11-30). **Reviewed at `20030c7`: thresholds accepted and frozen, resampler configuration approved for implementation after the owner's R6 listening** ("Decided", at the end). Nothing in the product has changed, and the R6 audition build is as it was. Evidence:
[current](evidence/rp21-current.txt), [candidates](evidence/rp21-candidates.txt); `wildband_rings_tests --rp21` regenerates them.

## A correction first

R3's record said that the alternative to restating RP-03 was a longer filter: 3.2 ms at 44.1 kHz, past the accepted 2.5 ms. **That was incomplete, and the review decided on it.** The stop band can instead be brought down to the edge by moving the filter's centre, with the
same length, the same latency and the same bit-for-bit 48 kHz. The price is response at the very top, only away from 48 kHz. I did not look for it then.

## What was measured

Three models, notes C3 and C6, 180 settings each, white noise and tuner static, **both outputs** (a first pass looked at the left one and missed the reviewed figure, which is in the right), at 44.1 kHz (alias of Rings' output), 88.2, 96 and 192 kHz (its images). The product is the difference, 20 Hz to 19.5 kHz,
between the output clip's `tanh` fed with Rings as converted and fed with the same sound without alias or image, relative to the sound in that band.

**What reaches that clip in the real engine** (it was not known when −3 dBFS RMS was measured for R3; `--rp21` measures it): Rings' own limiter holds it. At LEVEL's default (0.5), −25 to −33 dBFS RMS. At LEVEL's stop with DISSOLVE nowhere, −8.8 at most over 81 settings and three sources. With DISSOLVE instead of
the resonator −6.8, before −4.5, after +2.0, half and half +5.6, these last two at FEEDBACK 1.0 where they build up ([R6](RINGS-R6.md)). So **the reviewed −70.3 dB belongs to a drive that LEVEL alone does not reach; DISSOLVE after the resonator does.**

| Drive into the clip, RMS | 44.1 kHz, worst | 88.2 / 96 / 192 kHz, worst | Above −80 dB |
|---|---|---|---|
| −25: LEVEL's default | −109.7 | **−104.0** | none |
| −8.8: LEVEL at its stop, DISSOLVE nowhere | −81.2 | **−75.2** | 12 of 8640, all modal, 88.2 kHz and up |
| +5.6: the most the engine reaches (its level; Rings straight into the clip, not through DISSOLVE) | −66.6 | −64.2 | |
| −3: the reviewed case | −73.7 | −69.2 (−70.3 for that setting at 96 kHz) | |

So at ordinary settings there is nothing to hear; with everything up and bright there is something, in few settings. It is not hidden there by the clip's own work in every case.

**The clip's own aliasing** (against the same clip 8 times oversampled) is a different thing and, when driven, larger: worst −24.6 dB at 44.1 kHz and −52 at 96 kHz at −8.8 dBFS, −11 and −21 at +5.6; on average much lower. It does not excuse the product. Whether the output stage deserves oversampling is its own question, for the
output stage, not for the converters.

## Criterion as proposed (accepted, see "Decided")

For every nonlinear or time-varying processor that Rings feeds, at each agreed rate, over the set above, both outputs, 20 Hz to 19.5 kHz, against the same processor fed with the same sound without alias and image, relative to its own output in that band:

- at LEVEL's default (or the processor's default drive): at most **−90 dB**;
- at any drive the engine can reach, measured and registered for that processor beforehand: at most **−80 dB**.

The figures were chosen **knowing the results and the candidates below**; −80 is RP-03's. As it is, the output clip meets the first (−104.0) and not the second (−75.2 at LEVEL's stop, −64.2 at the most). DISSOLVE gave −97.7 at worst in R6 (−9 dBFS RMS, cloud, regeneration 0.8), on a smaller set only; the full set is to be run when its place
is chosen. **ROOM and Korupt take the same criterion**, with their own drives registered before they are measured.

## Mitigation

| Candidate | Latency | 48 kHz | Response at 44.1 kHz, in and out, 19 / 19.5 / 20 / 20.5 kHz | Response at 88.2 kHz and up, 20 / 20.5 / 21 kHz | Strongest image or alias above 20 kHz, 44.1 / higher | Worst product at −8.8 dBFS, 44.1 / higher | at +5.6 |
|---|---|---|---|---|---|---|---|
| As it is (centre 0.485) | — | bit-identical | 0 / 0 / −0.01 / −0.67 dB | 0 / 0 / 0 | −22.8 / −42.3 dB | −81.2 / −75.2 | −66.6 / −64.2 |
| **A** centre 0.4652 | none | bit-identical | 0 / −0.34 / −3.0 / −11.6 | 0 / 0 / −0.09 | **−87.6 / −95.7** | −131.8 / −117.4 | −126.0 / −101.9 |
| B centre 0.467, Kaiser 83 dB | none | bit-identical | 0 / −0.15 / −2.1 / −9.6 | 0 / 0 / −0.02 | **−82.8 / −88.6** | −129.1 / −111.3 | −121.3 / −99.8 |
| **C** centre 0.475 | none | bit-identical | 0 / −0.01 / −0.49 / −3.7 | 0 / 0 / 0 | −44.1 / **−82.8** | −101.3 / −95.5 | −86.8 / −84.3 |
| Longer filter (120 taps) | +0.9 ms at 44.1 kHz: past 2.5 | bit-identical | flat to 20 | flat | computed, not built | not measured | |
| Low-pass after the converter | a few samples, frequency-dependent: breaks the dry/wet alignment of RP-05 | — | — | — | not built | not measured | |

With A, B or C the whole gate file passes (335 checks, in scratch copies); nothing else differs in any of them. **A and B meet RP-03 as it was first registered, above 20 kHz too, at every agreed rate** (inputs every 250 Hz, Rings' own output into 44.1 kHz every 125 Hz). C meets it at 88.2 kHz and up. All three meet the
proposed criterion. The rates are independent of each other, so they can be mixed.

**Recommended:** A at 88.2 kHz and up (−0.09 dB at 21 kHz is all it costs, and everything is under −95 dB), and C at 44.1 kHz (−0.5 dB at 20 kHz, criterion met with 6.8 dB to spare at the most the engine reaches, alias above 20 kHz up to −44 dB). If RP-03's original form is wanted everywhere, B at 44.1 kHz costs 2.1 dB at 20 kHz.
**Doing nothing is defensible too:** at ordinary settings the product is −104 dB.

*As proposed, before the review:* it is a change of one constant per rate. It re-opens R3's evidence (RP-03, RP-05's resampled cases, RP-21), which would be run again and recorded; latency, RP-02 and the reported figures do not move. **It is not made without review, and not before the R6 listening,** so that what is heard is what was qualified.

## Decided (review of PR #35 at `20030c7`, 2026-11-30)

**Thresholds, frozen.** Unwanted audible-band conversion products: at most **−90 dB** at default drive, at most **−80 dB** at maximum reachable drive. **They were selected after the pilot measurements above.** They do not move with later results; a failure goes to review as a failure.

**Definitions** (asked for by the review; these particulars are the agent's, registered here before any validation run):

| Term | Meaning |
|---|---|
| Audible band | 20 Hz to 19.5 kHz |
| Product | The processor's output with Rings as the product converts it, minus its output with the same sound and the same processor without alias and image; power in the band, Hann window, the first half second left out, the ends of the rest (an eighth each) left out |
| **Measurement reference** | The power, in the band, of the processor's output *without* alias and image, over the same window. Each channel against itself; the worse channel counts. "Without alias and image": at 44.1 kHz, Rings' 48 kHz output band-limited to 22.05 kHz by a brick wall and then converted by the product's own converter; at 88.2 kHz and up, the product's own converted output band-limited to 24 kHz by a brick wall. So the converter's response is in both and only its products differ. In double precision, linear phase |
| 48 kHz | No converter, so no product: the case is run and must give none |
| **Near-silent signals** | The relative limit applies where the reference is at least −60 dBFS RMS at the processor's output. Below that, the absolute limit that meets it there: product at most **−150 dBFS** at default drive and **−140 dBFS** at maximum reachable drive. Every case is counted in one class or the other; none is dropped. (The pilot left out channels under −70 dBFS.) A product under −170 dBFS is reported as the arithmetic's floor |
| Default drive | LEVEL 0.5, MIX 1.0, every other control at its default, DISSOLVE nowhere |
| Maximum reachable drive | The highest RMS measured into that processor over its registered operating range: LEVEL 1.0, MIX 1.0, the three models, the selected place of DISSOLVE and every other place that is offered, TONE and FEEDBACK at 0.3, 0.6 and 1.0, PITCH at 0.2, 0.5 and 1.0, the three sources below and, separately, a model switch while ringing (two engines at once). Measured and written down before the products are |

**Validation set, independent of the pilot** (none of its notes, settings or signals): notes 41, 60, 72 and 90; 64 settings of structure, brightness, damping and position drawn uniformly with seed 2026; signals: pink noise (seed 71), a logarithmic sweep from 20 Hz to 20 kHz in 4 s, an impulse train at 7 Hz, the broadcast-like signal (seed 101), tuner static through the engine at the device's rate; the three
models; both channels; 44.1, 48, 88.2, 96 and 192 kHz.

**Connected paths, not only isolated processors.** The same products measured through the engine as it is connected: Rings, the selected place of DISSOLVE, MIX, LEVEL and the clip in one go, with the reference made by giving that same engine Rings' output without alias and image; then ROOM, Korupt and any qualified feedback routing when they exist, each with its operating range registered
first. A feedback path carries a product round again, so its limit is measured after the loop has settled and at its longest registered decay.

**Resampler configuration, approved for implementation after the owner's listening, not before:**

| Device rate | Configuration |
|---|---|
| 44.1 kHz | Candidate C: centre 0.475 of the lower rate |
| 48 kHz | Unchanged: the native path, bit-identical to upstream |
| 88.2, 96, 192 kHz | Candidate A: centre 0.4652 |

The latency contract (24, 102, 191, 208, 416 samples) and the bit parity stay. Requalified then: RP-03 (accepted form and, for the record, the registered one), RP-05, RP-21 and every affected regression gate; full-band response and conversion products are reported. RP-03's original failure, the narrowing of its test, the "longer filter" claim and the −27.6 / −22.8 dB correction stay in the record.
Proposed for other rates (not in the decision): candidate C below 48 kHz, candidate A above; reported, not gated.

**Not the same thing:** the clip's intrinsic aliasing is not a conversion product and is not under these limits. It belongs to the gain-staging investigation of R7 ([plan](RINGS-PRODUCTION-PLAN.md)).

## Implemented and requalified (R7, after the owner's listening of 2026-11-30)

`Resampler::centreOf`: 0.475 of the lower rate at 44.1 kHz, 0.4652 where the lower rate is 48 kHz. Nothing else in the path changes; the latencies are 24, 102, 191, 208 and 416 samples as before, and RP-02 (bit-identical at 48 kHz) holds.

| Requalified | Result |
|---|---|
| RP-03, accepted form (at or below 20 kHz) | −94.5 dB at 44.1 kHz, −97.1 dB or better above: met |
| RP-03, as first registered | Met at 88.2, 96 and 192 kHz (−95.7 dB above 20 kHz too). At 44.1 kHz one point of the 250 Hz sweep is still above −80 (−44 dB on the 125 Hz sweep, from Rings' own 22.25 kHz): **not met there**, as decided |
| RP-03, pitch, decay, spectrum | Unchanged: 0.007 cents, 0.11 %, 0.22 dB at worst |
| RP-05 | Reported latency to within 0.0000 samples of Rings' path, 5 rates; alignment, transitions and PANIC as before |
| Full-band response | [figures](evidence/r7-resampler-response.txt): flat to 19.5 kHz at 44.1 kHz, −0.49 dB at 20; −0.09 dB at 21 kHz at the higher rates |
| RP-21 on the pilot set (clip, −25 / −8.8 / +5.6 dBFS RMS) | 44.1 kHz −129.2 / −101.3 / −86.8; 88.2 and up −137.9 / −117.4 / −101.9: met |
| **RP-21 on the registered independent set** ([red](evidence/rp21-gate-red.txt), [now](evidence/rp21-gate.txt)) | 36 lines. Before the change 6 fail, the clip alone by up to 14 dB. **Now 35 pass and one does not:** DISSOLVE alone, 44.1 kHz, default drive, 2 of 6144 cases |
| Connected (DISSOLVE nowhere, half and half; 5 rates; default and LEVEL 1.0) | All pass: −99.9 dB at worst at default drive, −95.0 at LEVEL 1.0 (both 44.1 or 88.2 kHz, half and half). At 48 kHz there is no converter and no product; at 192 kHz with DISSOLVE nowhere every product is under the arithmetic floor |

**The one that does not.** Modal, note 72, structure 0.60, position **0.50**, pink noise, right channel: the silent place, so the reference is near-silent and the absolute limit of −150 dBFS applies; the product is −146.6 dBFS. It is inaudible by any measure and it is a failure of the frozen criterion, so it is recorded as one. It occurs only at the modal centre as upstream has
it; whatever R7 makes of that centre decides whether it can still occur.

Two things the gate does differently from a first reading of its registration, both stricter or forced: the engine's highest note is 84, so note 90 is used for the isolated processors and 78 in the connected engine; and the connected "maximum" is LEVEL 1.0 with FEEDBACK at 0.8 or more.

**After R7's changes** (`a8aab7f`, [evidence](evidence/rp21-gate-r7.txt), [R7](RINGS-R7.md)): the registered configuration again, 35 of 36 lines, the same 2 near-silent cases; DISSOLVE alone with R7's levels, 7 of 8 (the same two, −88.6 dB); connected as played, 20 of 20. The stepped-over centre does not close the failure:
the registered set has the centre as upstream, and that is what it judges.

## R8: a correction, and the played configuration (2026-12-01)

**Correction:** this document and R7's record call the failing cases "2 near-silent cases". There are two cases, the same setting at two notes; only note 72 is near-silent (−61.2 dBFS, product −146.6 dBFS). Note 60 is not (−50.2 dBFS, product −137.4 dBFS, −87.1 dB against −90). [By name](evidence/r8-rp21-cases.txt).
In the played configuration (centre stepped over) neither exists: all lines −107.3 dB or better. With hits, COUPLE and every radio control, one connected case at 44.1 kHz with FEEDBACK at the stop fails by 1.9 dB (exploratory settings beside it: to −68.3); the loop there amplifies any perturbation, one float step included, which does not show that conversion contributes nothing. **Preliminary review, 2026-12-01:** the two named cases accepted for their historical configuration, as long as it is not exposed in production and the played configuration passes there; the connected case at hold potentially acceptable as a narrow exception, not accepted yet. Thresholds and definitions stand everywhere else: [R8, sections 4 and 7](RINGS-R8.md).

## P1-R final: a second correction, and the cause (2026-12-01)

**Correction:** "the loop there amplifies any perturbation" is not the explanation of the connected case, and I was wrong to lean on it. Perturbations of the same spectrum and level as what conversion changes do 10 to 15 dB *less* than that difference itself, and the result follows the difference decibel for decibel. The whole product comes from the first 20 ms of the record:
the registered signals start at full level at their first sample, where the linear-phase reference has nothing to ring into. With half a second of silence before the same signals, the connected case is at −121.4 dB (−78.7 registered) and the two named cases of DISSOLVE alone at −138 dB and −198.7 dBFS; 92 lines of what is played, 0 fail. The registered set and its three failing lines stay as they are, thresholds too.
[Figures](evidence/rp21-silence-first.txt), [registered set](evidence/rp21-gate-final.txt), [silence first](evidence/rp21-gate-silence-first.txt), [disposition](P1R-FINAL.md) (section 3; **measuring with silence first from now on is proposed for review, not adopted**).

## Amendment of the method (adopted at the final P1-R review, 2026-12-01; this section written before anything was measured with it)

**Adopted by the owner's review:** every signal is preceded by half a second of silence. **Unchanged:** the thresholds (−90 dB at default drive, −80 dB at maximum reachable drive; near-silent −150 and −140 dBFS; floor −170), the audible band, the definitions above, the notes, settings, seeds, signals, rates and channels. **Kept:** the registered results as they are, with their three failing lines ([registered set](evidence/rp21-gate-final.txt)); `--rp21-gate` still runs them without silence. No exception for regenerative sensitivity exists or is introduced. ROOM, Korupt and every later connected path use the amended method.

**What "equivalent histories, correct boundaries, identical windows" means here.** The product and its reference are two runs of the same processor from the same reset, with the same parameters and the same seeds, over records of the same length that begin with the same silence. The reference's brick wall is linear phase, so it rings before an onset; with 0.5 s of silence it has samples to ring into. Checks of the method itself, part of the gate from now on, each with its limit:

| Check | Limit |
|---|---|
| M1 The same run twice (nothing converted) has no product | Under the floor, −170 dBFS |
| M2 A known product, a tone 85 dB below the sound, put into the window | Measured −85.0 ± 0.2 dB; in each window |
| M3 The same tone put only where the window must not look (before it, and after it) | Not counted: below −150 dB relative |
| M4 Longer silence (1.0 s instead of 0.5 s) does not change the verdict or its margin. The three cases that failed registered, and the worst clip case | Each within 1 dB, or at least 30 dB under its limit with both. *(Written as "within 1 dB" first and corrected before anything was measured: the processors' own random numbers run on during the silence, so a longer one is another draw.)* |
| M7 *(added after M4 failed for one case, before it was measured; M4 stays as it is and stays failed)* The boundary error itself, with nothing else changed: one record with 1.5 s of silence; its reference as it is, and the same reference without what a record beginning 0.5 s before the sound would have lost. Same engine, same clock, same random numbers. The connected case at hold, and one of the two historical ones | What the cut changes at the output: at least 20 dB under the case's limit (−100, −110). Control, the same with the record beginning at the sound: it must show the registered failure (over the limit) *(the control of the DISSOLVE-alone case first failed (−400 dB): it used a Rings that had settled in silence, which begins softly. It was rebuilt from the registered Rings output, zeros in front, which is −83.6 dB.)* |
| M5 The window is at the same place of the sound with and without the silence | To the sample |
| | *(Found while writing it: the silence is rounded to blocks of 64 and the window was not, so at 44.1 kHz it began 34 samples late in the connected runs, 4 at 88.2; and the hits in STRIKE ran on the record's clock, not on the sound's. Both are put right before the amended set is run; without silence nothing changes.)* |
| M6 The gate can fail: the resampler as it was before R7 (which failed 6 of the 36 registered lines) | At least those configurations fail, in a scratch copy |

**Inventory.** All 108 registered lines run with the amended method; none is left out. Each is one of: *production* (a shell plays it), *redundant* (the same processor at a lower drive than another line: kept, reported, not counted on), *historical* (no shell plays it: R6's loop alone, the centre as upstream, the engine in the gates' defaults). A historical line that fails is a failure and is reported as one; it does not pass for being historical.

| Lines | Count | Class |
|---|---|---|
| Output clip, the largest drive found (6.2 dBFS RMS), four rates, two drives | 8 | Production |
| Output clip at what is played with Rings in the path (5.8) | 8 | Redundant: under the line above |
| Output clip at DISSOLVE alone's level (11.7) | 8 | Production in level (DISSOLVE alone is offered), synthetic in signal: nothing is converted there |
| DISSOLVE alone, R6's loop, centre as upstream | 8 | Historical loop; DISSOLVE alone has it, but nothing converted is in front of it |
| DISSOLVE with the loop it has after the resonator, centre as upstream | 8 | Historical centre |
| DISSOLVE with the loop it has after the resonator, centre stepped over | 8 | Production |
| Connected, the engine in the gates' defaults (R6's loop, centre as upstream), DISSOLVE off and half and half, five rates, two drives | 20 | Historical |
| Connected as played, the same | 20 | Production |
| Connected as played, hits in STRIKE, COUPLE and cables, the same | 20 | Production |

**Onset, separately.** For every line above, the same records and limits, measured in a window centred on the sound's first sample (a Hann window of half a second, so it looks a quarter of a second to either side). It sees what the first half second left out of the other window sees: attacks, and what a processor makes of the edge. (Impulses at 7 Hz and the bursts of the broadcast-like signal are transients inside the other window already.)

**Sustained feedback.** Connected as played, with hits and cables, and DISSOLVE *before, after* and *half and half* (the registered connected set has off and half and half; the other two are offered and feed back): three models; notes 41, 60, 78; the first four registered settings; pink noise, the broadcast-like signal, tuner static; 44.1, 88.2, 96, 192 kHz; both channels. 0.5 s of silence, 6 s of sound, 3 s of silence. Default drive with FEEDBACK at its default 0.55 (limit −90); maximum drive with every radio control cabled and FEEDBACK 0.8, 0.9 and 1.0, where it holds (limit −80). Two windows: the last 3 s of the sound (settled), and the last 2.5 s of the silence (what the loop carries). And long: the half-and-half and after places, FEEDBACK 1.0, note 60, the first setting, pink noise, three models, four rates, 30 s of sound, the last 10 s measured (limit −80).

## Results with the amended method (2026-12-01)

The gate at `986505a` (the registered set in it is the one on record, below), the flag `--rp21-silence-first` of `25ca099` to `9a1bb13` replaced by `--rp21-amended`: the 92-line evidence came from the candidate's own test program, the product's code as in the candidate `9a1bb13` (src unchanged). [All 333 lines](evidence/rp21-gate-amended.txt), [controls](evidence/rp21-amended-controls.txt). **The registered inventory, 108 lines: 0 fail. Of the checks added with the amendment, 9 fail; none is excepted here, all are for review.**

| Part | Lines | Fail | Worst |
|---|---|---|---|
| The registered inventory with silence first, production | 56 | **0** | Clip at 6.2 dBFS RMS −86.6 (limit −80); DISSOLVE after the resonator −102.2; connected as played −94.1, hits and cables −92.8 |
| The same, redundant and historical (synthetic clip level, R6's loop, centre as upstream, gates' defaults) | 52 | **0** | −83.5; −103.6; −95.3 |
| Onset | 108 | **4** | Below |
| Sustained feedback, settled / carried on / held 30 s | 48 / 48 / 8 | **4 / 0 / 0** | Below |
| The method, M1 to M5 and M7 | 13 | **1** (M4, one case) | Below |
| M6, the gate can fail (the resampler as before R7, scratch copy) | 52 | **9 fail; as written, M6 is NOT MET** | Written: "at least those configurations fail". The four clip lines that failed registered fail again, the same worst (−65.7 to −68.7), and their four onsets (−59.6 to −61.5). The other two that failed registered (DISSOLVE alone at default drive, and the connected one) do not fail any more: the reference's boundary is what failed them. So the gate can fail, which is what it was for, and 4 of the 6 do |

The registered set without silence was run again with the changed gate: 108 lines, 3 failed, **identical line for line** to [what is on record](evidence/rp21-gate-final.txt).

**Onset, what fails** (44.1 kHz only). *Three lines, 13 cases* of DISSOLVE at default drive, near-silent class, −139.8 to −147.5 dBFS against −150: in that window the instrument's own output is **exact silence** (DISSOLVE has not begun to sound; loudest sample 0); what is measured is the reference alone, whose linear-phase filter rings before the onset and through DISSOLVE's delay. *One line, one case*: the output clip at +11.7 dBFS RMS, −79.9 against −80: a real product of conversion at Rings' loudest attack (reference −4.9 dBFS, product −84.7), at a level that only DISSOLVE alone reaches, where nothing is converted; at what is played with Rings in the path (5.8) it is −83.2, at 6.2 −82.9.

**Sustained feedback, what fails** (44.1 kHz only; modal, tuner static, LEVEL 1.0, COUPLE 1.0, every cable):

| DISSOLVE | Setting | FEEDBACK | dB (limit −80) |
|---|---|---|---|
| After | note 60, shape 0.98, tone 0.96, drift 0.71 | 0.80 / 0.90 / 1.00 | **−65.4 / −66.1 / −62.6** |
| After | note 78, same | 0.80 / 1.00 | **−66.5 / −68.8** |
| Half and half | note 78, shape 0.22, tone 0.77, drift 0.96 | 1.00 | **−74.6** |

What was established about them, **and what is not**:
1. Conversion's own difference at Rings' output is −134 to −139 dB of it. The product is −111 to −125 dB for the first two seconds, then grows, is at its largest two to six seconds after the onset, and is back at −102 dB while the sound still plays.
2. **It is a burst in the first eight seconds and not the settled loop.** With 30 s of the same sound (six cases, 44.1 kHz) the two-second windows after eight seconds are −118 to −135 dB and **the last 10 s are −121 to −135 dB (limit −80)**; before that they peak at −62 to −94 (the burst is narrower than such a window). The registered rule "measured after the loop has settled" is met by these cases with 40 dB in hand; my six-second record was not long enough to be "settled", and says so now. **The four lines are failures of what I registered, and stay so.** What makes the burst four seconds in is **observed and not explained**.
3. The difference matters in proportion (a tenth of it: −82; three times: −54), and its part above 19.5 kHz is most of it.
4. **Equally large perturbations at Rings' output do as much.** Twelve of the same spectrum with random phases: −62.7 to −91.4 (conversion: −65.4) at FEEDBACK 0.8; −62.3 to −93.8 (−62.6) at 1.0; half and half −70.4 to −97.6 (−74.6). Conversion lies in that range, not at its edge. This is like for like, at 44.1 kHz.
5. **Withdrawn:** a control at 48 kHz with a perturbation of the *input*, which I had read as "the loop does it without any converter". With DISSOLVE off that perturbation alone is at −49 to −96 dB of the sound at the output: Rings and the cables amplify it. It was not the same size at Rings' output, and shows nothing about the loop. (The kick of one float step had no effect at all and is not a control either.)
6. In the same settings the other places do not show it: in the first two cases DISSOLVE off, before and half and half are at −95 to −135 dB, in the third off, before and after at −109 to −127, and at default drive all of them at −126 to −138.

Point 4 is the controls' reading: for a few seconds the loop after the resonator raises a small difference, of whatever origin, by some 60 dB. **It does not show that conversion contributes nothing**, and nothing here says whether the two runs can be told apart by ear. These four lines stay failures; they are the first measurement of the *after* place, which the registered connected set does not have (it has off and half and half), although the same loop in isolation passes.

**M4:** the connected case at hold reads −123.4 dB with half a second of silence and −104.4 with a second (30 dB margin wanted: −110). M7 isolates the boundary: −133 dB with 0.5 s, −40 in the control without. Fourteen other silences between 0.5 and 3 s scatter from −104 to −127 without a trend: another draw of the loop's random numbers. The margin was my criterion, and it was too tight for this case; it is not changed.

**A correction to what P1R-FINAL said of the two historical cases.** "The records begin with the sound at full level" is not it for them: Rings' *own first block after a reset* is loud (peak 0.14 against 0.009 RMS), and it is at the first samples of the record. Zeros in front of the very same Rings output, nothing else changed, take the two cases from −137.4 and −146.6 dBFS to −188.0 and −197.8. The cause is the reference's boundary, as said; the edge is Rings' start, not the input.

**Not covered.** The amended method says nothing about ROOM, Korupt or feedback routing, which do not exist; they register their operating range first and run the same parts, onset and sustained feedback included.

## Revisions after the installed-qualification review (registered 2026-12-01, before anything was measured with them)

The review of `ad38455` accepted part A and asked for one focused measurement and diagnosis, without changing production DSP. Kept as they are: every result above, the failing onset lines, M4's failure, M6's result as written, M7. The clip's onset failure at +11.7 dBFS RMS is **accepted by the review as an out-of-range stress result** for today's connected Rings path; it stays a failure on record and its range is revisited when P2 brings arbitrary routing and mixing.

**O. The onset, measured where the output begins.** The onset window of the amended method is centred on the *input's* first sample. Through a processor with delay (DISSOLVE reads its history up to 1.6 s back), the output has not begun there, so that window can see the reference's linear-phase pre-ringing and nothing of the instrument. The revised measurement:

| | Definition |
|---|---|
| Output onset `t_on` | The first sample at which the processor's output in the run *with* conversion exceeds 10⁻⁶ (−120 dBFS). Taken on that run, so it is where the instrument actually begins to sound; the reference is not allowed to move it. No such sample: the case is reported as silent (floor) |
| Transient window | From 2 ms before `t_on` to 0.5 s after it; weighted 0 to 1 over its first 2 ms (raised cosine), 1 to 0 over its last quarter, 1 between. The onset itself has full weight |
| Transient product | In that window: the difference with − without, in the band, against the reference in the same window. Limits, near-silent rule and floor unchanged |
| Reference pre-ringing, reported apart | In the half second before the window: the reference's own power in the band, against the reference in the window; and the difference there, which is the reference alone where the instrument is silent. **Reported for every line, never dropped, not judged against the product limits** (it is not something the instrument does) |
| Kept | The amended method's own onset lines, run unchanged beside it, with their four failures |

Positive controls, each with its limit:

| | Control | Limit |
|---|---|---|
| OC1 | A 1 kHz burst (20 ms, Hann) put into *with* 5 ms after `t_on`, at a level that makes it 85 dB under the reference in the window | Measured −85 ± 1 dB |
| OC2 | The same burst 0.2 s *before* the window | Not in the transient product (under −150 dB); it is in the pre-ringing report's difference |
| OC3 | The resampler as before R7 (scratch): the clip's onset at maximum drive | Fails at all four rates, as the amended onset did (−59.6 to −61.5) |
| OC4 | The cases that failed the amended onset with the instrument silent | Their reference pre-ringing is reported (above −150 dBFS); `t_on` lies after the input's onset by at least the shortest delay DISSOLVE reads at (its time, less the grains' scatter: 0.43 × (1 − 0.6 × 0.2) s). *(Made exact before anything was measured: "DISSOLVE's delay" did not say that grains may read up to 12 % earlier.)* |

**M4′. The boundary alone, with the processor's state and history matched** (replaces M4 as a check of what M4 meant; M4 and its failure stay). One timeline of 1.5 s of silence, one product run; two references from that same record, one keeping only the last 0.5 s of silence before the sound, one the last 1.0 s (what is before is set to zero after band-limiting, as M7 does). Each is run through the same processor with the same random trajectory. The five M4 cases. *Limit: the two verdicts within 1 dB, or both at least 30 dB under the case's limit*, M4's own.

**M6′. The gate detects conversion defects put in on purpose** (replaces M6's "reproduce the historical failures"; M6's result stays). Three defective converters, in scratch copies only: (a) the centre as before R7, 0.485, at every rate; (b) half the filter length (`kHalf` 20 instead of 40); (c) a Kaiser window for 40 dB instead of 88. Lines: the output clip at maximum drive, alone, four rates; connected as played with hits and cables at LEVEL 1.0, 44.1 and 96 kHz. *Limit: with each defect at least one of those lines fails; with the product's converter none of them does* (they pass, above).

## The feedback burst: diagnosis (2026-12-01)

The six named cases of the four failing sustained lines are **three settings at several FEEDBACKs**: A, modal, shape 0.98, tone 0.96, drift 0.71, at note 60 (FEEDBACK 0.8, 0.9, 1.0) and note 78 (0.8, 1.0), *after*; B, modal, note 78, shape 0.22, tone 0.77, drift 0.96, FEEDBACK 1.0, *half and half*. All with tuner static, LEVEL 1.0, COUPLE 1.0 and every radio cable, at 44.1 kHz. Scratch copies of the source, instrumented; production code unchanged. [Evidence](evidence/rp21-burst-diagnosis.txt).

| Asked | Found |
|---|---|
| Identical deterministic runs | The same run twice: identical, sample for sample |
| DISSOLVE's grain scheduling and random state | Do not depend on the sound at all (by construction: a countdown and its own generator), so they are the same in the product run and the reference run |
| Reference construction and alignment | At DISSOLVE's input the two runs differ, over the whole record, by −117 dB (A at note 60), −100 dB (A at note 78) and −102 dB (B) of the signal: −95 to −112 dB in the first quarter second, −125 to −138 dB most of the time after; A at note 78 has a stretch at −90 to −98 dB between 4 and 7 s, which its loop, saturated then, does not amplify. No misalignment would leave so little |
| When it grows | The difference at DISSOLVE's output falls to −120 dB in the first second, then grows by 6 to 18 dB every quarter second to −60 to −62 dB (A) or −53 dB (B), three to four seconds after the onset at note 60 and in B, one and a half at note 78. Meanwhile the loop is not saturated (regeneration × tanh slope 0.77 to 0.89) and the estimated small-signal gain of the loop is above 1 (mean 1.4 to 2.1). When the loop's own level rises (A: −17 to −6 dBFS; B: −22 to −10), the slope falls to 0.1 to 0.6, the gain under 1, and the difference shrinks: −143 dB (A), −110 to −130 (B) |
| Where (each part switched off in both runs) | **The grains (CLOUD) carry it**; without the TRACE nothing changes. **DISSOLVE's moving time is needed for most of it:** held, the burst is 13 to 48 dB smaller. The output clip adds 3 to 9 dB. The fractional interpolation is mixed: without it A at note 78 gets 7 to 20 dB worse, A at note 60 stays within 1.5 dB, B gets 47 dB better |
| Signal-dependent branches and discontinuities | None in DISSOLVE: its schedule, read positions and integer grain delays come from its controls and its counter. The saturations (the loop's tanh, the output clip) are smooth |
| Matched perturbations at DISSOLVE's input | White noise as large as the conversion difference: −43 to −68 dB (as much as conversion or more in 5 of 6). In-band noise (100 Hz to 5 kHz) as large: −68 to −100 (less in 4, within 2 dB in 2). In-band noise of float rounding's size (−150 dB): −90 to −99, **all under the limit**. The conversion difference's energy put in as 50 ms at 0.5 s: −49 to −72; at 1.5 s: −68 to −98; at 2.5 s: −103 to −122; at 3.5 s: −96 to −103 |
| The converter (scratch) | Centre 0.485 (R6's): −40 to −58 dB, worse everywhere. 0.475 (the product's): −63 to −70. 0.4652: −75 to −96, three still over, and the response at 20 kHz −1.49 dB. 0.455: −60 to −95, −5.2 dB at 20 kHz |

**Diagnosis.** In the *after* place, with the grains dense (SHAPE near 1), FEEDBACK 0.8 or more and its time moving under the cables, DISSOLVE's loop builds up for some three seconds with a small-signal gain above 1, until its own saturation brings that gain under 1. During that build-up it multiplies whatever the two runs differ by, by 50 to 70 dB, and most what they differ by early in it. At 44.1 kHz that difference is the converter's alias residue, which is larger at the onset of the tuner static than in most of what follows. It is the largest seed the runs have: float rounding alone stays under the limit. **So it is a genuine conversion product, made large by a real transient of the loop.** It is not the reference (aligned, identical schedules), and not the settled loop (it passes after eight seconds and over 30). The earlier reading, "the loop amplifies any perturbation, equally", was too broad: in-band seeds of the same size grow less in most cases, and small enough ones stay under the limit.

**The smallest correction, proposed and not implemented.** Nothing in the converter does it: lowering its centre enough to help costs 1.5 dB at 20 kHz and still leaves three of six over. A fixed band-limit before DISSOLVE in the *after* place, at 44.1 kHz only (8th order at 19 kHz, which only removes what lies above it): the six pass (−88.5 to −131.8), and so does the **whole 44.1 kHz sustained set** (24 lines, 0 fail), **but its worst line is −81.6 dB, a margin of 1.6 dB, and at 18 kHz two of the six fail again**, because the gain of the build-up depends on the trajectory, which any filter changes. So it is a candidate with a thin margin, not a robust correction. The root is the build-up gain of the loop, and bounding it changes how DISSOLVE swells, which is a musical decision. My recommendation was to keep the four lines as failures and to decide at the review. **Review (2026-12-01): the burst is a genuine conversion-related product amplified during DISSOLVE's regenerative build-up; the four lines and every affected setting stay failures, and are not to be read as a measurement artefact or as harmless floating-point sensitivity. The 19 kHz low-pass is not implemented: its margin is narrow and its results are not monotonic.** No production change was made.

## Results of the revisions, and where RP-21 stands (2026-12-01)

Every figure here is in the evidence: [controls, M4′, M6′](evidence/rp21-revised-controls.txt), [the inventory with the output onset, stopped](evidence/rp21-output-onset-partial.txt), [the burst](evidence/rp21-burst-diagnosis.txt), with the scratch programs as patches beside them. *Registered* means written down at `b898ebf` before it was measured; *post hoc* means added after a registered control failed, and it changes no registered result.

**The output onset.** The run of the whole inventory was **stopped at the owner's request** after 68 of its 108 lines: **67 pass, 1 fails, 40 were not run** (connected as played, and as played with hits and cables: 20 + 20). The one is the output clip at +11.7 dBFS RMS, 44.1 kHz, maximum drive, one case, −79.3 dB: the out-of-range stress result the review accepted. The three DISSOLVE lines that failed the amended onset with the instrument silent pass with it (−127.1 dB at worst at default drive). The same run repeated the settled lines (68, 0 fail) and the amended onset lines (68, the same 4 fail).

| Control | Registered or post hoc | Result | Disposition |
|---|---|---|---|
| OC1 a burst 5 ms after the output's onset, 85 dB down | Registered | **PASS**, −85.00 dB | |
| OC2 the same burst 0.2 s before the window | Registered | **FAIL**: −82.5 dB. My design was wrong: a burst in the instrument's own output *is* an earlier output onset, so the window moves to it | **Open** |
| OC2′ the burst in the reference instead | Post hoc | PASS: product unchanged (−136.32), onset unchanged, the burst in the pre-ringing report (−83.9 dBFS) | Not a substitute for OC2 |
| OC3 the converter as before R7: the clip's onset at maximum drive | Registered | **PASS**: fails at all four rates (−61.1 to −64.4 dB) | |
| OC4 five cases that failed with the instrument silent: pre-ringing reported above −150 dBFS, the output's onset after DISSOLVE's shortest read | Registered | **FAIL, 5 of 5**: the onsets are where they should be (0.415 s against 0.378) and the cases pass the new onset (−133.7 to −137.0 dB), but the report window, the half second before the output's onset, does not reach the pre-ringing: −189.8 to −196.7 dBFS | **Open** |
| OC4′ the report from half a second before the sound | Post hoc | 1 of 5 above −150 dBFS: −146.2; the others −150.5 to −152.3. The instrument exactly silent before its onset in all five | Not a substitute for OC4 |
| M4 (the earlier check) | Registered | **FAIL**, one case (−123.4 and −104.4 dB), kept | |
| M4′ the boundary alone, one trajectory | Registered | **PASS**, 5 of 5: the connected case −120.1 and −119.6 dB; the others identical or under the floor | **Accepted in principle** |
| M6 (the earlier check) | Registered | **NOT MET as written** (4 of 6), kept | |
| M6′ three defective converters | Registered | **PASS**: each defect fails registered lines. R6's centre: the clip at maximum drive at all four rates, and the connected line at 44.1 and 96 kHz; half the filter: the clip at all four, the connected line at 44.1; a 40 dB window: the clip at all four (its connected line fails at 88.2 kHz, not at 44.1 or 96). Of the 54 lines each run printed, 20, 18 and 16 fail. The product's converter passes the registered lines ([amended run](evidence/rp21-gate-amended.txt)) | **Accepted in principle** |
| M7 | Registered | PASS, as before | |

**Failing lines and failing settings.** A *line* is one processor, place, rate and drive over its whole population; a *case* is one setting of that population (model, note, the four macros, the signal, the worse channel); a *setting* below counts the cases that are the same sound at another FEEDBACK or in another line once.

| Where | Lines failing | Cases | Settings, by name |
|---|---|---|---|
| Registered set, as registered (no silence) | 3 of 108 | 2 + 2 + 1 | Modal, structure 0.60, brightness 0.92, damping 0.96, position 0.50, pink, right, notes 60 and 72, in two lines (DISSOLVE alone; its loop as after the resonator); modal note 78, shape 0.22, tone 0.77, feedback 0.80, drift 0.96, sweep, left (connected at hold). **3 settings** |
| Amended method, settled | 0 of 108 | 0 | |
| Amended method, onset at the input | 4 of 108 | 1 + 4 + 4 + 5 = 14 | The clip at +11.7: modal note 90, structure 0.28, brightness 0.76, damping 0.86, position 0.66, pink, left. The stepped-over line's five: modal notes 41 and 90 at structure 0.60, brightness 0.92 (pink; right and left); note 72 at structure 0.64, brightness 0.88 (pink and broadcast-like, left); note 90 at the same (broadcast-like, left). The other two lines' 4 + 4 cases were counted, not listed by name. **At least 6 settings** |
| Revised: onset at the output | 1 of 68 run (40 not run) | 1 | The clip at +11.7, the same setting as above, −79.3 dB. Accepted stress result |
| Sustained feedback, settled window of 6 s | **4 of 48** | 2 + 1 + 2 + 1 = 6 | **3 settings**, all modal, tuner static, LEVEL 1.0, COUPLE 1.0, every radio cable, 44.1 kHz: *after*, note 60, shape 0.98, tone 0.96, drift 0.71, at FEEDBACK 0.8, 0.9 and 1.0; *after*, note 78, the same, at 0.8 and 1.0; *half and half*, note 78, shape 0.22, tone 0.77, drift 0.96, at 1.0. **Genuine conversion-related product, amplified by DISSOLVE's build-up (review)** |
| Sustained: carried on, held 30 s | 0 of 48, 0 of 8 | 0 | |
| Method | M4 (1 case), M6 as written, OC2, OC4 | | |

**To carry the rest into P2: proposed, and approved by the owner as a planning direction (2026-12-01), not as a technical pass.** The exit gate is in the roadmap's P2 section (PR #32). What is unresolved here is the connected path: the *after* place's build-up at 44.1 kHz, the 40 output-onset lines not run, the open controls OC2 and OC4, and the operating range of the +11.7 dBFS clip. P2's mixer, routing, feedback and output stage change exactly those interactions and have to be qualified under RP-21 anyway. **This is a proposed deferral of unresolved qualification work: not a pass, not an exception, and not a relaxation of RP-21.** Its thresholds and the amended method stand.


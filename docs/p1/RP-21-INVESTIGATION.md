# WILDBAND — RP-21: what the converters' alias and images become downstream

**Status:** investigation asked for by the R4 to R6 review (2026-11-30), before R8. **A proposal: nothing in the product changes with this document**, and the R6 audition build is as it was. Evidence:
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

## Proposed criterion (RP-21, downstream)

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

It is a change of one constant per rate. It re-opens R3's evidence (RP-03, RP-05's resampled cases, RP-21), which would be run again and recorded; latency, RP-02 and the reported figures do not move. **It is not made without review, and not before the R6 listening,** so that what is heard is what was qualified.

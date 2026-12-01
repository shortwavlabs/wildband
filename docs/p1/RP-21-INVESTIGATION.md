# WILDBAND — RP-21: what the converters' alias and images become downstream

**Status:** investigation asked for by the R4 to R6 review (2026-11-30), before R8. **A proposal: nothing in the product changes with this document**, and the R6 audition build is as it was. Evidence:
[current](evidence/rp21-current.txt), [candidates](evidence/rp21-candidates.txt); `wildband_rings_tests --rp21` regenerates them.

## A correction first

R3's record said that the alternative to restating RP-03 was a longer filter: 3.2 ms at 44.1 kHz, past the accepted 2.5 ms. **That was incomplete, and the review decided on it.** The stop band can instead be brought down to the edge by moving the filter's centre, with the
same length, the same latency and the same bit-for-bit 48 kHz. The price is response at the very top, only away from 48 kHz. I did not look for it then.

## What was measured

Three models, notes C3 and C6, 180 settings each, white noise and tuner static, **both outputs** (the first pass of this study looked at the left one and missed the reviewed figure, which is in the right), at 44.1 kHz (alias of Rings' output) and 96 kHz (its images). The product is the difference, below
19.5 kHz, between the output clip fed with Rings as converted and fed with the same sound without alias or image, relative to the sound below 19.5 kHz. Three levels into the clip: −20, −12 (ordinary) and −3 dBFS RMS (the reviewed case, 0.7 against a ceiling of 0.89).

| | −20 | −12 | −3 dBFS RMS | above −80 dB at −3 |
|---|---|---|---|---|
| Worst, 44.1 kHz | −99.9 | −85.7 | **−73.7** | 25 of 2160 |
| Worst, 96 kHz | −94.2 | **−79.9** | **−69.4** (the reviewed −70.3 is one of these) | 22 of 2160 |

So it is confined: 47 of 4320 cases, modal and string only, and the worst falls by 10 to 13 dB when the level falls by 9. It is also real: in those cases it is not hidden by anything.

**The clip's own aliasing** (against the same clip 8 times oversampled) is a different and, at 44.1 kHz, a larger thing: worst −17 dB at −3 dBFS RMS, −30 at −12; at 96 kHz worst −34, mean −94 or below. It does not excuse the product: at 96 kHz the clip is usually far cleaner than the product it makes. Whether the output stage deserves
oversampling is its own question, for the output stage, not for the converters.

## Proposed criterion (RP-21, downstream)

For every nonlinear or time-varying processor that Rings feeds, at each agreed rate, over the set above, both outputs, 20 Hz to 19.5 kHz, against the same processor fed with the same sound without alias and image:

- at its **ordinary level** (for the output clip −12 dBFS RMS in): at most **−90 dB**;
- at its **hardest registered drive** (for the output clip −3 dBFS RMS in): at most **−80 dB**.

Both relative to the processor's own output in that band. −80 is RP-03's figure; −90 gives the ordinary case 10 dB more. They were chosen knowing the candidates' figures below. **As it is, the output clip meets neither** (−79.9, −69.4). DISSOLVE gave −97.7 at worst in R6 (−9 dBFS RMS, cloud, regeneration 0.8), on that smaller set only: the loudest-above-22-kHz setting of each model and excitation. The full set is to be run when its place is chosen. **ROOM
and Korupt take the same criterion,** with their own ordinary and hardest levels registered before they are measured.

## Mitigation

| Candidate | Latency | 48 kHz | Response at 44.1 kHz, in and out, 19 / 19.5 / 20 / 20.5 kHz | Response at 88.2 kHz and up, 20 / 20.5 / 21 kHz | Strongest image or alias above 20 kHz, 44.1 / higher | Clip products, worst, −12 / −3 |
|---|---|---|---|---|---|---|
| As it is (centre 0.485) | — | bit-identical | 0 / 0 / −0.01 / −0.67 dB | 0 / 0 / 0 | −22.8 / −42.3 dB | −79.9 / −69.4 |
| **A** centre 0.4652 | none | bit-identical | 0 / −0.34 / −3.0 / −11.6 | 0 / 0 / −0.09 | **−87.6 / −95.7** | −122.7 / −110.2 |
| B centre 0.467, Kaiser 83 dB | none | bit-identical | 0 / −0.15 / −2.1 / −9.6 | 0 / 0 / −0.02 | **−82.8 / −88.6** | −115.8 / −106.4 |
| **C** centre 0.475 | none | bit-identical | 0 / −0.01 / −0.49 / −3.7 | 0 / 0 / 0 | −44.1 / **−82.8** | −100.2 / −89.7 |
| Longer filter (120 taps) | +0.9 ms at 44.1 kHz: past 2.5 | bit-identical | flat to 20 | flat | computed, not built | not measured |
| Low-pass after the converter | a few samples, frequency-dependent: breaks the dry/wet alignment of RP-05 | — | — | — | not built | not measured |

With A, B or C the whole gate file passes (335 checks, in scratch copies); nothing else differs in any of them. **A and B meet RP-03 as it was first registered, above 20 kHz too, at every agreed rate** (inputs every 250 Hz, Rings' own output into 44.1 kHz every 125 Hz). C meets it at 88.2 kHz and up. All three meet the proposed criterion.
The rates are independent of each other, so they can be mixed.

**Recommended:** A at 88.2 kHz and up (nothing audible is lost: −0.09 dB at 21 kHz, and everything is under −95 dB), and C at 44.1 kHz (−0.5 dB at 20 kHz, criterion met with more than 13 dB to spare, images above 20 kHz up to −44 dB). If RP-03's original form is wanted everywhere, B at 44.1 kHz costs 2.1 dB at 20 kHz.

It is a change of one constant. It re-opens R3's evidence (RP-03, RP-05's resampled cases, RP-21), which would be run again and recorded; latency, RP-02 and the reported figures do not move. **It is not made without review, and not before the R6 listening,** so that what is heard is what was qualified.

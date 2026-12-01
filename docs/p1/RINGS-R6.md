# WILDBAND — P1-R R6: DISSOLVE's place, strum, the modal centre: for the owner's ears

Branch `p1/r6-dissolve`, on `p1/r5-model`. [Plan](RINGS-PRODUCTION-PLAN.md) sections 7, 9 and 11. **Listened to by the owner, 2026-11-30: musical evaluation PASS** ([results](OWNER-R6-AUDITION.md)). A draft: not merged, not installed. The audition build (`f86e452`) is kept as reference.
The listening sheet is [R6-LISTENING.md](R6-LISTENING.md).

## What the LAB offers

| Question | Choices | How it works |
|---|---|---|
| Where is DISSOLVE? | off; instead of the resonator; **before** it; **after** it; half before, half after | Before: the grains excite the resonator (what was accepted, into the original resonator). After: what rings dissolves. Half and half uses two DISSOLVEs, one at each end. The old word for "a blend of both ends" |
| What does a hit in STRIKE add? | nothing; Rings' own pluck; a short noise burst into the resonator | A hit: STRIKE's signal rises through 0.35 after having been below 0.2, at least 80 ms after the last. The pluck switches upstream's internal exciter on, with its own excitation filter and, in the sympathetic strings, its own routing, for as long as it is selected |
| The modal model with DRIFT centred | as upstream; step over the silent place; fill it | Upstream's right output vanishes there. Step over: the position never enters 0.46 to 0.54. Fill: the right output receives the left one, smoothly, only there |

All three are LAB choices, saved with the settings, not parameters. Defaults: off, nothing, as upstream, so that the build opens as it was auditioned. Places of DISSOLVE are **level-matched**: the wet level of each is the same on average over the lab's four fixtures and the three
models (within 0.13 dB; a single combination can still differ by up to 2.4 dB, DISSOLVE alone by up to 6). **That average does not hold everywhere, found afterwards:** on a loud input (−12 dBFS RMS) DISSOLVE instead of the resonator is 13 dB louder than the resonator, whose own limiter holds it down (before, after and both stay within 4 dB of off); and with FEEDBACK at 1.0, PITCH high and TONE low, the sympathetic strings' steady tones recirculate in DISSOLVE after the resonator and half and half until they are 13 and 15 dB above off (8 to 9 dB at FEEDBACK 0.6). Bounded by the clip in every case. How FEEDBACK should act when both use it is a question for R7.

## Results

| Gate | Result |
|---|---|
| RP-14, every place: sounds; silence in, exact silence out; bounded at every stop with hostile input; PANIC; nothing kept after deselection; what sounded before it was selected is never heard | 1048 engine checks, 0 failed |
| RP-05, after and half-and-half: the echo stands behind the dry sound exactly as it does alone | within 0.004 samples, 5 rates |
| RP-09, PANIC in all 225 changes of model and place (48 kHz), every seventh at four other rates | exact silence |
| RP-04, RP-07 with every place, strum and stereo choice | identical for every block size; no allocation |
| Strum: one pluck per hit; a start or a switch plucks nothing; a tail is not plucked | pass, three models |
| **RP-21 through DISSOLVE** (cloud, regeneration 0.8): what alias and image become below 19.5 kHz | −97.7 dB or better (the safety clip: −70 dB, R3) |
| **RP-19**, registered fixture (5 s, 625 settings) | open: see below |
| `wildband_rings_tests` | 335 checks, 0 failed |
| Deliberate faults | 5, 4 caught; the fifth (DISSOLVE after the resonator always running) is wasteful but erases itself as it goes: nothing to hear |

## RP-19 on its registered fixture

The first version of this branch used 2 s of input and one setting for the level step; the plan registers 5 s and no single setting. Run again as registered ([evidence](evidence/rp19-registered-fixture.txt)): five seconds of noise bursts, 625 settings, position through 0.5 at five structures and two brightnesses.
The earlier figures (4 settings, step 2.8 dB) are superseded; they were too kind.

| Modal | Balance: settings beyond 24 dB | Level step per 0.01 (limit 6) | Mono sum (limit −6) | Character, mean width |
|---|---|---|---|---|
| As auditioned | 129 (125 at position 0.5), worst 107 dB | 59.4 dB | −0.62 dB | −4.48 dB |
| Stepped over | 20 (16 at 0.5), worst 52 dB: **not met** | 4.7 dB: met | −0.62 dB | unchanged |
| Filled | **4** (none at 0.5), worst 26.8 dB: **not met** | **12.9 dB: not met** (structure 1.00, brightness 0.25, position 0.47) | −0.62 dB | unchanged |

Sympathetic: balance 2.6 dB, step 0.25 dB, mono −2.0 dB. String: 0.7, 0.02, −2.6. Both meet everything.

- **The four** (modal, structure 1.00, brightness 0.00, position 0.25 and 0.75, damping 0.25 and 0.50: 24.5 and 26.8 dB) have their louder channel at −63 and −54 dBFS and are upstream's own. The review finds them potentially acceptable **if FILL is chosen by ear**; the criterion stays open.
- **The step is new.** At high structure the silent place is wider than the fill (0.04 either side), so the right channel climbs out of it steeply, and between the grid's positions the balance reaches 29.5 dB. A fill of 0.08 either side brings the step to 5.8 dB and the balance near the centre to 19.4, and narrows the
  middle more (mean width from 0.35 to 0.65: −6.8 dB instead of −4.8; as auditioned −1.2 outside the dropouts). Measured in scratch copies; the audition build has 0.04. If FILL is chosen, its width is the next question.
- **Character is "unchanged" because the registered grid cannot see it:** positions 0.25 apart never fall inside the fill except at 0.5, and those settings are dropouts as auditioned, so they are excepted. The narrowing near the centre is in the line above.

**Grain level** (plan section 9: "revisited"). The old concern was a crest factor of 19 to 21 dB on percussion. The same fixture has 18.1 dB dry; DISSOLVE alone has 18.8, after the modal resonator 19.9, after the others 13.6 and 11.3. The grains add under 1 dB of their own.
No change of their normalisation is proposed.

**Cost**: with DISSOLVE after the resonator, one more DISSOLVE; half and half, two (4 MB of history at 96 kHz). Device timing is RP-16, R7.

## DISSOLVE's place and the patch field

Review, 2026-11-30: DISSOLVE's selected default topology should not unnecessarily restrict future semi-modular routing. **Proposed** way to keep that (mine, for the control-contract review; not decided): the place chosen by ear becomes the normalled path, not the structure of the instrument (roadmap P2, curated audio routing). So:

- no host parameter, port ID or plugin state names a place. Today it is a LAB setting (`dissolve`, standalone only); the plugin has none, and state version 2 does not carry it;
- the joints of the normalled path stay points a cable may later break: into DISSOLVE, DISSOLVE into the resonator, the resonator into the mix (and ROOM). New audio ports would carry them; none is added now;
- at most one new control comes of the listening (plan section 9). If that control blends between places, it is a blend on the normalled path, and what it means once a cable has broken the path has to be decided with it;
- routing that closes a loop (resonator into DISSOLVE into resonator) is delayed and bounded, as P2 says. "Half and half" avoids that with two DISSOLVEs; with cables it would be one.

## Review of R4 to R6 (2026-11-30)

RP-08's revised measurement is accepted. FEEDBACK's range and STRIKE's audible effectiveness stay open (R7, and STRIKE's own study). RP-19 stays open until the listening and the registered fixture's result are weighed together. RP-21: [investigated](RP-21-INVESTIGATION.md), criterion and mitigation proposed. Still outstanding:
real-host automation and latency compensation, device timing (RP-16), the DEPTH interaction, installed AU and `auval`.

## Review of PR #35 at `20030c7` (2026-11-30)

The audition build stays as it is; the owner listens before any further production DSP change. RP-19 stays open: if FILL is preferred, a focused comparison of the current and a wider fill follows, with character measured on a position sweep dense enough to see the affected region; a structure-dependent width only if fixed widths prove insufficient.
RP-21's thresholds are accepted and frozen and the resampler configuration is approved for after the listening ([RP-21](RP-21-INVESTIGATION.md)). DISSOLVE's build-up and the clip's intrinsic aliasing go to the gain-staging investigation in R7 ([plan](RINGS-PRODUCTION-PLAN.md), section 12).

## For review

- RP-19 is not met to the letter by either alternative (above).
- **COUPLE and the strum.** In the first version of this branch (`3802448`) a hit plucked with COUPLE at 0, against AT-06. Found in review before the stop; a test was added, failed, and passes now: COUPLE scales the burst, and for upstream's pluck it is on or off. A negative depth never makes a hit.
- The strum's thresholds (0.35, 0.2, 80 ms) and the burst (3 ms, 0.5) are first guesses, for listening only.
- Nothing here decides STRIKE's purpose. Wyrd's activation/excitation belongs to that study and is not built.
- `WILDBAND_PROFILE` gives an audition build its own settings file, begun as a copy of the owner's and never writing it.

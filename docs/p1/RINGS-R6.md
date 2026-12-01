# WILDBAND — P1-R R6: DISSOLVE's place, strum, the modal centre: for the owner's ears

Branch `p1/r6-dissolve`, on `p1/r5-model`. [Plan](RINGS-PRODUCTION-PLAN.md) sections 7, 9 and 11. **The work stops here for the owner's listening.** A draft: not merged, not installed. Nobody has listened to it.
The listening sheet is [R6-LISTENING.md](R6-LISTENING.md).

## What the LAB offers

| Question | Choices | How it works |
|---|---|---|
| Where is DISSOLVE? | off; instead of the resonator; **before** it; **after** it; half before, half after | Before: the grains excite the resonator (what was accepted, into the original resonator). After: what rings dissolves. Half and half uses two DISSOLVEs, one at each end. The old word for "a blend of both ends" |
| What does a hit in STRIKE add? | nothing; Rings' own pluck; a short noise burst into the resonator | A hit: STRIKE's signal rises through 0.35 after having been below 0.2, at least 80 ms after the last. The pluck switches upstream's internal exciter on, with its own excitation filter and, in the sympathetic strings, its own routing, for as long as it is selected |
| The modal model with DRIFT centred | as upstream; step over the silent place; fill it | Upstream's right output vanishes there. Step over: the position never enters 0.46 to 0.54. Fill: the right output receives the left one, smoothly, only there |

All three are LAB choices, saved with the settings, not parameters. Defaults: off, nothing, as upstream, so that the build opens as it was auditioned. Places of DISSOLVE are **level-matched**: the wet level of each is the same on average over the lab's four fixtures and the three
models (within 0.13 dB; a single combination can still differ by up to 2.4 dB, DISSOLVE alone by up to 6).

## Results

| Gate | Result |
|---|---|
| RP-14, every place: sounds; silence in, exact silence out; bounded at every stop with hostile input; PANIC; nothing kept after deselection; what sounded before it was selected is never heard | 1048 engine checks, 0 failed |
| RP-05, after and half-and-half: the echo stands behind the dry sound exactly as it does alone | within 0.004 samples, 5 rates |
| RP-09, PANIC in all 225 changes of model and place (48 kHz), every seventh at four other rates | exact silence |
| RP-04, RP-07 with every place, strum and stereo choice | identical for every block size; no allocation |
| Strum: one pluck per hit; a start or a switch plucks nothing; a tail is not plucked | pass, three models |
| **RP-21 through DISSOLVE** (cloud, regeneration 0.8): what alias and image become below 19.5 kHz | −97.7 dB or better (the safety clip: −70 dB, R3) |
| **RP-19** as auditioned | modal: 129 of 625 settings have one channel more than 24 dB below the other (125 of them at position 0.5), and a level step of 36 dB in 0.01 of position. Sympathetic 2.5 dB, string 0.7 dB at worst. Mono sum −3.5 dB at worst, limit −6 |
| RP-19, step over | 22 settings beyond 24 dB; level step 0.3 dB. **Not met** |
| RP-19, fill | **4 settings beyond 24 dB (26.5 at worst); not met by those four**, listed below; level step 2.8 dB. At the very centre it is mono. (Width away from the centre is unchanged by construction: nothing else is touched. The gate's mean leaves the centre out, as it says, so it measures nothing new) |
| `wildband_rings_tests` | 329 checks, 0 failed |
| Deliberate faults | 5, 4 caught; the fifth (DISSOLVE after the resonator always running) is wasteful but erases itself as it goes: nothing to hear |

**RP-19, outside the limit and listed, not narrowed away** (as the gate says): modal, structure 1.00, brightness 0.00, position 0.25 and 0.75, damping 0.25 (24.7 dB) and 0.50 (26.5 dB), loudest channel −63 and −53.5 dBFS. They are upstream's own, not the dropout: at the darkest
setting one partial is left. The fill is what I would choose by the numbers; the ear decides (owner decision 7).

**Grain level** (plan section 9: "revisited"). The old concern was a crest factor of 19 to 21 dB on percussion. The same fixture has 18.1 dB dry; DISSOLVE alone has 18.8, after the modal resonator 19.9, after the others 13.6 and 11.3. The grains add under 1 dB of their own.
No change of their normalisation is proposed.

**Cost**: with DISSOLVE after the resonator, one more DISSOLVE; half and half, two (4 MB of history at 96 kHz). Device timing is RP-16, R7.

## For review

- RP-19 is not met to the letter by either alternative (above).
- **COUPLE and the strum.** In the first version of this branch (`3802448`) a hit plucked with COUPLE at 0, against AT-06. Found in review before the stop; a test was added, failed, and passes now: COUPLE scales the burst, and for upstream's pluck it is on or off. A negative depth never makes a hit.
- The strum's thresholds (0.35, 0.2, 80 ms) and the burst (3 ms, 0.5) are first guesses, for listening only.
- Nothing here decides STRIKE's purpose. Wyrd's activation/excitation belongs to that study and is not built.
- `WILDBAND_PROFILE` gives an audition build its own settings file, begun as a copy of the owner's and never writing it.

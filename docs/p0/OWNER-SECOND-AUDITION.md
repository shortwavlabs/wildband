# Owner audition results and resonator decision

**Date:** 2026-11-30. **Follows:** `OWNER-FIRST-AUDITION.md` (2026-11-27). **Build:** not stated by the owner; the LAB
build prepared for this audition was built from 212bca2, whose source is identical to `p1/plugin-proof` @ b387b6c
(`OWNER-AUDITION.md`). **Supersedes** earlier statements
that these questions are unanswered.

Three things are kept apart here: the owner's musical judgement, what has been technically validated, and what is
implemented. A musical "yes" is not a technical pass, and a passing test is not a musical one.

## Owner's results

Summarised from the owner's update of 2026-11-30. These are paraphrases, not the owner's own words, except where marked. (The first audition's
answers are verbatim, in `OWNER-FIRST-AUDITION.md`.)

- **Rings:** all three models sound excellent; keep all three, with a model selector.
- **DISSOLVE:** musically interesting, above all together with a resonator; keep it, and give its interaction with the
  voice architecture priority.
- **STRIKE:** its musical purpose is not understood, and no meaningful difference between the candidate responses is
  heard. No candidate is accepted; its function, audible behaviour and usefulness need further research.
- **Tuner static:** accepted; it should vary in a more organic, randomised way.
- **ROOM:** accepted as an additional modulation source.
- **Patching:** promising, worth developing further. This does not cover per-cable depth, below.
- **Per-cable modulation attenuation (DEPTH):** at first not usable: "When I tested the modulation attenuation, it didn't seem to work. At least, I did not understand how to use it. I clicked the cable, the box displayed, but I could not interact with it in any way." (The owner's own words.) **Clarified later the same day** (paraphrased): depth is adjusted with the separate slider; the owner had expected to click and drag the number. The existing interaction is **acceptable for demo purposes**; which display and what window size are not confirmed. Its musical effect has not been auditioned. [DEPTH-INTERACTION.md](DEPTH-INTERACTION.md).
- **Logic Pro:** testing incomplete, because an older plugin version was installed; to be repeated against the correctly
  identified integrated build.
- **Missing:** additional effects, LOOP and the second radio receiver remain important to the owner's creative vision.
- **Overall:** WILDBAND is fun to play, and the owner believes it has substantial potential.

## Owner decision: Rings replaces the original resonator

Given after the results above, and settled musically. The original resonator leaves the production DSP and the user
interface; Rings becomes the primary resonator, with all three models and an intuitive selector. Model selection is a
persistent, host-automatable plugin parameter. DISSOLVE keeps its interaction with the resonator. Patch connections,
modulation destinations, parameters and session state are reconciled with the new architecture. The original resonator's
research and audition evidence is preserved; there are not two production resonators.

**Implementation and technical validation are pending**, scheduled immediately after the W3 integration and validation.
Roadmap, architecture, acceptance criteria and test plans are updated with that work.

## Where each item stands

| Item | Owner, musical | Technical validation | Implemented |
|---|---|---|---|
| Rings, three models | Accepted; replaces the resonator | LAB tests only. **Open, mandatory:** sample-rate adaptation (upstream assumes 48 kHz); `stmlib::Random` shared state is a data race between instances (`docs/p1/RINGS-EXPERIMENT.md`) | LAB voice only, off in the default build |
| Model selector as a host parameter | Required | None. A new parameter needs version hint 2 or higher: the AU order of the first ten is frozen | No |
| DISSOLVE with a resonator | Retained, prioritised | LAB tests and a CoreAudio sweep (Dissolve alone; Dissolve into the resonator not swept) | LAB voice, into the **original** resonator only |
| STRIKE responses A, B, C | None accepted | Unit tests pass; they do not show that the difference is audible | LAB menu; A (Held) is the default |
| Tuner static | Accepted; wants more organic variation | 28 real-time tuner checks | Yes, without the added variation |
| ROOM | Accepted as a modulation source | Permission flow and analyser checks; physical checks in `OWNER-CHECKLIST.md` §A not reported | Standalone only |
| Patching | Promising | Engine and parity tests | Standalone only |
| Per-cable DEPTH | Prototype interaction acceptable for demo; **musical effect not auditioned** | Engine and interaction checks pass; two UI defects corrected (#25); not qualified | Standalone. Direct manipulation is a P4 requirement |
| Logic Pro | Incomplete | auval and headless bundle checks; no DAW validation | — |
| Second receiver, LOOP, further effects | Important | None | No |

No formal P0 gate (G0–G5) is passed by this record.

## Not asked again

The questions above are answered and are not scheduled again unless a change to the implementation needs a regression
check. Still open from `OWNER-AUDITION.md`: **what per-cable DEPTH does to the sound** (the control was found only
afterwards); the default static level; which offline candidates (Korupt, Wyrd, Drift)
deserve a port; Logic and Live with the integrated build; authorship of the five Tapestry LOOP files. Korupt stays a
candidate under issue #2, waiting for the owner's hearing of its renders and of the original module.

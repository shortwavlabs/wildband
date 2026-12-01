# WILDBAND — P1-R R3: Rings at 48 kHz, resamplers, alignment, reported latency

**Reviewed 2026-11-30 at `9b08bdd`: conditionally approved for continued staged P1-R development** (PR #31, independent static review). The conditions are in
"Acceptance" below and are carried out here or assigned to a gate. Branch `p1/r3-48k`, on `p1/r2-random`. Gates: RP-02, RP-03, RP-04, RP-05 of
[the plan](RINGS-PRODUCTION-PLAN.md), and the parts of RP-07 and RP-09 they touch. Nobody has listened to this build and no DAW has
run it. It changes neither the selector, nor the voices, nor any saved setting.

## What changed

- **`src/Resampler.h`** — a windowed-sinc polyphase converter. Positions are exact integers, so it neither drifts nor depends on how
  samples are grouped. 80 taps at the lower of the two rates, Kaiser (88 dB), −6 dB at 0.485 of that rate (since R7: 0.475 at 44.1 kHz, 0.4652 at 88.2 kHz and up, [RP-21](RP-21-INVESTIGATION.md)). No allocation after
  `prepare`.
- **`src/RingsPath.h`** — Rings at 48 kHz at any device rate: input converter, Rings in its 24-sample blocks, output converter. At
  48 kHz there are no converters and the output is upstream's. `RingsVoice` no longer knows any other rate (its pitch correction is gone).
- **`src/Engine.h`** — Rings hears the signal at once; dry, the wet of every other voice and REFERENCE wait for it in one six-channel
  delay just before the mix. `Engine::latency()` depends on the sample rate and on nothing else. The delay runs in every voice, so
  no switch moves anything. What runs and what is forgotten is now decided on the engine's 16-sample control clock, not once per host block.
- **`src/Plugin.cpp`** — reports `Engine::latency()` from `prepareToPlay`; bypass is silence (as it already was).
- **`tools/PluginCheck.cpp`** — checks the reported latency, and `au=` loads a *built* AU in its own process under another subtype, so
  intermediate P1-R builds are checked **without installing anything**. `run_plugin_lifecycle_check.sh --built` uses it.

| Device rate | Latency, samples | ms | Of which |
|---|---|---|---|
| 44.1 kHz | 102 | 2.313 | input converter 40, output converter and block 62 |
| 48 kHz | 24 | 0.500 | Rings' block |
| 88.2 kHz | 191 | 2.166 | 74 + 117 |
| 96 kHz | 208 | 2.167 | 80 + 128 |
| 192 kHz | 416 | 2.167 | 160 + 256 |

Both converters are written for WILDBAND from the textbook windowed-sinc method; their figures follow from the two limits they have to meet
(2.5 ms in and out together with Rings' block, −80 dB). No TALORA code was opened or copied for them.

Below 44.1 kHz the same filters take longer (32 kHz: 96 samples, 3.0 ms). Those rates work (their images are in the gate) but are outside the 2.5 ms
the owner accepted for the rates of RP-03.

## Results

`wildband_rings_tests`, 241 checks, 0 failed ([green](evidence/r3-gates-green.txt)). The same file, as it was at `b3487f3`, against the engine and adapter of `p1/r2-random`
behind the new interface: 105 of its 237 fail ([red](evidence/r3-gates-red.txt)).

| Gate | Threshold | Before (`p1/r2-random`) | Now |
|---|---|---|---|
| RP-02 bit-identical to `rings::Part` at 48 kHz | 0 samples differ, 3 models, 60 s, moving controls | 0 of 2 880 000 | 0 of 2 880 000, each model |
| RP-03 third octaves, 100 Hz–10 kHz | 1 dB | up to 21.9 dB | 0.22 dB at worst |
| RP-03 pitch | 5 cents | up to 231 (a peak vanishes) | 0.007 cents at worst |
| RP-03 decay | 5 % | up to 75 % | 0.11 % at worst |
| RP-03 images and aliases **landing at or below 20 kHz** (accepted criterion, note 2) | −80 dB | no converters, none | −93.2 dB at worst, for any input up to the end of the band, at 44.1, 88.2, 96 and 192 kHz |
| RP-03 as first registered, landing above 20 kHz too | −80 dB | none | **not met** ([kept](evidence/r3-rp03-original-criterion.txt)): up to −27.6 dB at 21.9 kHz (44.1 kHz), −42.3 dB at 24.3 kHz (88.2 kHz and up) |
| RP-04 host blocks 1, 16, 24, 64, 511, 1024 | identical, 5 rates | 18 of 25 comparisons differ | 0 samples differ |
| RP-05 Rings' path against the reported latency | 1 sample | dry is not delayed at all | 0.024 samples at worst |
| RP-05 MIX 50 %, 100 Hz–10 kHz | 0.1 dB | comb filter: 6.2 to 9.5 dB | 0.0004 dB |
| RP-05 dry, resonators, DISSOLVE (alone, into the resonators), REFERENCE, and moving between them | exactly the latency | none | 0 samples differ, 5 rates |
| RP-05 18 voice changes, sample by sample, against the aligned sum | −60 dB | −1.7 to −7.7 dB | −144 dB at 48 kHz, −95 dB or better elsewhere |
| RP-05 reported by VST3 and AU, 5 rates, 2 block sizes, after automation of every parameter | the figures above | 0 | the figures above, unmoved |
| RP-09 PANIC in the middle of each of the 36 voice changes, silence in | exact silence | exact silence | exact silence, 5 rates |
| RP-07 allocations with voice changes and PANIC, fresh thread | 0 | 0 | 0 at 44.1 and 96 kHz |

How RP-03 compares is as the plan defines it. Two settings per model (low and high note, structure, brightness, damping, position);
the settings and signals are in `tests/RingsTests.cpp`.

The latency is constant by construction: it is set in `prepare` and nowhere else. The gate exercises that; it does not discover it.

**Do the gates bite?** Fourteen deliberate faults, one at a time: thirteen fail (dry, wet or reference not delayed; delay or converters
not cleared by reset; half-length filter; gain 1.001 or converters left in at 48 kHz; Rings told the device rate; Rings fed the delayed signal; housekeeping per
host block; a wrong phase step; latency one sample short). The fourteenth, *one sample longer*, passes the engine gates, rightly: everything stays aligned and reported
as it is. `PluginCheck` pins the five figures (not run with this fault in).

AddressSanitizer and UndefinedBehaviorSanitizer over the whole gate file: no report (the malloc-counter control cannot work under ASan and says so). ThreadSanitizer
on two instances (R2's test): 0 reports.

**Existing suites, on a clean build of `b3487f3`:** engine tests 990, 0 failed; ctest 5 of 5; tuner 28; RECEIVE 28 in process and 52 on the built VST3 and AU; general
headless check of the built VST3 and AU 54; none failed. The DEPTH window check was built, not run: nothing of it changed. `auval` needs an installed AU and was not run: no P1-R build is installed before it is authorised.

**Cost** of `Engine::process`, blocks of 32, this machine, best of five, ns per sample, before → now: 48 kHz modal 118 → 119, sympathetic 137 → 128, string 103 → 99; 96 kHz 117 → 133,
129 → 137, 97 → 122; original resonators unchanged. 137 ns is 1.3 % of a 96 kHz sample. Callback timing on a device with the radio live is RP-16, at R7.

## Above 20 kHz: measured, not assumed harmless

The output of the three models at 48 kHz, 180 settings each at the top of PITCH, excited by white noise and by the synthesized tuner static; the setting with the most above 22.05 kHz, dB below its own output up to 20 kHz
(`wildband_rings_tests`, "RP-03 (review)"). "Through the clip" is the one nonlinear stage after Rings today, the output safety clip, at full scale: what it makes of alias and image, and of everything above 20 kHz, below 19.5 kHz, against the
same signal without them.

| Model, excitation | 20–24 kHz | 22.05–24 kHz (worst; mean) | Its alias at 44.1 kHz, 20–22.05 kHz | The same at or below 20 kHz | Image at 96 kHz, above 24 kHz | Through the clip: alias and image | Through the clip: everything above 20 kHz |
|---|---|---|---|---|---|---|---|
| Modal, white | −13.6 | −34.1; −72.6 | −66.7 | −131.8 | −100.5 | −75.4 | −47.9 |
| Modal, static | −26.7 | −37.8; −81.3 | −92.7 | −144.6 | −59.6 | −70.3 | −42.0 |
| Sympathetic, white | −34.8 | −45.7; −79.6 | −79.9 | −143.0 | −77.9 | −87.4 | −45.2 |
| Sympathetic, static | −50.0 | −59.9; −95.2 | −92.5 | −157.5 | −91.3 | −101.7 | −61.2 |
| String, white | −28.2 | −37.6; −84.0 | −64.5 | −136.2 | −80.3 | −74.8 | −40.3 |
| String, static | −30.7 | −40.3; −92.3 | −67.7 | −139.3 | −87.1 | −76.6 | −41.0 |

Established: Rings does put sound above 20 kHz, at bright, high settings as little as 13.6 dB below the rest. What the converters fold at or below 20 kHz from it is under −131 dB. **What the safety clip then makes of the alias and image is
up to −70 dB below 19.5 kHz at full scale, so "ultrasonic" does not mean "inaudible" once anything nonlinear follows,** and the instrument will have more of it (Korupt, ROOM, feedback, patches). The larger last column is mostly Rings' own
genuine sound above 20 kHz, not an artefact; no filter removes it, and it is there at 48 kHz too. Tuner static at 88.2 kHz and up, the input side: −57 dB above 20 kHz in Rings' input, −120 dB or better at or below it.

Not established: the same through the processors that do not exist yet. Hence RP-21 (below), at the integration of each nonlinear or time-varying processor.

## Acceptance (technical review, 2026-11-30) and what stays open

Accepted for R3's scope: native 48 kHz parity, sample-rate adaptation, alignment, reported latency, block invariance, the comparisons with the frozen engine restated for the latency, and RP-03's criterion as in note 2.

| Outstanding | Goes to |
|---|---|
| Ultrasonic output of the three models | Done above |
| Audible-band consequences with nonlinear and time-varying processors, against band-limited references; targeted filtering only if that evidence warrants it | **RP-21** ([investigation and proposed criterion](RP-21-INVESTIGATION.md)): the output clip now; DISSOLVE at R6; ROOM at its qualification; Korupt before any integration (issue #2) |
| MIX and LEVEL against the delayed audio; control timing across voices | **RP-22**: R4 |
| Real-host automation and latency compensation; installed AU and `auval` | R8 |
| Listening | R6, R7 |
| Device callback timing | RP-16, R7 |

## Two failures of method, kept on record

**A failing check was reported as passing.** On 2026-11-30 a background run of the RECEIVE lifecycle suite ended in `grep`, whose status hid the suite's: RX-25 had failed for the AU. It was found by an advisor's review before the PR was opened, and its cause
was in the check, not the product: a saved AU state names its subtype, and the built AU is loaded under another, so the restore was refused (`PluginCheck` now gives the fixture that subtype). Every suite was run again on the clean commit, each with its own
exit status. **The spectral test was narrowed after it failed** (note 2). Since the review, no acceptance criterion changes after a failure without explicit review.

## Tests restated, and why that is not a weakening

AT-01, ST-02 and CT-01 compare with the frozen P0 engine, which has no latency. They demanded the same samples; they now demand exact silence for `latency()`
samples and then the same samples, bit for bit. ST-04's reported difference from P0 is taken over the same shift. Their input lengths are now whole numbers of
their blocks. The count is the same, 990, and AT-01 additionally requires that at least 35 of its 36 runs are not silent (the other has LEVEL at 0.03). The delay sits after the voices and before the mix
**because** of these tests: delaying the input instead would move the radio followers against the audio they modulate, and no shift would restore parity.

## For the reviewer

1. **When a control lands.** PITCH, SHAPE, TONE, FEEDBACK, DRIFT and the modulation inputs act before the delay, with the audio they belong to. In Rings they take effect at
   the next 24-sample block: at 48 kHz that is as today; elsewhere up to 0.9 ms later than in the other voices, because the block's audio is that much older. MIX, LEVEL,
   ENGINE/DRY/REFERENCE and the voice fade act at the output: with the hands there is no added delay, and against a host's automation they are early by the latency (0.5 to 2.3 ms).
2. **RP-03's image and alias limit: an explicit, reviewed trade-off** between ultrasonic rejection and latency. *Registered:* below −80 dB, no band named. **That criterion is not met and
   stays recorded as failed** ([measurements and history](evidence/r3-rp03-original-criterion.txt), including how the test was narrowed prematurely). *Accepted by the review:* unwanted images and aliases landing at or
   below 20 kHz, within the representable band of each agreed rate (44.1, 48, 88.2, 96, 192 kHz), stay below −80 dB; the whole spectrum, transition band included, keeps being measured and reported. The resampler
   architecture and the 2.5 ms budget stay; a longer filter only for ultrasonic rejection is not built (it would take 142 samples, 3.2 ms, at 44.1 kHz; computed). **Correction, 2026-11-30:** a longer filter was not the only alternative; a lower filter centre meets the registered criterion with no latency, at the price of response above 19.5 kHz at 44.1 kHz ([investigation](RP-21-INVESTIGATION.md)). The review decided without knowing that. **And a figure:** the strongest alias above 20 kHz on a 44.1 kHz device is −22.8 dB, not −27.6: the sweep used then had steps of 250 Hz, a sweep every 125 Hz finds more. At or below 20 kHz it stays −93.2 dB, so the accepted criterion is not affected. **Decided since** (review of PR #35): after the owner's R6 listening the converters take a lower centre, 0.475 at 44.1 kHz and 0.4652 at 88.2 kHz and up, at the same latency; everything above in this note stays as the record of how it was reached. At 32 kHz, not an agreed rate, the criterion would hold up to 14.5 kHz
   and not up to its 16. From here on no acceptance criterion changes after a failure without an explicit review.
3. **The standalone is later too,** by the same figures, in every voice; nobody has judged it by ear.
4. **Every path pays, always.** With the original resonators selected nothing needs the delay. It runs anyway, so that the latency a host is told never changes.
5. **Not in R3:** a model switch still cuts the tail (R4), DISSOLVE before and after Rings (R5), output placement and balance (R5), audition (R6), device timing (R7).
6. **A defect found on the way:** today's engine is not block-size independent after a voice change. It decided once per host block when a faded voice stops, so up to 8 % of samples differed, by at
   most 1.4e-6, between host block sizes. RP-04 found it; the fix is the control-clock change above. The installed builds have it; at that size it needs no action.

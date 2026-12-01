# WILDBAND — P1-R R3: Rings at 48 kHz, resamplers, alignment, reported latency

**For technical review.** Branch `p1/r3-48k`, on `p1/r2-random`. Gates: RP-02, RP-03, RP-04, RP-05 of
[the plan](RINGS-PRODUCTION-PLAN.md), and the parts of RP-07 and RP-09 they touch. Nobody has listened to this build and no DAW has
run it. It changes neither the selector, nor the voices, nor any saved setting.

## What changed

- **`src/Resampler.h`** — a windowed-sinc polyphase converter. Positions are exact integers, so it neither drifts nor depends on how
  samples are grouped. 80 taps at the lower of the two rates, Kaiser (88 dB), −6 dB at 0.485 of that rate. No allocation after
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

`wildband_rings_tests`, 237 checks, 0 failed ([green](evidence/r3-gates-green.txt)). The same file against the engine and adapter of `p1/r2-random`
behind the new interface: 105 of 237 fail ([red](evidence/r3-gates-red.txt)).

| Gate | Threshold | Before (`p1/r2-random`) | Now |
|---|---|---|---|
| RP-02 bit-identical to `rings::Part` at 48 kHz | 0 samples differ, 3 models, 60 s, moving controls | 0 of 2 880 000 | 0 of 2 880 000, each model |
| RP-03 third octaves, 100 Hz–10 kHz | 1 dB | up to 21.9 dB | 0.22 dB at worst |
| RP-03 pitch | 5 cents | up to 231 (a peak vanishes) | 0.007 cents at worst |
| RP-03 decay | 5 % | up to 75 % | 0.11 % at worst |
| RP-03 images and aliases **landing at or below 20 kHz** (see note 2) | −80 dB | no converters, none | −93.2 dB at worst, for any input up to the end of the band, 4 rates and 3 unusual ones |
| RP-03 the same, landing above 20 kHz | −80 dB as written | none | **not met**: up to −27.6 dB at 21.9 kHz (44.1 kHz), −42.3 dB at 24.3 kHz (88.2 kHz and up) |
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

## Tests restated, and why that is not a weakening

AT-01, ST-02 and CT-01 compare with the frozen P0 engine, which has no latency. They demanded the same samples; they now demand exact silence for `latency()`
samples and then the same samples, bit for bit. ST-04's reported difference from P0 is taken over the same shift. Their input lengths are now whole numbers of
their blocks. The count is the same, 990, and AT-01 additionally requires that at least 35 of its 36 runs are not silent (the other has LEVEL at 0.03). The delay sits after the voices and before the mix
**because** of these tests: delaying the input instead would move the radio followers against the audio they modulate, and no shift would restore parity.

## For the reviewer

1. **When a control lands.** PITCH, SHAPE, TONE, FEEDBACK, DRIFT and the modulation inputs act before the delay, with the audio they belong to. In Rings they take effect at
   the next 24-sample block: at 48 kHz that is as today; elsewhere up to 0.9 ms later than in the other voices, because the block's audio is that much older. MIX, LEVEL,
   ENGINE/DRY/REFERENCE and the voice fade act at the output: with the hands there is no added delay, and against a host's automation they are early by the latency (0.5 to 2.3 ms).
2. **RP-03's image and alias limit: a restatement is proposed, not assumed.** As written ("below −80 dB") it is not met in the filters' transition band. My first version of the
   test failed there (an input at 23.1 kHz); I moved its frequencies before thinking it through, and the sweep that replaces it shows the whole picture: every 250 Hz up to the end of the band,
   everything that lands at or below 20 kHz is under −93 dB. Above 20 kHz the strongest is −27.6 dB at 21.9 kHz on a 44.1 kHz device (from 22.25 kHz in Rings' own output, where Rings has next to
   nothing, unmeasured) and −42.3 dB at 24.3 kHz at 88.2 kHz and up (from 23.75 kHz at the input: streams rarely reach it, the synthesized tuner static does). **Proposed:** "below −80 dB for whatever lands at or
   below 20 kHz; the transition band is reported". **The alternative** is a longer filter: at 44.1 kHz the transition would have to shrink from 3.1 kHz to 2.05 kHz (20.0 to 22.05), so 120 taps instead of 80 and
   142 samples of latency, 3.2 ms, past the 2.5 ms that was accepted (computed, not built).
3. **The standalone is later too,** by the same figures, in every voice; nobody has judged it by ear.
4. **Every path pays, always.** With the original resonators selected nothing needs the delay. It runs anyway, so that the latency a host is told never changes.
5. **Not in R3:** a model switch still cuts the tail (R4), DISSOLVE before and after Rings (R5), output placement and balance (R5), audition (R6), device timing (R7).
6. **A defect found on the way:** today's engine is not block-size independent after a voice change. It decided once per host block when a faded voice stops, so up to 8 % of samples differed, by at
   most 1.4e-6, between host block sizes. RP-04 found it; the fix is the control-clock change above. The installed builds have it; at that size it needs no action.

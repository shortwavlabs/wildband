# WILDBAND — P1-R R5: models, tails, MODEL, state 2, host reset

Branch `p1/r5-model`, on `p1/r4-engine`. [Plan](RINGS-PRODUCTION-PLAN.md) sections 5, 6, 8 and 11. A draft: not merged, not installed, not listened to.

## What changed

- **`src/RingsModels.h`** — two Rings engines. Changing the model starts the new one on the resting engine, crosses the excitation over in 10 ms, and lets the old one ring out with nothing coming in, following the
  controls, until it is 60 dB below its level at the switch; after 8 s it is faded over 1 s. A switch during a ring-out fades the older tail over 20 ms first: at most one tail. `RingsPath` runs it between the converters.
- **MODEL**, the eleventh host parameter: three steps, version hint 2, last in both formats. State version 2 carries it; a state without it loads the first model with its ten knobs; a model out of range loads the first.
- **Host `reset()`** sets one atomic flag; the next block clears every sound (both engines and their random words, the converters, the delay, DISSOLVE, switching envelopes, REFERENCE) without a lock. RECEIVE, the stream and the receiver's buffer are
  not touched. PANIC is as before: that, RECEIVE off, and the static muted.
- **Temporary selectors** only: a list in the standalone's top row and in the plugin's panel. Names are descriptive and provisional ("modal", "sympathetic strings", "inharmonic string"); no Mutable Instruments name is on a panel.
- **`WILDBAND_TEST_INPUT`**, inert unless set, puts a fixed signal in the radio's place, so that the shells can be compared without a live station.
- `tools/SettingsCheck.cpp`, `tools/PluginCheck.cpp`, `tools/ReceiveCheck.cpp`: the checks below.

## Results

| Gate | Result |
|---|---|
| RP-08, six pairs, silent input | No step; the old tail 0.000 dB from itself without the switch until 55 dB down (modal 1.0 s, string 2.0 s) or 8 s (sympathetic). Red on one engine: the tail is gone (24 to 182 dB), step up to 0.165 |
| RP-08, six pairs while a broadcast plays | Output equals the two engines with the crossed excitation, sample for sample, for a second |
| RP-08, 100 Hz tone through the whole engine, a second apart and every 50 ms, with and without DISSOLVE before it | No step above 0.03 (red: 0.048 to 0.072) |
| RP-08, longer than 8 s; older tail | −6.02 dB half way through the second, then nothing; the older tail gone 20 ms after the second switch, without a step |
| RP-09, PANIC in each of 81 changes of model and DISSOLVE, then further changes: 5 rates | Exact silence |
| RP-09, host reset during a tail, 11 ms into a model switch made through MODEL, from another thread | Exact silence; RECEIVE still on; PANIC still turns it off. (The first version of the second case set the instrument's model, which the host parameter overwrites: it switched nothing and proved nothing. It now checks that the model changed) |
| RP-11 | The ten IDs, order and defaults equal those read from the 7cb9a55 bundles; MODEL last; automation of all eleven recorded and replayed: same samples |
| RP-12, plugin | `au.state` and `vst3.state` of 7cb9a55: ten knobs, first model even when another was selected; state 2 round-trips |
| RP-12, backwards | The 7cb9a55 VST3 and the installed 7cb9a55 AU load a version-2 state: all ten knobs, MODEL ignored (for the AU the state's subtype set back, since the new AU was loaded under another) |
| RP-12, standalone | `standalone.settings` of 7cb9a55 in the real `MainComponent`: knobs (LEVEL excepted: capped and muted there by design), maps, notes, STRIKE response, seven cables, six depths, stations; LAB voice 4, 0, 2, 5 → model 1, 0, 0, 2 and DISSOLVE 0, 0, 2, 0. 24 checks |
| RP-15 | VST3 and AU give the engine's own samples: 6 s, every parameter and MODEL automated, 44.1, 48 and 96 kHz, 0 differ |
| RP-02 to RP-07, RP-22 | Still pass: 308 checks in `wildband_rings_tests`, 992 in `wildband_tests` |
| Seven deliberate faults | All caught; two only after the gate was strengthened (a tail ending at −40 dB; an engine `reset()` forgot) |
| Cost, 32 samples at 96 kHz, this machine | sympathetic steady: mean 3.2 µs, 99.9 % 9 µs; a model switch every 0.5 s, so always with a tail: mean 3.8 µs, 99.9 % 12 µs, of 333 µs. Device timing is RP-16, R7 |

## Where RP-19 (stereo and mono) goes

R3's record promised the output balance for R5. It is **not** in R5: the dropout in the modal model's right channel with DRIFT centred is still there. It goes into R6, where the alternatives can be heard (owner decision 7).

## For review

1. **One measurement was wrong and was replaced after it failed.** The first version of RP-08 measured the steepest sample-to-sample step on a broadcast, against the steepest without a switch plus 0.03; it gave 0.709 and 0.820 against 0.641.
   Two loud, noisy sounds at once are steeper than one, so it measured loudness, not a step. The criterion (no step above 0.03) is unchanged; it is now measured with a tone through the whole engine, as RG-07 always did, and the broadcast case is
   checked by sample identity with the two engines alone, which is stricter. The old figures are kept here and in [the red evidence](evidence/r5-switching-red.txt). **Review, 2026-11-30: the revised measurement is accepted;** the failed measurements and this explanation stay.
2. **Going back to a model whose tail still rings** fades that tail over 20 ms and starts afresh, as the plan says. Reviving it instead would be possible and is not done.
3. **Two sounds at once can be louder** than either, for the length of a tail, until the output's safety clip. By ear at R6 or R7.
4. MODEL is taken once per host block, like every host parameter here.

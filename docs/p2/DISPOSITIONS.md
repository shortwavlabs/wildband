# Step 2d: the disposition matrix (A56)

Registered in [ROUTING.md §16.9](ROUTING.md) before any assertion changed. One row for each of the 62 failing lines of A54's full run (the latest full run when the owner asked for this matrix: [A54-failing-lines.txt](evidence/A54-failing-lines.txt)). Each row gives its status now and its disposition. The evidence:
- [A56-matrix-evidence.txt](evidence/A56-matrix-evidence.txt): A56's full run at `9e6f869`, the report lines, RD12's clamp, the ±16 experiment, RT-24f's swap back, and D7's profiles over time;
- [A56-renders.txt](evidence/A56-renders.txt): the full run after RT-24f's fix at `4a538da`, D7 again, the Q5 versions, D2, D4, the sensitivity experiment and the listening pack.

Nothing here re-baselines or restates a criterion without the owner's R3 decision (A57 granted RT-01's six rounding-level rows and the restatements of RP-05, RT-24b, RT-24f and RT-38), and nothing changes a sealed candidate. Every line still red stays red, with its evidence, until the owner decides.

## 1. Summary

**Status at A57's final full run** (ctest at `c74b139`, every test and window target built at this revision; [A57-final-ctest.txt](evidence/A57-final-ctest.txt)): **30 of the 62 lines fail; 32 pass.** No line fails that did not before. By group:

| Group | Lines | Class at A57 | Status | Needs (section 6) |
|---|---|---|---|---|
| G1 RP-05's transitions | 5 | restated (R3 granted); 88.2 kHz: its mechanism MEASURED (D3's restart of DISSOLVE A), whether a regression **unresolved** | 4 pass; **88.2 kHz red (−58.9 dB)** | item 14 |
| G2 RQ-01 | 8 | numerical difference, MEASURED | red | item 11 |
| G3 KI-01 | 3 | numerical difference, MEASURED | red | item 11 |
| G4 LI-01 | 15 | numerical difference, MEASURED; RD12's clamp, an intentional architectural change not yet accepted | red | items 10 and 12 |
| G5 RT-01, rounding-level | 6 | numerical difference, re-baselined (R3 granted) | **pass** | done |
| G6 RT-01, changes in sound | 3 | intentional architectural change, MEASURED (row 10 against A51's engine) | red | item 13 |
| G7 RT-24b | 1 | restated (R3 granted) | **pass** | done |
| G8 RT-24f | 1 | actual regression, fixed; restated (R3 granted) | **pass** | done |
| G9 RT-38 | 2 | restated (R3 granted) | **pass** | done |
| G10 fixed since A54 | 18 | as A56 | pass | done |

**Actual product regressions found:** RT-24f's (A56) and LOOP's start (A57), the same mechanism, both fixed test-first. **Unresolved: one line,** RP-05 at 88.2 kHz (G1). Its mechanism in this engine is MEASURED; that the old engine avoided it is only INFERRED, so a regression is not excluded. DISSOLVE A's step from exact silence is present at all five rates; only the −60 dB breach is specific to 88.2 kHz. Every other red line's cause is MEASURED, and none is a regression.

**A56's status, for the record** (full ctest at `4a538da`): 44 of the 62 lines failed, and 18 passed since A54. The table below it, and its "owner's six classes", are A56's.

| Group | Lines | Class | Status | Needs |
|---|---|---|---|---|
| G1 RP-05's transitions | 5 | stale harness | red | R3 (restatement); **RP-05's transition property unverified since Stage 2** |
| G2 RQ-01 | 8 | numerical difference (MEASURED against the historical engine, A57) | red | R3 re-baseline (recommended), historical digests kept |
| G3 KI-01 | 3 | numerical difference (MEASURED, A57) | red | as G2 |
| G4 LI-01 | 15 | numerical difference (MEASURED, A57); intentional architectural change (RD12's clamp: the only change in sound, 20 renders) | red | R3 on RD12, and musical acceptance; as G2 for the rest |
| G5 RT-01, rounding-level | 6 | numerical difference | red | R3 (re-baseline; the oracle kept) |
| G6 RT-01, changes in sound | 3 | intentional architectural change (rows 5 and 6; row 10 MEASURED against A51's engine, A57) | red | musical acceptance, then R3 |
| G7 RT-24b | 1 | obsolete requirement | red | R3 |
| G8 RT-24f | 1 | **actual regression, fixed**; the remainder an intentional architectural change | red (1.34 ×, was 1.54 ×) | R3 for the remainder |
| G9 RT-38 | 2 | numerical difference (an ill-posed measure) | red | R3 |
| G10 fixed since A54 | 18 | stale harness (14), obsolete requirement (4) | pass | done (A31's: R3 granted) |

**The actual product regression found: RT-24f.** A processor heard again after a plan change started at full level in one sample. It is fixed test-first (G8). No other row is a product regression: each other cause is measured as a harness, a requirement or a numerical difference, or is left unresolved where it cannot be measured here.

**The owner's six classes, counted by line:** stale harness 19 (G1, and 14 of G10); obsolete requirement 5 (G7, and A31's 4); numerical difference 8 (G5, G9); intentional architectural change 2 (G6's rows 5 and 6), plus RT-24f's remainder; actual regression 1 (RT-24f, fixed); unresolved 27 (G2, G3, G4, and G6's row 10; G4 also carries RD12's clamp). *(Corrected after `b5757bb`, which counted row 10 as intentional: section 3.)*

**A57, after the historical measurements** (ROUTING.md §16.10): none of G2, G3, G4 or G6's row 10 is unresolved any longer.
- G2 and G3 (11 lines) are numerical differences, MEASURED.
- G4's 15 lines carry numerical differences, MEASURED, and RD12's clamp (an intentional architectural change, not yet accepted).
- Row 10 is an intentional architectural change, MEASURED at 48 kHz to 4.1 s.


## Table 1. The 62 lines

Lines 1 to 44 are A56's failing lines in its order; 45 to 62 are A54's lines that pass since. Each line's full text is in the evidence files.

| # | Suite | Failing line at A54 (shortened) | Group | Class | Now (A57's final run, `c74b139`) | Needs |
|---|---|---|---|---|---|---|
| 1 | rings | 44.1 kHz: through 18 changes of model and DISSOLVE, sample by sample against what alignment demands: NOT EVALUABLE, it reads the voice's removed in... | G1 | stale harness | passes (restated, A57) | done (R3 granted, A57) |
| 2 | rings | 48.0 kHz: through 18 changes of model and DISSOLVE, sample by sample against what alignment demands: NOT EVALUABLE, it reads the voice's removed in... | G1 | stale harness | passes (restated, A57) | done (R3 granted, A57) |
| 3 | rings | 88.2 kHz: through 18 changes of model and DISSOLVE, sample by sample against what alignment demands: NOT EVALUABLE, it reads the voice's removed in... | G1 | stale harness, restated; the remaining failure: its mechanism MEASURED (D3's restart of DISSOLVE A), whether a regression unresolved | fails: VOICE WET −58.9 dB against −60 (restated, A57) | the owner (§6, item 14) |
| 4 | rings | 96.0 kHz: through 18 changes of model and DISSOLVE, sample by sample against what alignment demands: NOT EVALUABLE, it reads the voice's removed in... | G1 | stale harness | passes (restated, A57) | done (R3 granted, A57) |
| 5 | rings | 192.0 kHz: through 18 changes of model and DISSOLVE, sample by sample against what alignment demands: NOT EVALUABLE, it reads the voice's removed i... | G1 | stale harness | passes (restated, A57) | done (R3 granted, A57) |
| 6 | room_section | RQ-01 at 44100 Hz: 14 of 17 renders identical to the baseline's | G2 | numerical difference (MEASURED against the historical engine, A57) | fails, as at A56 | R3 re-baseline, the historical digests kept (§6, item 11) |
| 7 | room_section | RQ-01 at 44100 Hz, ROOM off with its controls moving and CLEAR pressed: 14 of 17 identical | G2 | numerical difference (MEASURED against the historical engine, A57) | fails, as at A56 | R3 re-baseline, the historical digests kept (§6, item 11) |
| 8 | room_section | RQ-01 at 48000 Hz: 14 of 17 renders identical to the baseline's | G2 | numerical difference (MEASURED against the historical engine, A57) | fails, as at A56 | R3 re-baseline, the historical digests kept (§6, item 11) |
| 9 | room_section | RQ-01 at 48000 Hz, ROOM off with its controls moving and CLEAR pressed: 14 of 17 identical | G2 | numerical difference (MEASURED against the historical engine, A57) | fails, as at A56 | R3 re-baseline, the historical digests kept (§6, item 11) |
| 10 | room_section | RQ-01 at 96000 Hz: 14 of 17 renders identical to the baseline's | G2 | numerical difference (MEASURED against the historical engine, A57) | fails, as at A56 | R3 re-baseline, the historical digests kept (§6, item 11) |
| 11 | room_section | RQ-01 at 96000 Hz, ROOM off with its controls moving and CLEAR pressed: 14 of 17 identical | G2 | numerical difference (MEASURED against the historical engine, A57) | fails, as at A56 | R3 re-baseline, the historical digests kept (§6, item 11) |
| 12 | room_section | RQ-01 at 192000 Hz: 14 of 17 renders identical to the baseline's | G2 | numerical difference (MEASURED against the historical engine, A57) | fails, as at A56 | R3 re-baseline, the historical digests kept (§6, item 11) |
| 13 | room_section | RQ-01 at 192000 Hz, ROOM off with its controls moving and CLEAR pressed: 14 of 17 identical | G2 | numerical difference (MEASURED against the historical engine, A57) | fails, as at A56 | R3 re-baseline, the historical digests kept (§6, item 11) |
| 14 | korupt_integration | KI-01 at 44100 Hz: 15 of 34 renders (ROOM off and on) identical to the engine before KORUPT | G3 | numerical difference (MEASURED against the historical engine, A57) | fails, as at A56 | R3 re-baseline, the historical digests kept (§6, item 11) |
| 15 | korupt_integration | KI-01 at 48000 Hz: 15 of 34 renders (ROOM off and on) identical to the engine before KORUPT | G3 | numerical difference (MEASURED against the historical engine, A57) | fails, as at A56 | R3 re-baseline, the historical digests kept (§6, item 11) |
| 16 | korupt_integration | KI-01 at 96000 Hz: 15 of 34 renders (ROOM off and on) identical to the engine before KORUPT | G3 | numerical difference (MEASURED against the historical engine, A57) | fails, as at A56 | R3 re-baseline, the historical digests kept (§6, item 11) |
| 17 | loop_integration | LI-01 at 44100 Hz: 27 of 68 renders (ROOM and KORUPT off and on) identical to the engine before LOOP, whole, with PANIC, and from PANIC on | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 18 | loop_integration | LI-01 at 48000 Hz: 28 of 68 renders (ROOM and KORUPT off and on) identical to the engine before LOOP, whole, with PANIC, and from PANIC on | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 19 | loop_integration | LI-01 at 96000 Hz: 27 of 68 renders (ROOM and KORUPT off and on) identical to the engine before LOOP, whole, with PANIC, and from PANIC on | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 20 | loop_integration | LI-01 at 44100 Hz, of 68: 27 CAPTURE, then CLEAR while capturing: the engine before LOOP, whole | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 21 | loop_integration | LI-01 at 44100 Hz, of 68: 27 CAPTURE, then PANIC while capturing: the engine before LOOP with PANIC, whole | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 22 | loop_integration | LI-01 at 44100 Hz, of 68: 29 a loop heard (68 changed the output), then PANIC: from PANIC on, the engine before LOOP | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 23 | loop_integration | LI-01 at 44100 Hz, of 68: 29 a loop heard, then CLEAR, then PANIC: from PANIC on, the engine before LOOP | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 24 | loop_integration | LI-01 at 48000 Hz, of 68: 28 CAPTURE, then CLEAR while capturing: the engine before LOOP, whole | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 25 | loop_integration | LI-01 at 48000 Hz, of 68: 28 CAPTURE, then PANIC while capturing: the engine before LOOP with PANIC, whole | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 26 | loop_integration | LI-01 at 48000 Hz, of 68: 29 a loop heard (68 changed the output), then PANIC: from PANIC on, the engine before LOOP | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 27 | loop_integration | LI-01 at 48000 Hz, of 68: 29 a loop heard, then CLEAR, then PANIC: from PANIC on, the engine before LOOP | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 28 | loop_integration | LI-01 at 96000 Hz, of 68: 27 CAPTURE, then CLEAR while capturing: the engine before LOOP, whole | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 29 | loop_integration | LI-01 at 96000 Hz, of 68: 27 CAPTURE, then PANIC while capturing: the engine before LOOP with PANIC, whole | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 30 | loop_integration | LI-01 at 96000 Hz, of 68: 29 a loop heard (68 changed the output), then PANIC: from PANIC on, the engine before LOOP | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 31 | loop_integration | LI-01 at 96000 Hz, of 68: 29 a loop heard, then CLEAR, then PANIC: from PANIC on, the engine before LOOP | G4 | numerical difference (MEASURED, A57); RD12's clamp: intentional architectural change, not yet accepted | fails, as at A56 | RD12 first, then R3 re-baseline (§6, items 10 and 12) |
| 32 | routing | RT-01 LOOP: every sample as before the routing (0 of 3 rates) | G5 | numerical difference | passes (re-baselined, A57; the oracle kept) | done (R3 granted, A57) |
| 33 | routing | RT-01 LOOP, ROOM on: every sample as before the routing (0 of 3 rates) | G5 | numerical difference | passes (re-baselined, A57; the oracle kept) | done (R3 granted, A57) |
| 34 | routing | RT-01 LOOP, KORUPT on: every sample as before the routing (0 of 3 rates) | G5 | numerical difference | passes (re-baselined, A57; the oracle kept) | done (R3 granted, A57) |
| 35 | routing | RT-01 LOOP, ROOM and KORUPT on: every sample as before the routing (0 of 3 rates) | G5 | numerical difference | passes (re-baselined, A57; the oracle kept) | done (R3 granted, A57) |
| 36 | routing | RT-01 LOOP, DRY: every sample as before the routing (0 of 3 rates) | G5 | numerical difference | passes (re-baselined, A57; the oracle kept) | done (R3 granted, A57) |
| 37 | routing | RT-01 a swap to LOCAL and back: every sample as before the routing (0 of 3 rates) | G6 | intentional architectural change (MEASURED) | fails, as at A56 | musical acceptance, then R3 (§6, item 13) |
| 38 | routing | RT-01 a swap to LOCAL and back, ROOM and KORUPT on: every sample as before the routing (0 of 3 rates) | G6 | intentional architectural change (MEASURED) | fails, as at A56 | musical acceptance, then R3 (§6, item 13) |
| 39 | routing | RT-01 other control cables: every sample as before the routing (0 of 3 rates) | G5 | numerical difference | passes (re-baselined, A57; the oracle kept) | done (R3 granted, A57) |
| 40 | routing | RT-01 DISSOLVE's places, the mode, KORUPT and ROOM switched: every sample as before the routing (0 of 3 rates) | G6 | intentional architectural change (MEASURED against A51's engine, A57) | fails, as at A56 | musical acceptance, then R3 (§6, item 13) |
| 41 | routing | RT-24b LOCAL alone into MASTER IN: the master is the ceiling of 2 LEVEL^2 LOCAL from its first sample (0 samples differ); MIX OUT unchanged | G7 | obsolete requirement | passes (restated, A57) | done (R3 granted, A57) |
| 42 | routing | RT-24f MASTER IN's normal swapped live for LOCAL and back: RT-08's bounds (step 0.0102 against 0.0105 (0.97 x), envelope +0.00 dB; step 0.0180 agai... | G8 | actual regression (fixed); the remainder: intentional architectural change | passes (restated, A57) | done (R3 granted, A57) |
| 43 | routing | RT-38 an impulse from LOCAL through the resonator into channel 2: first heard 22 samples later, from the latency (102) and before twice it at 44.1 kHz | G9 | numerical difference | passes (restated, A57) | done (R3 granted, A57) |
| 44 | routing | RT-38 an impulse from LOCAL through the resonator into channel 2: first heard 51 samples later, from the latency (208) and before twice it at 96.0 kHz | G9 | numerical difference | passes (restated, A57) | done (R3 granted, A57) |
| 45 | routing | RT-03 DISSOLVE: LOCAL into four inputs at once, the same samples as with that cable alone | G10 | stale harness | passes | none (setup restated, registered) |
| 46 | routing | RT-02 ROOM's FILTER, DELAY and REVERB: each through a cable, the samples of ROOM's section driven directly | G10 | stale harness | passes | none (setup restated, registered) |
| 47 | routing | A31 KORUPT in the voice: its four patch outputs exactly the trim times the untrimmed ones (192000 samples not; largest | G10 | obsolete requirement | passes | R3, granted (Q5) |
| 48 | routing | A31 KORUPT in the voice, VINTAGE: its four patch outputs exactly the trim times the untrimmed ones (192000 samples not | G10 | obsolete requirement | passes | R3, granted (Q5) |
| 49 | routing | A31 KORUPT out of it: its four patch outputs exactly the trim times the untrimmed ones (192000 samples not; largest un | G10 | obsolete requirement | passes | R3, granted (Q5) |
| 50 | routing | A31 KORUPT out of it, VINTAGE: its four patch outputs exactly the trim times the untrimmed ones (192000 samples not; l | G10 | obsolete requirement | passes | R3, granted (Q5) |
| 51 | routing | RT-08a switching, development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks, KORUPT on: 84 measures (in | G10 | stale harness | passes | none (setup restated, registered) |
| 52 | routing | RT-08b gain, development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks, KORUPT on: 58 envelopes at the | G10 | stale harness | passes | none (setup restated, registered) |
| 53 | routing | RT-08a switching, development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks, KORUPT off: 109 measures ( | G10 | stale harness | passes | none (setup restated, registered) |
| 54 | routing | RT-08b gain, development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks, KORUPT off: 58 envelopes at the | G10 | stale harness | passes | none (setup restated, registered) |
| 55 | routing | RT-08a switching, development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks, a second change 3 ms in (t | G10 | stale harness | passes | none (setup restated, registered) |
| 56 | routing | RT-08b gain, development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks, a second change 3 ms in (the fi | G10 | stale harness | passes | none (setup restated, registered) |
| 57 | routing | RT-08a switching, development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks, a second change 3 ms in (t | G10 | stale harness | passes | none (setup restated, registered) |
| 58 | routing | RT-08b gain, development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks, a second change 3 ms in (the fi | G10 | stale harness | passes | none (setup restated, registered) |
| 59 | routing | RT-08a switching, development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks, a second change 7.5 ms in | G10 | stale harness | passes | none (setup restated, registered) |
| 60 | routing | RT-08b gain, development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks, a second change 7.5 ms in (the | G10 | stale harness | passes | none (setup restated, registered) |
| 61 | routing | RT-08a switching, development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks, a second change 7.5 ms in | G10 | stale harness | passes | none (setup restated, registered) |
| 62 | routing | RT-08b gain, development: 1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks, a second change 7.5 ms in (the | G10 | stale harness | passes | none (setup restated, registered) |

## 2. The groups

Each group gives the criterion, the original requirement, the measured failure, the cause with its label, the class, the corrective action, and what it needs from the owner. MEASURED means a run at this revision shows it. INFERRED means it is reasoned from measurements of related cases, named. REPORTED means a commit message or an earlier record says it, not measured here. By §16.9's rule, a row whose cause is not measured is classed **unresolved**, whatever the inference suggests.

### G1. RP-05's transitions (lines 1 to 5; `wildband_rings_tests`)

- **Original requirement** (RINGS-R4.md, RP-05 rewritten for models and DISSOLVE): through 18 changes of model and DISSOLVE's place, the voice's output, sample by sample, within −60 dB of the aligned sum of its parts, at five rates.
- **Measured failure:** the check is `check (false, ...)`, printed NOT EVALUABLE. Its oracle summed the voice's internal parts (`voiceW`, the `Waiting` lines from `xl` to `alone`), which Stage 2 removed when the voice became cables.
- **Cause:** MEASURED (the code, RingsTests.cpp:726). The engine was not tested; the harness cannot run.
- **Class:** stale harness.
- **Action:** a restatement in explicit terms, proposed since A51, not made. Proposed: the same −60 dB, the same 18 changes and five rates, the aligned sum computed from what VOICE WET's and VOICE BLEND's cabled inputs read, through the engine probe (`output (port, side)`), each delayed by `late` where RT-38 says it waits. The other RP-05 lines (latency, the comb, PANIC's silence) pass and are unchanged.
- **Owner:** R3 (the restatement). Until it is made, **RP-05's transition property is unverified since Stage 2.** No musical acceptance. **A57: approved,** with an oracle of its own and two misalignment controls (ROUTING.md §16.10); not qualified until it has run green.
- **A57, restated and run** (`50cf978`; [A57-evidence.txt](evidence/A57-evidence.txt) §6 and §7):
  - **Passes at 44.1, 48, 96 and 192 kHz** (VOICE WET −67.4, −165.4, −65.0 and −61.7 dB). Both misalignment controls are detected at every rate: DRY one sample late (−10.2 to −22.6 dB) and the weights read without their wait (−44.3 to −57.7 dB).
  - **Fails at 88.2 kHz:** VOICE WET at −58.9 dB, so RP-05 is not qualified.
  - **Cause, MEASURED:** at the two changes that bring DISSOLVE before the resonator, DISSOLVE A restarts empty (D3). Its delayed signal then steps in from exact silence, up to half the radio's RMS, and the converters around the resonator band-limit that step.
  - **INFERRED, not measured:** before Stage 2, DISSOLVE A did not rest in this sequence.
  - **Class of the remaining failure: unresolved.** The mechanism in this engine is MEASURED; that the old engine avoided it is INFERRED, so a regression is not excluded. DISSOLVE A's step from exact silence is present at all five rates ([A57-evidence.txt](evidence/A57-evidence.txt) §6); only the −60 dB breach is specific to 88.2 kHz.
  - The owner's: §6, item 14.

### G2. RQ-01 (lines 6 to 13; `wildband_room_section_tests`)

- **Original requirement** (ROOM.md, RQ-01): the engine's output, every model, place and mode, at 44.1, 48, 96 and 192 kHz, identical to digests committed from `488987a` before ROOM's code, with ROOM off; and the same with ROOM's controls moving and CLEAR pressed.
- **Measured failure:** 3 of 17 renders differ at every rate, the same three each time: DISSOLVE instead of the resonator, in each of its three models (modal, sympathetic strings, inharmonic string). The other 14 are identical.
- **Cause:** not measured. MEASURED that it is not RD12's clamp: with the clamp raised to ±16, the same three renders differ (A56 evidence §4). INFERRED rounding-level: D7's `dissolve-1` is `legacyInstrument (1)`, DISSOLVE instead, and is −148 dB re signal against A51's samples (A54-old-to-new.txt §5). It is not these renders: RQ-01 keeps digests, not samples, so its difference cannot be measured at this revision.
- **Class:** unresolved (a numerical difference inferred).
- **Action:** either (a) measure it: render RQ-01's three configurations with the engine at `488987a` and at this revision and compare by §16.3's measures. That needs the historical engine built, which this checkout cannot do without switching branch (no clone or worktree is authorized); or (b) re-baseline the three digests at the four rates, keeping the historical table beside the new one.
- **Owner:** (a) needs authorization for the historical build; (b) is R3. No musical acceptance unless (a) shows a change in sound. **A57: (a) authorized** (one temporary worktree, timeboxed); no re-baseline on inferred differences (ROUTING.md §16.10).
- **A57, measured:** the three configurations at the four rates against `488987a`'s own samples: 12 of 12 rounding-level (−147.8 to −151.9 dB re signal; [A57-historical/rq01.txt](evidence/A57-historical/rq01.txt)). **Class now: numerical difference (MEASURED).** Recommended: (b), the historical table kept. R3, the owner's; still red until then.

### G3. KI-01 (lines 14 to 16; `wildband_korupt_integration_tests`)

- **Original requirement** (KORUPT.md, KR-01 and KI-01): with KORUPT never turned on, every render (every voice and DISSOLVE place, ROOM off and on) bit-identical to the engine before KORUPT, by digest.
- **Measured failure:** 19 of 34 renders differ at each of three rates: RQ-01's three (DISSOLVE instead, ROOM off), and with ROOM on every voice but DRY (16).
- **Cause:** not measured. MEASURED that it is not the clamp (±16, the same 19). INFERRED rounding-level: D7's `rt01-1` and `rt01-3` (ROOM on, by migration) are −130 to −149 dB re signal against A51's samples.
- **Class:** unresolved (a numerical difference inferred).
- **Action and owner:** as G2: a historical measurement (authorization), or a re-baseline keeping the historical digests (R3).
- **A57, measured:** the 19 configurations at the three rates against `e33e4d3`'s samples: 57 of 57 rounding-level (−133.1 to −170.1 dB; [A57-historical/ki01.txt](evidence/A57-historical/ki01.txt)). **Class now: numerical difference (MEASURED).** Recommended: the re-baseline, the historical digests kept (R3).

### G4. LI-01 (lines 17 to 31; `wildband_loop_integration_tests`)

- **Original requirement** (LOOP.md, LI-01): EMPTY or STOPPED is the accepted instrument. Every engine output sample with LOOP never used, after CLEAR's fade, and STOPPED after PANIC, against digests rendered from `f273d37` (68 configurations: every voice and DISSOLVE place, ROOM and KORUPT off and on).
- **Measured failure:** 41, 40 and 41 of 68 renders differ (44.1, 48, 96 kHz). The twelve sub-lines (CAPTURE then CLEAR, PANIC while capturing, a loop heard then PANIC, then CLEAR then PANIC) differ in the same renders.
- **Cause, two parts:**
  - **KI-01's 19, twice** (KORUPT off and on): 38 renders. Not the clamp (±16, still differ). Unresolved, as G3.
  - **RD12's clamp:** MEASURED (A56 evidence §3, the clamped and unclamped renders of each configuration, and §4):
    - **8 renders differ by the clamp alone** (unclamped equals the reference): REFERENCE with KORUPT on, −41 to −52 dB RMS re the render, peak −25 to −27 dBFS; DISSOLVE before the resonator with KORUPT on, −104 to −123 dB. These 8 are identical at ±16.
    - **22 renders differ by both:** DISSOLVE instead with KORUPT on. The clamp's own effect −36 to −44 dB RMS, peak −14 dBFS. VOICE WET's level of 1.39 reaches the second clamp at 5.56 = 4 × 1.39.
    - **KORUPT off:** no clamp effect in any render.
    - The clamp acts on cables that replaced the voice's internal paths: DISSOLVE into VOICE WET's engine input, REFERENCE into its reference input, DISSOLVE into RINGS. RD12 exempted the normals, and A50 removed the normals.
- **Class:** the 38: unresolved (numerical inferred). The clamp's renders: **intentional architectural change**, with an audible effect, at about −40 dB and peaks to −14 dBFS, that no decision has yet accepted.
- **Action:** for the clamp, two options:
  - (a) keep ±4 and accept the change, with listening (the pack's KORUPT group);
  - (b) raise RD12's limit on cable reads (±16 tried: it restores the 8 renders exactly). That changes RT-16's maximum-drive analysis (A24), which must be redone first.
  - For the 38: as G2.
- **Owner:** R3 on RD12, and musical acceptance whichever option. R3 or an authorized measurement for the 38. **A57:** the 38 measured against the historical engine; RD12's limit investigated, production unchanged until an R3 decision (ROUTING.md §16.10).
- **A57, measured** against `f273d37`'s samples ([A57-historical/li01.txt](evidence/A57-historical/li01.txt)), the 42 differing configurations and configuration 0 as the control:
  - unclamped: 114 rounding-level and 15 exact;
  - clamped, as built: 102 rounding-level, 3 exact and 20 changes in sound (configurations 35, 40, 45, 50, 57 and 62 at the three rates, and 52 at 44.1 and 48 kHz, all KORUPT on; −36.1 to −81.5 dB).
  
  **RD12's clamp is LI-01's only change in sound.** Class now: numerical difference (MEASURED), and the clamp an intentional architectural change that no decision has accepted. Recommended: re-baseline all but the 7 configurations RD12 decides (R3); those 7 follow RD12.
- **A57, RD12's limit measured** ([A57-rd12.txt](evidence/A57-rd12.txt)), probe builds only:
  - the 7 configurations against the historical engine: 20 changes in sound at ±4, 10 at 6, none at 8, 12 or 16 (rounding-level or exact);
  - no legitimate read of the corpus reaches 12 (the largest, 8.946); every protection holds at every limit.
  
  **Proposed: 12** (ROUTING.md §16.10). With it, these 7 configurations re-baseline as the rest.
  - **Order (A57):** 30 of LI-01's 204 renders differ between ±4 and 12 (these 7 configurations, and 6 more below hearing). So LI-01's digests should be re-baselined after RD12's decision, at the limit decided. RQ-01's and KI-01's renders were not in the census.

### G5. RT-01, rounding-level (lines 32 to 36 and 39; `wildband_routing_tests`)

- **Original requirement** (RT-01, A5): every sample as before the routing, against the oracle's digests, at three rates. Restated in §16.2: red by design in 9 of 12 configurations, measured against A51's samples by §16.3, re-baselined only on that evidence (R3).
- **Measured failure:** LOOP (plain, ROOM on, KORUPT on, both, DRY) and other control cables: digests differ.
- **Cause:** MEASURED, D7 (A54-old-to-new.txt §5): rounding-level, −102 to −161 dB re signal, no window over −60 dB.
- **Class:** numerical difference.
- **Action:** keep the oracle intact (the owner's words); propose re-baselining these six rows' digests, keeping A51's samples and the oracle's table as history.
- **Owner:** R3. No musical acceptance. **A57: approved for these six rows only,** after D7 again at the final revision, in a table of their own; the oracle kept byte for byte (ROUTING.md §16.10).
- **A57, re-baselined** (`9281b0f`; [A57-rt01.txt](evidence/A57-rt01.txt)):
  - D7 at `7cb0b8f` against A51's samples (90 of 90 as recorded) finds the six rows still rounding-level at all three rates.
  - Their 18 digests are in `tests/RoutingOracleA57.inc`; the oracle is unchanged.
  - The six now pass against the new table and still report 0 of 3 rates against the oracle.

### G6. RT-01, changes in sound (lines 37, 38 and 40)

- **Original requirement:** as G5.
- **Measured failure:** D7 classes rt01-5, rt01-6 and rt01-10 as changes in sound at the three rates. Over time (A56 evidence §6):
  - **rt01-5** (the swap to LOCAL and back): exact until the swap at 2.0 s; −1 to −3 dB at each switch, then decaying.
  - **rt01-6** (the same, ROOM and KORUPT on): rounding until 2.0 s, then persistent; after the swap back, the same level, anti-correlated (section 3's correction).
  - **rt01-10** (DISSOLVE's places, the mode, KORUPT and ROOM switched): rounding until the first move at 0.6 s, then differences that persist between moves (−4 to −20 dB re signal from 1.3 to 3.4 s), not decaying.
- **Cause:** section 3. rt01-5, RD10's transition replacing A2's crossfade (cause B), MEASURED; rt01-6, KORUPT's state following that transition (cause C), MEASURED; **rt01-10, not identified** (cause D). Not RT-24f's fix: the renders are the same before and after it. *(Corrected twice: `4fd7a5a` put rt01-10 under (B), `b5757bb` under (C); see section 3.)*
- **Class:** intentional architectural change for rows 5 and 6; **unresolved** for row 10 (section 16.9's rule: its cause is not measured).
- **Action:** the listening pack, then the owner's judgment; a re-baseline only after it.
- **Owner:** musical acceptance, then R3. **A57:** rows 5, 6 and 10 stay open for musical acceptance; row 10 also needs the historical engine (ROUTING.md §16.10).
- **A57, measured against A51's engine** ([A57-historical/rt01-10-and-6.txt](evidence/A57-historical/rt01-10-and-6.txt); ROUTING.md §16.10's result):
  - **rt01-10's cause:** the moves' transitions, where RD10's transition and D3's rest replace A2's crossfade. The differences that persist between moves are carried by RINGS' resonance and ROOM's DELAY and REVERB. With A51's inputs at RINGS IN and the restart moved one block earlier, RINGS is bit-identical from 1.296 to 4.10 s; with A51's ROOM input, the master is below −60 dB to 2.7 s.
  - **Coverage:** MEASURED at 48 kHz from 0 to 4.1 s. INFERRED after 4.8 s and at 44.1 and 96 kHz.
  - **Class now: intentional architectural change**, as rows 5 and 6.
  - **rt01-6's cause (C)** is confirmed against the historical engine.
  - All three rows stay open for musical acceptance.

### G7. RT-24b (line 41)

- **Original requirement** (RT-24 (b)): LOCAL alone into MASTER IN, the master is the ceiling of 2 · LEVEL² · LOCAL from its first sample, **MIX OUT unchanged**.
- **Measured failure:** the master part passes (0 samples differ). MIX OUT is not "unchanged": with LOCAL alone in MASTER IN, no cable hears the mixer, so it does not run (D3), and MIX OUT is −221 dB.
- **Cause:** MEASURED (the RT-24f reports: MIX OUT −221 dB while LOCAL is in MASTER IN).
- **Class:** obsolete requirement. "MIX OUT unchanged" assumed MIX OUT always runs; RT-33 (A50, D3) made it run only where heard.
- **Action:** restate the clause as "MIX OUT, heard elsewhere, unchanged" (for example cabled into a muted channel of LOOP's input), or drop it, since RT-33 tests it.
- **Owner:** R3. **A57: approved,** restated by ROUTING.md §16.10.
- **A57, restated** (`17369af`; [A57-evidence.txt](evidence/A57-evidence.txt) §1). The master part is unchanged.
  - **The setup:** "WILDBAND" with LOOP out of the voice, MIX OUT also cabled into LOOP IN while LOOP captures, and MASTER IN moved from MIX OUT to LOCAL.
  - **The check:** the mixer runs every sample, and MIX OUT gives the same samples as heard by MASTER IN alone. Passes.
  - **A first form, with LOOP in the voice, differed:** MIX OUT into LOOP IN puts LOOP downstream of an aligned step, so VOICE BLEND's DRY stops waiting (RT-38's rule). That is the rule as registered; it was reported, not changed.

### G8. RT-24f (line 42): an actual regression, fixed test-first; a remainder

- **Original requirement** (RT-24 (f), restated in §16.2 in cable terms): MASTER IN's normal swapped live for another output and back, within RT-08's bounds (the largest step at most 1.1 × the steady, the envelope at most +0.5 dB).
- **Measured failure at A56:** the swap back from LOCAL, a step of 1.54 × at the master.
- **Cause:** MEASURED (A56 evidence §5). The processors heard again at the swap back started with their inputs at full level in one sample, while RD10 fades a changed input over 5 ms: KORUPT's MIXED and DISSOLVE stepped 6.63 ×, and struck the resonator into 11.51 ×.
- **Class:** **actual regression.** Before Stage 2 these processors always ran.
- **Fixed, test-first:** registered in §16.9, its development check red at `56f2197`, the fix at `4a538da`: what a plan change makes heard fades in over RD10's 5 ms. KORUPT's MIXED and DISSOLVE now resume at 1.00 × their steady.
- **The remainder, measured after the fix (`--resume`, [A56-renders.txt](evidence/A56-renders.txt) §2):** the master's step is 1.34 × (1.54 × before). It is the resonator's onset from rest: the resonator 1.34 ×, RINGS' paths 2.83 × (11.51 × before). Every one is below its own cold start in the same patch (1.87 × and 4.06 ×). D3 makes the resonator start from rest whenever it is heard again, and a struck resonator overshoots.
- **Class of the remainder:** intentional architectural change (D3).
- **Action, the options:** (a) restate RT-24 (f) for a swap that leaves processors unheard: RT-08's bounds for the outputs heard throughout, and for a processor heard again, a step at most its cold start's; (b) keep unheard processors running during a swap, which reverses D3 and RT-33's silence; (c) fade a restarted processor's output, which changes its onset, a DSP change the owner has excluded. Recommended: (a).
- **A caveat on (a):** a cold start's step depends on the phase at which its input begins (the test's sine starts at phase zero). The bound is therefore only as strong as that onset. A restatement should name the input and its onset phase, or take the cold start's largest step over several onset phases.
- **Owner:** R3 for (a). The line stays red until then. **A57: (a) approved with safeguards,** restated by ROUTING.md §16.10 (the equivalent cold start at 8 phases, the input guard, two negative controls); LOOP's start evaluated by RT-24f's input guard, its output reported (below).
- **A57, restated** (`dced01b`; [A57-evidence.txt](evidence/A57-evidence.txt) §3):
  - The swap holds RT-08's bounds where no processor is active again.
  - The swap back, which makes 11 processors active again, is at most 1.00 × the equivalent cold start's step at 8 phases. The envelope and the guard are within bounds, and both negative controls are detected. Passes.
- **LOOP's start, the same mechanism, a second regression:** red at the engine as it was (RINGS IN 7.66 ×). Fixed test-first (`c1fb6f8` red, `d8f246b` green): what LOOP's start makes heard again fades in over RD10's 5 ms, so RINGS IN now steps 1.00 ×. RINGS' output from its start is at most 2.16 × its steady (13.98 × before); this is the resonator's response from rest, reported.

### G9. RT-38 (lines 43 and 44)

- **Original requirement** (RT-38): an impulse from LOCAL through the resonator, its first sample at the master at `late` or later and before `2 · late`, at three rates.
- **Measured failure:** at 44.1 and 96 kHz the first heard sample is 22 and 51 samples later; 48 kHz passes.
- **Cause:** MEASURED (A56 evidence §2). The first heard sample is −233 dB (44.1 kHz) and −208 dB (96 kHz) under the peak: the resampler's pre-ringing. At 48 kHz, with no resampler, the first sample is at `late`. Within 20 dB of the peak, the response arrives exactly at `late` at every rate; the peak 2 to 3 samples after.
- **Class:** numerical difference: the measure "the first sample heard" is ill-posed where a resampler rings before the main response. No sample is delayed twice.
- **Action:** restate to a threshold that measures the arrival, for example the first sample within 20 dB of the peak at `late`, and the peak before `2 · late`. A −60 dB threshold does not pass (it is still early). This is RP-05's latency measure in spirit.
- **Owner:** R3. **A57: approved,** with the arrival at exactly `late` and two excess-delay controls (ROUTING.md §16.10).
- **A57, restated** (`e279b26`):
  - **Arrival:** the main response arrives exactly at `late` at all three rates (102, 24 and 208 samples), and the peak 2 to 3 samples after.
  - **Controls:** channel 2 read 1 sample late, and `late` samples late, is detected at every rate.
  - **Pre-ringing:** reported apart, as the first mathematically nonzero sample.
  - Passes.

### G10. Fixed since A54 (18 lines)

| Lines | Class | How it was resolved | Owner |
|---|---|---|---|
| RT-03, DISSOLVE's fan-out | stale harness | The setup no longer heard DISSOLVE's output (D3); restated in §16.9, the assertion unchanged (`5adaeb0`) | none (setup only, registered) |
| RT-02, ROOM's three processors | stale harness | The same: FILTER's and DELAY's outputs unheard; restated (`5adaeb0`) | none |
| A31, KORUPT's four patch outputs (4) | obsolete requirement | MIXED's former trim, superseded by Q5's approved output contract; revised narrowly (`a9368cd`), its failing output kept (A54-failing-lines.txt) | R3, granted |
| RT-08a and RT-08b, development (12) | stale harness | Migrated older forms changed which modules the voice reached; restated as explicit graphs (`e3d1dc0`). Coverage gap: the graphs excluded as `unreplayed` are not measured | none (setup); the gap is reported |

## 3. D7: the 21 changes in sound, by root cause

A54's 90 renders against A51's samples gave 45 exact, 24 rounding-level and 21 changes in sound (A54-old-to-new.txt). **Re-rendered at `4a538da`, after RT-24f's fix: the same 90 renders, bit for bit** (`d7_measures.py compare a54-old-to-new a56-old-to-new`: 90 exact). So the fix changes none of them, and the classes stand. 18 fall into three measured causes; three have no cause identified:

**Corrections to `4fd7a5a` and `b5757bb`.** `4fd7a5a` put rt01-10 under (B), "then decaying", and labelled it MEASURED; its profile does not decay between moves from 1.3 to 3.4 s. `b5757bb` then put it under (C), on two discriminators that do not support that: its `--kept` kept only VOICE BLEND and DISSOLVE A, which are never left unheard in rt01-10, and had no control; its `--moved` shows only that the render is sensitive to when the moves happen. A controlled `--kept` (`809226e`) kept RINGS, which D3 rests while DISSOLVE is INSTEAD, running throughout, with the other eight processors D3 can rest; the residual against A51 stays within a few dB of A56's ([A56-renders.txt](evidence/A56-renders.txt) §13 (d)). So rt01-10's cause is not identified, and the row is **unresolved**: intentional architectural change 2 lines, unresolved 27. Cause (A) is measured for all four patches (§11 there: A31's trim put back on the test's side brings all 12 renders to rounding level).

| Cause | Renders (× 3 rates) | Label | Confirmed by | Class |
|---|---|---|---|---|
| **(A) Q5: KORUPT's MIXED leaves untrimmed** | DP-3, DP-7, DP-8 (MIXED to the mixer or to ROOM); DP-4 (MIXED into RINGS): 12 | MEASURED | `--dump-trimmed`, A31's trim put back on the test's side: all 12 rounding-level (−109 to −152 dB re signal). The compensated fixtures (Q5): DP-3 and DP-8 come to rounding level, −131 and −137 dB | intentional architectural change (Q5, approved) |
| **(B) RD10's transition replaces A2's crossfade** | rt01-5 (the swap to LOCAL and back): 3 | MEASURED (profile: exact until the swap, differences at each switch, then decaying) | §16.2 predicted it: A2's crossfade went with VOICE IN | intentional architectural change |
| **(C) KORUPT's state after a transition** | rt01-6 (the swap, ROOM and KORUPT on): 3 | MEASURED | `--sensitivity`: in this engine alone, the swap one block later leaves the render after the swap back anti-correlated (−0.58 to −0.91) at the same RMS (within 0.2 dB), with KORUPT on; with KORUPT off, ROOM on or off, the two converge exactly (1.000) | intentional architectural change: (B)'s different transition, and KORUPT's state follows it |
| **(D) Not identified** | rt01-10 (DISSOLVE's places, the mode, KORUPT and ROOM switched): 3 | measured: each place alone matches A51 (D7's dissolve-1 to -4); exact until the first move at 0.6 s; not RINGS's restart from rest (`--kept`, with its control); sensitive to the moves' timing (`--moved`). Not measured: what A51's engine did at each move | [A56-renders.txt](evidence/A56-renders.txt) §13 | **unresolved**: the listening pack (01), or a measurement with the engine at A51's revision |
| **(D), A57: measured against A51's engine** | rt01-10: 3 | MEASURED at 48 kHz, 0 to 4.1 s; INFERRED after 4.8 s and at 44.1 and 96 kHz | [A57-historical/rt01-10-and-6.txt](evidence/A57-historical/rt01-10-and-6.txt): the first divergence at the first move's block (0.5973 s), at RINGS IN and ROOM's input together; A51's engine kept RINGS running 273 ms longer on A2's fading crossfade and restarted it one block earlier; with A51's RINGS IN and that restart, RINGS bit-identical (1.296 to 4.10 s); with A51's ROOM input, the master below −60 dB (0 to 2.7 s) | **intentional architectural change**: (B)'s transition and D3's rest, carried by RINGS' and ROOM's memory. The (D) row above is kept as A56 left it |

**A correction.** The summary of A56's measurements described rt01-6 as "the new render louder" after the swap back, from D7's least-squares gain. That was wrong. Per 0.5 s, the two renders' RMS agree within 0.2 dB, and their third-octave spectra agree within about 1 dB where the energy is. They are anti-correlated (−0.54 over 4 to 6 s). The least-squares gain misleads on uncorrelated signals. The listening pack matches by RMS for this reason.

**(A) in detail: what downstream compensation reproduces (the registered experiment):**

| Patch | Channel 2 carries | Compensated (LEVEL 0.26611) against A51 | Reading |
|---|---|---|---|
| DP-3 | MIXED alone | rounding-level, −131 dB | Q5's trim, reproduced exactly at the mixer |
| DP-8 | MIXED alone (channels 1, 3, 4 unchanged) | rounding-level, −137 dB | as DP-3 |
| DP-4 | RINGS OUT, which hears MIXED alone | change in sound, residual −5.4 dB | **not compensable downstream:** RINGS is excited 18 dB harder; its response is not a level |
| DP-7 | REVERB OUT after DELAY, which hear MIXED alone | change in sound, residual −16.4 dB, from LOOP's playback at 1.5 s | **not compensable downstream:** DELAY and REVERB do not scale linearly with their input |

As registered, no other compensation is attempted for DP-4 and DP-7. They differ unless KORUPT's output changes, which Q5 excludes.

**D2, KORUPT's staging, the levels (48 kHz, RMS / peak dBFS over the render):**

| | Patch-output staging, A51 (A31's trim) | Now (untrimmed MIXED) | Now, compensated |
|---|---|---|---|
| DP-3 | −24.9 / −21.4 | −7.8 / −4.9 | −24.9 / −21.4 |
| DP-4 | −22.1 / −12.4 | −22.1 / −10.7 | −24.0 / −20.6 |
| DP-7 | −28.0 / −17.6 | −11.2 / −3.7 | −28.4 / −19.6 |
| DP-8 | −18.8 / −5.3 | −8.1 / −2.5 | −18.8 / −5.3 |

**The normalled voice staging** (KORUPT in "WILDBAND"'s voice, RT-01's "LOOP, KORUPT on"): −15.4 / −7.6, A51 and now alike (rounding-level). KORUPT's place in the voice was untrimmed then and is now. **A deviation from D2's plan:** the plan listed this staging for each of the four patches; it is one render (rt01-2), shared, since a DP patch is a set of cables and has no normalled-voice form of its own.

**D4, LEVEL's wait** (`--d4`; no engine change). "WILDBAND" with LEVEL stepped at 1 and 2 s and ramped from 2.5 to 3.5 s. Without the wait, the master would differ by:

| Rate | `late` | Peak | RMS re the master's |
|---|---|---|---|
| 44.1 kHz | 102 samples | −26.6 dBFS | −39.8 dB |
| 48 kHz | 24 | −40.3 dBFS | −51.0 dB |
| 96 kHz | 208 | −32.8 dBFS | −44.6 dB |

A control, the reconstruction without the shift against the master itself, is −139 to −144 dB at every rate ([A56-renders.txt](evidence/A56-renders.txt) §12), so these differences are the wait alone. This is the evidence D4 asks for. The contract is unchanged (EXPLICIT-PATCHING.md, row 12); the decision is the owner's.

**RD12's clamp (G4), what it does to the sound:** the same renders clamped (as built) and unclamped (as the voice's internal paths were) are in the listening pack, group 2.

## 4. The listening pack

Fourteen pairs at 48 kHz (`docs/p2/evidence/renders/a56-pack`, local and ignored; each WAV's sha256 and gain are in [A56-renders.txt](evidence/A56-renders.txt) §9). **A** is before, **B** is now. B is matched to A by RMS over the whole render, never by a least-squares gain. Where level is the subject, B is also given at its own level. The pack's README.txt says what each pair shows.

| Group | Pairs | What to listen for |
|---|---|---|
| DISSOLVE | 01 places switched (cause D, not identified); 02 DISSOLVE instead, KORUPT on, without and with RD12's clamp; 03 REFERENCE, KORUPT on, the same | 01: the transitions. 02 and 03: what the clamp does on the voice's former internal paths (G4) |
| ROOM | 04 DP-7, MIXED 17 dB hotter into DELAY and REVERB | ROOM driven harder; also at its own level |
| KORUPT's staging | 05 DP-3; 06 DP-8; 07 DP-4 into RINGS | Q5's louder MIXED (05 and 06 at their own level); RINGS driven 18 dB harder (07) |
| Compensated | 08 DP-3; 09 DP-4; 10 DP-7; 11 DP-8 | 08 and 11 should be indistinguishable (rounding-level); 09 and 10 are not compensable downstream |
| The accepted voice | 12 the swap to LOCAL and back; 13 the same with ROOM and KORUPT; 14 KORUPT in the voice (the level reference) | 12: the swap's transitions; 13: KORUPT after the swap back, the same level, another phase |

**What the pack is for:** the owner's judgment of whether the architecture keeps the instrument's character. **It is not musical acceptance of the louder renders** (Q5): they are given at their own level only so that the level can be judged.

**2026-12-08: the pack is deleted** ([A57-preserved.txt](evidence/A57-preserved.txt) §6 and §9), at the owner's word: "We don't need renders moving forward for the rest of this project's lifecycle. I will do manual testing." The listening that section 6 (items 10 and 13) and section 7 route through pairs 01, 02, 03, 12 and 13 is now the owner's, by hand, in the next audition build. The last build auditioned, `auditions/p2-routing-3`, is the nearest kept "before" (A42's revision, not A51's).

## 5. A47's held-out set: the re-registration plan (a plan only; nothing consumed)

A47 (§14) wrote H1 to H7 in the instrument's terms of A42: switches, normals, IN VOICE. Stage 2 removed the normals and IN VOICE, so H1 to H6 name things that no longer exist. This section says how each would be restated. *It was a plan for the owner (R3) at A56. **A57 approved it: with ROUTING.md §16.10's changes (multiple cables into one input, the restated RT-24f), this table is the re-registration.** No held-out value is entered, and no signal of §14.2 is run.* §14.2's signals, block sizes and instants, §14.3's controls and §14.4's procedure (once, from the next sealed candidate's own binary) are unchanged.

| Group | A47's terms | Restated in explicit terms (proposed) | Judged by (unchanged unless said) |
|---|---|---|---|
| **H1** | Each of nine normals disconnected and reconnected, live | Each of the nine cables of "WILDBAND" (by migration) that replaced those normals, removed and restored live: into LOOP IN, KORUPT IN, DISSOLVE IN, RINGS IN, FILTER IN, DELAY IN, REVERB IN, channel 1 and MASTER IN | `switchClean` at the master, with the instant control; RT-20(d)'s identity as "exact zeros while removed, the cable's source exactly once restored"; MASTER IN's cable removed: exact silence (RT-29). **Depends on G8:** a removal that leaves processors unheard brings them back from rest, RT-24f's remainder |
| **H2** | KORUPT's switch: (i) in the voice by its normal; (ii) LOCAL into KORUPT IN, in the voice; (iii) out of the voice | (i) KORUPT in "WILDBAND"'s chain, by its cables; (ii) LOCAL cabled into KORUPT IN, its MIXED feeding the voice's chain; (iii) MIXED cabled into IN 2, KORUPT in no chain | Unchanged: RT-18(f)'s measure, RT-18(a)'s identity. No plan change, so no instant control (§14.3) |
| **H3** | IN VOICE off and on (LOOP's, KORUPT's) | The return cable that replaced IN VOICE (LOOP's or KORUPT's output into the voice's chain) removed and restored, live | **Changed kind:** a plan change now, not a 20 ms switch. Judged as H1, with the instant control. RT-18(e) and RT-21 as "with the return removed, the master is the instrument without that module's place" |
| **H4** | Six inserts swapped against MASTER IN's normal | The same six, swapped against "WILDBAND"'s cable MIX OUT → MASTER IN | Unchanged. **(iv), LOCAL into MASTER IN, is RT-24f's case:** G8's decision first, or H4 (iv) is known to fail as RT-24f does |
| **H5** | PANIC during H1's, H2 (i)'s, H3's and H4 (i)'s changes | PANIC during their restated forms, at the same instants | Unchanged: RT-12, RT-20(g) |
| **H6** | H1 to H4's patches; MIX OUT into five inputs; LOCAL into VOICE IN with the radio cabled nowhere | H1 to H4's restated patches; MIX OUT into the same five inputs; LOCAL into the resonator's audio input with the radio cabled nowhere (the audit's §2.5 case, without VOICE IN) | Unchanged: exact identity under 16 other orders, seed 2026120747 |
| **H7** | The feedback path A42 opened | **Unchanged.** It was already written in cables (LOOP OUT → KORUPT IN, MIXED → LOOP IN) | Unchanged: RT-07 as A30, its positive control |

**Order, when the owner approves:**
1. Decide G8 (RT-24f's remainder) and G7 (RT-24b), since H1, H4 and H6 use RT-24's measures.
2. Commit this table's restatements as the re-registration (R3), before any harness code.
3. Write the harness on development signals only (§12.5, §13.5, seed 12345).
4. Enter §14.2's values last, in their own commit, before the next candidate is sealed. Their first run is the qualification.

**RT-13** stays for the next sealed candidate. **A38's and A30's sets** stay spent.

**A57, steps 1 to 3 done:** G8 and G7 decided and restated; this table re-registered, with ROUTING.md §16.10's addendum, before the harness (`a82f123`); the harness written on development signals only (`7cb0b8f`).

**A57, the harness on its development rows** ([A57-a47-dev.txt](evidence/A57-a47-dev.txt)). Nothing held out is entered or run.
- **Calibration:** on RT-24f's and RT-18f's own cases, the judge gives the original tests' figures where they overlap.
- **Totals:** 351 checks, 86 failed. H5, H6 and H7 pass; the identity passes 70 of 72.
- **Step 4 waits:** not every control fires on the development rows, and the addendum requires each to be shown firing before held-out entry:
  - the instant step at the master is met in 39 of 78;
  - RT-24f's (n1) is short in 23 of 30;
  - H3's multi-cable control cannot fail under D3.
- **The owner's decisions needed first:** section 6, item 15.

## 6. Decisions for the owner

1. **RT-24f's remainder (G8):** restate RT-24 (f) so that a processor heard again is held to its own cold start's step, and the outputs heard throughout to RT-08's bounds. Recommended. The alternatives are to reverse D3 during swaps, or to fade a restarted processor's output (a DSP change).
2. **RT-24b (G7):** restate "MIX OUT unchanged" as "MIX OUT, heard elsewhere, unchanged", or drop the clause (RT-33 covers it).
3. **RT-38 (G9):** restate the arrival as the first sample within 20 dB of the peak, at `late`, and the peak before `2 · late`.
4. **RP-05's transitions (G1):** restate in explicit terms (the aligned sum from VOICE WET's and VOICE BLEND's cabled inputs, through the probe; −60 dB, 18 changes, five rates).
5. **RQ-01, KI-01 and LI-01's 38 (G2 to G4):** re-baseline the digests, keeping the historical tables (R3); or authorize measuring the difference with the historical engines (`488987a`, the engine before KORUPT, and `f273d37`). That means checking out each in this checkout and rebuilding `build/` twice, since no second checkout is authorized: a few hours, with this branch's work committed first.
6. **RD12's clamp on the voice's former internal paths (G4):** keep ±4 and accept the change after listening (pack 02 and 03), or raise the limit on cable reads (±16 restores the 8 clamp-only renders exactly) after redoing RT-16's maximum-drive analysis (A24). **A57:** the analysis redone and the limits measured; **proposed: 12** (ROUTING.md §16.10, [A57-rd12.txt](evidence/A57-rd12.txt)). Production stays at ±4 until the owner's R3 decision.
7. **RT-01 (G5, G6):** re-baseline the six rounding-level rows (R3; the oracle and A51's samples kept); the three changes in sound after listening (pack 01, 12 and 13). Row 10's cause is unresolved: accept it on listening, or authorize a measurement with the engine at A51's revision (as item 5).
8. **D4:** keep LEVEL's wait, or remove it, on the numbers of section 3.
9. **A47:** approve section 5's restatements (R3) before the harness is written.

**A57 decided items 1 to 9** (ROUTING.md §16.10):
- 1, 2, 3 and 4 restated as proposed, with safeguards;
- 5: the historical engines measured, no re-baseline yet;
- 6: RD12 investigated, production unchanged;
- 7: the six rounding-level rows re-baselined, the other three kept open;
- 8: D4 kept;
- 9: the re-registration approved.

**Open after A57:**

10. **RD12 (G4):** the limit on audio cable reads. Proposed: 12, the smallest registered limit no legitimate read of the corpus reaches (its largest, 8.946), with every protection holding ([A57-rd12.txt](evidence/A57-rd12.txt)). Production stays at ±4 until decided.
11. **RQ-01 and KI-01 (G2, G3):** re-baseline, now that the historical engines measure every differing render rounding-level (RQ-01: 12 of 12; KI-01: 57 of 57); the historical tables kept. RQ-01's and KI-01's renders were not in RD12's census, so whether they move at 12 is not measured.
12. **LI-01 (G4):** re-baseline after item 10, at the limit decided. 30 of its 204 renders differ between ±4 and 12.
13. **RT-01 rows 5, 6 and 10 (G6):** musical acceptance (the listening pack's 01, 12 and 13), then R3. All three are now MEASURED as intentional architectural changes.
14. **RP-05 at 88.2 kHz (G1):** VOICE WET at −58.9 dB against −60 dB. Measured: DISSOLVE A restarts empty (D3), and its delayed signal steps in from exact silence, which the converters around the resonator band-limit. Inferred, not measured: before Stage 2 it did not rest in this sequence. So it is unresolved, and a regression is not excluded. Options:
    - accept it as D3's consequence and restate;
    - measure it against the historical engine (a new authorization: A57's worktree is removed);
    - keep it red.

    The other four rates pass.
15. **A47, before held-out entry (section 5; [A57-a47-dev.txt](evidence/A57-a47-dev.txt) §6):**
    - (a) The instant control at the master, and RT-24f's (n1), cannot fire for a deep change. Proposed: RT-08a's A16 treatment, also measured at the switched inputs, with the case reported as vacuous where the control cannot show.
    - (b) H2's pair: an on-state judged against off-state steadies.
    - (c) RT-24f's cold start for a pair lacks the first plan's history.
    - (d) H3's multi-cable control cannot fail under D3.
    - (e) RT-08c's statistic is dominated by silent cycles when the mix's only cable is removed. Their cause is still open.
    - (f) Both sides judged where the original tests judged the left.
    - (g) No (n2) in H4 insert (vi).

**A58 decided items 10 to 15** (the owner's R3 decisions, 2026-12-08; ROUTING.md §16.11):
- 10: **RD12 at 12** for audio cable reads; CV and trigger cables at ±4, non-finite samples 0, the engine's inputs at ±4, and every protection kept (`123f6e6`).
- 11: **RQ-01 and KI-01 re-baselined**: 3 and 19 configurations, the historical tables kept. Each render at 12 is byte-identical to one A57 measured rounding-level. At 12 their renders are the same as at ±4.
- 12: **LI-01's 38 whole renders re-baselined** the same way. Its renders with PANIC and from PANIC on are **not**: they were never measured against `f273d37`, and a historical build is not made. Their 15 lines stay red ([A58-rebaseline.txt](evidence/A58-rebaseline.txt)).
- 13: **RT-01 rows 5, 6 and 10 wait on the owner's manual audition** of `auditions/p2-routing-4` (ROUTING-AUDITION.md, rows A4 to A6).
- 14: **RP-05 at 88.2 kHz stays unresolved.** No historical worktree is made to investigate it now.
- 15: **Deferred.** No held-out fixture is entered or consumed; the audition is not formal qualification.

## 7. Readiness for the next musical audition

**At A58** (`123f6e6`, [A58-ctest.txt](evidence/A58-ctest.txt); the candidate `auditions/p2-routing-4`, ROUTING.md §16.11):

- **RD12 is at 12** for audio cable reads; at 12, LI-01's whole renders lose the clamp-only changes in sound A57 measured at ±4 (A58's identity check). Its PANIC renders are not measured.
- **Still red, 19 lines, none new:**
  - RP-05 at 88.2 kHz (G1, 1): unresolved;
  - RT-01's rows 5, 6 and 10 (G6, 3): waiting on the owner's audition;
  - LI-01's PANIC and tail lines (G4, 15): not measured, so not re-baselined.
- **Green since A57:** RQ-01 (8 lines) and KI-01 (3), re-baselined, and LI-01's 3 "CAPTURE, then CLEAR" lines, judged against its whole renders' re-baseline.
- **The window checks** (EditorCheck, DepthCheck, SettingsCheck with UI-12, RT-41) pass on the sealed candidate's own build ([A58-window.txt](evidence/A58-window.txt)).
- **Not done:**
  - no install, no merge, no release, and no held-out run;
  - A47's item 15 is deferred;
  - RT-13 is not run;
  - the audition is not qualification.

**At A57's final full run** (`c74b139`, [A57-final-ctest.txt](evidence/A57-final-ctest.txt)):

- **Regressions:** two actual product regressions are found and both are fixed test-first:
  - RT-24f's (G8);
  - LOOP's start, the same mechanism (A57).
  
  One red line is unresolved: RP-05 at 88.2 kHz. Its mechanism is MEASURED; that the old engine avoided it is only INFERRED, so a regression is not excluded. Every other red line's cause is MEASURED, and none is a regression.
- **Still red, each dispositioned:** 30 lines: RP-05 at 88.2 kHz (G1, 1), RQ-01 (G2, 8), KI-01 (G3, 3), LI-01 (G4, 15) and RT-01's rows 5, 6 and 10 (G6, 3). Every one waits on an owner's decision listed in section 6.
- **The development controls (UI-12):**
  - In both editors since `9e6f869`, checked headless.
  - The standalone's UI-12 checks, (a) to (e), are written in `SettingsCheck` and built (`8741203`), and are not yet run. They run in the next hands-off window with `sh tools/run_window_checks.sh`, beside EditorCheck and DepthCheck, which are also built at this revision.
- **Known open items an audition will meet:**
  - RP-05 at 88.2 kHz (G1): DISSOLVE A's restart from empty when it moves before the resonator. Its step from exact silence is there at every rate; only at 88.2 kHz does it breach −60 dB.
  - RD12's clamp's audible effect with KORUPT on (G4). Production is still at ±4; 12 is proposed.
  - The resonator rings from rest when a plan change or LOOP's start makes it heard again (D3). Its inputs fade in over RD10's 5 ms; its output is not faded. After a plan change, RT-24f's swap back holds it to an equivalent cold start (passes). After LOOP's start, RINGS' output steps up to 2.16 × its steady, reported against the steady, not against a cold start.
  - Q5's louder MIXED in existing user patches (by design; the compensated versions are fixtures only).
  - RT-01 rows 5, 6 and 10: the transitions under RD10 and D3, audible as changes from the old engine (the pack's 01, 12 and 13).
- **Not done:**
  - no sealed candidate, no install, no held-out run;
  - A47's set is not consumed, and its entry waits on section 6, item 15;
  - A47's development run (351 checks, 86 failed) and its calibration (30 checks, 4 failed) ran on `7cb0b8f`'s binary, a build of the harness, and were not rerun at the final revision (src/ is unchanged since; the tests changed only for RT-01's re-baseline);
  - the window checks are built, not run;
  - RT-13 waits for the next sealed candidate.

## 8. The owner's audition of `p2-routing-4` (2026-12-09, A59)

The record is ROUTING.md §16.12. These are **owner audition dispositions**. The owner's words: "Do not treat subjective acceptance as proof of numerical equivalence or full qualification." "Do not rebaseline unresolved failures merely to obtain green tests." No line below is re-baselined by them.

| Group | Lines | Before the audition | The owner, 2026-12-09 | Now |
|---|---|---|---|---|
| G6 | RT-01 row 5 | Waiting on the audition | **PASS,** by ear | The line is red. Restating it needs the owner's R3 |
| G6 | RT-01 row 6 | Waiting on the audition | **PASS,** by ear | The same |
| G6 | RT-01 row 10 | Waiting on the audition | "remains a concern" | Open, red |
| G1 | RP-05 at 88.2 kHz | Unresolved | "was not tested" | Open, red |
| G4 | LI-01's PANIC and tail comparisons (15) | Not measured | Feedback and PANIC: **PASS,** by hand | Open, red. A pass by hand measures no comparison |
| | The development controls (UI-12) | Their checks pass | "failed their audition" | Open. What failed is to be registered in the owner's words before anything is changed |
| | RT-13 | Not run | | Not run |
| | A47's held-out set | Not entered | | Not entered; item 15 deferred |

**Also passed by the owner, by hand and ear, with no line attached:** the default instrument and explicit patching; KORUPT with RD12's audio clamp at ±12; LOOP's start and restart; state restoration.

**Overall:** "conditional acceptance of the routing architecture, not acceptance of P2 as complete."

### Readiness at A59

The suite at `dafb8b6` ([A59-ctest.txt](evidence/A59-ctest.txt)), the window checks at `5d9c229` ([A59-window.txt](evidence/A59-window.txt)); ROUTING.md §16.12, "What ran".

- **Still red, 19 lines, each with A58's text, none new and none re-baselined:**
  - RP-05 at 88.2 kHz (G1, 1): unresolved, not tested by the owner;
  - RT-01's rows 5, 6 and 10 (G6, 3): rows 5 and 6 passed by ear and wait for the owner's R3; row 10 is the owner's concern;
  - LI-01's PANIC and tail lines (G4, 15): not measured, so not re-baselined.
- **Built since `p2-routing-4`, and not yet auditioned:** LOOP's OVERDUB switch; the patch field's gestures; the hint's wording.
- **Three checks' gestures revised by the owner's new rule** (UI-11e, UI-02's cable, UI-08's PANIC line), each recorded in §16.12. No assertion of an unresolved failure was changed.
- **The window checks:** EditorCheck and SettingsCheck pass; DepthCheck's last section needs one hands-off run.
- **Decisions waiting on the owner:** §16.12, "For the owner" (KORUPT's level policy, LD12 to LD16, the gestures' rule 3, VOICE's name, R3 for rows 5 and 6, what failed in row 10 and in the development controls).
- **Not done:**
  - no sealed candidate, no install, no merge, no release, and no held-out run;
  - A47's item 15 is deferred;
  - RT-13 is not run;
  - the audition is not qualification.

### The owner's dispositions after A59 (2026-12-09, A60)

The record is ROUTING.md §16.13. "A59 is provisionally accepted." "This remains an audition candidate, not qualification." "No unapproved re-baselines."

| Group | Lines | At A59 | The owner, 2026-12-09 | Now |
|---|---|---|---|---|
| G6 | RT-01 row 5 | Red; passed by ear | "approve an R3 restatement accommodating the intentional routing transitions accepted by ear. Preserve the original numerical comparisons and digests. Do not represent the audition as proof of sample equivalence." | **Restated (R3):** judged against the digests of the engine auditioned in `p2-routing-4` ([A60-rt01.txt](evidence/A60-rt01.txt)). Passes. Still reported against the oracle: 0 of 3 rates. Not sample equivalence |
| G6 | RT-01 row 6 | Red; passed by ear | The same | The same |
| G6 | RT-01 row 10 | Red | "remains unresolved pending another focused audition" | Open, red. Not restated |
| G1 | RP-05 at 88.2 kHz | Red; not tested | In the next checklist: "RP-05 at 88.2 kHz." | Open, red |
| G4 | LI-01's PANIC and tail comparisons (15) | Red; not measured | "Keep LI-01's outstanding comparisons, RT-13 and A47's held-out qualification explicitly open." | Open, red |
| | The development controls (UI-12) | "failed their audition" | "MIX and REFERENCE were clarified as user misunderstandings, not established DSP defects. Retest the remaining development controls individually during the next audition." | Nothing changed. A checklist row for each of the others |
| | RT-13 | Not run | "Keep LI-01's outstanding comparisons, RT-13 and A47's held-out qualification explicitly open." | Not run |
| | A47's held-out set | Not entered | The same | Not entered; item 15 deferred |

**Decided, with no line attached:** G2 for the patch field (built); K1 for KORUPT, provisionally (nothing changed); LD12 to LD15 as built, OVERDUB registered as a future MIDI-mappable control; VOICE's DSP kept, with VOICE, BLEND and STATIC's place registered as production UI decisions.

### Readiness at A60

The suite at `ff59ce1` ([A60-ctest.txt](evidence/A60-ctest.txt)); the window and script checks at `ff59ce1` and on the candidate's own build ([A60-window.txt](evidence/A60-window.txt)); ROUTING.md §16.13, "What ran".

- **Still red, 17 lines, none new and none re-baselined** (16 with their earlier text; RP-05's the same as far as A59's record kept the line)**:**
  - RP-05 at 88.2 kHz (G1, 1): unresolved; a row in the next checklist;
  - RT-01's row 10 (G6, 1): "remains unresolved pending another focused audition";
  - LI-01's PANIC and tail lines (G4, 15): not measured, so not re-baselined.
- **Restated, not re-baselined to the oracle:** RT-01's rows 5 and 6 (R3, the owner's). They pass against the engine auditioned and are still reported at 0 of 3 rates against the oracle.
- **The window checks:** EditorCheck 31, DepthCheck 37 (complete) and SettingsCheck 126, each with 0 failed, at `ff59ce1` and again from inside the candidate.
- **The candidate:** `auditions/p2-routing-5`, sealed from `ebe6484` (139 files). An audition candidate, not qualification.
- **Awaiting the owner's audition:** G2's gestures, and the reading of "explicit cable selection" as a click; OVERDUB, its edges (LD14); row 10; the development controls one at a time; RP-05 at 88.2 kHz.
- **Not done:**
  - no install, no merge, no release, and no held-out run;
  - A47's item 15 is deferred, and RT-13 is not run;
  - auval and the hosted PANIC check need an installed build, and were not run;
  - Escape during a drag is not verified in the hosts.

## 9. The owner's audition of `p2-routing-5` (2026-12-09, A61)

The record is ROUTING.md §16.14. "Record these as owner audition passes, not numerical qualification." No line below is re-baselined by them.

| Group | Lines | At A60 | The owner, 2026-12-09 | Now |
|---|---|---|---|---|
| G6 | RT-01 row 10 | Red | "not tested in this audition" | Open, red. In the next checklist |
| G1 | RP-05 at 88.2 kHz | Red | "not tested in this audition" | Open, red. In the next checklist |
| G4 | LI-01's PANIC and tail comparisons (15) | Red; not measured | | Open, red |
| | The development controls (UI-12) | A checklist row each | "Development controls": accepted | **Audition pass** |
| | RT-13 | Not run | | Not run |
| | A47's held-out set | Not entered | | Not entered; item 15 deferred |

**Passed by the owner, by hand and ear, with no line attached:** LOOP's overwrite and overdub, the overdub's recording edges (LD14, closed as built), accumulation and feedback. VOICE blending was not tested.

**Corrected:** the patch field. "Bidirectional patching remains unintuitive." A cable's plug now carries it with no click first (PG-02 to PG-13, PG-11 by mouse).

### Readiness at A61

The suite at `4b96ac0` ([A61-ctest.txt](evidence/A61-ctest.txt)); the window and script checks ([A61-patch.txt](evidence/A61-patch.txt)); ROUTING.md §16.14.

- **Still red, the same 17 lines, each with A60's text, none new and none re-baselined:** RP-05 at 88.2 kHz (G1, 1), RT-01's row 10 (G6, 1), LI-01's PANIC and tail lines (G4, 15).
- **Awaiting the owner's audition:** the plugs; VOICE blending; row 10; RP-05 at 88.2 kHz; the three-way DISSOLVE row.
- **Not done:** no sealed candidate, no install, no merge, no release, and no held-out run; A47's item 15 is deferred, and RT-13 is not run; Escape during a drag is not verified in the hosts.

### The owner's dispositions after A61 (2026-12-09, A62)

The record is ROUTING.md §16.15. "A61 is provisionally accepted."

| Group | Lines | At A61 | The owner, 2026-12-09 | Now |
|---|---|---|---|---|
| G6 | RT-01 row 10 | Red | DISSOLVE before the resonator, after it, and both: "All three configurations worked. This is not numerical qualification of RT-01 row 10." | Open, red. The audition is recorded; nothing is re-baselined |
| G1 | RP-05 at 88.2 kHz | Red | | Open, red |
| G4 | LI-01's PANIC and tail comparisons (15) | Red; not measured | | Open, red |
| | RT-13 | Not run | | Not run |
| | A47's held-out set | Not entered | | Not entered; item 15 deferred |
| | VOICE blending | Not auditioned | | Not auditioned; not in the next checklist |

**The gate:** "Manual acceptance of the patching interaction remains a mandatory gate before proceeding to the remaining P2 features." The next audition, `p2-routing-6`, is about patching alone (ROUTING-AUDITION.md, G1 to G12).

### Readiness at A62

The candidate and its checks: [A62-seal.txt](evidence/A62-seal.txt); ROUTING.md §16.15.

- **Sealed:** `auditions/p2-routing-6`, from `85d1637`, after EditorCheck passed against the final build (31 checks, 0 failed).
- **Still red, none re-baselined:** RT-01's row 10 (G6, 1), seen again at A62 in the candidate's own routing tests; RP-05 at 88.2 kHz (G1, 1) and LI-01's PANIC and tail lines (G4, 15), as A61's suite found them at the same sources (not run again at A62).
- **The gate:** the owner's manual acceptance of the patching interaction, at the audition of `p2-routing-6`, before the remaining P2 features.
- **Not done:** no install, no merge, no release, and no held-out run; A47's item 15 is deferred, and RT-13 is not run; VOICE blending is not auditioned; Escape during a drag is not verified in the hosts.

## 10. The owner's audition of `p2-routing-6` (2026-12-10, A63)

The record is ROUTING.md §16.16. "Owner verdict: REJECTED." "The eight accepted interactions must be preserved."

| Interaction | Rows | The owner, 2026-12-10 | Now |
|---|---|---|---|
| Create cables from an output | G1 | PASS | Audition pass; kept |
| Create cables from an input | G2 | PASS | Audition pass; kept |
| Fan out without Shift | G4 | PASS | Audition pass; kept |
| Move a cable directly by its output plug | G6, G7's move | PASS | Audition pass; kept |
| Move a cable directly by its input plug | G5 | PASS | Audition pass; kept |
| Disconnect from either end | G8 to G10 | PASS | Audition pass; kept |
| Manipulate overlapping cables | G11 | PASS | Audition pass; kept |
| Shift-patch multiple sources | G3 | FAIL ("shift did nothing") | Root cause found (Shift read only at the slop and at the release) and reproduced by AppKit events; corrected; not pressed with a real keyboard except by the owner; awaiting the owner |
| Reject invalid connections without losing cables | G12 | PASS | Audition pass; kept |
| Cancel a gesture with Escape | G12 | FAIL (standalone) | The owner's cause not established. Before the correction: failed with Shift held (observed) and with the keyboard elsewhere (modelled); after, both pass in the standalone and the JUCE-hosted plug-ins; Logic and Live not verified; awaiting the owner |
| Cable attenuverter accessibility | G7 | FAIL (standalone): "nothing on screen" | Not reproduced in the standalone or the JUCE-hosted plug-ins, by AppKit events or by the system's mouse; the owner's state reached as designed once another cable is selected (ROUTING.md §16.16 §4); no change; the checklist to say where DEPTH is |

**The owner's answers (2026-12-10):** "tested in the standalone build"; "shift did nothing".

Later: on Escape, "i guess i don't understand what `escape` does"; on DEPTH, "there was nothing on screen; the depth value was not displayed on the cable and the slider to change it was not visible"; on Shift over a moved cable, "start a new cable".

**Decided:** Shift over a moved cable makes a new cable, as A63 does. **For the owner:** whether to seal a candidate from these sources for a re-audition of Shift, Escape and DEPTH, with G7 and G12 saying where DEPTH is and when Escape acts.

**The gate stands:** the owner's manual acceptance of the patching interaction, before the remaining P2 features. No candidate is sealed for it until the owner says so.

### Readiness at A63

- **Still red, none re-baselined:** RT-01's row 10 (G6, 1), RP-05 at 88.2 kHz (G1, 1) and LI-01's PANIC and tail lines (G4, 15), the same 17 lines with A61's text.
- **Not done:** no candidate sealed, no install, no merge, no release, and no held-out run; A47's item 15 is deferred, and RT-13 is not run; VOICE blending is not auditioned; Escape and DEPTH are not verified in Logic or Live; no real keyboard has pressed Shift or Escape in these builds except the owner's.

## 11. The seventh candidate, `p2-routing-7` (2026-12-10, A64)

The owner: "Approved: seal p2-routing-7 for the next patching audition." No DSP change, UI redesign, installation or merge. Patching remains the gate: DRIFT, sample-and-hold, trigger routing and the second receiver wait for the owner's acceptance of the patching experience.

| Asked | Done |
|---|---|
| The corrected Shift and Escape | Sealed from `b399584`, whose sources are A63's (`e619d9d`) |
| Where DEPTH appears and how to reach it | The checklist's gestures, G7 and G15 ([ROUTING-AUDITION.md](ROUTING-AUDITION.md)) |
| The DEPTH discoverability concern, for the production UI review | [ROADMAP](../ROADMAP.md), beside the owner's DEPTH requirements |
| Every accepted interaction kept in the checklist | G1 to G12 kept; G3, G7 and G12 reworded; G13 to G15 added (Escape, Shift on a plug, DEPTH) |
| The candidate's own regression and window checks | All passed except the hosted VST3 editor's (3, then 2 checks failed, at different places; unresolved); the suite's 17 failures are A63's ([A64-seal.txt](evidence/A64-seal.txt)) |
| Existing candidates preserved; storage governance | Their files unchanged; `p2-routing-6` verified before and after; the seal +0.132 GB, the project 3.14 GB of 10 GB |

### Readiness at A64

- **Still red, none re-baselined:** the same 17 lines as at A63.
- **Unresolved:** the hosted VST3 editor's check fails intermittently on these sources (2 of 6 runs), at different checks; the AudioUnit's never did. (Investigated at A65, §12: the AudioUnit then failed the same way once.)
- **Not done:** no install, no merge, no release, no held-out run; RT-13 not run; Escape, Shift and DEPTH not verified in Logic or Live; no real keyboard except the owner's.
- **Next:** the owner's audition of `p2-routing-7`.

## 12. The owner's acceptance of `p2-routing-7` (2026-12-10, A65)

"Owner audition verdict: ACCEPTED — p2-routing-7." "I confirm that Shift-patching, Escape cancellation and DEPTH all work correctly in the standalone."

| Asked | Done |
|---|---|
| Record the standalone patching acceptance gate as passed | Passed, in the standalone, by the owner ([ROUTING.md](ROUTING.md), §16.18); the eight interactions accepted at A63 retained |
| The distinction between owner usability acceptance and cross-format qualification | §16.18: the AU and VST3 by hand in Logic and Live, auval and the hosted PANIC check, and a real keyboard in a host are not established, and not claimed |
| "DEPTH works correctly but applies only to CV cables": a production UX requirement | Registered in the [ROADMAP](../ROADMAP.md) beside the DEPTH requirements; no DSP, audio gain or development UI change |
| Complete the time-boxed VST3 investigation | System mouse events, from the physical mouse moving during the runs, crossed the check's posted drags; the one failure in seven runs was the AU's, at the one crossed drag that had to make a cable. The mechanism (JUCE ends a drag at a mouse-moved event) is read from code, not observed; no VST3 failure was reproduced. No product defect indicated, so nothing blocks the design review ([A65-vst3.txt](evidence/A65-vst3.txt)) |
| Prepare the next P2 design review | [MODULATION-DESIGN-REVIEW.md](MODULATION-DESIGN-REVIEW.md): proposed contracts and the decisions outstanding (D1 to D20), before any implementation |
| LOOP's slice trigger: audit the original, register the port and its tests | The original audited (review §7.1); `loop.play_in` and LT-01 to LT-09 registered in the roadmap, [LOOP.md](../p1/LOOP.md) §12 and the port inventory; to be built with the trigger routing |

### Readiness at A65

- **Passed:** the standalone patching acceptance gate.
- **Still red, none re-baselined:** the same 17 lines as at A63.
- **Not done:** cross-format qualification (Logic, Live, auval, the hosted PANIC check); RT-13 and A47's held-out qualification; no install, merge or release.
- **For the owner:** the decisions in the design review; whether the hosted editor check reports a drag crossed by real mouse input as "not established".

## 13. The owner's decisions on the modulation design review (2026-12-10, A66)

"Approve the proposed contracts in MODULATION-DESIGN-REVIEW.md, with the following dispositions and refinements." The dispositions, D1 to D20, are in the review's §11.

| Asked | Done |
|---|---|
| Record the decisions | The review's status and §11; C3.8 and C7.10 changed as D6 and the PANIC policy require |
| PANIC and autonomous triggers: a re-arming policy and its regression tests before implementing | Registered in the review's §7.4 (PR-1 to PR-6, PT-01 to PT-08); no trigger code yet. RECEIVE and MIC boundaries kept (PR-5). D21 for the owner |
| The VST3 investigation: record the evidence, require explicit bundles, reproduce the interference where feasible, claim no conclusive explanation | [A66-harness.txt](evidence/A66-harness.txt): explicit bundles (exit 2 otherwise), interrupted runs INCONCLUSIVE (exit 3), the interference reproduced 8 of 8 in both formats; the A64 failures not conclusively explained; Logic and Live qualification kept |
| Step 1: bipolar CV and multi-source modulation, test-first | [A66-step1.txt](evidence/A66-step1.txt): CV-01 to CV-05 and the changed tests seen red, then green; the 17 FAIL lines of A63, unchanged |

### Readiness at A66

- **Still red, none re-baselined:** the same 17 lines as at A63.
- **Outstanding:** selecting the second of two cables by mouse, by the owner's hand. (EditorCheck's final binary, interrupted once by the screen lock, passed its uninterrupted rerun: 32 checks, 0 failed.)
- **D21, the owner's answer:** "Yes, hold them": STRIKE's cable plucks are held by PANIC until the user restarts a source (PR-4, PT-06). Step 2, the trigger type and S&H, is next.
- **Not done:** cross-format qualification; RT-13 and A47's held-out qualification; no install, merge or release.

## 14. Step 2: the trigger type and the sample-and-hold (2026-12-10, A67)

| Asked | Done |
|---|---|
| "2. Typed trigger infrastructure and sample-and-hold" | [A67-step2.txt](evidence/A67-step2.txt): HITS's two trigger outputs, the S&H's four ports, a trigger input acting once per rising edge with its minimum interval; TG-01 to TG-03 and PT-05's S&H half seen red, then green |
| "Preserve strict distinctions between audio, CV and trigger cables" (D9) | A cable across types refused both ways (TG-01); a trigger cable has no depth and no DEPTH badge |
| PANIC and autonomous triggers (PR-1, PR-6) | PANIC keeps the S&H's value and does not hold its trigger; with MIC held nothing triggers it, the output exactly silent (PT-05). RECEIVE and MIC untouched |

### Readiness at A67

- **Still red, none re-baselined:** A63's 17 lines, and **PG-11, new:** in the plug-in's editor, the plug point it grabs is now inside the neighbouring socket's reach. A decision for the owner: move PG-11's grab into the plug's free part (7.25 px, 7.50 before), or change the field.
- **Also red, new:** TG-02's static check. The tuner's static reaches RADIO's HITS and LEVEL, and fires RADIO's HITS trigger, against C5.2's "broadcast-only" (the same on main).
- **For the owner:**
  - Confirm that only a restore clears the S&H (C4.3), not NEW, CLEAR or "WILDBAND".
  - The static: keep RADIO's followers on the broadcast with its static, or take them before it. The second would change every retune in the default patch (inferred, not measured).
- **Built with step 2:** PR-4 (D21), STRIKE's plucks held by PANIC until a source is restarted, with PT-06's sample-and-hold form.
- **Next:** step 3, DRIFT's audit and port, with PT-06's DRIFT form.
- **Not done:** cross-format qualification; RT-13 and A47's held-out qualification; no install, merge or release.


## 15. A67's review, and step 3: DRIFT (2026-12-10, A68)

| Asked | Done |
|---|---|
| "1. PG-11: Correct the test's grab point if the cable plug remains genuinely accessible. Do not weaken its assertion." | The plug stays reachable: PG-11 now searches the cable from 16 to 30 px for a point the field itself reports as that cable's end and no socket, and requires it (stricter than the fixed 22 px it replaces). With DRIFT's 15 new sockets the field would have been denser: the editor is 1260 px wide (980 before) and the standalone's minimum 1100 (860), which keeps the sockets' reach at 13.7 px in the editor and 11.9 px at the standalone's minimum, as before. Hit targets and gestures unchanged. PG-11 passes |
| "2. Tuner static" | a8c1b61: RADIO's HITS trigger output is broadcast-only; AUDIO, LEVEL and HITS CV unchanged; TG-02 red, then green, not re-baselined; RT-01's 12 passing forms unchanged |
| "3. Sample-and-hold: Confirm the proposed lifecycle." | Kept through PANIC, CLEAR, NEW and "WILDBAND"; a restore sets it to 0. Engine (DQ-12) and plug-in (the state check: 0.2483 kept through all four; 0 after a restore; red when NEW clears it) |
| "4. PLAY and PANIC" | a8c1b61: only a PLAY that restarts LOOP releases STRIKE's hold; red, then green. No trigger raises the count (for step 4) |
| "5. PANIC concurrency" | a8c1b61: a deterministic order at both shells, red then green; the gap from RECEIVE's grant to the timer's pass stays registered, not excluded |
| Step 3: "Audit the pinned original Tapestry DRIFT implementation" | [DRIFT-AUDIT.md](DRIFT-AUDIT.md): the source at `48517c8` by digest, its laws, D10 confirmed, every change from the original |
| "Preserve its musical behavior and parameter laws" | DQ-01: the core against the original compiled beside it, bit for bit, six rates, 36 checks (36 of 36 fail with one constant changed). The knobs in the original's ranges and defaults |
| "two independent instances"; "outputs A, B and normalized C"; "independent trigger outputs at new random segments" | DQ-03 to DQ-12: A, B, C = clamp ((A + B) / √2), and A> and B> at each new segment (359 in 60 s at SPEED 1) |
| "Verify modulation and cross-modulation, seed persistence, instance isolation and PANIC behavior" | DQ-11 (nine cables among A, B and C, equal to a model bit for bit), DQ-13 (seeds saved, restored, restarting the trajectory), DQ-10 (B moved and modulated, A unchanged bit for bit), DQ-12 and PT-05, PT-06 (DRIFT moves through PANIC; STRIKE fed by DRIFT held until a source restarts) |
| "Maintain existing CV, routing, state and patching compatibility" | Saved IDs and every existing parameter's position unchanged; DRIFT's eight appended with version hint 7; an older state restores DRIFT's defaults (GC-3) |

### Readiness at A68

- **Still red, none re-baselined:** A63's 17 lines. PG-11 and TG-02's static check now pass.
- **For the owner:** DRIFT's outputs are clamped to ±1 (the original's 5 V); the original reaches ±2 with RANGE high or OFFSET off-centre, where WILDBAND's flatten ([DRIFT-AUDIT.md](DRIFT-AUDIT.md) §6).
- **Not done:** DRIFT's panel and MIDI learn (no production UI in this step); cross-format qualification; RT-13 and A47's held-out qualification; no seal, install, merge or release.
- **Next:** step 4, LOOP's slice trigger.


## 16. A68's review: DRIFT's range, controls and MIDI; then step 4 (2026-12-10/11, A69)

| Asked | Done |
|---|---|
| "preserve the original DRIFT A and B output range of ±2, corresponding to ±10 V in Tapestry. Preserve 1 = 5 V; do not halve all values to fit ±1. Do not prematurely clip A and B." | A and B are the core's output, unclipped (DQ-14: red against A68's clamp, then green). Nothing halved |
| "Retain the approved C = clamp((A+B)/√2, −1, +1), calculated from A and B before destination clamping." | C from the unclipped A and B (DQ-05 over ±2, DQ-15) |
| "Preserve existing CV source ranges, attenuverter ranges, destination combination laws and destination clamping." | Unchanged. One cable into a control input is now clamped to ±1 as several cables already were (C2.2): an identity for every source within 1, the original expression kept there |
| "Audit the complete signal path for assumptions that every bipolar source is bounded to ±1." | Every reader of a control output ([A69.txt](evidence/A69.txt) §2). Three paths read one cable unclamped: a control input (DQ-16), STRIKE's back-off (DQ-17, it went to −0.323) and STRIKE's pluck velocity (DQ-17, 0.95 at COUPLE 0.5); each red, then green |
| "Verify high RANGE, non-centered OFFSET, positive and negative attenuation, correlated generators and cross-modulation." | DQ-14, DQ-15, DQ-16 (depths ±1, ±0.5), DQ-15 correlated, DQ-11 |
| "Document and test the intentional differences from the original." | [DRIFT-AUDIT.md](DRIFT-AUDIT.md) §3 (4, 5): nothing past 1 reaches a destination; DRIFT's IN takes 1 where the original's takes 1.4 (DQ-15, DQ-16) |
| "expose SPEED, RANGE, OFFSET and MIX for both DRIFT generators in the standalone and plug-in development editors" | Eight ordinary knobs in a row of their own in both; each window 72 px taller; the patch field and its sockets unchanged (EditorCheck and the hosted editor check; SettingsCheck and DepthCheck were cited on older binaries and wait for the window run: [A69.txt](evidence/A69.txt) §8, §14) |
| "Register DRIFT's controls for MIDI mapping." | MIDI targets 54 to 61 after the mixer's, saved by ID; every earlier number unchanged (DQ-18, DQ-19, each seen red) |

### Readiness at A69's corrections

- **Still red, none re-baselined:** A63's 17 lines.
- **A finding:** rewriting an existing expression changed its rounding (RT-01, arm64's fused multiply-add); kept as it was where the values are within 1 ([A69.txt](evidence/A69.txt) §3).
- **Not done:** cross-format qualification; RT-13 and A47's held-out qualification; auval (nothing installed); no seal, install, merge or release.
- **Next:** step 4, LOOP's slice trigger.

### Step 4 and the audition (A69)

| Asked | Done |
|---|---|
| "After these corrections, proceed with step 4, LOOP's slice-playback trigger, including the previously approved PANIC rearming policy." | `loop.play_in` (PLAY): the splice once to the end of its gene, then STOPPED (D14 (B)); 20 ms (D11); any trigger output (D9 (b)). PANIC holds it until a PLAY that restarts LOOP (PR-2, PR-3); it counts in no PLAY (PR-4). LT-01 to LT-09, PT-01 to PT-04, PT-08, each red before its code ([A69.txt](evidence/A69.txt) §10, §11). The 46th input: each window 30 px wider (§12) |
| "Prepare a focused combined modulation audition covering DRIFT, sample-and-hold, bipolar CV, multi-source modulation, trigger routing and LOOP's slice trigger." | [MODULATION-AUDITION.md](MODULATION-AUDITION.md): nine rows, each a cable list (A to I), the intended differences and the limitations. Nothing rendered; no candidate sealed: awaiting your authorization |
| "Preserve the accepted audio DSP and patching behavior." | With nothing patched into PLAY, LOOP and the suites as before (LT-07, §13); the gestures unchanged |

**The window checks** on step 4's tree, after the owner's "Yes, run them": SettingsCheck 129, DepthCheck 79, EditorCheck 33, the hosted editor 28 (after a correction to one of its click positions), each 0 failed ([A69.txt](evidence/A69.txt) §15). Everything else: the suite as at A63 (17 lines, none re-baselined), PANIC 298, lifecycle 41 and 52, the plug-in's full mode 86, tuner 28, the state check 144, each 0 failed.

**For the owner:** PR-2's rearming gesture is read conservatively. Only a PLAY that restarts LOOP rearms the trigger; a new capture after PANIC plays, but the trigger stays held until PLAY stops LOOP and starts it again (the guide's row H). **Answered in A69's review:** a completed new capture rearms it too (A70, below).

### A69's review: the capture rearm, the shell check, row B and the candidate (A70)

| Asked | Done |
|---|---|
| "Approve one additional rearming gesture: successfully completing a deliberate new capture that produces a playable loop." (and its seven rules) | The user's CAPTURE that completes a new loop's capture, leaving LOOP PLAYING, rearms the trigger; no PLAY counted, so STRIKE's hold is untouched. A start, CLEAR, PANIC, a retune, the reel's end and a layer's end do not; PANIC outranks a CAPTURE in its block. PT-04 amended, PT-09 new ([A70.txt](evidence/A70.txt) §2, §3) |
| "Update PR-2, the associated regression tests and audition guide row H." | PR-2, PR-3 and C7.10 in the design review; LOOP.md §12; the ports table; row H rewritten |
| "Add focused shell-level PANIC coverage for LOOP's slice trigger" | PT-10 in the PANIC check, the editor's path and CC 120, with a positive control; red against the engine without the rearm, then green (§4) |
| "Include an additional test in row B demonstrating that reducing DEPTH allows DRIFT's extended ±2 output range to modulate a destination without prematurely flattening." | Row B's second step, DEPTH +50 %; DQ-16 counts the intervals at the input's clamp: 42267 at depth ±1, 0 at ±0.5 (§5) |
| "Authorize deletion of this session's 2.7 MB scratch folder after verifying that nothing unique or required remains." | Checked, three helpers moved, then removed by the storage guard (§6) |
| "Once the corrections and regression checks pass, seal auditions/p2-modulation-1 from the final committed revision." | Sealed from `29a1a5c` (documents only after `48b7c95`), 145 files, its checksums verified before and after its checks; the other candidates unchanged. On its own binaries: the suite's A63 lines only, PANIC 304, lifecycle 41 and 52, tuner 28, full mode 86, state 144, each 0 failed. The window checks, after your yes, from inside the folder: EditorCheck 33, DepthCheck 79, SettingsCheck 129, the hosted editor 28, each 0 failed ([A70-seal.txt](evidence/A70-seal.txt) §5) |

**Readings, for the owner:** a layer completed after PANIC (OVERDUB on) is not a new capture and does not rearm; "empty" is read as LOOP EMPTY after the capture, so a capture of silence (LOCAL still held) is a playable, silent loop and rearms ([A70.txt](evidence/A70.txt) §2).

### The complete modulation and control coverage audit (A71)

| Asked | Done |
|---|---|
| "Perform a read-only, source-level audit of the current instrument." (every module and utility; the planned ones apart) | [CONTROL-COVERAGE-AUDIT.md](CONTROL-COVERAGE-AUDIT.md), read against `285b8f8`, whose code is the candidate's (`29a1a5c`). Nothing built, run, sealed, installed or merged |
| "Create a table with one row per parameter, control, switch or musical action." | §2: one table per module, with every column asked, and the registry by module (§2.14) |
| "Identify every continuous musical control lacking a CV input." | §3: 26 of 49, none excluded; a law for each proposed destination, with the exceptions (TUNE, COUPLE, the master LEVEL, KORUPT's programs, LOOP's SIZE and SPEED, VOICE WET LEVEL) |
| "Register LOOP NEXT as a mandatory trigger input." | `loop.next_in`, registered as mandatory here and in [PORTS-AND-PARAMETERS.md](../PORTS-AND-PARAMETERS.md). Its proposed contract: the audit's §5.1 (read in the source; untested) |
| "RECEIVE, MIC authorization and PANIC must not become autonomous modulation destinations." | Recorded as never destinations, with the other user-only actions (§5) |
| "Compare KORUPT, LOOP and DRIFT against their original Tapestry VCV Rack implementations." | §7, classified. Not recorded anywhere until now: the original's CLEAR SPLICES gate |
| "Using the complete proposed inventory, calculate…" | §8: 79 to 92 inputs (the mask holds 64), 116 to 154 ports (the index holds 127); 64 cables enough for today's patches, not for the inventory |
| "Update PORTS-AND-PARAMETERS.md to accurately reflect the implementation" | Corrected against the source: 83 ports, the fifty host parameters, KORUPT's and LOOP's ports built, DRIFT's MIDI targets, the patch's settings, the standalone's unsaved DRIFT seeds |
| "Stop for owner review of the complete inventory." | Stopped. Twenty-five decisions (OD-1 to OD-25) and a sequence are in the audit's §9 and §10 |

### A71's review: the expanded modulation, built (A72)

The owner accepted the audit and gave OD-1 to OD-25 and an eight-step sequence. Each step was committed and pushed as a checkpoint on `p2/explicit-patching`:

| Step | Commits | Evidence |
|---|---|---|
| 1 | `8910e88` | |
| 2 | `80a2ac5`, `02ccf41`; the field's wrap `56c89f3` | [A72-capacity.txt](evidence/A72-capacity.txt), [A72-patch-field.txt](evidence/A72-patch-field.txt) |
| 3 | `e565ece` | [A72-korupt-cv.txt](evidence/A72-korupt-cv.txt) |
| 4 | `5793f17` | [A72-loop-cv.txt](evidence/A72-loop-cv.txt) |
| 5 | `29930c1` | [A72-main-cv.txt](evidence/A72-main-cv.txt) |
| 6 | `44bffbc`, `1981535`, `baa9d00`, `86821d2` | [A72-step6.txt](evidence/A72-step6.txt) |
| 7 | `ebb14aa` | [A72-step7.txt](evidence/A72-step7.txt) |
| 8 | this record's commit | [A72-step8.txt](evidence/A72-step8.txt) |

| Asked | Done |
|---|---|
| OD-1: "Implement all 26 missing continuous CV destinations." | All 26, in steps 3 to 5. MD-49 checks that each of the 51 control inputs still moves what is heard, and that a cable at depth 0 moves nothing |
| OD-2: TUNE within the station's slot | The dial's place in the slot plus COUPLE × s × 0.5, clamped to the slot; the station is always the dial's (MD-22). MD-48: at 0 the cable's detune is the dial's, bit for bit |
| OD-3, OD-4, OD-8: COUPLE; the master LEVEL; VOICE WET's LEVEL | COUPLE is its knob plus the input (MD-19). The master's LEVEL only attenuates (MD-20, and MD-50 with every input cabled). VOICE WET's LEVEL is in its own units, 0 to 4 (MD-21) |
| OD-5, OD-6, OD-7: KORUPT's programs; SIZE; SPEED | Programs step with a quarter-step hysteresis over the full range (MD-05). SIZE has a hysteresis only while a cable is plugged in, and unplugged is exact (MD-13). SPEED keeps its stop band (MD-12) |
| OD-9, OD-10: NEXT and MARK | Step 1, LT-10 to LT-16. NEXT and PLAY in one interval play the new splice, also during N3's fade. MARK's capacity is 16; it is refused while capturing or overdubbing. **Reported, not changed:** MARK has no spacing beyond one frame, as the original |
| OD-11: STRIKE's trigger under the PANIC hold | `resonator.strike_in`, plucking at 0.4, provisional (MD-26 to MD-31) |
| OD-12, OD-15, OD-20, OD-23: MIDI | MODEL, ROOM's CLEAR, OVERDUB and the three levels as MIDI targets 62 to 67 (MD-32, MD-33). MODEL's trigger is deferred. CAPTURE and CLEAR stay the user's |
| OD-13: MUTE gates | Semantics proposed, not built: [CONTROL-COVERAGE-AUDIT.md](CONTROL-COVERAGE-AUDIT.md) §11, with four decisions (GD-1 to GD-4) |
| OD-14, OD-16, OD-18, OD-22, OD-25 | Unchanged as decided: processor switches, DISSOLVE, KORUPT mono, LOCAL, DEPTH by MIDI |
| OD-17: LOOP's outputs | `loop.env_out` (ENV) and `loop.end_trig_out` (END>) (MD-40 to MD-47). LOOP.md §11.6 and the audit record ORGANIZE's CV, clock sync, CLEAR SPLICES and the expander as deferred by OD-17 |
| OD-19: the capacity, an isolated checkpoint | Step 2: 128-bit input sets, 16-bit ports, 128 cables, with no change in behaviour against a baseline (RT-45). Rollback was tested with the sealed p2-modulation-1's binary, not assumed from saving by name (RT-45f) |
| OD-20: CV and MIDI for the three levels; host parameters once production status is set | CV (step 5) and MIDI (step 6b). **No host parameter added:** the owner's production decision comes first, then GC-1 to GC-4 |
| OD-21: DRIFT's seeds saved before reseeding | The standalone saves both seeds (6c (1)), then RESEED (6c (2)) |
| "Add the missing deterministic test for PANIC cancelling a pending LOOP trigger during its fade." | PT-11, step 1. It passed on the code as it was: PANIC already cancelled it |
| "Reassess the final capacity … before feature freeze." | An interim count in [A72-step8.txt](evidence/A72-step8.txt). The full reassessment waits for ATMOSPHERE's and WORLD's inventories, which are not yet defined |
| "The provisional patch field must not impose an arbitrary limit." | Rows wrap at 46 sockets, provisionally; every port is reachable by the mouse (UI-11a) |
| At every checkpoint | PORTS-AND-PARAMETERS.md updated against the source. RT-01's digests identical to step 1's at each step. The checks outside ctest that a step touched ran with it, as its evidence lists, and all of them on the final tree. The known failures were kept, none re-baselined. No renders, diagnostic binaries or seals |
| "Stop for owner review when the expanded modulation implementation is ready for audition." | Stopped after step 8. The guide is [MODULATION-AUDITION-2.md](MODULATION-AUDITION-2.md). No candidate is sealed, and the window checks have not been run: both wait for the owner |

**Not decided here, and still open:**
- LI-01, RT-13, A47 and the RECEIVE/CC 120 gap.
- p2-modulation-1 stays inconclusive, not formally accepted.
- RADIO NEXT and PREV are the next milestone.

### A72's review: dispositions, corrections and the window regression (A73)

The owner accepted A72 **provisionally, for audition, not qualification** (2026-12-11), and asked that the unmodulated DSP, the accepted patching behaviour and state compatibility be preserved. Evidence: [A73.txt](evidence/A73.txt).

**The owner's dispositions:**

| Item | Disposition |
|---|---|
| MARK's spacing | The original's behaviour, no spacing beyond one frame, is kept for this audition. Whether a minimum splice spacing is musically desirable is assessed at the audition |
| ENV | Stays before LOOP's LEVEL: LOOP must remain usable as a modulation source whatever its audible level |
| STRIKE's trigger | 0.4, provisional, pending the audition |
| RESEED | Saved with the ordinary state. No continuous disk writes |
| OD-20 | The production host-parameter decision is deferred to the control-contract review |
| Wet parameters changed during PANIC | Kept as they are, consistent with any other knob change |
| MUTE gates | GD-1 (CV sources only), GD-2 (high from 0.5, low below 0.4), GD-3 (one cable per gate input) and GD-4 (OR with the manual mute) accepted. Manual mute state, MIDI mappings and host automation are preserved, and a gate never overwrites the underlying parameter. Registered in [CONTROL-COVERAGE-AUDIT.md](CONTROL-COVERAGE-AUDIT.md) §11, **not built before the A72 audition**. Its G3 and G5 corrected: a negative depth changes the signal's polarity, which for a unipolar source is not a logical inversion (the gate is then never high) |

**Corrections of A72's claims** (the original text stays; dated corrections in [A72-step8.txt](evidence/A72-step8.txt) and the other A72 records):
- **MD-49** measures that each of the 51 control inputs changes a combined digest of the master's every sample and every output port's value at each block's end. It does not establish an audible change control by control. The row "OD-1" above says "still moves what is heard": read it as this. The test's message now says what it measures; its assertion is unchanged (`8b948cb`).
- **MD-52** establishes an exact return to the knob for the 27 targets the engine exposes to it. It is not exhaustive coverage of the 49 continuous controls: the resonator's six, ROOM's nine and DRIFT A's and B's eight are not reached. Its message now names them (`8b948cb`).
- **RT-01's unchanged digests** establish equivalence for RT-01's twelve configurations at three rates, not universal DSP equivalence. The row "At every checkpoint" above is read as this.
- **Mandatory before Windows qualification:** the 128-bit input set (`Mask`, `src/Patch.h`) is `unsigned __int128`, which Clang and GCC have and MSVC does not. A portable form (two 64-bit words, or `std::bitset<128>`) must replace it, with RT-45's capacity checks re-run, before any Windows qualification.
- **RT-41's six failing lines against `p2-modulation-1`:** established, no longer inferred (A73.txt §1). That build reads the explicit patch, keeps it exactly, and plays it sample for sample as this build does (0 of 288768 samples differ, in all eight explicit cases). `p2-modulation-1`'s own plug-in check, run against its own bundles, fails the same six lines, so no A72 code causes them. RT-41's "exact zeros" assertion is for builds that cannot read the patch (obligation D). For this build, obligation C applies, and it is met. **Proposed to the owner, not made:** limit RT-41's exact-zeros assertion to older builds that drop the explicit patch, and keep A73's sample comparison for those that keep it. Until then the six lines stay red, as recorded.

**The window regression and the candidate (A73.txt §2 and §3):**
- **Checks passed on fresh binaries (`8b948cb`):** EditorCheck 33 of 33, SettingsCheck 134 of 134, DepthCheck 106 of 107. DepthCheck's new section 4f covers the owner's patching contract on the wrapped field, at the smallest and the default window, by AppKit events:
  - either end;
  - fan-out and fan-in;
  - moving and pulling out either plug;
  - overlapping plugs;
  - Shift and Escape;
  - DEPTH at 0, −100 and +100 %;
  - refusals without loss;
  - cables between the lines;
  - presses at the lines' ends inside and outside a socket's reach.
- **Its one failure is a product regression of the wrap.** At the default size, which is also the plug-ins' fixed size, the amount box (badge) of a cable into the lower input line can sit on an upper-line socket: 131 of 363 pairs have its centre there. The box hides the socket. A press on the box goes to the socket, not to the cable: A61's "a badge belongs to its own cable" is lost. It was measured with another cable selected, which stayed selected.
- **Not run:**
  - the hosted editor (AU and VST3);
  - RT-41's standalone part;
  - two further DepthCheck runs, which were INCONCLUSIVE because AppKit events stopped being delivered while no one was at the computer.
- **`auditions/p2-modulation-2` is not sealed:** the owner's condition, "if the window checks pass and no new product regressions are identified", is not met. No UI was changed (no production UI is authorized).

**For the owner:**
- **The badge.** Either authorize a minimal fix of the provisional field, written test-first against 4f's failing line, and then the seal: a lower-line cable's badge placed clear of the upper line's sockets, nothing else changed. Or accept it as a known limitation for this audition and seal as it is. Either way, the hosted editor, RT-41's standalone part and DepthCheck run again at the seal, from the candidate's binaries.
- **RT-41's scope**, as proposed above.

**Not decided here, and still open:** LI-01, RT-13, A47 and the RECEIVE/CC 120 gap. p2-modulation-1 stays inconclusive, not formally accepted. RADIO NEXT/PREV and the second receiver wait for the modulation audition.

*(Corrected the same day, A73.txt §4: the checks above ran on product binaries built at `8b948cb`. DepthCheck's 106 of 107 is the run of check code `c9937e7`. That run observed only that the other cable stayed selected. That the press reached the socket beneath, LOOP SCAN, is inferred from the hit order, the snapshot and an inconclusive run's geometry line. The final check code, `bf0318a`, has no conclusive run. That badges were clear before the wrap, and that only lower-line cables are affected, is reasoned from the geometry, not measured.)*

**The window checks completed with the owner present (A73.txt §6, binaries `2ccf16a`):** EditorCheck 33 of 33, SettingsCheck 134 of 134, RT-41's standalone part 3 of 3, the hosted editor 34 of 34 (VST3 and AU, cables between the lines saved and restored). DepthCheck at its final code (`bf0318a`) is conclusive, 106 of 107: the badge line alone fails, as before. Every item of the owner's patching contract passes but the badges' hit-testing at the default size. The candidate stays unsealed until the owner decides on the badge.

**The owner: "Fix it, then seal" (A73.txt §7).** The test first: DepthCheck 4f's badge line, red at `2ccf16a`. The fix: a cable into a lower input line has its amount box at the place nearest 0.55 of the cable where it meets no socket's reach. Cables into the first line keep A72's place. DepthCheck: 107 of 107, the lower line's badges clear at both sizes (232 of 363 with a point on a socket at the default size before, 0 now).

*(Corrected the same day, A73.txt §7: "only lower-line cables are affected" and "at the smallest window no box covers a socket" were inferences, and wrong.)* Measured since, at A72's placement, which the fix keeps for them: the box of a cable into the **upper** input line has a point on a socket for 299 of 313 output and input pairs at the smallest size, and 76 of 313 at the default size. Not caused by the fix; whether it is older than the wrap was not measured. The same rule applied to them clears all but 9 at the default size and 180 at the smallest (by three points of the box, on an uncommitted build); those 180 have no clear place on their own cable.

**For the owner, before the seal:** apply the same rule to cables into the upper line too (it remains 180 at the smallest standalone size and 9 at the plug-ins' size), or keep the fix to the lower line as offered and list the upper line as a known limitation of this audition. Drawing a badge off its cable would clear every case, but it is a design change, not proposed here.

**The owner's decision (2026-12-11):** "Don't sweat it too much for now because we're gonna change that ui anyway. As long as it's functional, you can just document it as UX limitation for now." The upper input line's amount boxes stay as A72 draws them. They are a UX limitation of this audition, in the guide's "Known limitations". The lower line keeps A73's fix. No further change to the field: its UI will be redesigned. The seal follows from the next commit; its record is `docs/p2/evidence/A73-seal.txt`.

### The p2-modulation-2 audition (A74, 2026-12-11)

**The owner's verdict: conditional acceptance.** 13 items passed, one is a concern, one was not tested. These are musical and interaction acceptance decisions by the owner, not formal numerical qualification.

**By the guide's 15 items** (MODULATION-AUDITION-2.md, section 2):

| Item | The owner |
|---|---|
| 1. The wrapped patch field | Accepted (patching interaction included) |
| 2. Every continuous control as CV | Accepted |
| 3. KORUPT's programs | Accepted (program modulation included) |
| 4. LOOP's continuous controls | Accepted |
| 5. LOOP's NEXT, MARK and PLAY | Accepted. MARK keeps its original spacing behaviour (confirmed) |
| 6. LOOP's ENV and END>, LOOP into itself | **Split.** END> into NEXT accepted. ENV is a concern, not an established defect: "I'm not sure ENV works, but END> into NEXT does work." Investigated in A74 (evidence/A74.txt) |
| 7. TUNE and STATIC | Accepted |
| 8. VOICE's blend, COUPLE, DISSOLVE, VOICE WET | Accepted |
| 9. The mixer and the master | Accepted |
| 10. STRIKE's and ROOM's CLEAR triggers | Accepted as functions. STRIKE's provisional strength, 0.4, is too soft: 0.6 proposed for the next audition |
| 11. DRIFT's RESEED | Accepted |
| 12. The new MIDI targets | **Not tested** (no MIDI controller connected). Not an owner pass |
| 13. Saving and restoring | Accepted |
| 14. PANIC | Accepted |
| 15. Overall | Accepted |

**Revised:** OD-17's omission of CLEAR SPLICES. The owner asks for **CLEAR MARKERS**, distinct from CLEAR (CLEAR LOOP): it removes every user splice marker and keeps the recording (specified in LOOP.md, section 13, before its tests). Tapestry's other deferred features stay deferred.

**The production patch field's requirements** are registered in the roadmap (P4).

**The sequence, in isolated checkpoints:**
1. ENV, investigated; any established defect corrected test-first.
2. STRIKE's trigger strength.
3. CLEAR MARKERS.
4. The four MUTE gate inputs (GD-1 to GD-4).
5. RADIO A's NEXT and PREV (C6). They never authorize reception, rearm PANIC or form an uncontrolled retuning loop.

Capacity is reviewed after these ports. The work stops for review before the second receiver, and no candidate is sealed without the owner's authorization.

**Where it stands (2026-12-11).** All five are done, each in its own commit. None has been auditioned. The owner authorized sealing this build ("Yes, seal it"): `auditions/p2-modulation-3` is sealed from `5a6037e`, for audition only ([the seal and its checks](evidence/A74-seal.txt)). Nothing is installed, merged or released. Its guide is [MODULATION-AUDITION-3.md](MODULATION-AUDITION-3.md). The window checks passed on the same source, RT-41's standalone part included, not on the sealed bytes. Measurements: [evidence/A74.txt](evidence/A74.txt).

| Checkpoint | Result |
|---|---|
| ENV | **No defect found;** no DSP changed. ENV equals the original's follower. The guide's patch could not show it, so it has a new one (MODULATION-AUDITION-2.md, item 6) |
| STRIKE's trigger | 0.6, provisional. 3.2 to 3.5 dB over the 0.4 hit, inside the resonator's accepted limits. The CV is unchanged |
| CLEAR MARKERS | Built: a control, a MIDI target and `loop.clear_markers_in` |
| MUTE gates | Built: `mixer.mute_1_in` to `mixer.mute_4_in` |
| RADIO NEXT, PREV | Built: `radio.next_in`, `radio.prev_in`. Events move the selection; RECEIVE alone connects |
| Capacity | 87 of 128 inputs, 126 ports. The field has room for five more inputs before a third line |

**For the owner:** whether 0.6 is strong enough; whether LOOP should have the original's auto-level, which was left out without a recorded reason; and D13's reading, above all that a steady stream of events uses its 20 requests in about 20 s and then waits about 40 s ([the review](MODULATION-DESIGN-REVIEW.md), §6).

**Still open:** RT-13, A47, RP-05, RT-01 row 10, LI-01 and the RECEIVE/CC 120 gap. The 17 failing lines are kept, not re-baselined.

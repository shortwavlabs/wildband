# WILDBAND — P1-R: the final configuration, its qualification, and what is outstanding

On `p1/r8-convergence` (PR #38), after the owner's acceptance ([R8 review](OWNER-R8-REVIEW.md)). **Reviewed and accepted for development installation, 2026-12-01 ([decisions](OWNER-P1R-REVIEW.md)); installed (section 7); stopped for the owner's host tests. Not merged.** Integration review and merge plan: [P1R-INTEGRATION-PLAN.md](P1R-INTEGRATION-PLAN.md). Sections 1 to 6 are as they were before that review, except where a line says so. How it came about, and every figure that stands behind a decision: [R8's record](RINGS-R8.md), of which this is the end. Candidate: `auditions/p1r-candidate` (section 4). `auditions/p1r-r6`, `p1r-r7` and `p1r-r8` unchanged.

## 1. What is played, the same in the standalone, the AU and the VST3

| | |
|---|---|
| Resonator | Rings alone; modal (default), sympathetic strings, inharmonic string; what rings is kept across a switch; 48 kHz inside, R7's resampler |
| STRIKE | The pluck beside the broadcast; **response Organic**. Fixed: nothing to choose, nothing to save. A LAB response saved by an older standalone is left in its file and not read |
| DISSOLVE | Five places; R6's levels with the loop after the resonator saturating at a quarter. New instrument: half before, half after. Older plug-in sessions: off |
| FEEDBACK in the sympathetic strings | As upstream (default), or damped **at the output**, not inside the resonator |
| DRIFT | A position (default), or a movement |
| Modal centre | STEP OVER, **crossed in 5 ms** (section 2) |
| Output | The safety clip as accepted; oversampling with P2's mixer |
| The LAB | Gone from the standalone, with its two comparisons. Nothing in any shell offers the centre as upstream, R6's loop, Held, Fast or Rings' own pluck; the engine keeps them only as what gates compare with |

Parameters, IDs, order, defaults and automation: untouched. State 3, migration and the standalone's settings: as [R8](RINGS-R8.md), section 0, has them.

## 2. STEP OVER's crossing

The owner heard no disturbing tick, and the original check failed: 0.061 to 0.079 at Rings' own output (limit 0.03), up to 0.035 at the engine's at LEVEL 0.5 and 0.141 at LEVEL 1.0. Both stay on record. **Evaluated and applied: the crossing takes 5 ms instead of half a millisecond**, because it changes nothing else:

- below Rings' limiter, every sample outside the 5 ms of a crossing is the jump's own (8 movements, at rest and moving: 0 differ); with the limiter at work (loud input) within 0.15 dB in any 50 ms, gone in half a second;
- at rest it is the jump, sample for sample; the other two models are not touched;
- no side dips deeper while crossing than with the jump (10.6 dB against its surroundings; upstream's centre 77);
- the check, at its original place and limit: **0.0013 at most: met** ([figures](evidence/r8-crossing-final.txt); longer crossings dip, shorter ones tick: [R8](RINGS-R8.md), section 7).

**RP-19** otherwise: the twenty named modal settings are the accepted exception, as [R8](RINGS-R8.md) section 4 lists them; the measurements and the criterion stand. No stereo research was reopened.

## 3. RP-21: what the failures are

**A correction to what I said before.** I had put the connected failure down to the loop's sensitivity, on the strength of a one-float-step perturbation, and then withdrawn the part about conversion. Proper controls show a third thing, and it explains all three failing lines ([figures](evidence/rp21-silence-first.txt)):

1. *Perturbations of the same spectrum and level* as the converter's difference at Rings' output do 10 to 15 dB **less** than that difference itself, and the result scales with it decibel for decibel. So the difference did matter, and sensitivity alone was not the explanation.
2. *Which piece of it matters:* the first 20 ms, alone, gives −78.4 of the −78.7 dB; everything after them −109 dB or less.
3. *Why:* the registered records begin with the sound at full level at their first sample. The reference ("the same sound without alias") is made with a linear-phase brick wall, which rings before an onset; at the record's first sample there is nothing before it, so the reference itself is wrong for a few milliseconds. The half second left out of the measurement hides that, except where a processor carries it on: DISSOLVE's regeneration.
4. *With half a second of silence before the same signals*, the sound's first half second still left out: the connected case −121.4 (was −78.7), the exploratory ones −113 and −112 (were −73 and −70), and **the two registered cases of DISSOLVE alone −138 dB and −198.7 dBFS** (limits −90 and −150; were −87.1 and −146.6).

Conversion still contributes, up to −92.8 dB connected with hits and cables, and it is measured, not assumed away. On this evidence what made the three lines fail is the way the gate starts its records, not something the instrument does when it plays; and that is a statement about these lines, not about conversion.

**Both sets were run on the final configuration** ([registered](evidence/rp21-gate-final.txt), [with silence first](evidence/rp21-gate-silence-first.txt)):

| Worst of the four rates (five when connected), dB | Registered, 108 lines: **3 fail** | Silence first, 92 lines: **0 fail** |
|---|---|---|
| Output clip alone, default / maximum drive (limits −90 / −80) | −123.9 / −86.6 | −123.9 / −86.6 |
| Output clip at DISSOLVE alone's drive (+11.7 dBFS RMS) | −123.9 / −83.5 | −123.9 / −83.5 |
| DISSOLVE alone, as registered (R6's loop, centre as upstream) | **−86.6: 2 of 6144 cases at 44.1 kHz fail** / −84.1 | −117.9 / −103.6 |
| DISSOLVE with the loop it has after the resonator, centre as upstream | **−86.6: the same 2 cases** / −98.6 | −117.9 / −102.2 (apart, see below) |
| DISSOLVE with the loop it has after the resonator, centre stepped over | −107.3 / −101.7 | −117.9 / −102.2 |
| Connected as played, DISSOLVE off | −123.1 / −111.1 | −123.0 / −111.1 |
| Connected as played, half and half | −99.9 / −94.0 | −101.0 / −94.1 |
| The same with hits and every cable, DISSOLVE off | −122.3 / −100.4 | −122.3 / −103.2 |
| The same with hits and every cable, half and half | −98.5 / **−78.7: 1 of 1920 cases at 44.1 kHz fails** | −100.1 / −92.8 |

Drives, written down before the products: +5.8 dBFS RMS into the clip with Rings in the path, hits, COUPLE and cables; +11.7 with DISSOLVE alone, where nothing is converted. The 16 registered lines that the second set leaves out: the clip at +5.8 (it is measured at 6.2 and 11.7), and the loop after the resonator with the centre as upstream, which no shell plays. Because that one fails in the registered set it was measured apart, in a scratch copy of the gate: 8 lines, 0 fail ([figures](evidence/rp21-silence-first.txt), 4).
The lines at 48 kHz measure nothing: nothing is converted there.

**Disposition.** The registered set, its definitions and its failing lines stay as they are, as registered. Thresholds unchanged, for everything and for future processors.
- The two historical cases: accepted exceptions of the registered measurement, as reviewed; now also explained.
- The connected line at hold: an exception of the registered measurement *for that one named case* (modal, note 78, sweep, half and half, 44.1 kHz, LEVEL 1.0, FEEDBACK at the stop with a cable, the radio's cable in PITCH), on the evidence of points 1 to 4. It is not an exception for regeneration in general: with silence first, the same configurations meet the threshold and are held to it.
- **Proposed for review, and since adopted by it (2026-12-01):** from here on RP-21 is measured with half a second of silence before every signal, the rest as registered. The amendment, the whole inventory run with it, onsets and sustained feedback: [RP-21](RP-21-INVESTIGATION.md), "Amendment of the method" and "Results". The results there also correct point 3 above for the two historical cases (the loud edge is Rings' own first block after a reset, not the input) and **report new failures**, in the *after* place above all, which the registered connected set does not have.

## 4. Gates, on the final configuration

Candidate: commit `9a1bb13`, built from nothing, 98 files with their digests; every bundle's seal and build record checked when it was made. The product's code has not changed since `5fc13f2`; what came after are test tools, documents and the build's last signing step. [Digests and every result below](evidence/p1r-final-candidate.txt), run from inside the folder (the suites with other defaults and ThreadSanitizer are scratch builds of the same commit); the folder was whole before and after. The branch's head was the candidate plus documents when this was written. **It is not any more:** the RP-21 gate (`tests/RingsTests.cpp`) changed after it, with the method the review adopted. `src`, `third_party`, `tools`, `cmake` and `CMakeLists.txt` are the candidate's (`git diff --stat 9a1bb13.. -- src third_party tools cmake CMakeLists.txt` is empty), and the candidate's folder is untouched.

| Gate | Status | Result |
|---|---|---|
| RP-01, RP-18, RP-20 | PASS | ctest 6 of 6 (pins, manifest, identity); nothing offers the original resonator; macOS 12.0 in the four executables (compilation evidence; no older system was run) |
| RP-02, 04, 05, 07, 08, 11, 13, 14, 22 | PASS | `wildband_rings_tests` 568, `wildband_tests` 1048, 0 failed. Organic in the production runs; a fault put in on purpose (the plug-in on Held, the standalone on Held) is caught in each shell |
| RP-03 | As recorded | Resampler unchanged since R7 |
| RP-06 | PASS | ThreadSanitizer 0 reports, also moving through the modal centre with plucks and damping; control reports 2 |
| RP-09, RP-10 | PASS | Again at their registered lengths with Organic and the 5 ms crossing: silence as at R8; 15 runs of ten minutes, peak 0.8900, 0 not finite, 0 faults |
| RP-12, RP-15 | PASS | 104 checks on the very AU and VST3, 14 state, 45 settings: parameters and their order, state 1 to 3 and the standalone's settings, what is saved and restored, and every model, place and mode is the engine's own samples, 0 differ at 44.1, 48 and 96 kHz. Cross-format: the standalone's `Instrument` against the engine, and the plug-in's against the engine, with Held as the control that must differ |
| RP-16 | PASS | CoreAudio, MiniFuse 1, the candidate's app, machine idle ([figures](evidence/coreaudio-rings-final.md)): worst callback 5.8 % of the period with DISSOLVE off, **6.2 % half and half** (limit 12), **7.3 % with the model switched every second** (limit 20), all at 96 kHz / 32; 28 windows, the radio live in all of them (100 %, mean level 0.53 to 0.80), 0 late callbacks, 0 underruns, 0 faults; the positive control is counted |
| RP-19 | **EXCEPTION**, 20 named settings (accepted); **the crossing: met** | Sections 2 and [R8](RINGS-R8.md), 4 |
| RP-21 | **NOT MET; failures on record; the connected-path work deferred to P2's exit gate (a planning direction, not a pass)** (updated 2026-12-01) | Registered set: 3 of 108 lines (3 settings). Amended method, settled: 0 of 108. Onset at the input: 4 of 108 lines (14 cases). Onset at the output (revision): 67 of 68 run pass, 1 fails (the accepted +11.7 dBFS stress result), **40 not run**. Sustained feedback: **4 of 48 lines, 6 cases, 3 settings** (genuine conversion-related product amplified by DISSOLVE's build-up). Controls OC2 and OC4 open; M4′ and M6′ accepted in principle. [Lines and settings](RP-21-INVESTIGATION.md) ("Results of the revisions") |
| Reset, PANIC, RECEIVE | PASS | A reset, PANIC or prepare makes a new engine; RECEIVE against the bundles as built 38 + 52 checks; tuner 28 |
| Latency | Headless PASS; in a host OUTSTANDING | Reported and real latency agree in every headless check; what a host's bounces show is measured by the owner with `tools/latency_onsets.py` (its self-test passes) |
| DEPTH interaction, real window | **PASS on the final window, 2026-12-01 (section 7): 33 of 33.** Before that: | Tried: the screen was locked, its own control saw that no event arrived, and it counted nothing. It last passed at R8 (37 checks), **before the LAB left the window**; it has not run since. From the candidate's folder: `build/wildband_depth_check_artefacts/Release/wildband_depth_check.app/Contents/MacOS/wildband_depth_check` (a minute, the mouse is its own) |
| **ST-02 with the played response** | **NOT MET as it was run. Review, 2026-12-01: ST-02 is Held's own criterion; Organic answers to SR-04 and the shared requirements** | ST-02 wants the back-off above 0.99 a second after a source comes on (P0's law, which Held keeps: met with the registered defaults). Organic swells in, which SR-04 requires of it: 0.8391 at 0.5 s, **0.9893 at 1 s**, 0.9994 at 1.5, 1.0000 at 2. The check is not changed; the result stays on record |
| What Organic answers for | PASS | SR-02 (a silent source changes nothing, every response), SR-04 (gradual), SR-05 (rhythm) and SR-06 (switching, hostile input, allocation) with Organic in the registered suite; the whole of `wildband_tests` with the played defaults, 1047 of 1048 (ST-01, ST-03, reset, PANIC, boundedness and modulation in them; the one is ST-02); `wildband_rings_tests` 568 with Organic in the production runs, destinations and the like-new checks |
| The suites with the engine's defaults set to what is played | That one check apart, PASS | `wildband_rings_tests` 568, 0 failed; `wildband_tests` 1048, 1 failed (ST-02, above) |
| Rollback | Verified, read-only | 82 of 82 digests; signatures valid; identical to the installed AU (`7168dce8…`) and VST3 (`a5ffbce4…`). `p1r-r6`, `p1r-r7`, `p1r-r8` whole |

## 5. Also found

- **RP-15's reference** ran without flush-to-zero, which every shell sets. With Organic, at 96 kHz, 9474 of 576 000 samples differed by a rounding step (9e-8 at most). The reference now runs in the shells' mode; the gate still compares every sample, 0 differ.
- **The app's signature:** in a build from nothing JUCE's menu resource was copied into the app after our signing step, so its seal was broken ("a sealed resource is missing or invalid"); incremental builds hid it. Found by the candidate tool, which refused. The app is sealed again when the target is complete; the app, the helper, the AU and the VST3 of a build from nothing verify with `--deep --strict`.
- **The build:** macOS's `make` compares times by the second; an edit in the second of the last build was not rebuilt (seen once, caught by a red test that stayed red). Candidates are built with everything anew.

## 6. Outstanding

| What | Needs |
|---|---|
| Installing the candidate; identity; `auval`; RECEIVE against the installed AU | **Done, section 7.** [Procedure](LOGIC-OWNER-CHECKLIST.md), part A: every command from inside the candidate's folder; rollback verified first (checked read-only again on 2026-12-01: 82 of 82 digests, signatures valid, identical to what is installed) |
| Host qualification, AU and VST3 (owner, 2026-12-01): passed in both hosts but for **PANIC in the plug-in, a confirmed defect** (the radio's fade-out rings after the reset; fix proposed, not made), Live's continuous treatment of MODEL (host behaviour), offline renders as the contract says, a real-time recording, Live's recovery after export and CPU figures still to be shown; **latency compensation in a host not tested** (proposed for P2) | [Results](HOST-OWNER-TEST.md); [recommendation](P1R-INTEGRATION-PLAN.md), section 8 |
| The DEPTH check in the real window | **Done, section 7** |
| RP-21 measured with silence first from now on (section 3); ST-02 as Held's check (section 4) | **Decided** ([review](OWNER-P1R-REVIEW.md)) |
| RP-21: the four sustained lines (6 cases, 3 settings; no correction implemented, the 19 kHz band-limit rejected), the 40 output-onset lines not run, OC2 and OC4 open, the +11.7 dBFS clip's operating range | **Approved as a planning direction (owner, 2026-12-01):** carried into P2's mixer, routing, feedback and output-stage qualification, as P2's exit gate (roadmap, PR #32); unresolved work deferred, not a pass and not a relaxation |
| Merging the stack | Authorization, after the above |

## 7. Installed for development (part A), 2026-12-01

Authorized by the owner's review of the same day; done with the candidate's own tools and fixtures, nothing rebuilt. [Every result](evidence/p1r-installed.txt).

| | |
|---|---|
| Before | No host running, neither installed bundle in use; candidate whole (98 of 98 digests), commit, identity and strict signatures as expected; rollback whole (82 of 82), valid, identical to what was installed |
| Replaced | Only the AU and the VST3 (the older two, `7cb9a55`, were moved with the trash command, not looked up there; they are in `auditions/w3-final`) |
| Installed identity | **Both match the candidate byte for byte**: AU `cd137ffb…`, VST3 `45bf8c83…`, commit `9a1bb13`; the running `auval` had the installed file mapped |
| `auval -strict` | **Succeeded**; 10 passes, no warning, no failure |
| RECEIVE, installed AU | 38 + 52 checks, 0 failed. RX-21: 0 connections from `auval`, which runs no message loop, so that zero by itself proves nothing |
| Installed AU and VST3, headless | 104 checks, 0 failed, through the registry and again by path; state 14; latency tool's self-test; RP-05's lines in the evidence |
| DEPTH and selectors, final window | Started from a shell: 33 checks, 4 failed, all the selectors' menus. Started as an app and in front from start to end (recorded): **33 of 33**. That the menus need the app in front is how JUCE behaves; that the first run's was not is inferred |
| After | The candidate's folder whole |

Not done, and not claimed: any host. The two that are on this Mac (Logic Pro 13.0, Live 12 Suite) are the owner's: [sheet](HOST-OWNER-TEST.md). Headless latency says what the plug-in reports and that its sound is that late; what a host does with it is measured there, and **inconclusive if the measurement cannot tell**.

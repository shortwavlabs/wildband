# WILDBAND — P1-R: integration review and merge plan

**Status, 2026-12-01:** host tests done for the AU (Logic) and the VST3 (Live); latency compensation in a host not tested. **Integrated 2026-12-01, as authorized by the owner** (merge commits, in the order of section 5, at the pinned heads; development integration, not release qualification): `main` is `e713ab0`. **PANIC:** the defect of section 2 is in `main` as integrated. Its correction is implemented in draft PR #40, which is not merged and not qualified in a host. Merge commits and the regression: [evidence/p1r-integration-regression.txt](evidence/p1r-integration-regression.txt). The recommendation that led to it is in section 8. Record of the work: [P1R-FINAL.md](P1R-FINAL.md); decisions: [OWNER-P1R-REVIEW.md](OWNER-P1R-REVIEW.md).

## 1. Baseline

| | |
|---|---|
| Pull request | [#38](https://github.com/shortwavlabs/wildband/pull/38), `p1/r8-convergence`, head `d74714c` at the time of writing (this document adds a commit on top) |
| Candidate | `9a1bb13` (`9a1bb1389d9c7bb1a4322e7e0a6ecc8e4b78ca21`), built from nothing; folder `auditions/p1r-candidate`, 98 files, its `SHA256SUMS` itself `b347dc8d…`. Product source on the branch has not changed since (`git diff 9a1bb13.. -- src third_party tools cmake CMakeLists.txt` is empty) |
| Installed for development, 2026-12-01 | AU `cd137ffb7ddc7e1719140741c301d07f91308ad263bf479beb9fec663bf99a31`, VST3 `45bf8c83144ee5c594988ce62191bda3a27e4be7d06837c68650d73f87948b19`, byte-identical to the candidate (re-checked 2026-12-01 after the RP-21 checkpoint). Standalone app `4f90499d…`, ROOM helper `f244ecd8…` (not installed: run from the folder) |
| Installed checks | Identity, `auval -strict` (succeeded), RECEIVE on the installed AU (38 + 52), headless 104, DEPTH and selectors 33 of 33 ([evidence](evidence/p1r-installed.txt)) |
| Rollback | `auditions/w3-final`: 82 digests (`w3-final.sha256` itself `95e005e9…`), signatures valid; the `7cb9a55` AU and VST3 that were installed before |

## 2. Host qualification (done for the AU and the VST3, 2026-12-01)

The owner, at 48 kHz / 64 samples on an Arturia MiniFuse 1, with Logic Pro 13.0 (AU) and Live 12 Suite (VST3), on the installed candidate. Detail and diagnoses: [HOST-OWNER-TEST.md](HOST-OWNER-TEST.md); figures: [evidence](evidence/p1r-host-findings.txt).

| Category | Items |
|---|---|
| **Passed** | Both hosts: build identity, RECEIVE off and live radio, transport and editor, automation, session persistence. Logic: MODEL automation, LEARN, two instances, FEEDBACK at its maximum through the host's controls, recovery after an offline render. Live: discovery, device bypass, musical experience, CPU and stability. Logic's comparison with the standalone: pass with observations (the temporary editor) |
| **Confirmed defect** | **PANIC in the plug-in does not leave silence:** the radio's 20 ms fade-out enters the engine after PANIC's reset and rings, holding at FEEDBACK 1.0 (about −21 to −34 dBFS in simulation). The owner liked the sound; PANIC is still the emergency recovery. Correction proposed (feed the engine silence until the fade has ended), **not made** |
| **Expected behaviour** | Offline renders (Logic's Bounce in Place and the Stereo Output bounce in its offline modes, Live's export): the tail, then silence, as the RECEIVE contract says |
| **Host behaviour, not a plug-in fault** | Live treats MODEL as a continuous parameter (it stores it as a float and ramps between points), so the model changes halfway; the plug-in rounds correctly and Logic steps. Workaround: steps in Live's automation; a VST3 list flag only after review |
| **Incomplete** | A real-time recording in either host (workflow proposed); recovery after Live's export; CPU figures; a project or Set saved with the older build; Logic rows 4 (TUNE) and 5 (plain `http://`) not reported |
| **Not tested; proposed deferral** | Latency compensation in a host, both hosts: proposed for P2's qualification with the expanded routing and the output stage's latency contract. Headless RP-05 stands |
| **Development-stage limitation** | The plug-ins' temporary editor; parity with the standalone is essential for the finished instrument (roadmap) |

## 3. Accepted decisions

| Subject | Decision | Where |
|---|---|---|
| Resonator | Rings alone, three models; tails across a switch; 48 kHz inside, R7's resampler | R4 to R7 |
| DISSOLVE | Five places, R6's levels, the loop after the resonator saturating at a quarter; a new instrument opens half before, half after; older sessions off | [R8 review](OWNER-R8-REVIEW.md) |
| STRIKE | The pluck beside the broadcast; response Organic in every format | [R8 review](OWNER-R8-REVIEW.md) |
| FEEDBACK, DRIFT | As upstream or damped at the output; a position or a movement | R7 |
| Modal centre | STEP OVER, crossed in 5 ms | [R8 review](OWNER-R8-REVIEW.md), [P1R-FINAL](P1R-FINAL.md) 2 |
| Output | The safety clip as accepted; oversampling with P2's output stage | R6 |
| RP-21 | Half a second of silence before every signal; thresholds unchanged | [RP-21](RP-21-INVESTIGATION.md) |
| ST-02 | Held's own criterion; Organic answers to SR-04 and the shared requirements | [OWNER-P1R-REVIEW](OWNER-P1R-REVIEW.md) |
| M4′, M6′ | Accepted in principle | Review of `d74714c` |
| Parameters | The eleven, their IDs, order and defaults, unchanged; DISSOLVE's place, FEEDBACK and DRIFT modes saved as configuration (plug-in state 3) | R8 |

## 4. Exceptions and deferred qualification

| Item | Status |
|---|---|
| RP-19 | Twenty named modal channel-balance settings: accepted exception; the original discontinuity measurements kept |
| L2 | One case (the sympathetic strings' own drone at the stop, half and half): accepted by listening; the measured result kept |
| ST-02 with Organic | 0.9893 against 0.99: kept in the record; ST-02 is Held's criterion |
| RP-21, registered set | 3 of 108 lines (3 settings), kept |
| RP-21, the +11.7 dBFS synthetic clip | Out-of-range stress result, accepted for today's connected Rings path; revisited with P2's routing |
| **RP-21, deferred to P2's exit gate** (planning direction approved; **not a pass**) | The four failing sustained-feedback lines and their six cases; the forty output-onset lines not run; OC2 and OC4; maximum reachable drive under the expanded routing; connected-path qualification after the mixer, feedback and output stage. Thresholds, failures, evidence and reproduction kept. The gate is in the roadmap's P2 section (PR #32) |
| The experimental 19 kHz low-pass | Not implemented, by decision |

## 5. The stack and its order

Ten stacked pull requests, each based on the one before, all drafts, none merged. Checked on 2026-12-01: every branch contains its predecessor's head; local and remote heads agree. Trial merges against the heads of this writing (#38 `10c3852`, #32 `499855d`, #39 `9c8792b`) are clean: #38 into `main` (`7cb9a55`), #32 into `main`, #38 with #32, #39 into #32; #38 then #32 and #32 then #38 end in the same tree. To be repeated against the heads named in the authorization.

| Order | PR | Branch | Base | Head | Own commits | Content |
|---|---|---|---|---|---|---|
| 1 | [#28](https://github.com/shortwavlabs/wildband/pull/28) | `p1/rings-plan` | `main` | `19fd630` | 3 | The approved plan |
| 2 | [#29](https://github.com/shortwavlabs/wildband/pull/29) | `p1/r1-dependency` | #28 | `3644ebe` | 2 | Legacy fixtures, pinned Rings, macOS target |
| 3 | [#30](https://github.com/shortwavlabs/wildband/pull/30) | `p1/r2-random` | #29 | `bb4e21d` | 1 | Random state per engine |
| 4 | [#31](https://github.com/shortwavlabs/wildband/pull/31) | `p1/r3-48k` | #30 | `ca29aaa` | 4 | Rings at 48 kHz, latency |
| 5 | [#33](https://github.com/shortwavlabs/wildband/pull/33) | `p1/r4-engine` | #31 | `82eee54` | 1 | Rings is the engine |
| 6 | [#34](https://github.com/shortwavlabs/wildband/pull/34) | `p1/r5-model` | #33 | `e3b859e` | 2 | Models, tails, MODEL, state 2 |
| 7 | [#35](https://github.com/shortwavlabs/wildband/pull/35) | `p1/r6-dissolve` | #34 | `9f75b5b` | 7 | DISSOLVE's places, strum, the centre |
| 8 | [#36](https://github.com/shortwavlabs/wildband/pull/36) | `p1/r7a-resampler` | #35 | `0f2633a` | 1 | The approved resampler, RP-21 gated |
| 9 | [#37](https://github.com/shortwavlabs/wildband/pull/37) | `p1/r7-ranges` | #36 | `2e86efa` | 9 | Levels, STRIKE, FEEDBACK, DRIFT |
| 10 | [#38](https://github.com/shortwavlabs/wildband/pull/38) | `p1/r8-convergence` | #37 | `d74714c` + this plan | 25 + | The final configuration, qualification, candidate |

Not part of the stack: [#32](https://github.com/shortwavlabs/wildband/pull/32) (`docs/room-section`, base `main`): direction, roadmap, the patch field and the inventory, documents only; and [#39](https://github.com/shortwavlabs/wildband/pull/39) (`p1/room-plan`, on #32): ROOM's source audit and contract, for review.

## 6. Consolidation and merge plan (for authorization; nothing is merged without it)

**Method.** Each pull request is merged in order with a merge commit (no squash, no rebase, no force-push; no branch is deleted), so each reviewed revision stays identifiable in `main`'s history. For each, in one step guarded by the coordination check:

1. its head is still the pinned commit above (or the commit named in the authorization);
2. a trial merge into the current `main` is clean, and its tree is recorded;
3. it is marked ready, retargeted to `main` (the previous one is in `main` by then), and merged with `--match-head-commit`;
4. the new `main` has the expected two parents and the recorded tree; the diff of each step is printed.

If #32 is merged after the stack, `main`'s tree after #38 equals #38's head tree, and is checked; if #32 goes first, it equals the recorded trial merge instead. Either order ends in the same tree (checked above). The ROOM planning PR (#39, stacked on #32) only after its own review.

**Why not one merge of #38.** It would bring all 55 commits in at once and leave nine reviewed pull requests unmerged on GitHub; merging in order keeps each review's link to what entered `main`.

**Before the first merge:** the owner's host results recorded on #38; the integration recommendation (section 7) accepted; the merge authorized, naming the heads.

## 7. After integration: regression and rollback

**Regression on `main`, after the last merge** (a build from nothing in `build/`, nothing installed):

| Check | Expected |
|---|---|
| `ctest` (pins, manifest, identity, state) | 6 of 6 |
| `wildband_tests`, `wildband_rings_tests` | 1048 and 568, 0 failed |
| Plug-in check on the built AU and VST3; state check; settings check; RECEIVE `--built` | 104, 14, 45, 38 + 52 |
| `--rp21-gate` (registered set) | 108 lines, 3 failing, line for line as [on record](evidence/rp21-gate-final.txt) (about 50 minutes; can run unattended) |
| Product source against the candidate | `git diff 9a1bb13 main -- src third_party tools cmake CMakeLists.txt` empty |

**Done, 2026-12-01:** every row as expected: ctest 6 of 6; 1,048 and 568; 104, 14, 45, 38 + 52; the registered RP-21 set identical to the record line for line (108 lines, 3 failing; 38 minutes); the product source identical to `9a1bb13`. **Deviation, disclosed:** `build/` was reused incrementally, not built from nothing. Its inputs are identical to `9a1bb13`'s, whose candidate was built with `--clean-first`. [Record](evidence/p1r-integration-regression.txt).

A build of `main` is **not** the candidate: its build record names another commit, so its bytes differ. The installed plug-ins stay `9a1bb13` until a build of `main` is made a candidate and qualified in its own right.

**Rollback.** *Installed plug-ins:* quit hosts, move the two bundles to the Trash, `ditto` back `auditions/w3-final/plugin/WILDBAND.component` and `.vst3`, then run `tools/installed_identity.sh` (procedure in [HOST-OWNER-TEST.md](HOST-OWNER-TEST.md)). *Repository:* `git revert -m 1` of the merge commits, newest first, on a branch and through a pull request; never a reset or force-push of `main`. The source branches stay.

## 8. Recommendation (2026-12-01, after the host tests)

**Integrate the P1-R stack into `main` as the development baseline, in the order of section 5, at the heads below, once authorized.** With it, on record: the exceptions of section 4, the P2 RP-21 exit gate (approved, intact), the PANIC defect, the incomplete host items and the latency deferral (section 2).

**The PANIC defect: fixed right after integration, in its own small reviewed PR, not inside the stack.** It is narrow (the plug-ins only; a 20 ms fade at a PANIC), it changes nothing of the accepted sound, and the installed plug-ins are already this code. Folding the fix into #38 would change the product's source after the candidate, its installation and its host tests were made, and the stack would no longer be what was qualified. The fix PR: its test first (radio at FEEDBACK 1.0, PANIC, exact silence within 25 ms), the change, the suites; a new candidate and its installation only with authorization. **Alternative, if the owner prefers:** fix first, build a new candidate, repeat the affected host rows, then integrate.

| Order | PR | Head to merge |
|---|---|---|
| 1 | #28 `p1/rings-plan` | `19fd630` |
| 2 | #29 `p1/r1-dependency` | `3644ebe` |
| 3 | #30 `p1/r2-random` | `bb4e21d` |
| 4 | #31 `p1/r3-48k` | `ca29aaa` |
| 5 | #33 `p1/r4-engine` | `82eee54` |
| 6 | #34 `p1/r5-model` | `e3b859e` |
| 7 | #35 `p1/r6-dissolve` | `9f75b5b` |
| 8 | #36 `p1/r7a-resampler` | `0f2633a` |
| 9 | #37 `p1/r7-ranges` | `2e86efa` |
| 10 | #38 `p1/r8-convergence` | the head that carries this recommendation (named in the pull request) |
| then | #32 `docs/room-section` | its head at authorization (documents only; either order merges cleanly) |
| not now | #39 `p1/room-plan` | after its own review |

**Outstanding requirements, none blocking a development merge:** the PANIC fix; a confirmed real-time recording in both hosts; recovery after Live's export; CPU figures; latency compensation in P2; parity of the plug-ins' editor (P2/P4). **Stopped here for explicit merge authorization.**

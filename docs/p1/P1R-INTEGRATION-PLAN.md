# WILDBAND — P1-R: integration review and merge plan

**Status, 2026-12-01:** prepared for the integration review. **Not merged; merging needs the owner's explicit authorization.** Host qualification is **outstanding** (the owner, Logic Pro and Ableton Live): nothing here claims it. The final recommendation is given once the host results exist (section 8). Record of the work: [P1R-FINAL.md](P1R-FINAL.md); decisions: [OWNER-P1R-REVIEW.md](OWNER-P1R-REVIEW.md).

## 1. Baseline

| | |
|---|---|
| Pull request | [#38](https://github.com/shortwavlabs/wildband/pull/38), `p1/r8-convergence`, head `d74714c` at the time of writing (this document adds a commit on top) |
| Candidate | `9a1bb13` (`9a1bb1389d9c7bb1a4322e7e0a6ecc8e4b78ca21`), built from nothing; folder `auditions/p1r-candidate`, 98 files, its `SHA256SUMS` itself `b347dc8d…`. Product source on the branch has not changed since (`git diff 9a1bb13.. -- src third_party tools cmake CMakeLists.txt` is empty) |
| Installed for development, 2026-12-01 | AU `cd137ffb7ddc7e1719140741c301d07f91308ad263bf479beb9fec663bf99a31`, VST3 `45bf8c83144ee5c594988ce62191bda3a27e4be7d06837c68650d73f87948b19`, byte-identical to the candidate (re-checked 2026-12-01 after the RP-21 checkpoint). Standalone app `4f90499d…`, ROOM helper `f244ecd8…` (not installed: run from the folder) |
| Installed checks | Identity, `auval -strict` (succeeded), RECEIVE on the installed AU (38 + 52), headless 104, DEPTH and selectors 33 of 33 ([evidence](evidence/p1r-installed.txt)) |
| Rollback | `auditions/w3-final`: 82 digests (`w3-final.sha256` itself `95e005e9…`), signatures valid; the `7cb9a55` AU and VST3 that were installed before |

## 2. Host qualification (Logic in part, 2026-12-01; the rest outstanding)

**Logic, the owner's first results** ([detail](HOST-OWNER-TEST.md), section 1): build identity, RECEIVE off, live radio, transport and editor lifecycle, MODEL and parameter automation, session persistence, LEARN and two instances **pass**; the standalone comparison passes with observations (the temporary editor); CPU moderate with two instances, no glitch, no figure. **Open:** row 12 (a silent offline bounce: expected by the offline contract for a bounce from rest; completion and recovery still to be seen); row 13 (blocked: the panel has no FEEDBACK knob; the host parameter reaches 1.0). Not applicable: a W3 project. **Outstanding:** latency compensation in Logic, and all of Live.

The owner's procedure: [HOST-OWNER-TEST.md](HOST-OWNER-TEST.md) (Logic Pro 13.0 for the AU, Live 12 Suite for the VST3), built on parts B to D of [LOGIC-OWNER-CHECKLIST.md](LOGIC-OWNER-CHECKLIST.md). What it must establish before a recommendation:

| | Needed | Today |
|---|---|---|
| The right build in each host | The panel shows `9a1bb13` | Not seen |
| Logic, rows 1 to 15 | No crash; automation, state and migration as written; reset on stop said | Not run |
| Live, VST3 rows | Scan, insert, automation, state, offline export, editor ten times | Not run |
| Latency compensation in a host | Measured with `tools/latency_onsets.py`, repeatable, or **inconclusive**, said so | Not run. Headless: reported latency and real latency agree (RP-05); that says nothing about what a host does |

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

A build of `main` is **not** the candidate: its build record names another commit, so its bytes differ. The installed plug-ins stay `9a1bb13` until a build of `main` is made a candidate and qualified in its own right.

**Rollback.** *Installed plug-ins:* quit hosts, move the two bundles to the Trash, `ditto` back `auditions/w3-final/plugin/WILDBAND.component` and `.vst3`, then run `tools/installed_identity.sh` (procedure in [HOST-OWNER-TEST.md](HOST-OWNER-TEST.md)). *Repository:* `git revert -m 1` of the merge commits, newest first, on a branch and through a pull request; never a reset or force-push of `main`. The source branches stay.

## 8. Recommendation

**Pending the owner's host results.** If they show the right build, no crash, automation, state and migration as written, and latency compensation measured or honestly inconclusive, the recommendation will be to merge the stack in the order of section 5, with the exceptions of section 4 and the P2 RP-21 exit gate on record. A host failure goes to review before any merge.

# WILDBAND — integrating the PANIC correction, the plug-ins' prototype interface and their documents

**Status, 2026-12-03:** a plan for the owner's authorization. **Nothing is merged.** It covers:
- [#40](https://github.com/shortwavlabs/wildband/pull/40), the PANIC correction;
- [#43](https://github.com/shortwavlabs/wildband/pull/43), the shared prototype interface in the AU and VST3;
- [#41](https://github.com/shortwavlabs/wildband/pull/41), the P1-R integration record and the host dispositions;
- [#42](https://github.com/shortwavlabs/wildband/pull/42), the mandatory Freqlab cloud build (the owner's PR, not modified here);
- [#44](https://github.com/shortwavlabs/wildband/pull/44) (this PR): this plan, roadmap 1.11, and the resolution that lets #42 land.

It follows the P1-R integration ([P1R-INTEGRATION-PLAN.md](P1R-INTEGRATION-PLAN.md)): merge commits at pinned heads, in order, with a trial merge before each. No squash, rebase or force-push, and no branch deletion.

## 1. What is merged, at which heads

| Order | PR | Branch | Base today | Pinned head | What it carries |
|---|---|---|---|---|---|
| 1 | #40 | `p1/panic-fix` | `main` | `68a5f8c` | The PANIC correction (`src/`, `tools/`, `CMakeLists.txt`), its requirements and tests registered first, the interleaving model, candidate `9a78854`'s evidence |
| 2 | #43 | `p1/plugin-ui` | `p1/panic-fix` | `d7eebaa` | The prototype interface in the plug-ins, the patch and MIDI map in the state; candidate `46a5101` and [the owner's qualification of it](PLUGIN-UI-OWNER-QUALIFICATION.md). Its code is `46a5101`'s; the later commits change only documents |
| 3 | #41 | `docs/recording-and-host-dispositions` | `main` | `02435f4` | The P1-R integration record, host dispositions, live sources, recording and offline rendering; roadmap 1.8 |
| 4 | #42, through #44 | `docs/freqlab-jam-distribution` | #41's branch | `7f18382` | The Freqlab submission and release plan; roadmap 1.9 and 1.10. Unchanged |
| 4 | #44 | `docs/owner-qualification-integration` | #42's branch | the head at authorization | #42 unchanged, plus the merge of `02435f4` (section 3); this plan; roadmap 1.11 |

**The heads are pinned when the owner authorizes.** A head that has moved since then is not merged: the trial is run again and reviewed.

## 2. Trial merges (`git merge-tree`; no branch touched), 2026-12-03

| Step | Result |
|---|---|
| `main` + #40 | Clean. The tree equals #40's own (`c28913b6`) |
| + #43 | Clean. The tree equals #43's own |
| + #41 | Clean: the documents and the code touch different files |
| + #42 directly | **Conflict in `docs/ROADMAP.md`**, the version line only (section 3) |
| + #44 instead (at `b4ece68`, the commit before this table) | Clean. Result tree `fdb9215`: |

In the result tree `fdb9215`:
- The source (`src`, `third_party`, `tools`, `cmake`, `CMakeLists.txt`) is identical to candidate `46a5101`'s.
- The roadmap is #44's.
- Every other document equals its PR's.

Heads trialled: `main` `e713ab0`, #40 `68a5f8c`, #43 `d7eebaa`, #41 `02435f4`, #44 `b4ece68`.

## 3. Why #42 cannot merge after #41 on its own, and how #44 resolves it

- #42 was started from #41 at `36b5973`. #41 then gained `02435f4` (distinguishing the implemented PANIC correction from a merged one).
- Both commits rewrite the roadmap's single version line, so whichever of the two merges second conflicts.
- #42 is the owner's and must not be modified, so the resolution sits in #44:
  - #44 starts at #42's head and merges `02435f4`.
  - The version line becomes `02435f4`'s, followed by #42's 1.9 and 1.10 entries. Nothing else changes.
- **Checked:**
  - Against #42's head, that merge differs by exactly `02435f4`'s changes (4 files, 7 lines added, 5 removed).
  - Against #41's head, it differs by exactly #42's changes (2 files).
  - The P2 exit gate (RP-21 in the connected path) and the latency row are present unchanged.
- **The options:**

| | How | Consequence |
|---|---|---|
| **A (proposed)** | After #41, retarget #42 and #44 to `main` and merge **#44 only** | #42's commits land unchanged, inside #44's merge. Once its head is part of `main`, GitHub should show #42 as merged. If it does not, close #42 with a comment naming the merge commit. Every merge is conflict-free and the resolution has been reviewed |
| B | The owner merges `02435f4` into #42 with the same resolution; then #42 merges on its own, then #44 | #42 changes, by the owner's own hand |

Merging #42 before #41 conflicts in the same line, the other way round. It is not an option.

## 4. Steps, once authorized

For each merge:
1. Verify the head is the pinned one.
2. Run the trial merge against the current `main`.
3. Retarget the PR to `main`.
4. Merge it with a merge commit.
5. Fetch, and check that `main`'s tree equals the trial's.

The merges, in order:
1. #40 → `main`.
2. #43: retarget to `main`; merge.
3. #41 → `main`.
4. Option A: retarget #42 and #44 to `main`; merge #44.

**Then a focused regression on the integrated `main`.** It is not RP-21 and not a DSP qualification:
- **The source against the candidate:** `git diff 46a5101 main -- src third_party tools cmake CMakeLists.txt` must be empty. The candidate's checks then apply to `main`'s code.
- **A build in `build/` and the suites the candidate ran:**
  - ctest;
  - unit tests (1,048), Rings (568);
  - PANIC (170 in process), RECEIVE (38), lifecycle;
  - tuner, state (PU), the plug-in check, settings.
- **The editor check (UI-01..UI-06)** needs a real window on the owner's desktop. It is run when the owner is not using the mouse, or its candidate result stands, since the code is identical.
- **Record it** in a follow-up documents commit, as for P1-R: the merge commits, the trees, the regression, and the corrections of section 6.

**Next, as the owner directed:** ROOM/WYRD ([#39](https://github.com/shortwavlabs/wildband/pull/39) and its base), then Korupt.

## 5. What integration preserves

- **The installed candidate stays `46a5101`.**
  - It is sealed in `auditions/p1r-ui`: 108 files, manifest `f1b29c0e5807…`.
  - The AU is `76ad6846…` and the VST3 `9bf69b78…`.
- **Rollback targets, checked intact on 2026-12-03:**
  - `9a78854` (`auditions/p1r-panic`);
  - `9a1bb13` (`auditions/p1r-candidate`);
  - W3 (`auditions/w3-final`).
- **A build of `main` is not the candidate.** Its build record names another commit, so its bytes differ. Nothing is installed from `main` without a new sealed candidate.
- **The gates, unchanged:**
  - RP-21 in the connected path is P2's exit gate, not relaxed.
  - Host latency compensation in Logic and Live is measured at P2's exit gate; it is still unverified.
  - The release qualification requirements stand: real-time recording in both hosts, Logic's Realtime bounce, Freqlab's cloud build and its gates (roadmap 1.10), signing and notarization, and the host matrix.
- **Host parameter IDs, their order and state version 3 are unchanged.**
  - The new state attributes (`patch`, `midiMap`) are optional.
  - Compatibility is checked both ways with `9a78854`.

## 6. Statements that go stale at integration (corrected in the integration record, not before)

| Where | Says today | After integration |
|---|---|---|
| `docs/p1/HOST-OWNER-TEST.md`, the PANIC row | The correction is in a draft PR; not merged, not installed, not qualified in a host; `main` and the installed `9a1bb13` have the defect | Merged. Installed as `9a78854` and then `46a5101`. Qualified in Logic (P3–P6) and Live (reported), with the gaps of [the qualification record](PLUGIN-UI-OWNER-QUALIFICATION.md) |
| `docs/ROADMAP.md`, the 1.8 entry and `evidence/p1r-integration-regression.txt` | `main` (`e713ab0`) has the PANIC defect | Dated history, left as written. 1.11 states the present |
| `docs/ROADMAP.md`, the parity row | The plug-ins' editor is a temporary panel | Corrected by 1.11 in #44, which merges after #43 |
| The status text of LOCAL in the code (`LOCAL TEST SOURCE…`) | A test source | The next code change (the owner's LOCAL decision) |

`PANIC-HOST-TEST.md` and `PLUGIN-UI-HOST-TEST.md` are sheets for their candidates and stay as they are.

## 7. Outstanding qualifications, with proposed dispositions

| Item | Where it stands | Proposed disposition | Blocks this integration? |
|---|---|---|---|
| Logic P1 (PANIC at maximum FEEDBACK) | Awaiting the owner's confirmation | Recorded when confirmed | No |
| Logic P2 (CC 120 by hand) | Not tested: no controller connected | Automated evidence stands; the manual test waits for a controller | No |
| Live P2 (CC 120) | Reported passed; the route that sent CC 120 is not known | A pass once the owner names the route | No |
| Live's candidate identity | `46a5101` by digest; the only bundles installed | The owner reads `46a5101` in the title | No |
| Logic P7 (Realtime bounce) | Blocked; H1–H4 unranked | Controls C1–C4 by the owner. **An open release-qualification issue** | No (development); yes (release) |
| RECEIVE's MIDI mapping in Logic | Observations not yet stated | The owner states them; RECEIVE stays outside host automation | No |
| MODEL automation in Live | No native stepped automation; changes at about 20 % and 85 % | P2: VST3 discrete metadata and Live's interpretation; IDs and state kept | No |
| PANIC with internal generators (LOCAL) | Measured: sound continues after PANIC in that patch | The owner decides G1–G4; tests registered first; before the next candidate | No: the default patch is correct |
| The standalone's PANIC | Silences the resonators only, by design | P2's cross-format parity | No |
| Host latency compensation | Unverified | P2's exit gate | No |
| RP-21 in the connected path | Unresolved, not relaxed | P2's exit gate | No |
| Freqlab cloud build (FQ-0, FQ-1) | Route confirmed, feasibility open (1.10) | Parallel to ROOM and Korupt (December 10) | No (development); yes (submission) |
| The editor check on `main` | Run on the candidate (17/17) | The candidate's result stands for identical code; run again when the desktop is free | No |

## 8. Done (2026-12-03)

**Authorized by the owner the same day:** option A, as development integration only. No host or release qualification is claimed by it.

| Order | PR | Pinned head | Merge commit | Tree, equal to the trial's |
|---|---|---|---|---|
| 1 | #40 | `68a5f8c` | `170d682` | `c28913b` |
| 2 | #43 | `d7eebaa` | `8b9819d` | `356ea2a` |
| 3 | #41 | `02435f4` | `61fe6cd` | `fc532cb` |
| 4 | #44, carrying #42 at `7f18382` | `0b7d245` | `49fbe31` | `abd4f2c` |
| 5 | #45 | `5b35dee` | `4a5e298` | `a8725a3` |

- **#45 joined the series after this plan was written:** GLUE's requirements.
  - It was amended before its merge with the owner's compatibility clarifications. The reviewed head was `8497e59`; the merged one is `5b35dee`.
  - Every trial was run again on the final heads.
- **#42 was not retargeted,** because that would have modified it, and the owner said it needs no modification.
  - GitHub left it open, so it is closed with a comment naming `49fbe31`. That is this plan's fallback, authorized by the owner.
  - Its four commits are ancestors of `main`, and its release plan is on `main` unchanged.
- **The source:** `git diff 46a5101 main -- src third_party tools cmake CMakeLists.txt` is empty.
- **The regression on `main`** matches the candidate's counts in every suite ([evidence](evidence/panic-ui-integration-regression.txt)).
- **The editor check** was not run again: the candidate's result stands for identical code.
- **Section 6's statements are corrected:**
  - `HOST-OWNER-TEST.md`'s PANIC and standalone rows;
  - the qualification record, with the owner's dispositions and its four overstatements.
  - LOCAL's status text in the code changes with the next code change.

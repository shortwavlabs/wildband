# Development proposal after W3 (for the owner's decision)

**Date:** 2026-11-30. A proposal, not an approved plan. Milestones and dates are the roadmap's (v1.3, reconciled); nothing is
added, moved or renumbered. Day counts are rough planning estimates. Every item is a separate reviewed PR with its checks first.

## Order

| # | Work | Milestone | Needs |
|---|---|---|---|
| 0 | Review W3's drafts; Logic checklist on the identified build; two DEPTH answers (which box, window size) | P0 (Dec 3) | Owner, about 30 min |
| 1 | **P1-R Rings**: plan for review, then implementation | P1 (Dec 17) | Plan approved |
| 2 | DISSOLVE with Rings | P1 | 1 |
| 3 | STRIKE: decide its purpose | P1 | Owner listening, after 1 |
| 4 | Organic tuner static | P3 in the roadmap; small, can run beside 1 | — |
| 5 | DEPTH interaction, if the proposal is accepted | P2 (Dec 24) | 0 |
| 6 | Receiver groundwork: rate-sized buffer, two-session budget | P3 (Dec 31) | — |
| 7 | LOOP L1; effects candidates | P1-L / P1 | Tapestry authorship; owner hearing |
| 8 | Second receiver, then the catalog | P3 | 6; the mixer (P2); a shared editor |

## 1. Rings and the voice architecture (about 5 days)

One production resonator. `RingsVoice` moves out of LAB; the original leaves `Engine` and the interface, kept in
`tests/baseline` as evidence. The plan for review must settle, before code:

- **Sample rate.** Upstream runs as if at 48 kHz; today only pitch is corrected. Compare resampling around it with rescaled
  coefficients, at 44.1, 48 and 96 kHz, for cost and latency.
- **Random state.** `stmlib::Random` is one static shared by every instance: a data race with two. Per-instance state, proved
  with ThreadSanitizer on two instances.
- **Model selector.** A host parameter with version hint 2 or higher, so it sorts after the frozen ten; a stepped choice with
  stable values; click-free switching; state version 2 that reads version 1.
- **Knobs and cables.** Same ports and IDs: PITCH = note, SHAPE = structure, TONE = brightness, FEEDBACK = damping, DRIFT =
  position. Saved patches load; they sound different, by decision. FEEDBACK near maximum leaves its cable no room, so the range
  mapping needs a look.
- **Realtime.** Roughly twice the original's cost (LAB measurement); CoreAudio sweep per model, 32 samples at 96 kHz.

## 2. DISSOLVE and the resonator (about 2 days after 1)

Today Dissolve runs alone or into the **original** resonator; into Rings it does not exist, so what the owner liked disappears
with the original unless this follows at once. Proposal: one routing, Dissolve into Rings with an amount, and the grain-level
normalisation revisited (crest factor up to 20 dB on percussion). Owner listens; one control at most.

## 3. STRIKE (about 1 day of study, no new candidate yet)

A likely reason the three responses cannot be told apart, from the equations: they differ only in how long the steady excitation
backs off, and the back-off is 0.7 × COUPLE. At COUPLE 0.24 that is at most 1.6 dB of excitation. With Rings, STRIKE is only
input gain. Proposal: first answer "what is it for?" with one exaggerated demonstration (hits replace the broadcast as the
exciter, or they do nothing), matched levels, COUPLE full. If no difference is wanted, remove it. Rings' own strum is the natural
alternative, in P1-R's plan.

## 4. More organic static (about 1 day)

The static is fixed by construction: one seed, the band moved by two sines (0.13 and 0.31 Hz), nine crackles a second, constant
level; every wait starts from the same state. Proposal: a random walk for the band, per-request variation of band, width, level
and crackle density, occasional bursts and gaps. Same limits (peak 0.9, zero-mean, real-wait only, no added delay), seeded per
request so tests stay deterministic, and the owner compares old and new.

## 5. Installation and Logic

`tools/installed_identity.sh` and the panel's commit line (PR #24) before any host test. Merge #24 first, then rebuild and reinstall
so the installed commit is on `main`. The P5 MIDI requirements stay in P5.

## 6. Second receiver, LOOP, effects: what depends on what

- **Second receiver:** rate-sized ring (12 MB each today), a shared two-session budget with server-counted tests, per-receiver
  followers, static and detune, new ports with new IDs, RECEIVE B. Feeding A and B into one input needs the P2 mixer.
- **Catalog:** needs the shared editor; the Radio Browser spike (half a day, read-only) can run any time.
- **LOOP:** authorship of five Tapestry files, then L1 behind its fixed memory budget. It excites Rings, so after 1.
- **Effects** (Korupt, Wyrd, Drift): after the owner hears them; issue 2 stays open. Each earns its place.

## Fit with the dates

| By | Realistic | At risk |
|---|---|---|
| Dec 17 (P1) | Rings, DISSOLVE with Rings, static, a STRIKE decision | LOOP and any effect beside them |
| Dec 24 (P2) | DEPTH, mixer and fan-in | Follower/gate, undo |
| Dec 31 (P3) | Receiver groundwork, perhaps receiver B | **Catalog, six-station sets and receiver B together**, the essential scope v1.3 added |
| Jan 14 (freeze) | MIDI qualification, hosts, ROOM packaging | All of it if P3 slips |
| Jan 31 (contest) | One signed, notarised, qualified format | AUv3 (not started, non-blocking) |

**Decision asked:** the order above, and what gives way first if P1 runs past Dec 17. Suggested: catalog breadth before receiver
B, effects before LOOP, AUv3 before either format.

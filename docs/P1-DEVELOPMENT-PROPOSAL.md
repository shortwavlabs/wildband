# Development proposal after W3

**Date:** 2026-11-30, revised the same day after the owner's review: the direction is accepted with the amendments below. Not an
implementation approval: P1-R has its own plan and review gate. Milestones and dates are the roadmap's (v1.3); nothing is added,
moved or renumbered, and no essential scope is reduced. Day counts are rough planning estimates. Every item is a separate
reviewed PR with its checks first.

## Order

| # | Work | Milestone | Needs |
|---|---|---|---|
| 0 | Logic checklist on the identified build; physical checks | P0 (Dec 3) | Owner |
| 1 | **P1-R Rings**: plan for review, then implementation | P1 (Dec 17) | Plan approved |
| 2 | DISSOLVE with Rings: which topology is musically useful | P1 | 1; owner listening |
| 3 | STRIKE: decide its purpose (with Wyrd's activation/excitation in view) | P1 | Owner listening, after 1 |
| 4 | Organic tuner static | P3 in the roadmap; small, can run beside 1 | — |
| 5 | DEPTH production interaction (direct manipulation) | P4 | Feature completeness, control-contract review |
| 6 | Receiver groundwork: rate-sized buffer, two-session budget | P3 (Dec 31) | — |
| 7 | LOOP L1 (**protected, high priority**) | P1-L | Tapestry authorship |
| 7a | **ROOM section: filter, delay, reverb (essential)**, Wyrd's time/filter and ambient reverb first ([direction](ROOM-SECTION.md)) | P1 | 1 and 2 (P1-R's R8); qualification; owner hearing |
| 7b | Other effects candidates; Wyrd activation/excitation and TOUCH | P1 / P5 | Owner hearing; schedule |
| 8 | Second receiver, then the catalog | P3 | 6; the mixer (P2); a shared editor |

## 1. Rings and the voice architecture (about 5 days)

Rings replaces the original resonator entirely: one production resonator, all three models selectable. `RingsVoice` moves out of
LAB; the original leaves `Engine` and the interface, kept in `tests/baseline` as evidence. The plan for review must settle, before code:

- **Sample rate.** Upstream runs as if at 48 kHz; today only pitch is corrected. Compare resampling around it with rescaled
  coefficients, at 44.1, 48 and 96 kHz, for cost and latency.
- **Random state.** `stmlib::Random` is one static shared by every instance: a data race with two. Per-instance state, proved
  with ThreadSanitizer on two instances.
- **Model selector.** A host parameter with version hint 2 or higher, so it sorts after the frozen ten; a stepped choice with
  stable values; click-free switching; state version 2 that reads version 1.
- **Parameters, automation and saved patches: a deliberate migration analysis.** Same IDs and ports. The LAB mapping (SHAPE to
  structure, TONE to brightness, FEEDBACK to damping, DRIFT to position) was chosen for a comparison, not for the instrument: what
  each control means musically is examined first, FEEDBACK and DRIFT above all. FEEDBACK also drove self-oscillation and near its
  maximum leaves its cable no room; DRIFT was movement, position is a place. Each saved value, automation lane and cable keeps its
  meaning, is migrated explicitly, or is listed as changed.
- **Realtime.** Roughly twice the original's cost (LAB measurement); CoreAudio sweep per model, 32 samples at 96 kHz.

## 2. DISSOLVE and the resonator (about 2 days after 1)

Today Dissolve runs alone or into the **original** resonator; into Rings it does not exist, so what the owner liked disappears
with the original unless this follows at once. The topology is **not** settled: compare Dissolve before Rings (grains excite the resonator), after it (the resonance dissolves) and
both ends of a blend, at matched levels on the same stations, with the grain-level normalisation revisited (crest factor up to 20 dB on
percussion). The owner chooses by ear; one control at most comes of it.

## 3. STRIKE (about 1 day of study, no new candidate yet)

A likely reason the three responses cannot be told apart, from the equations: they differ only in how long the steady excitation
backs off, and the back-off is 0.7 × COUPLE. At COUPLE 0.24 that is at most 1.6 dB of excitation. With Rings, STRIKE is only
input gain. STRIKE stays unresolved until its musical purpose is established: one exaggerated demonstration at matched levels and full COUPLE, then
the owner's answer to "what is it for?". No new candidate and no removal before that. Rings' native strum is part of the question and of
P1-R's plan.

## 4. More organic static (about 1 day)

The static is fixed by construction: one seed, the band moved by two sines (0.13 and 0.31 Hz), nine crackles a second, constant
level; every launch repeats the same sequence. Proposal: a random walk for the band, per-request variation of band, width, level
and crackle density, occasional bursts and gaps. Same limits (peak 0.9, zero-mean, real-wait only, no added delay), seeded per
request so tests stay deterministic, and the owner compares old and new.

## 5. Installation and Logic

`tools/installed_identity.sh` and the panel's commit line (PR #24) before any host test. The
installed commit is on `main`. The P5 MIDI requirements stay in P5.

## 6. Second receiver, LOOP, effects: what depends on what

- **Second receiver:** rate-sized ring (12 MB each today), a shared two-session budget with server-counted tests, per-receiver
  followers, static and detune, new ports with new IDs, RECEIVE B. Feeding A and B into one input needs the P2 mixer.
- **Catalog:** needs the shared editor; the Radio Browser spike (half a day, read-only) can run any time.
- **LOOP:** authorship of five Tapestry files, then L1 behind its fixed memory budget. It excites Rings, so after 1.
- **ROOM:** essential since 2026-11-30; after P1-R. Not an "effect candidate" any more: its functions are settled, its implementation is not.
- **Other effects** (Korupt, Drift; Wyrd's activation/excitation and TOUCH): after the owner hears them; issue 2 stays open. Each earns its place.

## Fit with the dates

| By | Realistic | At risk |
|---|---|---|
| Dec 17 (P1) | Rings, DISSOLVE with Rings, static, STRIKE's purpose | ROOM's integration, LOOP L1, any other effect |
| Dec 24 (P2) | Mixer and fan-in, LOOP routes | Follower/gate, undo |
| Dec 31 (P3) | Receiver groundwork, perhaps receiver B | **Catalog, six-station sets and receiver B together**, the essential scope v1.3 added |
| Jan 14 (freeze) | MIDI qualification, hosts, packaging of the microphone helper | All of it if P3 slips |
| Jan 31 (contest) | One signed, notarised, qualified format | AUv3 (not started, non-blocking) |

**If schedule pressure requires reductions** (owner): first AUv3, unselected experimental DSP engines, advanced discovery features and
optional environmental integrations; only then anything distinctive. Rings with its three models, DISSOLVE, the ROOM section, LOOP, the worldwide catalog,
six-station sets and two independent receivers are preserved.

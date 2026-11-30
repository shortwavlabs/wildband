# WILDBAND plugin — explicit RECEIVE

**Branch:** `p1/plugin-receive`, on `p1/plugin-lifecycle` (PR #17). **Status:** contract and acceptance criteria
committed before the change; results appended at the bottom. Supersedes the authorisation part of
`PLUGIN-RECEIVER-LIFECYCLE.md`: inferred intent (1.5 s of real-time rendering) **no longer authorises a network
connection.** Only an explicit RECEIVE does.

## Contract (owner's, 2026-11-27)

- Construction, scanning, `prepareToPlay`, state restoration and passive real-time processing never start a stream.
- **RECEIVE is off by default.** Only an explicit gesture turns it on: the RECEIVE button in the (temporary) editor, or
  a MIDI control the user has deliberately mapped to RECEIVE.
- RECEIVE is **runtime state**: never saved in, nor restored from, a preset or project.
- Closing the editor does not stop an activated receiver. Stopping the transport does not stop it while the host keeps
  processing in real time (monitoring).
- **Suspension** (host stops processing, or switches to offline) releases the network but keeps the intent within the
  instance; **resume** reconnects only if this instance was explicitly activated.
- **Revocation**: RECEIVE off, state restoration, destruction and PANIC turn RECEIVE off and cancel any request,
  including one in flight.
- Offline rendering never starts a connection.
- A deliberate retune (TUNE moved while receiving) keeps the buffer-driven tuner static; connecting after RECEIVE,
  and reconnecting after a suspension, buffer without static.
- **No artificial delay**: if the host is already processing in real time, RECEIVE connects at once (next timer tick).
- The ten host parameters and their frozen AU order are unchanged. RECEIVE is not a host parameter (a host parameter
  would be saved, restored and automatable).

## Design

Two independent questions, two parts:

| Part | Question | Who changes it |
|---|---|---|
| `ReceiverControl::Authorisation[i]` | Has the user asked receiver *i* to receive? | Only RECEIVE on/off, PANIC, restore, destruction |
| `ReceiverControl::Host` | Is the host processing in real time right now, so a connection is useful? | `prepareToPlay`, `releaseResources`, audio callbacks, offline flag |

A receiver holds a connection **iff** it is authorised **and** the host is live. "Host live" = prepared for real time,
not offline, an audio callback within the last 0.5 s (no waiting window), and not in the 5 s idle or 0.5 s release
grace states inherited from PR #17. Written for an array of receivers; the plugin uses receiver 0 until receiver B exists.

### Thread ownership (final implementation, reconciled after review)

PR #17 had a race (a plain `double` sample rate shared by `prepareToPlay` and the timer) and a `SpinLock`
event queue a host thread could take. Both are gone.

| Datum | Writers | Readers | Mechanism |
|---|---|---|---|
| Sample rate | — | — | no longer shared: the timer does not need it (the PR #17 race is removed, not wrapped) |
| Prepared / prepared offline / release time (`prepared`, `preparedOffline`, `releasedAtMs`) | `prepareToPlay`, `releaseResources` (host threads, unspecified) | timer | `std::atomic` stores only; the timer derives the host state from them (`ReceiverControl::updateHost`) |
| Last callback time, offline now (`lastCallbackMs`, `offlineNow`) | audio thread | timer | atomics written at the end of each block: the offline flag first, then the time (release). The timer reads the time first, so it never sees an offline block's time without its flag |
| MIDI RECEIVE toggles and PANIC (`ReceiveRequests`) | audio thread (once per block), timer and revokers (under `receiverLock`) | audio thread (epoch), timer | **one** 64-bit atomic word: epoch, PANIC flag, toggles counted after the latest PANIC. The audio thread notes the epoch when a block begins and adds its toggles by compare-and-swap only while the epoch is unchanged. It never acts on them. The timer takes toggles and PANIC; restore / explicit on/off / PANIC begin a new epoch, which supersedes toggles published **and** still inside a block in progress |
| Last value of each controller (`lastCc`) | audio thread | audio thread | plain array, audio thread only |
| RECEIVE mapping and LEARN (`ReceiveMapping`) | LEARN capture (audio thread), restore and test aid (any non-audio thread), LEARN arm (editor) | audio thread, editor, `getStateInformation` | **one** atomic word: CC, note, LEARN flag, always read whole (`current()`). A restore stores a whole word, so it always wins; a capture uses compare-and-swap and lands only while LEARN is armed. A restore replaces the mapping **before** it begins the new epoch, both under `receiverLock`: a block that begins after the revocation can only match the restored mapping |
| Authorisation and connection state (`ReceiverControl`, `connected`, `tuned`) | timer, editor (`setReceive`), restore, destructor, PANIC | timer, editor status | under `receiverLock`, a `CriticalSection` the audio thread never takes. The timer holds it while it applies MIDI requests, decides and issues station requests, so nothing authorised before a revocation can connect after it |
| Station requests (`Radio::tune` / `resume`) | timer, revokers | receiver thread | always `receiverLock` first, then `Radio`'s own lock (one order everywhere); never called from `processBlock` |

### MIDI

A control is mapped to RECEIVE deliberately: editor → LEARN, then move a control (CC or note). The mapping is
configuration and is saved; **activation is not**. A mapped control toggles RECEIVE on a press (CC rising through 64,
or note-on). MIDI CC 120 (All Sound Off) acts as PANIC, and cannot itself be mapped. A test aid,
`WILDBAND_TEST_RECEIVE_CC=<n>`, maps CC *n* to RECEIVE at construction so the headless harness can make the gesture.
It maps; it does not activate.

### Authorisation ordering (narrow audit after the PR #19 review)

The review found four gaps in the first version. The rules below close them; each is tested (RX-07, RX-08,
RX-22..RX-25):

1. **PANIC outranks toggles.** A PANIC anywhere in an audio block discards every RECEIVE toggle in that block,
   whatever their order within it, and every toggle still pending from earlier blocks. Toggles in later blocks are
   new gestures and count. The precedence is deterministic because the audio thread publishes one word per block.
2. **Restore and explicit RECEIVE off/on supersede pending toggles.** They discard them under `receiverLock`, the
   lock under which the timer takes requests. (Before the fix, the timer ran PANIC and then applied pending toggles, and
   toggles survived a restore.) **Corrected 2026-11-30:** this section went on to say that a toggle made before a
   restore, PANIC or explicit setting "can therefore never re-grant RECEIVE after it". That was wrong. It held for
   toggles already published, which is all RX-23 tested, but not for toggles a block had counted and not yet published.
   See the next section.
3. **Offline MIDI cannot authorise.** While the host renders offline, the mapped control is consumed but never
   counts, and LEARN does not capture. An offline bounce that plays the mapped control neither connects (RX-18) nor
   leaves an authorisation behind for the next real-time pass (RX-24). PANIC still counts offline; it can only take
   RECEIVE away.
4. **Restore replaces the mapping.** A state's `receiveCc` / `receiveNote` become the mapping. A state without these
   fields (saved before RECEIVE existed, or not a WILDBAND state) leaves **no** mapping. Either way a pending LEARN is
   cancelled, and a LEARN capture still in progress cannot land after the restore.

### Concurrency with a block in progress (independent review of e3dc00b, corrected 2026-11-30)

**Finding (confirmed, reproduced).** `processBlock` counts presses locally and publishes them when it ends. An explicit
RECEIVE off, PANIC or restore arriving in between discarded only what was already published; the block then published
its stale press and the next timer pass turned RECEIVE back on. `receiverLock` cannot help: the audio thread never takes
it. The published word also could not tell a stale press from a new one, because nothing recorded when it was made.

**Model.** Everything that can decide RECEIVE is one of three kinds of step, each a single atomic operation or a section
under `receiverLock`:

| Step | Thread | What it does |
|---|---|---|
| Block begins | audio | reads the epoch (acquire), before any MIDI and before the mapping |
| Block publishes | audio | one compare-and-swap: toggles only if the epoch is unchanged; a PANIC always |
| Supersede (RECEIVE off/on, PANIC, restore) | any other, under `receiverLock` | (restore only: replace the mapping,) begin a new epoch, set or clear the authorisation, cancel the stream |
| Timer pass | message, under `receiverLock` | takes PANIC and toggles, applies PANIC then toggles, decides the connection; keeps the epoch |

- A press counts if and only if its block **began** after the latest supersession. Dropping one is the safe direction:
  the player presses again; turning RECEIVE on by itself is what must not happen.
- A PANIC (CC 120) is never stale. One in a block still in progress when RECEIVE is explicitly turned on turns it off
  again (RX-32): it only ever takes RECEIVE away.
- The audio thread takes no lock, allocates nothing and touches no network. Its compare-and-swap repeats only if the
  timer (30 Hz) or a user's revocation changed the word in between.
- **Limit.** A block's events count as made when the block begins. A press a host had collected before a revocation and
  delivers in a block that begins after it counts as new; the plugin cannot see that.

**Found in the same review of the whole authorisation path:**

1. *A restore revoked first and replaced the mapping later* (the state is parsed in between). A block beginning there
   matched the **replaced** control in the new epoch and authorised RECEIVE. Reproduced (RX-28), fixed: mapping first,
   then the new epoch, one section under `receiverLock`.
2. *The edge detector kept one last value for whatever control was mapped.* After the mapping changed, a genuine first
   press could be lost, or a fader resting above 64 authorised RECEIVE when nudged. Sequential, not a race. Reproduced
   (RX-29), fixed: one last value per controller. **This covers controllers the plugin has already received.**
3. *CC and note of the mapping were read in two loads* when a state was saved, so a LEARN capture in between could save
   one control of each mapping. By inspection; fixed.
4. *Offline flag and callback time were published in an order that let the timer see an offline block's time without its
   flag*, so a suspended, authorised receiver could connect for one timer pass at the start of an offline render. By
   inspection, not reproduced; fixed. It never affected authorisation.

**Reported, not changed** (both confirmed by running them; recorded as P5 MIDI qualification requirements in
[ROADMAP.md](../ROADMAP.md), with the other conditions of the PR #19 approval):

- LEARN suppresses only the **message** that taught the control, not the whole move. A fader taught below 64 and moved on
  through 64 in one gesture turns RECEIVE on.
- A controller the plugin has **never received** counts as having been at 0. After a project load, the first nudge of a
  mapped fader resting above 64 therefore turns RECEIVE on. The alternative (waiting for a value below 64 first) would
  lose a button's first press.

## Acceptance criteria (registered before implementation)

Unit (`wildband_tests`): RX-01 nothing is authorised by default, by restore, or by any amount of real-time host
activity; RX-02 authorised + live = connect without delay; RX-03 suspension keeps intent, resume reconnects; RX-04
revocation from every cause clears intent; RX-05 offline never connects; RX-06 receivers are independent (A/B ready).

Bundle (`wildband_plugin_check` + counting server; both formats):

| ID | Passes when |
|---|---|
| RX-10 | Scan-like, prepare/release, fast rendering, offline rendering, restore: 0 connections |
| RX-11 | **A monitored project rendering in real time for 10 s without RECEIVE: 0 connections.** Positive control: the PR #17 build, same scenario, makes ≥ 1 |
| RX-12 | RECEIVE (mapped CC) while rendering: one connection, opened within 0.6 s of the gesture |
| RX-13 | Host stops calling back (transport stopped and not monitoring) for 6 s: closed; callbacks resume: reconnects without a new gesture |
| RX-14 | RECEIVE off: closed; no new connection over 3 s of rendering |
| RX-15 | Five on/off cycles: five opens, five closes |
| RX-16 | Restore a state into an instance that is receiving: closed, RECEIVE off, no reconnection over 3 s |
| RX-17 | In flight: RECEIVE on toward a server that never answers, then off / restore / destroy while connecting: each returns promptly, no later connection |
| RX-18 | Offline: RECEIVE gesture during an offline render: 0 connections |
| RX-19 | Two instances: RECEIVE on one → exactly one connection; on both → two; destroying one closes only its own |
| RX-20 | PANIC (CC 120) while receiving: closed, RECEIVE off |
| RX-21 | Unchanged: `auval` succeeds (its network evidence still proves nothing, see PR #17); frozen parameter order; the general headless checks |

**Added after the review** (ordering audit; not pre-registered, so each has a negative control against the
first version):

| ID | Passes when |
|---|---|
| RX-07 (unit) | `ReceiveRequests`: PANIC in a block outranks the block's toggles in either order; earlier pending toggles are discarded by a PANIC block, a restore or an explicit setting; a pending PANIC survives `discardToggles`; toggles after a PANIC block count |
| RX-08 (unit) | `ReceiveMapping`: restore without fields clears the mapping and LEARN; a capture after a restore cannot land; one capture per LEARN; out-of-range values (CC 120, note 200) map nothing |
| RX-22 | From RECEIVE off, a press and CC 120 in one block, in either order: 0 connections |
| RX-23 | A press in one block, then before any timer pass a CC 120 block or a state restore: 0 connections over 3 s |
| RX-24 | A press during an offline render, then 3 s in real time: 0 connections; a real-time press afterwards: 1 |
| RX-25 | Restoring a pre-RECEIVE state (`tests/fixtures/pre-receive-state`, saved by the PR #17 build) into an instance mapped to CC 102: that CC does nothing over 3 s; restoring a current state brings the mapping back (1 connection) |

**Added after the second review** (concurrency of the audio thread with the other threads; registered before the
correction). `wildband_receive_check` drives the real processor in process, with `processBlock` on one thread and the
host or editor call on another. Each interleaving is forced and then proved to have happened; one that cannot be forced
fails as inconclusive.

| ID | Passes when |
|---|---|
| RX-09 (unit) | Every order of a block (begin, match against the mapping, publish), a restore (mapping, revoke) and a timer pass: RECEIVE is never left on unless the block began after the revocation **and** the press matched the restored mapping. Negative control: the same enumeration with the restore's steps swapped must find a bad order |
| RX-26 | A press already scanned by a block that has **not finished** when explicit RECEIVE off, PANIC, a state restore or explicit RECEIVE on arrives (from RECEIVE off and from on): the explicit result stands |
| RX-27 | After each of those, a press in the next block still counts |
| RX-28 | The control of the mapping being replaced, pressed in a whole block at ten moments inside a running restore: RECEIVE stays off; the restored control works afterwards |
| RX-29 | "Rising through 64" belongs to a control: the first press of a newly mapped control counts even if the old one is held, and a fader the plugin has **already seen** above 64 when it becomes mapped does not toggle RECEIVE when nudged (a controller never seen before is outside this check; see below) |
| RX-30 | A restore during a block: a LEARN move in that block, before or after it, leaves the restored mapping, and authorises nothing |
| RX-31 | A press in a block that began offline does not count, even if the host returns to real time during it; a real-time press afterwards does |
| RX-32 | CC 120 in a block still in progress when RECEIVE is explicitly turned on: PANIC wins; turning it on afterwards holds |

Not established by any of this: what Logic and Live do; how the temporary editor feels.

## Results (2026-11-27, this branch, Apple Silicon, macOS 26)

Commands: `build/wildband_tests`, `tools/run_plugin_lifecycle_check.sh build`, `tools/run_plugin_lifecycle_check.sh
--control <PR #17 WILDBAND.vst3> build` (with the PR #17 AU installed), `build/.../wildband_plugin_check vst3=...`,
`tools/run_tuner_check.sh build`.

| Check | Result |
|---|---|
| RX-01..RX-08 | pass (part of 972 engine checks, 0 failed; RX-07/RX-08 added after the review) |
| RX-22..RX-25, VST3 and AU (ordering audit) | 16 of 16 pass. **Negative control:** the same harness against the first version's `Plugin.cpp` (79f0886) fails 14 of 16. RX-22 (both orders), RX-23 (PANIC and restore), RX-24 and RX-25 each opened a connection there; the 2 that pass there are RX-25's positive half. Full RX run after the fix: 52 of 52 plus auval (docs/p1/evidence/plugin-receive-check.txt) |
| RX-11 positive control (PR #17 build, same scenario) | VST3 1 connection, AU 1 connection: the scenario detects a build that connects without RECEIVE |
| RX-10..RX-20, VST3 and AU | 36 of 36 pass (first version; still passing after the ordering fix). RX-11: 0 connections over 10 s of real-time rendering with notes played. RX-12: first connection 0.02-0.03 s after the gesture. RX-13: closed 5.3 s after callbacks stopped, reconnected on resume with no gesture. RX-16 restore took < 1 ms and closed the stream. RX-17 off / restore / destroy mid-connect: no later connection, destroy < 10 ms. RX-19: one connection per receiving instance, destroying one closed only its own |
| RX-21 | auval: AU VALIDATION SUCCEEDED; 0 connections counted, 0 remote TCP seen. As in PR #17 this zero proves nothing: auval pumps no message loop, so the timer that makes requests never runs there |
| General headless checks | 24 of 24 (frozen order in both formats). The 6 s real-time check now makes the RECEIVE gesture and then reaches the default (real) stations |
| Tuner real-time checks | 28 of 28, including RL-23 (resume is not a retune) |

### Results of the concurrency correction (2026-11-30)

Reproduction e3aa543 (tests only), correction 15e9943, cf32e49, 16f61b9. Evidence:
[`evidence/plugin-receive-concurrency-check.txt`](evidence/plugin-receive-concurrency-check.txt).

| Check | Result |
|---|---|
| `wildband_receive_check` before the correction | **11 of 28 fail**, the same in three runs: RX-26 (8 of 8), RX-28 (the old control authorised at ten of ten moments inside a restore), RX-29 (2 of 2) |
| `wildband_receive_check` after | 28 of 28, in eleven runs. RX-27, RX-30, RX-31 and RX-32 are guards: they passed before as well |
| RX-01..RX-09 (unit) | pass, part of 990 engine checks, 0 failed (972 before). RX-09: 40 orders, none wrong; the swapped restore is caught |
| RX-10..RX-25, VST3 and AU, and auval | 52 of 52 plus auval |
| General headless / tuner real time | 24 of 24 / 28 of 28 |
| Mutation tests | 7 of 7 mutants of `ReceiveRequests` caught by the unit checks, 2 of 2 of the plugin by RX-26 and RX-28. One mutant survived at first; a check was added |
| ThreadSanitizer (`ReceiverControl.h`, four threads, 6 s) | 0 warnings (positive control 1). A block never saw a mapping older than its epoch; with the restore's steps swapped it did 294 135 times |

`run_plugin_lifecycle_check.sh` used to end with grep's exit status, so a failing bundle check would have ended with 0.
Corrected. Counts recorded above were read from the check's own "N checks, M failed" lines and stand.

The stress source is `tests/ReceiveStress.cpp`; the mutants are listed, as edits, in the evidence file. Rings in this
build is upstream at the pinned commits (f4cfa76, stmlib e3bd7c9).

Not established by this: the same races inside a real host; ThreadSanitizer over the whole plugin (it ran on the header,
whose shared state is atomic or locked by construction); anything about the order in which a host collects MIDI before it
calls the plugin.

Not established: behaviour in Logic, Live or any other DAW; how the temporary editor and LEARN feel in use; VST3
validator; signing and notarisation; whether a host under App Transport Security allows the plain-http stations.

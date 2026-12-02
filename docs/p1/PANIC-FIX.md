# WILDBAND — PANIC in the plug-in: the correction and its regression (registered before the change)

**Status:** the requirements, definitions and tests below were committed before the correction. The results on the original code (the negative control) follow them, then the correction and its results. Diagnosis accepted by the owner (2026-12-01): PANIC resets the engine and revokes RECEIVE, and the radio's 20 ms fade-out, read after the reset, excites the cleared Rings and DISSOLVE, which ring (they hold at FEEDBACK 1.0). [Host findings](evidence/p1r-host-findings.txt). By MIDI (CC 120) there is a second delay: the plug-in resets only when its message-thread timer applies the request, up to a timer period (33 ms) later, or longer if that thread is busy. PANIC is the emergency recovery; a gentle, decaying stop is a separate future performance control, not part of PANIC.

## What PANIC must do (requirements)

| | |
|---|---|
| R1 | RECEIVE is revoked at once: by the editor's PANIC in the call itself; by CC 120 at the plug-in's next message-thread pass (its timer, 30 Hz), as today |
| R2 | No radio sample reaches the engine after PANIC's reset: neither the station's fade-out, nor anything buffered, nor a station already asked for |
| R3 | **Exact silence** (every sample 0.0 on both channels) from the origin below, within 25 ms of it at the most |
| R4 | Silence stays until an explicit RECEIVE or another legitimate excitation; no stale receiver data, no request already in flight and no pending toggle brings sound back, however late the message thread runs |
| R5 | Repeated PANIC is safe; RECEIVE after PANIC works as before |
| R6 | Nothing allocated, locked or blocking on the audio thread |
| R7 | Ordinary playing does not change: nothing differs until a PANIC |

**Origin, and what is counted.**

- *Editor:* the return of the plug-in's PANIC call (on the message thread). Silence is required from the first sample of the first audio block that begins after it. The harness reads the count of blocks begun immediately after the call returns.
- *MIDI:* the audio block whose MIDI carries CC 120, wherever in the block the event lies (the tests put it on the block's last sample). Silence is required from that block's first sample, whatever the message thread is doing.
- **Not counted:** how long a host takes to deliver the click or the MIDI, and its output latency after the plug-in.
- **The 25 ms bound.** The plug-in's own contribution on the editor path is at most the block in progress when the call returns, so the bound holds when a block is 25 ms or shorter (1,200 samples at 48 kHz, 1,102 at 44.1 kHz, 2,400 at 96 kHz). With a longer block the plug-in adds at most one block; that is the host's buffer, which the plug-in cannot shorten. On the MIDI path it adds nothing: the block of the event is silent.

**Paths.**

- The plug-ins (AU, VST3) are affected: their PANIC revokes RECEIVE, which fades the radio.
- The standalone's PANIC silences the resonators and leaves the radio playing, by design (it has no RECEIVE). Its path is not changed, and PX-10 shows it.

## Tests (registered)

- **`wildband_panic_check`** (`tools/PanicCheck.cpp`, through `tools/run_panic_check.sh`, local server on port 8766). The real `WildbandProcessor` in process, prepared as a host prepares it and called back in real time on its own audio thread, playing the local test stations (`tools/stream_test_server.py`: a 440 Hz clip, a 2 s burst then real time). The test's main thread is the message thread: the plug-in's timer runs only while it pumps, so a busy message thread can be imitated.
  - It uses only what a host or the editor reaches: `panic()`, `processBlock`, `setReceive`, `receiving()`, the parameters, the editor's choices, and the receiver's public state and counters. The same source therefore checks the original code.
- **`wildband_plugin_check panic=1`**: the built AU and VST3 bundles through JUCE's hosting, CC 120 only. A hosting process cannot press a plug-in's own button or set its saved choices.
- **Case procedure:** wait until the station is heard (receiver LIVE and the last 0.1 s not silent; more than 8 s without is an inconclusive failure), play 1 s, PANIC, record.

| ID | Case | Required |
|---|---|---|
| PX-01 | In process, 48 kHz / 64: each of the 3 models × 5 places of DISSOLVE × FEEDBACK 0.55 and 1.0, PANIC from the editor | R3 for 1 s from the origin; RECEIVE off on return; the station heard again within 6 s of an explicit RECEIVE (R5) |
| PX-02 | The same 30 cases, PANIC by CC 120 | R3 for 1 s; RECEIVE off 0.2 s after the origin; R5 |
| PX-03 | 44.1 kHz / 512 and 96 kHz / 32: 3 models, half and half, FEEDBACK 1.0, both paths | As PX-01/02 |
| PX-04 | Transitions, both paths: PANIC while CONNECTING (a station that never answers), while BUFFERING, and just after a retune (TUNE moved to another station and the request made) | R3 for 3 s; RECEIVE off; the receiver IDLE at 3 s; no connection attempt started between 0.2 s and 3 s (R4) |
| PX-05 | Three PANICs within about 70 ms (editor, CC 120, editor), then RECEIVE | R3 for 1 s from the first; R5 |
| PX-06 | PANIC with RECEIVE already off (after a fade-out, the engine still ringing), both paths | R3 for 1 s; the receiver IDLE; no connection attempt |
| PX-07 | Hosted AU and VST3, 48 kHz / 64 and 44.1 kHz / 512: 3 models × FEEDBACK 0.55 and 1.0, CC 120, the default place (half and half) | R3 for 1 s from the CC 120 block; after a RECEIVE press, a new connection and sound |
| PX-08 | Before any PANIC, the plug-in's output is the same with and without the correction (R7) | The existing RP-15, RX and lifecycle checks, unchanged, and the suites |
| PX-09 | CC 120 with the message thread stalled for 1 s after it (no timer pass), then running: while playing, while buffering, and mid-retune | R3 for 1.6 s from the origin, stall included; RECEIVE off and the receiver IDLE after the stall |
| PX-10 | Standalone (the bare instrument, its own PANIC flag, the radio tuned directly) | Unchanged and unaffected: the radio still LIVE, and sound again within 1 s (the resonators re-excited by the live station) |

**Negative control.**

- PX-01, PX-02, PX-07 and PX-09 must fail R3 on the original code: this branch's test commit, whose product source is `9a1bb13`'s, and the installed candidate's own bundles (`auditions/p1r-candidate`, checksums verified before and after).
- A failure counts only with the station heard; an inconclusive case does not count.
- Each case reports its peak over the first 0.1 s, its peak from 0.1 s on, and its last non-zero sample. They show whether the sound comes from the dispatch delay (MIDI, the first 33 ms or so) or from the excited, cleared engine (all through the second, at FEEDBACK 1.0).
- R6 is checked by reading the change (atomics and integers only) and by the existing allocation runs.

## Negative control: results on the original code

Run 2026-12-01 on this branch before any product change (product source identical to `9a1bb13`). Record: [evidence/panic-negative-control.txt](evidence/panic-negative-control.txt).

| Group | Cases | Not silent, the station heard | Inconclusive | What sounds after PANIC |
|---|---|---|---|---|
| PX-01 editor, 48 kHz / 64 | 30 | **30** | 0 | The excited engine through the whole second, from sample 24 on (the engine's latency): DISSOLVE off, before, and half and half 47,976 of 48,000 samples, *after* 29,680, *instead* about 11,870. Peaks 0.012 to 0.086. Still ringing at 1 s at FEEDBACK 0.55 too. |
| PX-02 CC 120, 48 kHz / 64 | 30 | **30** | 0 | The same, plus the dispatch delay: the station itself until the timer pass (first-0.1 s peaks up to 0.086) |
| PX-03 44.1 kHz / 512, 96 kHz / 32 | 12 | **12** | 0 | The same at both rates and both paths |
| PX-07 hosted, the candidate's own AU and VST3 bundles | 24 | **24** | 0 | The same in both formats, at 48 kHz / 64 and 44.1 kHz / 512 |
| PX-09 CC 120, message thread stalled 1 s | 3 | **3** | 0 (after the correction below) | The station goes on playing for the whole stall, whether it was playing, buffering or just retuned |
| PX-04 transitions | 6 | 2 | 0 (after the correction below) | Just after a retune, by both paths: 3 s of sound. CONNECTING and BUFFERING are silent on the original (nothing was playing). |
| PX-05 three PANICs | 1 | 1 | 0 | 34.6 ms, then silence |
| PX-06 RECEIVE already off | 2 | 1 | 0 | CC 120 only: 6.6 ms of the ringing engine, until the timer pass (the dispatch delay alone) |
| PX-10 standalone | 1 | — | 0 | Passes: the radio plays on and re-excites the resonators, as designed |

- **The negative control holds.** Every registered case of PX-01, PX-02, PX-03, PX-07 and PX-09 fails R3 with the station heard, on the code as it is and on the installed candidate's own bundles. The candidate's checksums were verified before and after: 0 not OK.
- R1 and R5 pass everywhere on the original: RECEIVE is off as required, and the station returns after an explicit RECEIVE.
- **Harness corrections after the first run** (commit `0ddbbce`, before any product change; no requirement, case or criterion changed):
  1. BUFFERING was never caught: the server's 2 s burst carried the receiver through its 0.75 s prebuffer between two looks. The test server gained `/slow`, with no burst, and the buffering cases use it. PX-04 and PX-09 were then run again on the original.
  2. The runner exited with the killed server's status (143), not the check's. Its trap now keeps the check's status.

## The correction

**As proposed before the run (unchanged).**

- After a plug-in PANIC, the receiver delivers silence, whatever is playing or buffered.
- The silence ends only when two things are true. First, a request for *no station* has been made at or after the generation the receiver had when PANIC was decided: the revocation. Second, what was playing has faded to zero.
- After that, only a station asked for again can sound, and it can be asked for only by an explicit RECEIVE.
- Arming:
  - The editor's PANIC arms it before the revocation, so the generation it records is the one still playing.
  - CC 120 arms it in the audio block of the event, before that block is rendered, and resets the engine there. The revocation follows at the timer's pass, however late.
- A request for another station (a retune) or a restart at a new sample rate is not a request for no station, so it does not end the silence. A sample-rate restart *with* no station is one: the receiver stays idle.
- The standalone never arms it.

**First version (commit `85e8382`), superseded by the revision below.**

- `Radio::hush()` records the receiver's current generation as the one to silence.
- `Radio::read()` then fills its output with zeros and holds the tuner-static gap at zero. When the gain has reached zero and a request for no station has been made at that generation or later, it clears the hush, by compare-exchange, so a newer hush is kept.
- `request()` and `setOutputRate()` record the latest generation that asks for no station.
- The plug-in's `panic()` hushes before it revokes. `processBlock` hushes and sets the engine's PANIC flag when the block's MIDI holds CC 120, before rendering it.
- Audio thread: atomic loads and stores, one compare-exchange and `std::fill` on the buffers it was given. No allocation, lock or wait.

**Revised after review (commit `b2a7668`), superseded by the second revision below.**

- *Why:* one interleaving ended the first version's silence too early.
  1. CC 120 arrives while the receiver is idle, so the hush clears in that block.
  2. A timer pass that is already past taking the MIDI requests then connects. That happens when RECEIVE was just granted, or the host just resumed.
  3. If the message thread then stalls, the new station can play before the PANIC is applied, and its fade lands after that pass's reset.
  - The public surface cannot force this interleaving, so it is **closed by construction, not tested**.
- *Now:*
  - Each `hush()` is counted.
  - A PANIC's own revocation answers the hushes counted before it, once it has stopped the receiver (`unhush`): the editor's `panic()` after `revoke()`, and the timer after it applies a CC 120.
  - The audio thread stays silent until its hushes are answered and what was playing has faded to zero.
  - Nothing else ends the silence: not a retune, not another revocation, not a restart.
  - In the plug-in, a station is connected only while RECEIVE is granted. Every PANIC is applied, as a revocation, before any later connection. So once the hush ends, only a station asked for after the PANIC can sound.
  - `request()` and `setOutputRate()` are unchanged from `main`.
- *Audio thread:* atomic loads, one integer of its own and `std::fill` on its own buffers. `unhush` runs on the message thread. No allocation, lock or wait.

**Second revision, after the owner's review of #40 (commit `6617935`; the correction proposed for merging).**

- **The owner's hypothesis.**
  1. The timer takes an earlier PANIC and a later RECEIVE toggle.
  2. A newer CC 120 hushes on the audio thread.
  3. The timer counts that hush, cancels, and acknowledges it.
  4. The timer then reconnects on the earlier toggle, although the newer PANIC has not been applied.
- **Confirmed** by an explicit state machine of the PANIC path, explored over every interleaving ([`tools/panic_interleavings.py`](../../tools/panic_interleavings.py), [record](evidence/panic-interleavings.txt)).
  - In `b2a7668`, the station granted by the earlier toggle is heard after the newer PANIC once the audio thread runs four reads with no timer pass between them: the fade, the switch, then the station. That means a message thread stalled for longer than the receiver's 0.75 s prebuffer.
  - **The `b2a7668` paragraph above was wrong** to say that every PANIC is applied before any later connection. A PANIC published after `take()` is not.
- **The fix** binds each acknowledgement to the PANICs actually consumed:
  1. `processBlock` publishes CC 120, *then* hushes. Any hush the timer can count therefore already has its PANIC published.
  2. The timer counts the hushes under `receiverLock` *before* `take()`, and acknowledges that count after its revocation, on every pass. Every hush it acknowledges had its PANIC consumed by this pass or an earlier one, and that PANIC has already been applied as a revocation. A newer PANIC still waiting is never acknowledged.
  3. The editor's `panic()` runs under `receiverLock`, so no timer pass counts its hush before its revocation.
  4. When a hush is answered, `read()` cuts whatever the reader is still fading, which can only be the old station. A hush answered one pass later is then not held open by a station granted in between, which fades in again.
- **Each of the four is necessary.** In the model, the fix holds in all six scenarios. Weakening any one of the four fails at least one scenario: either something is heard after a PANIC, or a hush is never answered.
- **What is unchanged:**
  - The authorization precedence in `ReceiverControl.h`.
  - The audio thread's operations: atomics, an integer and `std::fill`.
  - The registered tests and the negative control.
- **The model's limits.** It assumes the host keeps calling back and the receiver delivers at once, the worst case, except in the read that flushes the old station. It does not model the engine. It is evidence about the protocol, and the C++ is checked against it by reading. The interleaving itself cannot be forced through the plug-in's public surface, so it has no C++ test.

**Correction to the registration (R6).** The registration said R6 is also checked "by the existing allocation runs". Those (`tests/Tests.cpp`) cover `Engine::process` only: not `Radio::read`, and not the plug-in's `processBlock`. So, after the registration and disclosed here, `wildband_panic_check` gained a count of heap allocations on the plug-in hosts' audio threads inside `processBlock`, over its whole run, with that gate's instrument and a positive control. Reading the change remains the evidence for locks and waits.

## Results with the correction (the first revision, `b2a7668`)

Record: [evidence/panic-correction-results.txt](evidence/panic-correction-results.txt).

- **Part A:** the revised correction `b2a7668`, on an idle machine. Every group passed.
- **Part B:** the first version `85e8382`, run twice. It gave the same results before the review found the interleaving above.

The table is part A's.

| Requirement | Cases | Original code | With the correction |
|---|---|---|---|
| R3 exact silence, editor (PX-01, PX-03) | 36 | 36 sound | **0**: every sample 0.0 for 1 s from the origin |
| R3 exact silence, CC 120 (PX-02, PX-03) | 36 | 36 sound | **0** |
| R3, hosted AU and VST3 as built (PX-07) | 24 | 24 sound (the candidate's bundles) | **0** (the bundles built at `b2a7668`) |
| R2, R4 transitions: connecting, buffering, just after a retune, both paths (PX-04) | 6 | 2 sound (retune) | **0** for 3 s; RECEIVE off, the receiver IDLE, no connection attempt from 0.2 s on |
| R4 with the message thread stalled 1 s (PX-09) | 3 | 3 sound | **0** for 1.6 s; then RECEIVE off, the receiver IDLE |
| R5 repeated PANIC then RECEIVE (PX-05) | 1 | 34.6 ms of sound | **0**; the station heard again |
| PANIC with RECEIVE already off (PX-06) | 2 | CC 120: 6.6 ms | **0**; IDLE, no connection |
| R1, R5 RECEIVE off, then back after an explicit RECEIVE | every PX-01..03 case | pass | pass |
| R6 no allocation, lock or wait | — | — | Reading: atomic loads, an integer and `std::fill` on the audio thread. **0** heap allocations on the plug-in's audio threads inside `processBlock` over the whole run (the counter's positive control: 1) |
| R7 ordinary playing unchanged (PX-08) | — | — | **The radio path:** the tuner check, 28/28. That is the real `Radio` and engine on the local server: retunes, stale audio, restarts, dropouts and PANIC during a wait, all un-hushed. With no PANIC, the new branch in `read()` is not taken. **The engine and the plug-in:** ctest 6/6; `wildband_tests` 1,048; `wildband_rings_tests` 568; state 14; plug-in check 104/104, whose RP-15 sample identity uses the injected test input in place of the radio, so it covers the engine path only; lifecycle 38 + 52 (RX); settings 45. The same counts as main, read from each binary. |
| Unaffected path: the standalone (PX-10) | 1 | pass | pass: its PANIC resets the resonators, and the radio plays on and excites them again, by design |

**The bound.**

- *Editor:* every sample is 0.0 from the first block that begins after the call returns. The plug-in's own contribution is therefore at most one block: 1.3 ms at 48 kHz / 64, 11.6 ms at 44.1 kHz / 512, 0.3 ms at 96 kHz / 32. All are within 25 ms.
- *CC 120:* every sample is 0.0 from the first sample of the block that carries the event, whatever the message thread is doing. The plug-in contributes nothing.
- *Not counted:* the host's delivery of the click or the MIDI, and its output buffering.

**Limitations.**

- PX-07 runs through JUCE's hosting, not Logic or Live. Hosted with the bundles, only CC 120 can be sent, because the editor's button cannot be pressed from a hosting process. The editor path is checked in process.
- `auval` was not run on the corrected AU: it needs the AU installed, and nothing is installed.
- The interleaving that the revision closes is closed by construction (reasoned above), not by a test.
- Logic and Live with the correction have not been tested. Nothing is installed: the candidate `9a1bb13` stays installed, with its known PANIC defect, until a reviewed correction is installed.
- The standalone path is checked on the shared `Instrument` with its own PANIC flag (PX-10). The app's button was not clicked.
- Supported conditions measured: 44.1, 48 and 96 kHz; blocks of 32, 64 and 512 samples; FEEDBACK 0.55 and 1.0; the three models; DISSOLVE's five places (at 48 kHz / 64); default settings otherwise.
- Disclosed invocation errors, re-run correctly (see the record): the plug-in check with the lifecycle mode's fixtures, and the settings check with the wrong file.

## The candidate, with the second revision (`9a78854`)

Record: [evidence/panic-candidate-9a78854.txt](evidence/panic-candidate-9a78854.txt).

- **Built** from clean sources at `9a78854` (`tools/make_candidate.sh`, a `--clean-first` build in `build/`), into `auditions/p1r-panic`.
- **Sealed:**
  - 102 files listed in `SHA256SUMS`. That manifest's own digest is `2e7f18a6…`.
  - The AU `e9f869f4…`, the VST3 `2fc6dcd2…` and the app `fcd20ab7…`. Each carries the commit and passes `codesign --verify --deep --strict`.
- **Installed for development on 2026-12-01**, with the owner's authorization: the sealed AU and VST3, byte-identical to the folder. [Record](evidence/panic-installed-9a78854.txt).

Run from inside the folder, with its own programs, scripts and fixtures. The checksums were verified before and after. Every check passes:

| Check | Result |
|---|---|
| The interleaving model | Finds the counterexample in `b2a7668`; the fix holds in all six scenarios |
| PANIC, in process (PX-01..06, PX-09, PX-10) | 170/170; R6: 0 allocations |
| PANIC, hosted on the candidate's AU and VST3 (PX-07) | 48/48 |
| RECEIVE under concurrency | 38 |
| RECEIVE lifecycle, AU as built | 38 + 52 |
| The radio path (tuner) | 28 |
| `wildband_tests` | 1,048 |
| `wildband_rings_tests` | 568 |
| State | 14 |
| Plug-in check | 104 |
| Settings | 45 |
| ctest | 6/6 |

The `9a1bb13` candidate and the W3 rollback assets are unchanged.

**Installed checks, 2026-12-01:**
- strict `auval` succeeded, with no warning;
- RECEIVE under concurrency 38, lifecycle 52, and RX-21 (`auval` made no connection);
- PANIC through the installed AU and VST3: 48/48.

**Remaining:** the owner's focused Logic and Live test, rows P1 to P7 of [PANIC-HOST-TEST.md](PANIC-HOST-TEST.md). Then #40's final review.

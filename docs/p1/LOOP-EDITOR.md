# WILDBAND — LOOP's waveform and splice editor (registered before the code)

**Status:** registered 2026-12-06, before any code of the editor; built and checked the same day (§6), awaiting the owner's audition. LP-14 waits for the candidate. **Why:** the owner's verdict on `auditions/p1-loop` (2026-12-06, [LOOP.md](LOOP.md) §10): LOOP is "functional and musically promising, but difficult to control with the current interface", provisionally accepted pending a waveform and splice editor and P2's routing. This is the editor. The routing is [p2/ROUTING.md](../p2/ROUTING.md), on its own branch, stacked on this one.

**Branch:** `p1/loop-ui`, from `p1/loop` at `a5005fe`. Its own draft PR, based on `p1/loop` (#51). Nothing here merges or installs without the owner.

**Scope:** a functional prototype. It is not the final visual redesign. Nothing in LOOP's sound changes: the DSP that the owner auditioned is the comparison baseline. That covers the reel, the grains, the corrections C1, M1 and N1 to N4, and the five actions.

## 1. What the owner asked for

The owner's instruction, §2. The editor shows the captured waveform and the playhead in real time, and every splice marker, with the active splice highlighted. It lets the user add, remove and move markers on the waveform, and select and audition a single splice. It stays in sync with CAPTURE, PLAY, MARK, NEXT and CLEAR. It makes forward, reverse and granular playback visible, and tells EMPTY, CAPTURING, PLAYING and STOPPED apart. The MIDI-mappable performance controls stay as they are.

The constraints:

- The capture stays ephemeral: never serialized.
- Communication between the audio thread and the UI is safe: no allocation, blocking lock or unsafe operation on the audio thread.
- It works in the standalone, the AU and the VST3.

**Reference:** Tapestry's reel display, `src/Tapestry.cpp` in `shortwavlabs/vcv-tapestry` at `48517c8`, its `ReelDisplay`. It was read for behaviour only: the waveform, the splice shading, the playhead and the grain marks. The editor's code is written fresh in JUCE, and nothing of the display is ported.

## 2. Design

### The loop's editor operations

There are four new operations in `src/Loop.h`, WILDBAND's own, in that file under its licence (GPL-3.0-or-later, the owner's, [LICENSING.md](../LICENSING.md)). They are bookkeeping on the splice list, not DSP. They are never saved, not host parameters, and not MIDI targets.

| Operation | What it does | Refused when |
|---|---|---|
| **add** at frame *f* | Splits the splice strictly containing *f*. If that is the current splice, its first half stays current, as with MARK. A split before the current splice keeps the same splice current (its index moves up). | *f* on a boundary or outside the loop; 16 splices |
| **remove** the marker at *f* | Merges the splices on either side of it. The merged splice is current if either half was. | no marker at exactly *f* (the loop's start is not a marker) |
| **move** the marker at *f* to *g* | *g* is clamped between its neighbours, leaving each side at least one frame. | no marker at exactly *f* |
| **select** the splice containing *f* | That splice becomes current and plays from its start, as NEXT does, but to a chosen splice. From STOPPED it plays, as PLAY does from STOPPED. | *f* outside the loop |

In every case an operation is also refused while the loop is EMPTY or CAPTURING, and when it was made for another revision of the splice list (see below).

**Addressed by frame and revision.** Every change to the splice list advances its revision: a capture, a CLEAR, MARK, an edit. An edit carries the revision of the snapshot the UI drew it from. A MARK, NEXT or CAPTURE that arrives by MIDI between that snapshot and the edit makes the edit stale, so it is refused and counted, not applied to splices the user did not see.

**Clicks.** In plain mode (N1, SIZE below 0.01, while sounding), an edit that touches the current splice goes through N3's 5 ms fade, as MARK and NEXT do there:

- that is add inside it, remove or move of either of its markers, and every select;
- it acts at the silent end, and the current splice then plays from its start.

In grain mode an edit acts at once, as MARK and NEXT do today. No new fade is added to the grain path, which is LOOP's DSP baseline. In either mode, an edit that does not touch the current splice changes no output sample. When STOPPED, edits apply at once.

**PANIC** applies a pending edit as it applies a pending MARK. The loop and its markers are kept, STOPPED (IR8).

### Audio thread to UI

- **The overview:** 4096 peak bins (the larger of |L| and |R|) over the reel's capacity, which is 8 s at the rate. The engine folds each frame in as the reel is written, read back from the reel, so the overview is what was captured, S3's sanitizing included.
  - A new capture starts again from bin 0. The first frame of a bin stores, and later frames keep the larger value, so nothing is cleared in bulk.
  - The UI reads only the bins below the captured length.
  - Each bin is an atomic.
  - **Ceiling:** the bins are spread over the capacity, so a 0.5 s loop is 256 bins wide. If that proves too coarse, re-bin after the capture, off the audio thread.
- **The snapshot:** the state, the splices' boundaries, the current splice, the revision, the captured length and the capacity. Also the playhead, the speed ratio (signed; 0 in the dead zone), plain or grain mode, and each grain's position and window.
  - The engine publishes it once per callback through a three-slot latest-value exchange. That is `PlanMailbox`'s, from `src/Patch.h`, made a template.
  - Wait-free on both sides; the reader never sees a mixture.

### UI to audio thread

- A 32-entry single-producer, single-consumer queue in the engine.
- At the control tick, inside the block that already handles LOOP's actions, the engine takes one edit, and only when no gesture is waiting on a fade.
  - That block snaps LOOP's knobs if it was not running, and keeps `loopRuns` right, so a select from STOPPED is heard.
- A full queue drops the edit and counts it. A stale or invalid edit is refused and counted.

### Gestures and display

**Gestures**, which are disabled while EMPTY or CAPTURING:

- Click a splice: select and audition it.
- Double-click: add a marker there. The first click of the double-click selects the splice.
- Drag a marker: move it, committed on release. The UI shows where it is going meanwhile.
- Right-click or alt-click a marker: remove it.

The mapping between frames and pixels, the hit-testing and the turning of a gesture into an edit are JUCE-free (`src/LoopEdit.h`), so they are tested without a window.

**Display:**

- the state, in words;
- the waveform;
- the splices, alternately shaded, with the current splice highlighted and its two markers brighter;
- the playhead, as a line, with an arrow giving its direction and the speed ratio as a number;
- in grain mode, each sounding grain as a tick whose height is its window, and the number of voices;
- in plain mode, the word PLAIN.

While CAPTURING, the waveform grows as it is recorded. While EMPTY, the area says so.

**Size:** LOOP's panel grows by 88 px. The editor becomes 980 × 1014, and the standalone's minimum height 974 (LE-D1). LD10 records the sealed candidate's 980 × 926 and is not rewritten.

## 3. Requirements and tests (registered before the code)

ctest: `wildband_loop_editor_tests`, a new target, WILDBAND's own, AGPL-3.0-only. Each requirement is checked as stated in the table.

| ID | Requirement | How it is checked |
|---|---|---|
| LE-01 | **No edit, nothing changes:** LOOP's DSP, MARK and NEXT are as they were. | LOOP's suites unchanged and passing: `wildband_loop_tests` (LQ-03, LP), `wildband_loop_integration_tests` (LI-01's digests, LI-02 to LI-04, LI-10), and `wildband_loop_reference` where Tapestry is given (LQ-01). |
| LE-02 | **The overview is the capture:** each bin equals the largest \|L\| or \|R\| of its captured frames. A new capture starts again; bins past the captured length are not read. | At 44.1, 48 and 96 kHz, a capture of a known signal through the engine, against the reel read back. A second, shorter capture leaves no trace of the first. |
| LE-03 | **The snapshot is never torn**, and agrees with the loop. | A writer thread publishing as the engine does, while a reader thread checks every snapshot's invariants (boundaries strictly increasing, the last equal to the captured length, the current splice in range), 10⁶ times. In the engine, the snapshot after each operation equals the loop's own state. |
| LE-04 | **The operations' semantics and refusals**, as in §2's table, and the revision advancing on every change. | The loop directly: each operation, each refusal, the index bookkeeping (a split before, at and after the current splice; a remove of each of its markers), clamping, 16 splices, EMPTY, CAPTURING and a stale revision. |
| LE-05 | **Edits do not click.** An edit that does not touch the current splice changes no output sample, in plain and grain mode. In plain mode, an edit that touches it acts only once the output has faded to exact silence, then fades in over 5 ms. | Renders with and without the edit compared sample for sample. The sample where the plain-mode edit takes effect is exactly 0, and the fades are N3's. |
| LE-06 | **Real-time safety:** no allocation on the audio thread with edits flowing; a full queue drops and counts; a stale or invalid edit is refused and counted. | `malloc_logger` on the processing thread while a UI thread pushes edits (as LQ-04's gate); a 33rd edit dropped; the counters. |
| LE-07 | **In the real window:** in the standalone, the AU and the VST3, click selects, double-click adds, drag moves and alt-click removes. The editor is at its new size, with nothing overlapping. | EditorCheck (`tools/run_editor_check.sh`), with the screen unlocked, against the built shells. The geometry and gestures are also checked without a window (LE-04's target). |
| LE-08 | **Ephemeral:** nothing of the loop or its markers is saved; a restore gives EMPTY. | LI-06 and LP-13 unchanged and passing; the saved state after edits searched for the markers' frames. |
| LE-09 | **PANIC:** a pending edit applies, as a pending MARK does; the loop and its markers are kept, STOPPED. | The loop and the engine: an edit pending on its fade, then PANIC. |
| LE-10 | **Host and MIDI unchanged:** the 30 host parameters (IDs, order, ranges) and the MIDI targets, LOOP's five actions included. | LI-05 and LI-08 unchanged and passing. |
| LE-11 | **Real time unchanged:** the editor's publishing costs nothing measurable against LQ-04. LP-14's limits still hold. | LQ-04 re-run and reported against its record. LP-14's sweep at the candidate, with the editor open. |
| LE-12 | **Instances are independent:** an edit to one instance changes nothing in another. | Two engines, edits to one; the other's output and snapshot unchanged. |

## 4. Decisions for the owner (provisional; built with the first answer)

| ID | Decision | Built with |
|---|---|---|
| LE-D1 | The editor's size | 980 × 1014, 88 px higher; the standalone's minimum height 974 |
| LE-D2 | Edits in grain mode | At once, as MARK and NEXT are today; only plain mode fades |
| LE-D3 | Double-click to add | The first click selects (and auditions) the splice |
| LE-D4 | A split of the current splice | Its first half stays current, as with MARK |

## 5. Order of work

1. This registration.
2. LE-04's tests, red, then the loop's operations.
3. The snapshot, overview and queue tests (LE-02, LE-03, LE-05, LE-06, LE-09, LE-12), red, then the engine.
4. The geometry and gestures, tested without a window, then the panel.
5. EditorCheck (LE-07), the existing suites (LE-01, LE-08, LE-10), and LQ-04's report (LE-11).
6. The draft PR, separate from the routing work.

The sealed standalone, AU and VST3 candidate, with LP-14 (LE-11) and the owner's audition guide, comes with P2's routing, at the end of the owner's §6.

**Resources:** local builds and tests in the existing `build/`. No new persistent build tree, no metered service.

## 6. Results (2026-12-06)

Built and checked on `p1/loop-ui`, in the existing `build/`. Evidence: [loop-editor-checks.txt](evidence/loop-editor-checks.txt).

| ID | Result |
|---|---|
| LE-01 | **Pass.** The whole ctest suite passes on the final tree (15 of 15). That includes LOOP's suites, unchanged: `wildband_loop_tests` 574 checks, 0 failed (six runs); `wildband_loop_integration_tests`; `wildband_loop_reference`. |
| LE-02, LE-03, LE-05, LE-06, LE-09, LE-12 | **Pass.** `wildband_loop_editor_tests`, 118 checks, 0 failed. The torn-snapshot run is 10⁶ reads; the allocation hook sees more than 2000 edits flow with no allocation. |
| LE-04 | **Pass** (the same target, at `a166e4b`). |
| LE-07 | **Pass, in the real window.** By mouse, a double-click adds a marker, a click selects a splice, a drag moves a marker to 30 %, and an alt-click removes it, each read back from the engine. Run in the standalone (`wildband_depth_check`, 34 of 34) and in the plug-ins' editor (`tools/run_editor_check.sh`, 23 of 23, the editor 980 × 1014). EditorCheck opens the plug-ins' editor class, which the AU and the VST3 open, in a window of its own, with the processor's callbacks. It did not open the bundles in a host. The bundles were loaded headlessly for LE-10. The standalone was also run with `WILDBAND_TEST_INPUT`, so that the capture is not silent; the screenshot then shows the waveform. |
| LE-08 | **Pass.** After an add and a move, the saved state is byte for byte the state saved before them, and a restore gives EMPTY (`wildband_state_check`, 77 of 77). LI-06 and LP-13 are unchanged. |
| LE-10 | **Pass.** LI-05 on the built AU and VST3, loaded from `build/` and not installed (`wildband_plugin_check`, 82 of 82). LI-08 passes in the state check. |
| LE-11 | **LQ-04 re-run, within its record** (six runs, nothing else running). The plain loop costs 14.2 to 15.7 ns per sample (§8 of LOOP.md recorded 15.0 to 15.6). DENSITY 1 at 96 kHz costs 64.5 to 66.9 ns (recorded 63.7 to 66.4). The worst sample after MARK is 8.3 to 22.0 µs, against 12.8 to 22.5 µs in the second before it, where LOOP does nothing new: still the scheduler's noise. LQ-04 measures the loop alone. The engine's publishing (the overview and the snapshot) is measured by LP-14's sweep at the candidate, with the editor open. That waits for the candidate. |

**Outside ctest** (after `235cf18`, every target rebuilt against it): the settings check passes 101 of 101, the panic check 209 of 209 in process and 60 of 60 hosted on the built bundles. No window size is saved, so settings from the 926-high build need no migration.

**A harness fault, found and fixed in the harness.** At first LE-07 failed in the standalone with "no loop to edit". The check pressed CAPTURE right after a prepare, before any callback, and LP-04 does not count such a press. So the second press started a capture instead of ending it. The check now runs one callback first, as the engine tests' rig does. Nothing in the product changed.

**Seen, not changed (a prototype):** the state line is drawn over the waveform's top-left corner.

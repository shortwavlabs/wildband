# WILDBAND — the owner's qualification of candidate `46a5101` in Logic Pro and Live

**Status, 2026-12-03:** the owner's hands-on results for the plug-ins with the prototype interface, consolidated. **Corrected the same day after the owner's review:** four statements overstated what was established ([the corrections](#corrections-after-the-owners-review-2026-12-03)), and the owner's dispositions are recorded below.
- What was tested: [the checklist](PLUGIN-UI-HOST-TEST.md). What the candidate is: [PLUGIN-UI.md](PLUGIN-UI.md).
- Facts checked for this record, and the one measurement made for it: [evidence/owner-qualification-46a5101.txt](evidence/owner-qualification-46a5101.txt).
- This is a development candidate, not release qualification.

**Setup:** 48 kHz, 64 samples, Arturia MiniFuse 1. Logic Pro 13.0 (AU) and Ableton Live 12.4.16 Suite (VST3).

## The candidate

- **`46a510150e`**, in `auditions/p1r-ui`. All 108 files match its `SHA256SUMS`.
- **Installed:** the AU (`76ad6846…`) and the VST3 (`9bf69b78…`), both matching the sealed build. There is no other WILDBAND bundle in the system-wide plug-in folders.
- **Rollback targets, intact:** `9a78854` (`p1r-panic`), `9a1bb13` (`p1r-candidate`) and W3 (`w3-final`).
- **The source is unchanged since the candidate.** The later commits on this branch change only documents.

## Results

| | Logic Pro 13.0 (AU) | Live 12.4.16 Suite (VST3) |
|---|---|---|
| The prototype interface (U1–U10) | **Passed.** Observations on RECEIVE's MIDI mapping (below) | **Passed** (the focused VST3 interface test). MODEL's automation is still limited (below) |
| P1 PANIC at maximum FEEDBACK | **Pending** until the owner confirms it explicitly | Reported passed (owner's report, from the earlier PANIC session; see below) |
| P2 MIDI CC 120 | **Not tested by hand:** no suitable controller was connected, so no manual pass is recorded. Only the automated evidence stands: CC 120 in process and through the installed bundles (`PANIC-FIX.md`; 48/48 hosted) | **Unverified** until the route that delivered CC 120 is established (below) |
| P3 PANIC during a retune | **Passed** | Reported passed (owner's report, earlier PANIC session) |
| P4 Repeated PANIC | **Passed** | Reported passed (owner's report, earlier PANIC session) |
| P5 RECEIVE again | **Passed** | Reported passed (owner's report, earlier PANIC session) |
| P6 Real-time recording through the DAW, played back with WILDBAND disabled | **Passed.** Recording onto a track and its playback succeeded | **Passed** (confirmed by the owner, 2026-12-03). Recording onto a track and its playback succeeded |
| P7 Logic's Realtime bounce | **Open** (a release-qualification issue). The bounce started and never finished. The owner stopped it with Command-period, and no file was written (below) | Not applicable |

### Live: which candidate, and which CC 120

- **Which candidate.** **The owner confirmed the build identity for the focused Live interface test** (2026-12-03).
  - The installation facts are consistent with it:
    - only the user-level bundles exist, and both are `46a5101` by digest;
    - they were installed with the hosts closed (`plugin-ui-46a5101.txt`).
  - Those facts did not by themselves establish which plug-in Live loaded. The Live set saved on disk predates the installation, so it cannot show it either.
  - **The confirmation is not carried back** to the earlier session in which the owner ran the PANIC checks P1 and P3–P5 in Live. Those results stay reported, without an established build identity.
- **Which CC 120.** Ableton's article on [using MIDI CC in Live](https://help.ableton.com/hc/en-us/articles/360010389480-Using-MIDI-CC-in-Live) says that controllers 120 to 127 are not available in a MIDI clip's envelopes.
  - A real CC 120 therefore needed one of: an external controller, a virtual MIDI source, or a Max for Live device.
  - A clip envelope on another controller number, or WILDBAND's PANIC button, tests something else.
  - **Live P2 stays unverified** until the owner names the route.

### RECEIVE: its own MIDI learning, never host automation

The owner's Logic observations concern mapping RECEIVE to MIDI. Two mechanisms must not be confused:

- **WILDBAND's RECEIVE LEARN** (in its window) is the only way to put RECEIVE on a controller.
  - Click LEARN, then move a control. A press of that control (CC rising through 64, or a note-on) toggles RECEIVE.
  - The mapping is saved with the project. RECEIVE itself is never saved.
  - CC 120 cannot be mapped: it is PANIC ([contract](PLUGIN-RECEIVE.md)).
- **The host's automation and controller assignment** (Logic's Learn and Smart Controls, Live's MIDI Map Mode) cannot reach RECEIVE. It is not a host parameter. **This is prohibited by design and stays so:** a network connection follows only a deliberate gesture, never a lane, a restore or a host-side mapping.

**Still open:** what exactly the owner saw in Logic. The owner reported that RECEIVE's MIDI mapping prompted observations, but not their content. It remains an observation that needs clarification, and this record adds nothing to it until the owner states it. **Host parameter automation of RECEIVE stays prohibited** (owner, 2026-12-03).

### MODEL automation in Live (unchanged limitation, kept for P2)

- **What the owner found:**
  - Native stepped automation still cannot be drawn for MODEL in Live.
  - The model changes at about **20 %** (to sympathetic strings) and about **85 %** (to inharmonic string) of the lane.
- **What JUCE predicts (inferred):** its choice parameter takes the index as `roundToInt (value × 2)`. The changes should therefore fall at **25 %** and **75 %** of the normalized range (`juce_AudioParameterChoice.cpp`, pinned JUCE).
- **Not explained here:** why the observed points differ. It may be how the lane is read or scaled, or how Live interprets the parameter.
- **Kept as the P2 investigation:** the VST3 discrete-parameter metadata (step count, list flag) and how Live interprets it (lessons L5).
  - Parameter IDs, their order and state compatibility are preserved.
  - Nothing is changed for this candidate.

## Logic's Realtime bounce (P7): what was investigated, and what is not known

**Timeboxed, and not resolved.** It remains an explicit release-qualification issue: the ROADMAP's host qualification requires an explicit Realtime bounce from the Stereo Output.

**The owner's disposition (2026-12-03):**
- P7 stays an open release-qualification issue.
- H1, the continuous audio tail, is plausible but not established.
- **C1 comes first:** a short, explicitly bounded Realtime bounce with Include Audio Tail off. C2 to C4 are used only if they are needed to tell the hypotheses apart.
- There is no broad host-rendering redesign, and ROOM is not delayed for it.

**What is established:**
- **Related results in Logic** (whether they came from the same session as the bounce is not established):
  - The same candidate recorded and played back correctly in Logic (P6).
  - The owner stopped the bounce with Command-period, and no file was written. How cleanly Logic cancelled it is not established.
  - P3–P5 passed. These exercise PANIC, the receiver and the processor's lifecycle in the same host.
- **What WILDBAND gives a host that waits for silence** (measured in process; the evidence file):
  - With RECEIVE on, the radio never ends. Neither does LOCAL when it is patched.
  - The resonator's own tail ends (below −90 dBFS) between 0.3 s and 52 s at FEEDBACK 0.3 to 0.8.
  - At FEEDBACK 1.0 it never ends: −17 to −25 dBFS after 60 s, every model.
  - No case reaches exact zero within 60 s.
  - The plug-in reports a fixed tail of 10 s (`getTailLengthSeconds`), which does not describe these cases. It is noted for P5, not changed.
- **What Logic documents:**
  - Logic's [bounce](https://support.apple.com/guide/logicpro/bounce-a-project-to-an-audio-file-lgcp785a41c3/mac) option **Include Audio Tail** extends a bounce past its end point to capture tails.
  - Apple advises against it with plug-ins that add noise, its own Test Oscillator among them, because the bounce file would be too long.

**What is not known:**
- Whether Include Audio Tail was on.
- What the bounce range was.
- Whether the progress or the playhead advanced before the cancel.

These facts decide between the hypotheses. None is ranked above another without them:

| | Hypothesis | What would support it |
|---|---|---|
| H1 | Include Audio Tail waits for an output that never falls silent: the radio, LOCAL, or FEEDBACK near 1.0 | C1 completes; C2 completes; C3 shows the same behaviour without WILDBAND |
| H2 | A long range played in real time (a Realtime bounce takes as long as the range) | The progress advanced steadily and the range was long |
| H3 | A WILDBAND lifecycle or rendering stall | C1 also never completes, or the progress stops while Logic keeps running; P6 makes it less likely, but does not exclude it |
| H4 | Logic 13.0's own behaviour with this project | C3 or a stock instrument behaves the same |

**The controls** (each about a minute, in a copy of the project). C1 first; the others only if needed:

| | Do | Tells apart |
|---|---|---|
| C1 | Realtime bounce, **Include Audio Tail off**, a 10-second cycle range, RECEIVE on | H1 from H3: a completed bounce points away from a stall |
| C2 | Include Audio Tail **on**, **RECEIVE off**, the default patch (LOCAL not patched), FEEDBACK at 0.55 or less | Whether the tail extension ends once WILDBAND's output decays (measured below −90 dBFS within about 16 s; never exact zero) |
| C3 | WILDBAND removed: Logic's **Test Oscillator** with Include Audio Tail on (Apple's own example), then a stock instrument with one released note | The host's behaviour without WILDBAND, positive and negative |
| C4 | Repeat the original bounce and watch for 30 s after the end point: the progress, the playhead, Logic's response to the cancel | H2 and H1 (Logic still running) from H3 and H4 (frozen) |

**Not done, by design:**
- RECEIVE is not weakened. A Realtime bounce is a real-time render, so a granted RECEIVE plays in it.
- No rendering redesign is started.
- **The capture workflow the product relies on works:** real-time recording onto a track (P6).

## LOCAL: an instrument source (owner's decision, 2026-12-03)

**The owner approves LOCAL as a permanent musical source:** "Its existing sound is enjoyable and musically useful."

- **Its algorithm and character are kept as they are:** pings, noise bursts and rests (`TestSource`, `src/Engine.h`).
- **It is WILDBAND's internal generative excitation source,** not merely a test utility.
- **It belongs to the future patch field and the mixer** (ROADMAP P2, P4).
- **The deterministic test fixtures are kept independent of LOCAL's musical future.** Today one class is both: `TestSource` plays LOCAL and is the fixed input of the DSP tests.
  - Before LOCAL changes in any way, the fixture is separated from it, so the tests keep their exact input.
  - The tests are not changed now.
- **Its role (owner, 2026-12-03):** a generative melodic voice, favouring atonal and microtonal patterns, while Rings provides resonant pads and ambience. Today's behaviour is the starting point.
- **Its controls:** during P2, the agreed basic modulatable controls are considered: DENSITY, REGISTER, INTERVAL, CHAOS, TEXTURE and DECAY. (This record first said they waited until ROOM and Korupt were integrated; the owner's direction of 2026-12-03 places them in P2.)
- **Its routing:** independently routable to the mixer, not only through Rings.
- **Out of date now, to be corrected with the next code change (not in this candidate):**
  - the editor's and the standalone's status text, `LOCAL TEST SOURCE is playing. It is not live radio.`;
  - the comment on `TestSource`.
  - U6 of the checklist is reworded with this record.

## PANIC and the internal generators: what was measured, and a policy for the owner

**Measured** (in process, the source of `46a5101`; the evidence file): with LOCAL patched into the resonator's IN, both the editor's PANIC and CC 120 revoke RECEIVE and reset the engine, but **the output does not fall silent.** LOCAL excites the resonator again at once:
- 47,592 of 48,000 samples are non-zero in the following second;
- the first comes 0.50 ms after the origin;
- the peak is −19.3 dBFS.

**Not a confirmed defect, but an open question of scope:**
- PANIC's requirements were registered when the plug-in could only play the default patch (radio into IN) ([PANIC-FIX.md](PANIC-FIX.md)).
- **R3** (exact silence within 25 ms) does not hold in this patch.
- **R4** allows sound again after "another legitimate excitation". It does not say whether a patched generator that keeps running is one.
- **The default patch is not affected.**
- **The standalone's PANIC** silences only the resonators by design. With LOCAL patched, it is expected to behave the same way. This is not measured here.

**Decided (owner, 2026-12-03):** G1 to G4 are approved, with refinements:
- PANIC is the emergency silence control for the whole instrument.
- Silence persists until a deliberate gesture, and that gesture is source-specific.
- LOCAL gets one minimal reactivation, and may restart from its initial state.
- LOOP's PANIC is not CLEAR.

The requirements and their tests are registered first, in [PANIC-INSTRUMENT.md](PANIC-INSTRUMENT.md). They are qualified before the next playable candidate. The proposal as it was put to the owner:

| | Proposal | Alternative |
|---|---|---|
| G1 | PANIC silences **every internal generator** as well: LOCAL today, and later any LOOP playback, FIELD NOISE, a mixer's normalled source. It does so in the same block as the reset, so R3 holds in every patch | PANIC resets the engine only. Internal generators are excitations that R4 allows (today's behaviour) |
| G2 | They stay silent until an **explicit gesture**: RECEIVE on, a MIDI note, or a cable change at that generator | They resume after a fixed delay (rejected: R4 asks for silence until an explicit act) |
| G3 | When re-armed, a generator restarts from its initial state, so it is deterministic | It continues where it was |
| G4 | The tests are registered first and fail on `46a5101`: LOCAL patched with the editor's PANIC and CC 120, then the re-arm gesture. The plug-ins and the standalone are reconciled in P2's parity | — |

**Timing (decided):** the next PANIC change, before the next playable candidate. It was not a condition of the development integration, because the default patch is correct.

## The owner's musical feedback (2026-12-03)

- **Negative modulation depth:** welcome.
- **Independent instances:** each instance plays and is set on its own (U9); welcome.
- **LOCAL:** enjoyable and musically useful, so it is kept as a source (above).

## What remains open for this candidate

| Item | Proposed disposition |
|---|---|
| Logic P1 | Pending until the owner confirms it explicitly |
| Logic P2 | Not tested by hand; the automated evidence stands. A manual pass waits for a controller |
| Live P2 | Unverified until the CC 120 route is established |
| Live identity | Confirmed for the focused interface test; not carried back to the earlier PANIC session |
| Logic P7 | Open release-qualification issue: C1 first, C2–C4 only if needed |
| RECEIVE in Logic | An observation that needs the owner's clarification. Host automation of RECEIVE stays prohibited |
| MODEL in Live | The P2 investigation (VST3 discrete metadata); IDs and state preserved |
| PANIC with internal generators | Decided (G1–G4 with refinements); [registered](PANIC-INSTRUMENT.md) and qualified before the next playable candidate |
| LOCAL's wording and fixture | With the next code change; the fixture is separated before LOCAL's algorithm changes |

None of these blocked the development integration (owner, 2026-12-03).

## Corrections after the owner's review (2026-12-03)

The original statements are kept here, so the correction stays visible.

| | This record first said | What was established |
|---|---|---|
| 1 | "Live could only have loaded `46a5101`" | The installation facts were consistent with it but did not establish it. The owner then confirmed the identity for the focused interface test only |
| 2 | "Command-period cancelled the bounce cleanly" | The owner stopped the bounce and no file was written. How cleanly Logic cancelled is not known |
| 3 | "Controls in the same session" | Whether P3–P6 and the bounce were in one session is not established |
| 4 | Live P1 and P3–P6 "Passed" | Live P1 and P3–P5 are the owner's reports, from an earlier session whose build identity is not established. Live P6 passed (confirmed by the owner) |

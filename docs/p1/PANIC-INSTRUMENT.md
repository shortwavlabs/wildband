# WILDBAND — PANIC for the whole instrument: requirements and regression (registered before the change)

**Status:** registered 2026-12-03, before any code. It builds on [PANIC-FIX.md](PANIC-FIX.md): R1 to R7 stand unchanged, and this adds IR1 to IR8.
- **Implemented the same day,** tests first:
  - tests `89e51a7`, change `8d91658`, on `p1/panic-instrument`;
  - every PI case passes in process and hosted;
  - the focused regression is in [the evidence](evidence/panic-instrument.txt);
  - not installed, not qualified by the owner in a host.
- **The negative control on `46a5101`'s PANIC is as registered.**
  - PI-03 also failed there. That was observed, not registered.
- **The owner's review (2026-12-04):** development integration authorized after the outstanding checks, all run on `00c3999` ([evidence](evidence/panic-instrument.txt)):
  - the editor check in a real window, 18 of 18, with a new case: PANIC by mouse holds LOCAL, LOCAL by mouse restarts it;
  - a standalone smoke test by hand (PANIC, LOCAL's button, the radio's independent restart), muted, with its limits recorded;
  - the full regression, every step passing. `auval` was not run: it needs an installation, which is not authorized.
- **The owner's decision:** G1 to G4 of [the qualification record](PLUGIN-UI-OWNER-QUALIFICATION.md) approved, with refinements (2026-12-03).
- **Timing:** qualified before the next playable candidate, and before ROOM adds any parameter.
- **Scope:** a focused correction, not a research campaign.

## Why: the counterexample on `46a5101`

Measured in process on the source of `46a5101`, which is `main`'s source since the integration ([evidence](evidence/owner-qualification-46a5101.txt)):
- **The patch:** LOCAL patched into the resonator's IN, the default place, FEEDBACK 0.55.
- **What happens:** the editor's PANIC and CC 120 both revoke RECEIVE and reset the engine, but LOCAL excites the resonator again at once.
- **In the second after the origin:**
  - 47,592 of 48,000 samples are non-zero;
  - the first comes 0.50 ms after the origin;
  - the peak is −19.3 dBFS.
- **The cause:** R3's exact silence was registered when the plug-ins could play only the default patch. Since #43, LOCAL can be patched, and PANIC never stops it.

## The owner's contract (2026-12-03)

- PANIC is the emergency silence control for **the entire instrument**: external sources, internal generators, resonators, effect tails, feedback paths and LOOP playback.
- **Silence persists** until an appropriate, deliberate reactivation gesture.
- **Reactivation is source-specific:**
  - RECEIVE must not restart unrelated internal generators.
  - Ordinary incoming MIDI, automation, state restoration and transport activity re-arm nothing.
- **LOCAL** gets one minimal, unambiguous reactivation, and may restart from its initial state.
- **LOOP (future):** stopping playback is not erasing what was captured. PANIC is not CLEAR.
- **Preserved:**
  - the patch topology, the parameter settings and the MIDI mappings;
  - RECEIVE's authorization contract and the real-time safety contract.

## Requirements

| | Requirement |
|---|---|
| IR1 | **Everything that sounds stops.** PANIC silences, at the latest in the first block that begins after it:<br>• the radio (R1, R2), LOCAL, and the microphone's control signals (the standalone's ROOM);<br>• the resonator, DISSOLVE's tails, the feedback paths and the tuner static (the engine's reset).<br>R3, exact silence within 25 ms, holds **in every patch**. Future sources and stores join the list when they are built: LOOP's playback, FIELD NOISE, the mixer's normalled sources, ROOM's delay and reverb tails, GLUE's state |
| IR2 | **Silence persists** until a deliberate gesture for a source. Each gesture reactivates **its own source only**:<br>• RECEIVE: the radio, in the plug-ins and (since 2026-12-04, IR7) in the standalone;<br>• LOCAL's gesture: LOCAL (IR4);<br>• ROOM: the microphone (standalone).<br>None of them restarts another |
| IR3 | **What does not reactivate:**<br>• incoming MIDI other than a learnt gesture: notes, controllers, CC 120 itself;<br>• host automation of any parameter;<br>• a state restore, whatever patch it carries;<br>• the host's prepare, release and reset, and transport;<br>• opening or closing the editor;<br>• a patch edit |
| IR4 | **LOCAL's gesture:** one button, **LOCAL**, in the shared prototype interface (the standalone, the AU and the VST3).<br>• It is enabled only while PANIC holds LOCAL.<br>• Pressing it restarts LOCAL from its initial generator state: the same samples a new instance's LOCAL plays.<br>• It reaches nothing else |
| IR5 | **PANIC changes no setting:** the patch (cables and depths), every parameter, MODEL, the three choices, the MIDI maps and RECEIVE's mapping are as they were |
| IR6 | **RECEIVE's contract and R6 are unchanged:**<br>• RECEIVE is revoked as in R1 and needs its own gesture;<br>• no allocation, lock or wait on the audio thread |
| IR7 | **The standalone follows the same contract** (the PANIC button and, new there, CC 120):<br>• the radio is stopped and held;<br>• LOCAL is held as in IR4;<br>• ROOM's control signals go neutral and ROOM turns off.<br>~~The radio returns only with a station gesture: a station on the dial, PREVIOUS, NEXT, or a new address, by hand or by their learnt MIDI actions. Moving TUNE while held plays nothing; the station under TUNE is heard after the next station gesture.~~ **Superseded by the owner on 2026-12-04** ([STANDALONE-RECEIVE.md](STANDALONE-RECEIVE.md), SR-07): "PANIC revokes RECEIVE authorization. A subsequent station-selection gesture must not implicitly restore it. This supersedes the previous standalone-specific reactivation rule." The radio returns only with RECEIVE, as in the plug-ins. CC 120 can no longer be learnt as a knob's controller in the standalone, as in the plug-ins |
| IR8 | **LOOP, when it exists:** PANIC stops its playback and keeps what it captured. Registered now; tested with LOOP |

**The standalone's earlier behaviour is superseded, not weakened.** By design, its PANIC used to silence the resonators only (PX-10). The owner's contract replaces that design, so PX-10's expectation is retired and its case becomes PI-07.

## Tests (registered before the change)

Every case runs at 48 kHz with a 64-sample block, against the local test stations. The plug-in cases use the real processor, called back in real time (`wildband_panic_check`); the hosted cases use the bundles as built (`wildband_plugin_check`).

| | Case | Passes when |
|---|---|---|
| PI-01 | **LOCAL patched into IN:**<br>• 3 models × FEEDBACK 0.55 and 1.0 × the default place;<br>• PANIC by the editor and by CC 120 | R3 for 1 s from the origin |
| PI-02 | **LOCAL into IN and the radio playing:**<br>• LOCAL into IN, RECEIVE on, the radio's HITS into STRIKE;<br>• both PANIC paths | R3 for 1 s; RECEIVE off |
| PI-03 | **Nothing re-arms.** After PANIC with LOCAL patched, for 5 s:<br>• notes and controllers on channel 1;<br>• automation of all eleven parameters;<br>• a state restore (the same state, and one with the default patch);<br>• the host's release, prepare and reset;<br>• a patch edit (a cable into PITCH) | Every sample 0.0 throughout (each event's own block included). The patch, the parameters and the MIDI map are unchanged (IR5) |
| PI-04 | **RECEIVE re-arms only the radio:** RECEIVE pressed after PANIC, LOCAL patched into IN, the radio patched nowhere | Exact silence for 3 s after the press. The radio connects (R5), and LOCAL stays held |
| PI-05 | **LOCAL's gesture:** LOCAL pressed after PANIC | Sound within 50 ms, and LOCAL's first second equals a newly prepared LOCAL's, sample for sample (IR4). RECEIVE stays off, and no connection is made |
| PI-06 | **Hosted, the AU and VST3 as built:**<br>• a state with LOCAL patched into IN, 3 models;<br>• CC 120 | R3 for 1 s, then 3 s of exact silence |
| PI-07 | **The standalone path** (the bare instrument and the standalone's PANIC function, as its button and CC 120 reach them):<br>• the radio playing, LOCAL into IN | R3 for 1 s; the receiver idle and held; ROOM's control signals neutral. ~~Sound again after a station gesture, and not after a TUNE move~~ Amended 2026-12-04 to SR-07 ([STANDALONE-RECEIVE.md](STANDALONE-RECEIVE.md)): RECEIVE off; silent with no connection after a TUNE move and a station gesture; sound again after RECEIVE |
| PI-08 | **R6:** heap allocations on the audio thread inside processBlock, counted over the whole run | 0 (the counter's positive control: 1) |

**The negative control** is run before the change:
- PI-01, PI-02 (LOCAL's part), PI-06 and PI-07 must fail on the source of `46a5101`.
- PI-06 must also fail on the sealed candidate's own bundles (`auditions/p1r-ui`), with their checksums verified before and after.
- PI-04 and PI-05 have no LOCAL gesture to press on the original. They report that, and fail.

**Not changed:** R1 to R7 and PX-01 to PX-09 stay as registered, and are run again after the change.

**How the tests reach the code** (`tools/PanicCheck.cpp`, `tools/PluginCheck.cpp`):
- **The instrument's new entry points** (`restartLocal`, `localHeld`, `radioHeld`, `panicStandalone`, `tuneStation`) are reached through requires-expressions. The same source therefore builds against `46a5101`, where the original behaviour runs.
- **PI-07 calls what the standalone's button, CC 120 and timer call.** The app itself and ROOM's helper are not driven. ROOM's values keep arriving throughout, so the hold is tested while the helper is still sending.
- **PI-06 places the patch inside the hosted state:** the VST3's `IComponent`, or the AU's `jucePluginState`.

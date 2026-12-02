# WILDBAND — The ROOM section: direction, terminology, investigation

**Status:** owner's direction, 2026-11-30, reviewed and approved the same day, with proposals marked as such. Nothing here is implemented, ported, heard or qualified, and it
starts after P1-R: the P1-R sequence R1–R8 ([PR #28](https://github.com/shortwavlabs/wildband/pull/28)) is unchanged. No milestone or date moves.

## Direction (owner)

Filter, delay and reverb are **essential** WILDBAND functionality, not optional conventional effects. Together they are **ROOM**, the
atmospheric audio-processing section. Wyrd's **time/filter** processor and **ambient reverb** are investigated first as its implementation,
subject to DSP qualification and musical audition. Wyrd-inspired **activation/excitation** and **TOUCH** remain additional, desirable
performance features, subject to schedule and musical usefulness.

This replaces two earlier statements: that only one "space" should survive, and that reverb merely overlaps Dissolve
([voice research](p0/VOICE-RESEARCH.md)). DISSOLVE stays its own section: it fragments the voice; ROOM places it.

## Terminology (decided by the owner, 2026-11-30)

Today ROOM is the name of the microphone-derived modulation source. Two things cannot share it.

| Name | Meaning | Where |
|---|---|---|
| **ROOM** | The audio section: filter, delay, reverb | After the voice, before the output |
| **EARSHOT** | The microphone-derived environmental modulation source: LEVEL, HITS, BRIGHTNESS. Control signals only, never audio | WORLD |
| **FIELD**, **MOTION** | The iPhone's magnetometer (modulation, and the synthesized FIELD NOISE) and its movement | WORLD |
| **ATMOSPHERE** | Weather, as modulation. Unchanged | WORLD |
| **DRIFT** | Internally generated random modulation, beside the genuine inputs | Internal |
| SPACE | Retired: the section it stood for is ROOM | — |

EARSHOT names the microphone in use and shows the permission status explicitly. In P0 documents, in the status and evidence records and in the
running build, ROOM still means the microphone source; those records are not rewritten.

**What does not change with the label.** The port IDs `room.level_out`, `room.activity_out` and `room.brightness_out`, the saved patches and depths that name
them, the settings keys, and the "WILDBAND Room" helper with its bundle ID, on which macOS's microphone permission rests. So the ROOM section's own ports and
parameters take another prefix (proposed: `space.`), and no ID beginning with `room.` is ever given to it. The visible label changes no later than the first build
in which the ROOM section can be heard, as one of the few interface changes evaluation needs. The README keeps describing the build as it is until then.

## Investigation (proposed, after P1-R's R8)

| Step | Question | Evidence before the next |
|---|---|---|
| M1 | Can Wyrd's `TimeFilterExperiment` and `WyrdAmbientReverb` be used, separately from the rest of Wyrd? | Source and rights read: GPL-3.0-or-later, authorship confirmed, plain C++ (the time/filter was compiled in place; the reverb has only been read). Whether either needs the Vult runtime is checked, not assumed |
| M2 | Does each qualify alone? | Exact silence after silence and after PANIC (the time/filter adds noise by design: its idle floor, measured on 2026-12-01, is −69 to −89 dBFS depending on its decay and absorb); memory sized for the actual rate (4.5 MB as written); its loop-gain term (up to 1.13) bounded; 44.1 to 192 kHz; host-block independence; no allocation, lock or denormal slowdown; finite under hostile input; cost. And RP-21 of P1-R: what Rings' sound above 20 kHz becomes below it through filter, delay and reverb, against a band-limited reference (accepted and frozen by the review, 2026-11-30: at most −90 dB at default drive and −80 dB at maximum reachable drive, in the connected path as well as alone; definitions in the R6 pull request). **Method amended 2026-12-01 (final P1-R review):** half a second of silence before every signal, onsets and sustained feedback measured apart, thresholds unchanged (`docs/p1/RP-21-INVESTIGATION.md`). ROOM's onsets and its own feedback settled and at its longest decay are part of it. **Taken over from P1-R:** a loop's build-up is measured as its own window, beside the settled loop and the decay (on P1-R a loop above unity gain until saturation multiplied conversion's alias residue into a genuine failure: not an artefact); the onset is measured where the output begins (registered on P1-R, its controls OC2 and OC4 still open). Source audit and contract: their own draft pull request, stacked on this one |
| M3 | Does it sound like WILDBAND? | Owner listening, live, with Rings and DISSOLVE, at matched levels: which filter, delay and reverb, in which order, on how few controls, and what WORLD, MIDI and cables may move |
| M4 | Integration | Contract first (parameters, ports, ranges, defaults, saved state, latency 0, PANIC and reset of every tail), then the code, behind the usual gates |

**If Wyrd's processors do not qualify**, ROOM is still essential. The engine already contains an ordinary resonant filter and a feedback delay (the REFERENCE chain); a small original
reverb would be the only new part.

Open for M3, not assumed: whether the filter is the delay's own or a separate one before it; whether ROOM is one serial path; where a cable may enter; whether activation/excitation
(Wyrd's Strength and Agitation) belongs to ROOM's input, to Rings' exciter, or nowhere.

## Schedule, stated rather than solved

Rough estimate: M1 half a day, M2 two to three days, M3 a listening session, M4 two to three days. ROOM becomes essential inside P1 (Dec 17), where P1-R's remaining steps and DISSOLVE already are; no date moves,
and nothing else essential is reduced. If P1-R ends by about Dec 10, M1–M3 fit before Dec 17 and M4 runs into P2's week. If not, M4 competes with patching. Protected and unchanged: LOOP, the second receiver, the worldwide
catalog, semi-modular routing.

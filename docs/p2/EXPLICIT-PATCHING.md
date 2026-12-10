# WILDBAND: every connection a cable

Option 2 revised after the owner's clarification of 2026-12-07 (A49). Approved by the owner on 2026-12-07 with the refinements of §9 (A50), which take precedence over §1 to §8 where they differ.

## 0. The clarification

The owner's words:

> "Think of WILDBAND as a preconfigured Eurorack system with a curated collection of modules already installed."
>
> "There should be no underlying normalled wiring between modules."
>
> - "All inter-module audio, CV and trigger connections must be represented by explicit, visible and removable patch cables."
> - "Removing a cable disconnects the signal. It must never restore an implicit connection."
> - "Eliminate the distinction between normalled voice participation and independent patching."
> - "Preserve legitimate internal module DSP, gain staging, dry/wet mixing and latency handling."
> - "Master output protection and instrument-wide PANIC remain mandatory architectural guarantees."
>
> "Do not introduce a new system of normals to replace the existing hardcoded paths. Preserve the existing routing engine where practical, and identify any VOICE functionality that should become explicit utility or mixing nodes."

### What it changes

- **[ARCHITECTURE-AUDIT.md](ARCHITECTURE-AUDIT.md) §5's factory-patch sketch is withdrawn.** It proposed VOICE sends and returns joined by normals.
- **[ROUTING.md](ROUTING.md) §15.3 (A48) is revised accordingly.**
- **D6's EMPTY PATCH**, which kept MIX OUT → MASTER IN as a normal, becomes the three configurations of §4.
- **What is removed:**
  - the nine normals;
  - the places, LOOP's, KORUPT's, DISSOLVE's (both) and ROOM's;
  - the IN VOICE switches;
  - S3's normal gestures.
- **DISSOLVE's place selector** is removed, or becomes an explicit switching node (Q2).
- **What stays:** the routing engine (the graph, the plan, its order and LOOP's late edges), RD7's summing at an input, RD10's cable fades, the master's ceiling, and PANIC.
- **Stage 1 is unaffected** ([ROUTING.md](ROUTING.md) §15.2, RT-25 to RT-27). Each of its three changes holds whether or not there are normals.

## 1. VOICE, function by function

*(What follows is the design, from before Stage 2. VOICE as it is built since is in [VOICE.md](VOICE.md).)*

VOICE today is the excitation's path from VOICE IN to VOICE OUT, built in seven plan steps (`Engine.h`). Each of its functions is assigned to one of three things:
- **a cable;**
- **a module's own DSP**, kept as the owner allows: bypass, dry/wet, gain staging and latency;
- **an explicit utility node.**

**"Expected exact"** means the same samples as today in the reconstructed patch (§4).
- **Measured** for rows 1, 2, 3, 4, 6 and 9 (ROOM off) by the forms grid of §10 (A51), D7's first step. The others are inferred from the arithmetic as written.

| # | VOICE today | Becomes | Expected exact? |
|---|---|---|---|
| 1 | **VOICE IN:** its cables summed, each faded by RD10 | Gone. Every destination sums its own cables (RD7). | Yes: the radio passes at weight 1 |
| 2 | **LOOP's place:** the excitation plus playback × LEVEL | A cable, LOOP OUT into the next input, summed there (RD7) | **No, by rounding.** The voice fuses the multiply and the add; across a port it cannot. Measured in development: about 20 % of samples differ in the last bit. Quantified as D7 asks (§6). |
| 3 | **KORUPT's place:** the voice crosses from KORUPT's input to its output by the switch and IN VOICE | KORUPT's own true bypass (D3). Its MIXED output is `in + e · (y − in)`, `e` its 20 ms switch, which is the voice's own form. IN VOICE is a cable. | **Yes (measured),** at KORUPT's voice gain (Q5), and only if MIXED keeps this form at `e` = 1 (§10) |
| 4 | **DISSOLVE before, and half:** the resonator hears `x + b · (grains − x)` | DISSOLVE's output, `in + m · (grains − in)`; "before" is m = 1, "half" m = 0.5 (Q2) | **Yes (measured)** |
| 5 | **DISSOLVE after, and half:** a second, hidden DISSOLVE on the resonator's output, sharing the panel | **DISSOLVE B**, an explicit second instance with its own sockets. Its fixed settings are kept as its own DSP (drive 1, the saturating knee); its controls are shared with DISSOLVE A or its own (Q3). | Yes |
| 6 | **DISSOLVE instead:** the grains replace the wet, aligned with the resonator's latency | A cable, DISSOLVE OUT into VOICE WET's ENGINE input; aligned there, before ROOM, by the alignment rule (#9) | **No, by rounding.** The voice uses the grains `g` themselves; DISSOLVE's output in row 4's form gives `in + 1 · (g − in)`. One output form cannot give both. **Measured: 8.1 % of samples, 1 ULP (§10).** |
| 7 | **The trims** (×1, 1.39, 1.16, 1.43, 1.58), chosen by DISSOLVE's place | If the selector goes (Q2), nothing is left to choose them. Proposed: a LEVEL on VOICE WET, which each factory patch sets (Q6). | Yes |
| 8 | **REFERENCE** and **MODE** (ENGINE, DRY, REFERENCE) | REFERENCE becomes a module (IN, OUT).<br>MODE crosses VOICE WET's ENGINE and REFERENCE inputs, and sets VOICE BLEND's dry. It is one panel control acting on two nodes (Q8), and stays a UI setting, as now. | Yes |
| 9 | **The wet and MIX:** the wet chosen (ENGINE or REFERENCE) and trimmed, then blended with the dry, the dry and the controls waiting for the resonator's latency | **Two utility nodes,** as the engine's VoiceWet and VoiceOut steps already are:<br>• **VOICE WET:** inputs ENGINE and REFERENCE, one output; MODE and LEVEL.<br>• **VOICE BLEND:** inputs DRY and WET, one output; MIX and MODE's dry.<br>One node with a send and a return cannot work: the graph refuses a cable from a node into itself, and refuses a return through ROOM as a cycle.<br>**The alignment comes from the graph,** by the rule the mixer already uses (RD9), extended (ROUTING.md RT-38): RINGS, VOICE WET and VOICE BLEND align. An input of VOICE WET, VOICE BLEND or a mixer channel waits `late` samples if none of its cables comes from a step at or after one of them. So the waits stay where `voiceWait` puts them today: REFERENCE, DISSOLVE instead and the dry wait before ROOM hears the wet. VOICE WET's output counts as aligned, so nothing waits twice. The controls of VOICE WET, VOICE BLEND and DISSOLVE B wait, as now. | **Yes (measured)** |
| 10 | **ROOM's place:** the voice crosses from its wet to REVERB OUT | Cables: VOICE WET → FILTER → DELAY → REVERB → VOICE BLEND's WET. A patch without ROOM cables VOICE WET → VOICE BLEND. ROOM's switch becomes its true bypass (D3). FILTER → DELAY → REVERB become cables (Q4). | **No, by rounding, with ROOM on:** VOICE BLEND hears REVERB OUT itself, where the voice computes `v + 1 · (r − v)`. The 20 ms switch then fades in ROOM rather than in VOICE (Q4). |
| 11 | **VOICE OUT → MIXER IN 1** and **MIX OUT → MASTER IN**, both normals | Cables | Yes |
| 12 | **LEVEL**, aligned with the voice | MASTER's (D4). The timing contract stays until the owner decides on the evidence D4 asks for. | Yes, unchanged |
| 13 | **The shared panel:** PITCH, SHAPE, DRIFT, FEEDBACK, TONE and COUPLE drive the resonator, both DISSOLVEs' damping and REFERENCE | Control coupling, not a signal: kept and declared as the panel's (Q8). The resonator's CV inputs are cables already (the default patch's seven). | Yes |
| 14 | **What runs:** a module runs where the voice or a cable hears it | Where a cable hears it. DSP lifecycle follows the graph (D3). | Yes (KR-01, LI-01) |

**The instrument's modules afterwards:**
- the sources: RADIO, LOCAL and MIC;
- the processors: LOOP, KORUPT, DISSOLVE A, DISSOLVE B, the RESONATOR, REFERENCE, and ROOM's FILTER, DELAY and REVERB;
- **VOICE WET** and **VOICE BLEND** (new: what remains of VOICE);
- MIXER and MASTER.

The new ports are DISSOLVE B's IN and OUT, REFERENCE's IN and OUT, VOICE WET's ENGINE, REFERENCE and OUT, and VOICE BLEND's WET. VOICE's two IDs, `resonator.audio_in` and `resonator.audio_out`, become VOICE BLEND's DRY and OUT. Every existing ID is kept.

## 2. What the engine keeps, and what it loses

- **Kept:**
  - the graph's rules (§4 of ROUTING.md), the cable limit of 64, fan-in, LOOP's late edges and feedback refusal;
  - the plan's topological order;
  - RD10's 5 ms cable fades;
  - the mixer's alignment rule;
  - the master's guard, the ceiling and PANIC.
- **Lost:**
  - `normalOf`, `placeEdges` and the voice's fixed edges;
  - the steps VoiceIn, VoiceLoop, VoiceKorupt and VoiceDissolve;
  - the place gates and the `waiting` line's VOICE-specific fields.

  VoiceWet and VoiceOut become VOICE WET's and VOICE BLEND's steps, and REFERENCE and DISSOLVE B get steps of their own.

**The result:** a module reads only its cables, and an uncabled input is silence. RT-25 is then expected to hold because no step shares a buffer. That is expected, not shown, and RT-25 tests it over the new graph.

## 3. Bypass (D3) and switching (D5)

- **Effects** (KORUPT, the DISSOLVEs, ROOM's three, REFERENCE): bypassed, the main output carries the input, faded over 20 ms (D5). Generated-only outputs, such as KORUPT's SQUARE, OSC, SUB and its control outputs, carry nothing when bypassed. That is their stated contract, as A42's S1 already says.
- **Sources** (RADIO, LOCAL, MIC, LOOP) have no effects-style bypass. LOOP's transport is unchanged.
- **IN VOICE's 20 ms fades lose their switch.** Participation is now a cable, faded by RD10 in 5 ms. D5 asks for both to be kept, and the clarification removes IN VOICE, so this is Q7.
- **The editors' switches after step 2c** ([ROUTING.md](ROUTING.md) §16.6, A53):
  - DISSOLVE's place selector is gone. **DISSOLVE A** and **DISSOLVE B** each have an on/bypass switch.
  - **ROOM's switch** turns its three processors on or bypasses them, together.
  - Both **IN VOICE** switches are gone; what they did is a cable.
  - Each switch edits the patch the engine plays, and holds it explicit.
- **A processor heard again (D3; A56, A57):** an unheard processor stops, and restarts from rest when it is heard again.
  - Its cabled audio inputs then fade in over RD10's 5 ms, whether a plan change made it heard (RT-24f, A56) or LOOP's start did (A57). LOOP's own inputs are left to its gestures' fades.
  - Its output is not faded, so there is no DSP change: a resonator rings from rest. After a plan change, RT-24f, restated, holds it to the step of an equivalent cold start ([ROUTING.md](ROUTING.md) §16.10). After LOOP's start, the development check asserts RT-24f's input guard (RINGS IN at most 1.1 × its steady) and reports RINGS' output (at most 2.16 × its steady); it does not compare it with a cold start.

## 4. The three configurations

- **Clear all cables:** no cable at all. MASTER IN hears nothing, so the instrument is silent, exactly. PANIC, the ceiling and RECEIVE's authorization are unchanged. A patch, whichever it is, never grants RECEIVE.
- **New patch:** a minimal set of cables that sounds at once. Provisional until the module inventory is complete, as the owner says: RADIO → RESONATOR IN, RESONATOR OUT → VOICE WET ENGINE, VOICE WET → VOICE BLEND WET, RADIO → VOICE BLEND DRY, VOICE BLEND OUT → MIXER IN 1, MIX OUT → MASTER IN.
- **Factory patches:**
  - **"WILDBAND"**, the reconstruction of the accepted instrument: today's default patch with every normal and place as a cable, and the switches and selector as the patch's settings. About 21 cables (the seven control cables among them), within the 64.
  - The fourteen demo patches, migrated the same way.

  The final factory set is the owner's, later.

## 5. State, parameters and MIDI

- **Host parameters and MIDI targets are unchanged.** None of the removed controls is one: IN VOICE, DISSOLVE's place and MODE are settings.
- **Migration, old to new:** a saved state's cables, normals, IN VOICE switches and DISSOLVE place become the explicit patch they meant. The same function builds the factory "WILDBAND" from the default.
- **Rollback, new to old:** the new patch is saved under a new attribute, which older builds ignore.
  - **Where it is expressible in the old form** (normals, places, switches and cables), the old attribute is written as that equivalent.
  - **Where it is not, the old attribute is the default patch.** An older build, `p2-routing-3` among them, then plays the default instrument and loses that patch's cables.
  - RT-10's text covers `p1-loop` and `46a5101`, not that loss. It is the owner's to accept (Q11).
- **Port indices:** the new outputs must come before the inputs (`registryLaidOut`), which moves existing indices. Saved state stores IDs only. **RT-19b's wording asserts the indices**, so changing it is R3 and the owner's (Q9).

## 6. Qualification

- **RT-01 under D7:** the reconstruction is rendered against the oracle, which is kept with its failures.
  - **Expected:** exact wherever LOOP is not playing, ROOM is off and DISSOLVE is not instead, while every port's signal stays within sanitize's ±4. Rounding-level differences elsewhere (§1 #2, #6 and #10). The forms are measured (§10); the renders decide.
  - **Certain, as for the selector: the source swap.** A5's swap to LOCAL and back crossfades in 30 ms at VOICE IN (A2). In the reconstruction the source enters at more than one input (LOOP IN and KORUPT IN), each a cable on RD10's 5 ms fades (Q7). The swap digest's transient changes with it, and needs the same R3 re-baseline, proposed with the evidence.
  - **Certain, not conditional, if DISSOLVE's selector goes (Q2):** RT-01's moving configuration (`kMoves`) and LI-01's switching cases change their transients. A move of DISSOLVE's place becomes several cable edits on RD10's 5 ms fades, where the selector moved smoothed weights. Those digests then need an R3 re-baseline, proposed with the evidence.
  - **Each difference is quantified:** its peak and its level against the signal, separated from gain, timing, transient and spectral differences, through the resonator and ROOM.
  - **The renders:** level-matched, where musically relevant.
  - **An R3 re-baseline** is proposed only on that evidence.
- **The new tests:**
  - RT-25 over the new graph;
  - Clear all cables silent, the New patch sounding;
  - independent processors and their bypass (D3);
  - master routing;
  - live reconnection (RT-08's criteria, development);
  - feedback through LOOP (RT-07, development);
  - PANIC;
  - migration both ways.
- **RT-07** carries forward only if its lines are byte for byte; otherwise it is qualified again, on a fresh set registered before its run.
- **A47's held-out set** runs once, on the sealed candidate, after this architecture and its development evidence are settled. H1 to H3 are written in terms this plan removes (normals, KORUPT's place, IN VOICE), so they need the owner's re-registration before that run (Q10).
- **RT-13** runs on the new sealed candidate.

## 7. Order of work and schedule

| Step | Work | Estimate |
|---|---|---|
| 2a | The forms grid (§1); then the engine: VOICE WET, VOICE BLEND, REFERENCE, DISSOLVE B and the bypasses; no normals or places; the plan without the voice's edges. Tests first. | 2 to 2.5 days |
| 2b | Migration both ways; Clear, New and "WILDBAND"; the demo patches migrated | 1 day |
| 2c | The patch field: the new modules and sockets; the dashed normals removed; the three configurations as commands | 1 to 1.5 days |
| 2d | D7's quantification, the development evidence, and the documents | 1 to 1.5 days |

- **Total: 5 to 6.5 working days,** against Option 2's 2 to 4. **This is the substantive schedule regression the owner asked to hear of before the refactor expands.** It comes from removing the normals and VOICE itself, rather than moving them into the graph.
- **The unit** is the audit's: working days of implementation, tests and development evidence, excluding owner sessions and auditions.
- **The basis** is a planning estimate, low confidence:
  - the audit's 2 to 4 days for Option 2, whose engine, state and UI work this plan contains;
  - plus the removal of the normals, the places and VOICE's four steps, and the two new utility nodes;
  - plus the migration both ways and the patch field's new modules.
- **Stage 1 is no guide to the pace:** it took about an hour, but it changed about 100 lines and no port.
- **D2's and D4's comparisons** are not in the total. They run on the finished graph and add about half a day.

## 8. Decisions for the owner

The recommended answer comes first in each.

- **Q1, this plan and its schedule** (§7): proceed, or reduce the scope.
- **Q2, DISSOLVE's placement** (D3: "Retain DISSOLVE's musically accepted placement and blending capabilities"):
  - **(a) Cables,** with a wet amount on each DISSOLVE for "half" (recommended). This is consistent with every other module and keeps "before" exact. It costs one control for moving DISSOLVE, and RT-01's and LI-01's switching digests (§6).
  - **(b) An explicit switching node** (a curated sequential switch) placed by the old selector, with its smoothed weights. It keeps the one-control move and probably those digests, but adds a routing node of a kind nothing else uses.
- **Q3, DISSOLVE B's controls:** shared with DISSOLVE A's panel, as today (recommended: the accepted sound), or its own.
- **Q4, ROOM:** FILTER → DELAY → REVERB as cables, each with its own bypass (recommended; this supersedes A45's "retain their internal normals"). The alternative is ROOM bypassed as one module.
- **Q5, KORUPT's one output gain until D2's audition:**
  - **The voice's staging (recommended):** the accepted sound is kept, and A31's −18 dB trim then comes from a mixer LEVEL.
  - **A31's trim:** this changes the accepted voice, which D2 forbids without an audition.
- **Q6, the trims:** a LEVEL on VOICE WET, set by each factory patch (recommended).
- **Q7, D5:** a module's participation is a cable, faded by RD10's 5 ms; bypass keeps 20 ms (recommended).
- **Q8, the shared panel:** kept, as declared control coupling (recommended).
- **Q9, RT-19b:** "every ID kept and never renamed; indices are internal" (R3).
- **Q10, A47:** H1 to H3 re-registered in this graph's terms before the candidate, H4 to H7 kept.
- **Q11, rollback:** a patch the old format cannot express opens in older builds as the default patch, its cables lost (§5). Accept (recommended), or keep every new patch expressible in the old format, which would bring the normals back.

## 9. The owner's decisions (2026-12-07, A50)

The owner's words: "Stage 1 accepted. Proceed with the revised Stage 2 architecture and approve the proposed 5–6.5 working-day estimate, subject to the following clarifications." Q1 to Q10 are approved as recommended. Q11 is revised.

### 9.1 Architecture

- "Every inter-module signal path must be represented by an explicit patch cable. No normals, hidden voice paths or fallback routing."
- "Preserve the existing routing engine wherever practical. Do not expand this into a general-purpose framework rewrite."
- **DISSOLVE A and B keep independently maintained DSP state.**
- **The shared panel controls are intentional macro mappings,** not module-to-module dependencies. Each mapping is listed in §9.5.

### 9.2 The New patch, and loading

- **The provisional New patch's source is LOCAL.** A RADIO-based starter cannot sound before RECEIVE is authorized: LOCAL → RESONATOR IN, RESONATOR OUT → VOICE WET ENGINE, VOICE WET → VOICE BLEND WET, LOCAL → VOICE BLEND DRY, VOICE BLEND OUT → MIXER IN 1, MIX OUT → MASTER IN.
- The final starter and factory patches are decided during musical qualification.
- **Clear all cables produces exact silence at the master.**
- **Loading any patch never authorizes the network or the microphone.** RECEIVE and MIC keep their own gestures.

### 9.3 Rollback (Q11, revised)

- An incompatible custom patch is never silently replaced by the default instrument in an older build.
- **To be investigated:** whether the legacy format can represent a disconnected, silent fallback.
- **The original new-format patch is preserved,** and the limitations of opening or re-saving it in an older build are documented.
- **Normals are not reintroduced** for reverse compatibility.

#### What step 2b found (A51; evidence: [A51-RT41-rollback.txt](evidence/A51-RT41-rollback.txt), [A51-2b-GREEN.txt](evidence/A51-2b-GREEN.txt))

**The state keeps both forms.**
- The `patch` attribute keeps the older form, which older builds read.
- A new `explicitPatch` attribute keeps the explicit patch exactly: its cables with their depths, the nine settings, and a fingerprint of the older form written beside it.
- A patch that the older form can express exactly ("WILDBAND", the demo patches and their switches) is written as itself and restored as itself.
- Any other patch is written in its older form as the silent fallback:
  - no cable;
  - every input that had a normal is disconnected;
  - DISSOLVE nowhere;
  - ROOM off, and KORUPT's and LOOP's IN VOICE off.

**Restoring:**
- The explicit patch is restored when its attribute reads and the older form beside it is unchanged.
- Otherwise the older form is restored, as an older build left it, so an edit made there is not lost. Nothing is guessed.
- **Added by A52 (RT-42, [ROUTING.md](ROUTING.md) §16.5):**
  - "Unchanged" ignores the cables' order. The fingerprint sorts the cables before hashing, so a build that writes the same cables in another order does not count as an edit. This changed `beside` for development states saved between `495262d` and the fix, which restore once as their older form.
  - A state with `explicitPatch` and no `patch` attribute has no older form that an older build could have edited. It restores its explicit patch, or Clear if the attribute does not read. It never restores the default instrument that the shells start from. Before the fix it did.

**The silent fallback is possible, in the builds that keep a patch.**
- Of the 16 builds tested under `auditions/`, nine keep a patch: p1-korupt, p1-korupt-2, p1-loop, p1-room, p1-room-2, p1r-ui, p2-routing, p2-routing-2 and p2-routing-3.
- In these nine:
  - Clear, New and a patch off every grid play exact zeros;
  - "WILDBAND" and DP-8 play themselves.

**Seven builds keep no patch:** p1-lab, p1r-candidate, p1r-panic, p1r-r8, w3-final, w3-integrated and rollback-2026-11-30-pre-w3.
- They play their own instrument whatever the state says.
- A newer state cannot change that without changing those builds, which stay sealed.
- This is reported to the owner as a limit of the rule above.

**Re-saving in an older build:**
- No tested build keeps an attribute it does not know, so re-saving drops `explicitPatch`.
- Back in a newer build, "WILDBAND" returns exactly.
- DP-8 returns exactly from p2-routing-3 only. The others drop the P2 cables they do not know.
- An explicit patch (Clear, New, anything off the grid) does not return as itself, and not as its silent form either. The custom patch is lost.
  - **Correction:** 495262d said it "returns as its silent form". The rollback's own output shows otherwise ([A51-RT41-rollback-2.txt](evidence/A51-RT41-rollback-2.txt)).
  - Each older build drops the `off|` entries it cannot read: all of them before A42, and those naming inputs it does not know in p2-routing-3.
  - This build reads a missing `off|` entry as a connected normal (A42's reading of older states). The patch therefore returns as the cables those normals migrate to.
  - What returns is the voice's chain from KORUPT or LOOP to MASTER IN: 14 cables from the P1 builds, 13 from p2-routing and p2-routing-2, and 5 from p2-routing-3. No cable from a source reaches the chain.
  - Rendered here for 3 s at 48 kHz, with the test input in the radio's place, each plays exact zeros. In the same instance, "WILDBAND" plays with a peak of 0.195.
  - Silence was measured only there: not with LOOP, KORUPT or the resonator played, and not in the standalone.
  - **Measured further at the RT-41 checkpoint (A54; [A54-hosted.txt](evidence/A54-hosted.txt)):**
    - In the nine builds, and here from their re-saves, the silent form plays exact zeros from a fresh start with LOOP's CAPTURE pressed, KORUPT on, or a note every 0.5 s. Each stimulus was shown live in each build.
    - **It is not silent after sound** in the eight builds before A42. When it is set while "WILDBAND" plays, the processors' tails play on: peak 0.13, decaying to about −131 dBFS 8 s later, not exactly zero within the 8 s measured. In the five with KORUPT (three with LOOP), set while KORUPT plays after LOOP's CAPTURE, with KORUPT off or on in the silent form, they decay the same way, to −106 dBFS or below at 9–10 s, with nothing sustained. Only p2-routing-3 fades to exact zeros, in 10.3 ms.
    - No datum those builds read could prevent this without breaking current-to-current restoration or carrying the microphone ([ROUTING.md](ROUTING.md) §16.7, Results). It is a documented limitation.

**The owner's decision (2026-12-08, A52; [ROUTING.md](ROUTING.md) §16.5):**
- These limitations are accepted. Older sealed development builds cannot be fully backward compatible with the explicit architecture, and no sealed build is modified.
- **Keep your original current-format project** before opening it and re-saving it in an older development build. The re-save cannot carry the explicit patch back.
- **Three outcomes are kept apart:**
  - **an empty patch:** Clear, no cable;
  - **a reconstructed patch:** cables nobody made, from a re-save in an older build, read back here;
  - **a patch that rendered silence:** silent under the conditions measured, and no others.
- A bounded investigation of a more reliable silent fallback runs at the RT-41 checkpoint (§16.5's cap and stopping condition). It may not add a heuristic that could misread a legitimate historical state.

**Known limits:**
- The fingerprint ignores `off|` entries. A build that kept `explicitPatch` and only reconnected a normal would therefore not be detected, and the explicit patch would be restored over that change. This is hypothetical for the tested builds, none of which keeps the attribute. The engine's test of this case simulates such a build. *(Corrected by A54, [ROUTING.md](ROUTING.md) §16.7: the sealed standalones keep `explicitPatch`, so with p2-routing-3's standalone, the one that knows `off|`, this case is reachable. Reported to the owner.)*
  - **The owner's decision (2026-12-08, A56; [ROUTING.md](ROUTING.md) §16.9):** accepted as a documented limitation. `off|` entries stay out of the fingerprint, so that the explicit patch survives when an older standalone merely re-saves. No heuristic is added, no sealed build is changed, and no further work goes into it.
  - **In the standalone:** the sealed standalones share this build's settings file (profile `integration`) and keep keys they do not know, `explicitPatch` among them. In p2-routing-3's standalone, the one sealed build that writes `off|`, an edit that only reconnects or disconnects a normal changes nothing but `off|` entries. When this build reopens the file, it restores the explicit patch, and that edit is ignored. Any other edit there (a cable, a depth, one of the four switches) changes the fingerprint, and that build's older form is restored, as RT-42 (b) requires.
  - **In the plug-in:** no sealed plug-in keeps `explicitPatch`. A state re-saved by an older plug-in has only its older form, which this build restores as it is, its normal edits included. The explicit patch is lost there (above), but no edit is ignored.
  - **Keep your original current-format project** before opening and re-saving it in an older development build, as above.
- **Q11's bounded investigation is complete (A56).** The owner accepted it as evidence of the limitations measured above, not as a guarantee that any fallback is silent.
- ~~Until step 2c, the patch bay shows an explicit patch as its silent form.~~ Resolved by step 2c (A53): the field draws the patch played.
- The `--snapshot` test aid's depth edits are no longer saved.

### 9.4 Qualification

- **The RT-01 oracle and the historical evidence are preserved.**
- **Numerical differences are quantified apart from meaningful changes** in sound, gain, latency and switching behavior.
- **Evidence is submitted before any R3 re-baseline.** A47's affected held-out cases are re-registered before they are consumed.
- **Explicit tests for:** independent module routing, multiple inputs, fan-out, bypass, feedback, state migration, PANIC and disconnected inputs.
- **Every sealed candidate is unchanged.**

### 9.5 The panel's macro mappings (registered here; built in Stage 2)

These are controls, not signals. A panel knob sets parameters of several modules at once, as the instrument always has. No module reads another module's state.

| Panel control | Sets | Note |
|---|---|---|
| PITCH, SHAPE, DRIFT, FEEDBACK, TONE, COUPLE | The RESONATOR | And its CV inputs (PITCH, SHAPE, STRIKE, DAMP, DRIFT, FEEDBACK), as now |
| PITCH (TIME), SHAPE (DISSOLVE), DRIFT (SPRAY), FEEDBACK (regeneration), TONE (damping), and the excitation (drive) | DISSOLVE A and DISSOLVE B | DISSOLVE has no knobs of its own; it borrows these, under the same CV inputs, as now. Each instance holds its own state. B's drive is 1 and its knee follows the staging setting (`kKneeAfter` by default), as now |
| PITCH (the root), SHAPE, DRIFT, FEEDBACK, TONE (its loop's damping) | REFERENCE | |
| MODE | VOICE WET (ENGINE or REFERENCE) and VOICE BLEND (DRY) | |
| MIX | VOICE BLEND | |
| DISSOLVE A, DISSOLVE B (switches, step 2c) | Each instance's on/bypass (D3) | Not a macro: one module each. Registered with §16.6 (A53) |
| ROOM (switch, step 2c) | FILTER, DELAY and REVERB's on/bypass, together | Their place is their cables. §16.6 (A53) |

### 9.6 Schedule

- **5 to 6.5 working days of implementation from 2026-12-07,** as approved.
- **Not in it, and reported now as the owner asked:**
  - D2's and D4's comparisons, about half a day;
  - qualification time: A47's re-registration and run (30 to 90 minutes, §14.4 of ROUTING.md), sealing the candidate, and RT-13 on the audio interface with the owner.
- **The UI requirements milestone, December 24, stays in view.** Any further regression is reported when it is found.

### 9.7 Step 2c: the patch field (A53; design [ROUTING.md](ROUTING.md) §16.6; evidence [A53-RED.txt](evidence/A53-RED.txt), [A53-GREEN.txt](evidence/A53-GREEN.txt))

- **The field draws the patch the engine plays,** in both editors. Every displayed cable is a connection of that patch; there are no normals, marks or IN VOICE line.
- **Every gesture edits that patch and holds it explicit:** a cable made, moved or removed (double-click, or dropped in space), a depth, ROOM's switch, DISSOLVE A's and B's. Cables are keyed by both ends, so one of several into an input can be removed alone. Removing a cable restores nothing.
- **CLEAR, NEW and "WILDBAND"** are three buttons beside the field. CLEAR is an empty graph, exactly silent after RD10's 5 ms fade. NEW sounds from LOCAL with RECEIVE and MIC off. "WILDBAND" loads in its older form. Each stays editable.
- **Removed:** DISSOLVE's place selector, both IN VOICE switches, the normals' double-click and drag. The older form's four settings stay in the state for older builds and migration; nothing in the editors writes them.
- **Kept:** the graph's refusals (loops, duplicates, fan-in), RD10's fades, PANIC and the master's protection; no host parameter or MIDI target changed.
- **Not given a control (a limit, for the owner's later design):** DISSOLVE A's and B's wets, VOICE WET's LEVEL, REFERENCE's switch. They are loaded and saved as they are.
- **ENGINE, DRY and REFERENCE** (runtime only, as before: not saved, not automatable) act at VOICE WET and VOICE BLEND. A patch that cables neither, such as Clear or LOCAL straight into the mixer, does not change with them, and the editor does not say so. A limit, for the owner's later design.
- **Checked in process** (the state check's UI-11, the plug-in's editor driven by synthesized mouse events). The standalone's wiring and the real mouse are checked in the owner's window (EditorCheck, SettingsCheck, DepthCheck), not yet run.

## 10. The forms grid (A51, D7's first step)

**What was measured.** VOICE's arithmetic today against the forms this plan gives it, for rows 1, 2, 3, 4, 6 and 9 of §1, ROOM off.
- **The harness:** [evidence/A51-forms-grid.cpp](evidence/A51-forms-grid.cpp). Each old form is written as `Engine.h` writes it, statement for statement, so the compiler contracts the same expressions. A port is a float in memory, read back through the engine's `sanitize`.
- **The build:** as the tests are, `-O3` with Apple clang's default contraction. One million samples per row, seed 51.
- **The output:** [evidence/A51-forms-grid.txt](evidence/A51-forms-grid.txt).
- **Its limit:** it measures the expressions, not the engine. The renders against RT-01's oracle decide (§6).

| Row | Old against new | Samples that differ | Peak |
|---|---|---|---|
| 1 | VOICE IN, RADIO at 1 and LOCAL at 0, against RADIO's port read by the next input | 0 | 0 |
| 2 | LOOP's place against LOOP OUT summed at the next input | 20.0 % | 1.19e-7 (1 ULP at 1.0) |
| 3 | KORUPT, `x + e(y − x)`, at `e` = 1 and fading, against MIXED in the same form | 0 | 0 |
| 3′ | The same at `e` = 1, against MIXED as `y` itself (today's cable output, without A31's trim) | 9.6 % | 5.96e-8 |
| 4 | DISSOLVE before (`m` = 1) and half (`m` = 0.5) | 0 | 0 |
| 6 | DISSOLVE instead, through `m` = 1's form, against the grains themselves | 8.1 % | 1.19e-7 |
| 9 | The wet and MIX, against VOICE WET then VOICE BLEND; modes and MIX random, and ENGINE alone | 0 | 0 |

**What follows:**
- **Rows 1, 3, 4 and 9 hold exactly,** as inferred. They depend on two conditions, which the engine's tests carry:
  - **KORUPT's MIXED keeps `in + e(y − in)` at every `e`, 1 included.** Row 3′ shows why. The new form changes a cabled MIXED by rounding at `e` = 1; its gain already changes by Q5.
  - **Every port's signal stays within `sanitize`'s ±4.** Where the voice passed a value unclamped, a port clamps it.
- **Rows 2 and 6 differ by rounding,** as inferred: one ULP at peak, in 20 % and 8 % of samples. D7 quantifies what that becomes through the resonator and ROOM.
- **Row 10, ROOM on, was not run.** Its arithmetic is row 3′'s (`v + 1 · (r − v)` against `r`), so it is expected to differ by rounding in the same way.

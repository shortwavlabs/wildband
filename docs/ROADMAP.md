# WILDBAND — Product Roadmap

**Version 1.4 | 2026-11-27, reconciled 2026-11-30; same day: ROOM is the filter, delay and reverb section and essential ([direction](ROOM-SECTION.md)), production UI waits for feature completeness (P4). Owner's review of v1.4, same day: EARSHOT, FIELD, MOTION, DRIFT, TOUCH and the P4 schedule decided. | Version 1.5, 2026-12-01: P1-R's musical decisions (R6 to R8) and qualification status; modulation and the patch field as a requirement from the outset ([requirements](MODULATION-AND-PATCH-FIELD.md), [inventory](PORTS-AND-PARAMETERS.md)); two DRIFT generators; the Korupt port and audition | Owner-agreed planning direction.** Candidate implementations, DSP choices, design and release gates still require evidence. Rings is the owner's chosen resonator (implemented and musically accepted on the P1-R branches; not merged, not installed, not qualified in a host); includes ATMOSPHERE and macOS AUv3 feasibility. The reconciliation records decisions and status; milestones P0–P8 and their dates are unchanged, and no gate is passed by it. **Version 1.6, same day (final P1-R review):** the two DRIFT generators are Essential; RP-21's method amended; the candidate installed for development. **Version 1.7, same day (P1-R closure and the December plan):** the December targets below; the order of the remaining DSP modules and one process for each; P2's RP-21 exit gate; what the port and parameter inventory records. **Version 1.8, same day (P1-R integrated; live sources, recording and offline rendering):** P1-R merged into main; the owner's dispositions of the host results; real-time DAW recording as a release gate, the offline-rendering contract and the offline status ([requirements](RECORDING-AND-RENDERING.md)); PANIC's correction implemented in its own pull request (#40), not merged and not qualified in a host; a retrospective after submission. **Version 1.9, same day (Freqlab submission and release engineering, proposed):** mandatory marketplace entry, GitHub source/optional distribution, early feasibility gates and [release runbook](FREQLAB-RELEASE-PLAN.md); no build or release qualification claimed. **Version 1.10, 2026-12-02 (organizer clarification):** Freqlab cloud build mandatory; independently built binary uploads not accepted. Custom CMake arguments or configure/build overrides supported. Distribution-route decision confirmed, cloud feasibility and release gates remain open. **Version 1.11, 2026-12-03 (the owner's qualification of the plug-ins' prototype interface, candidate `46a5101`):** LOCAL kept as a musical source, in the patch field and the mixer; PANIC with internal generators to be decided (G1–G4); Logic's Realtime bounce an open release-qualification issue; MODEL's stepped automation in Live kept for P2; RECEIVE's own MIDI learning distinguished from host automation, which stays prohibited; the integration of #40, #43, #41 and #42 planned, not done ([record](p1/PLUGIN-UI-OWNER-QUALIFICATION.md), [plan](p1/PANIC-UI-INTEGRATION-PLAN.md)). **Version 1.12, 2026-12-03 (owner-approved enhancement):** GLUE, a one-knob stereo bus compressor after P2's four-channel mixer and before the output's safety clip, built and qualified with the mixer; no new date, and the ROOM, Korupt, LOOP and DRIFT sequence is not interrupted ([requirements](p2/GLUE.md)). **Version 1.13, same day (development integration and the next phase):** #40, #43, #41, #44 (carrying #42, which is closed with a reference) and #45 merged into `main` with merge commits; `main`'s source is candidate `46a5101`'s, and no host or release qualification is claimed by the integration ([record](p1/PANIC-UI-INTEGRATION-PLAN.md#8-done-2026-12-03)). Before ROOM adds a parameter: saved MIDI targets by name ([GC-2](p1/MIDI-TARGETS.md)) and PANIC for the whole instrument ([G1–G4 with the owner's refinements](p1/PANIC-INSTRUMENT.md)), qualified before the next playable candidate. LOCAL is a generative melodic voice, routable to the mixer on its own; its P2 controls (DENSITY, REGISTER, INTERVAL, CHAOS, TEXTURE, DECAY) are considered after its test fixture is separated. Logic's Realtime bounce stays an open release-qualification issue, C1 first. Then ROOM/WYRD (#39), then Korupt; Freqlab feasibility runs in parallel. Dates, P2's RP-21 and host-latency exit gates and every release requirement are unchanged. **Version 1.14, 2026-12-04 (prerequisites integrated; ROOM decided):** #46, #47 (with strict MIDI-number parsing, the owner's review) and #48 (with the editor check and a standalone smoke test) merged into `main` with merge commits; no host or release qualification is claimed by the integration, and nothing was installed. ROOM's eight decisions are the owner's ([ROOM-PLAN.md](ROOM-PLAN.md#the-owners-decisions-2026-12-04)); ROOM is built tests first on its own branch, stacked on #39, against that `main`, and ends in one sealed audition candidate; then Korupt. Freqlab stays parallel; GLUE stays with P2's mixer. The owner's host tests (Logic P1, P7 C1, Live CC 120, the RECEIVE mapping) stay open and do not block ROOM. Dates and gates unchanged.

**Play the world. The world is your oscillator.**

## Product principles

The [Instrument Design & Experience Manifesto](INSTRUMENT-DESIGN-MANIFESTO.md) governs the roadmap. WILDBAND is one cohesive semi-modular instrument, not an empty rack or collection of effects. WORLD (live broadcasts and surroundings), SOUND (distinctive voice), DISCOVERY (meaningful patching), PLAY (tactile musical agency). The favorite guitar test: does the musician return simply to play?

Compelling normalled sound first; patching opens deeper possibilities. Real external conditions must have audible, useful influence. Save the instrument, not the performance: no full-performance recording, sample library, timeline or audio export. The sole deliberate capture exception is LOOP: a tiny explicitly captured, RAM-only fragment for live manipulation, never saved with a patch. No mandatory peripheral, cloud account or location permission. **Capture the performance, rather than reconstruct it** (owner, 2026-12-01): WILDBAND is a live instrument; a performance is kept by recording it in real time in the host, and offline rendering never invents live input, authorizes the network or asks for a permission ([requirements](RECORDING-AND-RENDERING.md)). No internal recorder: WILDBAND does not become a DAW, a sample manager or a performance-recording workstation.

## Schedule and contest requirements

[Official Plugin Jam rules](https://www.theaudioprogrammer.com/events/plugin-jam-rules), rechecked December 1: register and submit via Freqlab by **January 31, 2027, 11:59 pm Pacific Time**. Working signed AU, VST3 or CLAP on Mac and/or Windows; notarized on Mac; public GitHub repository with OSI-approved license; demo of at most three minutes on YouTube/Vimeo; disclose reused code and license/credit third-party material. Developer accounts are needed for signing. Standalone alone is not eligible. **Freqlab's Plugin Jam page is the mandatory entry and community download channel; a GitHub Release alone is insufficient.** GitHub remains the public source/tag/corresponding-source archive; optional supplementary binary distribution is subject to applicable terms. The entry must be free during the Jam. **Organizer clarification (owner-relayed, 2026-12-02): release files must originate from Freqlab's cloud build; independent binary upload is not supported.** Use Express (preferred) or Studio with the existing JUCE/CMake project, custom CMake arguments or configure/build overrides, and the owner's Apple signing credentials. See [Freqlab release plan](FREQLAB-RELEASE-PLAN.md): qualify this mandatory pipeline early, including archive provenance, exact output targets and host testing of downloaded artifacts. Recheck rules, marketplace and supported upload formats before delivery. Finale February 12.

**Target:** macOS standalone + conventional AU (AUv2) + VST3. VST3 is a planned release format, not stretch; share JUCE processor/editor and service abstractions. macOS AUv3 is an early feasibility target and desired additional format if qualified. At least one qualifying plugin must be delivered; do not jeopardize the contest entry if another format fails qualification. iPadOS remains future. Confirm AUv3 acceptance with Freqlab before counting it as the qualifying binary.

| Week | Dates | Objective |
| --- | --- | --- |
| 1 | Nov 27–Dec 3 | Consolidation, licensing, AUv2/VST3 proof, AUv3 feasibility |
| 2 | Dec 4–10 | Comparative DSP including Rings |
| 3 | Dec 11–17 | Select voice architecture |
| 4 | Dec 18–24 | Patching and WORLD |
| 5 | Dec 25–31 | Phone sensor spike, ATMOSPHERE, temporary UI |
| 6 | Jan 1–7 | Selected functionality feature complete (Jan 1–5); control-contract review (Jan 5–7) |
| 7 | Jan 7–14 | Production UI and Blender integration (Jan 7–13); hard feature and control-contract freeze (Jan 14) |
| 8 | Jan 14–21 | Qualification, usability corrections, UI completion and polish where necessary; field guide |
| 9 | Jan 22–24 | Release candidate, packaging, performance film |
| Buffer | Jan 25–31 | Contingency and submission |

**December plan (owner, 2026-12-01).** It supersedes the weekly objectives above where they differ. Planning targets, not guaranteed delivery dates; risks and dependencies are reported early, and any reduction of scope comes as an explicit proposal, essential musical functionality before stretch features.

| Target | Deliverable |
|---|---|
| December 3 | P1-R host qualification and integration |
| December 10 | ROOM and Korupt; parallel FQ-0/FQ-1 Freqlab cloud-build feasibility (proposed; route confirmed, execution pending) |
| December 17 | LOOP and the two DRIFT generators |
| December 24 | Four-channel mixer (with GLUE, its master compressor) and expanded patching; FQ-2 packaging/validation checkpoint |
| December 31 | WORLD integration |
| January 1–5 | Feature-complete instrument and integrated audition |
| January 5–7 | Complete control and port contract review |
| January 7–13 | Production UI and Blender integration |
| January 14 | Hard feature and control-contract freeze; freeze qualified Freqlab cloud configuration and signing/packaging |
| January 14–21 | Qualification, refinement and field guide |
| January 22–24 | Release candidate, Freqlab release/listing/entry preparation, GitHub source release and performance film; aim to submit by Jan 24 if portal permits |
| January 25–31 | Contingency and contest submission |

**Risks to these dates, stated now.** December 3 depends on the owner's host tests and the merge authorization. December 10 puts two new processors in one week, each with its own RP-21 qualification; Korupt also needs Rack-independent replacements for the Rack filter and math it uses and a musical audition. December 17 pairs a protected function (LOOP, with its capture lifecycle) with an essential one (DRIFT × 2, on Vult-generated code). December 24 must also close P2's RP-21 exit gate (below), which reopens connected-path qualification. December 31 carries the most essential WORLD scope at once (catalog, six user sets, two receivers, independent RECEIVE) beside the High features. Where a week slips, the proposal will protect the essential items and move High and stretch items first.

Planning targets, not claims of delivery (owner, 2026-11-30). Under schedule pressure a documented prioritization proposal comes for review; essential functionality is not cut silently.

**Schedule implication of v1.3 (2026-11-30).** v1.3 makes the worldwide catalog, six-station sets and a second receiver essential at the unchanged P3 date, beside the Rings work (P1, Dec 17) and patching (P2, Dec 24), with the January 14 freeze unchanged. The catalog needs the shared plugin editor, which does not exist yet; the second receiver needs a rate-sized buffer, a two-session budget and, to feed both into one input, the P2 mixer ([review](WORLD-RADIO-ARCHITECTURE-REVIEW.md)). This is the main schedule risk. Essential scope is not reduced here. If schedule pressure requires reductions (owner, 2026-11-30), AUv3, unselected experimental DSP engines, advanced discovery features and optional environmental integrations go before distinctive performance functionality: Rings, DISSOLVE, LOOP, the worldwide catalog, six-station sets and the two independent receivers. The ROOM section (filter, delay, reverb) is essential too (owner, same day): "unselected experimental DSP engines" does not mean it.

Ambitious planning targets, not guarantees. Wrapper work runs in parallel. Production UI, Blender work and visual refinement do not: they wait for feature completeness and the control-contract review (P4). Cut features before sacrificing sonic quality, playability or safety.

## P0 — Consolidated foundation (Dec 3)

[PR #3](https://github.com/shortwavlabs/wildband/pull/3) owner audition encouraging: fun, instrument-like, patching engaging, wants to continue; resonator lacks expressiveness, environmental influence somewhat convincing, off-centre degradation liked. Post-fix live-radio CoreAudio worst callback 4.0% ROOM off, 4.5% ROOM on (silent input); output switching/helper loss demonstrated. [PR #4](https://github.com/shortwavlabs/wildband/pull/4) depth: 670 checks, 3.8% worst callback; [PR #5](https://github.com/shortwavlabs/wildband/pull/5) STRIKE: 688 checks; [PR #6](https://github.com/shortwavlabs/wildband/pull/6) tuner: 747 engine and 24 receiver checks, 4.1% worst callback, one window not fully live. No formal owner gate promoted. See [first audition](p0/OWNER-FIRST-AUDITION.md) and [second audition and decisions](p0/OWNER-SECOND-AUDITION.md).

**Status 2026-11-30: consolidation complete, qualification open.** The prototype and its follow-ups (PRs 3–11), the Rings LAB experiment (13), the AU/VST3 proof (15), the receiver lifecycle (17) and explicit RECEIVE (19) are integrated on `main`. Integration is not qualification: gates G0–G5 remain open, physical checks are not reported, and no build has been validated in Logic, Live or any other DAW.

- Consolidate PRs 3–6 on separate branch; preserve historical evidence and builds, isolate/backup settings. Compare STRIKE response times; preserve detune; distinguish intentional retune from device restart. Audition depth/static/navigation.
- Complete MIDI, mouse, ROOM, device switch/unplug, permission revocation, sleep/wake, network loss and soak checks. ROOM helper packaging/signing/lifecycle, input selection and built-in microphone verification open.
- Licensing: **AGPL-3.0-only applied** (LICENSE, SPDX headers, third-party notices; JUCE under its AGPLv3 option, confirmed by the owner). Inventory verified, Vult output reproduced, sole authorship of Korupt, Wyrd and Drift confirmed; TALORA concepts and the existing PlanMailbox authorised, no blanket publication of private implementation or third-party material. Open: authorship of the Tapestry LOOP files, the lawyer questions and the corresponding-source release checklist in [LICENSING.md](LICENSING.md).
- AUv2/VST3 proof: share processor and UI with standalone, separate audio-device ownership, validate instrument/generator bus type and MIDI, instance isolation, transport, state restoration, offline rendering and helper permissions. No automatic microphone request at instantiation/restore. **Status:** built from one target, auval and headless bundle checks pass; hosts, editor, patch state, pluginval and signing open.
- **Network consent:** the plugin connects only after an explicit RECEIVE (button or deliberately mapped MIDI control), one per receiver, never saved or restored, revoked by RECEIVE off, state restore, destruction and PANIC. Host activity only decides whether an authorised receiver may hold its connection ([contract](p1/PLUGIN-RECEIVE.md)). Approved for development integration; MIDI qualification is in P5.
- **VST3 validation:** enable VST3 in the same JUCE CMake plugin target, verify pinned SDK/license and packaging. Qualify instrument/generator bus negotiation, MIDI events, automation, editor lifecycle, state, bypass, offline rendering, multiple instances and networking/ROOM behavior in a real VST3 host and pluginval; do not infer format parity from successful compilation or AU results. Sign/notarize distribution and verify a clean installation. No separate DSP fork.
- **AUv3 spike:** JUCE supports AUv3 ([CMake API](https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md)); check exact pinned JUCE/Xcode generator and packaging requirements. AUv3 is an app extension, not a drop-in .component. Prototype a signed containing app + extension, Logic discovery/instantiation, network client entitlement for streaming/weather, sandbox/local phone access, resource loading and settings, multiple instances and extension lifecycle. ROOM cannot assume it can spawn a sibling helper; investigate containing-app-managed sensing and authorized IPC with explicit opt-in, no host microphone prompt. Keep radio decode/network off callback. Test actual extension host; compilation alone is not qualification. See [Apple AUv3 docs](https://developer.apple.com/documentation/audiotoolbox/audio-unit-v3-plug-ins). Use shared DSP/UI/service interfaces; no parallel DSP fork. iPadOS AUv3 is future work requiring a separate touch/mobile/network/performance and distribution qualification. **Status:** not started; non-blocking.

**Exit:** consolidated playable baseline, remaining gaps explicit, credible conventional AU and VST3 path. AUv3 feasibility result documented without blocking AUv2/VST3. Draft PRs until review.

## P1 — Sonic identity (Dec 17)

Common experimental voice slot; DRY/REFERENCE retained. The original resonator is replaced by Rings (P1-R) and kept only as historical research and audition evidence. [Comparative DSP plan](https://github.com/shortwavlabs/wildband/blob/p0/prototype/docs/p0/PLAN-D-COMPARATIVE-DSP.md). Stage small eligible primitives and owner listening checkpoints, not wholesale transplantation.

### P1-R — Rings (the resonator: owner's decision, 2026-11-30)

**Musically complete and accepted (owner, 2026-12-01); integrated into main the same day (PRs #28 to #31, #33 to #38 and #32, in order, as merge commits; development integration, not release qualification).** The musical research on Rings and DISSOLVE is **closed** unless a concrete regression or a qualification blocker needs it.

| | Decision (R6 to R8 listening) |
|---|---|
| Resonator | Rings alone replaces the original. Modal (default), sympathetic strings, inharmonic string; a persistent, automatable selector; what rings is kept across a switch |
| DISSOLVE | R6's character. Five places (off, instead, before, after, **half before and half after**, the default of a new instrument; existing sessions keep it off). Alone at its R6 level |
| STRIKE | The pluck beside the broadcast; **response Organic**, in all three formats |
| FEEDBACK | As upstream by default; damping the sympathetic strings' output selectable |
| DRIFT knob | A position by default; a movement around a fixed position selectable |
| Modal centre | STEP OVER, its crossing smoothed over 5 ms |
| Output | The tape-like saturation stays. Oversampling is deferred to P2's mixer and output stage, unless a blocker asks for it |

**Qualification, 2026-12-01:** the registered gates are run on the played configuration (record: `docs/p1/RINGS-R8.md` on PR #38). Accepted exceptions are narrow and named there (RP-19: twenty modal settings; L2: the strings' own drone; RP-21 as recorded there, its method amended by the final review, **eight lines of the added onset and sustained-feedback checks still failing; the remaining connected-path work deferred to P2's exit gate as a planning direction, not as a pass (owner, 2026-12-01)** (the *after* place, half and half at hold; three of the onset lines measure the reference where the instrument is silent; settled loops pass; `docs/p1/RP-21-INVESTIGATION.md`); ST-02 is Held's criterion, Organic answers to SR-04). **Candidate `9a1bb13` installed for development on 2026-12-01**, with identity, strict `auval`, RECEIVE and the headless checks (`docs/p1/P1R-FINAL.md`). **Host results (the owner, 2026-12-01, Logic Pro and Live):** recorded in `docs/p1/HOST-OWNER-TEST.md` with the owner's dispositions; a PANIC correction is implemented in its own draft pull request (#40) and a candidate is prepared from it, but it is **not merged, not installed and not qualified in a host**, so `main` and the installed `9a1bb13` still have the defect; real-time recording in both hosts is still to be shown (a release gate); latency compensation in a host is deferred to P2's exit gate, unverified. **After P1-R's acceptance: ROOM, then the remaining P1 DSP modules.**

It needs its own reviewed implementation plan before any code. That plan covers sample-rate adaptation (upstream assumes 48 kHz), per-instance random state (`stmlib::Random` is shared between instances: a data race, [details](p1/RINGS-EXPERIMENT.md)), realtime safety, parameter compatibility (the AU order of the first ten is frozen; a new parameter takes version hint 2 or higher) and the interaction with DISSOLVE.

Original MIT-licensed upstream DSP with required notices and pinned dependencies; no private TALORA code beyond authorization. [Upstream Rings](https://github.com/pichenettes/eurorack/tree/master/rings), [manual](https://pichenettes.github.io/mutable-instruments-documentation/modules/rings/manual/), [open source](https://pichenettes.github.io/mutable-instruments-documentation/modules/rings/open_source/). Still to be established: external and internal excitation, curated pitch, structure, brightness, damping, position and possible polyphony, resampling and latency, strum/exciter semantics, output/stereo mapping, parameter smoothing, tail preservation, CPU and safety, against the upstream reference and with WORLD modulation. Reuse the DSP, not the virtual hardware module, branding or panel.

### STRIKE (selected, 2026-12-01)

Rings' own pluck was preferred at R6, **the same pluck beside the broadcast at R7** (its balance of excitation and brightness; the broadcast keeps its character between hits, and a hit is as strong as it is), and **response C, Organic, at R8**. Fixed behaviour in the standalone, the AU and the VST3. Wyrd's activation/excitation is a desirable complementary performance concept, not a replacement; no additional sound engine without evidence and approval.

| Candidate | Musical intent | Constraints |
| --- | --- | --- |
| P1-A Korupt | CMOS/PLL tracking, subharmonics, nonlinear corruption | **A port and a dedicated musical audition are planned** (owner, 2026-12-01), after ROOM; inclusion follows the audition. Rack-free equivalents, rights review, aliasing/lock/cost checks; waits for the owner's hearing of its renders and of the original module; [issue #2](https://github.com/shortwavlabs/wildband/issues/2) open and untouched until its investigation; no production integration during P1-R; before any, RP-21, accepted and frozen 2026-11-30: unwanted audible-band conversion products at most −90 dB at default drive and −80 dB at maximum reachable drive, against band-limited references, in the connected path as well as alone. **Method amended 2026-12-01 (final P1-R review):** half a second of silence before every signal, onsets and sustained feedback measured apart, thresholds unchanged (`docs/p1/RP-21-INVESTIGATION.md`) |
| P1-B AFTERIMAGE | Rolling granular delay, TRACE-to-CLOUD DISSOLVE | WILDBAND's own Dissolve is **musically accepted and retained by the owner**, particularly in combination with a resonator; its places around Rings were auditioned at P1-R's R6 (half before and half after preferred, the others kept). No IMPRINT/freeze/capture; overwrite temporary DSP history; broadband/filter-first; previous realtime gates unresolved; [research](AFTERIMAGE-DSP-REUSE.md) |
| P1-C ROOM (**essential, next after P1-R**) | Filter, delay and reverb: the atmospheric audio section. **The Wyrd-derived filter, delay and reverb are investigated first** | After P1-R; qualification, then audition; if they fail, ROOM is built from simpler parts; [direction and steps](ROOM-SECTION.md), [research](WYRD-REUSE-RESEARCH.md) |
| P1-C2 Wyrd activation/excitation, TOUCH | Additional performance features | Desirable; schedule and musical usefulness permitting |
| P1-L LOOP (**Tapestry**) | Short volatile radio fragments, chop, reverse and granular microsound | **Protected** high priority; proposed 8 s cap, fixed capacity, no saved reels; [technical research](TAPESTRY-LOOPER-RESEARCH.md) |
| P1-D DRIFT generators (**essential**) | **Two independent organic random modulation generators, derived from Tapestry's Drift** (owner, 2026-12-01; promoted to Essential at the final P1-R review) | One qualified implementation, two instances: each with its own state, seed and trajectory, rate, range and outputs, patchable like any source; every musically meaningful control of theirs is a destination ([planned ports](PORTS-AND-PARAMETERS.md)); CV only, not external randomness; Vult audit; resolve the DRIFT knob's naming clash at the control-contract review; [research](FIELD-KIT-INSPIRED-UTILITIES.md) |

Common listening harness, lawful comparable speech/music/percussion/noise/silence/static, matched levels, actual WORLD route enabled/disabled. Separate numerical, realtime, safety and owner preference evidence. No audio-thread allocation, blocking or network. Test worst-case callbacks, sample rates/buffers, stereo/mono, feedback, aliasing, resets and PANIC. No unnecessary FFT path. Rights issues block affected ports, not independent experiments.

P1-L is a parallel playable source fed by radio; audition a small Tapestry-derived loop before committing to separate granular engines. Compare with continuous AFTERIMAGE DISSOLVE and share qualified primitives if useful. Preserve live radio and completed loop across retunes; choose final controls before Blender geometry.

P1-E possible normalled path: RADIO/TUNER → excitation/resonance/corruption → dissolution → ROOM → stereo output. WORLD/DRIFT/TOUCH/MIDI modulate selected stages. Not a locked topology. Each algorithm earns its place; do not ship every candidate or expose branded modules just because they exist. ROOM's functions are settled, its implementation is not.

**Status 2026-12-01:** Rings, DISSOLVE and STRIKE are musically settled (P1-R above). No other candidate is accepted yet. Every module from here on is designed for modulation from the outset and brings its parameter, port, trigger and rate contract ([requirements](MODULATION-AND-PATCH-FIELD.md)). History: R6 listening, 2026-11-30 (PASS); R7, 2026-12-01 (selective); R8, 2026-12-01 (PASS). How DISSOLVE's other places are expressed beyond the temporary selector is for the patch field (P2).

### After P1-R: the remaining DSP modules (owner, 2026-12-01)

The core musical character (Rings, DISSOLVE, STRIKE) is accepted and is not reopened; the work now is feature completeness. In this order, after P1-R's integration:

| Module | Priority | What it must be |
|---|---|---|
| **ROOM** | Essential | Filter, delay and atmospheric reverb, three distinguishable parts; Wyrd's processors are the preferred start, not a transplant of the module ([direction](ROOM-SECTION.md); the source audit and implementation contract are in their own draft pull request, stacked on this one). Wyrd's activation/excitation and TOUCH stay separate and are not prerequisites |
| **KORUPT** | Planned, with a dedicated musical audition before integration | A port of Tapestry's Korupt (issue #2) that keeps its CMOS/PLL tracking, subharmonics and nonlinear corruption: not a conventional distortion made simpler to qualify |
| **LOOP** | Protected | Tapestry's looper primitives: short, explicitly captured, volatile fragments; playback manipulation, reverse, chop, retrigger. Distinct from DISSOLVE. No captured audio in saved state; a completed loop survives a retune, under its lifecycle contract |
| **DRIFT × 2** | Essential | One qualified implementation, two instances with their own random state, controls and trajectories; patchable outputs; their musically meaningful controls are destinations. The name clash with the resonator's DRIFT knob is settled at the control-contract review |

**One process for every module:** source audit → implementation contract → Rack-independent DSP port → technical qualification → focused musical audition → reviewed integration. Qualified existing DSP is used where it fits; working algorithms are not rebuilt from scratch; research is proportional to the actual technical and musical risk, and the eight stages of P1-R are not repeated without a reason in the evidence. No unsupported pass, hidden threshold change or unreviewed exception. **Every new processor fed by Rings (ROOM, Korupt and any other) gets its own applicable RP-21 qualification in P1**, by the amended method; P2's exit gate does not replace it.

**Exit:** recognizable voice, intentional contrasting textures, meaningful environmental influence, owner preference over generic processing, realtime/safety qualification. Stabilize primary control contract.

## P2 — Semi-modular patching (Dec 24)

| Capability | Priority |
| --- | --- |
| Normalled path, typed audio, CV **and gate/trigger** ports, output fan-out, independent bipolar depth per connection, COUPLE | Essential |
| **A modulation destination for every musically meaningful continuous control, trigger inputs for discrete musical actions, several sources per destination with defined combination, scaling, smoothing and clamping** (owner, 2026-12-01; [requirements](MODULATION-AND-PATCH-FIELD.md)) | **Essential** |
| **The port and parameter [inventory](PORTS-AND-PARAMETERS.md)**, kept with every module | **Essential** |
| **Full musical functionality and patching parity between the standalone, the AU and the VST3** for the finished instrument (owner, 2026-12-01): at P1-R the plug-in editor was a temporary development panel (no knobs, no patch bay; the default patch only); **since #43 the plug-ins carry the standalone's prototype interface, patch bay and MIDI map, ROOM's sockets neutral** (the owner's qualification, 2026-12-03: [record](p1/PLUGIN-UI-OWNER-QUALIFICATION.md)); the plug-ins' patching and controls are part of P2's routing and P4's interface, not a later option. **Kept visible for cross-format consistency (owner, 2026-12-01):** the standalone's PANIC silences the resonators and leaves the radio playing, because it has no RECEIVE. The plug-ins' PANIC also revokes RECEIVE and silences the radio's input. The narrow PANIC correction does not change the standalone. | **Essential** |
| Curated audio routing between processors | Essential |
| **Four-channel patchable audio mixer with auxiliary routing** (KOMA Field Kit-inspired; owner, 2026-11-30) | **Essential** |
| **GLUE**, a one-knob stereo bus compressor after the mixer and before the output's safety clip (owner, 2026-12-03; [requirements](p2/GLUE.md)) | Approved enhancement, built with the mixer |
| Output stage: oversampling, with the mixer (deferred from P1-R) | With the mixer |
| Bounded feedback routing (qualified under RP-21 too, with the loop settled and at its longest registered decay; amended method) | High |
| Adjustable envelope follower/gate | High |
| Undo/recovery and clear valid socket affordances; protection against unsafe feedback, uncontrolled event rates and invalid routing | High; the protections essential |
| LOOP audio routes, signed CV and bounded slice/retrigger events | High |
| General clock/trigger routing | Stretch |

[TALORA-inspired/Field Kit research](FIELD-KIT-INSPIRED-UTILITIES.md). Independent depths multiply source before destination-specific mapping; smooth, clamp, unavailable source neutral. Several sources per destination are required (2026-12-01); the one-cable policy of today goes only with a tested combination law. Explicit delayed bounded feedback cycles, reliable PANIC, coherent nonblocking snapshots. Compact selected-cable DEPTH rather than bank of knobs. Owner (2026-11-30): patching is promising and worth developing further. Per-cable DEPTH: the prototype interaction is acceptable for demo purposes; its musical effect is not auditioned and nothing is qualified ([record](p0/DEPTH-INTERACTION.md)). Production interaction: P4.

DISSOLVE's selected default topology should not unnecessarily restrict future semi-modular routing (review, 2026-11-30). Proposed for the control-contract review, not decided: the place chosen at P1-R's R6 listening is a normalled path whose joints (into DISSOLVE, DISSOLVE into the resonator, the resonator into the mix and ROOM) a cable may break.

**The mixer** ([requirements](FIELD-KIT-INSPIRED-UTILITIES.md)): four independently controllable audio channels, patchable inputs, MIDI-mappable levels, auxiliary send/return routing. RADIO A, RADIO B, LOOP and FIELD NOISE are the provisional normalled sources; **LOCAL**, WILDBAND's internal generative source, keeps its present algorithm and character and has its place in the patch field and the mixer (owner, 2026-12-03: a generative melodic voice, favouring atonal and microtonal patterns while Rings gives pads and ambience, and routable to the mixer on its own, not only through Rings; its basic modulatable controls, DENSITY, REGISTER, INTERVAL, CHAOS, TEXTURE and DECAY, are considered during P2, once the deterministic test fixtures are separated from it); any processor output may be patched into any channel. Bounded feedback, internal headroom, anti-click routing and the PANIC guarantees are kept, and the safety clip stays a last protection. It is also what feeds two receivers into one input (P3). It does not interrupt P1-R, and it starts no production UI work. **GLUE** follows it (owner, 2026-12-03): mixer → GLUE → the output's safety clip → the master output. One knob, GLUE: 0 % is true bypass and the default, then gentle levelling, bus compression, pumping, heavy textures, the mapping set by ear in one focused audition. Stereo-linked, soft-knee, program-dependent release, bounded makeup, no added latency. It is a modulation destination with bipolar depth, a host parameter appended after every established one once saved MIDI targets are stable, and a small gain-reduction indicator in the shared prototype interface. It never replaces the safety clip, and PANIC resets it ([requirements, compatibility and qualification](p2/GLUE.md)).

**PANIC and internal generators (open: the owner decides, 2026-12-03).** PANIC's exact silence was registered when the plug-ins played only the default patch. With LOCAL patched into the resonator, sound continues after PANIC (measured). The proposal, G1–G4 ([record](p1/PLUGIN-UI-OWNER-QUALIFICATION.md#panic-and-the-internal-generators-what-was-measured-and-a-policy-for-the-owner)): every internal generator is silenced with the reset and held until an explicit gesture, for LOCAL now and for every later internal source (LOOP, FIELD NOISE, the mixer's normalled sources); tests registered first; decided before the next candidate.

**Also in P2 (owner, 2026-12-01):** adjustable envelope following, gate extraction and CV mixing, as reviewed; the output stage's oversampling revisited, keeping the accepted tape-like saturation. **Decided after the P1-R host tests (owner, 2026-12-01):** latency compensation in real hosts is deferred to P2's exit gate, **unverified** (P1-R's headless RP-05 stands; no host compensation has been measured). A graceful, decaying musical stop is a separate future performance control: PANIC stays the emergency recovery and is not turned into it. The offline-rendering contract for RADIO, offline processing of self-contained patches and recovery after offline rendering are qualified with P2's routing ([requirements](RECORDING-AND-RENDERING.md)).

**P2 exit gate: RP-21 in the connected path** (deferred from P1-R as a planning direction, owner 2026-12-01; **this is unresolved qualification work, not a pass, and RP-21 is not relaxed**). P2 is not accepted until each item is measured and either passes or goes to review as a failure:

| Item | From P1-R |
|---|---|
| The four failing sustained-feedback lines and their six cases (44.1 kHz; *after*, notes 60 and 78; half and half, note 78; tuner static, LEVEL 1.0, every cable) | `docs/p1/RP-21-INVESTIGATION.md`, "The feedback burst" |
| The forty output-onset lines not run (connected as played; as played with hits and cables) | `--rp21-onset` |
| The open controls OC2 and OC4 of the output-onset measurement | `docs/p1/evidence/rp21-revised-controls.txt` |
| The maximum reachable drive, measured again under the expanded routing (mixer, sends and returns, feedback paths, GLUE's makeup), written down before the products | RP-21's registered rule |
| The connected path qualified after the mixer, feedback paths and output stage are integrated, with the amended method (silence first; settled, onset, build-up, sustained and decay apart) | `--rp21-amended` |
| Host latency compensation measured in Logic and in Live (the host test's part 3) | Deferred from P1-R's host tests (owner, 2026-12-01), unverified |

Kept as they are: the thresholds (−90 dB at default drive, −80 dB at maximum reachable drive; −150 and −140 dBFS near-silent), the failures on record, the diagnostic evidence and the reproduction procedures. The experimental 19 kHz low-pass is not implemented.

**Exit:** meaningful playable patches, visible cause/effect, recovery, safe live routing.

## P3 — WORLD (Dec 31)

### RADIO
**Essential: a worldwide searchable radio catalog** (Radio Browser first); **six station presets that the user configures**, per patch or set, ordered, manual URLs included, not six hardcoded stations (the six addresses in today's build are starting points only); **two independent radio receivers**, A and B (B off by default); preset buttons/NEXT/PREV, MIDI navigation, off-centre degradation, adjustable synthesized static during actual deliberate buffering, broadcast envelope/transients. Strict maximum two simultaneous stream sessions per instrument including previews/retunes; no six-stream prebuffer. Separate A/B audio and modulation, mixer/cross-routing; saved sets work independently of catalog availability. See [Worldwide radio catalog and sets](WORLD-RADIO-CATALOG.md). **Each receiver connects only after its own explicit RECEIVE (A, B)**, off by default and never restored. Static excites patch, preserves tails, no artificial delay or endless hiss, truthful failure status. Owner (2026-11-30): the static is accepted and should vary in a more organic, randomised way. Distinguish broadcast-only features from combined tuner activity. High: manual random HOP, rate-limited patchable station-hop trigger (ROOM hit, etc.), prevent synthetic-static trigger loops. Stretch: clock hopping; globe/map discovery and additional providers are optional/future. Prebuffering must never exceed two live sessions. [Tuner research](RADIO-TUNER-PERFORMANCE.md).

### EARSHOT: the microphone-derived source (today labelled ROOM)
Named by the owner, 2026-11-30, so that ROOM can be the audio section ([terminology](ROOM-SECTION.md)); port IDs, saved patches, settings and the helper's bundle identity keep theirs. It names the microphone in use and shows the permission status explicitly. Owner (2026-11-30): accepted as an additional modulation source; the physical checks below are not reported. Essential opt-in LEVEL/HITS/BRIGHTNESS, no raw monitoring by default, sensitivity and useful response. Audition clap/speech/taps on headphones; stale/denied/off neutral, playback uninterrupted. Helper lifecycle/signing and plugin permissions release concerns.

### SENSE
High: calibration, gain, offset/baseline, polarity, smoothing, threshold/event extraction; complements per-route depth, avoid duplicate controls. Source freshness and safe neutral.

### FIELD: the iPhone magnetometer
Two independent functions (owner, 2026-11-30; [detail](PHONE-WORLD-BRIDGE.md)): patchable **modulation** (strength, axes, changes), and **FIELD NOISE**, a patchable synthesized audio/noise output driven by the measurements, as an atmospheric layer into ROOM and optionally an excitation for Rings or other modules. Calibration, sensitivity, audio level, stale behaviour, bounded output. It is magnetic field sonification, not electromagnetic audio capture, and is never presented as that.

### MOTION
iPhone acceleration, rotation and tilt stay patchable modulation sources.

### DRIFT
**Essential: two independent generators, derived from Tapestry's Drift** (owner, 2026-12-01). One implementation qualified once, two instances that share nothing: own state, own seed, own random trajectory, own controls. Each gives its signals as patchable outputs, and its musically meaningful controls can be modulated, by the other one too. Organic, internally generated random modulation, as a complement to genuine environmental inputs and labelled as internal. (The DRIFT knob's own name clash stays open, P1-D.)

### iPhone WORLD bridge
High priority; carries FIELD and MOTION. PROBE observes conditions; GESTURE makes phone a physical controller. Magnetometer field change (not RF), acceleration, rotation and relative tilt. Pressure stretch. Validate existing sensor-to-OSC sender on trusted LAN, then narrow receiver, musical mappings, latency/jitter/loss and stale behavior. Production explicit authenticated pairing, consent, bounded validation, background/lock handling, no cloud or tracking. Dedicated Swift companion stretch, App Store not contest dependency. [Phone research](PHONE-WORLD-BRIDGE.md).

### ATMOSPHERE
High priority. Live weather as patchable modulation, with independently selectable worldwide locations. ELSEWHERE manual city entry first, with geocoding and city/region/country disambiguation. HERE optional approximate location via Core Location only with explicit consent and host-safe behavior. Weather location need not match radio or performer's surroundings. No IP tracking requirement. Save selected location configuration, not history.

Candidate [Open-Meteo](https://open-meteo.com/), [geocoding](https://open-meteo.com/en/docs/geocoding-api), [terms](https://open-meteo.com/en/terms), [pricing](https://open-meteo.com/en/pricing). Verify hosted service eligibility (free non-commercial tier), quotas, data/geocoding attribution and terms separately. Provider adapter; lawful alternate/provider configuration if needed; no embedded secrets. Candidate patchable outputs temperature, wind/gusts, humidity, pressure, cloud cover, precipitation and day/night. Example mappings wind→grains, pressure→pitch, humidity→space, temperature→tone; no hardcoded mappings. Poll off callback roughly 10–15 min subject to actual update cadence and quota; deduplicate/cache, timestamp, smooth between valid samples, stale neutral ramp, backoff, display source/location/units/freshness/attribution. Forecast/model values not direct local measurements. No fake live data. Offline and malformed data tests; no core playback dependence.

### Other WORLD
Ambient light/BLE RSSI/Wi-Fi research/post-contest; external induction/contact pickup and SDR future. Never equate wireless metadata/magnetometer with raw RF.

**Never required (owner, 2026-12-01):** a phone, the microphone permission, a weather service or any other peripheral for the instrument's core operation.

**Exit:** aim for EARSHOT (the microphone source) and iPhone as two physical-world influences beyond radio, ATMOSPHERE slow modulation; prove audible enabled/disabled effects. If phone blocked, consider EARSHOT and weather and record gap. Cut optional scope if needed.

## P4 — Industrial design and UX (Jan 7–13, after feature completeness and the control-contract review)

**Order (owner, 2026-11-30).** All production UI design, Blender asset creation and visual refinement wait until the DSP, the modulation sources, the routing architecture and the selected functionality are feature complete. No Blender exploration runs beside DSP development. Until then:

- The Soviet-inspired direction below is established. The selected concept references are preserved (they are not in this repository); no further visual exploration and no production rendering starts.
- A functional temporary UI is maintained for development, testing and owner auditions. New functionality gets only the controls needed to operate and evaluate it.
- **Control-contract review, before any production UI work:** module boundaries, parameters, ranges, patch sockets, performance controls, displays and interaction requirements, finalized in one document. Entry: feature complete, and the [inventory](PORTS-AND-PARAMETERS.md) of the running build. Exit: the owner's agreement. Production geometry, assets and layout follow it.

**Schedule (owner, 2026-11-30; replaces "production Jan 7"; planning targets, not guarantees):**

| Dates | Step |
| --- | --- |
| Jan 1–5 | Selected functionality feature complete |
| Jan 5–7 | Control-contract review |
| Jan 7–13 | Production UI and Blender integration |
| Jan 14 | Hard feature and control-contract freeze |
| Jan 14–21 | Qualification, usability corrections, UI completion and polish where necessary |
| Jan 22–24 | Release candidate, packaging, performance film |
| Jan 25–31 | Contingency and submission |

One cohesive enclosure, vintage experimental radio meets playful modern electronics. Original Shortwav Labs #F59E0B accent, tactile tuning scale/buttons, readable labels. Receiver, field instrument and laboratory device directions were the starting points. References vintage radio, EP-133 K.O. II, Strega and TALORA as principles, not copies.

**Art direction (owner, 2026-11-30).** A vintage experimental radio and scientific field instrument, inspired by Soviet-era industrial electronics. Its elements: weathered olive-green enamel, recessed metal faceplates, cream engraved typography, brushed-metal tuning knobs, amber illuminated meters and displays, tactile switches, physical-looking patch sockets and restrained Shortwav Labs orange (#F59E0B) accents. The owner's selected generated concepts, when supplied, are aesthetic references, not functional specifications. Avoid fake RF measurements, fabricated telemetry, historical branding and unnecessary decorative controls. Blender work and final enclosure geometry wait for the control-contract review (above).

**DEPTH, production UX requirements (owner, 2026-11-30; [why](p0/DEPTH-INTERACTION.md)):** direct manipulation of the displayed number; clear interaction affordances; a dedicated bipolar DEPTH control; identification of the selected route; immediate feedback.

**The patch field (owner, 2026-12-01):** one dedicated, consolidated field inspired by Moog's semi-modular instruments, extending today's patch bay; sockets grouped by module, inputs and outputs plainly told apart; it may be substantial, and **no socket limit is set before feature completeness and the control-contract review**, which also decide layout and geometry ([requirements](MODULATION-AND-PATCH-FIELD.md)).

Candidate sections TUNER, WORLD, RESONANCE/CORRUPTION, DISSOLVE, ROOM, TOUCH, LOOP, MIXER, PATCH FIELD. Final set follows sonic evidence; ROOM (filter, delay, reverb) is in it. **ROOM requirements:** one recognisable section after the voice, with its filter, delay and reverb distinguishable by touch and by label; its feedback visible and its recovery (PANIC) within reach; sockets for what the review makes patchable. **Offline-rendering status (Essential, owner 2026-12-01):** RECEIVE off, connecting or buffering, active, suspended by the host, offline rendering, and unavailable or stale sources told apart, without modals or repeated notifications ([requirements](RECORDING-AND-RENDERING.md#offline-rendering-status-interface-requirement)); a minimal development status is allowed before P4. **WORLD requirements:** RADIO, EARSHOT (the microphone source), FIELD, MOTION and ATMOSPHERE read as sources, never as processing; DRIFT reads as internal. FIELD NOISE is labelled a sonification. The microphone's permission and activity appear only there: nothing in ROOM may suggest that it processes the microphone. Immediate gratification, progressive discovery, visible signal flow, productive accidents, easy recovery. Signature original compact illuminated segmented/icon display: real tune/lock/connection, microphone identity and permission, microphone/phone/weather activity, qualified DSP telemetry, MIDI, feedback. Optional responsive character only if meaningful; no fabricated telemetry or safety obstruction.

Blender static enclosure, textures, filmstrips, glass, illumination/shadows; JUCE dynamic labels, controls, cables, hit testing, animation, MIDI, accessibility/scaling. Functional prototype first, no final geometry before stable control set. No realtime 3D. Test laptop sizing, Retina, keyboard, contrast/non-color cues, reduced motion and CPU.

## P5 — Performance and refinement (Jan 14)

Essential MIDI learn, navigation, saved maps, actual hardware testing (Launch Control XL, BeatStep, Keystep). High: TOUCH, stable MIDI mapping of connection depth. Stretch: footswitch, MIDI clock. Mouse equally usable. Persist only six-slot set references and independent A/B selections, controls, routes/depth, MIDI and generic source settings, not captured LOOP audio, recordings, sensor history or delay contents. Restore LOOP empty; configuration only. Restore gracefully, no unsolicited permission or network surprise.

**MIDI qualification of RECEIVE (release requirements from the PR #19 review; not blockers for the development prototype):**

- LEARN must not activate RECEIVE during the learning gesture. Today only the message that teaches the control is suppressed.
- Nudging a restored mapped fader that already rests above the activation threshold must not authorise RECEIVE. Today a controller the plugin has not received yet counts as having been at zero.
- Deliberate later button presses must work reliably, including the first.
- An explicit policy for mapped MIDI delivered through recorded DAW playback.
- Offline transitions and authorisation behaviour qualified in actual hosts.

**Host qualification (owner, 2026-12-01):** real-time recording in Logic Pro (an explicit Realtime bounce from the Stereo Output; internal bus routing to an audio track) and in Live (recording onto another audio track; Post-FX routing and resampling), each with automation, MIDI and live interaction, the recording continuous and usable in offline exports: **a release gate**. Logic's Realtime bounce is qualified with its limitations documented: **with `46a5101` (2026-12-03) it did not complete** (cancelled, no file), while recording onto a track worked in Logic and in Live; unresolved, an open release-qualification issue with controls C1–C4 ([record](p1/PLUGIN-UI-OWNER-QUALIFICATION.md#logics-realtime-bounce-p7-what-was-investigated-and-what-is-not-known)). Live interpolates MODEL's automation as a number, and **native stepped automation could not be drawn in Live 12.4.16** (owner, 2026-12-03; changes near 20 % and 85 % of the lane): the VST3 discrete-parameter metadata and Live's interpretation are investigated in P2, with IDs and state preserved. RECEIVE is put on a controller only by its own MIDI LEARN; host automation of RECEIVE stays prohibited by design. The host-negotiation measurements ([what](RECORDING-AND-RENDERING.md#host-negotiation-investigation-timeboxed)).

Two owner 15-minute sessions, matched ENGINE/DRY/REFERENCE, MIDI and EARSHOT evidence, unfamiliar musicians if feasible. First minute compelling sound, understandable tuner/patch, meaningful WORLD causality, contrasting states, recovery, voluntary return. Separate subjective and technical verdicts.

**Hard feature and control-contract freeze January 14.** Fixes, musical tuning, usability and release only afterward. Limited completion of the production UI after it is permitted if needed (owner, 2026-11-30); that authorizes no new DSP, no new feature and no change to the frozen control contract.

## P6 — Field Guide (Jan 21)

Illustrated creative experiments rather than dry parameter reference: quick start, tuner, patch/depth, WORLD, MIDI, safety/recovery, **recording a performance in real time in Logic and Live, and what offline rendering does with live sources**. Recipes only if supported: Between Stations, Ghost Conversation, Magnetic Cloud, Room Creature, Weathering, Broken Transmission, Self-Exciting Radio, Two Stations Arguing, Caught Transmission (short loop against retuned radio). No prerecorded outcomes.

## P7 — Release qualification (Jan 21–24)

Public README with screenshots/video, manifesto, roadmap, field guide, architecture and transparent evidence/reuse disclosures. Complete license/notices/provenance, reproducible builds, verified deployment target (current `CMakeLists.txt` sets macOS 12.0 before project; older runtime support still requires qualification), signed/notarized conventional AU, VST3 and standalone, each qualified separately; AUv3 if separately qualified. AUv3 containing app/extension packaging, entitlements, host discovery, multiple instances and IPC validation if included. Logic Pro, auval, a VST3-capable DAW and applicable pluginval/host validation, clean-machine install, explicit supported architectures. Host transport, bypass, rates/buffers, state, offline bounce, helper permissions and lifecycle. Live broadcast cannot be reproduced offline: the [offline-rendering contract](RECORDING-AND-RENDERING.md) defines the behaviour, and **successful real-time recording in Logic and Live is a release gate**. No hidden recording. **Freqlab's cloud build is mandatory for contest release files; GitHub is the mandatory public source channel and may supplement delivery subject to applicable terms, but locally built binaries cannot be uploaded as the Jam release.** Follow the [Freqlab release plan](FREQLAB-RELEASE-PLAN.md), including FQ-0/FQ-1 December feasibility, FQ-2 checkpoint, approved clean tagged source, artifact identity and corresponding source, Developer ID signing/notarization, Freqlab Standard validation (not a substitute for our own gates), free listing assets and metadata. Treat the signed/notarized cloud output as a distinct candidate: retain build ID, source manifest, configuration, logs and hashes; qualify the exact downloadable artifacts, not just the local build. No independent binary fallback. FQ-3: verify actual Jam submission, downloadable version, source/demo links and timestamp after explicit owner publication authorization. Jan 25–31 remains contingency, not the first attempt at distribution.

## P8 — Three-minute performance film (Jan 24)

Fennesz-inspired intimate performance, not feature checklist. Show qualifying plugin in DAW; standalone may also appear. Use only qualified features and audio/visual material with promotional rights; own temporary live stream with original/cleared content is an option.

| Time | Scene |
| --- | --- |
| 0:00–0:20 | The world is already playing: broadcast becomes musical |
| 0:20–0:50 | Tune and transform: detune, hop, static |
| 0:50–1:20 | Discover: patch and shape sound |
| 1:20–1:50 | Connect the physical world: EARSHOT and phone if qualified |
| 1:50–2:45 | Play: compelling music |
| 2:45–3:00 | Let go: decay, logo |

## After submission — retrospective and operational improvements

Owner, 2026-12-01. After the January 31 submission and before new feature work: a post-project retrospective of how the instrument was made (what the evidence, qualification, integration and coordination practices got right and wrong, with their records), and the improvements it points to in the development tooling and agent procedures. It changes no product scope.

## Scope and decision gates

Essential: distinctive voice (Rings as the resonator, three selectable models, with DISSOLVE), explicit RECEIVE, worldwide searchable station catalog, six user-configurable station presets, two independent live receivers maximum, live tuner/static/detune, semi-modular audio, CV and gate/trigger patching with modulation of every musically meaningful control, **two independent Tapestry DRIFT-derived modulation generators** (2026-12-01), the four-channel patchable mixer with auxiliary routing, independent depth, the ROOM section (filter, delay, reverb), EARSHOT (the microphone source), MIDI, polished original UI/display, safe feedback/recovery, configuration persistence, signed/notarized contest-eligible plugin, planned macOS AUv2 and VST3 release formats, public corresponding source, demo and confirmed free Freqlab Jam entry.

High: tiny Tapestry-derived LOOP with volatile capture/chop/mangle, the Korupt port and its musical audition, selected AFTERIMAGE candidates and Wyrd's activation/excitation and TOUCH (desirable, not guaranteed inclusions), FIELD with FIELD NOISE, MOTION, feedback routing beyond the mixer, follower/gate, SENSE, environmental hop, iPhone bridge, ATMOSPHERE, AUv3 feasibility and additional qualified macOS format.

Stretch: globe/map catalog exploration, custom phone companion, advanced spectral processing, general clock routing. Post-contest: Windows, iPadOS/mobile AUv3, broader sensing, external SDR/pickups and hardware; research only: persistent deterministic source replay ([note](RECORDING-AND-RENDERING.md#future-research-not-contest-scope)). Out of scope: an internal performance recorder.

Critical risks: unproven musical voice, licensing/provenance, plugin service lifecycle, complex interface, holidays and audition availability, broadcaster terms, signing/packaging and mandatory Freqlab cloud compatibility/validation (especially archive build identity, pinned dependencies, helper packaging and time to submission). Keep work staged in draft PRs. Review at each listening gate; no unsupported pass, no merge/release without approval. Roadmap is living planning direction, not a claim of finished capabilities.

# WILDBAND — Product Roadmap

**Version 1.4 | 2026-11-27, reconciled 2026-11-30; same day: ROOM is the filter, delay and reverb section and essential ([direction](ROOM-SECTION.md)), production UI waits for feature completeness (P4). Owner's review of v1.4, same day: EARSHOT, FIELD, MOTION, DRIFT, TOUCH and the P4 schedule decided | Owner-agreed planning direction.** Candidate implementations, DSP choices, design and release gates still require evidence. Rings is the owner's chosen resonator (implementation pending); includes ATMOSPHERE and macOS AUv3 feasibility. The reconciliation records decisions and status; milestones P0–P8 and their dates are unchanged, and no gate is passed by it.

**Play the world. The world is your oscillator.**

## Product principles

The [Instrument Design & Experience Manifesto](INSTRUMENT-DESIGN-MANIFESTO.md) governs the roadmap. WILDBAND is one cohesive semi-modular instrument, not an empty rack or collection of effects. WORLD (live broadcasts and surroundings), SOUND (distinctive voice), DISCOVERY (meaningful patching), PLAY (tactile musical agency). The favorite guitar test: does the musician return simply to play?

Compelling normalled sound first; patching opens deeper possibilities. Real external conditions must have audible, useful influence. Save the instrument, not the performance: no full-performance recording, sample library, timeline or audio export. The sole deliberate capture exception is LOOP: a tiny explicitly captured, RAM-only fragment for live manipulation, never saved with a patch. No mandatory peripheral, cloud account or location permission.

## Schedule and contest requirements

[Official Plugin Jam rules](https://www.theaudioprogrammer.com/events/plugin-jam-rules), verified November 27: register and submit via Freqlab by **January 31, 2027, 11:59 pm Pacific Time**. Working signed AU, VST3 or CLAP on Mac and/or Windows; notarized on Mac; public GitHub repository with OSI-approved license; demo of at most three minutes on YouTube/Vimeo; disclose reused code and license/credit third-party material. Developer accounts are needed for signing. Standalone alone is not eligible. Recheck rules, marketplace and supported upload formats before delivery. Finale February 12.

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

**Musical selection settled; implementation and technical validation pending.** The owner auditioned all three models and replaced the original resonator with Rings. The original leaves the production DSP and the user interface: one production resonator, not two. All three models (modal, sympathetic strings, inharmonic string) are selectable, through an intuitive selector and a persistent, host-automatable parameter. DISSOLVE is retained and its interaction with the resonator is a priority. Patch connections, modulation destinations, parameters and session state are reconciled with it, and the architecture documentation, acceptance criteria and test plans follow.

It needs its own reviewed implementation plan before any code. That plan covers sample-rate adaptation (upstream assumes 48 kHz), per-instance random state (`stmlib::Random` is shared between instances: a data race, [details](p1/RINGS-EXPERIMENT.md)), realtime safety, parameter compatibility (the AU order of the first ten is frozen; a new parameter takes version hint 2 or higher) and the interaction with DISSOLVE.

Original MIT-licensed upstream DSP with required notices and pinned dependencies; no private TALORA code beyond authorization. [Upstream Rings](https://github.com/pichenettes/eurorack/tree/master/rings), [manual](https://pichenettes.github.io/mutable-instruments-documentation/modules/rings/manual/), [open source](https://pichenettes.github.io/mutable-instruments-documentation/modules/rings/open_source/). Still to be established: external and internal excitation, curated pitch, structure, brightness, damping, position and possible polyphony, resampling and latency, strum/exciter semantics, output/stereo mapping, parameter smoothing, tail preservation, CPU and safety, against the upstream reference and with WORLD modulation. Reuse the DSP, not the virtual hardware module, branding or panel.

### STRIKE (heard and useful; not qualified)

**Owner's R6 listening, 2026-11-30: positive.** The effect of STRIKE is now clearly heard. **Rings' own pluck is the preferred excitation;** the noise burst is comparatively bright, the pluck has a more analog-like character. It is retained and refined in R7. Technical qualification and parameter semantics stay open, and the earlier quantitative criteria are not thereby met.
The three response candidates (Held, Fast, Organic) remain unaccepted; Held stays only because it is the default. Wyrd's activation/excitation is a desirable complementary performance concept, not a replacement; no additional sound engine without evidence and approval.

| Candidate | Musical intent | Constraints |
| --- | --- | --- |
| P1-A Korupt | CMOS/PLL tracking, subharmonics, nonlinear corruption | A candidate, not a commitment. Rack-free equivalents, rights review, aliasing/lock/cost checks; waits for the owner's hearing of its renders and of the original module; [issue #2](https://github.com/shortwavlabs/wildband/issues/2) open; no production integration during P1-R; before any, RP-21, accepted and frozen 2026-11-30: unwanted audible-band conversion products at most −90 dB at default drive and −80 dB at maximum reachable drive, against band-limited references, in the connected path as well as alone |
| P1-B AFTERIMAGE | Rolling granular delay, TRACE-to-CLOUD DISSOLVE | WILDBAND's own Dissolve is **musically accepted and retained by the owner**, particularly in combination with a resonator; its places around Rings were auditioned at P1-R's R6 (half before and half after preferred, the others kept). No IMPRINT/freeze/capture; overwrite temporary DSP history; broadband/filter-first; previous realtime gates unresolved; [research](AFTERIMAGE-DSP-REUSE.md) |
| P1-C ROOM (**essential**) | Filter, delay and reverb: the atmospheric audio section. Wyrd's time/filter and ambient reverb are investigated first | After P1-R; qualification, then audition; if they fail, ROOM is built from simpler parts; [direction and steps](ROOM-SECTION.md), [research](WYRD-REUSE-RESEARCH.md) |
| P1-C2 Wyrd activation/excitation, TOUCH | Additional performance features | Desirable; schedule and musical usefulness permitting |
| P1-L LOOP (Tapestry) | Short volatile radio fragments, chop, reverse and granular microsound | **Protected** high priority; proposed 8 s cap, fixed capacity, no saved reels; [technical research](TAPESTRY-LOOPER-RESEARCH.md) |
| P1-D Drift | Organic random CV motion | CV only, not external randomness; Vult audit; resolve DRIFT naming clash; [research](FIELD-KIT-INSPIRED-UTILITIES.md) |

Common listening harness, lawful comparable speech/music/percussion/noise/silence/static, matched levels, actual WORLD route enabled/disabled. Separate numerical, realtime, safety and owner preference evidence. No audio-thread allocation, blocking or network. Test worst-case callbacks, sample rates/buffers, stereo/mono, feedback, aliasing, resets and PANIC. No unnecessary FFT path. Rights issues block affected ports, not independent experiments.

P1-L is a parallel playable source fed by radio; audition a small Tapestry-derived loop before committing to separate granular engines. Compare with continuous AFTERIMAGE DISSOLVE and share qualified primitives if useful. Preserve live radio and completed loop across retunes; choose final controls before Blender geometry.

P1-E possible normalled path: RADIO/TUNER → excitation/resonance/corruption → dissolution → ROOM → stereo output. WORLD/DRIFT/TOUCH/MIDI modulate selected stages. Not a locked topology. Each algorithm earns its place; do not ship every candidate or expose branded modules just because they exist. ROOM's functions are settled, its implementation is not.

**Status 2026-11-30:** musically, the owner has chosen Rings as the resonator and accepted DISSOLVE, particularly in combination with a resonator. Neither is implemented in the production instrument or technically qualified; no other candidate is accepted. **R6 listening, 2026-11-30: musical evaluation PASS** (a musical acceptance, not a technical one): all three models accepted, **modal the default**; DISSOLVE's places all valuable and kept, **half before and half after Rings the provisional preferred normalled topology**, subject to gain staging, performance qualification and routing design; Rings' own pluck for STRIKE; model-switch tails accepted; STEP OVER preferred at the modal centre, with RP-19 open and the upstream treatment not discarded. How the other places are expressed is for the patch field (P2), not for more panel controls.

**Exit:** recognizable voice, intentional contrasting textures, meaningful environmental influence, owner preference over generic processing, realtime/safety qualification. Stabilize primary control contract.

## P2 — Semi-modular patching (Dec 24)

| Capability | Priority |
| --- | --- |
| Normalled path, typed audio/CV, output fan-out, independent signed depth, COUPLE | Essential |
| Curated audio routing between processors | Essential |
| **Four-channel patchable audio mixer** (KOMA Field Kit-inspired; owner, 2026-11-30) | **Essential** |
| CV mixing, bounded feedback routing (qualified under RP-21 too, with the loop settled and at its longest registered decay) | High |
| Adjustable envelope follower/gate | High |
| Undo/recovery and clear valid socket affordances | High |
| LOOP audio routes, signed CV and bounded slice/retrigger events | High |
| General clock/trigger routing | Stretch |

[TALORA-inspired/Field Kit research](FIELD-KIT-INSPIRED-UTILITIES.md). Independent depths multiply source before destination-specific mapping; smooth, clamp, unavailable source neutral. Extend one-input policy only with tested mixer/fan-in. Explicit delayed bounded feedback cycles, reliable PANIC, coherent nonblocking snapshots. Compact selected-cable DEPTH rather than bank of knobs. Owner (2026-11-30): patching is promising and worth developing further. Per-cable DEPTH: the prototype interaction is acceptable for demo purposes; its musical effect is not auditioned and nothing is qualified ([record](p0/DEPTH-INTERACTION.md)). Production interaction: P4.

DISSOLVE's selected default topology should not unnecessarily restrict future semi-modular routing (review, 2026-11-30). Proposed for the control-contract review, not decided: the place chosen at P1-R's R6 listening is a normalled path whose joints (into DISSOLVE, DISSOLVE into the resonator, the resonator into the mix and ROOM) a cable may break.

**The mixer** ([requirements](FIELD-KIT-INSPIRED-UTILITIES.md)): four independently controllable audio channels, patchable inputs, MIDI-mappable levels, auxiliary send/return routing. RADIO A, RADIO B, LOOP and FIELD NOISE are the provisional normalled sources; any processor output may be patched into any channel. Bounded feedback, internal headroom, anti-click routing and the PANIC guarantees are kept, and the safety clip stays a last protection. It is also what feeds two receivers into one input (P3). It does not interrupt P1-R, and it starts no production UI work.

**Exit:** meaningful playable patches, visible cause/effect, recovery, safe live routing.

## P3 — WORLD (Dec 31)

### RADIO
Essential worldwide searchable station catalog (Radio Browser first), per-patch/set up to six ordered user-selected stations including manual URLs, two independently tunable receivers A/B (B off by default), preset buttons/NEXT/PREV, MIDI navigation, off-centre degradation, adjustable synthesized static during actual deliberate buffering, broadcast envelope/transients. Strict maximum two simultaneous stream sessions per instrument including previews/retunes; no six-stream prebuffer. Separate A/B audio and modulation, mixer/cross-routing; saved sets work independently of catalog availability. See [Worldwide radio catalog and sets](WORLD-RADIO-CATALOG.md). **Each receiver connects only after its own explicit RECEIVE (A, B)**, off by default and never restored. Static excites patch, preserves tails, no artificial delay or endless hiss, truthful failure status. Owner (2026-11-30): the static is accepted and should vary in a more organic, randomised way. Distinguish broadcast-only features from combined tuner activity. High: manual random HOP, rate-limited patchable station-hop trigger (ROOM hit, etc.), prevent synthetic-static trigger loops. Stretch: clock hopping; globe/map discovery and additional providers are optional/future. Prebuffering must never exceed two live sessions. [Tuner research](RADIO-TUNER-PERFORMANCE.md).

### EARSHOT: the microphone-derived source (today labelled ROOM)
Named by the owner, 2026-11-30, so that ROOM can be the audio section ([terminology](ROOM-SECTION.md)); port IDs, saved patches, settings and the helper's bundle identity keep theirs. It names the microphone in use and shows the permission status explicitly. Owner (2026-11-30): accepted as an additional modulation source; the physical checks below are not reported. Essential opt-in LEVEL/HITS/BRIGHTNESS, no raw monitoring by default, sensitivity and useful response. Audition clap/speech/taps on headphones; stale/denied/off neutral, playback uninterrupted. Helper lifecycle/signing and plugin permissions release concerns.

### SENSE
High: calibration, gain, offset/baseline, polarity, smoothing, threshold/event extraction; complements per-route depth, avoid duplicate controls. Source freshness and safe neutral.

### FIELD: the iPhone magnetometer
Two independent functions (owner, 2026-11-30; [detail](PHONE-WORLD-BRIDGE.md)): patchable **modulation** (strength, axes, changes), and **FIELD NOISE**, a patchable synthesized audio/noise output driven by the measurements, as an atmospheric layer into ROOM and optionally an excitation for Rings or other modules. Calibration, sensitivity, audio level, stale behaviour, bounded output. It is magnetic field sonification, not electromagnetic audio capture, and is never presented as that.

### MOTION
iPhone acceleration, rotation and tilt stay patchable modulation sources.

### DRIFT
Organic, internally generated random modulation, as a complement to genuine environmental inputs and labelled as internal. (The DRIFT knob's own name clash stays open, P1-D.)

### iPhone WORLD bridge
High priority; carries FIELD and MOTION. PROBE observes conditions; GESTURE makes phone a physical controller. Magnetometer field change (not RF), acceleration, rotation and relative tilt. Pressure stretch. Validate existing sensor-to-OSC sender on trusted LAN, then narrow receiver, musical mappings, latency/jitter/loss and stale behavior. Production explicit authenticated pairing, consent, bounded validation, background/lock handling, no cloud or tracking. Dedicated Swift companion stretch, App Store not contest dependency. [Phone research](PHONE-WORLD-BRIDGE.md).

### ATMOSPHERE
High priority. Live weather as patchable modulation, with independently selectable worldwide locations. ELSEWHERE manual city entry first, with geocoding and city/region/country disambiguation. HERE optional approximate location via Core Location only with explicit consent and host-safe behavior. Weather location need not match radio or performer's surroundings. No IP tracking requirement. Save selected location configuration, not history.

Candidate [Open-Meteo](https://open-meteo.com/), [geocoding](https://open-meteo.com/en/docs/geocoding-api), [terms](https://open-meteo.com/en/terms), [pricing](https://open-meteo.com/en/pricing). Verify hosted service eligibility (free non-commercial tier), quotas, data/geocoding attribution and terms separately. Provider adapter; lawful alternate/provider configuration if needed; no embedded secrets. Candidate patchable outputs temperature, wind/gusts, humidity, pressure, cloud cover, precipitation and day/night. Example mappings wind→grains, pressure→pitch, humidity→space, temperature→tone; no hardcoded mappings. Poll off callback roughly 10–15 min subject to actual update cadence and quota; deduplicate/cache, timestamp, smooth between valid samples, stale neutral ramp, backoff, display source/location/units/freshness/attribution. Forecast/model values not direct local measurements. No fake live data. Offline and malformed data tests; no core playback dependence.

### Other WORLD
Ambient light/BLE RSSI/Wi-Fi research/post-contest; external induction/contact pickup and SDR future. Never equate wireless metadata/magnetometer with raw RF.

**Exit:** aim for EARSHOT (the microphone source) and iPhone as two physical-world influences beyond radio, ATMOSPHERE slow modulation; prove audible enabled/disabled effects. If phone blocked, consider EARSHOT and weather and record gap. Cut optional scope if needed.

## P4 — Industrial design and UX (Jan 7–13, after feature completeness and the control-contract review)

**Order (owner, 2026-11-30).** All production UI design, Blender asset creation and visual refinement wait until the DSP, the modulation sources, the routing architecture and the selected functionality are feature complete. No Blender exploration runs beside DSP development. Until then:

- The Soviet-inspired direction below is established. The selected concept references are preserved (they are not in this repository); no further visual exploration and no production rendering starts.
- A functional temporary UI is maintained for development, testing and owner auditions. New functionality gets only the controls needed to operate and evaluate it.
- **Control-contract review, before any production UI work:** module boundaries, parameters, ranges, patch sockets, performance controls, displays and interaction requirements, finalized in one document. Entry: feature complete, and the parameter and port lists of the running build. Exit: the owner's agreement. Production geometry, assets and layout follow it.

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

Candidate sections TUNER, WORLD, RESONANCE/CORRUPTION, DISSOLVE, ROOM, TOUCH, LOOP, PATCH FIELD. Final set follows sonic evidence; ROOM (filter, delay, reverb) is in it. **ROOM requirements:** one recognisable section after the voice, with its filter, delay and reverb distinguishable by touch and by label; its feedback visible and its recovery (PANIC) within reach; sockets for what the review makes patchable. **WORLD requirements:** RADIO, EARSHOT (the microphone source), FIELD, MOTION and ATMOSPHERE read as sources, never as processing; DRIFT reads as internal. FIELD NOISE is labelled a sonification. The microphone's permission and activity appear only there: nothing in ROOM may suggest that it processes the microphone. Immediate gratification, progressive discovery, visible signal flow, productive accidents, easy recovery. Signature original compact illuminated segmented/icon display: real tune/lock/connection, microphone identity and permission, microphone/phone/weather activity, qualified DSP telemetry, MIDI, feedback. Optional responsive character only if meaningful; no fabricated telemetry or safety obstruction.

Blender static enclosure, textures, filmstrips, glass, illumination/shadows; JUCE dynamic labels, controls, cables, hit testing, animation, MIDI, accessibility/scaling. Functional prototype first, no final geometry before stable control set. No realtime 3D. Test laptop sizing, Retina, keyboard, contrast/non-color cues, reduced motion and CPU.

## P5 — Performance and refinement (Jan 14)

Essential MIDI learn, navigation, saved maps, actual hardware testing (Launch Control XL, BeatStep, Keystep). High: TOUCH, stable MIDI mapping of connection depth. Stretch: footswitch, MIDI clock. Mouse equally usable. Persist only six-slot set references and independent A/B selections, controls, routes/depth, MIDI and generic source settings, not captured LOOP audio, recordings, sensor history or delay contents. Restore LOOP empty; configuration only. Restore gracefully, no unsolicited permission or network surprise.

**MIDI qualification of RECEIVE (release requirements from the PR #19 review; not blockers for the development prototype):**

- LEARN must not activate RECEIVE during the learning gesture. Today only the message that teaches the control is suppressed.
- Nudging a restored mapped fader that already rests above the activation threshold must not authorise RECEIVE. Today a controller the plugin has not received yet counts as having been at zero.
- Deliberate later button presses must work reliably, including the first.
- An explicit policy for mapped MIDI delivered through recorded DAW playback.
- Offline transitions and authorisation behaviour qualified in actual hosts.

Two owner 15-minute sessions, matched ENGINE/DRY/REFERENCE, MIDI and EARSHOT evidence, unfamiliar musicians if feasible. First minute compelling sound, understandable tuner/patch, meaningful WORLD causality, contrasting states, recovery, voluntary return. Separate subjective and technical verdicts.

**Hard feature and control-contract freeze January 14.** Fixes, musical tuning, usability and release only afterward. Limited completion of the production UI after it is permitted if needed (owner, 2026-11-30); that authorizes no new DSP, no new feature and no change to the frozen control contract.

## P6 — Field Guide (Jan 21)

Illustrated creative experiments rather than dry parameter reference: quick start, tuner, patch/depth, WORLD, MIDI, safety/recovery. Recipes only if supported: Between Stations, Ghost Conversation, Magnetic Cloud, Room Creature, Weathering, Broken Transmission, Self-Exciting Radio, Two Stations Arguing, Caught Transmission (short loop against retuned radio). No prerecorded outcomes.

## P7 — Release qualification (Jan 21–24)

Public README with screenshots/video, manifesto, roadmap, field guide, architecture and transparent evidence/reuse disclosures. Complete license/notices/provenance, reproducible builds, a correct deployment target (today `CMakeLists.txt` sets macOS 12.0 too late to take effect, so builds require the macOS of the machine that built them), signed/notarized conventional AU, VST3 and standalone, each qualified separately; AUv3 if separately qualified. AUv3 containing app/extension packaging, entitlements, host discovery, multiple instances and IPC validation if included. Logic Pro, auval, a VST3-capable DAW and applicable pluginval/host validation, clean-machine install, explicit supported architectures. Host transport, bypass, rates/buffers, state, offline bounce, helper permissions and lifecycle. Live broadcast cannot reproduce identically offline; define behavior. No hidden recording. Verify Freqlab build/upload and signing early.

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

## Scope and decision gates

Essential: distinctive voice (Rings as the resonator, three selectable models, with DISSOLVE), explicit RECEIVE, worldwide station catalog, six-slot sets, two independent live receivers maximum, live tuner/static/detune, semi-modular audio/CV, the four-channel patchable mixer, independent depth, the ROOM section (filter, delay, reverb), EARSHOT (the microphone source), MIDI, polished original UI/display, safe feedback/recovery, configuration persistence, signed/notarized contest-eligible plugin, planned macOS AUv2 and VST3 release formats, source and demo.

High: tiny Tapestry-derived LOOP with volatile capture/chop/mangle, selected Korupt/AFTERIMAGE/Drift candidates and Wyrd's activation/excitation and TOUCH (desirable, not guaranteed inclusions), FIELD with FIELD NOISE, MOTION, feedback routing beyond the mixer, follower/gate, SENSE, environmental hop, iPhone bridge, ATMOSPHERE, AUv3 feasibility and additional qualified macOS format.

Stretch: globe/map catalog exploration, custom phone companion, advanced spectral processing, general clock/trigger. Post-contest: Windows, iPadOS/mobile AUv3, broader sensing, external SDR/pickups and hardware.

Critical risks: unproven musical voice, licensing/provenance, plugin service lifecycle, complex interface, holidays and audition availability, broadcaster terms and signing/packaging. Keep work staged in draft PRs. Review at each listening gate; no unsupported pass, no merge/release without approval. Roadmap is living planning direction, not a claim of finished capabilities.

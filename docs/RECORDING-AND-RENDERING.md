# WILDBAND — Live sources, recording and offline rendering

**Status:** owner's amendment of 2026-12-01 (registered requirements, not a pass). What is implemented today is in **Now** below; the rest is required work for P2–P7. No gate is passed by this document.

## Principle

WILDBAND is a live instrument. Its sources are broadcasts and surroundings happening now, so **capture the performance, rather than reconstruct the performance**. A performance is kept by recording it in real time in the host. Once it is recorded, the host's ordinary offline tools (bounce, export, freeze) work on that audio.

WILDBAND does not reconstruct a performance offline, and it has no internal recorder. It must not evolve into a DAW, a sample-management application or a performance-recording workstation. ([Product principles](ROADMAP.md#product-principles): save the instrument, not the performance.)

## Requirements

| Requirement | Priority | Where |
|---|---|---|
| Reliable real-time DAW recording | **Essential; release gate** | P2 contract, P5 host qualification, P7 gate |
| Logic Realtime bounce compatibility | Qualify and document its limitations | P5, P6 |
| Live internal recording and resampling | **Essential supported workflow** | P5, P6 |
| Offline-rendering status (in the interface) | **Essential** | P4 (minimal development status allowed before) |
| Automatic real-time rendering negotiation | Investigation | Below; P2/P5 |
| Offline processing of self-contained patches | Required qualification | P2, P5 |
| Recovery after offline rendering | Required qualification | P2, P5 |
| Internal performance recorder | **Out of scope** | — |
| Persistent deterministic source replay | Future research (not contest scope) | — |

**Release gate:** successful real-time recording in Logic Pro and in Ableton Live, as below. It must be demonstrated before release qualification.

## Real-time recording (what must be qualified)

In each host, the recorded audio must contain the continuous performance: radio, retunes, patching and MIDI as played, without gaps, dropouts or silence the player did not make. Once captured, it must be usable in offline exports like any other audio.

| Host | Workflows to qualify |
|---|---|
| Logic Pro | An explicit **Realtime** bounce (File > Bounce > Project or Section, Mode: Realtime) from the Stereo Output. Internal bus routing of WILDBAND's channel to an audio track, recorded. Recording automation, MIDI and live interaction during the take. |
| Ableton Live | Recording WILDBAND onto another audio track. Post-FX routing, and resampling (an audio track with "Audio From: Resampling", armed). Recording automation, MIDI and live interaction during the take. |

These use the host's own routing and recording; WILDBAND adds nothing for them.

## Offline rendering: the contract

Offline rendering (Logic's offline bounces and Bounce in Place, Live's export and freeze, any host that renders faster or slower than real time) must **never**:

- authorize the network;
- request a microphone or sensor permission;
- start external acquisition;
- block the audio thread;
- invent future input;
- silently substitute prerecorded material.

**Per source.** Live external sources are suspended (their input is silent or neutral). Internal sources render as they play.

| Source | Kind | Offline |
|---|---|---|
| RADIO A, RADIO B | Live, external (network) | Suspended: no connection is made and none is kept; the input is silent. RECEIVE is never granted offline. A RECEIVE already given stays given (suspended, not revoked) and resumes when real-time processing returns. |
| EARSHOT (the microphone source) | Live, external (microphone) | Suspended: no capture and no permission request; neutral. |
| ATMOSPHERE | Live, external (weather data) | Suspended: no fetch; neutral, as any unavailable source. |
| FIELD | Live, external (the iPhone's magnetometer) | Suspended: no bridge activity; neutral. |
| FIELD NOISE | A sonification of FIELD | Follows FIELD: silent while FIELD is suspended. |
| MOTION | Live, external (the iPhone's motion) | Suspended; neutral. |
| DRIFT ×2, STRIKE, Rings, DISSOLVE, ROOM, the mixer, tuner static | Internal | Render as they play. A self-contained patch is offline-capable. |
| LOOP | Internal, volatile | Plays what this instance holds. Its contents are never made persistent, so an instance created for a render starts empty. |

**Tails.** The plug-in reports a 10 s tail. A render's tail must behave predictably: what rings rings out, and nothing new arrives from a suspended source.

**Recovery.** After an offline render, real-time processing resumes the sources that were authorized. A suspended source resumes without a new gesture. A revoked one (by RECEIVE off, a restore, PANIC or destruction) stays off. Recovery is qualified per host.

**Now (the P1-R candidate, plug-ins).**

- RADIO is the only external source. It follows this contract: RECEIVE gives no network offline, and the receiver reconnects when the host processes in real time again (RX-10..RX-31, `docs/p1/PLUGIN-RECEIVE.md`).
- In Logic, an offline bounce of a project in which only the radio sounds is therefore silent. That is expected, and is the limitation this document records.
- The other WORLD sources are not implemented in the plug-ins yet.

## Offline-rendering status (interface requirement)

The interface must make plain which of these states the receivers, and the other live sources, are in. It does so without modals or repeated notifications:

- RECEIVE off;
- connecting or buffering;
- active;
- suspended by the host (the host stopped calling the plug-in);
- **offline rendering**;
- unavailable or stale source.

Example wording for the offline state: "OFFLINE RENDER / Live sources suspended. / Record in real time to capture live input."

Production design is P4's (after the control-contract review). Until then, a minimal development status is allowed. The temporary plug-in panel's status line already names RECEIVE off, waiting for the host, and the receiver's state.

## Host negotiation (investigation, timeboxed)

**Question:** can WILDBAND ask a host to render in real time, does a host create a new instance for a real-time bounce, and how does RECEIVE behave there? This is research, not a mechanism. Plug-in-format wrappers are not modified, and no host-specific workaround is added, without review. A mechanism is not assumed to work because a specification mentions it.

**Documented (read 2026-12-01, not measured).** Search scope, all of it:
- the pinned JUCE 9.0.5 tree (commit `d60b7a7803`): its AU, AUv3 and VST3 wrappers, and the VST3 SDK interfaces bundled with it (`ivstaudioprocessor.h`, `ivstcomponent.h`);
- Apple's Logic Pro guide, Ableton's help and the JUCE forum;
- four web searches.

"Not found" means not found there; it is not proof of absence.

- **Audio Unit.**
  - The host tells the plug-in that it renders offline: `kAudioUnitProperty_OfflineRender`, and `renderingOffline` for AUv3.
  - Both are set by the host. No plug-in-to-host property declaring "requires real time" was found in Apple's documentation.
  - JUCE's AU wrapper (`juce_audio_plugin_client_AU_1.mm`) answers that property, and its AUv3 wrapper `setRenderingOffline`. Both map it to `setNonRealtime()`, so the plug-in reads it as `isNonRealtime()`. Neither wrapper offers anything the other way.
- **VST3.**
  - The host sets `ProcessSetup::processMode` (kRealtime, kPrefetch, kOffline) through `setupProcessing`. Again host to plug-in; no declaration the other way was found.
  - JUCE's VST3 wrapper sets `isNonRealtime()` from `processMode == kOffline`, both at `setupProcessing` and on every `process` call.
  - In the bundled interfaces the process mode is something the host supplies. Nothing there lets a plug-in ask for a mode.
- **Logic Pro.**
  - Bounce Project or Section has Automatic, Offline and Realtime modes. Automatic chooses real time "depending on whether channels contain plug-ins requiring a realtime bounce".
  - Apple names external instruments, the I/O plug-in, external inserts, MIDI tracks and inputs. Nothing found says how a third-party Audio Unit could be one of them.
  - Bounce in Place is offline for internal sources.
- **Ableton Live.**
  - Export renders "as quickly as possible". Ableton's documented ways to render in real time are an External Audio Effect on a spare track, or resampling the set to an audio track.
  - A JUCE forum report (2021, not verified on current Live) says Live's VST3 hosting does not tell plug-ins that an export is offline: processMode stays kRealtime. If that is still so, WILDBAND cannot tell a Live export from real time. With RECEIVE on, the radio would then be read faster than it arrives, and the export would hold gaps rather than silence.
  - The owner's Live export in the P1-R host test (`docs/p1/HOST-OWNER-TEST.md`, row 12: the DISSOLVE tail, then silence) does not settle which of the two happened.

**To measure (P2/P5 host qualification, owner's host time; development build only, after review):**

1. What `isNonRealtime()` reports during Live's export (VST3) and Logic's offline and real-time bounces (AU).
2. Whether either host creates a new instance for a bounce or export: a log of instance creation and prepare/release in a development build.
3. What a real-time bounce records with RECEIVE on, and whether the receiver stays connected through it.

## Future research (not contest scope)

**Deterministic source replay:** recording a source's input, such as a broadcast, so that a later offline render reproduces it. It is recorded here as a possible future feature and is not to be implemented. It would make WILDBAND store performances, which the product principles exclude for this release.

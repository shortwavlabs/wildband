# WILDBAND — RECEIVE in the standalone (registered 2026-12-04, before the change)

**The owner's request (2026-12-04):** standalone RECEIVE parity in the next development candidate, the KORUPT audition candidate. "The radio is an optional sound source, not a prerequisite for using WILDBAND." It is carried forward to the second receiver and the future world radio directory, where **browsing the directory and receiving a stream stay distinct activities**. No separate milestone or qualification campaign: focused regression tests.

**Before this change** the standalone connected on its own: at start-up (the saved station), on every station gesture (a station on the dial, PREVIOUS, NEXT, a preset, a new address) and when TUNE rested on another station. After PANIC, a station gesture brought the radio back ([PANIC-INSTRUMENT.md](PANIC-INSTRUMENT.md), IR7). That rule is superseded here.

## Requirements

| | Requirement |
|---|---|
| SR-01 | **The plug-ins' authorization, shared.** The standalone uses the same classes as the AU and VST3 ([PLUGIN-RECEIVE.md](PLUGIN-RECEIVE.md), `src/ReceiverControl.h`): `ReceiverControl` (authorization, separate from whether audio is running), `ReceiveRequests` (MIDI presses and PANIC, ordered, lock-free) and `ReceiveMapping` (the learnt control). The scan of a MIDI message for RECEIVE (LEARN, a press of the mapped control rising through 64 or its note, CC 120) moves from `Plugin.cpp` into that header, unchanged, and both formats call it |
| SR-02 | **Off at start-up**, whatever the settings hold. RECEIVE is never saved or restored. Its learnt MIDI control is configuration and is saved (`receiveCc`, `receiveNote`, read strictly as the plug-ins read theirs, MT-7 to MT-9) |
| SR-03 | **No connection without RECEIVE:** not at start-up, nor when settings are restored, a station is selected (dial, PREVIOUS, NEXT, presets, their MIDI actions, a new address), TUNE moves or rests, or ordinary MIDI arrives (notes, controllers, mapped knobs and actions) |
| SR-04 | **Station selection and configuration stay available without connecting.** What is selected is shown and is what RECEIVE will play |
| SR-05 | **RECEIVE on connects** to the selected station (as the plug-ins: a resume, without tuner static). While it is on, a deliberate change of station retunes, with static, as before |
| SR-06 | **RECEIVE off disconnects** the stream at once |
| SR-07 | **PANIC revokes RECEIVE** (its button and CC 120). A later station gesture does not restore it; only RECEIVE does (its button or its learnt control). Everything else of IR7 stands: LOCAL held until LOCAL, MIC off, ROOM emptied |
| SR-08 | **The rest of the instrument needs no radio:** LOCAL and every other module play with RECEIVE off and no network |
| SR-09 | **Unchanged:** RECEIVE's MIDI LEARN (a button beside RECEIVE, as in the plug-ins), the plug-ins' behaviour, and real-time safety: the MIDI and audio threads only count and publish; the network is touched from the message thread |
| SR-10 | **Saying why it is silent.** With RECEIVE off and the radio patched into the resonator, the status and the hint say that RECEIVE is off and LOCAL plays without it |

**Test aid:** `--receive` on the command line turns RECEIVE on at start-up, for the measuring and logging harnesses (`--measure`, `--log`, `--nav-test`). It is an explicit grant by whoever launches the app, never a setting.

**Carried forward (registered, not built):** the second receiver uses its own authorization (`ReceiverControl` already holds two). The world radio directory may be browsed and searched with every receiver off: choosing an entry selects it, as a station does here, and never connects.

## Tests (registered before the change)

In `tools/SettingsCheck.cpp`, which runs the real `MainComponent` on a settings profile of its own. Its stations point at a listener the test opens on 127.0.0.1, so a connection is seen as it is made and which station it asks for is known, with no outside network. Every "no connection" case is paired with a positive control in the same run, so the observation can see a connection when there is one.

| | Case | Passes when |
|---|---|---|
| SRT-01 | **Start-up:** with nothing saved, with the fixtures of earlier builds, and with a settings file that holds a `receive` key | RECEIVE off; no connection over 1.5 s with audio running (the receiver's steps run) |
| SRT-02 | **Settings restoration** of the RECEIVE mapping: saved, the app opened again | The mapping is back; RECEIVE off; no connection |
| SRT-03 | **Station navigation, RECEIVE off:** NEXT, PREVIOUS, a station picked on the dial, a preset and NEXT by MIDI, TUNE moved and rested, a new address | The selection follows each; no connection |
| SRT-04 | **Explicit authorization:** RECEIVE on | One connection, to the selected station, within 1 s |
| SRT-05 | **Disconnection:** RECEIVE off | The receiver idle at once; no connection over 1.5 s |
| SRT-06 | **PANIC** (button, then CC 120 through the MIDI input) while receiving; then NEXT, a dial pick, TUNE moved | RECEIVE off, idle, no connection over 1.5 s; then RECEIVE on connects |
| SRT-07 | **MIDI:** RECEIVE's LEARN, then the learnt control; notes, other controllers and a controller mapped to NEXT while off | The teaching message toggles nothing; each press toggles RECEIVE (and connects or disconnects); the rest connects nothing |
| SRT-08 | **Offline LOCAL:** LOCAL patched into IN, ROOM on, RECEIVE off; the stations point at the test's listener, which counts any attempt | The instrument's output is audible; no connection |

The plug-ins' RECEIVE and PANIC checks (`wildband_receive_check`, `wildband_panic_check`, RX-07 to RX-09) run again on the candidate. PI-07 (the standalone's PANIC path) is updated to SR-07: after PANIC a station gesture stays silent and idle, RECEIVE brings the radio back.

## Results (2026-12-04)

Evidence: [evidence/standalone-receive-srt.txt](evidence/standalone-receive-srt.txt).

| Run | Result |
|---|---|
| `wildband_settings_check` on `be257cb`'s source with the SRT tests added (then uncommitted; committed in `db4cef6`): the old standalone | **6 of 63 fail**: SRT-01 (4 of 4, one connection at start-up each), SRT-03 (8 connections over 7 gestures), SRT-08 (1 connection). SRT-02 and SRT-04 to SRT-07 need RECEIVE and are compiled out on that source |
| `wildband_settings_check` after | 79 of 79 |
| `tools/run_panic_check.sh` (PI-07 amended to SR-07; every group) | 193 of 193. After PANIC, by its button and by CC 120: silent and idle, RECEIVE off; then the radio patched into IN, TUNE moved and a station gesture: silent, 0 connections; then RECEIVE: the station heard |
| `wildband_receive_check`, `ctest` (RX-07 to RX-09 in `wildband_tests`) | 41 of 41; 10 of 10 |

**What changed.** `ReceiveMidi` (in `src/ReceiverControl.h`) is the MIDI scan both formats call; the plug-in's own copy is gone. `src/StandaloneReceiver.h` gives the standalone the plug-ins' `ReceiverControl`, `ReceiveRequests` and `ReceiveMapping`: it takes RECEIVE's messages and CC 120 on the MIDI thread (counting and publishing only) and decides on the message thread, at 30 Hz, whether to hold a connection. Every station gesture, TUNE's follow and the settings restore now only select. The window has RECEIVE, its LEARN and its mapping beside the address row; the status says RECEIVE OFF, and the hint says so when the radio is patched into IN. `Instrument` lost `radioHeld`, `panicStandalone()` and `tuneStation()`.

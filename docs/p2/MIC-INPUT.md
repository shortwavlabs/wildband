# WILDBAND — MIC's audio through its own helper (option B): registration

**Status:** registered before any code (2026-12-07). MI-03 reviewed (§5); the ring and the reader written, MI-01 to MI-04 passing (§6); the helper and the standalone's button not yet written. The owner's decision of 2026-12-07 on A18 ([ROUTING.md](ROUTING.md)): option B, a dedicated audio-input helper, separate from the Room helper; its own draft PR, so that the routing's audition is not held back.

**Unchanged:** the engine's part (A21: `Controls::mic`, `room.audio_out`, its fades, PANIC's hold); the Room helper (`WILDBAND Room.app`, its analysis and its permission); the instrument app's declarations (it declares no microphone use, so it can never cause the prompt: [EVIDENCE-LOG](../p0/EVIDENCE-LOG.md), "Microphone prompt at launch"); the AU and VST3 (no bus change, nothing handed to the engine).

## 1. What the owner asked for

- A dedicated helper for MIC's audio, separate from the Room helper.
- Explicit activation; off by default and after reopening; no microphone prompt at startup.
- Clear permission, device and connection status.
- Bounded, real-time-safe transport; sample-rate conversion and clock-drift handling.
- No undisclosed recording, persistence or network transmission.
- PANIC revokes it, and an explicit gesture is needed to resume.
- No AU or VST3 bus changes.

## 2. The design

**The helper, `WILDBAND Input.app`.** Its own bundle identifier and its own microphone declaration, beside `WILDBAND.app` as the Room helper is. Started by LaunchServices (`open -n -a`, as the Room helper, so that macOS holds the helper responsible for the microphone), only by MIC IN's press. Declaring microphone use, it is shown macOS's prompt when it first creates an IO proc ([EVIDENCE-LOG](../p0/EVIDENCE-LOG.md)), which it does only after the press. It opens the chosen input (or the system default) at that device's own rate, and writes what it captures into shared memory. It exits on SIGTERM, when the instrument is gone, or when the shared memory is no longer the instrument's.

**The transport.** The instrument creates a POSIX shared-memory object with a random name within macOS's 31-character limit (`/wb-` and 16 hex digits; `O_CREAT | O_EXCL`, mode 0600), sized at the press: a header and a ring of 32768 stereo frames (0.68 s at 48 kHz, 0.34 s at 96 kHz). It passes the name to the helper; the helper maps it and reports `mapped`, and the instrument then unlinks the name, so nothing outlives the two processes and no other process can open it. One writer (the helper's audio callback), one reader (the instrument's audio callback): positions are 64-bit counters, published with release and read with acquire stores; neither side locks, allocates or makes a system call in its callback. The header carries the helper's rate, its callbacks' count (liveness), the overruns it saw, and its last callback's buffer host time with its count of frames written then (a pair, read by the reader's servo: §6).

**Rate and drift.** The reader converts from the helper's rate to the instrument's with a variable-ratio interpolator. Its ratio is the nominal one times a correction from a slow servo that holds the ring's fill at a target: twice the larger of the two callbacks' sizes, plus a margin. The correction is clamped to ±1000 ppm. A fill outside its bounds (an underrun, or the writer too far ahead after a stall) is re-primed: the reader fades out over 5 ms, moves to the target fill, and fades in over 5 ms. These are counted and reported, never silent.

**The standalone.** A MIC IN button beside MIC (the Room helper's), off at every start, never saved. Its status line reads one of these:
- off;
- starting;
- macOS is asking;
- denied, with where to allow it;
- no input device;
- listening on DEVICE at RATE (never recorded or stored);
- stopped, with the reason.

**PANIC.** PANIC detaches the reader first: an atomic the audio callback reads at each block, after which it no longer touches the ring and says so. Then, off the audio thread, it sends SIGTERM to the helper, unmaps the shared memory once the callback has acknowledged (or the device has stopped), and sets MIC IN off; `Controls::mic`'s own hold (A21) keeps the engine silent until its control is seen off and on again. Nothing restarts it but a new press.

**What it never does.** The helper writes no file and opens no network socket except the loopback datagram that carries its status to the instrument (as the Room helper's). The audio exists only in the ring, which is overwritten as it goes.

## 3. Requirements and tests (registered before the code)

| | Requirement | Test |
|---|---|---|
| MI-01 | **The ring** is single-writer, single-reader, bounded; neither side allocates, locks or calls the system in its callback | A writer and a reader on two threads for 10^7 frames, with random block sizes: every frame read once, in order, or counted as lost; the reader's thread under the allocation counter (RT-13's): 0 |
| MI-02 | **Drift:** the fill stays bounded and the output's rate follows the instrument's | Simulated clocks, 10 minutes each: the writer at 44.1, 48 and 96 kHz, ±200 ppm, into the reader at 44.1, 48 and 96 kHz, blocks of 32 to 1024. After 10 s, no re-prime; the fill within ±25 % of its target; a 997 Hz input read at 997 Hz ± 0.01 % |
| MI-03 | **Quality:** the conversion adds little | A 997 Hz sine at −6 dBFS through each pair of rates, the servo settled: everything else at least 80 dB below it (20 Hz to 20 kHz) **Reviewed (§5): unchanged; MI-03b proposed, reported and not judged.** |
| MI-04 | **A stalled or missing writer** is silence, faded, and reported | The writer stopped mid-stream: the output reaches exact zero within 10 ms of the ring running dry, with no step above the input's own; the status reads stopped within 3 s |
| MI-05 | **Off by default, never saved, nothing without the gesture** | The standalone started, its settings saved and reopened: MIC IN off, no helper process; the settings file holds no MIC IN key |
| MI-06 | **PANIC revokes** | MIC IN on with a stand-in writer: PANIC detaches the reader before the ring is unmapped (a reader running every block through the PANIC, under a sanitizer, never reads unmapped memory), terminates the helper (its process gone within 1 s), unmaps the ring, sets MIC IN off; `room.audio_out` exactly zero from 25 ms; nothing returns until a new press |
| MI-07 | **Nothing persists** | Once the helper reports `mapped`, the name no longer opens (`shm_open` fails); the helper's source writes no file and opens no socket but the loopback one (read from the source) |
| MI-08 | **The instrument still declares no microphone use; the helper does** | The two bundles' Info.plist: `NSMicrophoneUsageDescription` in the helper's only; distinct bundle identifiers |
| MI-09 | **The plug-ins unchanged** | PluginCheck's bus and parameter checks as they stand; RT-01 exact |
| MI-10 | **By hand (the owner):** the prompt on the first press and not at start; Allow and Don't Allow; an interface's input at another rate than the output; unplugging the input while listening | The audition guide's rows |

**Not in scope:** the plug-ins' input, MIC IN in the hosts, recording, monitoring latency below the ring's target.

## 4. Order and resources

On `p2/mic-input`, from `p2/routing` after `auditions/p2-routing-2` was sealed (a draft PR of its own, stacked on #52): this registration; the ring and the reader with MI-01 to MI-04 (unit tests, no audio device); the helper and the standalone's button with MI-05 to MI-08; MI-10 in the audition guide. Local builds only, in `build/`. No new dependency.

## 5. MI-03 reviewed (2026-12-07, before the code)

**The owner's instruction (2026-12-07):** review MI-03's conversion-quality criterion against the intended use and a suitable reference before implementation; do not relax it in advance; MIC must not hold back the routing's candidate.

**The intended use.** MIC IN carries a live input (the room, a voice, an instrument) into the instrument as a patchable source (`room.audio_out`, A21 in [ROUTING.md](ROUTING.md)). There it drives Rings, KORUPT, LOOP and the mixer. Its content is broadband, up to the input device's own band. The modules after it are nonlinear and resonant, so a conversion product is not only heard: it is an inharmonic tone they can excite and sustain.

**What MI-03 measures.** One tone at AES17's test frequency, 997 Hz (it shares no simple ratio with the usual rates), at −6 dBFS: everything else at least 80 dB below it, 20 Hz to 20 kHz.

**The reference.** An ideal band-limited conversion, as LQ-11(b)'s reference ([LOOP.md](../p1/LOOP.md) §7): a windowed sinc whose cutoff is scaled to the lower of the two rates. A development simulation ([the evidence](evidence/MI-03-REVIEW.md), outside the build) applies MI-03's measure at the six pairs of rates, the writer 200 ppm fast, to three interpolators: a 4-point cubic Hermite, a 5-point Lagrange (JUCE's) and a 64-tap Kaiser-windowed sinc with its cutoff scaled. It then applies the same measure at 5, 15 and 19 kHz, which MI-03 does not test. The measure's own floor is 202 dB.

**Observed:**
- At 997 Hz, all three pass at every pair. The worst figures are 89.6 dB (Hermite), 133.6 dB (Lagrange) and 105.8 dB (the sinc).
- At 5 to 19 kHz, the two polynomial interpolators fall as low as 8.7 dB (Hermite) and 11.0 dB (Lagrange), both at 19 kHz from 48 to 44.1 kHz. The sinc stays at 101.9 dB or more.

**Finding.** MI-03 is not too strict for this use: every candidate meets its 80 dB at 997 Hz with margin. It is not sufficient alone. It accepts an interpolator whose products near the top of the band are 9 to 20 dB below the tone. **MI-03 stays as registered, unchanged.**

**Proposed to the owner, not adopted:** MI-03b. The same measure, with tones at 5, 15 and 19 kHz at −6 dBFS, everything else at least 80 dB below. Until the owner decides, it is measured and reported, not judged.

**The design that meets both.** A windowed-sinc interpolator from a precomputed polyphase table, with its cutoff scaled to the lower of the two rates. Without that scaling, 96 to 44.1 kHz would alias the input's band between 22 and 48 kHz. JUCE's `WindowedSincInterpolator` is not used. Its kernel is evaluated in the input's samples whatever the ratio (read from the pinned source), so its cutoff stays at the input's Nyquist frequency and it aliases when the instrument's rate is lower than the device's. No new dependency.

## 6. The ring and the reader: MI-01 to MI-04 (2026-12-07)

[`src/MicInput.h`](../../src/MicInput.h) (`MicRing`, `MicReader`) and [`tests/MicInputTests.cpp`](../../tests/MicInputTests.cpp) (`wildband_mic_tests`, in ctest). No audio device: the two clocks are simulated, the writer's and the reader's callbacks interleaved by their times. The helper and the standalone's button (MI-05 to MI-08) are not written yet.

**Tests first.** Against a reader that outputs nothing: 58 checks, 46 failed ([MIC-RED.txt](evidence/MIC-RED.txt)). Two tests were corrected before any code, because they could pass on silence or on the reader's own output. MI-04 now also requires the tone to be heard until the writer stops, and takes the moment the ring runs dry from the ring's own counters, not from the reader's position.

**The first code** ([MIC-GREEN-1.txt](evidence/MIC-GREEN-1.txt)): 58 checks, 3 failed, all MI-03, at three of the pairs where the two callbacks' rates beat (at least 80 dB required):

| Pair | Reading |
|---|---|
| 44.1 into 48 kHz | 75.9 dB |
| 48 into 44.1 kHz | 68.8 dB |
| 96 into 44.1 kHz | 77.3 dB |

The products were sidebands of the tone, not aliases. For 48 into 44.1 kHz with 256-frame callbacks they sat at ±5, ±15.2 and ±30.4 Hz (−66.8, −63.7 and −81.9 dB), with the harmonics near −160 dB. The writer's blocks arrive between the reader's callbacks at the beat of the two callback rates (187.5 − 172.3 = 15.2 Hz), so the fill the reader sees is a sawtooth; the servo followed it and modulated the ratio. MI-03 was not changed.

**The correction.** The writer stamps each callback with its buffer's host time, as a pair with its count of frames written. The servo holds the middle of the writer's sawtooth at the target. Its second version found that middle as the last stamp carried forward at the writer's rate (at most one block), less half a block; the present one is described below. A pair the writer is changing is not read; that callback falls back to the raw count. A first version held the writer's estimated position at the target, not the sawtooth's middle ([MIC-GREEN-2.txt](evidence/MIC-GREEN-2.txt)). MI-03 passed, but MI-02 failed 8 of 18: with 1024-frame writer blocks the fill sat at 63 to 100 % of its target (±25 % allowed), the setpoint half a block high. MI-02 was not changed.

**The two sides' stamps are a constant apart.** The helper stamps its IO proc's input time (when its buffer was captured). The instrument reads its callback context's `hostTimeNs`, which JUCE takes from Core Audio's *output* time stamp when there are outputs (`juce_CoreAudio_mac.cpp`, pinned): when its buffer will be heard. A second version clamped the lag from the writer's stamp to the reader's to one block; reported with the reader's stamps a constant 5 or 20 ms later or earlier ([MIC-GREEN-3.txt](evidence/MIC-GREEN-3.txt)), the clamp pinned and MI-03 fell back to the first code's 68.8 to 77.3 dB at the same three pairs. The simulation had shared one ideal clock, so its 58 passing checks could not show this. **Now** the reader uses only the lag's variation about its mean: the plain mean of its readings at first, then a 10 s average. A first try with the 10 s average alone failed MI-02 once and MI-04 three times, both from its slow start (the fill at 74 %; the fade's steps above the tone's own in the sixth decimal); neither criterion was changed.

Reported, not judged, MI-03 over the nine pairs:

| The stamps | MI-03 |
|---|---|
| exact | 107.9 dB or more |
| the reader's a constant −20, −5, +5 or +20 ms from the writer's | 107.9 dB or more, the same as exact at each pair |
| read with a random error of 0.1 ms (standard deviation) | 92.8 to 106.1 dB |
| read with a random error of 1 ms | 72.9 to 86.1 dB, under 80 at six pairs |

What error the real time stamps carry is not measured yet; it is to be measured with the helper (an open item of the helper's stage).

**Now** ([MIC-GREEN.txt](evidence/MIC-GREEN.txt), from `wildband_mic_tests` at this commit): 58 checks, 0 failed.

- **MI-01:** 10^7 frames, every frame read once, in order, or counted as lost. 0 allocations on the reader's thread, its processing included, at the nine pairs of rates.
- **MI-02:** in 18 runs of 10 minutes, no re-prime after 10 s. The fill stays at 76.0 to 120.4 % of its target (75 to 125 allowed). 997 Hz is read at 997 Hz, within 0.00001 % (0.01 allowed).
- **MI-03:** at least 107.9 dB at every pair (80 required), the least at 48 into 48 kHz. MI-03b is reported, not judged (§5): at least 90.5 dB, at 19 kHz, 44.1 into 44.1 kHz.
- **MI-04:** the output stays exactly zero from the point it reaches zero to the end, never before the writer stops, with no step above the input's own. Status reads stopped 0.98 to 1.04 s after the writer's last callback (3 allowed).

**MI-04's reading, for the owner.** The output reaches exact zero 0.9 to 21.9 ms *before* the ring runs dry: the reader fades out when the fill falls below its reserve, while frames remain. The test reads "within 10 ms of the ring running dry" as "silent by then", one-sided. If it should also bound how early, that is a change to MI-04, the owner's.

**Shared with the engine.** Resampler.h's filter design and its dot product are now static functions the reader calls. The whole ctest suite passed at `13635f8` (17 of 17), RT-01's digests of every output sample at 44.1, 48 and 96 kHz and the Rings tests among them: the engine's output is unchanged. Since then only `MicInput.h` and its tests changed, which nothing else includes.

**Which test file.** RED and GREEN-1 ran the test file before the clock argument was added to `write` and `process`; it has the same checks. GREEN-2 ran it with the argument. GREEN-3 ran the second version's reader with the file that adds the clock-error and offset reports; GREEN, the reader and the file committed here.

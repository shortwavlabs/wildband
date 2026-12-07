# WILDBAND — MIC's audio through its own helper (option B): registration

**Status:** registered before any code (2026-12-07). The owner's decision of 2026-12-07 on A18 ([ROUTING.md](ROUTING.md)): option B, a dedicated audio-input helper, separate from the Room helper; its own draft PR, so that the routing's audition is not held back.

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

**The transport.** The instrument creates a POSIX shared-memory object with a random name within macOS's 31-character limit (`/wb-` and 16 hex digits; `O_CREAT | O_EXCL`, mode 0600), sized at the press: a header and a ring of 32768 stereo frames (0.68 s at 48 kHz, 0.34 s at 96 kHz). It passes the name to the helper; the helper maps it and reports `mapped`, and the instrument then unlinks the name, so nothing outlives the two processes and no other process can open it. One writer (the helper's audio callback), one reader (the instrument's audio callback): positions are 64-bit counters, published with release and read with acquire stores; neither side locks, allocates or makes a system call in its callback. The header carries the helper's rate, its callbacks' count (liveness) and the overruns it saw.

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
| MI-03 | **Quality:** the conversion adds little | A 997 Hz sine at −6 dBFS through each pair of rates, the servo settled: everything else at least 80 dB below it (20 Hz to 20 kHz) |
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

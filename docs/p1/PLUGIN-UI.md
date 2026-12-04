# WILDBAND — the prototype interface in the plug-ins (AU, VST3)

**Status:** registered on 2026-12-03, before the editor was written. Requested by the owner for hands-on qualification in Logic Pro and Live. This is prototype interface parity for development, not the production interface: no new visual design, no Blender, no DSP change, no new host parameter. It builds on the PANIC correction (#40).

## Why the plug-ins showed a small panel

- **Root cause: the editor's implementation.** `WildbandEditor` in `src/Plugin.cpp` was written as a temporary panel when RECEIVE came to the plug-ins (PR #19), and its own header says so: *"RECEIVE, its MIDI mapping, PANIC and a status line. Not the instrument's design."*
  - The P1-R work then added MODEL and the three choices to that panel.
  - The ten knobs stayed in the host's generic parameter view.
- **Not the build, and not the installation.** The installed candidate is `9a78854` as built, the owner's screenshot shows that commit, and the bundles are byte-identical to the sealed folder.
- **Why validation did not catch it.** `auval`, the plug-in checks and the identity checks never examined what the editor shows. Passing them says nothing about the interface's parity with the standalone.

## What the plug-ins' editor offers

- **The same interface parts as the standalone,** from one shared header (`src/InstrumentUI.h`): the knobs' look, the TUNE dial and the patch bay, laid out as in the standalone.
- **A fixed size,** 980 × 672.
- **Bindings** go through the processor and its host parameters, never around them.

| Control | In the plug-in it is bound to | Saved with the host's project | Automatable |
|---|---|---|---|
| The ten knobs (TUNE … STATIC) | Their host parameters, through JUCE's parameter attachments (gestures, automation, the host's undo) | Yes (parameters) | Yes |
| The TUNE dial strip, ◀ and ▶ | The TUNE host parameter, as a gesture. The radio retunes only through the processor, under RECEIVE. | Yes (TUNE) | Yes (TUNE) |
| MODEL | Its host parameter | Yes | Yes |
| DISSOLVE's place, FEEDBACK's mode, DRIFT's mode | The processor's choices, as before | Yes | No |
| PANIC | The processor's `panic()` (#40) | — | — |
| RECEIVE, its LEARN, its status | Unchanged: never a parameter, never saved | The mapping only, as before | No |
| MIDI LEARN (knobs, ◀ ▶, stations) | The instrument's controller map | **Yes: new optional attribute** | No |
| Patch bay, DEPTH | The processor's patch, which the engine plays | **Yes: new optional attribute** | No |
| ENGINE / DRY / REFERENCE | The engine's comparison mode, as in the standalone | No (as in the standalone) | No |
| Status line, the dial's lights, the sockets' levels | The receiver and the engine's meters | — | — |

**STRIKE** has no knob in either version. It is the resonator's STRIKE input in the patch bay, fed by the radio's HITS by default. Its response is fixed (Organic).

## Not in the plug-ins (listed, not shown)

- **ROOM (microphone).** The plug-ins contain no capture path and declare no microphone use. The ROOM sockets stay in the patch bay, because the default patch uses them, and are marked as neutral in the plug-in: they output nothing there.
- **AUDIO settings.** The host owns the audio device.
- **Custom station addresses (the URL field and SET).** The plug-ins' six stations are fixed, and their state holds no station list.
- **The standalone's test aids,** such as `--measure` and `--snapshot`.

## State

- **Version 3 is kept.** Two optional attributes are added:
  - `patch`: the patch bay's cables with their depths, in the standalone's format;
  - `midiMap`: the controller and note map.
- **Compatibility, both ways:**
  - An older build (`9a78854`) ignores the new attributes.
  - A state without them gives the default patch and no map, whatever the instance held before.
  - Both directions are checked with the sealed bundles.
- **Host parameters are unchanged:** the same IDs, order and count.

## Checks (registered)

**`wildband_state_check`**, in process (PU-01..PU-08):
- a new instance's patch and map;
- an old state;
- the patch and its depths round trip, and the engine plays them;
- the host is told of an edit but not of a restore;
- MIDI learn of a knob, ◀ ▶ and a station, round trip;
- a mapped ◀ ▶ or station moves TUNE and does not ask the radio;
- version 3 and the state's size.

**`wildband_editor_check`**, in process: the real processor and editor in a real window, driven by mouse events as the DEPTH check does. It writes screenshots.

| ID | Required |
|---|---|
| UI-01 | The editor opens at 980 × 672. Every control in the table is visible, inside the window, not overlapped, and rendered (the screenshot) |
| UI-02 | By mouse: a knob moves its host parameter; the dial strip and ▶ move TUNE; MODEL, the three choices, ENGINE/DRY/REFERENCE and MIDI LEARN act; a cable is patched and its DEPTH set; PANIC calls the processor's PANIC (RECEIVE goes off) |
| UI-03 | The other way: a host parameter set by the host moves its knob; a restored state shows its choices and patch, and writes nothing back |
| UI-04 | Closed and opened again five times: no crash, and the second editor shows the same state |
| UI-05 | Two instances with their editors open: each control acts on its own instance only (knob, patch, choice, RECEIVE, MIDI map) |
| UI-06 | With RECEIVE off, the playing host and the counting test server: the dial strip, ◀ ▶ and TUNE moved by mouse open no connection. With RECEIVE on, a station click connects (positive control) |
| UI-07 | Nothing in the editor's path calls the radio directly: only the processor's timer and its cancellation call `tune` and `resume` (read from the source) |

**`wildband_plugin_check editor=1`**: the sealed AU and VST3 bundles, through JUCE's hosting.
- The editor opens at 980 × 672, and closes and reopens three times.
- Two instances can be open at once.
- A capture of the hosted window's pixels, with the method stated.
- **Negative control:** the installed `9a78854` bundles open the 460 × 216 temporary panel, checked by the same method.

**Bundles:** their Info.plist and linked frameworks are compared with `9a78854`'s. There is no new usage description or capture framework.

**Unchanged and run again:** PANIC (PX), RECEIVE (RX), lifecycle, the suites, strict `auval` after installation.

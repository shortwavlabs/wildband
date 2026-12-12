# Undo and redo, randomization, and production presets: requirements

Registered 2026-12-09 from the owner's addendum to the audition of `p2-routing-4` (A59; [ROUTING.md](ROUTING.md), §16.12). **Requirements and their dependencies only. Nothing here is built, and nothing here is authorized to be built yet:** the owner's words are "Complete the currently authorized audition corrections first" and "Do not expand the current audition correction into a full preset subsystem or production UI redesign."

**Whose words.** Text in quotation marks is the owner's, of 2026-12-09. Each table's Source column says whether a row is the owner's requirement, the owner's with a detail added here, or derived here. **Everything derived is a proposal, to be confirmed or struck in the design;** none of it carries the owner's authority.

**The order is the owner's:** "design undo/redo before implementing randomization and production preset management, since both depend on transaction-level state restoration."

## 1. Order and dependencies

| Step | What | Needs |
|---|---|---|
| 1 | **The instrument state as one value** (§2): what a transaction restores | The existing explicit patch state (`PatchState`, `saveExplicit` and `readExplicit`) and the parameter tables |
| 2 | **Undo and redo** (§3): design first, then build | Step 1 |
| 3 | **Randomization** (§4) | Step 2: "A complete randomization must be a single undoable transaction" |
| 4 | **Production presets** (§5) | Steps 1 and 2: a preset load is a transaction; the modified mark compares two instrument states |

Steps 3 and 4 do not depend on each other.

## 2. The instrument state (shared by all three)

One definition serves undo, randomization and presets, so that the three cannot disagree about what "the instrument" is.

**In it** (the owner's lists, joined):

- the musical parameters: the panel's, KORUPT's, LOOP's, ROOM's and the mixer's;
- the explicit patch: every cable with its two ends and its depth;
- the processor switches and the selections saved with a patch or with the project.

**Never in it** (the owner's words: "audio recordings, streaming activity, device configuration or PANIC"; and for presets "LOOP audio, microphone activation or network reception activation"):

- LOOP's recorded audio, its splices and its transport state;
- RECEIVE, the station selected and the stream;
- MIC's activation and permission;
- the audio and MIDI device settings;
- PANIC, and anything PANIC holds;
- the MIDI map (ES-5, for the owner).

**Requirements:**

| ID | Requirement | Source |
|---|---|---|
| ES-1 | The state is a value of bounded size. Capturing or applying one allocates nothing on the audio thread | Derived |
| ES-2 | "Reuse the existing explicit patch state representation wherever possible": the patch part is `PatchState` as it is saved today, with its cable identities (both ends) and depths bit for bit | Owner; the detail derived |
| ES-3 | Applying a state uses the mechanisms an ordinary edit uses: the parameters' smoothing, and for the patch the same transition and fades as a cable edit (`editPatch`). No second path into the engine | Owner; "no second path" derived |
| ES-4 | Applying a state never starts or stops LOOP, RECEIVE or MIC, and never touches recorded audio | Derived from the owner's exclusions |
| ES-5 | **For the owner:** whether the MIDI map and the six station presets belong to a preset, to the session, or to neither | A question |

## 3. Undo and redo: Command+Z and Shift+Command+Z

**The owner's words:** "Introduce an instrument-level undo/redo history."

| ID | Requirement | Source |
|---|---|---|
| UN-1 | The history covers: musical parameter changes; cable creation, removal, relocation and depth changes; processor switch changes; randomization; patch initialization commands (CLEAR, NEW, WILDBAND); preset loading | Owner; the three commands named here |
| UN-2 | It does not cover: audio recordings, streaming activity, device configuration or PANIC (§2) | Owner |
| UN-3 | "Group continuous gestures into single transactions": one knob drag, one DEPTH drag and one cable gesture are one step each. A cable gesture is already one edit (PG-10, §16.12) | Owner; the examples derived |
| UN-4 | "Preserve cable identities and explicit patch semantics": after undo and then redo the patch equals the one before, cable for cable and depth for depth, and plays the same | Owner; the test of it derived |
| UN-5 | "Ensure undo and redo use the same safe graph-transition mechanisms as ordinary editing" (ES-3) | Owner |
| UN-6 | "Use bounded, memory-efficient history": a fixed number of steps, the oldest dropped. "Do not create persistent audio snapshots or unbounded state histories": the history is not saved with the project, and holds no audio | Owner; the fixed count and "not saved" derived |
| UN-7 | A new edit after an undo discards the steps that could have been redone | Derived |
| UN-8 | "Avoid intercepting DAW-level undo shortcuts when the plugin does not have appropriate keyboard focus": in the plug-ins the keys are taken only while the editor has the keyboard, and are otherwise left to the host. In the standalone they are the application's Edit menu | Owner; how, derived |
| UN-9 | Undo while a parameter is automated or held by a controller does not fight it: the step is applied once, and the host's or controller's next value wins, as with any edit | Derived |
| UN-10 | Real-time safety: no allocation, lock or wait on the audio thread from recording a step or from applying one | Derived |

**To design before any code** (the owner's "design undo/redo before implementing"):

1. **What a step stores:** a whole instrument state, or the difference. The state is small (ES-1), so whole states are the first candidate; the bound then is a number of states.
2. **Host parameters.** The plug-ins' parameters are the host's too. An undo must tell the host as a gesture does (begin, set, end), and must not be recorded twice when the host echoes it.
3. **The host's own undo.** Some hosts record plug-in parameter changes in their own history. UN-8 keeps the keys apart; whether the instrument also reports its steps to the host is a decision.
4. **Where edits enter.** Every edit must pass one place that can open and close a transaction. Today the panels write atomics directly and the patch goes through `editPatch`.
5. **The bound:** how many steps, for the owner.
6. **Session restoration.** A restored session starts with an empty history.

## 4. Randomization: Command+R

**The owner's words:** "Provide an instrument-wide parameter randomization command."

| ID | Requirement | Source |
|---|---|---|
| RN-1 | "Randomize musical parameters within appropriate ranges": each parameter has a registered range for randomization, which may be narrower than its own | Owner; the registered range derived |
| RN-2 | "Include modulation depths and mixer parameters within safe limits": cable depths within their ±100 %; the mixer's levels and pans within limits registered before the code, with the master's ceiling and the feedback protections as they are | Owner; the detail derived |
| RN-3 | "Preserve explicit patch topology": no cable is made, removed or moved. Only depths change | Owner |
| RN-4 | Excluded: "master volume, audio device settings, RECEIVE, MIC, radio station selection, LOOP transport and recorded audio" | Owner |
| RN-5 | "Apply parameter changes with the existing real-time-safe parameter mechanisms" (ES-3) | Owner |
| RN-6 | "A complete randomization must be a single undoable transaction" (UN-1, UN-3) | Owner |
| RN-7 | "Account for standalone and plugin keyboard-focus behavior": as UN-8. Command+R is taken by some hosts; the command also has a button | Owner; the button and the host remark derived |
| RN-8 | Not current requirements: "Parameter locking and selective randomization are potential future enhancements" | Owner |

**To decide with the design:** the range of each parameter (RN-1, RN-2); whether the processor switches and the model selections are randomized (they are not "parameters" in the owner's list: proposed, no); whether the mixer's mutes are (proposed, no: a random mute reads as a fault).

## 5. Production preset management

**The owner's words:** "The current CLEAR, NEW and WILDBAND buttons are sufficient for development but do not constitute a production preset system."

| ID | Requirement | Source |
|---|---|---|
| PS-1 | Factory and user presets | Owner |
| PS-2 | Preset browsing, and previous and next navigation | Owner |
| PS-3 | Save, Save As, rename and delete for user presets. Factory presets cannot be overwritten or deleted | Owner; the factory rule derived |
| PS-4 | Modified or unsaved state indication: the instrument state compared with the preset loaded (§2) | Owner; how, derived |
| PS-5 | "Complete restoration of explicit cables, depths, musical parameters and processor switches" | Owner |
| PS-6 | "Versioned state compatibility": a preset names its format version; an older one loads by the migration the plug-in state already uses; a newer one is refused with a message, never half-loaded | Owner; how, derived |
| PS-7 | "Clear separation between presets, session restoration and patch initialization commands": a session (the host's project, the standalone's settings) restores the instrument as it was left, modified mark included; a preset is a named instrument state the user loads; CLEAR, NEW and WILDBAND are commands that build a patch and are not presets | Owner; the three definitions derived |
| PS-8 | "Reuse the existing explicit patch state representation wherever possible" (ES-2) | Owner |
| PS-9 | "Do not include LOOP audio, microphone activation or network reception activation in factory or user presets" (§2) | Owner |
| PS-10 | A preset load is one undoable transaction (UN-1), applied as ES-3 | Derived from UN-1 |
| PS-11 | The same presets in the standalone, the AU and the VST3. Whether the plug-ins also expose them as host programs is a decision | Derived |

**Belongs with the production UI** (P4, after the control-contract review): the browser's design, where user presets are stored, and the factory set itself.

## 6. Not in scope now

- Any code for §3 to §5.
- A production UI for them.
- Parameter locking and selective randomization.

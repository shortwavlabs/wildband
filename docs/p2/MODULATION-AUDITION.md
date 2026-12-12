# WILDBAND — P2, modulation: DRIFT, the sample-and-hold, triggers and LOOP's slice trigger (audition guide)

**The first modulation candidate, `auditions/p2-modulation-1`.** Its commit is in `COMMIT` and its files are in `SHA256SUMS`. Run the commands below from inside its folder.

**This audition is about modulation:**
- DRIFT A, B and C, and DRIFT's eight development knobs;
- the sample-and-hold;
- bipolar CV (negative DEPTH);
- several sources into one input;
- trigger routing;
- LOOP's slice trigger, and PANIC with it.

The patching gestures are the ones you accepted in `p2-routing-7` ([ROUTING-AUDITION.md](ROUTING-AUDITION.md) §4); they have not changed.

It is an audition build, **not qualification**. The open items are listed under Known limitations.

**What changed since `p2-routing-7`** ([evidence](evidence/A69.txt)):
- **DRIFT, the sample-and-hold and the trigger outputs** (A67, A68): new modules and ports in the patch field.
- **DRIFT A and B keep the original's range, ±2 (±10 V in Tapestry, 1 = 5 V)**, your decision of A68's review. Each input still hears at most 1 from its cables (see "Intended differences").
- **DRIFT's eight knobs** (A and B: SPEED, RANGE, OFFSET, MIX), in a row of their own in both editors, and as MIDI targets.
- **LOOP's slice trigger**, `loop.play_in` (PLAY, in LOOP's group of sockets). After PANIC it is held until PLAY restarts LOOP or, your decision of A69's review, CAPTURE completes a new loop.
- **Each window is wider:** 72 px taller for DRIFT's row; 30 px wider for the new socket, so every socket keeps the reach you accepted.
- **No other sound is changed.** LOOP, VOICE, KORUPT, the mixer and the resonator play as you auditioned them, and with nothing patched into LOOP's PLAY input LOOP plays as before.

## 1. Before

Run these from inside the candidate's folder, with **Logic and Live closed** until section 4.

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
tools/installed_identity.sh ../p2-routing-7/build
```

The build marked MATCHES is your rollback target. If nothing matches, give the folder of the build you last installed instead.

## 2. The standalone needs no installation

```bash
open build/WILDBAND_artefacts/Release/WILDBAND.app
```

## 3. Installing the plug-ins (your step)

As in [ROUTING-AUDITION.md](ROUTING-AUDITION.md) §3, from this candidate's folder: move the installed `WILDBAND.component` and `WILDBAND.vst3` to the Trash, `ditto` the two bundles from `build/`, then run `tools/installed_identity.sh`, `auval -strict -v aumu Wldb SwLb`, `tools/run_plugin_lifecycle_check.sh build` and `tools/run_panic_check.sh --hosted …`. Each should end without FAIL.

## 4. The checklist: in the standalone, then in Logic (AU) and Live (VST3)

**Setup:** 48 kHz, 64 samples. **Turn the output down before patching.** Press **NEW**, then **LOCAL** on. Set **COUPLE** (the main row) to about 0.8: it scales every control cable, and its default of 0.4 makes the movements small. Go in order. Each row starts from where the last one left off unless it says NEW.

**Reminders:**
- A control cable's **DEPTH** is in the strip above the patch field while that cable is selected (−100 % to +100 %; a negative depth draws the cable dashed).
- **Shift while dragging onto an input that already has a cable** adds the new cable beside it. A control input sums up to four, then hears the sum clamped to ±1.
- **DRIFT's knobs** are in the row labelled A SPEED … B MIX. With no cable into a generator's IN, its MIX changes nothing.

For each row: pass or not, and for anything wrong, what you did and what you heard, in your words. **Say also what felt awkward, even where the row's Expect was met.**

### A. DRIFT A, and its four knobs

**Patch:** DRIFT **A** → resonator **PITCH**, DEPTH +100 %.

**Do:** sweep A SPEED from its left end to its right end; then A RANGE; then A OFFSET; then A MIX.

**Expect:**
- The pitch wanders around where the PITCH knob puts it: slow glides at low SPEED, a fast, jittery movement at full SPEED.
- RANGE widens and narrows the wandering; at 0 the pitch stays put, at OFFSET's position.
- OFFSET moves the centre up or down.
- MIX does nothing (A's IN has no cable).

### B. The original's range: high RANGE, OFFSET off centre

**Do:** A RANGE fully right, A OFFSET fully right; then OFFSET fully left.

**Expect:** with OFFSET right, A reaches past +1 towards +2, and PITCH hears at most 1. The pitch sits at the top of its travel much of the time and leaves it only when the movement swings down. With OFFSET left, the same at the bottom. **This flattening is intended** (see "Intended differences").

**Then, the same with DEPTH reduced:** A RANGE and A OFFSET still fully right, select the cable and set its **DEPTH to +50 %**; then OFFSET fully left again.

**Expect:** the flat top is gone. A's ±2 now arrives at PITCH as ±1, the whole of what PITCH takes, so the pitch keeps moving through the upper half of its travel and touches the top only at the movement's highest peaks; with OFFSET left, the same through the lower half. Compare with +100 %: the same span, no longer held flat. PITCH adds the cable to its knob without a limit of its own, so the knob's position does not matter here. (In the tests: DQ-16, A at depth ±0.5 into PITCH for 120 s, reaches past 0.5 and never sits at 1.)

Put A RANGE and A OFFSET back to their defaults (double-click each knob) and the DEPTH back to +100 %.

### C. Bipolar CV: negative attenuation

**Do:** select the A → PITCH cable. Set DEPTH to −100 %, then −50 %, then 0 %, then back to +100 %.

**Expect:** at −100 % the movement is mirrored (up becomes down) and the cable is dashed; at −50 % it is mirrored and half as wide; at 0 % the pitch stays put.

### D. Two generators, correlated, and C

**Patch:** add DRIFT **B** → resonator **TONE**, and DRIFT **C** → resonator **SHAPE**, both +100 %. Then DRIFT **A** → DRIFT B's **IN**.

**Do:** B MIX fully right (+1); then fully left (−1); then 0.

**Expect:**
- At +1, B follows A: TONE moves with PITCH, and SHAPE (C, their sum over √2) moves widest.
- At −1, B mirrors A: TONE moves against PITCH, and SHAPE moves much less, as A and B partly cancel in C.
- At 0, B is its own movement again.

### E. Cross-modulation

**Patch:** remove A → B's IN. Add DRIFT **A** → DRIFT B's **SPEED**, and DRIFT **B** → DRIFT A's **RANGE**, both +100 %.

**Expect:** B speeds up and slows down as A moves; A's movement grows wider and narrower with B. Nothing runs away or sticks, and turning COUPLE down to 0 returns both to their knobs.

### F. The sample-and-hold, and several sources into one input

**Patch:** start from **NEW** (LOCAL on, COUPLE 0.8). DRIFT **B** → S&H **SIGNAL**; DRIFT **A>** → S&H **TRIG** (the trigger input); S&H **HOLD** → resonator **PITCH**, +100 %.

**Do:** A SPEED about two-thirds; then with Shift add DRIFT **B** → **PITCH** at −50 % beside HOLD. In the standalone, with the microphone available, turn MIC on and add (with Shift) MIC **LEVEL** → **PITCH** (the plug-ins have no MIC).

**Expect:**
- **With HOLD alone:** the pitch steps: it holds still and jumps to a new value at each of A's events, more often with A SPEED higher.
- **With the second cable:** the steps carry B's mirrored movement within them.
- **With the third:** louder sound at the microphone lifts the pitch.
- **The sum is clamped:** it never passes what one full cable does.

Also try MIC **HIT>** (standalone) or RADIO **HIT>** (with RECEIVE on) into S&H TRIG in place of A>: a new step at each hit.

### G. Trigger routing and LOOP's slice trigger

**Patch:** keep row F's cables. Add LOCAL **AUDIO** → LOOP **IN**, and LOOP **OUT** → **MIXER IN 2**. LOOP **SIZE** fully left (the plain loop). Press **CAPTURE**, wait about two seconds, press **CAPTURE** again: the loop plays. Then add DRIFT **A>** → LOOP **PLAY** (the trigger input).

**Do:**
1. A SPEED low, then higher.
2. Raise **SIZE** (the grains), then back to its left end.
3. Press **PLAY** (the button) a few times.
4. Move the cable's source from A> to **S&H TRIG** (the sample-and-hold's trigger output).
5. While LOOP is **CAPTURING**, let events arrive.

**Expect:**
1. Each event plays the loop's current splice **once from its start**, then LOOP stops. An event before the end starts it again from the start. No clicks: every start and stop is faded.
2. With SIZE up, each event plays one grain, and stops at the grain's end.
3. PLAY is the toggle it was: it starts the loop looping, or stops it.
4. Now each sample-and-hold step also restarts the splice: two modules driven by one event.
5. Events while capturing do nothing, and the capture is unaffected.

### H. PANIC with the slice trigger

**Patch:** as G, A> → LOOP PLAY, A SPEED high enough for several events a second.

**Do:**
1. Press **PANIC**. Wait ten seconds.
2. Press **PLAY**.
3. Press PANIC again, then **LOCAL** (PANIC holds it, and LOOP records LOCAL), then **CAPTURE**; wait a few seconds while it records; then **CAPTURE** again (a new loop), and wait.
4. Press PANIC again, then **OVERDUB** on, **CAPTURE**, wait, **CAPTURE** (a layer over the kept loop), and wait. Then **PLAY** (it stops), then **PLAY** again. Put **OVERDUB** off.

**Expect:**
1. LOOP stops and stays exactly silent, though DRIFT keeps moving and its events keep arriving.
2. LOOP starts looping (and LOCAL needs its own press, as before). From the next event on, the slice trigger acts again (one-shot, as in G).
3. While it records, the events do nothing. When CAPTURE completes the new loop, it plays and the trigger is rearmed: from the next event on, one-shots again (your decision of A69's review). No PLAY is counted, so STRIKE's hold is not released by it.
4. The layer plays, but the events still do nothing: a layer is not a new capture. PLAY stops LOOP, still held; PLAY restarts it and rearms it.

A capture ended any other way (PANIC, CLEAR, a retune) does not rearm it, and PANIC outranks a CAPTURE pressed just before it.

### I. DRIFT's knobs by MIDI

**Do:** LEARN, then touch A SPEED, then move a controller; repeat for B MIX. Save, reopen, move both controllers.

**Expect:** each knob follows its controller (B MIX from −1 to +1). The mapping survives saving. In the plug-ins, the host's automation lane and the controller do not fight.

## Intended differences from the original (Tapestry)

- **DRIFT's range is the original's (±2 = ±10 V), but an input hears at most 1 (5 V) from its cables**, one cable as several. Where the original would drive a destination further, WILDBAND's flattens at the destination's end (rows B, F).
- **DRIFT's IN takes at most 1**; the original's takes 1.4 (7 V). A past 1 into B's IN flattens there (row D).
- **C is new:** (A + B) / √2, clamped to ±1.
- **DRIFT moves at the control rate** (3 kHz at 48 kHz): the same movement in time as the original's, but not its values sample for sample.
- **The slice trigger is the original's Play Gate with a short trigger** (the splice once, to the end of its gene), with WILDBAND's 5 ms fades at each start and stop, at least 20 ms between events, and an event in the closing fade starting the splice again at its end. The closing fade ends with the splice at any SPEED; a splice shorter than two fades (under about 10 ms) plays half of itself, then fades.
- **PANIC holds the slice trigger** until your PLAY; the original has no PANIC.
- [DRIFT-AUDIT.md](DRIFT-AUDIT.md) §3 has the full list for DRIFT.

## Known limitations

- **The window checks ran on this candidate's own build** after its seal, from inside its folder: EditorCheck 33, DepthCheck 79, SettingsCheck 129, the hosted editor 28, each 0 failed ([evidence](evidence/A70-seal.txt) §5). The folder's own copy of this guide predates that run.

- **Open, and red in the tests (none re-baselined):** RT-01 row 10, RP-05 at 88.2 kHz, LI-01's 15 comparisons with PANIC and from PANIC on, and the suite's other lines as at A63 (17 in all).
- **Not run:** RT-13, and A47's held-out qualification.
- **The gap with RECEIVE and MIDI CC 120** (registered, not excluded): a RECEIVE turned on in the same 30 Hz step as a MIDI PANIC.
- **The slice trigger's PANIC hold** is tested in the engine (PT-01 to PT-04, PT-08, PT-09) and in the plug-in's processor running in real time (PT-10, the PANIC check, from the editor's path and by CC 120). Not in a host: nothing is installed.
- **In the plug-ins,** the editor was driven by JUCE's own hosting code, not in Logic or Live; auval and the installed checks are your step.
- **The knobs and their places are the development UI's.** Their layout, and whether DRIFT shows its movement, are for the production UI.
- **DRIFT's same seed gives the same movement** on this machine; on another platform it is not claimed.

## Rollback, at any time

As in [ROUTING-AUDITION.md](ROUTING-AUDITION.md) ("Rollback, at any time"): close the hosts, move the two installed bundles to the Trash, and `ditto` them back from the folder section 1 marked MATCHES (`../p2-routing-7/build` if that was it). How an older build opens a project that uses DRIFT, the sample-and-hold or LOOP's PLAY input was not checked: keep a copy of such a project before you open it in an older build.

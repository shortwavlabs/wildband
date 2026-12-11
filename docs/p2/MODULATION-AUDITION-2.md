# WILDBAND — P2, modulation 2: every continuous control as CV, LOOP's triggers and outputs (audition guide)

**For the second modulation candidate, built from A72.** None is sealed yet: sealing one is your decision. If you approve it, the candidate will be `auditions/p2-modulation-2`, with its commit in `COMMIT` and its files in `SHA256SUMS`, and this guide will name it.

**This audition is about A72's modulation:**
- every continuous control as a CV input: KORUPT's, LOOP's, the voice's, the mixer's and the master's;
- LOOP's NEXT and MARK trigger inputs;
- LOOP's ENV and END> outputs;
- STRIKE's trigger and ROOM's CLEAR as inputs;
- DRIFT's RESEED;
- the new MIDI targets.

It is an audition build, **not qualification**. The earlier candidate, `p2-modulation-1`, stays inconclusive and is not superseded by this guide.

**What changed since `p2-modulation-1`** (A72; evidence in [evidence/](evidence/), files `A72-*.txt`):
- **All 49 continuous controls have a CV input** (OD-1). The 26 that were missing are added: KORUPT's five and its two program steps, LOOP's five, TUNE, STATIC, MIX, COUPLE, DISSOLVE A's and B's WET, VOICE WET's LEVEL, the mixer's LEVEL 1–4 and PAN 1–4, and the master's LEVEL.
- **Five new trigger inputs:**
  - LOOP's NEXT and MARK;
  - RESONATOR's STRIKE (a second socket of that name, the trigger, after COUPLE);
  - ROOM's CLEAR;
  - DRIFT A's and B's RESEED.
- **Two new outputs on LOOP:** ENV and END>.
- **Six new MIDI targets:** MODEL, ROOM's CLEAR, OVERDUB, DISSOLVE A's and B's WET, and VOICE WET's LEVEL.
- **The standalone saves DRIFT's seeds,** as the plug-ins do.
- **The patch field wraps its sockets** onto more lines (46 a line at most). This is provisional and not the production layout.
- **No other sound is changed.** With nothing patched into the new sockets, the instrument plays as before:
  - RT-01's oracle digests stayed byte-identical through A72's steps;
  - RT-01 fails only its known row 10, as it did for `p2-modulation-1`.

## 1. Before, installing, and rollback

As in [MODULATION-AUDITION.md](MODULATION-AUDITION.md) sections 1 to 3 and "Rollback, at any time", from the candidate's folder once it is sealed:
1. Check the checksums.
2. Find your installed build with `tools/installed_identity.sh`.
3. Open the standalone.
4. Install the plug-ins yourself and run the same four checks.

**Opening a patch in an older build:** a cable into or from a socket that build does not know is dropped, alone; the others are kept (MD-41, RT-45f). `p2-modulation-1` also keeps at most a patch's first 64 cables.

## 2. The checklist: in the standalone, then in Logic (AU) and Live (VST3)

**Setup:** as for the first guide. 48 kHz, 64 samples. **Turn the output down before patching.** Press **NEW**, then **LOCAL** on, and set **COUPLE** to about 0.8: it scales every control cable. Go in order; each row starts from where the last one left off unless it says NEW.

**Each new CV input follows the same law:** the knob, plus COUPLE × the cable's DEPTH × its source, clamped to the knob's range.
- With no cable, the knob alone, exactly as before.
- With **COUPLE at 0**, every cable does nothing. The one exception is a cable into COUPLE's own input, which adds to COUPLE's knob directly (OD-3).

For each row: pass or not, and for anything wrong, what you did and what you heard, in your words. **Say also what felt awkward, and answer the row's question if it has one.**

### A. KORUPT's CV inputs

**Patch:** turn **KORUPT** on. LOCAL **AUDIO** → KORUPT's audio **IN**; KORUPT **MIXED** → **MIXER IN 2**. DRIFT **A** → KORUPT **OSC**, +100 %, with A SPEED about halfway.

**Do:**
1. Move the cable's end in turn to **SUB**, **RATE**, **LEVEL** and **SQUARE**.
2. Then DRIFT **A** → **OSC PRG**, and with Shift, DRIFT **B** → **SUB PRG**.

**Expect:**
- Each sound moves around where its knob is. COUPLE at 0 returns it to the knob.
- OSC PRG and SUB PRG step through the eight programs, round(choice + COUPLE × the cable × 7), and do not flicker between two programs when the movement is slow: a step needs a quarter step more than the one held.

### B. LOOP's CV inputs

**Patch:** NEW, LOCAL on, COUPLE 0.8. LOCAL **AUDIO** → LOOP **IN**; LOOP **OUT** → **MIXER IN 2**. Press **CAPTURE**, wait about two seconds, press **CAPTURE**.

**Do:**
1. DRIFT **B** → LOOP **SPEED**, +50 %. Then put the SPEED knob at its centre (the stop).
2. Move the cable to **SIZE**, with the SIZE knob fully left (the plain loop) and DEPTH about +5 %.
3. SIZE about halfway; the cable to **DENSITY**, then to **SCAN**, then to **LEVEL**.

**Expect:**
1. The speed wanders, and through zero to reverse when it is large enough. At the knob's centre LOOP is silent while the sum stays inside the stop band (0.5 ± 0.01), and moves when it leaves it.
2. LOOP changes between the plain loop and the grains, without flipping back and forth when the movement hovers near the boundary. Under a cable it leaves the plain loop above 0.015 and comes back below 0.005; with no cable the boundary is 0.01, as before.
3. The grains thicken and thin, wander through the splice, and LOOP's output rises and falls.

### C. LOOP's NEXT and MARK inputs

**Patch:** keep B's loop, without the cable into LOOP. SIZE fully left.

**Do:**
1. Press **MARK** two or three times while it plays, so that there are several splices.
2. DRIFT **A>** → LOOP **NEXT**, with A SPEED for an event every second or so.
3. With Shift, add DRIFT **A>** → LOOP **PLAY** too.
4. Remove those two cables. Add **B>** → LOOP **MARK** for a few seconds, then remove it.

**Expect:**
1. Several splices.
2. LOOP moves to the next splice, from its start, at each event, and wraps after the last.
3. Each event moves to the next splice **and** plays it once: the new splice, never the old one (OD-9).
4. Each event marks the playhead, up to 16 splices. **Question:** repeated MARK events have no spacing beyond one frame, as in the original, so they cut ever nearer the splice's start (down to a few samples). Keep it, or add a minimum spacing?

### D. LOOP's ENV and END>

**Patch:** keep the splices from C. LOOP **END>** → LOOP **NEXT**.

**Do:**
1. Listen with SIZE fully left (the plain loop), then with SIZE about halfway and DENSITY low, then DENSITY high.
2. Remove it. LOOP **ENV** → resonator **TONE** (or KORUPT **RATE**), +100 %.
3. Turn LOOP's **LEVEL** down.

**Expect:**
1. The original's EOSG into SHIFT: in the plain loop, the splices in turn, one play of each. In the grains, END> fires at the end of each grain: a few a second at low DENSITY, many at high DENSITY, as the original's.
2. TONE follows LOOP's loudness (the original's follower, 1 ms attack and 100 ms release; full scale is 1, the original's 8 V).
3. **ENV does not change:** it follows LOOP's playback before its LEVEL, as the original has no level after it. **Question:** keep ENV before LEVEL, or have it follow LEVEL?

ENV and END> sit on a node of their own, so LOOP may modulate and trigger itself: they reach LOOP's own inputs one control interval (16 samples) late.

### E. TUNE, STATIC, MIX and COUPLE

**Patch:** NEW, then **RECEIVE** a station; COUPLE 0.8.

**Do:**
1. DRIFT **B** → RADIO **TUNE**, +100 %.
2. Move the cable to **STATIC**, and retune to another station while it is in.
3. Move it to RESONATOR **MIX**.
4. Set COUPLE's knob to 0. Then DRIFT **C** → RESONATOR **COUPLE**.

**Expect:**
1. The station never changes. The tuning moves within its slot, towards ring modulation at the slot's edges (OD-2). NEXT and PREV will change stations; they are the next milestone.
2. STATIC moves only while the receiver fetches a station: the static is heard then, and not otherwise.
3. The resonator's dry and wet balance moves.
4. With COUPLE at 0 the other cables do nothing. The cable into COUPLE moves COUPLE itself, and the others come and go with it (OD-3).

### F. DISSOLVE's and VOICE WET's levels

**Patch:** press **WILDBAND** (the factory patch: DISSOLVE before and after), COUPLE 0.8.

**Do:**
1. DRIFT **A** → DISSOLVE **WET**, then DISSOLVE B **WET**, +100 %.
2. VOICE WET **LEVEL**, if VOICE WET is in your patch.

**Expect:**
- How much of DISSOLVE's grains each output carries moves around its setting.
- VOICE WET's LEVEL moves in its own units, 0 to 4 (OD-8).
- These are CV and MIDI only for now. Whether they become host parameters waits for your decision on their production status (OD-20).

### G. The mixer and the master

**Patch:** NEW, LOCAL on, COUPLE 0.8.

**Do:**
1. DRIFT **C** → MIXER **PAN 1**, +100 %; then → **LEVEL 1**.
2. Set the master's LEVEL where you play, then DRIFT **A** → MASTER **LEVEL**: first +100 %, then −100 %.

**Expect:**
1. LOCAL moves across the stereo field, then rises and falls.
2. At either sign the master only dips below its knob and comes back: DRIFT swings both ways, so at +100 % it dips when A is negative, and at −100 % when A is positive. It never gets louder than its knob (OD-4), and the output's protections are unchanged.

### H. STRIKE's trigger and ROOM's CLEAR

**Patch:** NEW, LOCAL on.

**Do:**
1. DRIFT **A>** → RESONATOR **STRIKE**. Use the second STRIKE socket, after COUPLE; the first is STRIKE's CV input.
2. Press **PANIC**, then turn LOCAL on again.
3. Turn ROOM's **DELAY** on. LOCAL **AUDIO** → ROOM's **DELAY** input, and ROOM's **DELAY** output → **MIXER IN 2**, with long repeats; then DRIFT **B>** → ROOM **CLEAR**.

**Expect:**
1. Each event plucks the resonator once, at one strength, 0.4, at least 80 ms apart. **Question:** 0.4 is provisional, what a full-scale hit into STRIKE's CV gives at COUPLE's default. Too soft, too loud, or right?
2. After PANIC the events pluck nothing until you restart a source (LOCAL here). Nothing is queued.
3. Each event empties the delay and the reverb, as the CLEAR button does.

### I. DRIFT's RESEED

**Patch:** NEW, COUPLE 0.8. DRIFT **A** → resonator **PITCH**, +100 %; DRIFT **B>** → DRIFT A's **RESEED**.

**Do:** listen; then, in the standalone, quit and reopen.

**Expect:**
- At each of B's events, A jumps to the start of a fresh movement: it restarts from a new seed (D20). The new seeds never repeat one after the other.
- After reopening, A starts again from the seed it had when the standalone last saved, as the plug-ins already did (OD-21).
- A crash loses the reseeds since the last save: the shells do not save at each reseed.

### J. The new MIDI targets

**Do:** LEARN, then touch **MODEL**, and move a controller. Repeat for ROOM's **CLEAR**, **OVERDUB**, DISSOLVE A's and B's **WET** and VOICE WET's **LEVEL**. Save, reopen, and move the controllers.

**Expect:**
- MODEL picks a model by thirds of the controller's travel, and the host's MODEL follows.
- CLEAR clears ROOM as the button does, when the controller rises through 64 (or with a note).
- OVERDUB is on from 64 and off below.
- The three levels follow the controller.
- The mappings survive saving.

### K. PANIC with everything cabled

**Patch:** as many of the rows above together as you like, with END> into NEXT and A> into PLAY.

**Do:** press **PANIC** and wait ten seconds; then **PLAY**.

**Expect:**
- Exact silence: the generators keep moving and their events keep arriving, but nothing sounds, and LOOP's PLAY and STRIKE's trigger stay held.
- PLAY restarts LOOP and rearms its trigger, as in the first guide's row H.

## Intended differences from the original (Tapestry)

- **NEXT and MARK** are the original's SHIFT and SPLICE gates, with WILDBAND's 20 ms and N3's fade in the plain loop. Splices are limited to 16 (S2).
- **END>** is the original's EOSG at each grain's end. It also fires in the plain loop (WILDBAND's N1), at each end of the splice, and at the end of a one-shot. It is one control interval long, not 1 ms.
- **ENV** is the original's envelope follower, read once a control interval, with 1 for its 8 V.
- **Deferred by your decision (OD-17), not missing by accident:** ORGANIZE's CV, the clock input, CLEAR SPLICES and the expander. See [LOOP.md](../p1/LOOP.md) §11.6.

## Known limitations

- **Open, and red in the tests (none re-baselined):** RT-01 row 10, RP-05 at 88.2 kHz, LI-01's 15 comparisons, as for the first candidate.
- **Not run:** RT-13, and A47's held-out qualification.
- **The gap with RECEIVE and MIDI CC 120** stays registered.
- **Not built in A72, by your decisions:**
  - the MUTE gate inputs, whose sustained-gate semantics are proposed for your review first (OD-13, [CONTROL-COVERAGE-AUDIT.md](CONTROL-COVERAGE-AUDIT.md) §11);
  - MODEL's trigger (OD-12);
  - LOCAL's controls (OD-22);
  - host parameters for the three levels (OD-20);
  - DEPTH by MIDI (OD-25).
- **The window checks** (EditorCheck, DepthCheck and the hosted editor) drive the mouse and have not been run on this tree; they wait for your approval.
- **The knobs, sockets and their places are the development UI's.** The field's wrap, and the two sockets named STRIKE in the resonator's group, are for the production UI.

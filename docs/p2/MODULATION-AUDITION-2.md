# WILDBAND — P2, modulation 2: every continuous control as CV, LOOP's triggers and outputs (audition guide)

**The second modulation candidate, `auditions/p2-modulation-2`, built from A72 with A73's corrections.** Its commit is in `COMMIT` and its files are in `SHA256SUMS`. It is for audition, not formal qualification. The amount boxes of cables into the upper input line can cover sockets: a UX limitation you accepted for this audition, as the patch field's UI will change ("Known limitations").

**This audition is about A72's modulation:**
- every continuous control as a CV input: KORUPT's, LOOP's, the voice's, the mixer's and the master's;
- LOOP's NEXT and MARK trigger inputs;
- LOOP's ENV and END> outputs;
- STRIKE's trigger and ROOM's CLEAR as inputs;
- DRIFT's RESEED;
- the new MIDI targets.

It is an audition build, **not qualification**. The earlier candidate, `p2-modulation-1`, stays inconclusive and is not superseded by this guide.

**What changed since `p2-modulation-1`** (A72; evidence in [evidence/](evidence/), files `A72-*.txt`; A73's review of it in `A73.txt`):
- **All 49 continuous controls have a CV input** (OD-1). The 26 that were missing are added: KORUPT's five and its two program steps, LOOP's five, TUNE, STATIC, MIX, COUPLE, DISSOLVE A's and B's WET, VOICE WET's LEVEL, the mixer's LEVEL 1–4 and PAN 1–4, and the master's LEVEL.
- **Five new trigger inputs:**
  - LOOP's NEXT and MARK;
  - VOICE's STRIKE trigger (a second socket of that name, after COUPLE);
  - ROOM's CLEAR;
  - DRIFT A's and B's RESEED.
- **Two new outputs on LOOP:** ENV and END>.
- **Six new MIDI targets:** MODEL, ROOM's CLEAR, OVERDUB, DISSOLVE A's and B's WET, and VOICE WET's LEVEL.
- **The standalone saves DRIFT's seeds,** as the plug-ins do.
- **The patch field wraps its inputs** onto two lines. This is provisional and not the production layout.
- **What was checked of the unmodulated sound.** With nothing patched into the new sockets, RT-01's twelve regression configurations, at 44.1, 48 and 96 kHz, give the same samples as before A72: their digests are unchanged. That is evidence for those configurations, not a proof that every sound is unchanged. RT-01 fails only its known row 10, as it did for `p2-modulation-1`.

## 1. Before, installing, and rollback

As in [MODULATION-AUDITION.md](MODULATION-AUDITION.md) sections 1 to 3 and "Rollback, at any time", from the candidate's folder once it is sealed:
1. Check the checksums.
2. Find your installed build with `tools/installed_identity.sh`.
3. Open the standalone.
4. Install the plug-ins yourself and run the same four checks.

**Opening a patch in an older build:** a cable into or from a socket that build does not know is dropped, alone; the others are kept (MD-41, RT-45f). `p2-modulation-1` also keeps at most a patch's first 64 cables.

## 2. The checklist: in the standalone, then in Logic (AU) and Live (VST3)

**Setup:** 48 kHz, 64 samples. **Turn the output down before patching.**

**"Start: NEW"** means, every time:
1. Press **NEW** (the patch field's button, beside CLEAR and WILDBAND).
2. Make sure the test source, LOCAL, plays: it does unless PANIC stopped it. Its button (top right) is greyed out while it plays. If the button is enabled, press it.
3. Set **COUPLE**, in the main row of knobs, to about 0.8: it scales every control cable.

NEW patches LOCAL into VOICE and through the RESONATOR and VOICE WET back into VOICE's WET input; VOICE OUT goes into MIXER IN 1, and MIXER MIX into MASTER IN. Each item says what to add to it, and which switches to turn on.

**The field's names:** the outputs are on the top line. The inputs are on two lines below it:
- The upper input line runs from RADIO TUNE to ROOM CUTOFF.
- The lower one runs from ROOM RES to DRIFT B RESEED.

Each group's name is printed under its sockets. Two sockets in VOICE are named STRIKE: the first is STRIKE's CV input, the second, after COUPLE, is the trigger. ROOM has a square DELAY (the delay's audio input) and a round DELAY (its level, CV); REVERB likewise.

**How to cable:**
- Drag from one socket to another, from either end.
- **Hold Shift before pressing** to add a second cable into an input that already has one; without Shift, the new cable replaces the old.
- Click an input's socket, or a cable, to select it. The **DEPTH** strip then sets its amount from −100 % to +100 %. A negative cable is drawn dashed, and a cable away from +100 % shows its amount in a small box on it.

**Each CV input follows the same law:** the knob, plus COUPLE × the cable's DEPTH × its source, clamped to the knob's range.
- With no cable, the knob alone, exactly as before.
- With **COUPLE at 0**, every cable does nothing. The exception is a cable into COUPLE's own input, which adds to COUPLE's knob directly (OD-3).
- A negative DEPTH turns the source upside down; it is not an "off" switch. DRIFT swings both ways, so +100 % and −100 % both move a control, in opposite directions.

For each item: pass or not, and for anything wrong, what you did and what you heard, in your words. **Say also what felt awkward, and answer the item's question if it has one.**

### 1. The wrapped patch field

**Start:** NEW.

**Do:**
1. Drag from DRIFT **A** (an output) down to MIXER **PAN 1** (lower input line).
2. Drag the other way: from MIXER **LEVEL 1**'s socket (lower line) up to DRIFT **B**.
3. Click LEVEL 1's socket to select its cable. Set its DEPTH to −100 %, then 0 %, then back to +100 %.
4. Hold Shift, then drag from DRIFT **C** onto MIXER **LEVEL 1**.
5. Drag the plug of the PAN 1 cable (its end just outside the PAN 1 socket) onto VOICE **PITCH** (upper line).
6. Drag that cable's other plug, at DRIFT A, onto DRIFT **C**.
7. Drag the plug at VOICE PITCH onto MIXER **IN 2** (a square, audio input).
8. Start a drag from DRIFT **A** towards MIXER **PAN 2**, and press **Escape** before letting go.
9. Click the cable from DRIFT C into LEVEL 1 (its line, away from the sockets) to select it. Then drag its plug at LEVEL 1 into the empty band between the two input lines, and let go. Where two plugs overlap, the selected cable's is the one carried.
10. Two cables from one output: DRIFT A → MIXER PAN 2, and DRIFT A → VOICE TONE. Their plugs overlap at DRIFT A. Click VOICE TONE's socket to select that cable, then drag from DRIFT A's plug onto DRIFT B.
11. Make the standalone's window as small as it goes. Repeat 1 and 8 at the lines' ends: ROOM **CUTOFF** (the upper line's last socket) and ROOM **RES** (the lower line's first).

**Expect:**
1. A cable, selected; the sound moves across the stereo field.
2. A cable made from the input end, as from the output end.
3. The movement reverses at −100 % (the cable dashed), stops at 0 %, and comes back.
4. Two cables into LEVEL 1, summed. The first stays.
5. The cable moves across the lines; the pitch now wanders.
6. It now comes from DRIFT C.
7. Refused: the cable stays at VOICE PITCH.
8. No cable.
9. That cable alone is pulled out; DRIFT B's into LEVEL 1 stays.
10. The selected cable (into TONE) moves to DRIFT B; the one into PAN 2 stays on DRIFT A.
11. The same at the smallest size.

**Question:** can you find and reach every socket at both sizes? Is anything hidden, or hard to hit near the lines' ends or between the lines? See also "Known limitations": a cable's amount box can cover a socket of the upper line.

### 2. Every continuous control as CV

Items 3 to 9 cover KORUPT, LOOP, TUNE and STATIC, VOICE's MIX and COUPLE, DISSOLVE, VOICE WET, the mixer and the master. This item covers the other 28 continuous controls: VOICE's six, KORUPT's five, ROOM's nine and DRIFT's eight.

**Start:** NEW.

**Do:**
1. **VOICE:** DRIFT **A** → VOICE **PITCH**, +100 %. Then set it to −100 %, then 0 %, then +100 % again. Set COUPLE's knob to 0, then back to 0.8. Then move the cable's input end in turn to VOICE **SHAPE**, **TONE**, the first **STRIKE** (CV), **DRIFT** and **FEEDBACK**.
2. **KORUPT:** turn **KORUPT** on (its panel's button). LOCAL **AUDIO** → KORUPT **IN**; KORUPT **MIXED** → MIXER **IN 2**. Press **MUTE 1** to hear KORUPT alone. Move the cable from DRIFT A in turn to KORUPT **LEVEL**, **SQUARE**, **OSC**, **SUB** and **RATE** (the round sockets after KORUPT IN). Keep this patch for item 3.
3. **ROOM:** Start: NEW. Press **ROOM** (its three processors on). Then cable:
   - LOCAL **AUDIO** → ROOM **FILTER** (square, upper line);
   - ROOM **FILTER** (output) → ROOM **DELAY** (square, lower line);
   - ROOM **DELAY** (output) → ROOM **REVERB** (square, lower line);
   - ROOM **REVERB** (output) → MIXER **IN 2**;
   - MUTE 1 on.

   Then DRIFT **A** → ROOM **CUTOFF**, +100 %, and move it in turn to **RES**, **TIME**, **REPEATS**, **AGE**, **DELAY** (round), **SIZE**, **DECAY** and **REVERB** (round).
4. **DRIFT A:** Start: NEW. DRIFT **A** → VOICE **PITCH**, +100 %. DRIFT **B** → DRIFT A's **IN**, so that A's MIX has something to blend. Then DRIFT **B** → DRIFT A's **SPEED**, and move that cable in turn to A's **RANGE**, **OFFSET** and **MIX**.
5. **DRIFT B:** remove every cable but NEW's. DRIFT **B** → VOICE **TONE**, +100 %; DRIFT **A** → DRIFT B's **IN**. Then DRIFT **A** → DRIFT B's **SPEED**, then **RANGE**, **OFFSET** and **MIX**.

**Expect:**
- Each control moves around where its knob is, and nowhere else. COUPLE at 0 returns it to the knob.
- VOICE's STRIKE (CV) has no knob: the cable drives the excitation harder, and plucks VOICE when it rises through 0.35 after falling below 0.2.
- At −100 % the movement goes the other way; at 0 % there is none.
- In 4 and 5, the generator you hear speeds up and slows down, widens and narrows, shifts, and blends with its IN as the cable moves.

**Question:** did any of the 28 seem to do nothing, or too little to use?

### 3. KORUPT's programs

**Start:** item 2's KORUPT patch (step 2), with KORUPT on and MUTE 1 on.

**Do:**
1. Move the cable from DRIFT A to KORUPT **OSC PRG**, +100 %, with **A SPEED** (DRIFT panel) low, so it moves slowly.
2. Add DRIFT **B** → KORUPT **SUB PRG**, +100 %.
3. Set COUPLE's knob to 0, then back to 0.8.

**Expect:**
1. KORUPT steps through its eight oscillator programs (x1 to x8) around the OSC menu's choice: the step is round(choice + COUPLE × the cable × 7), held to x1..x8. The OSC menu keeps showing your choice. When A moves slowly, it does not flicker between two programs: a step needs a quarter step more than the program held.
2. The same for the subharmonic, /2 to /9, around the SUB menu's choice.
3. At 0, the menus' programs, exactly.

**Question:** do the program steps make musical sense under slow and fast modulation?

### 4. LOOP's continuous controls

**Start:** NEW. Then:
- LOCAL **AUDIO** → LOOP **IN**;
- LOOP **OUT** → MIXER **IN 2**;
- MUTE 1 on.

Press **CAPTURE**, wait about two seconds, press **CAPTURE**: the loop plays.

**Do:**
1. DRIFT **B** → LOOP **SPEED**, +50 %. Then put the SPEED knob at its centre (the stop).
2. Move the cable to LOOP **SIZE**, with the SIZE knob fully left (the plain loop) and DEPTH about +5 %.
3. SIZE about halfway, DEPTH +100 %; move the cable to **DENSITY**, then **SCAN**, then **LEVEL**.

**Expect:**
1. The speed wanders, and through zero to reverse when it is large enough. At the knob's centre LOOP is silent while the sum stays inside the stop band (0.5 ± 0.01), and moves when it leaves it.
2. LOOP changes between the plain loop and the grains without flipping back and forth when the movement hovers near the boundary. Under a cable it leaves the plain loop above 0.015 and comes back below 0.005; with no cable the boundary is 0.01, as before.
3. The grains thicken and thin, wander through the splice, and LOOP's output rises and falls.

### 5. LOOP's NEXT, MARK and PLAY

**Start:** item 4's loop, without item 4's cable. SIZE fully left.

**Do:**
1. Press **MARK** (LOOP's panel) two or three times while it plays, so that there are several splices.
2. DRIFT **A>** → LOOP **NEXT**, with **A SPEED** for an event every second or so.
3. Add DRIFT **A>** → LOOP **PLAY** (a second cable from A>).
4. Remove those two cables. Add DRIFT **B>** → LOOP **MARK** for a few seconds, then remove it.

**Expect:**
1. Several splices.
2. LOOP moves to the next splice, from its start, at each event, and wraps after the last.
3. Each event moves to the next splice **and** plays it once: the new splice, never the old one (OD-9).
4. Each event marks the playhead, up to 16 splices. MARK keeps the original's behaviour for this audition: no spacing beyond one frame, so repeated events cut ever nearer the splice's start, down to a few samples.

**Question:** is a minimum spacing between splices musically desirable, or is the original's behaviour right?

### 6. LOOP's ENV and END>, and LOOP patched into itself

**Start:** item 5's loop and splices. Of the cables, keep only NEW's and item 4's start: LOCAL **AUDIO** → LOOP **IN** and LOOP **OUT** → MIXER **IN 2**.

**Do:**
1. LOOP **END>** → LOOP **NEXT**. Listen with SIZE fully left (the plain loop), then with SIZE about halfway and DENSITY low, then DENSITY high. Then remove it.
2. LOOP **ENV** → VOICE **TONE**, +100 %, and MUTE 1 off, so that you hear VOICE again.
3. Turn LOOP's **LEVEL** knob down.
4. Turn LOOP's LEVEL back up, and MUTE 1 on. Add LOOP **ENV** → LOOP **SCAN**, +100 %, with SIZE about halfway.

**Expect:**
1. The original's EOSG into SHIFT: in the plain loop, the splices in turn, one play of each. In the grains, END> fires at the end of each grain: a few a second at low DENSITY, many at high DENSITY, as the original's.
2. TONE follows LOOP's loudness (the original's follower, 1 ms attack and 100 ms release; full scale is 1, the original's 8 V).
3. **ENV does not change:** it follows LOOP's playback before its LEVEL, so LOOP stays usable as a modulation source at any audible level (your decision, A73).
4. LOOP's loudness moves its own scan position: it reaches LOOP's input one control interval (16 samples) late, and stays stable.

**Added after the audition (A74): ENV, unmistakable.** Your "I'm not sure ENV works" was fair: steps 2 to 4 move TONE by less than a tenth of its range. ENV was measured and is right ([A74](evidence/A74.txt), section 1). This patch plays on `auditions/p2-modulation-2` as it is:
1. NEW. COUPLE at 0.8. KORUPT on. LOCAL playing, and LOOP empty (its CLEAR).
2. LOCAL **AUDIO** → KORUPT **IN**; KORUPT **MIXED** → LOOP **IN**; LOOP **OUT** → MIXER **IN 2**; MUTE 2 on.
3. **CAPTURE**. After a second or two, KORUPT's **LEVEL** knob fully down. After as long again, **CAPTURE** again. LOOP's SIZE fully left. (Corrected: this step said to turn LOCAL off, and the app has no such control.) LOOP now plays a stretch of sound, then a stretch of silence, unheard.
4. MIXER **LEVEL 1** knob fully down: VOICE falls silent.
5. LOOP **ENV** → MIXER **LEVEL 1**, +100 %.

VOICE comes and goes with the recording, at its usual loudness when on. LOOP's **PLAY** (stopping it) silences VOICE; PLAY again brings it back.

### 7. TUNE and STATIC

**Start:** NEW. RADIO **AUDIO** → MIXER **IN 2**; MUTE 1 on. Press **RECEIVE** and wait for a station.

**Do:**
1. DRIFT **B** → RADIO **TUNE**, +100 %.
2. Move the cable to RADIO **STATIC**. Turn the TUNE knob to another station while the cable is in.

**Expect:**
1. The station never changes. The tuning moves within its slot, towards ring modulation at the slot's edges (OD-2). NEXT and PREV will change stations; they are the next milestone.
2. STATIC moves only while the receiver fetches a station: the static is heard then, and not otherwise.

### 8. VOICE's blend, COUPLE, DISSOLVE and VOICE WET

**Start:** NEW.

**Do:**
1. DRIFT **A** → VOICE **MIX**, +100 %.
2. **COUPLE, with MIX's cable kept:** set COUPLE's knob to 0. Then DRIFT **B** → VOICE **COUPLE**, +100 %.
3. **DISSOLVE:** remove the cable into VOICE COUPLE, and set COUPLE's knob back to 0.8. Make sure **DISSOLVE A** and **DISSOLVE B** (top left) are lit. Then cable:
   - VOICE **OUT** → DISSOLVE **IN**;
   - DISSOLVE **OUT** → MIXER **IN 2**;
   - MUTE 1 on;
   - DRIFT **C** → DISSOLVE **WET**, +100 %.
4. VOICE **OUT** → DISSOLVE B **IN**; DISSOLVE B **OUT** → MIXER **IN 3**. Move the cable from DISSOLVE WET to DISSOLVE B **WET**.
5. Move it to VOICE WET **LEVEL**, MUTE 1 off.

**Expect:**
1. VOICE's balance between LOCAL's dry sound and the resonator's moves.
2. With COUPLE's knob at 0, MIX's cable does nothing: you hear MIX's knob alone. With B's cable into COUPLE, COUPLE itself moves, and MIX's movement comes back whenever B pushes COUPLE above 0, and stops while B is below it (OD-3). The cable into COUPLE is not scaled by COUPLE.
3. How much of DISSOLVE's grains its output carries moves around DISSOLVE A WET's setting.
4. The same for DISSOLVE B.
5. VOICE WET's LEVEL moves in its own units, 0 to 4 (OD-8), in VOICE's wet side.
- The three levels are CV and MIDI only for now. Whether they become host parameters waits for the control-contract review (OD-20).

### 9. The mixer and the master

**Start:** NEW.

**Do:**
1. DRIFT **C** → MIXER **PAN 1**, +100 %; then move it to **LEVEL 1**.
2. Set the master's LEVEL knob where you play, then DRIFT **A** → MASTER **LEVEL**: first +100 %, then −100 %.

**Expect:**
1. VOICE moves across the stereo field, then rises and falls.
2. At either sign the master only dips below its knob and comes back. DRIFT swings both ways: at +100 % it dips when A is negative, and at −100 % when A is positive. It never gets louder than its knob (OD-4), and the output's protections are unchanged.

### 10. STRIKE's and ROOM's CLEAR triggers

**Start:** NEW.

**Do:**
1. DRIFT **A>** → VOICE **STRIKE**: the second STRIKE socket, after COUPLE; the first is STRIKE's CV input.
2. Press **PANIC**, wait a few seconds, then press **LOCAL** again.
3. ROOM: in ROOM's panel, make DELAY the only one of FILTER, DELAY and REVERB that is lit, and set **REPEATS** high. Then cable:
   - LOCAL **AUDIO** → ROOM **DELAY** (square, lower line);
   - ROOM **DELAY** (output) → MIXER **IN 2**;
   - DRIFT **B>** → ROOM **CLEAR**.

**Expect:**
1. Each event plucks VOICE once, at one strength, 0.4, at least 80 ms apart.
2. During PANIC nothing sounds, and the events pluck nothing until you press LOCAL. Nothing is queued.
3. Each of B's events empties the delay (and the reverb, were it on), as ROOM's CLEAR button does.

**Question:** STRIKE's strength, 0.4, is provisional. Too soft, too loud, or right?

### 11. DRIFT's RESEED

**Start:** NEW.

**Do:**
1. DRIFT **A** → VOICE **PITCH**, +100 %; DRIFT **B>** → DRIFT A's **RESEED**.
2. Listen. Then, in the standalone, quit and reopen.

**Expect:**
- At each of B's events, A jumps to the start of a fresh movement: it restarts from a new seed (D20). The new seeds never repeat one after the other.
- After reopening, A starts again from the seed it had when the standalone last saved, as the plug-ins already did (OD-21).
- The seeds are saved with the ordinary state, not at each reseed: a crash loses the reseeds since the last save (your decision, A73).

### 12. The new MIDI targets

**Start:** any patch. A MIDI controller connected (the standalone: AUDIO…, its MIDI input).

**Do:**
1. Tick **MIDI LEARN**, then press the model menu (top right; INHARMONIC STRING by default), then move a controller.
2. The same for ROOM's **CLEAR** button, LOOP's **OVERDUB**, and the **DISSOLVE A WET**, **DISSOLVE B WET** and **VOICE WET LEVEL** sliders: tick MIDI LEARN, touch the control, move a controller.
3. Untick MIDI LEARN. Move each controller. Save, reopen, and move them again.

Not the **LEARN** button beside RECEIVE: it learns RECEIVE only.

**Expect:**
- MODEL picks a model by thirds of the controller's travel, and the host's MODEL follows.
- CLEAR clears ROOM as the button does, when the controller rises through 64 (or with a note).
- OVERDUB is on from 64 and off below.
- The three levels follow the controller.
- The mappings survive saving.

### 13. Saving and restoring

**Start:** a patch from items 2 to 11 with at least:
- one cable at a negative DEPTH;
- one at 0 %;
- two cables summed into one input;
- a cable between the two input lines;
- KORUPT on and ROOM on.

**Do:**
- In the standalone, quit and reopen.
- In Logic and Live, save the project, close it, and reopen it.
- Then load the same patch in a second instance of the plug-in, if your host lets you copy it.

**Expect:** every cable, depth and switch as you left it, and the same sound. The MIDI mappings of item 12 and DRIFT's seeds too.

### 14. PANIC with autonomous modulation

**Start:** as many of the items above together as you like, with LOOP playing a loop. At least:
- LOOP **END>** → LOOP **NEXT**;
- DRIFT **A>** → LOOP **PLAY**;
- DRIFT **A>** → VOICE **STRIKE** (the trigger).

**Do:** press **PANIC** and wait ten seconds. Then press LOOP's **PLAY**, and **LOCAL** (now enabled).

**Expect:**
- Exact silence: the generators keep moving and their events keep arriving, but nothing sounds, and LOOP's PLAY and STRIKE's trigger stay held.
- PLAY restarts LOOP and rearms its trigger, as in the first guide's row H. LOCAL restarts the test source.
- A knob you turn during PANIC (DISSOLVE's WET, for example) takes effect as any knob change does.

### 15. Overall

Play your own patches for a while, in the standalone and in a host.

**Questions:**
- Does the expanded modulation feel like one instrument, or like a set of tests?
- What is missing, confusing or tiring to patch?
- Which modulations would you keep for a performance, and which never?

## Intended differences from the original (Tapestry)

- **NEXT and MARK** are the original's SHIFT and SPLICE gates, with WILDBAND's 20 ms and N3's fade in the plain loop. Splices are limited to 16 (S2).
- **END>** is the original's EOSG at each grain's end. It also fires in the plain loop (WILDBAND's N1), at each end of the splice, and at the end of a one-shot. It is one control interval long, not 1 ms.
- **ENV** is the original's envelope follower, read once a control interval, with 1 for its 8 V.
- **Deferred by your decision (OD-17), not missing by accident:** ORGANIZE's CV, the clock input, CLEAR SPLICES and the expander. See [LOOP.md](../p1/LOOP.md) §11.6.

## Known limitations

- **The wrapped field's amount boxes (A73):** a cable's amount box is shown on the selected cable and on any cable away from +100 %.
  - **Into the lower input line:** A73 places it clear of every socket, at the place nearest 0.55 of the cable where it covers none.
  - **Into the upper input line (a UX limitation, accepted by you for this audition: the field's UI will change):** it stays where A72 draws it, and there it can sit on that line's sockets: at the standalone's smallest size almost always (299 of 313 output and input pairs), at the default size, and so always in the plug-ins, sometimes (76 of 313). It hides them, and a press on such a point reaches the socket, not the cable. Patching still works: to select such a cable, click its line away from the box, or its input socket. Whether this is older than A72's wrap was not measured.

- **Open, and red in the tests (none re-baselined):** RT-01 row 10, RP-05 at 88.2 kHz, LI-01's 15 comparisons, as for the first candidate.
- **RT-41 against `p2-modulation-1`:** six "exact zeros" lines fail, because that build reads the explicit patch. A73 established this by running the builds: it keeps the patch exactly, and plays it sample for sample as this build does. RT-41's assertion stays as it is until you decide its scope.
- **Not run:** RT-13, and A47's held-out qualification.
- **The gap with RECEIVE and MIDI CC 120** stays registered.
- **Not built, by your decisions:**
  - the MUTE gate inputs: GD-1 to GD-4 are accepted and registered, to be built after this audition ([CONTROL-COVERAGE-AUDIT.md](CONTROL-COVERAGE-AUDIT.md) §11);
  - MODEL's trigger (OD-12);
  - LOCAL's controls (OD-22);
  - host parameters for the three levels (OD-20, at the control-contract review);
  - DEPTH by MIDI (OD-25).
- **The knobs, sockets and their places are the development UI's.** The field's wrap, and the two sockets named STRIKE in VOICE, are for the production UI.

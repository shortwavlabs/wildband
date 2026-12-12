# WILDBAND — P2, modulation 3: STRIKE's trigger, CLEAR MARKERS, the MUTE gates and RADIO's NEXT and PREV (audition guide)

**The third modulation candidate, `auditions/p2-modulation-3`, built from A74.** Its commit is in `COMMIT` and its files are in `SHA256SUMS`. It is an audition build, **not qualification**.

**Only what is new since `p2-modulation-2` is here.** You accepted that candidate conditionally; everything else is as you heard it there. [MODULATION-AUDITION-2.md](MODULATION-AUDITION-2.md) still holds for the setup, NEW, how to cable, installing and rollback. Measurements: [evidence/A74.txt](evidence/A74.txt).

**New:**
- **STRIKE's trigger is stronger:** 0.6 instead of 0.4.
- **CLEAR MARKERS** in LOOP: a button, a trigger input (`CLR MRK`) and a MIDI target.
- **Four gate inputs in the mixer,** `MUTE 1` to `MUTE 4`.
- **NEXT and PREV trigger inputs in RADIO.**
- **A patch that shows ENV clearly.** ENV itself is unchanged: it was measured and equals the original's.

## 1. Opening it

The standalone needs no installation. From the candidate's folder:

```bash
shasum -a 256 -c --quiet SHA256SUMS && echo "candidate intact"
```

```bash
open build/WILDBAND_artefacts/Release/WILDBAND.app
```

Quit any other WILDBAND first: only one copy runs at a time. The title bar shows the first ten characters of the build's commit; `COMMIT` must begin with them. Installing the plug-ins is your step, as in guide 2, section 1.

## 2. The patch field now

The outputs are on the top line, and the 87 inputs on two lines below it (this corrects guide 2's description):
- **The upper input line** runs from RADIO TUNE to ROOM RES. RADIO's new `PREV` and `NEXT` follow STATIC. LOOP's new `CLR MRK` is LOOP's last socket.
- **The lower input line** starts at ROOM's square DELAY and ends at DRIFT B RESEED. The new `MUTE 1` to `MUTE 4` follow `PAN 4`.

VOICE still has two sockets named STRIKE. The trigger is the second, the last of VOICE's round sockets before LOOP's IN.

## 3. The checklist

**Setup:** as in guide 2, section 2. Turn the output down, press **NEW**, and set **COUPLE** to about 0.8.

**NEW changes cables only.** Knobs, MUTE buttons and LOOP's recording stay as you left them, so check them between items.

**After any PANIC, press LOCAL** (top right). PANIC stops LOCAL until you do, and NEW does not restart it. While its button is greyed out, LOCAL is playing.

**DRIFT A> as a clock:** A SPEED sets how often it fires. With the knob at its centre, about once in 4 seconds; at about two o'clock, once or twice a second; fully right, about 6 times a second.

For each item: pass or not, and for anything wrong, what you did and what you heard. Please answer the questions too.

### 1. STRIKE's trigger

**Start:** NEW.

**Do:**
1. DRIFT **A>** → VOICE's second **STRIKE**. A SPEED at two o'clock.
2. Move COUPLE.

**Expect:** a pluck at each event, 3.2 to 3.5 dB stronger than in `p2-modulation-2` (measured). COUPLE does not change a trigger's strength.

**Question:** is it strong enough? 0.8 and 1.0 also stay inside the resonator's limits.

### 2. CLEAR MARKERS

**Start:** NEW. LOCAL **AUDIO** → LOOP **IN**; LOOP **OUT** → MIXER **IN 2**; MUTE 2 off. If LOOP holds a recording, press **CLEAR LOOP**. **CAPTURE** a few seconds. LOOP's SIZE fully left.

**Do:**
1. Press **MARK** a few times while it plays, then **NEXT**. LOOP's status line reads, for example, "splice 2 of 4".
2. Press **CLEAR MARKERS**, beside NEXT.
3. MARK again a few times. Then DRIFT **A>** → LOOP **CLR MRK**, A SPEED at its centre. Keep pressing MARK.
4. Stop LOOP with PLAY, then press CLEAR MARKERS.

**Expect:**
1. NEXT moves from splice to splice, as before.
2. The markers go, the recording stays, and the status reads "splice 1 of 1". The playhead carries on from where it is, without a click. The original jumps at this point; WILDBAND keeps its place.
3. Each event clears the markers you have set.
4. LOOP stays stopped.

CLEAR MARKERS does nothing while LOOP captures or overdubs. **CLEAR LOOP**, in red and set apart, still deletes the recording.

**Question:** are the two buttons far enough apart, in name and in place?

### 3. The MUTE gates

**Start:** NEW. MUTE 1 off.

**Do:**
1. DRIFT **A** (the round output, not A>) → MIXER **MUTE 1**. Turn **A RANGE fully left** and **A OFFSET fully right**, then A OFFSET fully left.
2. Now **A RANGE fully right, A SPEED and A OFFSET both at about two o'clock.**
3. While it plays, press the MUTE 1 button on, then off.
4. Set the cable's DEPTH to −100 %.

**Expect:**
1. OFFSET right silences VOICE; OFFSET left brings it back. The MUTE 1 button does not light: it shows your switch, not the gate.
2. VOICE drops out 3 to 7 times in 10 seconds, for about a second each time.
3. The channel is silent while the button **or** the gate says so. The gate never moves your button.
4. The gate turns over: it now closes when A is low, so with these settings VOICE is hardly ever muted.

A gate closes at 0.5 and opens again below 0.4, with the button's 5 ms fade. COUPLE does not scale it. A MUTE input takes one cable, from a round control output such as DRIFT, S&H HOLD, LOOP ENV or a LEVEL; it refuses triggers and audio.

**DRIFT's default settings never reach 0.5,** so without step 2's knobs nothing is muted. LOOP's ENV does not reach it either with a loop recorded from LOCAL.

### 4. RADIO's NEXT and PREV

**Start:** NEW. RADIO **AUDIO** → MIXER **IN 2**; MUTE 2 off; MUTE 1 on. **RECEIVE off.**

**Do:**
1. DRIFT **A>** → RADIO **NEXT**, A SPEED at its centre. Wait for a few events.
2. Press **RECEIVE** and listen for a minute.
3. Turn A SPEED to two o'clock for about a minute.
4. Turn the TUNE knob to another station yourself.
5. Press **PANIC**. Wait, then press RECEIVE again, and LOCAL.
6. Move the cable to **PREV**.

**Expect:**
1. The station moves one to the right at each event, and from the last back to the first. Nothing connects.
2. The receiver follows each change.
3. The dial moves at every event, but the receiver connects at most once a second and at most 20 times in any 60 seconds, the connections of step 2 and your own included. Once they are used up, the station you hear plays on while the dial moves ahead, for up to 40 seconds or so. Then the receiver goes to the station the dial is on.
4. Your own change never waits.
5. PANIC turns RECEIVE off and drops any waiting change. Events still move the dial, but nothing connects until you press RECEIVE.
6. The station moves the other way.

**Questions:**
- Is the limit (one connection a second, 20 a minute) right for you?
- A triggered change moves the TUNE knob, so it is saved with the patch and marks a host's project as changed. Do you want that?

### 5. ENV, unmistakable

This replaces the patch added to guide 2, which told you to turn LOCAL off. The app has no such control.

**Start:** NEW. KORUPT on. **LOCAL playing** (its button greyed out). **LOOP empty:** press **CLEAR LOOP**, or with OVERDUB on the capture below only adds to the old recording.

**Do:**
1. LOCAL **AUDIO** → KORUPT **IN**; KORUPT **MIXED** → LOOP **IN**; LOOP **OUT** → MIXER **IN 2**. MUTE 2 on, MUTE 1 off.
2. Press **CAPTURE**. After a second or two, turn **KORUPT's LEVEL** fully down. After as long again, press CAPTURE.
3. LOOP's SIZE fully left. LOOP now plays a stretch of sound, then a stretch of silence. You do not hear it.
4. Turn MIXER **LEVEL 1** fully down: VOICE falls silent.
5. LOOP **ENV** → MIXER **LEVEL 1**, +100 %.
6. Stop LOOP with PLAY, then start it again.

**Expect:** VOICE plays while the recording is loud and falls silent with it. Stopping LOOP silences VOICE.

Afterwards, turn KORUPT's LEVEL and MIXER LEVEL 1 back up.

**Question:** the original can also raise quiet recordings automatically (its auto-level), which would make ENV swing further. WILDBAND left it out, and the reason was not recorded. Do you want it?

### 6. MIDI, if you have a controller

Guide 2's item 12 was not tested, as no controller was connected. If one is, do that item, and add CLEAR MARKERS: MIDI LEARN, touch the button, press a pad.

### 7. Saving, PANIC and overall

1. Build a patch with some of the new inputs, save it, and reopen it: cables, DEPTHs and knobs come back.
2. Press PANIC with DRIFT cabled into STRIKE, CLR MRK, MUTE 1 and RADIO NEXT: silence, and it stays silent. Then press LOCAL, and LOOP's PLAY.
3. Play your own patches for a while. What is missing, confusing or tiring?

## Known limitations

- **Red in the tests, none re-baselined (17 lines):** LI-01's 15 comparisons, RP-05 at 88.2 kHz, RT-01 row 10.
- **Not run:** RT-13, and A47's held-out qualification. The gap with RECEIVE and MIDI CC 120 stays registered.
- **Not checked in a host:** nothing is installed, and the plug-ins' editors were driven by JUCE's own hosting code, not by Logic or Live.
- **An older build** drops the cables it does not know. That was not tried with the new sockets: keep a copy of a project before opening it in an older build.
- **Trigger, gate and CV sockets look alike,** and amount boxes can still cover sockets of the upper input line. Both wait for the production UI.
- **The second radio receiver is not started.** It waits for your review.

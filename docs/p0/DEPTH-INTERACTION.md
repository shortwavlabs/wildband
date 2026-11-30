# Per-cable DEPTH: the owner could not use it

**Date:** 2026-11-30. **Build:** integrated baseline ab4a681 (`main` 8adb3c1 and the build identity). **Status:** the prototype
interaction is **acceptable for demo purposes** (owner, later the same day). Depth is **not** musically auditioned or formally
qualified.

## Owner's finding

> When I tested the modulation attenuation, it didn't seem to work. At least, I did not understand how to use it. I clicked
> the cable, the box displayed, but I could not interact with it in any way.

## Owner's clarification (later, 2026-11-30; paraphrased)

The owner then found that depth is adjusted with the separate slider, having expected to click and drag the numerical value
itself. The existing interaction is acceptable for demo purposes. Which numerical display was involved, and the window size, are
not confirmed. The finding above and the two reproduced defects stand. No direct manipulation of the badge and no further
prototype redesign: the requirements go to production (P4, at the end).

## Verdict

**Established:** two UI implementation defects, an interaction-design problem, no DSP defect, and not a stale build (the
patch bay and the strip are the same code from the first depth build, 421e10b, to the integrated one). **Inferred:** that the
interaction problem comes first, because "the box" is read here as the "+100 %" drawn on the cable. It could also be the DEPTH
strip or its bordered value box; a 67 px or 7 px track fits "could not interact" as well. (The clarification
leaves that open: the owner expected to drag a displayed number; the cable's badge and the strip's value box both show one.)

| Part | Finding |
|---|---|
| Interaction design | Selecting a cable shows **two** things: a "+100 %" box on the cable, where the player is looking, and the DEPTH strip at the end of the button row, 469 px away. The box looks like a value to change and is only drawn: a click, a drag or a double-click on it does nothing. The real control has no link to the cable but its name |
| UI defect 1 | The strip shared the button row: its track is **67 px for 200 steps** at the default size, **7 px** at the smallest window, and the route name does not fit |
| UI defect 2 | Pressing the selected cable's box can **select another cable** that crosses beneath it: 2 of the 6 control cables in the owner's patch. Trying to use the box moves the strip to a different cable |
| DSP | Depth reaches the audio thread and changes the output; 0 is identical to pulling the cable |
| Feedback | Nothing shows that a cable carries no signal. With ROOM off, the three ROOM cables of the default patch change **nothing** at any depth |

The settings saved that day hold every cable at exactly +100 %: no changed depth had been kept.

![Selecting a cable](evidence/depth-before.png)

(Rendered by the check from the integrated code with the default patch; the running app looks the same.)

![The smallest window: the track is 7 px](evidence/depth-before-smallest-window.png)

## How it was reproduced

1. `auditions/w3-integrated/WILDBAND.app`, muted. Click the cable into TONE: "+100 %" appears on it.
2. Drag the box sideways, or double-click it: no depth changes, and here HITS > SHAPE became selected instead.
3. Click the cable again and drag the small slider at the right of the button row: −52 %, box and cable follow.

Then with `wildband_depth_check` (PR #25): the real window, driven by real mouse events through its native peer, no radio, no
audio, no settings written. Its first check proves that events arrive; an earlier run without that proved nothing and is not
counted.

| Interaction | Result before the correction |
|---|---|
| Clicking each of the six control cables | selects it, shows its name and value |
| Dragging the thumb to +50, 0, −75; clicking the track; double-click (0); typing −40 | each reaches the graph **and** the plan published to the audio thread |
| Other cables | all still at +100 % |
| Deselecting, switching, coming back, clicking an occupied socket | correct; each cable keeps its own value |
| Selecting the audio cable | strip hidden, "Audio cables have no depth" |
| The box on the cable: click, drag sideways, drag up, double-click | nothing |
| Box pressed where another cable crosses | **another cable selected** (TONE → SHAPE, STRIKE → FEEDBACK) |
| Track width 860 / 980 / 1600 px | **7 / 67** / 614 px |

## How much depth changes the sound (measured, nobody listened)

A one-off offline measurement with a synthetic source; it is not part of any PR and its source is kept with the local evidence,
so these figures cannot be re-run from the repository. Level of the difference from depth 0, relative to the output at depth 0. It shows that something changes, not that it is
heard: for resonators it can be large with no change in level or character.

| Case | Result |
|---|---|
| Default patch, COUPLE 0.4, original resonator | TONE −14.7 / −13.5 dB (+100 / −100), DRIFT −8.4 / −10.9, STRIKE +0.9 / −1.7 with the level moving +6.0 / −5.6 dB; 0 is identical to the cable pulled |
| ROOM cables, ROOM on (scripted) | FEEDBACK −19.0 / −19.7, PITCH −7.5 / −8.7, SHAPE −1.5 / +0.7 dB |
| ROOM cables, **ROOM off** | identical output at every depth |
| Rings sympathetic, COUPLE 0.24, FEEDBACK at maximum | TONE −8.6 / −8.2, STRIKE −16.8 / +1.2, PITCH +2.6 / +2.6, SHAPE −1.3 / +0.5 dB; overall level moves by at most 1.8 dB. **FEEDBACK +100: −70 dB, nothing**, because the knob is already at its limit |

So at the settings of a real session a change of depth can be small, and for some cables nothing, without anything saying so.
COUPLE scales every cable.

## Against the owner's questions

| Question | Answer |
|---|---|
| Does it say it is interactive? | No. The box does not respond, and the strip looks like a status line |
| Is the gesture discoverable? | No. The obvious gesture is on the box |
| Is the hit area large enough? | No: 67 px, 7 px in the smallest window |
| Are value and polarity clear? | Value yes. Polarity partly: sign, dashes and side of centre, but small |
| Is feedback immediate? | Visual yes, on the cable and the strip. Audible only if the source is live and the destination is not at its limit; nothing says which |

## Disposition

**Narrow defects corrected in PR #25** (approved, on `main`): the strip has a full-width row directly above the cables (616 px at the
default size, 496 px at the smallest), and a badge belongs to its own cable. 29 of 29 checks (5 failed before).

![With the correction](evidence/depth-after.png)

**Not implemented in the prototype, by the owner's decision.** Recorded instead as P4 production UX requirements
([ROADMAP.md](../ROADMAP.md)): direct manipulation of the displayed number, clear interaction affordances, a dedicated bipolar
DEPTH control, identification of the selected route, and immediate feedback, including when a cable carries no signal or its
destination is at its limit.

| | Status |
|---|---|
| Prototype usability | Acceptable for demo purposes (owner) |
| Musical effect of depth | Not auditioned: no acceptance, positive or negative |
| Technical qualification | Engine and interaction checks pass; no formal gate passed |

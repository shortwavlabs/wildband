# WILDBAND — Industrial design brief (preliminary, living)

**Status (owner, 2026-12-09):** a preliminary visual design direction. "Treat this as a living industrial design brief, not a final UI specification." Documentation only: the development UI, the DSP, the assets and the implementation are unchanged by it, and nothing has been rendered or modelled for it.

**Accepted (owner, 2026-12-09, after the A59 audition):** "The preliminary industrial design direction in PR #59 is accepted as a provisional brief. Keep it separate from the current DSP implementation." And: "Do not begin production UI work, Blender asset production or final layout decisions." Provisional, so it can still change; it is not a layout and nothing is built from it.

**Timing (owner):** "The final layout must wait until the remaining functional modules are implemented." The order in the [roadmap](ROADMAP.md), P4, stands: no production UI design, Blender asset creation or rendering before feature completeness and the control-contract review.

**Read with:** the roadmap's art direction of 2026-11-30 (P4), the [manifesto](INSTRUMENT-DESIGN-MANIFESTO.md), §4, and [UI-AND-BLENDER-DIRECTION.md](UI-AND-BLENDER-DIRECTION.md). This brief is later than all three and narrows them; §7 lists where they differ.

## 1. The concept

**"An imaginary electronic sound laboratory from 1983, repurposed as an experimental musical instrument."**

## 2. Influences

- Soviet scientific and laboratory instrumentation from the 1970s and 1980s.
- Vintage shortwave receivers and portable radio equipment.
- Soviet electronic experimentation kits.
- Vintage calculators with mechanical keys and vacuum fluorescent displays.
- Reel-to-reel tape recorders.
- Teenage Engineering's playful, tactile industrial and interaction design.
- Shortwav Labs' existing brand identity.

**Avoid:** steampunk, military cosplay, excessive artificial aging, gratuitous ornamentation and generic modern synthesizer styling.

As before, these are influences and not assets: no third party's panel layout, icons, typography, product silhouette, historical branding or trade dress is reproduced (manifesto §4; roadmap P4).

## 3. Provisional colour palette

**Candidate design tokens, not an approved production palette.** "Some are alternative shades serving similar purposes. Do not require all twelve colors to appear simultaneously."

| Colour | Hex | Intended application |
|---|---|---|
| Olive enamel | `#555C45` | Radio equipment and module faceplates |
| Industrial gray-green | `#A3AAA0` | Enclosures and instrumentation |
| Aged aluminum | `#B7B4A5` | Signal-processing faceplates |
| Ivory | `#DEDACF` | Enclosures, buttons and light surfaces |
| Graphite Bakelite | `#303332` | Knobs, patch field and recessed panels |
| Charcoal | `#353933` | Secondary dark surfaces |
| Vermilion | `#C34324` | Recording controls and section accents |
| Signal red | `#E23C27` | PANIC, warnings and recording indicators |
| Vintage amber | `#CC8A25` | Radio tuning and numerical displays |
| Shortwav Labs orange | `#F59E0B` | Brand identity and primary accents |
| Phosphor green | `#9CBF65` | CRT-style waveform and modulation displays |
| Fluorescent turquoise | `#19C5A5` | VFD-inspired displays and instrumentation |

### For information: contrast between the candidates

Computed from the hex values (the WCAG 2 contrast ratio, 1 to 21). It is not part of the owner's brief and sets no requirement; the brief asks for "good contrast" and names no number. For reference, WCAG's usual thresholds are 4.5 for small text and 3 for large text and graphics.

| Colour | On Graphite Bakelite | On Ivory | On Olive enamel |
|---|---|---|---|
| Olive enamel | 1.8 | 5.0 | |
| Industrial gray-green | 5.4 | 1.7 | 2.9 |
| Aged aluminum | 6.1 | 1.5 | 3.4 |
| Ivory | 9.1 | | 5.0 |
| Graphite Bakelite | | 9.1 | 1.8 |
| Charcoal | 1.1 | 8.4 | 1.7 |
| Vermilion | 2.5 | 3.6 | 1.4 |
| Signal red | 3.0 | 3.1 | 1.6 |
| Vintage amber | 4.4 | 2.1 | 2.4 |
| Shortwav Labs orange | 5.9 | 1.5 | 3.3 |
| Phosphor green | 6.1 | 1.5 | 3.3 |
| Fluorescent turquoise | 5.8 | 1.6 | 3.2 |

What the figures say:

- **Lettering:** ivory reads on graphite (9.1) and on olive (5.0); graphite reads on ivory (9.1).
- **The reds are weak by lightness on every surface** (1.4 to 3.6). PANIC, warnings and recording indicators need a shape, a label or a light surround as well as the hue, which the principles in §4 already ask of connections.
- **The four display colours read on a dark recess** (4.4 to 6.1 on graphite); amber is the weakest of them for small numerals.
- **The likely alternates are close to each other:** graphite and charcoal (1.1), gray-green and aluminum (1.1), vermilion and signal red (1.2), amber and orange (1.4). Two of a pair side by side will not be told apart by lightness. Which pairs are the "alternative shades" is the owner's to say; this is a reading of the numbers.

## 4. Industrial design principles

- Powder-coated enamel, molded Bakelite-style controls and understated aluminum panels.
- Chunky mechanical keys and purposeful toggle switches.
- Analog-style signal meters and engraved parameter scales.
- Recessed VFD- and CRT-inspired displays.
- Functional typography and printed signal-flow graphics.
- Clearly differentiated audio, CV and trigger connections, not relying exclusively on color.
- Strong visual grouping by musical function.
- Good contrast, readable labels and scalable controls.

Standing rules these join (roadmap P4; [UI-AND-BLENDER-DIRECTION.md](UI-AND-BLENDER-DIRECTION.md)): a meter or display shows a real signal or state, never fabricated telemetry; no decorative controls; JUCE draws what changes, Blender supplies the static object.

## 5. Established UI requirements

| Requirement (owner, 2026-12-09) | Where it stands today |
|---|---|
| Two independent RADIO receivers | A second receiver is essential since roadmap v1.3 ([roadmap](ROADMAP.md), P3; [WORLD-RADIO-CATALOG.md](WORLD-RADIO-CATALOG.md)). The build has one |
| STATIC located in the RADIO section | STATIC is one of the panel's ten parameters today, with no section of its own |
| MIX/BLEND located in the VOICE section | MIX is VOICE's dry/wet ([p2/VOICE.md](p2/VOICE.md)). **Decided (owner, 2026-12-09):** VOICE for the section, BLEND for the crossfader, and STATIC in RADIO, registered as production UI decisions (VOICE.md §5; [p2/ROUTING.md](p2/ROUTING.md) §16.13). The development UI still says MIX; nothing is renamed now |
| Preserve existing VOICE and MIX DSP, including independent dry and wet inputs | As built: VOICE's IN (dry) and WET are separate sockets. Nothing here changes it |
| Preserve LOOP's wide interactive waveform for manual splice-marker editing | Built ([p1/LOOP-EDITOR.md](p1/LOOP-EDITOR.md)) |
| Include the OVERDUB toggle alongside the transport controls | Built in the development UI, beside CLEAR ([p1/LOOP.md](p1/LOOP.md), §11) |
| Accommodate dedicated DRIFT and WORLD sections | DRIFT's two generators are essential and not built (roadmap, P1-D). Of WORLD's sources, RADIO and the microphone exist; FIELD, MOTION and ATMOSPHERE are planned ([roadmap](ROADMAP.md); [PHONE-WORLD-BRIDGE.md](PHONE-WORLD-BRIDGE.md)) |
| Provide a generous, readable patch field | The owner's requirement of 2026-12-01 ([MODULATION-AND-PATCH-FIELD.md](MODULATION-AND-PATCH-FIELD.md)); no socket limit before the control-contract review |
| Include production preset management, randomization, undo and redo | Registered, not built ([p2/EDITING-AND-PRESETS.md](p2/EDITING-AND-PRESETS.md)) |

## 6. Later, and not now

- **The component family:** "Eventually, use our Shortwav Labs Blender workflow to develop a coherent family of knobs, switches, keys, sockets, meters and display bezels."
- **Not at this stage:** "Do not generate Blender renders, texture libraries or other large assets." The storage rules in force apply.
- **The final layout** waits for the remaining functional modules.

## 7. Against the earlier direction

Noted while writing this down; each is for the owner to confirm, and none changes anything built.

| Earlier | This brief |
|---|---|
| "Think 1978 meets 2026" (manifesto §4) | A laboratory "from 1983" |
| "Weathered olive-green enamel" (roadmap P4, 2026-11-30) | Olive enamel, powder-coated; "excessive artificial aging" is to be avoided |
| "Cream engraved typography", "brushed-metal tuning knobs" (roadmap P4) | Ivory; "molded Bakelite-style controls" in graphite; "understated aluminum panels" |
| "Amber illuminated meters and displays" (roadmap P4) | Amber for tuning and numerals; phosphor green and fluorescent turquoise added for CRT- and VFD-style displays |
| Three art directions to explore (UI-AND-BLENDER-DIRECTION.md) | One concept (§1) |
| One compact illuminated segmented/icon display (UI-AND-BLENDER-DIRECTION.md; roadmap P4) | "Recessed VFD- and CRT-inspired displays", in the plural. Whether the signature display remains one of them is open |

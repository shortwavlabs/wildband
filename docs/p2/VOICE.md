# VOICE, as built

Written 2026-12-09 after the owner's audition of `p2-routing-4` (A59; [ROUTING.md](ROUTING.md), §16.12). It describes what is built. It changes nothing: the owner's words are "Preserve the accepted sonic behavior. Do not remove or redesign VOICE without approval", and, of MIX, "Preserve the current behavior, document the explanation and record the finding as a UX clarification."

How VOICE came to be two processors is in [EXPLICIT-PATCHING.md](EXPLICIT-PATCHING.md), §3.

## 1. What VOICE is

Before explicit patching, the instrument had one fixed voice: a source excited the resonator, and the voice's last stage chose what was heard and blended it with the source. When every connection became a cable (Stage 2, A51), the resonator, the two DISSOLVEs and ROOM's three stages became modules of their own. **VOICE is what was left: the voice's last stage.** It makes no sound and has no resonator in it.

It is two small processors, and six control inputs.

| On the field | Sockets | What it does | Its controls |
|---|---|---|---|
| **VOICE WET** | ENGINE, REF → OUT | Chooses the wet sound: `OUT = ENGINE × LEVEL` in MODE ENGINE, `OUT = REF` in MODE REFERENCE, nothing in MODE DRY | MODE; VOICE WET LEVEL (development UI, 0 to 4) |
| **VOICE** (VOICE BLEND in the records) | IN, WET → OUT | A dry/wet crossfade: `OUT = (1 − MIX) × IN + MIX × WET`. In MODE DRY: `OUT = IN + MIX × WET` | MIX (the panel's knob, 0.7 by default); MODE |
| **VOICE**'s control inputs | PITCH, SHAPE, TONE, STRIKE, DRIFT, FEEDBACK | Each moves the panel's knob of that name by its cable's signed depth. They are filed under VOICE because the knobs were the voice's. They act on RESONATOR, the DISSOLVEs and REFERENCE, wherever those are patched | DEPTH, per cable |

- **MODE is one control acting on both processors.** A change of MODE crossfades.
- **The inputs wait for the resonator.** VOICE WET's two inputs and VOICE's two are delayed so that a dry signal and the resonated one arrive together (the dry arrives 24 samples late in WILDBAND and in NEW, measured by RT-43; the rule is RT-38's). This is why blending the source with the resonator does not comb.
- **The panel's LEVEL is not VOICE's.** It is the master's level.

## 2. In the factory patches

**WILDBAND** (the patch as played, cable for cable; the plug-in's editor check prints it):

- **The source:** RADIO → KORUPT IN, and RADIO → LOOP IN with LOOP OUT → KORUPT IN. **KORUPT MIXED** feeds everything below. Switched off, KORUPT passes its input.
- KORUPT MIXED → **VOICE IN**: the dry.
- KORUPT MIXED → DISSOLVE A → RESONATOR → DISSOLVE B → **VOICE WET ENGINE**: the wet, as an engine.
- KORUPT MIXED → REFERENCE → **VOICE WET REF**: the comparison, heard only in MODE REFERENCE.
- **VOICE WET OUT** → FILTER → DELAY → REVERB → **VOICE's WET**: ROOM sits between the two processors, so ROOM treats the wet and never the dry.
- **VOICE OUT** → MIXER 1; MIX OUT → MASTER.
- **Six control cables:** RADIO HITS → STRIKE; RADIO LEVEL → TONE and DRIFT; MIC LEVEL → FEEDBACK; MIC HITS → PITCH; MIC BRIGHT → SHAPE.

**NEW:** LOCAL → RESONATOR → VOICE WET ENGINE; VOICE WET OUT → VOICE's WET; LOCAL → VOICE IN; VOICE OUT → MIXER 1; MIX OUT → MASTER.

So in both, **MIX at 0.7 is 30 % dry and 70 % wet**: the dry is KORUPT MIXED in WILDBAND and LOCAL in NEW. That is the sound the owner likes with DISSOLVE A and B: the grains and the resonator on the wet side, the source without them underneath, in time with them.

## 3. MIX: a UX clarification (the owner's report, and its resolution)

**The report (2026-12-09):** "the MIX knob appears to have no effect, with the resonator always sounding 100% wet." **The owner's resolution, the same day:** "It was a user misunderstanding of the current signal topology, not an established DSP defect."

**What was established (RT-43, `wildband_routing_tests --a59`):**

- **MIX is VOICE's, not RESONATOR's.** In WILDBAND and in NEW, at MIX 0 VOICE OUT is VOICE's IN, sample for sample; at MIX 1 it is VOICE's WET input, sample for sample; the master differs between 0, 0.5 and 1.
- **RESONATOR's OUT is always its resonated sound alone.** It has no dry/wet of its own.
- **Where no cable passes through VOICE, MIX has nothing to act on.** With RADIO → RESONATOR → MIXER 1 → MASTER the master is the same, sample for sample, at MIX 0 and 1, and VOICE does not run.
- **The standalone's last saved patch after the audition** was of that kind: RADIO → REVERB → MIXER 3 → MASTER, nothing at VOICE's IN or OUT. It is one data point, read from the settings file, and not necessarily the patch in which MIX was tried.
- **Not a regression.** No DSP was changed, and none is proposed.

**What was unclear in the UI, for the control-contract review:**

1. The knob is labelled MIX and sits with the resonator's knobs; nothing says it belongs to VOICE.
2. The knob looks the same when VOICE is not in the path to MASTER.
3. The hint under the field said "Nothing is patched into RESONATOR IN" when VOICE's IN was empty. **Corrected (A59):** it names VOICE IN, MIX's dry side. The hint's wording only.

## 4. REFERENCE (development only)

- **What it is:** an ordinary resonant filter into a feedback delay, for A/B listening against the engine. It is not intended for production.
- **Where it is heard (RT-44):**
  - Through VOICE WET's REF input, **only in MODE REFERENCE**. In MODE ENGINE and DRY that input is not passed: silence there is as built.
  - By a cable of its own (REFERENCE OUT → a mixer channel): heard whatever MODE and MIX are.
  - Bypassed (its switch off), it passes its input.
- **The audition's silence is expected from the cables and MODE.** The last saved patch had REFERENCE switched off and nothing cabled to it or from it. Same root as MIX: MODE, MIX and LEVEL act at VOICE WET and VOICE, wherever those are patched.
- **Kept:** REFERENCE is still used by the tests (RT-01's rows, RT-44) and by MODE. Removing it belongs with the production controls.

## 5. A clearer name, for the owner (names and labels only; the sound and the saved IDs stay)

**Decided (the owner, 2026-12-09; [ROUTING.md](ROUTING.md), §16.13):** "VOICE: retain the existing DSP without modification. Independent dry and wet sources are an intentional creative feature. The preferred production UI terminology is VOICE for the section and BLEND for the crossfader. STATIC belongs in RADIO. Register these as production UI decisions, without implementing the visual redesign now."

- **VOICE** stays, as the section's name.
- **BLEND** is the crossfader's name: today's MIX knob, and the processor it moves.
- **STATIC** goes with RADIO. Today it is among the panel's ten knobs.
- **IN and WET may come from different sources.** That is intended: the crossfader blends any two signals.
- **Nothing is renamed, moved or redrawn now.** The development UI keeps MIX, VOICE and STATIC where they are, and every saved ID stays.
- **Left to the control-contract review** *(derived here)*: the production names of the sockets, of VOICE WET and of its controls.

The proposal below is kept as it was written. Its N1 and N2 are answered by the above: VOICE is not renamed BLEND; BLEND is the crossfader within it.

VOICE reads as "the thing that makes the sound", which it no longer is. What it does has a plain name.

| | Today | Proposed |
|---|---|---|
| The crossfade | VOICE: IN, WET → OUT | **BLEND: DRY, WET → OUT** |
| Its knob | MIX, among the panel's ten | **BLEND** (or MIX, shown as BLEND's), dimmed when BLEND OUT reaches nothing |
| The wet's chooser | VOICE WET: ENGINE, REF → OUT; MODE; LEVEL | Development: **WET SELECT**. Production: with REFERENCE gone, it is ENGINE × LEVEL, a **WET LEVEL** knob on BLEND, and MODE becomes a DRY switch (a bypass of the wet) |
| The six control inputs | under VOICE | Under the module whose knob each moves, or one group named **PANEL** |

- **N1 (recommended):** adopt the names above in the control-contract review, with the production UI. Until then the development UI keeps its labels; §3's hint is corrected now.
- **N2:** keep VOICE, and explain it in the Field Guide.
- **Either way:** the processors, their order, the alignment and every saved ID (`resonator.audio_in`, `resonator.audio_out`, `resonator.wet_in`, `voice_wet.*`) are unchanged, so every saved patch loads as it does today.

**Not proposed:** a dry/wet on RESONATOR itself. The owner's resolution of §3 makes it unnecessary, and BLEND already does it for any wet source.

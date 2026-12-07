# WILDBAND routing architecture audit: towards fully modular routing

**2026-12-07. Requested by the owner before any further DSP module. A document only: no code is changed, no candidate is
prepared, and no rewrite begins before the owner's review.** Decisions recorded with it: [ROUTING.md](ROUTING.md) A46.
Held-out coverage registered with it: ROUTING.md A47, §14.

The owner's aim: WILDBAND becomes "fully modular in its routing, while remaining a curated instrument with a fixed
collection of modules. The default instrument should effectively be a factory patch, not a separate hardcoded audio
path competing with the patch bay." The principles this audit checks against:
- one authoritative routing graph, and no unintended parallel signal paths;
- every inter-module connection inspectable and disconnectable, and explicit connections take precedence;
- the factory patch or an empty patch to start from;
- intentional fan-out, summing and supported feedback;
- every path to the physical output through the master safety stage;
- the default instrument's accepted sound preserved.

## 0. The answer first

1. **The routing engine is sound and stays.** It is a per-sample plan of 18 steps with cables, normals, fan-in, RD10's
   fades and LOOP's one-sample feedback. It handles everything the curated instrument needs. A larger refactor
   (Option 3) is not needed.
2. **But the instrument has two routing authorities today, not one.**
   - The graph holds the cables and the normals.
   - Beside it, the voice holds **places**: each module's place in the voice is switch state outside the graph. The
     places are joined by a fixed chain (`voiceEdges`), and five normals read **voice points that have no port**.
   - So the default instrument is not a factory patch. It is the voice's hardcoded chain, with the patch bay attached
     at its points.
3. **The default voice cannot be expressed with today's cables and normals alone** (§3).
   - Four of its joins are blends of the form x + w(y − x).
   - One input needs the resonator's latency, and the dry path is aligned with it.
   - It can be expressed if VOICE keeps that arithmetic as a module whose inputs and outputs are ordinary ports, with
     the places becoming normals into those inputs (inferred, §3: no such code exists).
   - Two returns cannot keep RT-01's digests from their sources' output samples alone. RT-01 renders through both
     LOOP's and KORUPT's places, KORUPT's switched mid-render. Either those returns also receive their operands (a
     declared coupling of VOICE with LOOP and KORUPT), or RT-01's digests are re-baselined (R3, the owner's).
4. **One latent execution-order fault was found, by experiment** (§2.5).
   - RADIO's step writes the voice's excitation buffer.
   - With the radio cabled nowhere and LOCAL into VOICE IN, 5 of 12 legal plan orders put the radio's sound where
     LOCAL's should be.
   - Today's plan builder never picks such an order, so no build has played it.
5. **This is not only localized corrections,** so no candidate four is prepared. **Recommended:** Option 2, staged
   (§9). Option 1's corrections come first, since they are needed under any option.

## 1. Scope and method

- **Read in full:** `src/Patch.h` and `src/Engine.h` at `6263075`. `src/` is unchanged since `6825d7c`, MASTER IN's
  build. Also read: the state code in `src/Plugin.cpp`, and ROUTING.md's decisions (RD1 to RD15, A1 to A45, S1 to S7).
- **One experiment** ([routing-audit-order.cpp](evidence/routing-audit-order.cpp),
  [its output](evidence/routing-audit-order.txt)):
  - 23 patches, each rendered with the plan's own order, then with 12 random orders consistent with every declared
    edge.
  - Every audio output and the master are compared sample for sample.
  - The committed copy was rebuilt and rerun, and gave identical output.
- **Labels:**
  - **measured**: by the experiment, or by earlier evidence that is cited;
  - **read**: from the code, not run;
  - **inferred**: reasoned from the code about code not written;
  - **proposed**: not decided.
- **Effort estimates** are planning ranges, based on this branch's own pace (§8). They are not measurements.

## 2. The inventory (requirements 1, 2 and 6)

### 2.1 Audio connections between modules

**Read.** The voice's chain, in order, as the engine runs it with no cable:

`VOICE IN → (LOOP's place) → (KORUPT's place) → (DISSOLVE before) → RINGS → (DISSOLVE after, internal) → wet → (ROOM's place) → MIX with the aligned dry → VOICE OUT → MIXER IN 1 → MIX OUT → MASTER IN → LEVEL → ceiling`

| Connection | Today | In the graph? | Disconnectable? |
|---|---|---|---|
| RADIO → VOICE IN | A cable in the default patch | Yes | Yes |
| The excitation → LOOP IN | A normal from `wire.inL`, a voice point with no port | Half: the source is not a port | Yes (S3) |
| LOOP OUT → the voice, summed into the excitation | LOOP's **place** (`loop.voice`, 20 ms) | **No**: switch state | By the switch only |
| After LOOP → KORUPT IN | A normal from `wire.loopL` (no port) | Half | Yes |
| KORUPT → the voice, x + w(y − x), untrimmed | KORUPT's **place** (`korupt.voice`, 20 ms) | **No** | By the switch only |
| After KORUPT → DISSOLVE IN | A normal from `wire.koruptL` (no port) | Half | Yes |
| DISSOLVE → the voice, before the resonator (a blend) or instead of it (into the wet) | DISSOLVE's **place**, two edges (`dissolvePlace`: 0 to 4) | **No** | By the selector only |
| After DISSOLVE → RINGS IN | A normal from `wire.exL` (no port) | Half | Yes |
| RINGS → the wet (× 0.5) | RINGS' **place**, always on, suspended only to break a loop | **No** | No |
| The wet → FILTER IN | A normal from `wire.wetL` (no port) | Half | Yes |
| FILTER → DELAY → REVERB | Normals between ports | Yes | Yes |
| REVERB → the voice, v + w(p − v) | ROOM's **place** (`space`, 20 ms) | **No** | By the switch only |
| The dry excitation → MIX | Inside the voice, aligned by `late` | No (internal) | No |
| VOICE OUT → MIXER IN 1 | A normal between ports | Yes | Yes |
| MIX OUT → MASTER IN | A normal between ports (S7) | Yes | Yes |
| MIC → anything | Nothing is normalled from it (A18) | Yes | Yes |

So:
- **Five inter-module joins are places.** They are switch state saved as separate attributes, beside the patch
  string.
- **Five normals read portless points.**
- **The chain between the places** (`voiceEdges`, 8 edges) exists whatever the patch says.

### 2.2 Modulation connections

| Connection | Today | Kind |
|---|---|---|
| CV outputs into the resonator's six control inputs and ROOM's nine | Cables, one into each input, each with its depth | Graph |
| COUPLE | One panel depth that scales every CV input, ROOM's nine and STRIKE's velocity included | A global control, hardcoded |
| The shared panel | PITCH, SHAPE, DRIFT, FEEDBACK and TONE drive Rings, both DISSOLVE instances and REFERENCE together | A hardcoded control fan-out (not audio) |
| The DRIFT knob's own movement (`c.drift == 1`) and REFERENCE's 0.3 Hz LFO | Internal | Internal DSP |
| MIC's CV (LEVEL, HITS, BRIGHT) | From the shell's envelope bus, independent of MIC's audio | Hardcoded source; ports exist |
| KORUPT's control outputs | Written every sample, read by the control inputs every 16 samples | Graph, at the control rate |

### 2.3 Trigger connections

- **There is no trigger port type.** "Triggers" are planned for December 24 (ROADMAP, P2).
- **STRIKE** is a CV input with hit detection built in. A hit is a rise of its source through 0.35 after it has been
  below 0.2, at least 80 ms after the one before. The detection also has a back-off and a pluck. It counts hits into
  Rings' strum.
- **HITS** (`radio.activity_out`, `room.activity_out`) are CV outputs.
- **LOOP's actions** (CAPTURE, PLAY), **ROOM's CLEAR** and **PANIC** are panel, host or MIDI actions, not ports.
  - `space.clear_in` waits for the trigger type.
  - PANIC must stay instrument-wide and unpatchable (the owner, A45's brief).

### 2.4 Implicit signal paths and shared buffers

| Buffer | What it carries, and between which steps | Declared? |
|---|---|---|
| The frame's `xl`, `xr` | The excitation, from VOICE IN through LOOP's and KORUPT's places to DISSOLVE before, REFERENCE and the wet's wait | Covered by `voiceEdges`, **except RADIO, which also writes it** (§2.5) |
| `dl`, `refL`, `rl`, `ll`/`loopHeard`, `wetL`/`vl`, `pl`, `now` | Each module's sample for its place, and the wet and the aligned values for VOICE OUT | Covered by the place edges and `voiceEdges`. Each reader checks its place |
| `wire.inL`, `loopL`, `koruptL`, `exL`, `wetL`, `outL` | The six voice points the normals read | Covered by the normals' edges, but not ports |
| `waiting[]` (the voice's alignment line, `late` samples) | The dry excitation, DISSOLVE's grains, REFERENCE, MIX, **LEVEL**, the mode weights, the place trim, staging and DISSOLVE's after-controls | Internal to the voice |
| LEVEL | Read by the master from the voice's line (`f.now.level`), so it is aligned with the voice, not with what MASTER IN hears | **A master control routed through the voice** |
| ROOM's clock | `roomSection.begin()` and `end()` wrap the whole plan (RD15). ROOM's three processors are one instance | Order-free by construction |
| The mixer's alignment lines (RD9) | Each channel's delay, classed by tracing its sources through Rings | Internal to the mixer |
| KORUPT's members (`koruptY`, `koruptIL`) | KORUPT's output to its place | Covered by the place edge |

`late` is Rings' latency: 102, 24 and 208 samples at 44.1, 48 and 96 kHz (A23).

### 2.5 Execution-order dependencies (measured)

**How the plan is built.** The plan is a topological order of the declared edges: the voice's chain, the cables, the
normals and the places. Ties are broken by the lowest step index. CV is read at the control rate, so it is
order-free. The master runs after every step (S7). LOOP's late edges are one sample late by design (RT-07).

**The experiment.**
- **Its question:** does any output depend on more than these edges?
- **Its design:** each patch is rendered with its own order, then with 12 random orders that respect every edge.
- **The result:** 21 of 23 patches are identical under every order. They include:
  - the default patch;
  - ROOM, KORUPT and DISSOLVE half on together;
  - DISSOLVE instead;
  - LOOP capturing then playing;
  - both F19 patches;
  - the MASTER IN insert with ROOM on;
  - DP-1 to DP-14.
- **The other 2 depend on the order:**

| Patch | Orders that differ | First difference |
|---|---|---|
| LOCAL alone into VOICE IN, the radio cabled nowhere | 5 of 12 | The second sample, at KORUPT's MIXED (bypassed, so carrying the excitation), when RADIO runs after VOICE IN |
| The same, with the radio into IN 2 | 5 of 12 | The same |

**Cause (read).** `radioNode` uses the frame's excitation, `f.xl`, as its scratch space.
- The output it writes to `wire` is correct.
- But when RADIO runs after VOICE IN, the voice's chain then hears the radio's sample instead of VOICE IN's.
- The voice's own edges do not order RADIO, unless a cable from it reaches the voice.

**Why no build has played it.**
- RADIO is step 0 and has no inputs, so the lowest-index rule always runs it first.
- The fault is latent: one change to the builder's tie-break, or to the steps' order, would expose it.
- **Correction (localized):** RADIO writes its own buffer. Add a test that renders a set of patches under random
  orders, like the experiment.

### 2.6 Module-specific routing exceptions (read)

**VOICE IN (`resonator.audio_in`)**
- It has its own cross-fade (A2), not RD10's gate.
- RADIO and LOCAL keep P1's arithmetic there and are not sanitized again. Every other cable is sanitized.

**KORUPT**
- **MIXED has two scales.**
  - Through a cable, MIXED is `t · y`, with t = 0.126 (−18 dB, A31, provisional).
  - The voice hears the untrimmed `y`, as `x + w(y − x)`, even at w = 1.
- **The voice's arithmetic has two forms.** With a cable into KORUPT IN, it uses another form: bypassed, the voice
  takes the input exactly.
- **KORUPT alone has a true bypass** (S1).
  - ROOM's and DISSOLVE's switches are places only. Cabled, those modules always process.
  - LOOP has a transport instead of a switch.

**DISSOLVE**
- It has two instances. The one after the resonator is internal and not patchable (RD3).
- The trim depends on the place: `kTrim` is {1, 1.39, 1.16, 1.43, 1.58} over OFF, INSTEAD, BEFORE, AFTER and HALF.
- **Instead** (alone): only DISSOLVE's grains wait `late` samples, to sit with the dry path. Only that input of the
  wet is aligned.
- With its before-place suspended, its selector collapses: ALONE and BEFORE count as nowhere, HALF as AFTER.

**The other modules**
- **LOOP** marks a capture as holding static (LI-03) from RADIO's static gain times VOICE IN's weight for the radio,
  whatever cable LOOP IN hears: state read across modules, outside the graph.
- **RINGS:** with its place suspended, the wet hears nothing of the resonator.
- **ROOM's place** reads REVERB OUT, whatever FILTER IN hears.
- **The normals and the cables:** normals are not sanitized, and cables are clamped at ±4 (RD12).

### 2.7 Suspension and running rules (read)

**Suspension**
- **Places:** a place whose edges would close a loop is suspended, whether its switch is on or not (A1, A6).
- **Normals:** a normal that would close a loop is suspended.
- **Cables:** a cable that would close a loop is refused, except into LOOP IN, which reads one sample late (RT-07).

**Running**
- **The general rule** (`hearing()`, at the control rate): a module runs while it is in the voice, or while a cable
  from it reaches a module that runs. ROOM's three are one module here.
- **RINGS** rests when DISSOLVE stands in for it, or when its place is suspended and no cable hears it. It rests only
  once its last sample has been heard, `late` samples on.
- **DISSOLVE** erases its history in pieces once it is deselected and faded (`forgetSome`). Its after-instance does
  the same.
- **ROOM** switched off clears its tails, unless a cable still hears it.
- **KORUPT** reads its input only while needed: in the voice, or heard by a cable. Bypassed, its DSP stops.
- **LOOP** runs only while it captures or sounds.

**Faults and PANIC**
- A non-finite output resets the whole engine, which then plays silence.
- PANIC silences the instrument and every output.

### 2.8 Internal DSP and inter-module connections (requirement 6)

**Legitimately internal** (not to become sockets):
- Rings' models, strum and output limiter.
- DISSOLVE's grain engine and its after-instance (RD3, decided).
- REFERENCE, and the ENGINE / DRY / REFERENCE modes (a listening comparison, not a module).
- The radio's static and detune.
- LOOP's reel.
- KORUPT's tracking and voices. Its SQUARE, OSC and SUB are already outputs.
- ROOM's one clock (FILTER, DELAY and REVERB are already ports).
- The mixer's channel arithmetic and alignment.
- STRIKE's hit detection.
- The master's LEVEL, ceiling and PANIC, and the fault reset.
- The voice's own mix arithmetic: the blends, `kTrim`, the dry path's alignment and MIX (§3, §5).

**Hardcoded inter-module connections** (to become graph):
- The five places, and the chain between them.
- The five normals from portless voice points.
- RADIO's write into the voice's buffer: a fault, not a design.

**Control coupling, not routing** (to stay, but be declared):
- The shared panel.
- COUPLE.
- LEVEL's alignment with the voice.

## 3. Can the graph express the default voice? (requirement 3)

**The test is RT-01.** The default patch must stay the P1 instrument sample for sample, with its digests unchanged.
RT-01's configurations render through LOOP's place (LOOP capturing and playing), KORUPT's (on, and switched mid-render)
and DISSOLVE's and ROOM's (switched mid-render), so transitions count as well as steady state. Each of the voice's
joins is checked two ways (column (b) is **inferred**: no such code exists):
- **(a)** as a plain cable or normal into today's inputs;
- **(b)** as a normal into an input of a VOICE module that keeps today's arithmetic for that join.

**Legend:**
- **E**: bit-exact, RT-01's digests unchanged.
- **T**: exact in steady state; the transitions change.
- **D**: needs the owner's decision.
- **—**: not expressible.

| The join | Arithmetic today | (a) A plain cable or normal | (b) A VOICE input with the same arithmetic |
|---|---|---|---|
| LOOP's return | x + (g · LEVEL) · playback, one expression; IN VOICE fades over 20 ms. The engine's comment: the place uses "the playback, not the output's product, so that the place is P1's arithmetic" | **Not shown exact.** LOOP OUT is the stored product LEVEL · playback; x + that product need not round as the voice's expression does (the compiler may fuse it). And RD10's 5 + 5 ms gate replaces the 20 ms fade | **E** only if the return receives the operands (the playback and LEVEL) and declares its own 20 ms fade. From LOOP OUT alone: not shown exact, so RT-01 re-baselined (R3) |
| KORUPT's return | x + (v · e)(y − x): y untrimmed, e its switch's 20 ms cross (KR-03), v IN VOICE's; bypassed, x | **—** and **D**. A blend is not a cable. A cable carries 0.126 · y (A31), and even untrimmed, x + (y − x) is not always exactly y in floating point | **Not from MIXED.** MIXED already holds the bypass's cross, il + e(t · y − il), so a return reading it cannot reproduce the voice's cross, whatever is decided about the trim. **E** only if the return receives y and e (a declared coupling), with **D** on the trim (A31) for what the cable carries. Otherwise RT-01 re-baselined (R3) |
| DISSOLVE before | x + b(d − x), b from the place weights | **—** | **E** |
| DISSOLVE instead | wet = trim · ((1 − a) · r + a · d), with d delayed by `late` | **—**: no input of a module is aligned | **E**: the input aligns, as the voice's line does now |
| DISSOLVE after | Internal (RD3) | Not a join | **E**: unchanged |
| The place trim (`kTrim`) | By the selector's weights | Not a join | **E**: VOICE's own |
| RINGS' return | 0.5 · r into the wet | **E**: RINGS OUT is already 0.5 · r | **E** |
| The wet → FILTER IN | A normal from a portless point | **E**, once the point is an output port | **E** |
| ROOM's return | v + w(p − v), 20 ms | **—** | **E**, with its declared 20 ms fade |
| The dry → MIX | Aligned by `late`, then MIX, DRY and REFERENCE | **—** | **E**: VOICE's own |
| VOICE OUT → IN 1, MIX OUT → MASTER IN | Normals | **E** | **E** |
| LEVEL | Aligned with the voice | **T**: unaligned, its moves come 24 samples (0.5 ms) earlier at 48 kHz | **E**, kept as the master's declared exception: **D** (keep or drop) |

**Verdict.**
- **(a) does not hold.** With today's cables and normals alone, the default voice cannot be expressed: four joins are
  blends, one is an aligned input, and the dry path is aligned.
- **(b) holds, inferred, with two qualifications.** VOICE keeps that arithmetic as a module. Its sends and returns
  become ordinary ports, and each place becomes a normal into a return. Then every inter-module path is an explicit,
  inspectable, disconnectable connection.
  - For DISSOLVE's, RINGS' and ROOM's returns, the source's output sample is exactly the operand the voice uses now.
  - For LOOP's and KORUPT's, it is not. RT-01's digests stay unchanged only if those two returns also receive their
    operands (LOOP's playback and LEVEL; KORUPT's untrimmed y and its switch's e): a coupling between VOICE and those
    two modules, declared in the port inventory, beside the cable that is seen. Otherwise the digests that render
    through them are re-baselined, an R3 decision for the owner.
- **The cost of (b):**
  - LOOP's and KORUPT's operands, declared, or RT-01 re-baselined (D7);
  - one owner decision, on KORUPT's trim (D2);
  - one declared exception, LEVEL's alignment, the owner's to keep or drop (D4);
  - each return declaring its own fade law, or the owner accepting RD10's (D5).

## 4. Module independence, bypass and fan-out (requirement 4)

| Module | Explicit inputs | Explicit outputs | Bypass | Runs independently? |
|---|---|---|---|---|
| RADIO | (the receiver) | AUDIO, LEVEL, HITS | n/a | Yes, once it stops writing the voice's buffer (§2.5) |
| LOCAL | (the generator) | AUDIO | n/a | Yes |
| MIC | (the microphone) | AUDIO, LEVEL, HITS, BRIGHT | Its enable, 5 ms | Yes. Its CV comes from the shell, apart from its audio |
| LOOP | IN, normal from a portless point | OUT | A transport, not a switch | Yes. Its return into the voice is a place |
| KORUPT | IN, normal from a portless point | MIXED, SQUARE, OSC, SUB, LOCK, TRACK, GLITCH | **True bypass** (S1) | Yes. MIXED has two scales |
| DISSOLVE | IN, normal from a portless point | OUT | **None:** its selector is a place. Cabled, it always runs | Yes. It shares the panel. Its after-instance is internal |
| RINGS | IN, normal from a portless point; six CV inputs (`resonator.*`) | OUT, ODD, EVEN | **None:** always in the voice | Yes, with the rest rule |
| ROOM (FILTER, DELAY, REVERB) | Each IN | Each OUT | **None:** its switch is a place. Cabled, it always runs | Yes, as one instance on one clock |
| MIXER | IN 1 to IN 4 | MIX | Each channel's MUTE | Yes |
| MASTER | IN | (the physical output) | None, by design | Always last |
| VOICE | VOICE IN | VOICE OUT | The modes | No: it holds the places |

**Fan-out.** It is predictable:
- every output feeds any number of inputs;
- an audio input sums up to four cables, each sanitized (RD7, RD12);
- a CV input takes one cable;
- 64 cables in all.

**Bypass.** It is inconsistent: only KORUPT's switch is a bypass.
- **Proposed** (an owner decision, since it changes what ROOM's and DISSOLVE's switches mean):
  - every processor's switch is a true bypass, input to output;
  - "in the voice" is the return's connection, never the switch.
- RINGS stays without a switch: it is the voice.

## 5. Is VOICE still needed? (requirement 5)

**Yes, in a reduced form.** Today VOICE does four things:

1. **It routes.** It holds the places, the chain between them and the portless points. **This should become the
   graph:** each place becomes a normal from the module's output into a VOICE return, and each point becomes a VOICE
   send, an output port normalled into the next module's input.
2. **It mixes.** The four blends, `kTrim`, DISSOLVE instead, REFERENCE and the modes, the dry path's alignment and MIX
   are the curated instrument's DSP, not routing. **This stays in VOICE**, as a module with ordinary ports.
3. **It carries the shared panel.** PITCH, SHAPE, DRIFT, FEEDBACK and TONE drive Rings, DISSOLVE and REFERENCE
   together, and COUPLE scales them. This is control coupling. **It stays, declared.**
4. **It aligns LEVEL.** This belongs to the master. It is kept as a declared exception, or dropped (**D**).

**The factory patch under Option 2.** Proposed: the names are illustrative, and nothing here is registered. **Withdrawn (A49):** the owner's clarification removes every normal; VOICE's functions are assigned again in [EXPLICIT-PATCHING.md](EXPLICIT-PATCHING.md) §1.

```
RADIO AUDIO ──cable──▶ VOICE IN
VOICE SEND 1 (the excitation)        ┄normal┄▶ LOOP IN       LOOP OUT     ┄normal┄▶ VOICE RETURN 1 (sum)
VOICE SEND 2 (after LOOP)            ┄normal┄▶ KORUPT IN     KORUPT MIXED ┄normal┄▶ VOICE RETURN 2 (blend)
VOICE SEND 3 (after KORUPT)          ┄normal┄▶ DISSOLVE IN   DISSOLVE OUT ┄normal┄▶ VOICE RETURN 3 (before, or instead, aligned)
VOICE SEND 4 (after DISSOLVE)        ┄normal┄▶ RINGS IN      RINGS OUT    ┄normal┄▶ VOICE RETURN 4 (the wet)
VOICE WET                            ┄normal┄▶ FILTER IN ┄▶ DELAY IN ┄▶ REVERB IN;   REVERB OUT ┄normal┄▶ VOICE RETURN 5 (blend)
VOICE OUT ┄normal┄▶ MIXER IN 1;   MIX OUT ┄normal┄▶ MASTER IN ──▶ LEVEL ──▶ (GLUE) ──▶ ceiling ──▶ output
```

**How the switches and selectors map.**
- **IN VOICE switches** (LOOP's, KORUPT's, ROOM's) become the return normals' connected bits. Each keeps its own fade.
- **DISSOLVE's selector** keeps its five values as a VOICE setting: whether return 3 goes before, instead, after (the
  internal instance) or half.
- **Every place is then a dashed normal on the patch field.** A double-click disconnects it (S3), as every normal
  already is.
- **An empty patch** is every normal disconnected and VOICE IN uncabled. MASTER IN's normal stays connected unless it
  is disconnected explicitly, because that silences the instrument.

## 6. Internal DSP against inter-module connections (requirement 6)

§2.8 lists both. The rule proposed for every future module:
- **A connection between two modules is always a port pair,** cabled or normalled.
- **Inside a module, anything goes**, so long as the module's ports say what it hears and what it gives.
- **No step may write state that another step reads,** except through `wire`'s ports, or through its own module's
  members.

## 7. Latency, feedback, real-time safety, state and parameters (requirement 7)

**Latency**
- **One module is latent:** Rings, at `late` samples.
- **Two mechanisms compensate for it, and stay:**
  - the voice's line, for the dry path, DISSOLVE instead and the controls;
  - the mixer's alignment, per channel (RD9).
- **Under Option 2,** the voice's line serves VOICE's returns. Nothing else changes.
- **Graph-wide latency compensation is not needed** while Rings is the only latent module. GLUE is required to add
  none ([GLUE.md](GLUE.md)), and DRIFT and the S&H add none.

**Feedback**
- **Three rules today:**
  - cables that would close a loop are refused, except through LOOP IN;
  - normals that would close one are suspended;
  - places that would close one are suspended.
- **Under Option 2, two:** places become normals, so the third rule is the second.
- **RT-07** is qualified on DP-9 only, with LOOP in the voice (A34, carried forward by A46).
  - Under Option 2, LOOP's return becomes a normal. The carry-over then needs RT-07's lines byte for byte again
    (A38's rule). Otherwise RT-07 is qualified again on a fresh set.
  - The path A42 opened (LOOP into KORUPT bypassed, into LOOP) stays untested. A47 registers it.

**Real-time safety**
- **The plan** is plain data of fixed size. It is built off the audio thread and adopted by RD10's fades, with nothing
  allocated.
- **The limits:**

| Limit | Value | Used | Under Option 2 |
|---|---|---|---|
| Inputs | 32, a 32-bit field of disconnected normals (`static_assert`, `Patch.h`) | 28 | About 33 |
| Steps | 32 (32-bit masks) | 18 | About 18 to 20 |
| Modules | 32 | 13 | About 13 |
| Cables | 64 | | |

- **Option 2's returns** need about 5 more inputs: 33, past the limit.
- **DRIFT and the S&H** need about 14 more (each generator's six proposed inputs, SIGNAL IN and TRIGGER IN): about 42,
  or 47 with Option 2's returns. That is past the limit under any option.
- **Widening the fields to 64 bits** is mechanical, a few lines in `Patch.h`. It comes first, under any option.
- **The cost per sample** is unchanged in kind. RT-13 measures it on the next candidate (A46).

**State migration**
- **Today:** the patch string holds the cables and `off|` normals. Four attributes, beside it, hold the switches:
  `dissolvePlace`, `space`, `loop.voice` and `korupt.voice`.
- **Under Option 2:**
  - The switches become `off|` entries of the return normals.
  - **Older states:** a new build reads the attributes and sets the normals from them.
  - **Newer states:** a new build keeps writing the four attributes, derived from the normals, so older builds open
    its states as they do now. Older builds drop the unknown ports and `off|` entries, as A42 and S7 already
    established.
- **Checked by:** RT-10, RT-20(e) and RT-24(j)-style checks, both ways, against the sealed candidates, read only.

**Parameter compatibility**
- **The host's parameters** keep their IDs and order (`kTune` to `kStatic`). The switches are not host parameters but
  state attributes, so no automation changes.
- **The panel's coupling and COUPLE** are unchanged.
- **MIDI targets** (GC-2) are saved by name: the ten knobs, ROOM's nine, KORUPT's five knobs and five choices, LOOP's
  five knobs and five actions, and the mixer's (the ID tables in `Engine.h` and `Room.h`). None is a place switch:
  `space`, `korupt`, `loop.voice`, `korupt.voice` and `dissolvePlace` are settings saved beside them. So Option 2
  changes no MIDI target.

**The master and PANIC, under every option**
- **Every path to the output** goes through MASTER IN, LEVEL, GLUE's place and the ceiling, in that order. The master
  runs after every step, and no socket follows MASTER IN (S7).
- **PANIC** stays instrument-wide.
- **No patch can reach past either.**

## 8. The options

**The basis for the estimates.** This branch's commit times on 2026-12-07:
- A42 revised four semantics in under 1.5 h, from registration to its development evidence. Sealing and its checks
  took about 1 h more.
- A45, MASTER IN (one port, one module and one engine change), took about 1 h from registration to the evidence.
- The owner's reviews, the GUI windows and the held-out runs come on top, and dominate the elapsed time.

### Option 1: incremental (the places stay)

**What it is**
- **(a)** RADIO writes its own buffer, and a random-order test is added (§2.5).
- **(b)** The 32-bit fields are widened to 64 bits.
- **(c)** A trigger type is added before the S&H, or a declared detection on trigger inputs, like STRIKE's. Either is
  already in December 24's P2 scope.
- **(d)** An "empty patch" gesture: every normal disconnected and every place off.
- **(e)** The five voice points are named on the patch field, as sources that cannot be patched.
- **(f)** KORUPT's two scales go to the owner.

**Effort:** hours to about a day.

**Qualification impact**
- **RT-01:** exact. (a) changes no order the builder produces.
- **The rest:** development tests, and A47's held-out set on the next candidate.
- **RT-08's transitions:** unchanged.

**Schedule risk:** low.

**What it does not do.** It does not meet "one authoritative routing graph". The places stay switch state beside the
patch. The voice's chain stays fixed. The empty patch is a gesture over two kinds of state, not a patch.

### Option 2: the whole instrument as a graph, a factory patch (the engine kept)

**What it is**
- Option 1's (a) to (c) first.
- Then VOICE as a module with sends and returns, and the places as normals (§5).
- One bypass rule (§4), if the owner decides it.
- State migration both ways (§7).
- The patch field: the sends and returns shown as sockets with dashed normals, checked as UI-08 to UI-10 were.
- Every demo patch translated, DP-1 to DP-14. Their saved form changes only where a place was set.

**Effort:** about 2 to 4 working days of implementation and development evidence. This is several times A42: it
touches the voice itself, every place, the state, the patch field and every demo patch. Elapsed, with the owner's
review, an audition and a held-out run: about 3 to 6 days.

**Qualification impact**
- **RT-01 is the gate.** Bit-exact by design only with LOOP's and KORUPT's operands declared (§3). Without them, RT-01's
  digests through those places are re-baselined, an R3 decision, before the work goes on. If exactness cannot be kept
  where it was planned, the work stops and goes to the owner.
- **RT-07:** carried over only with its lines byte for byte (A38, A46), otherwise qualified again.
- **RT-08:** the place switches keep their 20 ms law if their inputs declare it. Otherwise RT-08's transitions are
  measured again, which is R3 if a criterion is touched.
- **A47's held-out set,** registered now in terms that survive this choice.
- **State compatibility** both ways, the UI by mouse, and RT-13 on the candidate.

**Schedule risk:** medium.
- **What it competes with on December 24:** the UI requirements, the mixer with GLUE, DRIFT A and B, the S&H,
  triggers and signed CV.
- **Started now,** it lands before DRIFT, GLUE and the S&H, so they are built once, as ports of the final graph.
- **Deferred past December 24,** each module added in the meantime adds to the migration.

### Option 3: a larger routing-engine refactor

**What it is**
- A general graph engine: node instances, block processing and graph-wide latency compensation.
- Generic mixing and cross-fade nodes.
- VOICE dissolved into generic nodes.

**Not needed.**
- The per-sample plan already gives fan-in, normals, suspension, feedback through LOOP and RD10's fades.
- The instrument is a fixed collection: nothing is instantiated at run time.
- Rings is the only latent module.

**Effort:** one to two weeks or more.

**Qualification impact:** RT-01's exactness is at risk, because generic nodes change the order of the arithmetic.
Every held-out set would be needed again, and RT-07 and RT-08 qualified again.

**Schedule risk:** high, against December 24 and January 1 to 5 (feature complete).

## 9. Recommendation

**Option 2, staged, on the existing engine.**

1. **Option 1's (a), (b) and (c).**
   - They are localized and needed under any option.
   - (a) and (b) change no accepted sample.
   - They can go into candidate four with MASTER IN, if the owner wants that candidate before deciding.
2. **VOICE as a module with sends and returns; the places as normals; the state both ways.** RT-01 is the gate.
3. **The bypass rule and the empty patch,** then DRIFT A, B and C and the S&H, as ports of the graph.

**The owner's decisions it needs:**
- **D1:** Option 2, or another.
- **D2:** KORUPT MIXED's trim (A31, provisional): one level for the cable and the voice, and which.
- **D3:** every processor's switch a true bypass. This changes ROOM's and DISSOLVE's switches.
- **D4:** LEVEL aligned with the voice: kept as the master's declared exception, or dropped. Dropped, LEVEL's moves come
  0.5 ms earlier.
- **D5:** whether the switches keep their 20 ms fades, or take RD10's 5 + 5 ms.
- **D6:** what the empty patch disconnects, and whether MASTER IN's normal is among it.
- **D7:** LOOP's and KORUPT's returns: their operands declared as a coupling with VOICE (RT-01 exact), or read from
  their outputs alone (RT-01's digests through them re-baselined, R3).

**What this audit does not settle:**
- Whether two latent modules will ever exist. Graph-wide compensation would then be reconsidered.
- The final names and IDs of the sends, the returns, DRIFT's outputs and the S&H's ports. They are registered with
  their tests, before their code.

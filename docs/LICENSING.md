# WILDBAND — Licensing

**Approved by the owner on 2026-11-27.** Engineering documentation, not legal advice.

## Licence

- **WILDBAND's original code: GNU Affero General Public License, version 3.0 only** — SPDX `AGPL-3.0-only`.
  Full text: [`LICENSE`](../LICENSE).
- **Copyright © 2026 Stephane P. Pericat** (confirmed by the owner as the legal copyright holder).
- **JUCE is used under its AGPLv3 option** (owner's confirmation, 2026-11-27); no commercial JUCE licence covers
  WILDBAND. A distributed WILDBAND binary is therefore AGPL-3.0 as a whole.
- "Only", not "or later": JUCE's own declaration is `AGPL-3.0-only`, and AFTERIMAGE uses the same.
- No licence to the **Shortwav Labs** or **WILDBAND** names, logos or visual identity is implied by the code licence.

## What carries which notice

| Files | Notice |
|---|---|
| Every WILDBAND source file (`src/`, `tests/`, `tools/`, `research/`, `CMakeLists.txt`, `cmake/`, `assets/blender/`) | `SPDX-License-Identifier: AGPL-3.0-only` and the copyright line, at the top |
| `tests/baseline/*` | The same header. They are frozen copies of WILDBAND's own files; the header is the only thing added to them |
| Documentation (`README.md`, `docs/`) and the rendered image `assets/knob/knob.png` | No per-file header; covered by this statement, same licence and holder |
| Third-party licence texts in `licenses/` | **Unmodified.** Each keeps its own terms; they are not relicensed |
| Third-party code brought in later (see below) | Keeps its own licence header and notice, in its own directory, never re-headed as AGPL |

A file with no licence header is **not** free to reuse: its repository's licence and its authorship decide.

## Source distribution obligations (AGPL-3.0, sections 4–6 and 13)

Whenever a WILDBAND binary is given to anyone — a download, the Plugin Jam submission, a build sent to a tester:

1. **Complete corresponding source** for exactly that binary must be offered: this repository at the tagged commit
   the binary was built from, plus the build instructions (the README) and the pinned JUCE commit (fetched by CMake;
   JUCE's source is public at that commit).
2. The binary must be accompanied by the **licence and the notices**: `LICENSE`, `THIRD-PARTY-NOTICES.md` and
   `licenses/` are copied into the app bundle's `Resources` by the build; an installer must also show or include them.
3. **State where the source is**: the About/credits text and the download page must give the repository URL and the
   exact tag. Tag every released build; never ship from an untagged or dirty tree.
4. **Modified versions** distributed by anyone carry the same obligations and must say they were modified.
5. **Section 13 (network use)**: WILDBAND is a local instrument, not a network service, so the remote-interaction
   clause has no practical effect today. It would if any part were ever run as a service for others.
6. Do not add terms that restrict these rights (no extra EULA on the open-source build).
7. Signing and notarization do not change any of this: a notarized binary still needs its source offer.

### Corresponding source: every dependency of the distributed configuration

"Complete corresponding source" means everything needed to rebuild **the binary that was actually shipped**, in the
configuration it was built with — not just this repository. Record, for each release, the exact configure command
and every external source it pulled in:

| Dependency | When it is compiled in | What the source offer must identify |
|---|---|---|
| WILDBAND (this repository) | always | the release tag |
| JUCE | always | commit `d60b7a78030661574a615b586d9325ba7a7fa7dd` (pinned in `CMakeLists.txt`) |
| Third-party code inside JUCE (zlib, HarfBuzz, SheenBidi, LunaSVG/PlutoVG, libpng, IJG jpeglib) | always, via JUCE | covered by the JUCE commit; licence texts in `licenses/` |
| VST3 SDK, AudioUnitSDK | plugin builds | covered by the JUCE commit; licence texts in `licenses/` |
| **Rings** (`pichenettes/eurorack` at `f4cfa7697095a28d292bff758beb51deb49b5a86`) and **stmlib** (`pichenettes/stmlib` at `e3bd7c9cc00e4364166f9905c0509b6ffd0535ec`), MIT | always | both repositories and commits (pinned and verified in `CMakeLists.txt`), and the files themselves in the source archive: a link to another server is not enough; `licenses/Rings-stmlib-MIT.txt` in the bundle; the files compiled are `licenses/rings-manifest.csv` |
| Any other optional upstream enabled at configure time | **only if enabled** | the upstream repositories and exact commits, and their licence texts in the bundle. A build that enables an optional upstream ships that upstream's source obligations too |

A release built from a configuration not listed here is not ready to ship.

### Release checklist

- [ ] Tag the commit; build from a clean checkout of the tag.
- [ ] The source archive contains WILDBAND's tagged source **and** the pinned JUCE, Rings and stmlib sources (and any recorded override of
      them), so that it builds without the network: `-DFETCHCONTENT_SOURCE_DIR_JUCE` and `-DEURORACK_DIR`. `ctest -R rings_manifest` passes.
- [ ] Record the exact configure command; list every optional upstream it enables, with repository and commit.
- [ ] Regenerate `THIRD-PARTY-NOTICES.md` from `JUCE.spdx.json` and the release build's dependency files
      (the AU/VST3 targets add the VST3 SDK and AudioUnit SDK).
- [ ] `LICENSE`, `THIRD-PARTY-NOTICES.md`, `licenses/` present inside every bundle and in the installer.
- [ ] Credits text names the licence, the repository URL and the tag.
- [ ] Every third-party source directory still carries its own licence file and headers.
- [ ] No recording, sample or broadcast audio in the repository, the bundle or the demo material without rights.
- [ ] The reuse disclosure below is up to date.

## Plugin Jam: reuse disclosure

The contest requires a public repository under an OSI-approved licence (AGPL-3.0 is one) and disclosure of reused
code and third-party material. **As of this commit:**

| What | Origin | Licence | How it is used |
|---|---|---|---|
| JUCE 9.0.5 | JUCE / Raw Material Software | AGPL-3.0-only (chosen option) | Application framework, fetched at build time; not in this repository |
| Third-party code inside JUCE (zlib, HarfBuzz, SheenBidi, LunaSVG/PlutoVG, libpng, IJG jpeglib) | their authors | Zlib, MIT variants, Apache-2.0, libpng-2.0, IJG | Compiled in through JUCE; texts in `licenses/` |
| Patch graph validation and plan hand-off (`src/Patch.h`: `Graph::check`, port/connection types, `PlanMailbox`) | **TALORA** (`shortwavlabs/modulo`, private, by the same author) | Released here under AGPL-3.0-only with the owner's authorization | Re-typed from TALORA's routing layer and hand-off; no TALORA file is included. Authorization covers TALORA's architectural concepts, not its codebase, its Mutable Instruments integration or its assets |
| Test-harness and measurement patterns (plain `CHECK` macro, allocation gate, host-time late-callback counting, pinned-JUCE CMake layout) | **AFTERIMAGE** (`shortwavlabs/after-image`, AGPL-3.0-only, same author) | AGPL-3.0-only | Patterns re-typed; no AFTERIMAGE file is included. Its Freesound test recordings are **not** used |
| "Dissolve" voice experiment (`src/Dissolve.h`) | New for WILDBAND, after the TRACE → CLOUD idea described for AFTERIMAGE | AGPL-3.0-only | Shares no code with AFTERIMAGE |
| Research harness candidates (Korupt, Wyrd, Drift) | `shortwavlabs/vcv-tapestry` (GPL-3.0-or-later, same author); Korupt also uses VCV Rack SDK headers (GPL-3.0-or-later with a plugin exception); Drift and Wyrd use the Vult runtime (MIT, © 2015 Leonardo Laguna Ruiz) | as stated | **Compiled from their own repository when its path is given to CMake; none of their code is in this repository** (the products' own ports of Korupt, Wyrd's ROOM and Drift are separate rows) |
| Rings resonator DSP and `stmlib` (LAB voice today; the production resonator in P1-R, `docs/p1/RINGS-PRODUCTION-PLAN.md`) | Émilie Gillet, Mutable Instruments — upstream `pichenettes/eurorack` at `f4cfa76`, `stmlib` at `e3bd7c9` | MIT | Fetched by CMake at the pinned commits and compiled unmodified but for one recorded override, `third_party/overrides` (MIT, marked as modified); otherwise not in this repository. `src/RingsVoice.h` is WILDBAND's own adapter around upstream's public interface. Notice in `licenses/Rings-stmlib-MIT.txt` |
| ROOM's delay and reverb (`src/Room.h`, on ROOM's branch with its code) | **Wyrd**, in `shortwavlabs/vcv-tapestry` at `48517c8`, `src/dsp/wyrd-dsp.h`: `TimeFilterExperiment`, `WyrdAmbientReverb` and the helpers they use. The owner's own code (below) | **AGPL-3.0-only**, by the owner's decision of 2026-12-04; in Tapestry the same code stays GPL-3.0-or-later | Extracted and modified for WILDBAND (below); no Vult code, no Rack SDK code |
| LOOP's reel, splices and grains (`src/Loop.h`, on LOOP's branch) | `shortwavlabs/vcv-tapestry` at `48517c8`: `src/dsp/tapestry-core.h`, `tapestry-buffer.h`, `tapestry-splice.h`, `tapestry-grain.h`, `tapestry-dsp.h`. The owner's code per its git history; **the owner's confirmation pending** ([p1/LOOP.md](p1/LOOP.md), LD1) | GPL-3.0-or-later, kept | Ported and modified (below); combined with WILDBAND's AGPL-3.0 code under GPLv3 §13. No Rack SDK types; no file import or export |
| DRIFT A and B (`src/Drift.h`; A68) | `shortwavlabs/vcv-tapestry` at `48517c8`: `src/dsp/generated/drift_core.cpp`, generated from the owner's `src/dsp/vult/drift_core.vult`, and its wrapper `src/dsp/drif-dsp.h`. The owner's code | GPL-3.0-or-later, kept | Ported by hand, expression for expression, with no Vult runtime ([DRIFT: provenance](#drift-provenance-a68-p2drift-auditmd)) |
| AI assistance | Claude (Anthropic) | — | Much of this repository's code and documentation was written with AI assistance under the owner's direction; commits carry `Co-Authored-By` trailers. The owner is the copyright holder |
| Knob image | Rendered with Blender from `assets/blender/knob.py` | AGPL-3.0-only | Placeholder asset |
| Radio stations | Third-party broadcasters | — | Only public stream addresses are in the source; no audio is stored or distributed. Use of broadcast audio in the contest film needs separate rights |

**Planned, not yet in the repository** (each will be added to the table when it lands, with its notices):

| Planned | Origin | Licence | Constraint |
|---|---|---|---|
| Rings as the resonator (chosen 2026-11-30) | as in the table above | MIT | Fetched at the pinned commit, not vendored (owner's decision). Never the hardware design files (CC BY-SA), AVR code (GPL-3.0), the "Mutable Instruments" name as branding, or TALORA's private adapters beyond concepts |
| Korupt | `vcv-tapestry` | GPL-3.0-or-later | As above, and the Rack SDK types are replaced, not copied. **The port is on Korupt's branch** (`src/Korupt.h`, [p1/KORUPT.md](p1/KORUPT.md)); in the instrument only after the owner's audition |
| Wyrd's Vult core | `vcv-tapestry`, generated from the owner's Vult sources (reproduced byte for byte with `vultc` 0.4.15) | GPL-3.0-or-later; Vult runtime MIT | Keep the Vult runtime's MIT notice; keep the `.vult` sources and the exact generator command with the generated files |
| AU / VST3 wrappers | JUCE; VST3 SDK 3.8.0 (MIT); AudioUnitSDK 1.1.0 (Apache-2.0) | as stated | **Present** on the plugin-proof branch; texts in `licenses/`, rows in the notices |

## ROOM's delay and reverb: provenance (the owner's decision 1, 2026-12-04)

- **Source:** `shortwavlabs/vcv-tapestry` (public) at `48517c80c8adfeb5c53b724c880807466ed10cc0`, file `src/dsp/wyrd-dsp.h`. Used: `TimeFilterExperiment` (the delay), `WyrdAmbientReverb` (the reverb) and the helpers they need (`DcBlocker`, `OnePoleLowpass`, `ControlSmoother`, `DelayAllpass`, `ReverbDelayLine`, `clampf`, `lerpf`, `smoothstep`, `normalizedKnobToFrequency`). Not used: the Vult core (`generated/wyrd_core.h`, which the header includes), `WyrdCoreProcessor`, `StrengthProcessor`, `AgitationGenerator`, `WyrdEngine`, and the VCV module's files.
- **Authorship, verified again on 2026-12-04:** both commits that touch the file at `48517c8` are the owner's, with no co-author trailer; the file names no other source or author. The automated-agent commits in that repository do not touch it.
- **Licence:** the owner, as the copyright holder, incorporates these portions into WILDBAND under AGPL-3.0-only. This covers only them: Tapestry's own licence (GPL-3.0-or-later) is not changed, and no third-party code is relicensed by it.
- **Modifications** (each also listed in `src/Room.h`'s header): extracted without the Vult include; Rack's ±5 V scaling and the colored feedback of Wyrd's core removed; memory sized at `prepare()` for the rate instead of fixed for 384 kHz; coefficients at control rate; the allpasses read with linear interpolation; ROOM's control mapping (AGE, REPEATS, DECAY, SIZE, TIME); the loops' gains remapped to decay below the stop within a bounded time; at the stop, the loops hold what they have losslessly (the delay's tape recirculated unchanged, the reverb's tank undamped), under a ceiling on what they feed back; a DC blocker inside each loop below the stop; the delay's noise gated by its input's activity; delay lines invalidated by a count of samples written (PANIC, CLEAR, reset) and read by age; the `1e-24` offsets removed and small values flushed so that silence reaches zero; two delays, one per channel, for stereo, the reverb fed their mid.

## Korupt: provenance (on Korupt's branch; KORUPT.md)

- **Source:** `shortwavlabs/vcv-tapestry` (public) at `48517c80c8adfeb5c53b724c880807466ed10cc0`: `src/dsp/korupt-dsp.h`, and the per-channel path of `src/Korupt.cpp`. The owner's code alone (`git log --format=%an`, 2026-12-04). Its tests (`src/tests/test_korupt.cpp`) are re-typed in `tests/KoruptTests.cpp`.
- **Licence:** GPL-3.0-or-later, kept (`src/Korupt.h` and both test files carry it); combined with WILDBAND's AGPL-3.0 code under GPLv3 §13. **The owner kept GPL-3.0-or-later (KD3, 2026-12-04)**, with attribution, provenance and these notices. KQ-02 establishes that the product has no upstream Rack or Tapestry header or build dependency; the product contains Tapestry-derived KORUPT code by design. The open items below stay for release qualification.
- **Modifications** (also in `src/Korupt.h`'s header): the Rack SDK's `RCFilter`, `ExponentialFilter`, `ExponentialSlewLimiter`, `SchmittTrigger` and `clamp` replaced by the file's own types computing the same arithmetic (no Rack code copied; KQ-01 proves equality, KQ-02 that no Rack or Tapestry code reaches the product); one channel; no CV inputs, lights or polyphony; the module's ±5 V scaling removed; floating-point contraction off.

## LOOP: provenance (on LOOP's branch; p1/LOOP.md)

- **Source:** `shortwavlabs/vcv-tapestry` (public) at `48517c80c8adfeb5c53b724c880807466ed10cc0`: `src/dsp/tapestry-core.h`, `tapestry-buffer.h`, `tapestry-splice.h`, `tapestry-grain.h` and `tapestry-dsp.h`. `src/Tapestry.cpp` was read only for how the module drives them. Its tests (`src/tests/test_tapestry.cpp`) are re-typed in `tests/LoopTests.cpp` (LQ-03).
- **Authorship:** `git log --format=%an` (2026-12-05) shows the owner alone on these paths, with no co-author trailers. Recorded as "per git history": **the owner's confirmation is pending** (LOOP.md, LD1). The licence does not depend on it.
- **Licence:** GPL-3.0-or-later, kept (`src/Loop.h` and both test files carry it); combined with WILDBAND's AGPL-3.0 code under GPLv3 §13. LQ-02 establishes that the product has no upstream Tapestry or Rack header or build dependency; the product contains Tapestry-derived LOOP code by design. LQ-01 compiles the original in place, from its own repository, in a test target only.
- **Modifications** (also in `src/Loop.h`'s header): only what WILDBAND drives is ported (a capture replaces; PLAY normalled high; Mix 1; Select 0, where ORGANIZE is inert; no clock, CV, sound-on-sound blend, new-splice recording, auto-level, envelope, effects, deletion, reels or file import and export; overdub was ported on 2026-12-09, LOOP.md §11); the reel sized at `prepare()` for 8 s at the rate and cleared logically; 16 splices in a fixed array; every wrap in O(1) with the loop's own result; floating-point contraction off.

## DRIFT: provenance (A68; p2/DRIFT-AUDIT.md)

- **Source:** `shortwavlabs/vcv-tapestry` (public) at `48517c80c8adfeb5c53b724c880807466ed10cc0`: `src/dsp/vult/drift_core.vult`, the C++ generated from it (`src/dsp/generated/drift_core.cpp` and `.h`), and the wrapper `src/dsp/drif-dsp.h`. `src/Drift.cpp` and `src/Drift.hpp` were read only for the module's defaults and ranges. Its tests (`src/tests/test_drift.cpp`) are re-typed in `tests/DriftTests.cpp` (DQ-03). Digests in [p2/DRIFT-AUDIT.md](p2/DRIFT-AUDIT.md).
- **Authorship:** the owner's alone per git history (four commits, 2026-08-06 and 2026-08-07, no co-author trailers), and confirmed by the owner ([p1/LOOP-L0.md](p1/LOOP-L0.md): "given for Korupt, Wyrd and Drift").
- **Licence:** GPL-3.0-or-later, kept (`src/Drift.h` and both test files carry it); combined with WILDBAND's AGPL-3.0 code under GPLv3 §13. The port contains no Vult runtime code: every function it uses is `drift_core.vult`'s. The Vult runtime (`vultin.cpp`, MIT) is compiled from Tapestry's own checkout into the reference test only (DQ-01); DQ-02 checks that no Tapestry, Vult or Rack file reaches the product.
- **Modifications** (also in `src/Drift.h`'s header): the seed is given (A: the original's; B: WILDBAND's); a new segment is reported; run at the control rate; the output in units of 5 V, clamped to ±1; Signal B the clamped sum of the input's cables; the module, its lights and three of its four results not ported; floating-point contraction off.

## Combining GPL-3.0 and AGPL-3.0 code

GPLv3 §13 and AGPLv3 §13 each allow a work under one to be combined with a work under the other; each part stays
under its own licence, and the AGPL's network clause applies to the combination. So GPL-3.0-or-later files from
`vcv-tapestry` can live in WILDBAND **as GPL-3.0-or-later files**. As their sole author the owner could also
relicense them; that is not assumed, except where the owner has decided it: ROOM's delay and reverb (above). (An engineer's reading; see the open questions.)

## Still open (owner or lawyer)

- Whether AI-assisted authorship affects ownership or the ability to license, and how it should be credited.
- Exact notice wording an installer must show for the Apache-2.0 and IJG components.
- Whether default third-party station addresses and names may ship, and rights for broadcast audio in the film.
- Whether reimplementing Korupt without the Rack types leaves any Rack-licence question.
- Status of Vult compiler output (assumed: the owner's work, plus the MIT runtime notice).

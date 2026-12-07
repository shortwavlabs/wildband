# RT-16 after A31: KORUPT's patch outputs at −18 dB, and DC blockers

Rendered by `build/wildband_voice_lab <folder> routing-gain` from the source of the commit that adds this file (the trim built, the lab's DC blocker a lab-only hook). The renders themselves go into each candidate (`renders/gain/`); this is the lab's report, unchanged below the line. The design and decision: [ROUTING.md, A31](../ROUTING.md).

**What it shows** (A: this engine with the trim at 1, KORUPT's patch outputs as `e9fa44c` gave them)

- **The trim** moves the patches through KORUPT from 0.6 to 5.3 dB below the ceiling (A) to 2.2 to 22.3 dB below it (B; DP-8, the closest, has the voice and three other paths on), and its patch outputs from about 0 dBFS RMS to about −18. DP-3 plays at −22.4 LUFS, beside DP-1's −23.4 (the radio through LOOP). The trim is one gain: each patch output is exactly 0.12589254 × what it was (RoutingTests, `koruptTrim`), so its shape, its transients and its low end are those of A at a lower level (below 40 Hz: −15.1 / −15.3, −11.4 / −13.5, −17.2 / −17.2 dB of the whole; the share moves only where the mix around KORUPT changes). The square's DC falls with it, +0.191 → +0.024.
- **The DC blocker is not transparent on KORUPT's square outputs.** A one-pole high-pass at 5 Hz passes each edge whole; where the square holds longer than its 32 ms time constant, the level has decayed towards zero and the edge reaches the full step, twice the square's peak. The square's peak rises from −17.3 to −11.9 dBFS (+5.4 dB) for the same RMS; the master's peak rises up to +2.5 dB (sub-direct: crest 0.7 → 3.3 dB) and the sub-oscillator's waveform tilts. After the trim, the master's DC is at most 0.0028 (DP-8, with the voice on).
- **On LOOP's output it is transparent in this measure, and removes DC where there is some.** At the defaults LOOP's output carries no DC (−0.000). At its knobs at 1 (DP-1-loop-at-1, RT-16's case) it is mostly DC, −0.017 against −34.8 dBFS RMS: DENSITY and SIZE at 1 replay the same few milliseconds. The blocker takes the master's DC from −0.0087 to 0.0000, its share below 40 Hz from −0.4 to −16.5 dB of the whole, and its peak down 5.6 dB: no overshoot. What it removes there is LOOP's own near-static output, so it changes LOOP's sound at that setting.
- **Not measured here:** RT-17 (RP-21 through cables), which A31 schedules after this design is settled.

---

# KORUPT's patch outputs at -18 dB, and DC blockers, matched by loudness

docs/p2/ROUTING.md, A31. `wildband_voice_lab <folder> routing-gain`. Each patch in three versions: **A** this engine with the trim at 1 (KORUPT's patch outputs as `e9fa44c` gave them, the rest as built); **B** as built (KORUPT's four patch outputs at -18 dB; its place in the voice unchanged); **C** B with a one-pole DC blocker at 5 Hz on KORUPT's four patch outputs and on LOOP's, in this lab only (not in the candidate). The radio's stand-in (1.6 x the test source at 0.73 fs, as RT-16), LOCAL silent, KORUPT and ROOM on, LOOP capturing at 0.5 s and playing from 1.5 s; 12 s at 48 kHz, measured from 2 s. Loudness: ITU-R BS.1770-4 integrated. The files: the three versions of a patch brought to one target, -23 LUFS unless a peak above -1 dBFS lowers it for all three. Nothing is clipped or limited after the instrument.

## The meter's own check

- 997 Hz, full scale, one channel: -3.010 LKFS (expected -3.01)
- 997 Hz, -23 dBFS, both channels: -23.000 (expected -23.0)
- the same, then 10 s of silence: -23.066 (expected -23.066: the blocks across the tone's end; -26.0 without the gate)
- **pass** (each within 0.05 LU)

## The patches

- **DP-3**: `radio.audio_out|korupt.audio_in;korupt.mixed_out|mixer.in_2`
- **DP-4**: `radio.audio_out|korupt.audio_in;korupt.mixed_out|rings.audio_in;rings.audio_out|mixer.in_2;korupt.subharmonic_out|mixer.in_3`
- **DP-7**: `loop.audio_out|korupt.audio_in;korupt.mixed_out|space.delay_in;space.reverb_out|mixer.in_2`
- **DP-8**: `radio.audio_out|korupt.audio_in;radio.audio_out|dissolve.audio_in;radio.audio_out|space.filter_in;radio.audio_out|loop.audio_in;korupt.mixed_out|mixer.in_2;dissolve.audio_out|mixer.in_3;loop.audio_out|mixer.in_4;space.reverb_out|mixer.in_4`
- **DP-1**: `radio.audio_out|loop.audio_in;loop.audio_out|mixer.in_2`
- **sub-direct**: `korupt.subharmonic_out|mixer.in_2 (channel 1 muted)`
- **DP-1-loop-at-1**: `radio.audio_out|loop.audio_in;loop.audio_out|mixer.in_2 (LOOP's knobs at 1)`

## At the master, as played

| patch | version | LUFS | peak dBFS | dB below the ceiling | DC L / R | below 40 Hz, dB of the whole | crest dB |
|---|---|---|---|---|---|---|---|
| DP-3 | A-untrimmed | -5.4 | -4.9 | 3.9 | +0.0069 / +0.0069 | -15.1 | 2.8 |
| DP-3 | B-trimmed | -22.4 | -21.4 | 20.4 | +0.0007 / +0.0007 | -15.3 | 3.3 |
| DP-3 | C-trimmed-dc5 | -22.4 | -19.8 | 18.8 | +0.0001 / +0.0001 | -15.9 | 4.9 |
| DP-4 | A-untrimmed | -5.1 | -4.6 | 3.6 | -0.0048 / -0.0048 | -11.4 | 2.3 |
| DP-4 | B-trimmed | -19.4 | -12.5 | 11.5 | -0.0007 / -0.0007 | -13.5 | 9.5 |
| DP-4 | C-trimmed-dc5 | -19.4 | -12.3 | 11.3 | +0.0001 / +0.0001 | -15.0 | 9.7 |
| DP-7 | A-untrimmed | -6.9 | -3.5 | 2.5 | +0.0163 / +0.0159 | -11.9 | 5.6 |
| DP-7 | B-trimmed | -23.7 | -16.9 | 15.9 | +0.0015 / +0.0014 | -12.2 | 8.9 |
| DP-7 | C-trimmed-dc5 | -23.7 | -17.0 | 15.9 | +0.0000 / +0.0000 | -12.7 | 9.0 |
| DP-8 | A-untrimmed | -3.9 | -1.6 | 0.6 | +0.0100 / +0.0101 | -14.9 | 4.6 |
| DP-8 | B-trimmed | -11.7 | -3.2 | 2.2 | +0.0028 / +0.0028 | -15.7 | 10.7 |
| DP-8 | C-trimmed-dc5 | -11.7 | -3.2 | 2.2 | +0.0022 / +0.0022 | -15.9 | 10.8 |
| DP-1 | A-untrimmed | -23.4 | -14.0 | 12.9 | -0.0001 / -0.0001 | -28.2 | 11.7 |
| DP-1 | B-trimmed | -23.4 | -14.0 | 12.9 | -0.0001 / -0.0001 | -28.2 | 11.7 |
| DP-1 | C-trimmed-dc5 | -23.4 | -14.0 | 13.0 | -0.0000 / -0.0000 | -28.5 | 11.7 |
| sub-direct | A-untrimmed | -4.8 | -6.3 | 5.3 | -0.0032 / -0.0032 | -17.2 | 0.6 |
| sub-direct | B-trimmed | -21.9 | -23.3 | 22.3 | -0.0004 / -0.0004 | -17.2 | 0.7 |
| sub-direct | C-trimmed-dc5 | -21.9 | -20.8 | 19.8 | +0.0000 / +0.0000 | -17.6 | 3.3 |
| DP-1-loop-at-1 | A-untrimmed | -47.9 | -35.7 | 34.7 | -0.0087 / -0.0086 | -0.4 | 5.1 |
| DP-1-loop-at-1 | B-trimmed | -47.9 | -35.7 | 34.7 | -0.0087 / -0.0086 | -0.4 | 5.1 |
| DP-1-loop-at-1 | C-trimmed-dc5 | -47.9 | -41.3 | 40.3 | +0.0000 / -0.0000 | -16.5 | 10.1 |

## The routed outputs, as played (RMS / peak dBFS, DC; both sides)

| patch | version | `korupt.mixed_out` | `korupt.square_out` | `korupt.oscillator_out` | `korupt.subharmonic_out` | `loop.audio_out` |
|---|---|---|---|---|---|---|
| DP-3 | A-untrimmed | -0.7 / 2.6, +0.011 | -0.0 / 0.7, +0.191 | -0.0 / 0.7, -0.001 | -0.0 / 0.7, -0.011 | -19.6 / -7.8, -0.000 |
| DP-3 | B-trimmed | -18.7 / -15.4, +0.001 | -18.0 / -17.3, +0.024 | -18.0 / -17.3, -0.000 | -18.0 / -17.3, -0.001 | -19.6 / -7.8, -0.000 |
| DP-3 | C-trimmed-dc5 | -18.7 / -13.7, +0.000 | -18.4 / -11.9, +0.000 | -18.1 / -14.8, +0.000 | -18.1 / -12.4, +0.000 | -19.6 / -7.8, -0.000 |
| DP-4 | A-untrimmed | -0.7 / 2.6, +0.011 | -0.0 / 0.7, +0.191 | -0.0 / 0.7, -0.001 | -0.0 / 0.7, -0.011 | -19.6 / -7.8, -0.000 |
| DP-4 | B-trimmed | -18.7 / -15.4, +0.001 | -18.0 / -17.3, +0.024 | -18.0 / -17.3, -0.000 | -18.0 / -17.3, -0.001 | -19.6 / -7.8, -0.000 |
| DP-4 | C-trimmed-dc5 | -18.7 / -13.7, +0.000 | -18.4 / -11.9, +0.000 | -18.1 / -14.8, +0.000 | -18.1 / -12.4, +0.000 | -19.6 / -7.8, -0.000 |
| DP-7 | A-untrimmed | -0.9 / 2.6, +0.014 | -0.0 / 0.7, +0.314 | -0.0 / 0.7, -0.002 | -0.0 / 0.7, +0.000 | -19.6 / -7.8, -0.000 |
| DP-7 | B-trimmed | -18.9 / -15.4, +0.002 | -18.0 / -17.3, +0.040 | -18.0 / -17.3, -0.000 | -18.0 / -17.3, +0.000 | -19.6 / -7.8, -0.000 |
| DP-7 | C-trimmed-dc5 | -19.0 / -13.6, +0.000 | -18.9 / -12.0, +0.000 | -18.1 / -14.6, -0.000 | -18.2 / -13.1, +0.000 | -19.6 / -7.8, -0.000 |
| DP-8 | A-untrimmed | -0.7 / 2.6, +0.011 | -0.0 / 0.7, +0.191 | -0.0 / 0.7, -0.001 | -0.0 / 0.7, -0.011 | -19.6 / -7.8, -0.000 |
| DP-8 | B-trimmed | -18.7 / -15.4, +0.001 | -18.0 / -17.3, +0.024 | -18.0 / -17.3, -0.000 | -18.0 / -17.3, -0.001 | -19.6 / -7.8, -0.000 |
| DP-8 | C-trimmed-dc5 | -18.7 / -13.7, +0.000 | -18.4 / -11.9, +0.000 | -18.1 / -14.8, +0.000 | -18.1 / -12.4, +0.000 | -19.6 / -7.8, -0.000 |
| DP-1 | A-untrimmed | -0.7 / 2.6, +0.011 | -0.0 / 0.7, +0.191 | -0.0 / 0.7, -0.001 | -0.0 / 0.7, -0.011 | -19.6 / -7.8, -0.000 |
| DP-1 | B-trimmed | -18.7 / -15.4, +0.001 | -18.0 / -17.3, +0.024 | -18.0 / -17.3, -0.000 | -18.0 / -17.3, -0.001 | -19.6 / -7.8, -0.000 |
| DP-1 | C-trimmed-dc5 | -18.7 / -13.7, +0.000 | -18.4 / -11.9, +0.000 | -18.1 / -14.8, +0.000 | -18.1 / -12.4, +0.000 | -19.6 / -7.8, -0.000 |
| sub-direct | A-untrimmed | -0.5 / 2.6, +0.008 | -0.1 / 0.8, +0.090 | -0.1 / 0.7, -0.001 | -0.0 / 0.7, -0.007 | -19.6 / -7.8, -0.000 |
| sub-direct | B-trimmed | -18.5 / -15.4, +0.001 | -18.1 / -17.2, +0.011 | -18.1 / -17.3, -0.000 | -18.0 / -17.3, -0.001 | -19.6 / -7.8, -0.000 |
| sub-direct | C-trimmed-dc5 | -18.5 / -14.1, -0.000 | -18.1 / -12.1, -0.000 | -18.1 / -15.8, -0.000 | -18.0 / -14.8, +0.000 | -19.6 / -7.8, -0.000 |
| DP-1-loop-at-1 | A-untrimmed | -0.7 / 2.6, +0.011 | -0.0 / 0.7, +0.191 | -0.0 / 0.7, -0.001 | -0.0 / 0.7, -0.011 | -34.8 / -29.7, -0.017 |
| DP-1-loop-at-1 | B-trimmed | -18.7 / -15.4, +0.001 | -18.0 / -17.3, +0.024 | -18.0 / -17.3, -0.000 | -18.0 / -17.3, -0.001 | -34.8 / -29.7, -0.017 |
| DP-1-loop-at-1 | C-trimmed-dc5 | -18.7 / -13.7, +0.000 | -18.4 / -11.9, +0.000 | -18.1 / -14.8, +0.000 | -18.1 / -12.4, +0.000 | -45.3 / -35.2, -0.000 |

## Matched by loudness (the files)

| patch | target LUFS | gains A, B, C dB | written, read back LUFS A, B, C | match |
|---|---|---|---|---|
| DP-3 | -23.0 | -17.6, -0.6, -0.6 | -23.00, -23.00, -23.00 | yes |
| DP-4 | -23.0 | -17.9, -3.6, -3.6 | -23.00, -23.00, -23.00 | yes |
| DP-7 | -23.0 | -16.1, +0.7, +0.7 | -23.00, -23.00, -23.00 | yes |
| DP-8 | -23.0 | -19.1, -11.3, -11.3 | -23.00, -23.00, -23.00 | yes |
| DP-1 | -23.0 | +0.4, +0.4, +0.4 | -23.00, -23.00, -23.00 | yes |
| sub-direct | -23.0 | -18.2, -1.1, -1.1 | -23.00, -23.00, -23.00 | yes |
| DP-1-loop-at-1 | -23.0 | +24.9, +24.9, +24.9 | -23.00, -23.00, -23.00 | yes |

Every written set matched within 0.1 LU.

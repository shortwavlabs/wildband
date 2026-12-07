# RT-16: gain staging through the routing, measured, not changed

**What this is.** [ROUTING.md](../ROUTING.md) §8 and RT-16: a report, not a check. No DSP or staging was changed, and nothing here is staged. RP-21's maximum reachable drive for the new paths was written down before this ran (A24, `45e43eb`).

**How it was measured.** `build/wildband_routing_tests --gain FILE` (`tests/RoutingTests.cpp`, `gainReport`), the engine as at `757cde4` (no engine change since), 48 kHz, 64-sample blocks, deterministic (two runs, the same numbers). For each audio output in §3:
- **Patch:** the default patch, with the output cabled into `mixer.in_2` so that its module runs (A9); the voice and the mixer are measured where they are.
- **Source:** the radio fixture (1.6 × the test source at 0.73 fs, as RT-07 and RT-08), LOCAL (the test source) into the resonator in the radio's place, or silence.
- **Settings:** the defaults, or **knobs at 1**: every knob of that output's module at 1 (the voice's for the radio, LOCAL, the resonator and Rings; KORUPT's, LOOP's or ROOM's) and channel 2's LEVEL at 1; for the mixer, its four LEVELs at 1. Knobs at 1 is not the loudest setting: for ROOM and the resonator it is quieter than the defaults.
- LOOP captures at 0.25 s and plays from 1 s. RMS, peak and DC over 1 to 4 s, each side. −180 means exactly nothing.

**Where each output is clamped or clipped next.** Into a module's input through a cable: RD12's clamp at ±4 (+12.0 dBFS). Into the mixer: no clamp; the channel's LEVEL (at most +5.0 dB), then the master's tanh ceiling at 0.89, past which nothing goes. The voice reaches channel 1 by its normal, unclamped (P1's arithmetic).

**What it shows** (dBFS):
1. **Nothing reaches RD12's clamp** at these settings. The highest peak at any output is +2.6 (1.35), at `korupt.mixed_out`.
2. **KORUPT's outputs sit about 16 to 27 dB above the rest.** Its raw voices (`square_out`, `oscillator_out`, `subharmonic_out`) are full-scale squares: 0.0 RMS, +0.7 peak. `mixed_out` is −0.9 RMS at the defaults and up to +2.1 at its knobs at 1, peak +2.6. The voice, the resonator, Rings' outputs, DISSOLVE, LOOP and ROOM run at −17 to −27 RMS at the defaults, with peaks from −2.3 to −12.8. So a KORUPT output patched to a channel at unity drives the master ceiling hard. DP-3's and DP-7's meters above 1.0 (1.35 and 1.67, A23) are this, after the mixer. Registered: KORUPT into the resonator 16 to 24 dB above the radio's staging (KORUPT.md §10).
3. **DC.** KORUPT's raw square carries +0.25 (+0.24 with LOCAL), as §8 records (the voices raw, RD13). `mixed_out` carries +0.012 at the defaults, +0.12 at its knobs at 1. LOOP at its knobs at 1 is mostly DC: −0.061 of 0.065 RMS with the radio fixture, +0.021 of 0.022 with LOCAL. That is LOOP's registered arithmetic: at DENSITY 1 and SIZE 1 the grains replay the same few milliseconds ([LOOP.md](../../p1/LOOP.md), LQ-11's drives). Every other output is under ±0.001.
4. **`room.audio_out` is silent** throughout: MIC is off, and no shell turns it on in this candidate (A18, A21).
5. **The mixer at its four LEVELs at 1** is 5.0 dB above the defaults, as (1 / 0.75)² says.

**For the owner, nothing done** (each would change an accepted sound, so it would go through comparative renders):
- (a) A fixed trim on KORUPT's patch outputs (not its place in the voice), to bring them near the voice's level, about −18 dB.
- (b) A DC blocker on KORUPT's raw outputs and on `loop.audio_out` where they leave through a cable.
- (c) Nothing, leaving the levels to the mixer's LEVEL (at most −∞ to +5 dB) and the master's ceiling.

| output | source | settings | RMS dBFS L / R | peak dBFS L / R | DC L / R |
|---|---|---|---|---|---|
| `radio.audio_out` | radio fixture | defaults | -19.4 / -19.4 | -7.8 / -7.8 | -0.0000 / -0.0000 |
| `radio.audio_out` | radio fixture | knobs at 1 | -19.4 / -19.4 | -7.8 / -7.8 | -0.0000 / -0.0000 |
| `radio.audio_out` | LOCAL | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `radio.audio_out` | LOCAL | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `radio.audio_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `radio.audio_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `local.audio_out` | radio fixture | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `local.audio_out` | radio fixture | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `local.audio_out` | LOCAL | defaults | -22.4 / -22.4 | -11.9 / -11.9 | +0.0001 / +0.0001 |
| `local.audio_out` | LOCAL | knobs at 1 | -22.4 / -22.4 | -11.9 / -11.9 | +0.0001 / +0.0001 |
| `local.audio_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `local.audio_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `room.audio_out` | radio fixture | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `room.audio_out` | radio fixture | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `room.audio_out` | LOCAL | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `room.audio_out` | LOCAL | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `room.audio_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `room.audio_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `resonator.audio_out` | radio fixture | defaults | -22.8 / -26.7 | -8.0 / -8.2 | -0.0000 / -0.0000 |
| `resonator.audio_out` | radio fixture | knobs at 1 | -16.6 / -25.3 | -9.7 / -16.2 | +0.0000 / +0.0000 |
| `resonator.audio_out` | LOCAL | defaults | -20.8 / -19.6 | -10.6 / -11.7 | +0.0001 / +0.0000 |
| `resonator.audio_out` | LOCAL | knobs at 1 | -32.1 / -28.9 | -22.4 / -22.4 | +0.0000 / -0.0000 |
| `resonator.audio_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `resonator.audio_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `loop.audio_out` | radio fixture | defaults | -19.1 / -19.1 | -7.8 / -7.8 | -0.0004 / -0.0004 |
| `loop.audio_out` | radio fixture | knobs at 1 | -23.8 / -23.8 | -18.5 / -18.4 | -0.0608 / -0.0610 |
| `loop.audio_out` | LOCAL | defaults | -24.8 / -24.8 | -12.2 / -12.2 | -0.0000 / -0.0000 |
| `loop.audio_out` | LOCAL | knobs at 1 | -33.2 / -33.2 | -27.9 / -27.9 | +0.0207 / +0.0208 |
| `loop.audio_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `loop.audio_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `korupt.mixed_out` | radio fixture | defaults | -0.9 / -0.9 | 2.6 / 2.6 | +0.0120 / +0.0120 |
| `korupt.mixed_out` | radio fixture | knobs at 1 | 1.9 / 1.9 | 2.6 / 2.6 | +0.1217 / +0.1217 |
| `korupt.mixed_out` | LOCAL | defaults | -0.9 / -0.9 | 2.6 / 2.6 | +0.0128 / +0.0128 |
| `korupt.mixed_out` | LOCAL | knobs at 1 | 2.1 / 2.1 | 2.6 / 2.6 | +0.0492 / +0.0492 |
| `korupt.mixed_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `korupt.mixed_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `korupt.square_out` | radio fixture | defaults | -0.0 / -0.0 | 0.7 / 0.7 | +0.2464 / +0.2464 |
| `korupt.square_out` | radio fixture | knobs at 1 | -0.0 / -0.0 | 0.7 / 0.7 | +0.2464 / +0.2464 |
| `korupt.square_out` | LOCAL | defaults | -0.0 / -0.0 | 0.7 / 0.7 | +0.2353 / +0.2353 |
| `korupt.square_out` | LOCAL | knobs at 1 | -0.0 / -0.0 | 0.7 / 0.7 | +0.2353 / +0.2353 |
| `korupt.square_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `korupt.square_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `korupt.oscillator_out` | radio fixture | defaults | -0.0 / -0.0 | 0.7 / 0.7 | -0.0063 / -0.0063 |
| `korupt.oscillator_out` | radio fixture | knobs at 1 | -0.0 / -0.0 | 0.7 / 0.7 | +0.0546 / +0.0546 |
| `korupt.oscillator_out` | LOCAL | defaults | -0.0 / -0.0 | 0.7 / 0.7 | -0.0049 / -0.0049 |
| `korupt.oscillator_out` | LOCAL | knobs at 1 | -0.0 / -0.0 | 0.7 / 0.7 | -0.0221 / -0.0221 |
| `korupt.oscillator_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `korupt.oscillator_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `korupt.subharmonic_out` | radio fixture | defaults | -0.0 / -0.0 | 0.7 / 0.7 | +0.0161 / +0.0161 |
| `korupt.subharmonic_out` | radio fixture | knobs at 1 | -0.0 / -0.0 | 0.7 / 0.7 | +0.0161 / +0.0161 |
| `korupt.subharmonic_out` | LOCAL | defaults | -0.0 / -0.0 | 0.7 / 0.7 | +0.0061 / +0.0061 |
| `korupt.subharmonic_out` | LOCAL | knobs at 1 | -0.0 / -0.0 | 0.7 / 0.7 | +0.0061 / +0.0061 |
| `korupt.subharmonic_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `korupt.subharmonic_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `dissolve.audio_out` | radio fixture | defaults | -17.1 / -17.0 | -2.7 / -2.3 | -0.0007 / -0.0007 |
| `dissolve.audio_out` | radio fixture | knobs at 1 | -17.1 / -17.0 | -2.7 / -2.3 | -0.0007 / -0.0007 |
| `dissolve.audio_out` | LOCAL | defaults | -25.4 / -25.5 | -12.8 / -12.8 | +0.0002 / +0.0002 |
| `dissolve.audio_out` | LOCAL | knobs at 1 | -25.4 / -25.5 | -12.8 / -12.8 | +0.0002 / +0.0002 |
| `dissolve.audio_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `dissolve.audio_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `rings.odd_out` | radio fixture | defaults | -20.9 / -20.9 | -8.0 / -8.0 | +0.0000 / +0.0000 |
| `rings.odd_out` | radio fixture | knobs at 1 | -16.6 / -16.6 | -9.7 / -9.7 | +0.0000 / +0.0000 |
| `rings.odd_out` | LOCAL | defaults | -18.2 / -18.2 | -9.3 / -9.3 | +0.0000 / +0.0000 |
| `rings.odd_out` | LOCAL | knobs at 1 | -32.1 / -32.1 | -22.4 / -22.4 | +0.0000 / +0.0000 |
| `rings.odd_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `rings.odd_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `rings.even_out` | radio fixture | defaults | -26.8 / -26.8 | -8.0 / -8.0 | -0.0000 / -0.0000 |
| `rings.even_out` | radio fixture | knobs at 1 | -25.3 / -25.3 | -16.2 / -16.2 | +0.0000 / +0.0000 |
| `rings.even_out` | LOCAL | defaults | -17.1 / -17.1 | -9.5 / -9.5 | +0.0000 / +0.0000 |
| `rings.even_out` | LOCAL | knobs at 1 | -28.9 / -28.9 | -22.4 / -22.4 | -0.0000 / -0.0000 |
| `rings.even_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `rings.even_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `rings.audio_out` | radio fixture | defaults | -20.9 / -26.8 | -8.0 / -8.0 | +0.0000 / -0.0000 |
| `rings.audio_out` | radio fixture | knobs at 1 | -16.6 / -25.3 | -9.7 / -16.2 | +0.0000 / +0.0000 |
| `rings.audio_out` | LOCAL | defaults | -18.2 / -17.1 | -9.3 / -9.5 | +0.0000 / +0.0000 |
| `rings.audio_out` | LOCAL | knobs at 1 | -32.1 / -28.9 | -22.4 / -22.4 | +0.0000 / -0.0000 |
| `rings.audio_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `rings.audio_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `space.filter_out` | radio fixture | defaults | -20.9 / -26.8 | -7.8 / -8.0 | +0.0000 / -0.0000 |
| `space.filter_out` | radio fixture | knobs at 1 | -36.9 / -42.7 | -23.7 / -23.5 | +0.0000 / -0.0000 |
| `space.filter_out` | LOCAL | defaults | -18.2 / -17.1 | -9.3 / -9.5 | +0.0000 / +0.0000 |
| `space.filter_out` | LOCAL | knobs at 1 | -34.3 / -33.1 | -25.4 / -25.5 | +0.0000 / +0.0000 |
| `space.filter_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `space.filter_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `space.delay_out` | radio fixture | defaults | -20.1 / -27.0 | -7.5 / -8.6 | -0.0000 / -0.0000 |
| `space.delay_out` | radio fixture | knobs at 1 | -41.8 / -49.1 | -29.2 / -33.4 | -0.0000 / +0.0000 |
| `space.delay_out` | LOCAL | defaults | -16.7 / -18.1 | -7.6 / -10.2 | +0.0001 / +0.0000 |
| `space.delay_out` | LOCAL | knobs at 1 | -35.7 / -44.8 | -24.9 / -29.7 | -0.0000 / +0.0000 |
| `space.delay_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `space.delay_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `space.reverb_out` | radio fixture | defaults | -21.1 / -27.3 | -8.7 / -9.5 | -0.0000 / -0.0000 |
| `space.reverb_out` | radio fixture | knobs at 1 | -51.1 / -50.4 | -35.2 / -34.5 | -0.0000 / -0.0000 |
| `space.reverb_out` | LOCAL | defaults | -17.8 / -18.3 | -8.7 / -10.5 | +0.0001 / +0.0000 |
| `space.reverb_out` | LOCAL | knobs at 1 | -46.1 / -45.5 | -31.7 / -31.2 | +0.0000 / -0.0000 |
| `space.reverb_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `space.reverb_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `mixer.mix_out` | radio fixture | defaults | -22.8 / -26.7 | -8.0 / -8.2 | -0.0000 / -0.0000 |
| `mixer.mix_out` | radio fixture | knobs at 1 | -17.8 / -21.7 | -3.0 / -3.2 | -0.0000 / -0.0000 |
| `mixer.mix_out` | LOCAL | defaults | -20.8 / -19.6 | -10.6 / -11.7 | +0.0001 / +0.0000 |
| `mixer.mix_out` | LOCAL | knobs at 1 | -15.8 / -14.6 | -5.6 / -6.7 | +0.0001 / +0.0001 |
| `mixer.mix_out` | silence | defaults | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |
| `mixer.mix_out` | silence | knobs at 1 | -180.0 / -180.0 | -180.0 / -180.0 | +0.0000 / +0.0000 |

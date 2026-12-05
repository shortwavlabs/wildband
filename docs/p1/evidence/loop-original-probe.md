# LOOP as written: Tapestry's DSP, probed (source audit, 2026-12-05)

**What ran:** Tapestry's DSP, `shortwavlabs/vcv-tapestry` at `48517c80c8adfeb5c53b724c880807466ed10cc0` (clean), `src/dsp/tapestry-dsp.h` and the four headers it includes, unchanged, compiled in place (`-O2 -ffp-contract=off`), driven per sample as its module (`src/Tapestry.cpp`, `process()`) drives it: [research/LoopProbe.cpp](../../../research/LoopProbe.cpp). Synthesized fixtures only. Build and run: `c++ -std=c++17 -O2 -ffp-contract=off -I"$TAPESTRY_DIR/src" research/LoopProbe.cpp -o loop_probe && loop_probe` (0.5 s).

**The program's output, unchanged:**

Tapestry's DSP as written (vcv-tapestry 48517c8, tapestry-dsp.h), driven as its module drives it.

## 1. Pitch against the sample rate (1 kHz captured; Speed 1.0, every other knob at its default)

| rate | playback frequency | ratio to the captured 1 kHz |
|---|---|---|
| 44.1 kHz | 2176.9 Hz | 2.1769 |
| 48.0 kHz | 2000.0 Hz | 2.0000 |
| 96.0 kHz | 1000.0 Hz | 1.0000 |
| 192.0 kHz | 500.0 Hz | 0.5000 |

## 2. Speed against its knob, 48 kHz (1 kHz captured, 1 s; Density at its default)

| Speed knob | output RMS (dBFS) | frequency | ratio |
|---|---|---|---|
| 0.000 | -14.4 | 4489.2 Hz | 4.4892 |
| 0.100 | -14.6 | 3325.0 Hz | 3.3250 |
| 0.250 | -14.7 | 2118.9 Hz | 2.1189 |
| 0.450 | -13.9 | 1162.0 Hz | 1.1620 |
| 0.490 | -240.0 | 0.0 Hz | 0.0000 |
| 0.500 (default) | -240.0 | 0.0 Hz | 0.0000 |
| 0.511 | -16.3 | 1015.4 Hz | 1.0154 |
| 0.550 | -13.6 | 1071.8 Hz | 1.0718 |
| 0.750 | -14.7 | 1414.2 Hz | 1.4142 |
| 1.000 | -14.5 | 2000.0 Hz | 2.0000 |

## 3. Density at Speed 1.0, 48 kHz, Grain Size at its default (the whole splice)

Envelope: a captured constant 0.5. Lowest 10 ms window against the highest, and the share 40 dB below it, over 4 s of play.
A plain loop of a constant is a constant: any dip is the grains' windows, any gap their spacing.

| Density | voices | overlap | envelope low | gaps | output RMS, DC (dBFS) |
|---|---|---|---|---|---|
| 0.00 | 1 | -0.50 | -240.0 dB | 81 % | -16.9 |
| 0.10 | 1 | -0.17 | -240.0 dB | 80 % | -16.6 |
| 0.20 | 1 | 0.25 | -240.0 dB | 76 % | -16.3 |
| 0.30 (default) | 1 | 0.75 | -240.0 dB | 30 % | -11.5 |
| 0.35 | 2 | 1.00 | -65.9 dB | 6 % | -13.3 |
| 0.40 | 2 | 1.33 | -10.6 dB | 0 % | -11.9 |
| 0.45 | 2 | 1.67 | -3.2 dB | 0 % | -10.5 |
| 0.49 | 2 | 1.93 | -0.5 dB | 0 % | -9.3 |
| 0.50 | 3 | 2.00 | -17.4 dB | 0 % | -13.7 |
| 0.60 | 3 | 2.50 | -14.0 dB | 0 % | -12.4 |
| 0.80 | 4 | 3.33 | -12.8 dB | 0 % | -10.6 |
| 1.00 | 4 | 4.00 | -9.8 dB | 0 % | -9.1 |

## 3b. Bursts heard per pass: 1 s captured, silent but for a 5 ms burst at 0.25 s; Speed 0.511 (x1.0154), 48 kHz, 6 s of play

| Density | bursts per pass | their levels against the captured burst (dB) |
|---|---|---|
| 0.30 (default) | 1.0 | -5.8, -5.8, -5.8 |
| 0.35 | 1.0 | -8.8, -8.8, -8.8 |
| 0.45 | 1.7 | -8.8, -8.8, -8.8, -8.8 |
| 0.49 | 2.0 | -8.8, -8.8, -8.8, -8.8 |
| 0.60 | 2.7 | -19.1, -10.5, -12.2, -23.2 |
| 1.00 | 6.0 | -26.1, -28.1, -22.0, -24.5 |

## 4. What is heard while capturing (48 kHz, 1 kHz at 0.5, Speed 1.0, Mix 1.0)

During a 1 s capture: output RMS -15.1 dBFS (the input is -9.0 dBFS); the playhead plays the splice as it grows.

## 5. A second capture on one instance against the same capture on a fresh one (48 kHz, Speed 1.0)

Largest difference over 2 s of play: 0.786 (the first capture's grain state carries over).

## 6. Memory

One TapestryDSP: 8352000 frames x 2 channels x 4 bytes = 66.8 MB, allocated and zeroed by its constructor; clear() zeroes all of it again.

<!-- KORUPT's reports: `wildband_korupt_report` (tests/KoruptReport.cpp) with no arguments, built from d1840d2 plus that file and its CMake target (committed with this record), Release, macOS on Apple silicon, 2026-12-04. Deterministic except KQ-08's cost, which is this machine's. Methods: docs/p1/KORUPT.md section 8, registered in d1840d2 before any of this ran. -->

# KORUPT reports (docs/p1/KORUPT.md, sections 4 and 8)

## The pilot (48 kHz; glide, RATE 0.35, every other control at its default)

Input-on columns: tracking's rise (to 0.9 of its plateau), the plateau, the mixed output's RMS while it plays (from 0.2 s).
After the input stops (exact zero): tracking's hold (until < 0.1 for good); when the mixed output stays below -60 dBFS; when every
output (mixed, the three voices, lock, tracking, glitch) stays below -60 and -120 dBFS; when every output is exactly zero.

| fixture | version | rise | plateau | RMS playing | hold | mixed < -60 | all < -60 | all < -120 | all exactly 0 |
|---|---|---|---|---|---|---|---|---|---|
| sine 220 Hz at -60 dBFS | as written | 0.000 s | 1.00 | -2.5 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| sine 220 Hz at -60 dBFS | C1-C3 | 0.011 s | 0.14 | -18.9 dBFS | 0.048 s | 0.693 s | 0.693 s | 1.583 s | 3.664 s |
| sine 220 Hz at -50 dBFS | as written | 0.000 s | 1.00 | -2.5 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| sine 220 Hz at -50 dBFS | C1-C3 | 0.011 s | 0.46 | -9.0 dBFS | 0.198 s | 0.833 s | 0.833 s | 1.723 s | 3.814 s |
| sine 220 Hz at -40 dBFS | as written | 0.000 s | 1.00 | -2.5 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| sine 220 Hz at -40 dBFS | C1-C3 | 0.005 s | 1.00 | -2.9 dBFS | 0.348 s | 0.974 s | 0.974 s | 1.888 s | 3.963 s |
| sine 220 Hz at -30 dBFS | as written | 0.000 s | 1.00 | -0.6 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| sine 220 Hz at -30 dBFS | C1-C3 | 0.002 s | 1.00 | -0.5 dBFS | 0.497 s | 1.120 s | 1.120 s | 2.058 s | 4.204 s |
| sine 220 Hz at -20 dBFS | as written | 0.000 s | 1.00 | -0.5 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| sine 220 Hz at -20 dBFS | C1-C3 | 0.001 s | 1.00 | -0.5 dBFS | 0.647 s | 1.290 s | 1.290 s | 2.181 s | 4.347 s |
| plucks 330 Hz, peak -6 dBFS, every 0.5 s | as written | 0.000 s | 1.00 | -2.6 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| plucks 330 Hz, peak -6 dBFS, every 0.5 s | C1-C3 | 0.001 s | 1.00 | -2.7 dBFS | 0.441 s | 1.105 s | 1.105 s | 1.995 s | 4.144 s |
| synthetic speech-like, peak -6 dBFS (RMS -20 dBFS) | as written | 0.000 s | 1.00 | -1.2 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| synthetic speech-like, peak -6 dBFS (RMS -20 dBFS) | C1-C3 | 0.009 s | 1.00 | -1.3 dBFS | 0.814 s | 1.456 s | 1.456 s | 2.346 s | 4.430 s |
| sustained tone 220 Hz, 8 partials, peak -12 dBFS | as written | 0.000 s | 1.00 | -0.6 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| sustained tone 220 Hz, 8 partials, peak -12 dBFS | C1-C3 | 0.001 s | 1.00 | -0.5 dBFS | 0.756 s | 1.399 s | 1.399 s | 2.289 s | 4.372 s |
| sine 220 Hz at -12 dBFS, a gap of 0.1 s | as written | 0.000 s | 1.00 | -0.5 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| ... inside the gap | as written | back: 0.000 s | 1.00 | -0.5 dBFS | > 0.1 s | > 0.1 s | > 0.1 s | > 0.1 s | > 0.1 s (lowest tracking 1.000) |
| sine 220 Hz at -12 dBFS, a gap of 0.1 s | C1-C3 | 0.001 s | 1.00 | -0.4 dBFS | 0.767 s | 1.422 s | 1.422 s | 2.313 s | 4.466 s |
| ... inside the gap | C1-C3 | back: 0.000 s | 1.00 | -0.5 dBFS | > 0.1 s | > 0.1 s | > 0.1 s | > 0.1 s | > 0.1 s (lowest tracking 1.000) |
| sine 220 Hz at -12 dBFS, a gap of 0.3 s | as written | 0.000 s | 1.00 | -0.5 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| ... inside the gap | as written | back: 0.000 s | 1.00 | -0.5 dBFS | > 0.3 s | > 0.3 s | > 0.3 s | > 0.3 s | > 0.3 s (lowest tracking 1.000) |
| sine 220 Hz at -12 dBFS, a gap of 0.3 s | C1-C3 | 0.001 s | 1.00 | -0.4 dBFS | 0.767 s | 1.417 s | 1.417 s | 2.307 s | 4.464 s |
| ... inside the gap | C1-C3 | back: 0.000 s | 1.00 | -0.4 dBFS | > 0.3 s | > 0.3 s | > 0.3 s | > 0.3 s | > 0.3 s (lowest tracking 1.000) |
| sine 220 Hz at -12 dBFS, a gap of 1.0 s | as written | 0.000 s | 1.00 | -0.5 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| ... inside the gap | as written | back: 0.000 s | 1.00 | -0.5 dBFS | > 1.0 s | > 1.0 s | > 1.0 s | > 1.0 s | > 1.0 s (lowest tracking 1.000) |
| sine 220 Hz at -12 dBFS, a gap of 1.0 s | C1-C3 | 0.001 s | 1.00 | -0.4 dBFS | 0.767 s | 1.400 s | 1.400 s | 2.290 s | 4.471 s |
| ... inside the gap | C1-C3 | back: 0.001 s | 1.00 | -0.5 dBFS | 0.767 s | > 1.0 s | > 1.0 s | > 1.0 s | > 1.0 s (lowest tracking 0.017) |
| sine 220 Hz at -12 dBFS, a gap of 2.0 s | as written | 0.000 s | 1.00 | -0.5 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| ... inside the gap | as written | back: 0.000 s | 1.00 | -0.5 dBFS | > 2.0 s | > 2.0 s | > 2.0 s | > 2.0 s | > 2.0 s (lowest tracking 1.000) |
| sine 220 Hz at -12 dBFS, a gap of 2.0 s | C1-C3 | 0.001 s | 1.00 | -0.4 dBFS | 0.767 s | 1.415 s | 1.415 s | 2.305 s | 4.463 s |
| ... inside the gap | C1-C3 | back: 0.001 s | 1.00 | -0.5 dBFS | 0.767 s | 1.392 s | 1.392 s | > 2.0 s | > 2.0 s (lowest tracking 0.000) |
| sine 220 Hz at -12 dBFS, a gap of 5.0 s | as written | 0.000 s | 1.00 | -0.5 dBFS | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s | > 8.0 s |
| ... inside the gap | as written | back: 0.000 s | 1.00 | -0.5 dBFS | > 5.0 s | > 5.0 s | > 5.0 s | > 5.0 s | > 5.0 s (lowest tracking 1.000) |
| sine 220 Hz at -12 dBFS, a gap of 5.0 s | C1-C3 | 0.001 s | 1.00 | -0.4 dBFS | 0.767 s | 1.429 s | 1.429 s | 2.320 s | 4.469 s |
| ... inside the gap | C1-C3 | back: 0.001 s | 1.00 | -0.4 dBFS | 0.767 s | 1.392 s | 1.392 s | 2.307 s | 4.382 s (lowest tracking 0.000) |

## KQ-05's worst case (C1 to C3): 1 s of input, then exact zero for 14 s

Grid: 44.1, 48 and 96 kHz; glide and vibrato; RATE 0, 0.35, 0.65, 1; a 220 Hz sine and a 220 Hz tone (8 partials) at peaks of -24, -12, -2 dBFS.

144 runs; 0 not exactly zero by 14 s.

| measure | worst | where |
|---|---|---|
| mixed output below -60 dBFS | 1.518 s | 44.1 kHz, glide, RATE 0.35, sine at -2 dBFS |
| every output below -120 dBFS | 2.415 s | 48.0 kHz, glide, RATE 0.65, sine at -2 dBFS |
| every output exactly zero | 4.681 s | 96.0 kHz, vibrato, RATE 1.00, sine at -2 dBFS |

By the level that stopped (worst over the rest of the grid):

| peak | below -120 dBFS | exactly zero |
|---|---|---|
| -24 dBFS | 2.148 s | 4.294 s |
| -12 dBFS | 2.307 s | 4.443 s |
| -2 dBFS | 2.415 s | 4.681 s |

KQ-05's rule (worst x 1.5, rounded up to 0.1 s): below -120 dBFS within 3.7 s; exactly zero within 7.1 s.

## Matched levels (KD1): the original's trim, where tracking is fully open in both versions

48 kHz, default controls. The mixed output's RMS from 1 s to 4 s; a fixture counts only if tracking is at least 0.99 there in both versions.
Trim = corrected RMS / original RMS (dB), to be applied to the original only.

| fixture | mode | original | corrected | trim | counted |
|---|---|---|---|---|---|
| tone 110 Hz, peak -20 dBFS | glide | -0.58 dBFS | -0.52 dBFS | +0.05 dB | yes |
| tone 110 Hz, peak -20 dBFS | vibrato | -0.56 dBFS | -0.57 dBFS | -0.02 dB | yes |
| tone 220 Hz, peak -20 dBFS | glide | -0.58 dBFS | -0.52 dBFS | +0.06 dB | yes |
| tone 220 Hz, peak -20 dBFS | vibrato | -0.55 dBFS | -0.38 dBFS | +0.17 dB | yes |
| tone 440 Hz, peak -20 dBFS | glide | -0.63 dBFS | -0.54 dBFS | +0.09 dB | yes |
| tone 440 Hz, peak -20 dBFS | vibrato | -0.64 dBFS | -0.52 dBFS | +0.12 dB | yes |
| tone 110 Hz, peak -12 dBFS | glide | -0.56 dBFS | -0.46 dBFS | +0.10 dB | yes |
| tone 110 Hz, peak -12 dBFS | vibrato | -0.54 dBFS | -0.53 dBFS | +0.01 dB | yes |
| tone 220 Hz, peak -12 dBFS | glide | -0.56 dBFS | -0.47 dBFS | +0.09 dB | yes |
| tone 220 Hz, peak -12 dBFS | vibrato | -0.53 dBFS | -0.35 dBFS | +0.18 dB | yes |
| tone 440 Hz, peak -12 dBFS | glide | -0.60 dBFS | -0.53 dBFS | +0.07 dB | yes |
| tone 440 Hz, peak -12 dBFS | vibrato | -0.61 dBFS | -0.57 dBFS | +0.04 dB | yes |
| chord 220, 277.2, 330 Hz, peak -12 dBFS | glide | -0.62 dBFS | -0.58 dBFS | +0.05 dB | yes |
| chord 220, 277.2, 330 Hz, peak -12 dBFS | vibrato | -0.60 dBFS | -0.61 dBFS | -0.01 dB | yes |

14 fixtures counted. Median trim +0.06 dB; spread 0.20 dB (-0.02 to +0.18).
On silence the original plays at -2.5 dBFS RMS (F3); the corrected version is exactly silent: no trim can match them there.

## KQ-08's cost: nanoseconds per sample, best of five (10 s of a moving programme), this machine, Release

| rate | as written | C1-C3 |
|---|---|---|
| 44.1 kHz | 44.7 ns | 47.4 ns |
| 48.0 kHz | 44.7 ns | 47.0 ns |
| 96.0 kHz | 44.1 ns | 46.7 ns |

## KQ-09: lock, hunting, octave jumps and glitches (1 s of silence, then 3 s of the fixture; the last 2 s measured)

Hunting: log2 of the VCO's highest over its lowest frequency (octaves). Octave jumps: the VCO changing by 1.9x or more within 10 ms, per
second. Glitch rate: GLITCH rising through 0.5, per second. Every other control at its default.

| rate | mode | RATE | version | fixture | VCO, Hz | hunting | capacitor | mean lock | highest lock | octave jumps/s | glitches/s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 44.1 kHz | glide | 0.00 | as written program 0 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | as written program 4 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | as written program 7 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | as written program 0 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | as written program 4 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | as written program 7 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.076 | 0.077 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | as written program 0 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | as written program 4 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | as written program 7 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | C1 program 0 | sine 220 Hz, 0.5 | 198.6 to 241.4 | 0.28 oct | 0.0379 to 0.0452 | 0.601 | 0.662 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | C1 program 4 | sine 220 Hz, 0.5 | 926.0 to 1276.1 | 0.46 oct | 0.1425 to 0.1862 | 0.305 | 0.419 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | C1 program 7 | sine 220 Hz, 0.5 | 1572.1 to 1948.7 | 0.31 oct | 0.2214 to 0.2645 | 0.471 | 0.563 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | C1 program 0 | sine 110 Hz, 0.25 | 82.0 to 186.2 | 1.18 oct | 0.0000 to 0.0857 | 0.150 | 0.355 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | C1 program 4 | sine 110 Hz, 0.25 | 475.1 to 625.7 | 0.40 oct | 0.0812 to 0.1025 | 0.444 | 0.551 | 0.0 | 3.0 |
| 44.1 kHz | glide | 0.00 | C1 program 7 | sine 110 Hz, 0.25 | 860.8 to 899.6 | 0.06 oct | 0.1341 to 0.1391 | 0.906 | 0.940 | 0.0 | 0.0 |
| 44.1 kHz | glide | 0.00 | C1 program 0 | tone 330 Hz, peak 0.5 | 259.7 to 401.5 | 0.63 oct | 0.0482 to 0.0703 | 0.207 | 0.288 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | C1 program 4 | tone 330 Hz, peak 0.5 | 1527.5 to 1774.7 | 0.22 oct | 0.2161 to 0.2448 | 0.581 | 0.654 | 0.0 | 13.5 |
| 44.1 kHz | glide | 0.00 | C1 program 7 | tone 330 Hz, peak 0.5 | 2406.7 to 3038.8 | 0.34 oct | 0.3149 to 0.3817 | 0.472 | 0.574 | 0.0 | 1.0 |
| 44.1 kHz | glide | 0.00 | C1-C3 program 0 | sine 220 Hz, 0.5 | 198.6 to 241.4 | 0.28 oct | 0.0379 to 0.0452 | 0.601 | 0.662 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | C1-C3 program 4 | sine 220 Hz, 0.5 | 926.0 to 1276.1 | 0.46 oct | 0.1425 to 0.1862 | 0.305 | 0.419 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | C1-C3 program 7 | sine 220 Hz, 0.5 | 1572.1 to 1948.7 | 0.31 oct | 0.2214 to 0.2645 | 0.471 | 0.563 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | C1-C3 program 0 | sine 110 Hz, 0.25 | 82.0 to 186.2 | 1.18 oct | 0.0000 to 0.0857 | 0.150 | 0.355 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | C1-C3 program 4 | sine 110 Hz, 0.25 | 475.1 to 625.7 | 0.40 oct | 0.0812 to 0.1025 | 0.444 | 0.551 | 0.0 | 3.0 |
| 44.1 kHz | glide | 0.00 | C1-C3 program 7 | sine 110 Hz, 0.25 | 860.8 to 899.6 | 0.06 oct | 0.1341 to 0.1391 | 0.906 | 0.940 | 0.0 | 0.0 |
| 44.1 kHz | glide | 0.00 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 259.7 to 401.5 | 0.63 oct | 0.0482 to 0.0703 | 0.207 | 0.288 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.00 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1527.5 to 1774.7 | 0.22 oct | 0.2161 to 0.2448 | 0.581 | 0.654 | 0.0 | 13.5 |
| 44.1 kHz | glide | 0.00 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 2406.7 to 3038.8 | 0.34 oct | 0.3149 to 0.3817 | 0.472 | 0.574 | 0.0 | 1.0 |
| 44.1 kHz | glide | 0.35 | as written program 0 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | as written program 4 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | as written program 7 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | as written program 0 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | as written program 4 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | as written program 7 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.281 | 0.286 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | as written program 0 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | as written program 4 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | as written program 7 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1 program 0 | sine 220 Hz, 0.5 | 55.7 to 419.1 | 2.91 oct | 0.0000 to 0.0871 | 0.139 | 0.214 | 3.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1 program 4 | sine 220 Hz, 0.5 | 657.4 to 1564.0 | 1.25 oct | 0.0950 to 0.2326 | 0.281 | 0.459 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1 program 7 | sine 220 Hz, 0.5 | 1151.4 to 2320.4 | 1.01 oct | 0.1596 to 0.3158 | 0.343 | 0.560 | 0.0 | 1.5 |
| 44.1 kHz | glide | 0.35 | C1 program 0 | sine 110 Hz, 0.25 | 28.1 to 288.3 | 3.36 oct | 0.0000 to 0.0659 | 0.071 | 0.113 | 24.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1 program 4 | sine 110 Hz, 0.25 | 129.5 to 988.3 | 2.93 oct | 0.0142 to 0.1618 | 0.138 | 0.308 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1 program 7 | sine 110 Hz, 0.25 | 399.2 to 1439.6 | 1.85 oct | 0.0617 to 0.2166 | 0.195 | 0.495 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1 program 0 | tone 330 Hz, peak 0.5 | 145.8 to 547.0 | 1.91 oct | 0.0155 to 0.1068 | 0.198 | 0.325 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1 program 4 | tone 330 Hz, peak 0.5 | 1207.4 to 2152.3 | 0.83 oct | 0.1665 to 0.2998 | 0.361 | 0.545 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1 program 7 | tone 330 Hz, peak 0.5 | 2043.5 to 3277.0 | 0.68 oct | 0.2642 to 0.4177 | 0.501 | 0.676 | 0.0 | 6.0 |
| 44.1 kHz | glide | 0.35 | C1-C3 program 0 | sine 220 Hz, 0.5 | 55.7 to 419.1 | 2.91 oct | 0.0000 to 0.0871 | 0.139 | 0.214 | 3.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1-C3 program 4 | sine 220 Hz, 0.5 | 657.4 to 1564.0 | 1.25 oct | 0.0950 to 0.2326 | 0.281 | 0.459 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1-C3 program 7 | sine 220 Hz, 0.5 | 1151.4 to 2320.4 | 1.01 oct | 0.1596 to 0.3158 | 0.343 | 0.560 | 0.0 | 1.5 |
| 44.1 kHz | glide | 0.35 | C1-C3 program 0 | sine 110 Hz, 0.25 | 28.1 to 288.3 | 3.36 oct | 0.0000 to 0.0659 | 0.071 | 0.113 | 24.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1-C3 program 4 | sine 110 Hz, 0.25 | 129.5 to 988.3 | 2.93 oct | 0.0142 to 0.1618 | 0.138 | 0.308 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1-C3 program 7 | sine 110 Hz, 0.25 | 399.2 to 1439.6 | 1.85 oct | 0.0617 to 0.2166 | 0.195 | 0.495 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 145.8 to 547.0 | 1.91 oct | 0.0155 to 0.1068 | 0.198 | 0.325 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1207.4 to 2152.3 | 0.83 oct | 0.1665 to 0.2998 | 0.361 | 0.545 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.35 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 2043.5 to 3277.0 | 0.68 oct | 0.2642 to 0.4177 | 0.501 | 0.676 | 0.0 | 6.0 |
| 44.1 kHz | glide | 0.65 | as written program 0 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | as written program 4 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | as written program 7 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | as written program 0 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | as written program 4 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | as written program 7 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.374 | 0.381 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | as written program 0 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | as written program 4 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | as written program 7 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1 program 0 | sine 220 Hz, 0.5 | 22.9 to 565.4 | 4.62 oct | 0.0000 to 0.1039 | 0.112 | 0.194 | 54.5 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1 program 4 | sine 220 Hz, 0.5 | 448.5 to 1779.6 | 1.99 oct | 0.0710 to 0.2505 | 0.284 | 0.466 | 1.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1 program 7 | sine 220 Hz, 0.5 | 908.5 to 2672.0 | 1.56 oct | 0.1353 to 0.3477 | 0.350 | 0.608 | 0.0 | 1.0 |
| 44.1 kHz | glide | 0.65 | C1 program 0 | sine 110 Hz, 0.25 | 18.7 to 474.4 | 4.66 oct | 0.0000 to 0.0934 | 0.046 | 0.071 | 52.5 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1 program 4 | sine 110 Hz, 0.25 | 21.8 to 1248.4 | 5.84 oct | 0.0000 to 0.1905 | 0.137 | 0.348 | 19.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1 program 7 | sine 110 Hz, 0.25 | 52.9 to 1769.7 | 5.06 oct | 0.0071 to 0.2477 | 0.220 | 0.444 | 7.5 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1 program 0 | tone 330 Hz, peak 0.5 | 45.4 to 642.9 | 3.82 oct | 0.0000 to 0.1147 | 0.175 | 0.310 | 44.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1 program 4 | tone 330 Hz, peak 0.5 | 932.5 to 2407.1 | 1.37 oct | 0.1377 to 0.3218 | 0.406 | 0.565 | 0.0 | 1.5 |
| 44.1 kHz | glide | 0.65 | C1 program 7 | tone 330 Hz, peak 0.5 | 1730.5 to 3575.1 | 1.05 oct | 0.2342 to 0.4420 | 0.507 | 0.651 | 0.0 | 7.5 |
| 44.1 kHz | glide | 0.65 | C1-C3 program 0 | sine 220 Hz, 0.5 | 22.9 to 565.4 | 4.62 oct | 0.0000 to 0.1039 | 0.112 | 0.194 | 54.5 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1-C3 program 4 | sine 220 Hz, 0.5 | 448.5 to 1779.6 | 1.99 oct | 0.0710 to 0.2505 | 0.284 | 0.466 | 1.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1-C3 program 7 | sine 220 Hz, 0.5 | 908.5 to 2672.0 | 1.56 oct | 0.1353 to 0.3477 | 0.350 | 0.608 | 0.0 | 1.0 |
| 44.1 kHz | glide | 0.65 | C1-C3 program 0 | sine 110 Hz, 0.25 | 18.7 to 474.4 | 4.66 oct | 0.0000 to 0.0934 | 0.046 | 0.071 | 52.5 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1-C3 program 4 | sine 110 Hz, 0.25 | 21.8 to 1248.4 | 5.84 oct | 0.0000 to 0.1905 | 0.137 | 0.348 | 19.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1-C3 program 7 | sine 110 Hz, 0.25 | 52.9 to 1769.7 | 5.06 oct | 0.0071 to 0.2477 | 0.220 | 0.444 | 7.5 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 45.4 to 642.9 | 3.82 oct | 0.0000 to 0.1147 | 0.175 | 0.310 | 44.0 | 0.5 |
| 44.1 kHz | glide | 0.65 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 932.5 to 2407.1 | 1.37 oct | 0.1377 to 0.3218 | 0.406 | 0.565 | 0.0 | 1.5 |
| 44.1 kHz | glide | 0.65 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1730.5 to 3575.1 | 1.05 oct | 0.2342 to 0.4420 | 0.507 | 0.651 | 0.0 | 7.5 |
| 44.1 kHz | glide | 1.00 | as written program 0 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | as written program 4 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.110 | 0.112 | 0.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | as written program 7 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | as written program 0 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | as written program 4 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.015 | 0.015 | 0.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | as written program 7 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.442 | 0.450 | 0.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | as written program 0 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | as written program 4 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | as written program 7 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | C1 program 0 | sine 220 Hz, 0.5 | 18.2 to 714.5 | 5.29 oct | 0.0000 to 0.1238 | 0.073 | 0.130 | 92.5 | 0.5 |
| 44.1 kHz | glide | 1.00 | C1 program 4 | sine 220 Hz, 0.5 | 128.1 to 2200.5 | 4.10 oct | 0.0235 to 0.2969 | 0.278 | 0.505 | 31.5 | 0.5 |
| 44.1 kHz | glide | 1.00 | C1 program 7 | sine 220 Hz, 0.5 | 600.0 to 3061.6 | 2.35 oct | 0.0984 to 0.3867 | 0.387 | 0.617 | 12.0 | 5.5 |
| 44.1 kHz | glide | 1.00 | C1 program 0 | sine 110 Hz, 0.25 | 18.0 to 520.5 | 4.85 oct | 0.0000 to 0.0942 | 0.048 | 0.094 | 70.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | C1 program 4 | sine 110 Hz, 0.25 | 18.2 to 1640.3 | 6.50 oct | 0.0000 to 0.2332 | 0.131 | 0.401 | 43.5 | 0.5 |
| 44.1 kHz | glide | 1.00 | C1 program 7 | sine 110 Hz, 0.25 | 18.3 to 2133.5 | 6.86 oct | 0.0000 to 0.2855 | 0.182 | 0.581 | 32.5 | 1.0 |
| 44.1 kHz | glide | 1.00 | C1 program 0 | tone 330 Hz, peak 0.5 | 19.6 to 785.6 | 5.33 oct | 0.0000 to 0.1322 | 0.141 | 0.191 | 93.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | C1 program 4 | tone 330 Hz, peak 0.5 | 637.9 to 2711.1 | 2.09 oct | 0.1011 to 0.3516 | 0.410 | 0.568 | 11.0 | 2.5 |
| 44.1 kHz | glide | 1.00 | C1 program 7 | tone 330 Hz, peak 0.5 | 1369.5 to 3981.1 | 1.54 oct | 0.1943 to 0.4801 | 0.450 | 0.597 | 0.0 | 8.5 |
| 44.1 kHz | glide | 1.00 | C1-C3 program 0 | sine 220 Hz, 0.5 | 18.2 to 714.5 | 5.29 oct | 0.0000 to 0.1238 | 0.073 | 0.130 | 92.5 | 0.5 |
| 44.1 kHz | glide | 1.00 | C1-C3 program 4 | sine 220 Hz, 0.5 | 128.1 to 2200.5 | 4.10 oct | 0.0235 to 0.2969 | 0.278 | 0.505 | 31.5 | 0.5 |
| 44.1 kHz | glide | 1.00 | C1-C3 program 7 | sine 220 Hz, 0.5 | 600.0 to 3061.6 | 2.35 oct | 0.0984 to 0.3867 | 0.387 | 0.617 | 12.0 | 5.5 |
| 44.1 kHz | glide | 1.00 | C1-C3 program 0 | sine 110 Hz, 0.25 | 18.0 to 520.5 | 4.85 oct | 0.0000 to 0.0942 | 0.048 | 0.094 | 70.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | C1-C3 program 4 | sine 110 Hz, 0.25 | 18.2 to 1640.3 | 6.50 oct | 0.0000 to 0.2332 | 0.131 | 0.401 | 43.5 | 0.5 |
| 44.1 kHz | glide | 1.00 | C1-C3 program 7 | sine 110 Hz, 0.25 | 18.3 to 2133.5 | 6.86 oct | 0.0000 to 0.2855 | 0.182 | 0.581 | 32.5 | 1.0 |
| 44.1 kHz | glide | 1.00 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 19.6 to 785.6 | 5.33 oct | 0.0000 to 0.1322 | 0.141 | 0.191 | 93.0 | 0.5 |
| 44.1 kHz | glide | 1.00 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 637.9 to 2711.1 | 2.09 oct | 0.1011 to 0.3516 | 0.410 | 0.568 | 11.0 | 2.5 |
| 44.1 kHz | glide | 1.00 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1369.5 to 3981.1 | 1.54 oct | 0.1943 to 0.4801 | 0.450 | 0.597 | 0.0 | 8.5 |
| 44.1 kHz | vibrato | 0.00 | as written program 0 | sine 220 Hz, 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.00 | as written program 4 | sine 220 Hz, 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.008 | 0.094 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.00 | as written program 7 | sine 220 Hz, 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.00 | as written program 0 | sine 110 Hz, 0.25 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.00 | as written program 4 | sine 110 Hz, 0.25 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.082 | 0.545 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.00 | as written program 7 | sine 110 Hz, 0.25 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.206 | 0.714 | 0.0 | 1.0 |
| 44.1 kHz | vibrato | 0.00 | as written program 0 | tone 330 Hz, peak 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.00 | as written program 4 | tone 330 Hz, peak 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.00 | as written program 7 | tone 330 Hz, peak 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.00 | C1 program 0 | sine 220 Hz, 0.5 | 203.0 to 237.0 | 0.22 oct | 0.0131 to 0.0711 | 0.715 | 0.847 | 0.0 | 0.0 |
| 44.1 kHz | vibrato | 0.00 | C1 program 4 | sine 220 Hz, 0.5 | 1060.0 to 1136.6 | 0.10 oct | 0.1339 to 0.1955 | 0.836 | 0.921 | 0.0 | 0.0 |
| 44.1 kHz | vibrato | 0.00 | C1 program 7 | sine 220 Hz, 0.5 | 1676.5 to 1856.9 | 0.15 oct | 0.2089 to 0.2750 | 0.710 | 0.814 | 0.0 | 2.0 |
| 44.1 kHz | vibrato | 0.00 | C1 program 0 | sine 110 Hz, 0.25 | 94.1 to 153.0 | 0.70 oct | 0.0000 to 0.0520 | 0.514 | 0.724 | 0.0 | 4.0 |
| 44.1 kHz | vibrato | 0.00 | C1 program 4 | sine 110 Hz, 0.25 | 492.7 to 614.0 | 0.32 oct | 0.0591 to 0.1213 | 0.683 | 0.845 | 0.0 | 3.0 |
| 44.1 kHz | vibrato | 0.00 | C1 program 7 | sine 110 Hz, 0.25 | 840.1 to 920.6 | 0.13 oct | 0.1067 to 0.1666 | 0.842 | 0.929 | 0.0 | 0.0 |
| 44.1 kHz | vibrato | 0.00 | C1 program 0 | tone 330 Hz, peak 0.5 | 303.7 to 357.5 | 0.24 oct | 0.0292 to 0.0887 | 0.754 | 0.909 | 0.0 | 1.0 |
| 44.1 kHz | vibrato | 0.00 | C1 program 4 | tone 330 Hz, peak 0.5 | 1590.9 to 1716.6 | 0.11 oct | 0.1983 to 0.2591 | 0.763 | 0.849 | 0.0 | 0.0 |
| 44.1 kHz | vibrato | 0.00 | C1 program 7 | tone 330 Hz, peak 0.5 | 2162.0 to 2767.4 | 0.36 oct | 0.2994 to 0.3308 | 0.266 | 0.641 | 0.0 | 2.0 |
| 44.1 kHz | vibrato | 0.00 | C1-C3 program 0 | sine 220 Hz, 0.5 | 203.0 to 237.0 | 0.22 oct | 0.0131 to 0.0711 | 0.715 | 0.847 | 0.0 | 0.0 |
| 44.1 kHz | vibrato | 0.00 | C1-C3 program 4 | sine 220 Hz, 0.5 | 1060.0 to 1136.6 | 0.10 oct | 0.1339 to 0.1955 | 0.836 | 0.921 | 0.0 | 0.0 |
| 44.1 kHz | vibrato | 0.00 | C1-C3 program 7 | sine 220 Hz, 0.5 | 1676.5 to 1856.9 | 0.15 oct | 0.2089 to 0.2750 | 0.710 | 0.814 | 0.0 | 2.0 |
| 44.1 kHz | vibrato | 0.00 | C1-C3 program 0 | sine 110 Hz, 0.25 | 94.1 to 153.0 | 0.70 oct | 0.0000 to 0.0520 | 0.514 | 0.724 | 0.0 | 4.0 |
| 44.1 kHz | vibrato | 0.00 | C1-C3 program 4 | sine 110 Hz, 0.25 | 492.7 to 614.0 | 0.32 oct | 0.0591 to 0.1213 | 0.683 | 0.845 | 0.0 | 3.0 |
| 44.1 kHz | vibrato | 0.00 | C1-C3 program 7 | sine 110 Hz, 0.25 | 840.1 to 920.6 | 0.13 oct | 0.1067 to 0.1666 | 0.842 | 0.929 | 0.0 | 0.0 |
| 44.1 kHz | vibrato | 0.00 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 303.7 to 357.5 | 0.24 oct | 0.0292 to 0.0887 | 0.754 | 0.909 | 0.0 | 1.0 |
| 44.1 kHz | vibrato | 0.00 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1590.9 to 1716.6 | 0.11 oct | 0.1983 to 0.2591 | 0.763 | 0.849 | 0.0 | 0.0 |
| 44.1 kHz | vibrato | 0.00 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 2162.0 to 2767.4 | 0.36 oct | 0.2994 to 0.3308 | 0.266 | 0.641 | 0.0 | 2.0 |
| 44.1 kHz | vibrato | 0.35 | as written program 0 | sine 220 Hz, 0.5 | 87.0 to 388.0 | 2.16 oct | 0.0000 to 0.0854 | 0.292 | 0.502 | 7.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | as written program 4 | sine 220 Hz, 0.5 | 768.5 to 1457.0 | 0.92 oct | 0.1026 to 0.2220 | 0.307 | 0.460 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | as written program 7 | sine 220 Hz, 0.5 | 1219.0 to 2234.8 | 0.87 oct | 0.1684 to 0.3100 | 0.353 | 0.505 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | as written program 0 | sine 110 Hz, 0.25 | 35.6 to 196.7 | 2.47 oct | 0.0000 to 0.0530 | 0.157 | 0.206 | 18.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | as written program 4 | sine 110 Hz, 0.25 | 234.4 to 883.4 | 1.91 oct | 0.0288 to 0.1553 | 0.202 | 0.348 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | as written program 7 | sine 110 Hz, 0.25 | 365.9 to 1402.5 | 1.94 oct | 0.0599 to 0.2073 | 0.149 | 0.325 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | as written program 0 | tone 330 Hz, peak 0.5 | 171.6 to 516.3 | 1.59 oct | 0.0140 to 0.1065 | 0.321 | 0.508 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | as written program 4 | tone 330 Hz, peak 0.5 | 1484.6 to 1806.3 | 0.28 oct | 0.1919 to 0.2694 | 0.647 | 0.685 | 0.0 | 0.0 |
| 44.1 kHz | vibrato | 0.35 | as written program 7 | tone 330 Hz, peak 0.5 | 2030.8 to 3115.3 | 0.62 oct | 0.2619 to 0.3861 | 0.414 | 0.598 | 0.0 | 2.5 |
| 44.1 kHz | vibrato | 0.35 | C1 program 0 | sine 220 Hz, 0.5 | 87.0 to 388.0 | 2.16 oct | 0.0000 to 0.0854 | 0.292 | 0.502 | 7.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | C1 program 4 | sine 220 Hz, 0.5 | 788.7 to 1452.8 | 0.88 oct | 0.1037 to 0.2217 | 0.417 | 0.646 | 0.0 | 4.0 |
| 44.1 kHz | vibrato | 0.35 | C1 program 7 | sine 220 Hz, 0.5 | 1220.1 to 2234.8 | 0.87 oct | 0.1686 to 0.3100 | 0.353 | 0.504 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | C1 program 0 | sine 110 Hz, 0.25 | 35.6 to 196.7 | 2.47 oct | 0.0000 to 0.0530 | 0.157 | 0.206 | 18.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | C1 program 4 | sine 110 Hz, 0.25 | 239.1 to 878.4 | 1.88 oct | 0.0294 to 0.1551 | 0.222 | 0.386 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | C1 program 7 | sine 110 Hz, 0.25 | 364.7 to 1400.7 | 1.94 oct | 0.0597 to 0.2071 | 0.149 | 0.325 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | C1 program 0 | tone 330 Hz, peak 0.5 | 171.6 to 516.3 | 1.59 oct | 0.0140 to 0.1065 | 0.321 | 0.508 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | C1 program 4 | tone 330 Hz, peak 0.5 | 1482.3 to 1808.6 | 0.29 oct | 0.1917 to 0.2695 | 0.646 | 0.686 | 0.0 | 0.0 |
| 44.1 kHz | vibrato | 0.35 | C1 program 7 | tone 330 Hz, peak 0.5 | 2033.5 to 3125.5 | 0.62 oct | 0.2649 to 0.3943 | 0.428 | 0.607 | 0.0 | 2.0 |
| 44.1 kHz | vibrato | 0.35 | C1-C3 program 0 | sine 220 Hz, 0.5 | 87.0 to 388.0 | 2.16 oct | 0.0000 to 0.0854 | 0.292 | 0.502 | 7.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | C1-C3 program 4 | sine 220 Hz, 0.5 | 788.7 to 1452.8 | 0.88 oct | 0.1037 to 0.2217 | 0.417 | 0.646 | 0.0 | 4.0 |
| 44.1 kHz | vibrato | 0.35 | C1-C3 program 7 | sine 220 Hz, 0.5 | 1220.1 to 2234.8 | 0.87 oct | 0.1686 to 0.3100 | 0.353 | 0.504 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | C1-C3 program 0 | sine 110 Hz, 0.25 | 35.6 to 196.7 | 2.47 oct | 0.0000 to 0.0530 | 0.157 | 0.206 | 18.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | C1-C3 program 4 | sine 110 Hz, 0.25 | 239.1 to 878.4 | 1.88 oct | 0.0294 to 0.1551 | 0.222 | 0.386 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | C1-C3 program 7 | sine 110 Hz, 0.25 | 364.7 to 1400.7 | 1.94 oct | 0.0597 to 0.2071 | 0.149 | 0.325 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 171.6 to 516.3 | 1.59 oct | 0.0140 to 0.1065 | 0.321 | 0.508 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.35 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1482.3 to 1808.6 | 0.29 oct | 0.1917 to 0.2695 | 0.646 | 0.686 | 0.0 | 0.0 |
| 44.1 kHz | vibrato | 0.35 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 2033.5 to 3125.5 | 0.62 oct | 0.2649 to 0.3943 | 0.428 | 0.607 | 0.0 | 2.0 |
| 44.1 kHz | vibrato | 0.65 | as written program 0 | sine 220 Hz, 0.5 | 44.7 to 471.4 | 3.40 oct | 0.0000 to 0.0954 | 0.216 | 0.391 | 63.5 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | as written program 4 | sine 220 Hz, 0.5 | 748.8 to 1468.8 | 0.97 oct | 0.0978 to 0.2301 | 0.479 | 0.608 | 0.0 | 7.0 |
| 44.1 kHz | vibrato | 0.65 | as written program 7 | sine 220 Hz, 0.5 | 948.1 to 2485.9 | 1.39 oct | 0.1351 to 0.3346 | 0.303 | 0.544 | 0.0 | 1.5 |
| 44.1 kHz | vibrato | 0.65 | as written program 0 | sine 110 Hz, 0.25 | 18.0 to 282.2 | 3.97 oct | 0.0000 to 0.0771 | 0.154 | 0.339 | 55.0 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | as written program 4 | sine 110 Hz, 0.25 | 169.7 to 964.3 | 2.51 oct | 0.0096 to 0.1666 | 0.284 | 0.462 | 10.0 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | as written program 7 | sine 110 Hz, 0.25 | 80.5 to 1581.8 | 4.30 oct | 0.0168 to 0.2312 | 0.154 | 0.274 | 17.5 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | as written program 0 | tone 330 Hz, peak 0.5 | 88.1 to 601.7 | 2.77 oct | 0.0034 to 0.1157 | 0.280 | 0.449 | 48.0 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | as written program 4 | tone 330 Hz, peak 0.5 | 1168.1 to 2163.1 | 0.89 oct | 0.1513 to 0.3121 | 0.487 | 0.618 | 0.0 | 5.0 |
| 44.1 kHz | vibrato | 0.65 | as written program 7 | tone 330 Hz, peak 0.5 | 1790.3 to 3450.2 | 0.95 oct | 0.2324 to 0.4343 | 0.427 | 0.583 | 0.0 | 1.0 |
| 44.1 kHz | vibrato | 0.65 | C1 program 0 | sine 220 Hz, 0.5 | 44.7 to 471.4 | 3.40 oct | 0.0000 to 0.0954 | 0.216 | 0.391 | 63.5 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | C1 program 4 | sine 220 Hz, 0.5 | 752.5 to 1460.1 | 0.96 oct | 0.0983 to 0.2297 | 0.483 | 0.610 | 0.0 | 8.0 |
| 44.1 kHz | vibrato | 0.65 | C1 program 7 | sine 220 Hz, 0.5 | 948.1 to 2485.9 | 1.39 oct | 0.1351 to 0.3346 | 0.303 | 0.544 | 0.0 | 1.5 |
| 44.1 kHz | vibrato | 0.65 | C1 program 0 | sine 110 Hz, 0.25 | 18.0 to 282.2 | 3.97 oct | 0.0000 to 0.0771 | 0.154 | 0.339 | 55.0 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | C1 program 4 | sine 110 Hz, 0.25 | 167.9 to 973.9 | 2.54 oct | 0.0093 to 0.1678 | 0.283 | 0.454 | 10.0 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | C1 program 7 | sine 110 Hz, 0.25 | 41.1 to 1619.6 | 5.30 oct | 0.0079 to 0.2229 | 0.145 | 0.351 | 20.0 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | C1 program 0 | tone 330 Hz, peak 0.5 | 88.1 to 601.7 | 2.77 oct | 0.0034 to 0.1157 | 0.280 | 0.449 | 48.0 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | C1 program 4 | tone 330 Hz, peak 0.5 | 1158.2 to 2169.6 | 0.91 oct | 0.1514 to 0.3126 | 0.475 | 0.605 | 0.0 | 6.0 |
| 44.1 kHz | vibrato | 0.65 | C1 program 7 | tone 330 Hz, peak 0.5 | 1749.3 to 3470.3 | 0.99 oct | 0.2299 to 0.4342 | 0.419 | 0.551 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | C1-C3 program 0 | sine 220 Hz, 0.5 | 44.7 to 471.4 | 3.40 oct | 0.0000 to 0.0954 | 0.216 | 0.391 | 63.5 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | C1-C3 program 4 | sine 220 Hz, 0.5 | 752.5 to 1460.1 | 0.96 oct | 0.0983 to 0.2297 | 0.483 | 0.610 | 0.0 | 8.0 |
| 44.1 kHz | vibrato | 0.65 | C1-C3 program 7 | sine 220 Hz, 0.5 | 948.1 to 2485.9 | 1.39 oct | 0.1351 to 0.3346 | 0.303 | 0.544 | 0.0 | 1.5 |
| 44.1 kHz | vibrato | 0.65 | C1-C3 program 0 | sine 110 Hz, 0.25 | 18.0 to 282.2 | 3.97 oct | 0.0000 to 0.0771 | 0.154 | 0.339 | 55.0 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | C1-C3 program 4 | sine 110 Hz, 0.25 | 167.9 to 973.9 | 2.54 oct | 0.0093 to 0.1678 | 0.283 | 0.454 | 10.0 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | C1-C3 program 7 | sine 110 Hz, 0.25 | 41.1 to 1619.6 | 5.30 oct | 0.0079 to 0.2229 | 0.145 | 0.351 | 20.0 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 88.1 to 601.7 | 2.77 oct | 0.0034 to 0.1157 | 0.280 | 0.449 | 48.0 | 0.5 |
| 44.1 kHz | vibrato | 0.65 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1158.2 to 2169.6 | 0.91 oct | 0.1514 to 0.3126 | 0.475 | 0.605 | 0.0 | 6.0 |
| 44.1 kHz | vibrato | 0.65 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1749.3 to 3470.3 | 0.99 oct | 0.2299 to 0.4342 | 0.419 | 0.551 | 0.0 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | as written program 0 | sine 220 Hz, 0.5 | 18.0 to 719.3 | 5.32 oct | 0.0000 to 0.1144 | 0.212 | 0.427 | 84.0 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | as written program 4 | sine 220 Hz, 0.5 | 334.3 to 1896.4 | 2.50 oct | 0.0464 to 0.2816 | 0.318 | 0.513 | 31.5 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | as written program 7 | sine 220 Hz, 0.5 | 598.7 to 2948.7 | 2.30 oct | 0.0875 to 0.3869 | 0.355 | 0.531 | 17.5 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | as written program 0 | sine 110 Hz, 0.25 | 18.0 to 490.0 | 4.77 oct | 0.0000 to 0.1005 | 0.131 | 0.240 | 80.0 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | as written program 4 | sine 110 Hz, 0.25 | 18.0 to 1427.7 | 6.31 oct | 0.0000 to 0.2202 | 0.166 | 0.410 | 51.0 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | as written program 7 | sine 110 Hz, 0.25 | 18.0 to 2059.6 | 6.84 oct | 0.0000 to 0.2874 | 0.206 | 0.345 | 39.0 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | as written program 0 | tone 330 Hz, peak 0.5 | 20.2 to 748.2 | 5.21 oct | 0.0000 to 0.1214 | 0.317 | 0.450 | 76.0 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | as written program 4 | tone 330 Hz, peak 0.5 | 833.2 to 2502.1 | 1.59 oct | 0.1105 to 0.3430 | 0.511 | 0.669 | 3.5 | 6.0 |
| 44.1 kHz | vibrato | 1.00 | as written program 7 | tone 330 Hz, peak 0.5 | 1522.4 to 3730.1 | 1.29 oct | 0.1952 to 0.4703 | 0.451 | 0.623 | 0.0 | 3.0 |
| 44.1 kHz | vibrato | 1.00 | C1 program 0 | sine 220 Hz, 0.5 | 18.0 to 719.3 | 5.32 oct | 0.0000 to 0.1144 | 0.212 | 0.427 | 84.0 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | C1 program 4 | sine 220 Hz, 0.5 | 415.7 to 1894.3 | 2.19 oct | 0.0525 to 0.2774 | 0.283 | 0.441 | 40.5 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | C1 program 7 | sine 220 Hz, 0.5 | 735.0 to 2923.1 | 1.99 oct | 0.0995 to 0.3868 | 0.393 | 0.558 | 13.0 | 2.0 |
| 44.1 kHz | vibrato | 1.00 | C1 program 0 | sine 110 Hz, 0.25 | 18.0 to 490.0 | 4.77 oct | 0.0000 to 0.1005 | 0.131 | 0.240 | 80.0 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | C1 program 4 | sine 110 Hz, 0.25 | 18.0 to 1415.4 | 6.30 oct | 0.0000 to 0.2187 | 0.165 | 0.414 | 51.5 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | C1 program 7 | sine 110 Hz, 0.25 | 18.0 to 2069.2 | 6.84 oct | 0.0000 to 0.2896 | 0.209 | 0.345 | 37.5 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | C1 program 0 | tone 330 Hz, peak 0.5 | 20.2 to 748.2 | 5.21 oct | 0.0000 to 0.1214 | 0.317 | 0.450 | 76.0 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | C1 program 4 | tone 330 Hz, peak 0.5 | 833.2 to 2458.3 | 1.56 oct | 0.1105 to 0.3382 | 0.499 | 0.669 | 3.5 | 6.5 |
| 44.1 kHz | vibrato | 1.00 | C1 program 7 | tone 330 Hz, peak 0.5 | 1507.6 to 3721.8 | 1.30 oct | 0.1945 to 0.4691 | 0.451 | 0.556 | 0.0 | 3.0 |
| 44.1 kHz | vibrato | 1.00 | C1-C3 program 0 | sine 220 Hz, 0.5 | 18.0 to 719.3 | 5.32 oct | 0.0000 to 0.1144 | 0.212 | 0.427 | 84.0 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | C1-C3 program 4 | sine 220 Hz, 0.5 | 415.7 to 1894.3 | 2.19 oct | 0.0525 to 0.2774 | 0.283 | 0.441 | 40.5 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | C1-C3 program 7 | sine 220 Hz, 0.5 | 735.0 to 2923.1 | 1.99 oct | 0.0995 to 0.3868 | 0.393 | 0.558 | 13.0 | 2.0 |
| 44.1 kHz | vibrato | 1.00 | C1-C3 program 0 | sine 110 Hz, 0.25 | 18.0 to 490.0 | 4.77 oct | 0.0000 to 0.1005 | 0.131 | 0.240 | 80.0 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | C1-C3 program 4 | sine 110 Hz, 0.25 | 18.0 to 1415.4 | 6.30 oct | 0.0000 to 0.2187 | 0.165 | 0.414 | 51.5 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | C1-C3 program 7 | sine 110 Hz, 0.25 | 18.0 to 2069.2 | 6.84 oct | 0.0000 to 0.2896 | 0.209 | 0.345 | 37.5 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 20.2 to 748.2 | 5.21 oct | 0.0000 to 0.1214 | 0.317 | 0.450 | 76.0 | 0.5 |
| 44.1 kHz | vibrato | 1.00 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 833.2 to 2458.3 | 1.56 oct | 0.1105 to 0.3382 | 0.499 | 0.669 | 3.5 | 6.5 |
| 44.1 kHz | vibrato | 1.00 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1507.6 to 3721.8 | 1.30 oct | 0.1945 to 0.4691 | 0.451 | 0.556 | 0.0 | 3.0 |
| 48.0 kHz | glide | 0.00 | as written program 0 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | as written program 4 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | as written program 7 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | as written program 0 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | as written program 4 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | as written program 7 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.076 | 0.077 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | as written program 0 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | as written program 4 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | as written program 7 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1 program 0 | sine 220 Hz, 0.5 | 184.8 to 255.6 | 0.47 oct | 0.0355 to 0.0475 | 0.380 | 0.480 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1 program 4 | sine 220 Hz, 0.5 | 921.8 to 1281.2 | 0.48 oct | 0.1420 to 0.1868 | 0.291 | 0.402 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1 program 7 | sine 220 Hz, 0.5 | 1537.2 to 1989.9 | 0.37 oct | 0.2173 to 0.2691 | 0.381 | 0.482 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1 program 0 | sine 110 Hz, 0.25 | 83.2 to 203.4 | 1.29 oct | 0.0000 to 0.0975 | 0.154 | 0.376 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1 program 4 | sine 110 Hz, 0.25 | 483.7 to 617.4 | 0.35 oct | 0.0824 to 0.1014 | 0.502 | 0.608 | 0.0 | 12.0 |
| 48.0 kHz | glide | 0.00 | C1 program 7 | sine 110 Hz, 0.25 | 666.1 to 1095.9 | 0.72 oct | 0.1081 to 0.1640 | 0.165 | 0.269 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1 program 0 | tone 330 Hz, peak 0.5 | 273.3 to 387.9 | 0.51 oct | 0.0504 to 0.0683 | 0.303 | 0.404 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1 program 4 | tone 330 Hz, peak 0.5 | 1566.6 to 1734.7 | 0.15 oct | 0.2207 to 0.2402 | 0.707 | 0.767 | 0.0 | 1.0 |
| 48.0 kHz | glide | 0.00 | C1 program 7 | tone 330 Hz, peak 0.5 | 2404.8 to 3291.4 | 0.45 oct | 0.3147 to 0.4077 | 0.456 | 0.571 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1-C3 program 0 | sine 220 Hz, 0.5 | 184.8 to 255.6 | 0.47 oct | 0.0355 to 0.0475 | 0.380 | 0.480 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1-C3 program 4 | sine 220 Hz, 0.5 | 921.8 to 1281.2 | 0.48 oct | 0.1420 to 0.1868 | 0.291 | 0.402 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1-C3 program 7 | sine 220 Hz, 0.5 | 1537.2 to 1989.9 | 0.37 oct | 0.2173 to 0.2691 | 0.381 | 0.482 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1-C3 program 0 | sine 110 Hz, 0.25 | 83.2 to 203.4 | 1.29 oct | 0.0000 to 0.0975 | 0.154 | 0.376 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1-C3 program 4 | sine 110 Hz, 0.25 | 483.7 to 617.4 | 0.35 oct | 0.0824 to 0.1014 | 0.502 | 0.608 | 0.0 | 12.0 |
| 48.0 kHz | glide | 0.00 | C1-C3 program 7 | sine 110 Hz, 0.25 | 666.1 to 1095.9 | 0.72 oct | 0.1081 to 0.1640 | 0.165 | 0.269 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 273.3 to 387.9 | 0.51 oct | 0.0504 to 0.0683 | 0.303 | 0.404 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.00 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1566.6 to 1734.7 | 0.15 oct | 0.2207 to 0.2402 | 0.707 | 0.767 | 0.0 | 1.0 |
| 48.0 kHz | glide | 0.00 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 2404.8 to 3291.4 | 0.45 oct | 0.3147 to 0.4077 | 0.456 | 0.571 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | as written program 0 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | as written program 4 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | as written program 7 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | as written program 0 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | as written program 4 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | as written program 7 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.281 | 0.286 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | as written program 0 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | as written program 4 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | as written program 7 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1 program 0 | sine 220 Hz, 0.5 | 64.7 to 439.8 | 2.76 oct | 0.0000 to 0.0919 | 0.148 | 0.259 | 3.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1 program 4 | sine 220 Hz, 0.5 | 643.6 to 1592.3 | 1.31 oct | 0.0927 to 0.2364 | 0.279 | 0.414 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1 program 7 | sine 220 Hz, 0.5 | 1152.8 to 2323.2 | 1.01 oct | 0.1595 to 0.3161 | 0.364 | 0.534 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1 program 0 | sine 110 Hz, 0.25 | 25.6 to 254.7 | 3.32 oct | 0.0000 to 0.0585 | 0.063 | 0.094 | 25.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1 program 4 | sine 110 Hz, 0.25 | 146.7 to 1027.8 | 2.81 oct | 0.0165 to 0.1684 | 0.129 | 0.212 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1 program 7 | sine 110 Hz, 0.25 | 362.0 to 1272.1 | 1.81 oct | 0.0517 to 0.1930 | 0.248 | 0.435 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1 program 0 | tone 330 Hz, peak 0.5 | 141.8 to 553.7 | 1.97 oct | 0.0136 to 0.1071 | 0.197 | 0.362 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1 program 4 | tone 330 Hz, peak 0.5 | 1154.7 to 2093.2 | 0.86 oct | 0.1586 to 0.2919 | 0.369 | 0.540 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1 program 7 | tone 330 Hz, peak 0.5 | 2143.6 to 3067.7 | 0.52 oct | 0.2769 to 0.3925 | 0.537 | 0.668 | 0.0 | 9.0 |
| 48.0 kHz | glide | 0.35 | C1-C3 program 0 | sine 220 Hz, 0.5 | 64.7 to 439.8 | 2.76 oct | 0.0000 to 0.0919 | 0.148 | 0.259 | 3.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1-C3 program 4 | sine 220 Hz, 0.5 | 643.6 to 1592.3 | 1.31 oct | 0.0927 to 0.2364 | 0.279 | 0.414 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1-C3 program 7 | sine 220 Hz, 0.5 | 1152.8 to 2323.2 | 1.01 oct | 0.1595 to 0.3161 | 0.364 | 0.534 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1-C3 program 0 | sine 110 Hz, 0.25 | 25.6 to 254.7 | 3.32 oct | 0.0000 to 0.0585 | 0.063 | 0.094 | 25.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1-C3 program 4 | sine 110 Hz, 0.25 | 146.7 to 1027.8 | 2.81 oct | 0.0165 to 0.1684 | 0.129 | 0.212 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1-C3 program 7 | sine 110 Hz, 0.25 | 362.0 to 1272.1 | 1.81 oct | 0.0517 to 0.1930 | 0.248 | 0.435 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 141.8 to 553.7 | 1.97 oct | 0.0136 to 0.1071 | 0.197 | 0.362 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1154.7 to 2093.2 | 0.86 oct | 0.1586 to 0.2919 | 0.369 | 0.540 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.35 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 2143.6 to 3067.7 | 0.52 oct | 0.2769 to 0.3925 | 0.537 | 0.668 | 0.0 | 9.0 |
| 48.0 kHz | glide | 0.65 | as written program 0 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | as written program 4 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | as written program 7 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | as written program 0 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | as written program 4 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | as written program 7 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.374 | 0.381 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | as written program 0 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | as written program 4 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | as written program 7 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1 program 0 | sine 220 Hz, 0.5 | 23.5 to 553.2 | 4.55 oct | 0.0000 to 0.1037 | 0.097 | 0.160 | 53.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1 program 4 | sine 220 Hz, 0.5 | 440.5 to 1839.1 | 2.06 oct | 0.0703 to 0.2592 | 0.279 | 0.488 | 1.5 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1 program 7 | sine 220 Hz, 0.5 | 913.3 to 2623.7 | 1.52 oct | 0.1344 to 0.3420 | 0.403 | 0.647 | 0.0 | 1.5 |
| 48.0 kHz | glide | 0.65 | C1 program 0 | sine 110 Hz, 0.25 | 18.6 to 479.0 | 4.68 oct | 0.0000 to 0.0942 | 0.044 | 0.072 | 49.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1 program 4 | sine 110 Hz, 0.25 | 21.9 to 1306.0 | 5.90 oct | 0.0000 to 0.1944 | 0.152 | 0.286 | 20.5 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1 program 7 | sine 110 Hz, 0.25 | 142.1 to 1760.3 | 3.63 oct | 0.0255 to 0.2482 | 0.194 | 0.487 | 10.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1 program 0 | tone 330 Hz, peak 0.5 | 46.8 to 668.9 | 3.84 oct | 0.0000 to 0.1189 | 0.153 | 0.239 | 46.5 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1 program 4 | tone 330 Hz, peak 0.5 | 941.4 to 2389.2 | 1.34 oct | 0.1374 to 0.3193 | 0.423 | 0.571 | 0.0 | 2.0 |
| 48.0 kHz | glide | 0.65 | C1 program 7 | tone 330 Hz, peak 0.5 | 1702.9 to 3552.9 | 1.06 oct | 0.2315 to 0.4397 | 0.483 | 0.629 | 0.0 | 9.0 |
| 48.0 kHz | glide | 0.65 | C1-C3 program 0 | sine 220 Hz, 0.5 | 23.5 to 553.2 | 4.55 oct | 0.0000 to 0.1037 | 0.097 | 0.160 | 53.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1-C3 program 4 | sine 220 Hz, 0.5 | 440.5 to 1839.1 | 2.06 oct | 0.0703 to 0.2592 | 0.279 | 0.488 | 1.5 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1-C3 program 7 | sine 220 Hz, 0.5 | 913.3 to 2623.7 | 1.52 oct | 0.1344 to 0.3420 | 0.403 | 0.647 | 0.0 | 1.5 |
| 48.0 kHz | glide | 0.65 | C1-C3 program 0 | sine 110 Hz, 0.25 | 18.6 to 479.0 | 4.68 oct | 0.0000 to 0.0942 | 0.044 | 0.072 | 49.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1-C3 program 4 | sine 110 Hz, 0.25 | 21.9 to 1306.0 | 5.90 oct | 0.0000 to 0.1944 | 0.152 | 0.286 | 20.5 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1-C3 program 7 | sine 110 Hz, 0.25 | 142.1 to 1760.3 | 3.63 oct | 0.0255 to 0.2482 | 0.194 | 0.487 | 10.0 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 46.8 to 668.9 | 3.84 oct | 0.0000 to 0.1189 | 0.153 | 0.239 | 46.5 | 0.5 |
| 48.0 kHz | glide | 0.65 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 941.4 to 2389.2 | 1.34 oct | 0.1374 to 0.3193 | 0.423 | 0.571 | 0.0 | 2.0 |
| 48.0 kHz | glide | 0.65 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1702.9 to 3552.9 | 1.06 oct | 0.2315 to 0.4397 | 0.483 | 0.629 | 0.0 | 9.0 |
| 48.0 kHz | glide | 1.00 | as written program 0 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | as written program 4 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.110 | 0.112 | 0.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | as written program 7 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | as written program 0 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | as written program 4 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.015 | 0.015 | 0.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | as written program 7 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.442 | 0.449 | 0.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | as written program 0 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | as written program 4 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | as written program 7 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1 program 0 | sine 220 Hz, 0.5 | 18.2 to 703.6 | 5.27 oct | 0.0000 to 0.1223 | 0.077 | 0.136 | 90.5 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1 program 4 | sine 220 Hz, 0.5 | 197.6 to 2206.1 | 3.48 oct | 0.0361 to 0.2976 | 0.254 | 0.444 | 35.5 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1 program 7 | sine 220 Hz, 0.5 | 695.8 to 3078.5 | 2.15 oct | 0.1105 to 0.3896 | 0.343 | 0.566 | 13.0 | 1.5 |
| 48.0 kHz | glide | 1.00 | C1 program 0 | sine 110 Hz, 0.25 | 18.0 to 512.5 | 4.83 oct | 0.0000 to 0.0930 | 0.045 | 0.086 | 68.5 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1 program 4 | sine 110 Hz, 0.25 | 18.2 to 1626.8 | 6.49 oct | 0.0000 to 0.2315 | 0.105 | 0.186 | 47.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1 program 7 | sine 110 Hz, 0.25 | 18.4 to 2087.6 | 6.83 oct | 0.0000 to 0.2811 | 0.142 | 0.282 | 34.5 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1 program 0 | tone 330 Hz, peak 0.5 | 20.2 to 791.7 | 5.29 oct | 0.0000 to 0.1323 | 0.144 | 0.208 | 91.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1 program 4 | tone 330 Hz, peak 0.5 | 629.1 to 2683.6 | 2.09 oct | 0.0997 to 0.3491 | 0.400 | 0.609 | 17.0 | 2.0 |
| 48.0 kHz | glide | 1.00 | C1 program 7 | tone 330 Hz, peak 0.5 | 1518.0 to 3890.1 | 1.36 oct | 0.2126 to 0.4714 | 0.499 | 0.653 | 0.0 | 8.5 |
| 48.0 kHz | glide | 1.00 | C1-C3 program 0 | sine 220 Hz, 0.5 | 18.2 to 703.6 | 5.27 oct | 0.0000 to 0.1223 | 0.077 | 0.136 | 90.5 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1-C3 program 4 | sine 220 Hz, 0.5 | 197.6 to 2206.1 | 3.48 oct | 0.0361 to 0.2976 | 0.254 | 0.444 | 35.5 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1-C3 program 7 | sine 220 Hz, 0.5 | 695.8 to 3078.5 | 2.15 oct | 0.1105 to 0.3896 | 0.343 | 0.566 | 13.0 | 1.5 |
| 48.0 kHz | glide | 1.00 | C1-C3 program 0 | sine 110 Hz, 0.25 | 18.0 to 512.5 | 4.83 oct | 0.0000 to 0.0930 | 0.045 | 0.086 | 68.5 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1-C3 program 4 | sine 110 Hz, 0.25 | 18.2 to 1626.8 | 6.49 oct | 0.0000 to 0.2315 | 0.105 | 0.186 | 47.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1-C3 program 7 | sine 110 Hz, 0.25 | 18.4 to 2087.6 | 6.83 oct | 0.0000 to 0.2811 | 0.142 | 0.282 | 34.5 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 20.2 to 791.7 | 5.29 oct | 0.0000 to 0.1323 | 0.144 | 0.208 | 91.0 | 0.5 |
| 48.0 kHz | glide | 1.00 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 629.1 to 2683.6 | 2.09 oct | 0.0997 to 0.3491 | 0.400 | 0.609 | 17.0 | 2.0 |
| 48.0 kHz | glide | 1.00 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1518.0 to 3890.1 | 1.36 oct | 0.2126 to 0.4714 | 0.499 | 0.653 | 0.0 | 8.5 |
| 48.0 kHz | vibrato | 0.00 | as written program 0 | sine 220 Hz, 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.00 | as written program 4 | sine 220 Hz, 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.008 | 0.097 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.00 | as written program 7 | sine 220 Hz, 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.00 | as written program 0 | sine 110 Hz, 0.25 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.00 | as written program 4 | sine 110 Hz, 0.25 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.081 | 0.540 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.00 | as written program 7 | sine 110 Hz, 0.25 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.206 | 0.715 | 0.0 | 1.0 |
| 48.0 kHz | vibrato | 0.00 | as written program 0 | tone 330 Hz, peak 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.00 | as written program 4 | tone 330 Hz, peak 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.00 | as written program 7 | tone 330 Hz, peak 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.00 | C1 program 0 | sine 220 Hz, 0.5 | 203.0 to 237.1 | 0.22 oct | 0.0130 to 0.0711 | 0.715 | 0.849 | 0.0 | 0.0 |
| 48.0 kHz | vibrato | 0.00 | C1 program 4 | sine 220 Hz, 0.5 | 1059.8 to 1136.3 | 0.10 oct | 0.1339 to 0.1955 | 0.830 | 0.920 | 0.0 | 0.0 |
| 48.0 kHz | vibrato | 0.00 | C1 program 7 | sine 220 Hz, 0.5 | 1688.4 to 1843.4 | 0.13 oct | 0.2096 to 0.2748 | 0.723 | 0.824 | 0.0 | 0.0 |
| 48.0 kHz | vibrato | 0.00 | C1 program 0 | sine 110 Hz, 0.25 | 94.0 to 153.0 | 0.70 oct | 0.0000 to 0.0520 | 0.509 | 0.721 | 0.0 | 2.5 |
| 48.0 kHz | vibrato | 0.00 | C1 program 4 | sine 110 Hz, 0.25 | 492.5 to 613.8 | 0.32 oct | 0.0591 to 0.1213 | 0.683 | 0.842 | 0.0 | 3.0 |
| 48.0 kHz | vibrato | 0.00 | C1 program 7 | sine 110 Hz, 0.25 | 840.1 to 920.2 | 0.13 oct | 0.1067 to 0.1666 | 0.838 | 0.929 | 0.0 | 0.0 |
| 48.0 kHz | vibrato | 0.00 | C1 program 0 | tone 330 Hz, peak 0.5 | 303.0 to 358.2 | 0.24 oct | 0.0292 to 0.0888 | 0.748 | 0.905 | 0.0 | 1.5 |
| 48.0 kHz | vibrato | 0.00 | C1 program 4 | tone 330 Hz, peak 0.5 | 1590.1 to 1716.8 | 0.11 oct | 0.1983 to 0.2591 | 0.763 | 0.847 | 0.0 | 0.0 |
| 48.0 kHz | vibrato | 0.00 | C1 program 7 | tone 330 Hz, peak 0.5 | 2163.2 to 2759.2 | 0.35 oct | 0.2994 to 0.3285 | 0.256 | 0.642 | 0.0 | 1.5 |
| 48.0 kHz | vibrato | 0.00 | C1-C3 program 0 | sine 220 Hz, 0.5 | 203.0 to 237.1 | 0.22 oct | 0.0130 to 0.0711 | 0.715 | 0.849 | 0.0 | 0.0 |
| 48.0 kHz | vibrato | 0.00 | C1-C3 program 4 | sine 220 Hz, 0.5 | 1059.8 to 1136.3 | 0.10 oct | 0.1339 to 0.1955 | 0.830 | 0.920 | 0.0 | 0.0 |
| 48.0 kHz | vibrato | 0.00 | C1-C3 program 7 | sine 220 Hz, 0.5 | 1688.4 to 1843.4 | 0.13 oct | 0.2096 to 0.2748 | 0.723 | 0.824 | 0.0 | 0.0 |
| 48.0 kHz | vibrato | 0.00 | C1-C3 program 0 | sine 110 Hz, 0.25 | 94.0 to 153.0 | 0.70 oct | 0.0000 to 0.0520 | 0.509 | 0.721 | 0.0 | 2.5 |
| 48.0 kHz | vibrato | 0.00 | C1-C3 program 4 | sine 110 Hz, 0.25 | 492.5 to 613.8 | 0.32 oct | 0.0591 to 0.1213 | 0.683 | 0.842 | 0.0 | 3.0 |
| 48.0 kHz | vibrato | 0.00 | C1-C3 program 7 | sine 110 Hz, 0.25 | 840.1 to 920.2 | 0.13 oct | 0.1067 to 0.1666 | 0.838 | 0.929 | 0.0 | 0.0 |
| 48.0 kHz | vibrato | 0.00 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 303.0 to 358.2 | 0.24 oct | 0.0292 to 0.0888 | 0.748 | 0.905 | 0.0 | 1.5 |
| 48.0 kHz | vibrato | 0.00 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1590.1 to 1716.8 | 0.11 oct | 0.1983 to 0.2591 | 0.763 | 0.847 | 0.0 | 0.0 |
| 48.0 kHz | vibrato | 0.00 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 2163.2 to 2759.2 | 0.35 oct | 0.2994 to 0.3285 | 0.256 | 0.642 | 0.0 | 1.5 |
| 48.0 kHz | vibrato | 0.35 | as written program 0 | sine 220 Hz, 0.5 | 551.3 to 968.0 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | as written program 4 | sine 220 Hz, 0.5 | 551.3 to 968.0 | 0.81 oct | 0.1200 to 0.1200 | 0.048 | 0.087 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | as written program 7 | sine 220 Hz, 0.5 | 551.3 to 968.0 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | as written program 0 | sine 110 Hz, 0.25 | 551.3 to 968.0 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | as written program 4 | sine 110 Hz, 0.25 | 551.3 to 968.0 | 0.81 oct | 0.1200 to 0.1200 | 0.100 | 0.178 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | as written program 7 | sine 110 Hz, 0.25 | 551.3 to 968.0 | 0.81 oct | 0.1200 to 0.1200 | 0.290 | 0.447 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | as written program 0 | tone 330 Hz, peak 0.5 | 551.3 to 968.0 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | as written program 4 | tone 330 Hz, peak 0.5 | 551.3 to 968.0 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | as written program 7 | tone 330 Hz, peak 0.5 | 551.3 to 968.0 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | C1 program 0 | sine 220 Hz, 0.5 | 91.3 to 353.9 | 1.95 oct | 0.0000 to 0.0804 | 0.294 | 0.499 | 9.5 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | C1 program 4 | sine 220 Hz, 0.5 | 786.8 to 1451.1 | 0.88 oct | 0.1035 to 0.2215 | 0.418 | 0.646 | 0.0 | 4.5 |
| 48.0 kHz | vibrato | 0.35 | C1 program 7 | sine 220 Hz, 0.5 | 1183.0 to 2239.5 | 0.92 oct | 0.1653 to 0.3014 | 0.394 | 0.597 | 0.0 | 2.5 |
| 48.0 kHz | vibrato | 0.35 | C1 program 0 | sine 110 Hz, 0.25 | 35.0 to 199.8 | 2.52 oct | 0.0000 to 0.0523 | 0.158 | 0.204 | 20.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | C1 program 4 | sine 110 Hz, 0.25 | 262.1 to 873.4 | 1.74 oct | 0.0295 to 0.1560 | 0.247 | 0.374 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | C1 program 7 | sine 110 Hz, 0.25 | 362.8 to 1405.6 | 1.95 oct | 0.0592 to 0.2078 | 0.146 | 0.317 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | C1 program 0 | tone 330 Hz, peak 0.5 | 185.5 to 509.8 | 1.46 oct | 0.0158 to 0.1038 | 0.371 | 0.552 | 0.0 | 1.5 |
| 48.0 kHz | vibrato | 0.35 | C1 program 4 | tone 330 Hz, peak 0.5 | 1481.0 to 1809.2 | 0.29 oct | 0.1917 to 0.2696 | 0.646 | 0.688 | 0.0 | 1.5 |
| 48.0 kHz | vibrato | 0.35 | C1 program 7 | tone 330 Hz, peak 0.5 | 2004.7 to 3121.4 | 0.64 oct | 0.2643 to 0.3836 | 0.409 | 0.673 | 0.0 | 3.0 |
| 48.0 kHz | vibrato | 0.35 | C1-C3 program 0 | sine 220 Hz, 0.5 | 91.3 to 353.9 | 1.95 oct | 0.0000 to 0.0804 | 0.294 | 0.499 | 9.5 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | C1-C3 program 4 | sine 220 Hz, 0.5 | 786.8 to 1451.1 | 0.88 oct | 0.1035 to 0.2215 | 0.418 | 0.646 | 0.0 | 4.5 |
| 48.0 kHz | vibrato | 0.35 | C1-C3 program 7 | sine 220 Hz, 0.5 | 1183.0 to 2239.5 | 0.92 oct | 0.1653 to 0.3014 | 0.394 | 0.597 | 0.0 | 2.5 |
| 48.0 kHz | vibrato | 0.35 | C1-C3 program 0 | sine 110 Hz, 0.25 | 35.0 to 199.8 | 2.52 oct | 0.0000 to 0.0523 | 0.158 | 0.204 | 20.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | C1-C3 program 4 | sine 110 Hz, 0.25 | 262.1 to 873.4 | 1.74 oct | 0.0295 to 0.1560 | 0.247 | 0.374 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | C1-C3 program 7 | sine 110 Hz, 0.25 | 362.8 to 1405.6 | 1.95 oct | 0.0592 to 0.2078 | 0.146 | 0.317 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.35 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 185.5 to 509.8 | 1.46 oct | 0.0158 to 0.1038 | 0.371 | 0.552 | 0.0 | 1.5 |
| 48.0 kHz | vibrato | 0.35 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1481.0 to 1809.2 | 0.29 oct | 0.1917 to 0.2696 | 0.646 | 0.688 | 0.0 | 1.5 |
| 48.0 kHz | vibrato | 0.35 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 2004.7 to 3121.4 | 0.64 oct | 0.2643 to 0.3836 | 0.409 | 0.673 | 0.0 | 3.0 |
| 48.0 kHz | vibrato | 0.65 | as written program 0 | sine 220 Hz, 0.5 | 38.2 to 476.1 | 3.64 oct | 0.0000 to 0.0948 | 0.278 | 0.460 | 50.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | as written program 4 | sine 220 Hz, 0.5 | 723.9 to 1489.3 | 1.04 oct | 0.0951 to 0.2327 | 0.455 | 0.594 | 0.0 | 9.5 |
| 48.0 kHz | vibrato | 0.65 | as written program 7 | sine 220 Hz, 0.5 | 1074.5 to 2602.1 | 1.28 oct | 0.1566 to 0.3463 | 0.351 | 0.535 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | as written program 0 | sine 110 Hz, 0.25 | 18.0 to 288.8 | 4.00 oct | 0.0000 to 0.0787 | 0.151 | 0.327 | 53.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | as written program 4 | sine 110 Hz, 0.25 | 166.2 to 965.9 | 2.54 oct | 0.0093 to 0.1679 | 0.282 | 0.463 | 10.5 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | as written program 7 | sine 110 Hz, 0.25 | 58.5 to 1704.3 | 4.87 oct | 0.0144 to 0.2457 | 0.167 | 0.396 | 14.5 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | as written program 0 | tone 330 Hz, peak 0.5 | 89.2 to 604.4 | 2.76 oct | 0.0033 to 0.1140 | 0.312 | 0.459 | 44.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | as written program 4 | tone 330 Hz, peak 0.5 | 1197.5 to 2117.8 | 0.82 oct | 0.1603 to 0.3070 | 0.512 | 0.632 | 0.0 | 7.0 |
| 48.0 kHz | vibrato | 0.65 | as written program 7 | tone 330 Hz, peak 0.5 | 1786.0 to 3430.4 | 0.94 oct | 0.2323 to 0.4294 | 0.428 | 0.629 | 0.0 | 1.5 |
| 48.0 kHz | vibrato | 0.65 | C1 program 0 | sine 220 Hz, 0.5 | 38.2 to 476.1 | 3.64 oct | 0.0000 to 0.0948 | 0.278 | 0.460 | 50.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1 program 4 | sine 220 Hz, 0.5 | 745.2 to 1468.1 | 0.98 oct | 0.0975 to 0.2304 | 0.476 | 0.608 | 0.0 | 8.0 |
| 48.0 kHz | vibrato | 0.65 | C1 program 7 | sine 220 Hz, 0.5 | 883.0 to 2611.6 | 1.56 oct | 0.1323 to 0.3437 | 0.289 | 0.526 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1 program 0 | sine 110 Hz, 0.25 | 18.0 to 288.8 | 4.00 oct | 0.0000 to 0.0787 | 0.151 | 0.327 | 53.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1 program 4 | sine 110 Hz, 0.25 | 165.1 to 967.1 | 2.55 oct | 0.0086 to 0.1666 | 0.282 | 0.459 | 9.5 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1 program 7 | sine 110 Hz, 0.25 | 68.6 to 1781.0 | 4.70 oct | 0.0126 to 0.2503 | 0.140 | 0.355 | 21.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1 program 0 | tone 330 Hz, peak 0.5 | 89.2 to 604.4 | 2.76 oct | 0.0033 to 0.1140 | 0.312 | 0.459 | 44.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1 program 4 | tone 330 Hz, peak 0.5 | 1160.6 to 2175.5 | 0.91 oct | 0.1503 to 0.3128 | 0.467 | 0.596 | 0.0 | 6.0 |
| 48.0 kHz | vibrato | 0.65 | C1 program 7 | tone 330 Hz, peak 0.5 | 1755.7 to 3480.2 | 0.99 oct | 0.2298 to 0.4355 | 0.408 | 0.546 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1-C3 program 0 | sine 220 Hz, 0.5 | 38.2 to 476.1 | 3.64 oct | 0.0000 to 0.0948 | 0.278 | 0.460 | 50.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1-C3 program 4 | sine 220 Hz, 0.5 | 745.2 to 1468.1 | 0.98 oct | 0.0975 to 0.2304 | 0.476 | 0.608 | 0.0 | 8.0 |
| 48.0 kHz | vibrato | 0.65 | C1-C3 program 7 | sine 220 Hz, 0.5 | 883.0 to 2611.6 | 1.56 oct | 0.1323 to 0.3437 | 0.289 | 0.526 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1-C3 program 0 | sine 110 Hz, 0.25 | 18.0 to 288.8 | 4.00 oct | 0.0000 to 0.0787 | 0.151 | 0.327 | 53.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1-C3 program 4 | sine 110 Hz, 0.25 | 165.1 to 967.1 | 2.55 oct | 0.0086 to 0.1666 | 0.282 | 0.459 | 9.5 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1-C3 program 7 | sine 110 Hz, 0.25 | 68.6 to 1781.0 | 4.70 oct | 0.0126 to 0.2503 | 0.140 | 0.355 | 21.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 89.2 to 604.4 | 2.76 oct | 0.0033 to 0.1140 | 0.312 | 0.459 | 44.0 | 0.5 |
| 48.0 kHz | vibrato | 0.65 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1160.6 to 2175.5 | 0.91 oct | 0.1503 to 0.3128 | 0.467 | 0.596 | 0.0 | 6.0 |
| 48.0 kHz | vibrato | 0.65 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1755.7 to 3480.2 | 0.99 oct | 0.2298 to 0.4355 | 0.408 | 0.546 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | as written program 0 | sine 220 Hz, 0.5 | 18.0 to 705.6 | 5.29 oct | 0.0000 to 0.1145 | 0.164 | 0.383 | 90.5 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | as written program 4 | sine 220 Hz, 0.5 | 387.7 to 1981.3 | 2.35 oct | 0.0541 to 0.2872 | 0.312 | 0.584 | 34.5 | 1.0 |
| 48.0 kHz | vibrato | 1.00 | as written program 7 | sine 220 Hz, 0.5 | 663.3 to 2870.1 | 2.11 oct | 0.0915 to 0.3820 | 0.393 | 0.551 | 16.0 | 2.5 |
| 48.0 kHz | vibrato | 1.00 | as written program 0 | sine 110 Hz, 0.25 | 18.0 to 491.6 | 4.77 oct | 0.0000 to 0.0993 | 0.140 | 0.243 | 74.0 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | as written program 4 | sine 110 Hz, 0.25 | 18.0 to 1408.5 | 6.29 oct | 0.0000 to 0.2202 | 0.180 | 0.425 | 50.5 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | as written program 7 | sine 110 Hz, 0.25 | 18.0 to 2126.9 | 6.88 oct | 0.0000 to 0.2890 | 0.176 | 0.371 | 41.0 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | as written program 0 | tone 330 Hz, peak 0.5 | 21.3 to 746.4 | 5.13 oct | 0.0000 to 0.1304 | 0.292 | 0.470 | 82.5 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | as written program 4 | tone 330 Hz, peak 0.5 | 818.9 to 2487.9 | 1.60 oct | 0.1151 to 0.3391 | 0.451 | 0.620 | 3.5 | 5.5 |
| 48.0 kHz | vibrato | 1.00 | as written program 7 | tone 330 Hz, peak 0.5 | 1538.6 to 3722.9 | 1.27 oct | 0.1990 to 0.4714 | 0.438 | 0.544 | 0.0 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1 program 0 | sine 220 Hz, 0.5 | 18.0 to 705.6 | 5.29 oct | 0.0000 to 0.1145 | 0.164 | 0.383 | 90.5 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1 program 4 | sine 220 Hz, 0.5 | 246.0 to 1919.7 | 2.96 oct | 0.0367 to 0.2829 | 0.297 | 0.457 | 34.0 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1 program 7 | sine 220 Hz, 0.5 | 592.7 to 2911.6 | 2.30 oct | 0.0851 to 0.3814 | 0.357 | 0.532 | 17.0 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1 program 0 | sine 110 Hz, 0.25 | 18.0 to 491.6 | 4.77 oct | 0.0000 to 0.0993 | 0.140 | 0.243 | 74.0 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1 program 4 | sine 110 Hz, 0.25 | 18.0 to 1408.1 | 6.29 oct | 0.0000 to 0.2206 | 0.175 | 0.423 | 49.5 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1 program 7 | sine 110 Hz, 0.25 | 18.0 to 2094.2 | 6.86 oct | 0.0000 to 0.2870 | 0.196 | 0.374 | 38.5 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1 program 0 | tone 330 Hz, peak 0.5 | 18.0 to 752.5 | 5.39 oct | 0.0000 to 0.1311 | 0.295 | 0.444 | 84.0 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1 program 4 | tone 330 Hz, peak 0.5 | 886.9 to 2573.3 | 1.54 oct | 0.1139 to 0.3490 | 0.437 | 0.586 | 6.0 | 3.5 |
| 48.0 kHz | vibrato | 1.00 | C1 program 7 | tone 330 Hz, peak 0.5 | 1565.7 to 3693.5 | 1.24 oct | 0.1987 to 0.4711 | 0.466 | 0.621 | 0.0 | 7.5 |
| 48.0 kHz | vibrato | 1.00 | C1-C3 program 0 | sine 220 Hz, 0.5 | 18.0 to 705.6 | 5.29 oct | 0.0000 to 0.1145 | 0.164 | 0.383 | 90.5 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1-C3 program 4 | sine 220 Hz, 0.5 | 246.0 to 1919.7 | 2.96 oct | 0.0367 to 0.2829 | 0.297 | 0.457 | 34.0 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1-C3 program 7 | sine 220 Hz, 0.5 | 592.7 to 2911.6 | 2.30 oct | 0.0851 to 0.3814 | 0.357 | 0.532 | 17.0 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1-C3 program 0 | sine 110 Hz, 0.25 | 18.0 to 491.6 | 4.77 oct | 0.0000 to 0.0993 | 0.140 | 0.243 | 74.0 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1-C3 program 4 | sine 110 Hz, 0.25 | 18.0 to 1408.1 | 6.29 oct | 0.0000 to 0.2206 | 0.175 | 0.423 | 49.5 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1-C3 program 7 | sine 110 Hz, 0.25 | 18.0 to 2094.2 | 6.86 oct | 0.0000 to 0.2870 | 0.196 | 0.374 | 38.5 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 18.0 to 752.5 | 5.39 oct | 0.0000 to 0.1311 | 0.295 | 0.444 | 84.0 | 0.5 |
| 48.0 kHz | vibrato | 1.00 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 886.9 to 2573.3 | 1.54 oct | 0.1139 to 0.3490 | 0.437 | 0.586 | 6.0 | 3.5 |
| 48.0 kHz | vibrato | 1.00 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1565.7 to 3693.5 | 1.24 oct | 0.1987 to 0.4711 | 0.466 | 0.621 | 0.0 | 7.5 |
| 96.0 kHz | glide | 0.00 | as written program 0 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | as written program 4 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | as written program 7 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | as written program 0 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | as written program 4 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | as written program 7 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.081 | 0.088 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | as written program 0 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | as written program 4 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | as written program 7 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1 program 0 | sine 220 Hz, 0.5 | 180.7 to 260.1 | 0.53 oct | 0.0348 to 0.0482 | 0.314 | 0.411 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1 program 4 | sine 220 Hz, 0.5 | 995.3 to 1205.0 | 0.28 oct | 0.1514 to 0.1775 | 0.557 | 0.645 | 0.0 | 10.5 |
| 96.0 kHz | glide | 0.00 | C1 program 7 | sine 220 Hz, 0.5 | 1749.1 to 1770.7 | 0.02 oct | 0.2418 to 0.2443 | 0.936 | 0.994 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1 program 0 | sine 110 Hz, 0.25 | 81.2 to 139.2 | 0.78 oct | 0.0160 to 0.0274 | 0.202 | 0.282 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1 program 4 | sine 110 Hz, 0.25 | 409.8 to 693.2 | 0.76 oct | 0.0716 to 0.1118 | 0.169 | 0.268 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1 program 7 | sine 110 Hz, 0.25 | 649.9 to 1114.7 | 0.78 oct | 0.1059 to 0.1664 | 0.145 | 0.243 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1 program 0 | tone 330 Hz, peak 0.5 | 278.0 to 383.5 | 0.46 oct | 0.0511 to 0.0676 | 0.344 | 0.436 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1 program 4 | tone 330 Hz, peak 0.5 | 1581.2 to 1718.9 | 0.12 oct | 0.2224 to 0.2384 | 0.798 | 0.901 | 0.0 | 1.0 |
| 96.0 kHz | glide | 0.00 | C1 program 7 | tone 330 Hz, peak 0.5 | 2397.4 to 3368.4 | 0.49 oct | 0.3139 to 0.4155 | 0.489 | 0.717 | 0.0 | 5.0 |
| 96.0 kHz | glide | 0.00 | C1-C3 program 0 | sine 220 Hz, 0.5 | 180.7 to 260.1 | 0.53 oct | 0.0348 to 0.0482 | 0.314 | 0.411 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1-C3 program 4 | sine 220 Hz, 0.5 | 995.3 to 1205.0 | 0.28 oct | 0.1514 to 0.1775 | 0.557 | 0.645 | 0.0 | 10.5 |
| 96.0 kHz | glide | 0.00 | C1-C3 program 7 | sine 220 Hz, 0.5 | 1749.1 to 1770.7 | 0.02 oct | 0.2418 to 0.2443 | 0.936 | 0.994 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1-C3 program 0 | sine 110 Hz, 0.25 | 81.2 to 139.2 | 0.78 oct | 0.0160 to 0.0274 | 0.202 | 0.282 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1-C3 program 4 | sine 110 Hz, 0.25 | 409.8 to 693.2 | 0.76 oct | 0.0716 to 0.1118 | 0.169 | 0.268 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1-C3 program 7 | sine 110 Hz, 0.25 | 649.9 to 1114.7 | 0.78 oct | 0.1059 to 0.1664 | 0.145 | 0.243 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 278.0 to 383.5 | 0.46 oct | 0.0511 to 0.0676 | 0.344 | 0.436 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.00 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1581.2 to 1718.9 | 0.12 oct | 0.2224 to 0.2384 | 0.798 | 0.901 | 0.0 | 1.0 |
| 96.0 kHz | glide | 0.00 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 2397.4 to 3368.4 | 0.49 oct | 0.3139 to 0.4155 | 0.489 | 0.717 | 0.0 | 5.0 |
| 96.0 kHz | glide | 0.35 | as written program 0 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | as written program 4 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | as written program 7 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | as written program 0 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | as written program 4 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | as written program 7 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.286 | 0.324 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | as written program 0 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | as written program 4 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | as written program 7 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1 program 0 | sine 220 Hz, 0.5 | 57.7 to 417.7 | 2.86 oct | 0.0000 to 0.0873 | 0.122 | 0.222 | 5.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1 program 4 | sine 220 Hz, 0.5 | 627.2 to 1576.7 | 1.33 oct | 0.0899 to 0.2340 | 0.283 | 0.459 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1 program 7 | sine 220 Hz, 0.5 | 1196.7 to 2332.0 | 0.96 oct | 0.1655 to 0.3173 | 0.340 | 0.601 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1 program 0 | sine 110 Hz, 0.25 | 28.3 to 292.6 | 3.37 oct | 0.0000 to 0.0661 | 0.068 | 0.105 | 24.5 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1 program 4 | sine 110 Hz, 0.25 | 137.6 to 1023.1 | 2.89 oct | 0.0138 to 0.1670 | 0.153 | 0.378 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1 program 7 | sine 110 Hz, 0.25 | 332.1 to 1465.9 | 2.14 oct | 0.0485 to 0.2198 | 0.164 | 0.362 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1 program 0 | tone 330 Hz, peak 0.5 | 143.2 to 567.0 | 1.99 oct | 0.0133 to 0.1099 | 0.197 | 0.379 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1 program 4 | tone 330 Hz, peak 0.5 | 1159.1 to 2150.4 | 0.89 oct | 0.1590 to 0.2996 | 0.382 | 0.563 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1 program 7 | tone 330 Hz, peak 0.5 | 2049.0 to 3280.1 | 0.68 oct | 0.2648 to 0.4181 | 0.488 | 0.681 | 0.0 | 5.0 |
| 96.0 kHz | glide | 0.35 | C1-C3 program 0 | sine 220 Hz, 0.5 | 57.7 to 417.7 | 2.86 oct | 0.0000 to 0.0873 | 0.122 | 0.222 | 5.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1-C3 program 4 | sine 220 Hz, 0.5 | 627.2 to 1576.7 | 1.33 oct | 0.0899 to 0.2340 | 0.283 | 0.459 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1-C3 program 7 | sine 220 Hz, 0.5 | 1196.7 to 2332.0 | 0.96 oct | 0.1655 to 0.3173 | 0.340 | 0.601 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1-C3 program 0 | sine 110 Hz, 0.25 | 28.3 to 292.6 | 3.37 oct | 0.0000 to 0.0661 | 0.068 | 0.105 | 24.5 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1-C3 program 4 | sine 110 Hz, 0.25 | 137.6 to 1023.1 | 2.89 oct | 0.0138 to 0.1670 | 0.153 | 0.378 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1-C3 program 7 | sine 110 Hz, 0.25 | 332.1 to 1465.9 | 2.14 oct | 0.0485 to 0.2198 | 0.164 | 0.362 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 143.2 to 567.0 | 1.99 oct | 0.0133 to 0.1099 | 0.197 | 0.379 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1159.1 to 2150.4 | 0.89 oct | 0.1590 to 0.2996 | 0.382 | 0.563 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.35 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 2049.0 to 3280.1 | 0.68 oct | 0.2648 to 0.4181 | 0.488 | 0.681 | 0.0 | 5.0 |
| 96.0 kHz | glide | 0.65 | as written program 0 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | as written program 4 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | as written program 7 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | as written program 0 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | as written program 4 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | as written program 7 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.400 | 0.431 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | as written program 0 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | as written program 4 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | as written program 7 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1 program 0 | sine 220 Hz, 0.5 | 23.4 to 552.0 | 4.56 oct | 0.0000 to 0.1028 | 0.096 | 0.151 | 55.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1 program 4 | sine 220 Hz, 0.5 | 433.1 to 1832.5 | 2.08 oct | 0.0684 to 0.2571 | 0.281 | 0.535 | 1.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1 program 7 | sine 220 Hz, 0.5 | 888.1 to 2667.5 | 1.59 oct | 0.1343 to 0.3478 | 0.344 | 0.494 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1 program 0 | sine 110 Hz, 0.25 | 18.6 to 478.9 | 4.68 oct | 0.0000 to 0.0942 | 0.044 | 0.072 | 49.5 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1 program 4 | sine 110 Hz, 0.25 | 23.1 to 1277.9 | 5.79 oct | 0.0000 to 0.1916 | 0.135 | 0.275 | 21.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1 program 7 | sine 110 Hz, 0.25 | 94.0 to 1773.8 | 4.24 oct | 0.0163 to 0.2509 | 0.185 | 0.497 | 9.5 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1 program 0 | tone 330 Hz, peak 0.5 | 44.9 to 670.8 | 3.90 oct | 0.0006 to 0.1194 | 0.149 | 0.206 | 47.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1 program 4 | tone 330 Hz, peak 0.5 | 937.3 to 2397.5 | 1.35 oct | 0.1363 to 0.3207 | 0.432 | 0.593 | 0.0 | 2.0 |
| 96.0 kHz | glide | 0.65 | C1 program 7 | tone 330 Hz, peak 0.5 | 1721.8 to 3596.3 | 1.06 oct | 0.2321 to 0.4444 | 0.477 | 0.742 | 0.0 | 6.5 |
| 96.0 kHz | glide | 0.65 | C1-C3 program 0 | sine 220 Hz, 0.5 | 23.4 to 552.0 | 4.56 oct | 0.0000 to 0.1028 | 0.096 | 0.151 | 55.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1-C3 program 4 | sine 220 Hz, 0.5 | 433.1 to 1832.5 | 2.08 oct | 0.0684 to 0.2571 | 0.281 | 0.535 | 1.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1-C3 program 7 | sine 220 Hz, 0.5 | 888.1 to 2667.5 | 1.59 oct | 0.1343 to 0.3478 | 0.344 | 0.494 | 0.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1-C3 program 0 | sine 110 Hz, 0.25 | 18.6 to 478.9 | 4.68 oct | 0.0000 to 0.0942 | 0.044 | 0.072 | 49.5 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1-C3 program 4 | sine 110 Hz, 0.25 | 23.1 to 1277.9 | 5.79 oct | 0.0000 to 0.1916 | 0.135 | 0.275 | 21.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1-C3 program 7 | sine 110 Hz, 0.25 | 94.0 to 1773.8 | 4.24 oct | 0.0163 to 0.2509 | 0.185 | 0.497 | 9.5 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 44.9 to 670.8 | 3.90 oct | 0.0006 to 0.1194 | 0.149 | 0.206 | 47.0 | 0.5 |
| 96.0 kHz | glide | 0.65 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 937.3 to 2397.5 | 1.35 oct | 0.1363 to 0.3207 | 0.432 | 0.593 | 0.0 | 2.0 |
| 96.0 kHz | glide | 0.65 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1721.8 to 3596.3 | 1.06 oct | 0.2321 to 0.4444 | 0.477 | 0.742 | 0.0 | 6.5 |
| 96.0 kHz | glide | 1.00 | as written program 0 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 1.00 | as written program 4 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.103 | 0.107 | 0.0 | 0.5 |
| 96.0 kHz | glide | 1.00 | as written program 7 | sine 220 Hz, 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 1.00 | as written program 0 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 1.00 | as written program 4 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.013 | 0.015 | 0.0 | 0.5 |
| 96.0 kHz | glide | 1.00 | as written program 7 | sine 110 Hz, 0.25 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.382 | 0.405 | 0.0 | 0.5 |
| 96.0 kHz | glide | 1.00 | as written program 0 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 1.00 | as written program 4 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 1.00 | as written program 7 | tone 330 Hz, peak 0.5 | 754.3 to 754.3 | 0.00 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1 program 0 | sine 220 Hz, 0.5 | 18.2 to 713.9 | 5.29 oct | 0.0000 to 0.1236 | 0.073 | 0.121 | 91.5 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1 program 4 | sine 220 Hz, 0.5 | 177.0 to 2137.5 | 3.59 oct | 0.0325 to 0.2902 | 0.257 | 0.521 | 31.5 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1 program 7 | sine 220 Hz, 0.5 | 520.0 to 3017.7 | 2.54 oct | 0.0863 to 0.3816 | 0.348 | 0.551 | 13.0 | 2.0 |
| 96.0 kHz | glide | 1.00 | C1 program 0 | sine 110 Hz, 0.25 | 18.0 to 520.9 | 4.85 oct | 0.0000 to 0.0944 | 0.051 | 0.089 | 70.5 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1 program 4 | sine 110 Hz, 0.25 | 18.5 to 1618.2 | 6.45 oct | 0.0000 to 0.2306 | 0.084 | 0.132 | 44.0 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1 program 7 | sine 110 Hz, 0.25 | 18.4 to 2106.6 | 6.84 oct | 0.0000 to 0.2835 | 0.162 | 0.489 | 36.5 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1 program 0 | tone 330 Hz, peak 0.5 | 19.6 to 827.7 | 5.40 oct | 0.0000 to 0.1354 | 0.149 | 0.208 | 91.5 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1 program 4 | tone 330 Hz, peak 0.5 | 696.7 to 2674.5 | 1.94 oct | 0.1088 to 0.3482 | 0.403 | 0.549 | 10.5 | 4.0 |
| 96.0 kHz | glide | 1.00 | C1 program 7 | tone 330 Hz, peak 0.5 | 1437.6 to 4017.5 | 1.48 oct | 0.2034 to 0.4834 | 0.472 | 0.689 | 0.0 | 4.5 |
| 96.0 kHz | glide | 1.00 | C1-C3 program 0 | sine 220 Hz, 0.5 | 18.2 to 713.9 | 5.29 oct | 0.0000 to 0.1236 | 0.073 | 0.121 | 91.5 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1-C3 program 4 | sine 220 Hz, 0.5 | 177.0 to 2137.5 | 3.59 oct | 0.0325 to 0.2902 | 0.257 | 0.521 | 31.5 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1-C3 program 7 | sine 220 Hz, 0.5 | 520.0 to 3017.7 | 2.54 oct | 0.0863 to 0.3816 | 0.348 | 0.551 | 13.0 | 2.0 |
| 96.0 kHz | glide | 1.00 | C1-C3 program 0 | sine 110 Hz, 0.25 | 18.0 to 520.9 | 4.85 oct | 0.0000 to 0.0944 | 0.051 | 0.089 | 70.5 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1-C3 program 4 | sine 110 Hz, 0.25 | 18.5 to 1618.2 | 6.45 oct | 0.0000 to 0.2306 | 0.084 | 0.132 | 44.0 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1-C3 program 7 | sine 110 Hz, 0.25 | 18.4 to 2106.6 | 6.84 oct | 0.0000 to 0.2835 | 0.162 | 0.489 | 36.5 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 19.6 to 827.7 | 5.40 oct | 0.0000 to 0.1354 | 0.149 | 0.208 | 91.5 | 0.5 |
| 96.0 kHz | glide | 1.00 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 696.7 to 2674.5 | 1.94 oct | 0.1088 to 0.3482 | 0.403 | 0.549 | 10.5 | 4.0 |
| 96.0 kHz | glide | 1.00 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1437.6 to 4017.5 | 1.48 oct | 0.2034 to 0.4834 | 0.472 | 0.689 | 0.0 | 4.5 |
| 96.0 kHz | vibrato | 0.00 | as written program 0 | sine 220 Hz, 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.00 | as written program 4 | sine 220 Hz, 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.008 | 0.098 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.00 | as written program 7 | sine 220 Hz, 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.00 | as written program 0 | sine 110 Hz, 0.25 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.00 | as written program 4 | sine 110 Hz, 0.25 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.079 | 0.534 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.00 | as written program 7 | sine 110 Hz, 0.25 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.202 | 0.713 | 0.0 | 1.0 |
| 96.0 kHz | vibrato | 0.00 | as written program 0 | tone 330 Hz, peak 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.00 | as written program 4 | tone 330 Hz, peak 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.00 | as written program 7 | tone 330 Hz, peak 0.5 | 550.5 to 968.8 | 0.82 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.00 | C1 program 0 | sine 220 Hz, 0.5 | 203.1 to 236.9 | 0.22 oct | 0.0129 to 0.0713 | 0.700 | 0.960 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.00 | C1 program 4 | sine 220 Hz, 0.5 | 1059.8 to 1136.6 | 0.10 oct | 0.1339 to 0.1955 | 0.869 | 0.960 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.00 | C1 program 7 | sine 220 Hz, 0.5 | 1687.6 to 1844.2 | 0.13 oct | 0.2095 to 0.2749 | 0.790 | 0.952 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.00 | C1 program 0 | sine 110 Hz, 0.25 | 94.4 to 152.9 | 0.70 oct | 0.0000 to 0.0520 | 0.512 | 0.715 | 0.0 | 3.0 |
| 96.0 kHz | vibrato | 0.00 | C1 program 4 | sine 110 Hz, 0.25 | 492.6 to 613.8 | 0.32 oct | 0.0591 to 0.1214 | 0.695 | 0.978 | 0.0 | 2.0 |
| 96.0 kHz | vibrato | 0.00 | C1 program 7 | sine 110 Hz, 0.25 | 840.0 to 920.7 | 0.13 oct | 0.1066 to 0.1667 | 0.872 | 0.985 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.00 | C1 program 0 | tone 330 Hz, peak 0.5 | 315.0 to 345.8 | 0.13 oct | 0.0301 to 0.0885 | 0.803 | 0.966 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.00 | C1 program 4 | tone 330 Hz, peak 0.5 | 1589.6 to 1717.9 | 0.11 oct | 0.1982 to 0.2591 | 0.819 | 0.954 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.00 | C1 program 7 | tone 330 Hz, peak 0.5 | 2163.3 to 2762.3 | 0.35 oct | 0.2992 to 0.3294 | 0.259 | 0.616 | 0.0 | 3.5 |
| 96.0 kHz | vibrato | 0.00 | C1-C3 program 0 | sine 220 Hz, 0.5 | 203.1 to 236.9 | 0.22 oct | 0.0129 to 0.0713 | 0.700 | 0.960 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.00 | C1-C3 program 4 | sine 220 Hz, 0.5 | 1059.8 to 1136.6 | 0.10 oct | 0.1339 to 0.1955 | 0.869 | 0.960 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.00 | C1-C3 program 7 | sine 220 Hz, 0.5 | 1687.6 to 1844.2 | 0.13 oct | 0.2095 to 0.2749 | 0.790 | 0.952 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.00 | C1-C3 program 0 | sine 110 Hz, 0.25 | 94.4 to 152.9 | 0.70 oct | 0.0000 to 0.0520 | 0.512 | 0.715 | 0.0 | 3.0 |
| 96.0 kHz | vibrato | 0.00 | C1-C3 program 4 | sine 110 Hz, 0.25 | 492.6 to 613.8 | 0.32 oct | 0.0591 to 0.1214 | 0.695 | 0.978 | 0.0 | 2.0 |
| 96.0 kHz | vibrato | 0.00 | C1-C3 program 7 | sine 110 Hz, 0.25 | 840.0 to 920.7 | 0.13 oct | 0.1066 to 0.1667 | 0.872 | 0.985 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.00 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 315.0 to 345.8 | 0.13 oct | 0.0301 to 0.0885 | 0.803 | 0.966 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.00 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1589.6 to 1717.9 | 0.11 oct | 0.1982 to 0.2591 | 0.819 | 0.954 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.00 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 2163.3 to 2762.3 | 0.35 oct | 0.2992 to 0.3294 | 0.259 | 0.616 | 0.0 | 3.5 |
| 96.0 kHz | vibrato | 0.35 | as written program 0 | sine 220 Hz, 0.5 | 551.3 to 967.9 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | as written program 4 | sine 220 Hz, 0.5 | 551.3 to 967.9 | 0.81 oct | 0.1200 to 0.1200 | 0.048 | 0.088 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | as written program 7 | sine 220 Hz, 0.5 | 551.3 to 967.9 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | as written program 0 | sine 110 Hz, 0.25 | 551.3 to 967.9 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | as written program 4 | sine 110 Hz, 0.25 | 551.3 to 967.9 | 0.81 oct | 0.1200 to 0.1200 | 0.100 | 0.178 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | as written program 7 | sine 110 Hz, 0.25 | 551.3 to 967.9 | 0.81 oct | 0.1200 to 0.1200 | 0.290 | 0.447 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | as written program 0 | tone 330 Hz, peak 0.5 | 551.3 to 967.9 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | as written program 4 | tone 330 Hz, peak 0.5 | 551.3 to 967.9 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | as written program 7 | tone 330 Hz, peak 0.5 | 551.3 to 967.9 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | C1 program 0 | sine 220 Hz, 0.5 | 82.3 to 399.7 | 2.28 oct | 0.0000 to 0.0872 | 0.233 | 0.460 | 7.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | C1 program 4 | sine 220 Hz, 0.5 | 892.5 to 1318.1 | 0.56 oct | 0.1171 to 0.2145 | 0.529 | 0.654 | 0.0 | 10.5 |
| 96.0 kHz | vibrato | 0.35 | C1 program 7 | sine 220 Hz, 0.5 | 1182.1 to 2238.1 | 0.92 oct | 0.1652 to 0.3013 | 0.391 | 0.596 | 0.0 | 2.0 |
| 96.0 kHz | vibrato | 0.35 | C1 program 0 | sine 110 Hz, 0.25 | 34.6 to 200.6 | 2.53 oct | 0.0000 to 0.0524 | 0.158 | 0.203 | 19.5 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | C1 program 4 | sine 110 Hz, 0.25 | 260.4 to 873.7 | 1.75 oct | 0.0292 to 0.1556 | 0.267 | 0.385 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | C1 program 7 | sine 110 Hz, 0.25 | 377.3 to 1410.4 | 1.90 oct | 0.0643 to 0.2105 | 0.138 | 0.251 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | C1 program 0 | tone 330 Hz, peak 0.5 | 179.5 to 510.8 | 1.51 oct | 0.0156 to 0.1058 | 0.318 | 0.477 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | C1 program 4 | tone 330 Hz, peak 0.5 | 1484.1 to 1806.9 | 0.28 oct | 0.1918 to 0.2694 | 0.679 | 0.791 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.35 | C1 program 7 | tone 330 Hz, peak 0.5 | 1998.6 to 3119.5 | 0.64 oct | 0.2606 to 0.3836 | 0.389 | 0.578 | 0.0 | 4.5 |
| 96.0 kHz | vibrato | 0.35 | C1-C3 program 0 | sine 220 Hz, 0.5 | 82.3 to 399.7 | 2.28 oct | 0.0000 to 0.0872 | 0.233 | 0.460 | 7.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | C1-C3 program 4 | sine 220 Hz, 0.5 | 892.5 to 1318.1 | 0.56 oct | 0.1171 to 0.2145 | 0.529 | 0.654 | 0.0 | 10.5 |
| 96.0 kHz | vibrato | 0.35 | C1-C3 program 7 | sine 220 Hz, 0.5 | 1182.1 to 2238.1 | 0.92 oct | 0.1652 to 0.3013 | 0.391 | 0.596 | 0.0 | 2.0 |
| 96.0 kHz | vibrato | 0.35 | C1-C3 program 0 | sine 110 Hz, 0.25 | 34.6 to 200.6 | 2.53 oct | 0.0000 to 0.0524 | 0.158 | 0.203 | 19.5 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | C1-C3 program 4 | sine 110 Hz, 0.25 | 260.4 to 873.7 | 1.75 oct | 0.0292 to 0.1556 | 0.267 | 0.385 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | C1-C3 program 7 | sine 110 Hz, 0.25 | 377.3 to 1410.4 | 1.90 oct | 0.0643 to 0.2105 | 0.138 | 0.251 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 179.5 to 510.8 | 1.51 oct | 0.0156 to 0.1058 | 0.318 | 0.477 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.35 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1484.1 to 1806.9 | 0.28 oct | 0.1918 to 0.2694 | 0.679 | 0.791 | 0.0 | 0.0 |
| 96.0 kHz | vibrato | 0.35 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1998.6 to 3119.5 | 0.64 oct | 0.2606 to 0.3836 | 0.389 | 0.578 | 0.0 | 4.5 |
| 96.0 kHz | vibrato | 0.65 | as written program 0 | sine 220 Hz, 0.5 | 552.0 to 967.1 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | as written program 4 | sine 220 Hz, 0.5 | 552.0 to 967.1 | 0.81 oct | 0.1200 to 0.1200 | 0.093 | 0.127 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | as written program 7 | sine 220 Hz, 0.5 | 552.0 to 967.1 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | as written program 0 | sine 110 Hz, 0.25 | 552.0 to 967.1 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | as written program 4 | sine 110 Hz, 0.25 | 552.0 to 967.1 | 0.81 oct | 0.1200 to 0.1200 | 0.136 | 0.197 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | as written program 7 | sine 110 Hz, 0.25 | 552.0 to 967.1 | 0.81 oct | 0.1200 to 0.1200 | 0.340 | 0.439 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | as written program 0 | tone 330 Hz, peak 0.5 | 552.0 to 967.1 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | as written program 4 | tone 330 Hz, peak 0.5 | 552.0 to 967.1 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | as written program 7 | tone 330 Hz, peak 0.5 | 552.0 to 967.1 | 0.81 oct | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1 program 0 | sine 220 Hz, 0.5 | 34.8 to 472.3 | 3.76 oct | 0.0000 to 0.0938 | 0.232 | 0.397 | 54.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1 program 4 | sine 220 Hz, 0.5 | 704.9 to 1515.9 | 1.10 oct | 0.0918 to 0.2360 | 0.436 | 0.587 | 0.0 | 10.0 |
| 96.0 kHz | vibrato | 0.65 | C1 program 7 | sine 220 Hz, 0.5 | 886.2 to 2616.9 | 1.56 oct | 0.1328 to 0.3459 | 0.311 | 0.528 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1 program 0 | sine 110 Hz, 0.25 | 18.0 to 304.3 | 4.08 oct | 0.0000 to 0.0805 | 0.146 | 0.323 | 53.5 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1 program 4 | sine 110 Hz, 0.25 | 124.3 to 1015.0 | 3.03 oct | 0.0071 to 0.1764 | 0.266 | 0.469 | 13.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1 program 7 | sine 110 Hz, 0.25 | 78.2 to 1702.8 | 4.45 oct | 0.0189 to 0.2455 | 0.145 | 0.372 | 22.5 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1 program 0 | tone 330 Hz, peak 0.5 | 96.9 to 615.3 | 2.67 oct | 0.0039 to 0.1162 | 0.318 | 0.478 | 39.5 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1 program 4 | tone 330 Hz, peak 0.5 | 1168.5 to 2148.1 | 0.88 oct | 0.1576 to 0.3113 | 0.475 | 0.592 | 0.0 | 7.0 |
| 96.0 kHz | vibrato | 0.65 | C1 program 7 | tone 330 Hz, peak 0.5 | 1777.2 to 3434.2 | 0.95 oct | 0.2313 to 0.4289 | 0.429 | 0.633 | 0.0 | 1.5 |
| 96.0 kHz | vibrato | 0.65 | C1-C3 program 0 | sine 220 Hz, 0.5 | 34.8 to 472.3 | 3.76 oct | 0.0000 to 0.0938 | 0.232 | 0.397 | 54.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1-C3 program 4 | sine 220 Hz, 0.5 | 704.9 to 1515.9 | 1.10 oct | 0.0918 to 0.2360 | 0.436 | 0.587 | 0.0 | 10.0 |
| 96.0 kHz | vibrato | 0.65 | C1-C3 program 7 | sine 220 Hz, 0.5 | 886.2 to 2616.9 | 1.56 oct | 0.1328 to 0.3459 | 0.311 | 0.528 | 0.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1-C3 program 0 | sine 110 Hz, 0.25 | 18.0 to 304.3 | 4.08 oct | 0.0000 to 0.0805 | 0.146 | 0.323 | 53.5 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1-C3 program 4 | sine 110 Hz, 0.25 | 124.3 to 1015.0 | 3.03 oct | 0.0071 to 0.1764 | 0.266 | 0.469 | 13.0 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1-C3 program 7 | sine 110 Hz, 0.25 | 78.2 to 1702.8 | 4.45 oct | 0.0189 to 0.2455 | 0.145 | 0.372 | 22.5 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 96.9 to 615.3 | 2.67 oct | 0.0039 to 0.1162 | 0.318 | 0.478 | 39.5 | 0.5 |
| 96.0 kHz | vibrato | 0.65 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 1168.5 to 2148.1 | 0.88 oct | 0.1576 to 0.3113 | 0.475 | 0.592 | 0.0 | 7.0 |
| 96.0 kHz | vibrato | 0.65 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1777.2 to 3434.2 | 0.95 oct | 0.2313 to 0.4289 | 0.429 | 0.633 | 0.0 | 1.5 |
| 96.0 kHz | vibrato | 1.00 | as written program 0 | sine 220 Hz, 0.5 | 18.0 to 699.5 | 5.28 oct | 0.0000 to 0.1118 | 0.156 | 0.410 | 97.0 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | as written program 4 | sine 220 Hz, 0.5 | 301.4 to 1962.5 | 2.70 oct | 0.0342 to 0.2804 | 0.321 | 0.537 | 35.5 | 1.0 |
| 96.0 kHz | vibrato | 1.00 | as written program 7 | sine 220 Hz, 0.5 | 654.2 to 2974.9 | 2.19 oct | 0.0902 to 0.3873 | 0.369 | 0.543 | 17.0 | 1.0 |
| 96.0 kHz | vibrato | 1.00 | as written program 0 | sine 110 Hz, 0.25 | 18.0 to 476.0 | 4.73 oct | 0.0000 to 0.1013 | 0.145 | 0.259 | 81.5 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | as written program 4 | sine 110 Hz, 0.25 | 18.0 to 1400.7 | 6.28 oct | 0.0000 to 0.2203 | 0.178 | 0.427 | 50.0 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | as written program 7 | sine 110 Hz, 0.25 | 18.0 to 2110.4 | 6.87 oct | 0.0000 to 0.2880 | 0.195 | 0.374 | 38.0 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | as written program 0 | tone 330 Hz, peak 0.5 | 19.4 to 762.1 | 5.29 oct | 0.0000 to 0.1341 | 0.284 | 0.426 | 82.5 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | as written program 4 | tone 330 Hz, peak 0.5 | 865.4 to 2558.5 | 1.56 oct | 0.1126 to 0.3460 | 0.438 | 0.650 | 7.0 | 4.5 |
| 96.0 kHz | vibrato | 1.00 | as written program 7 | tone 330 Hz, peak 0.5 | 1537.5 to 3767.0 | 1.29 oct | 0.1952 to 0.4737 | 0.435 | 0.614 | 0.0 | 5.5 |
| 96.0 kHz | vibrato | 1.00 | C1 program 0 | sine 220 Hz, 0.5 | 18.0 to 699.5 | 5.28 oct | 0.0000 to 0.1118 | 0.156 | 0.410 | 97.0 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | C1 program 4 | sine 220 Hz, 0.5 | 378.9 to 1919.7 | 2.34 oct | 0.0514 to 0.2832 | 0.353 | 0.532 | 27.0 | 1.0 |
| 96.0 kHz | vibrato | 1.00 | C1 program 7 | sine 220 Hz, 0.5 | 643.7 to 2874.8 | 2.16 oct | 0.0904 to 0.3824 | 0.370 | 0.542 | 18.5 | 1.0 |
| 96.0 kHz | vibrato | 1.00 | C1 program 0 | sine 110 Hz, 0.25 | 18.0 to 476.0 | 4.73 oct | 0.0000 to 0.1013 | 0.145 | 0.259 | 81.5 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | C1 program 4 | sine 110 Hz, 0.25 | 18.0 to 1405.5 | 6.29 oct | 0.0000 to 0.2197 | 0.179 | 0.430 | 51.0 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | C1 program 7 | sine 110 Hz, 0.25 | 18.0 to 2105.9 | 6.87 oct | 0.0000 to 0.2874 | 0.195 | 0.373 | 38.5 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | C1 program 0 | tone 330 Hz, peak 0.5 | 23.4 to 758.2 | 5.02 oct | 0.0000 to 0.1303 | 0.312 | 0.480 | 78.0 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | C1 program 4 | tone 330 Hz, peak 0.5 | 835.5 to 2416.2 | 1.53 oct | 0.1120 to 0.3369 | 0.470 | 0.639 | 5.0 | 7.5 |
| 96.0 kHz | vibrato | 1.00 | C1 program 7 | tone 330 Hz, peak 0.5 | 1574.2 to 3713.8 | 1.24 oct | 0.1986 to 0.4702 | 0.466 | 0.621 | 0.0 | 6.0 |
| 96.0 kHz | vibrato | 1.00 | C1-C3 program 0 | sine 220 Hz, 0.5 | 18.0 to 699.5 | 5.28 oct | 0.0000 to 0.1118 | 0.156 | 0.410 | 97.0 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | C1-C3 program 4 | sine 220 Hz, 0.5 | 378.9 to 1919.7 | 2.34 oct | 0.0514 to 0.2832 | 0.353 | 0.532 | 27.0 | 1.0 |
| 96.0 kHz | vibrato | 1.00 | C1-C3 program 7 | sine 220 Hz, 0.5 | 643.7 to 2874.8 | 2.16 oct | 0.0904 to 0.3824 | 0.370 | 0.542 | 18.5 | 1.0 |
| 96.0 kHz | vibrato | 1.00 | C1-C3 program 0 | sine 110 Hz, 0.25 | 18.0 to 476.0 | 4.73 oct | 0.0000 to 0.1013 | 0.145 | 0.259 | 81.5 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | C1-C3 program 4 | sine 110 Hz, 0.25 | 18.0 to 1405.5 | 6.29 oct | 0.0000 to 0.2197 | 0.179 | 0.430 | 51.0 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | C1-C3 program 7 | sine 110 Hz, 0.25 | 18.0 to 2105.9 | 6.87 oct | 0.0000 to 0.2874 | 0.195 | 0.373 | 38.5 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | C1-C3 program 0 | tone 330 Hz, peak 0.5 | 23.4 to 758.2 | 5.02 oct | 0.0000 to 0.1303 | 0.312 | 0.480 | 78.0 | 0.5 |
| 96.0 kHz | vibrato | 1.00 | C1-C3 program 4 | tone 330 Hz, peak 0.5 | 835.5 to 2416.2 | 1.53 oct | 0.1120 to 0.3369 | 0.470 | 0.639 | 5.0 | 7.5 |
| 96.0 kHz | vibrato | 1.00 | C1-C3 program 7 | tone 330 Hz, peak 0.5 | 1574.2 to 3713.8 | 1.24 oct | 0.1986 to 0.4702 | 0.466 | 0.621 | 0.0 | 6.0 |

The oscillator's program (0, 4, 7): the loop's measures identical across the three in 0 of 216 settings (rows collapsed there; each program shown elsewhere).

## KQ-10: Korupt's own aliasing, reported for KD4 (no threshold; not RP-21)

N = 65536. Kaiser window, beta 18: highest sidelobe -143.1 dB, main lobe half-width 6.1 bins; bins within 9 of a harmonic are excluded.
8x: the voice computed at 8x the rate, an FFT brick wall at 19.5 kHz over 4N samples (at the base rate), decimated, the middle N analysed.
Figures: energy in 20 Hz to 19.5 kHz that is not harmonic, relative to the voice's, dB. Lower is cleaner.

### (a) Spectral aliasing with the fundamental held fixed

| rate | voice | version | fundamental | native | 8x, band-limited | analyser floor, native / 8x | naive square, native (positive control) / at 8x through the same path |
|---|---|---|---|---|---|---|---|
| 44.1 kHz | square (a sine at 220.04 Hz in, coherent) | as written | 220.04 Hz | -26.9 dB | -44.5 dB | -151.9 / -161.0 dB | -24.7 / -43.3 dB |
| 44.1 kHz | square (a sine at 220.04 Hz in, coherent) | C1-C3 | 220.04 Hz | -26.9 dB | -44.5 dB | -151.9 / -161.0 dB | -24.7 / -43.3 dB |
| 44.1 kHz | oscillator (glide, VCO still) | as written | 754.26 Hz (8x: 754.25) | -21.4 dB | -39.1 dB | -147.0 dB (windowed, native) | -19.3 / -37.8 dB |
| 44.1 kHz | subharmonic (glide, VCO still) | as written | 110.00 Hz (8x: 110.00) | -29.9 dB | -47.5 dB | -147.0 dB (windowed, native) | -27.7 / -46.6 dB |
| 48.0 kHz | square (a sine at 220.46 Hz in, coherent) | as written | 220.46 Hz | -27.5 dB | -45.2 dB | -152.2 / -161.3 dB | -25.5 / -44.1 dB |
| 48.0 kHz | square (a sine at 220.46 Hz in, coherent) | C1-C3 | 220.46 Hz | -27.5 dB | -45.2 dB | -152.2 / -161.3 dB | -25.5 / -44.1 dB |
| 48.0 kHz | oscillator (glide, VCO still) | as written | 754.25 Hz (8x: 754.26) | -22.0 dB | -39.8 dB | -147.0 dB (windowed, native) | -20.2 / -38.8 dB |
| 48.0 kHz | subharmonic (glide, VCO still) | as written | 110.00 Hz (8x: 110.00) | -30.5 dB | -48.3 dB | -147.1 dB (windowed, native) | -28.6 / -47.2 dB |
| 96.0 kHz | square (a sine at 221.19 Hz in, coherent) | as written | 221.19 Hz | -33.2 dB | -51.2 dB | -155.3 / -164.2 dB | -31.9 / -50.1 dB |
| 96.0 kHz | square (a sine at 221.19 Hz in, coherent) | C1-C3 | 221.19 Hz | -33.2 dB | -51.2 dB | -155.3 / -164.2 dB | -31.9 / -50.1 dB |
| 96.0 kHz | oscillator (glide, VCO still) | as written | 754.25 Hz (8x: 754.25) | -27.8 dB | -45.8 dB | -147.5 dB (windowed, native) | -26.6 / -44.7 dB |
| 96.0 kHz | subharmonic (glide, VCO still) | as written | 110.00 Hz (8x: 110.00) | -36.5 dB | -54.5 dB | -147.7 dB (windowed, native) | -35.1 / -53.3 dB |

### (b) The loop's own rate dependence (glide, 220 Hz at 0.5; the VCO sampled every 1 ms over 3 s after 1 s)

Control: native against native with the input one sample later. Only differences beyond that spread are rate dependence.

| rate | version | run | VCO median | VCO 5th to 95th percentile | span | mean lock | octave jumps/s |
|---|---|---|---|---|---|---|---|
| 44.1 kHz | C1 | native | 223.7 Hz | 79.8 to 380.1 Hz | 2.25 oct | 0.116 | 5.0 |
| 44.1 kHz | C1 | native, input 1 sample later (control) | 225.6 Hz | 89.0 to 380.9 Hz | 2.10 oct | 0.122 | 3.7 |
| 44.1 kHz | C1 | 8x | 220.0 Hz | 202.4 to 237.8 Hz | 0.23 oct | 0.905 | 0.0 |
| 44.1 kHz | C1-C3 | native | 223.7 Hz | 79.8 to 380.1 Hz | 2.25 oct | 0.116 | 5.0 |
| 44.1 kHz | C1-C3 | native, input 1 sample later (control) | 225.6 Hz | 89.0 to 380.9 Hz | 2.10 oct | 0.122 | 3.7 |
| 44.1 kHz | C1-C3 | 8x | 220.0 Hz | 202.4 to 237.8 Hz | 0.23 oct | 0.905 | 0.0 |
| 48.0 kHz | C1 | native | 218.7 Hz | 83.2 to 356.8 Hz | 2.10 oct | 0.130 | 5.3 |
| 48.0 kHz | C1 | native, input 1 sample later (control) | 224.2 Hz | 84.3 to 376.7 Hz | 2.16 oct | 0.113 | 5.0 |
| 48.0 kHz | C1 | 8x | 219.7 Hz | 194.9 to 245.4 Hz | 0.33 oct | 0.577 | 0.0 |
| 48.0 kHz | C1-C3 | native | 218.7 Hz | 83.2 to 356.8 Hz | 2.10 oct | 0.130 | 5.3 |
| 48.0 kHz | C1-C3 | native, input 1 sample later (control) | 224.2 Hz | 84.3 to 376.7 Hz | 2.16 oct | 0.113 | 5.0 |
| 48.0 kHz | C1-C3 | 8x | 219.7 Hz | 194.9 to 245.4 Hz | 0.33 oct | 0.577 | 0.0 |
| 96.0 kHz | C1 | native | 218.4 Hz | 79.0 to 367.1 Hz | 2.22 oct | 0.119 | 6.0 |
| 96.0 kHz | C1 | native, input 1 sample later (control) | 221.6 Hz | 77.4 to 378.0 Hz | 2.29 oct | 0.114 | 7.0 |
| 96.0 kHz | C1 | 8x | 217.5 Hz | 133.9 to 309.8 Hz | 1.21 oct | 0.117 | 2.7 |
| 96.0 kHz | C1-C3 | native | 218.4 Hz | 79.0 to 367.1 Hz | 2.22 oct | 0.119 | 6.0 |
| 96.0 kHz | C1-C3 | native, input 1 sample later (control) | 221.6 Hz | 77.4 to 378.0 Hz | 2.29 oct | 0.114 | 7.0 |
| 96.0 kHz | C1-C3 | 8x | 217.5 Hz | 133.9 to 309.8 Hz | 1.21 oct | 0.117 | 2.7 |

### (c) The raw difference, native against 8x (both band-limited at 19.5 kHz; not attributed to aliasing: it holds (b) too)

2^18 samples at the base rate after 1 s; the middle half compared. RMS of the difference relative to the native voice's RMS.

| rate | version | mixed | square | oscillator | subharmonic | control: native vs input 1 sample later, mixed |
|---|---|---|---|---|---|---|
| 44.1 kHz | as written | -14.2 dB | -25.5 dB | -7.2 dB | -28.4 dB | -22.9 dB |
| 44.1 kHz | C1-C3 | -1.3 dB | -25.5 dB | 3.0 dB | -28.4 dB | -1.0 dB |
| 48.0 kHz | as written | -21.7 dB | -25.9 dB | -14.0 dB | -28.7 dB | -23.5 dB |
| 48.0 kHz | C1-C3 | -1.3 dB | -25.9 dB | 3.0 dB | -28.7 dB | -1.0 dB |
| 96.0 kHz | as written | -26.7 dB | -32.8 dB | -18.7 dB | -35.6 dB | -29.1 dB |
| 96.0 kHz | C1-C3 | -1.1 dB | -32.8 dB | 3.0 dB | -35.6 dB | -1.1 dB |

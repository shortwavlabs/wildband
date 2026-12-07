# RT-08c's observation lengthened to 256 cycles (A41)

**2026-12-07, at `0fbca35` (`p2/routing`, A35's fix in the engine).** Development evidence, none of it held out: the spent configuration's neighbourhood only. A38's fixtures (113 Hz, 4.73 kHz, 311 Hz with 2.09 kHz, LOCAL 389 Hz) were not run. The driver is [RT-08C-PERIODIC.md](RT-08C-PERIODIC.md)'s (its Appendix 1, unchanged); the statistics are the suite's (Appendix 1 here).

## Why

A37 judges RT-08c over 64 cycles by the trend and by halves, and registered that a variation slower than 16 cycles is not told from growth there, and fails. How often that happens was not measured. Here the spent configuration (the radio at 0.7, LOCAL 277 Hz at 0.45, 96 kHz, 256-sample blocks, KORUPT off, no growth) was run with the radio from 195.0 to 205.0 Hz in 0.1 Hz steps, 101 frequencies, over 256 cycles. Each series' first 64 and first 128 cycles were judged as a run of that length: without growth, nothing in the driver depends on the run's length (checked: at 195.0, 200.4, 203.6 and 205.0 Hz the first 64 cycles equal the earlier 64-cycle runs', every printed value).

## Observed

| Observation | Frequencies over +0.5 dB (worst of the four statistics) | Worst |
|---|---|---|
| 64 cycles | 5 of 101: 198.3, 200.4, 201.7, 202.1, 203.6 Hz | +1.48 dB (200.4 Hz) |
| 128 cycles | 0 of 101 | +0.46 dB (197.7 Hz) |
| 256 cycles | 0 of 101 | +0.32 dB (201.5 Hz) |

Over 64 cycles, 5 of the 101 fail without any growth; over 128 and 256 cycles none does, the worst over 256 at +0.32 dB. The five over 64 cycles, each statistic above +0.5 dB with the dominant period and amplitude of its series (over the 64 cycles, and over the 256):

| Radio | Failed by | Period, amplitude over 64 | Over 256 |
|---|---|---|---|
| 198.3 Hz | the peak's trend, +0.75 dB | 4.9 cycles, 0.46 dB | 5.2 cycles, 0.37 dB |
| 200.4 Hz | the peak's halves, +1.29 dB | 64.0 cycles, 1.40 dB | 42.7 cycles, 1.53 dB |
| 200.4 Hz | the RMS's trend, +0.54 dB | 64.0 cycles, 1.72 dB | 42.7 cycles, 1.83 dB |
| 200.4 Hz | the RMS's halves, +1.48 dB | 64.0 cycles, 1.72 dB | 42.7 cycles, 1.83 dB |
| 201.7 Hz | the peak's trend, +0.56 dB | 5.3 cycles, 1.62 dB | 5.3 cycles, 1.62 dB |
| 202.1 Hz | the peak's trend, +0.61 dB | 2.6 cycles, 0.35 dB | 25.6 cycles, 0.29 dB |
| 203.6 Hz | the peak's trend, +0.50 dB | 64.0 cycles, 0.31 dB | 64.0 cycles, 0.21 dB |

**A slow swing explains one of the five.** At 200.4 Hz the halves fail, from a swing of about 43 cycles, slower than A37's 16. The other four fail by the peak's trend alone, +0.50 to +0.75 dB. There the peak's dominant swing is 2.6 to 5.3 cycles (198.3, 201.7, 202.1 Hz), or slower than 64 cycles resolve, at 0.31 dB (203.6 Hz). The least-squares trend over 64 cycles scatters with the peak's cycle-to-cycle variation (single cycles from −3.49 to +0.70 dB at 201.7 Hz) and reaches +0.5 dB with no growth. A37's reasoning, two periods or more in each half, covered the halves only; the trend's own scatter was not weighed. Over a longer observation both are expected to fall (expected, not measured here): for a variation that does not grow, the projected trend's scatter about as the square root of the length, and the halves' bias as the length. The runs above agree with that, but do not measure it.

**The variations the owner named**, at the 5 frequencies that failed over 64 cycles, 256 cycles each: the radio's phase moved by 90° (phR 1.5708 rad), LOCAL's by 2 rad, the time between changes 240 and 260 ms (the cycle 8.64 and 9.36 s), the repatching started 1001 samples later. 25 runs:

| Run | Worst over 64 | Worst over 256 | Period (cycles, 256) | Amplitude (dB, peak) |
|---|---|---|---|---|
| 198.3 Hz, every0.24 | +0.03 | +0.06 | 2.1 | 0.50 |
| 198.3 Hz, every0.26 | +0.00 | +0.01 | 2.1 | 0.44 |
| 198.3 Hz, offset1001 | +0.32 | +0.04 | 2.0 | 0.42 |
| 198.3 Hz, phL2.0 | +0.30 | +0.04 | 2.0 | 0.43 |
| 198.3 Hz, phR1.5708 | +0.26 | +0.04 | 2.0 | 0.42 |
| 200.4 Hz, every0.24 | +0.04 | +0.01 | 4.2 | 0.38 |
| 200.4 Hz, every0.26 | -0.31 | +0.35 | 128.0 | 0.34 |
| 200.4 Hz, offset1001 | +0.28 | +0.00 | 3.6 | 0.27 |
| 200.4 Hz, phL2.0 | +0.24 | +0.00 | 12.8 | 0.26 |
| 200.4 Hz, phR1.5708 | +0.27 | +0.00 | 3.6 | 0.26 |
| 201.7 Hz, every0.24 | +0.07 | +0.05 | 5.6 | 0.30 |
| 201.7 Hz, every0.26 | +0.36 | +0.03 | 12.8 | 0.29 |
| 201.7 Hz, offset1001 | +0.01 | +0.00 | 14.2 | 0.26 |
| 201.7 Hz, phL2.0 | +0.01 | +0.00 | 14.2 | 0.25 |
| 201.7 Hz, phR1.5708 | +0.01 | +0.00 | 14.2 | 0.25 |
| 202.1 Hz, every0.24 | +0.07 | +0.03 | 2.4 | 0.29 |
| 202.1 Hz, every0.26 | +0.07 | +0.02 | 7.1 | 0.33 |
| 202.1 Hz, offset1001 | +0.43 | +0.06 | 3.6 | 0.30 |
| 202.1 Hz, phL2.0 | +0.43 | +0.10 | 3.6 | 0.30 |
| 202.1 Hz, phR1.5708 | +0.45 | +0.10 | 3.6 | 0.29 |
| 203.6 Hz, every0.24 | +0.15 | +0.13 | 6.0 | 1.57 |
| 203.6 Hz, every0.26 | +0.12 | +0.07 | 10.2 | 1.27 |
| 203.6 Hz, offset1001 | -0.05 | +0.13 | 7.5 | 1.49 |
| 203.6 Hz, phL2.0 | -0.05 | +0.13 | 7.5 | 1.48 |
| 203.6 Hz, phR1.5708 | -0.05 | +0.11 | 7.5 | 1.50 |

Over 64 cycles 0 exceed +0.5 dB, over 256 cycles 0; the worst over 256 is +0.35 dB. The slow swings at these five frequencies need the base runs' exact phases and timing: each variation moves them to periods of 2 to 15 cycles, except 200.4 Hz at 260 ms, whose swing is slower than the DFT resolves here (its largest bin is the 2-period one, 128 cycles, 0.34 dB): it reads +0.35 dB over 256 cycles, the closest to the bound of any 256-cycle run here.

**The positive control at 256 cycles** (KORUPT on, A37's ramp: each change leaves every channel's LEVEL higher, +1.9 dB over the 255 cycles):

| Radio | Trend, peak / RMS | Halves, peak / RMS |
|---|---|---|
| 199 Hz | +1.94 / +1.90 dB | +0.97 / +0.95 dB |
| 200.4 Hz | +1.88 / +1.89 dB | +0.96 / +0.95 dB |
| 203.6 Hz | +1.91 / +1.90 dB | +0.95 / +0.96 dB |

All above +0.5 dB: the control is seen at the new length, including at 200.4 Hz.

**A correction.** A first reading of the 256-cycle runs, in this session, put the halves at +0.55 dB at 200.4 Hz. That figure compared cycles 33 to 256 with cycles 1 to 32: RT-08C-PERIODIC.md's Appendix 2 computes its `32v32` column that way, which is the halves only for 64-cycle runs (recomputed that way, it reads +0.55 dB again, peak and RMS). The halves of the 256 cycles read +0.17 dB (peak) there. The wrong figure was not recorded before this note.

**Cost.** One run of 256 cycles at 96 kHz took 74 s here (`nice`); a set's RT-08c is three runs.

## What this establishes, and what not

Over 256 cycles RT-08c's statistics did not fail without growth in any of these 126 development runs, and the control's growth stays visible. A swing slower than 64 cycles remains possible at a frequency or timing not tried, and would still fail: A41 keeps that conservative rule. Nothing here is about A38's fixtures, which have not been run.

## Appendix 1: the statistics

```python
import sys, glob, re
def ls(y):
    n=len(y); xs=range(n); sx=sum(xs); sy=sum(y); sxx=sum(x*x for x in xs); sxy=sum(x*v for x,v in zip(xs,y))
    return (n*sxy-sx*sy)/(n*sxx-sx*sx)*(n-1)
def mean(v): return sum(v)/len(v)
def halves(y): h=len(y)//2; return mean(y[h:])-mean(y[:h])
```

## Appendix 2: per frequency (the worst of the trend and halves, peak and RMS, in dB)

| Radio (Hz) | 64 cycles | 128 cycles | 256 cycles |
|---|---|---|---|
| 195.0 | +0.03 | +0.01 | +0.00 |
| 195.1 | -0.03 | +0.01 | +0.21 |
| 195.2 | +0.11 | -0.02 | +0.00 |
| 195.3 | +0.17 | +0.28 | -0.00 |
| 195.4 | +0.03 | +0.15 | +0.03 |
| 195.5 | +0.06 | -0.01 | +0.09 |
| 195.6 | +0.18 | +0.05 | +0.09 |
| 195.7 | -0.06 | -0.07 | +0.02 |
| 195.8 | -0.05 | -0.01 | +0.00 |
| 195.9 | +0.16 | +0.06 | +0.02 |
| 196.0 | +0.19 | +0.22 | +0.07 |
| 196.1 | +0.14 | +0.10 | -0.00 |
| 196.2 | +0.07 | +0.17 | +0.01 |
| 196.3 | +0.13 | +0.17 | +0.01 |
| 196.4 | +0.40 | +0.06 | +0.05 |
| 196.5 | +0.12 | -0.01 | +0.03 |
| 196.6 | -0.02 | +0.06 | -0.00 |
| 196.7 | -0.02 | +0.10 | +0.01 |
| 196.8 | +0.21 | +0.10 | -0.01 |
| 196.9 | -0.11 | +0.09 | -0.02 |
| 197.0 | +0.07 | +0.12 | -0.02 |
| 197.1 | +0.29 | +0.05 | +0.04 |
| 197.2 | +0.02 | +0.05 | -0.01 |
| 197.3 | -0.02 | -0.02 | +0.01 |
| 197.4 | +0.02 | -0.01 | +0.00 |
| 197.5 | +0.14 | -0.04 | +0.01 |
| 197.6 | +0.39 | +0.11 | +0.01 |
| 197.7 | -0.14 | +0.46 | +0.15 |
| 197.8 | +0.05 | -0.00 | +0.05 |
| 197.9 | +0.41 | +0.00 | +0.03 |
| 198.0 | +0.05 | +0.05 | +0.00 |
| 198.1 | -0.47 | -0.09 | +0.19 |
| 198.2 | +0.36 | +0.14 | +0.01 |
| 198.3 | +0.75 | +0.45 | +0.07 |
| 198.4 | -0.02 | +0.08 | +0.04 |
| 198.5 | +0.13 | +0.19 | +0.01 |
| 198.6 | +0.08 | +0.09 | -0.01 |
| 198.7 | +0.45 | +0.15 | +0.04 |
| 198.8 | +0.05 | -0.01 | +0.02 |
| 198.9 | +0.02 | +0.25 | +0.10 |
| 199.0 | +0.01 | +0.01 | +0.01 |
| 199.1 | +0.44 | -0.01 | +0.02 |
| 199.2 | -0.54 | +0.20 | +0.17 |
| 199.3 | +0.05 | +0.28 | +0.00 |
| 199.4 | +0.11 | +0.03 | +0.04 |
| 199.5 | +0.01 | -0.01 | +0.00 |
| 199.6 | +0.08 | +0.08 | -0.00 |
| 199.7 | +0.03 | -0.02 | +0.02 |
| 199.8 | +0.48 | +0.00 | +0.03 |
| 199.9 | +0.14 | +0.13 | +0.04 |
| 200.0 | +0.04 | -0.01 | +0.03 |
| 200.1 | +0.05 | +0.07 | +0.01 |
| 200.2 | +0.03 | +0.28 | -0.00 |
| 200.3 | +0.29 | +0.21 | +0.07 |
| 200.4 | +1.48 | -0.50 | +0.22 |
| 200.5 | +0.11 | +0.06 | +0.07 |
| 200.6 | +0.05 | -0.01 | +0.01 |
| 200.7 | +0.01 | +0.04 | +0.01 |
| 200.8 | +0.07 | +0.07 | +0.06 |
| 200.9 | +0.20 | +0.11 | +0.01 |
| 201.0 | +0.02 | +0.02 | +0.01 |
| 201.1 | +0.18 | +0.10 | -0.00 |
| 201.2 | +0.03 | -0.01 | +0.02 |
| 201.3 | -0.03 | +0.01 | +0.01 |
| 201.4 | +0.15 | +0.09 | +0.02 |
| 201.5 | +0.39 | +0.06 | +0.32 |
| 201.6 | +0.22 | +0.16 | +0.12 |
| 201.7 | +0.56 | +0.25 | +0.03 |
| 201.8 | +0.04 | +0.02 | +0.01 |
| 201.9 | -0.04 | +0.06 | +0.06 |
| 202.0 | +0.09 | +0.20 | +0.09 |
| 202.1 | +0.61 | +0.26 | +0.03 |
| 202.2 | +0.16 | +0.07 | +0.01 |
| 202.3 | +0.22 | +0.08 | +0.04 |
| 202.4 | +0.03 | -0.02 | +0.00 |
| 202.5 | +0.15 | +0.09 | +0.01 |
| 202.6 | +0.45 | +0.19 | +0.05 |
| 202.7 | +0.19 | -0.03 | +0.06 |
| 202.8 | +0.01 | +0.09 | +0.02 |
| 202.9 | +0.19 | +0.00 | +0.01 |
| 203.0 | -0.00 | +0.03 | +0.01 |
| 203.1 | +0.05 | +0.02 | +0.02 |
| 203.2 | +0.17 | +0.06 | +0.01 |
| 203.3 | -0.01 | -0.01 | +0.01 |
| 203.4 | +0.31 | +0.21 | +0.00 |
| 203.5 | +0.07 | +0.06 | +0.01 |
| 203.6 | +0.50 | +0.11 | +0.01 |
| 203.7 | +0.24 | +0.15 | +0.08 |
| 203.8 | +0.12 | +0.10 | +0.11 |
| 203.9 | +0.18 | +0.06 | +0.00 |
| 204.0 | -0.00 | -0.01 | +0.02 |
| 204.1 | +0.21 | +0.01 | +0.04 |
| 204.2 | +0.41 | +0.21 | +0.06 |
| 204.3 | +0.00 | +0.08 | -0.01 |
| 204.4 | -0.18 | +0.07 | +0.01 |
| 204.5 | +0.12 | +0.02 | -0.00 |
| 204.6 | -0.05 | +0.09 | +0.05 |
| 204.7 | +0.03 | +0.05 | +0.02 |
| 204.8 | +0.11 | +0.03 | +0.01 |
| 204.9 | +0.46 | +0.15 | -0.01 |
| 205.0 | +0.07 | +0.02 | +0.01 |

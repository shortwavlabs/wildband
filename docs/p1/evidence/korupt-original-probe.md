# Korupt as written: the loop, lock and silence (source audit, 2026-12-04)

**What ran:** the original Korupt, `shortwavlabs/vcv-tapestry` at `48517c80c8adfeb5c53b724c880807466ed10cc0` (clean), `src/dsp/korupt-dsp.h` unchanged, compiled in place with the VCV Rack SDK 2.6.6 (mac-arm64) headers, driven as its module (`src/Korupt.cpp`) drives it: [research/KoruptProbe.cpp](../../../research/KoruptProbe.cpp), its command in its header (`-O2 -ffp-contract=off`, Apple clang 21). Default parameters except RATE and the mode. One second of silence, then three seconds of a 220 Hz sine at half Rack full scale (2.5 V). Lock and the VCO are read over the sine's last two seconds; silence over the second half of the first second. One fixture, one frequency: what is below holds for what ran.

## As written

| rate | mode | RATE | sine | VCO, last 2 s | loop capacitor, last 2 s | mean lock | highest lock | input stage's `envelope` on silence (max) | tracking on silence (mean) | output on silence, RMS |
|---|---|---|---|---|---|---|---|---|---|---|
| 44.1 kHz | glide | 0.35 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 44.1 kHz | glide | 0.65 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 44.1 kHz | glide | 1.00 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 44.1 kHz | vibrato | 0.35 | 220 Hz | 87.0 to 388.0 Hz | 0.0000 to 0.0854 | 0.292 | 0.502 | 0.000 | 1.00 | -2.6 dBFS |
| 44.1 kHz | vibrato | 0.65 | 220 Hz | 44.7 to 471.4 Hz | 0.0000 to 0.0954 | 0.216 | 0.391 | 0.000 | 1.00 | -2.6 dBFS |
| 44.1 kHz | vibrato | 1.00 | 220 Hz | 18.0 to 719.3 Hz | 0.0000 to 0.1144 | 0.212 | 0.427 | 0.000 | 1.00 | -2.6 dBFS |
| 48.0 kHz | glide | 0.35 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 48.0 kHz | glide | 0.65 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 48.0 kHz | glide | 1.00 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 48.0 kHz | vibrato | 0.35 | 220 Hz | 551.3 to 968.0 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 48.0 kHz | vibrato | 0.65 | 220 Hz | 38.2 to 476.1 Hz | 0.0000 to 0.0948 | 0.278 | 0.460 | 0.000 | 1.00 | -2.6 dBFS |
| 48.0 kHz | vibrato | 1.00 | 220 Hz | 18.0 to 705.6 Hz | 0.0000 to 0.1145 | 0.164 | 0.383 | 0.000 | 1.00 | -2.6 dBFS |
| 96.0 kHz | glide | 0.35 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 96.0 kHz | glide | 0.65 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 96.0 kHz | glide | 1.00 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 96.0 kHz | vibrato | 0.35 | 220 Hz | 551.3 to 967.9 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 96.0 kHz | vibrato | 0.65 | 220 Hz | 552.0 to 967.1 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 96.0 kHz | vibrato | 1.00 | 220 Hz | 18.0 to 699.5 Hz | 0.0000 to 0.1118 | 0.156 | 0.410 | 0.000 | 1.00 | -2.6 dBFS |

## With the loop's leak applied without the snap (one substitution, nothing else)

In a scratch copy of the same header, the three lines of `update4046Loop` that run the leak through Rack's `ExponentialFilter`

```cpp
loopLeakageFilter_.out = loopCapacitor_;
loopLeakageFilter_.setLambda(6.28318530718f * leakageHz);
loopCapacitor_ = rack::math::clamp(loopLeakageFilter_.process(sampleTime_, 0.12f));
```

replaced by the same step without the filter's snap to its input:

```cpp
loopCapacitor_ = rack::math::clamp(loopCapacitor_ + (0.12f - loopCapacitor_) * (6.28318530718f * leakageHz) * sampleTime_);
```

| rate | mode | RATE | sine | VCO, last 2 s | loop capacitor, last 2 s | mean lock | highest lock | input stage's `envelope` on silence (max) | tracking on silence (mean) | output on silence, RMS |
|---|---|---|---|---|---|---|---|---|---|---|
| 44.1 kHz | glide | 0.35 | 220 Hz | 55.7 to 419.1 Hz | 0.0000 to 0.0871 | 0.139 | 0.214 | 0.000 | 1.00 | -2.9 dBFS |
| 44.1 kHz | glide | 0.65 | 220 Hz | 22.9 to 565.4 Hz | 0.0000 to 0.1039 | 0.112 | 0.194 | 0.000 | 1.00 | -2.9 dBFS |
| 44.1 kHz | glide | 1.00 | 220 Hz | 18.2 to 714.5 Hz | 0.0000 to 0.1238 | 0.073 | 0.130 | 0.000 | 1.00 | -2.9 dBFS |
| 44.1 kHz | vibrato | 0.35 | 220 Hz | 87.0 to 388.0 Hz | 0.0000 to 0.0854 | 0.292 | 0.502 | 0.000 | 1.00 | -2.6 dBFS |
| 44.1 kHz | vibrato | 0.65 | 220 Hz | 44.7 to 471.4 Hz | 0.0000 to 0.0954 | 0.216 | 0.391 | 0.000 | 1.00 | -2.6 dBFS |
| 44.1 kHz | vibrato | 1.00 | 220 Hz | 18.0 to 719.3 Hz | 0.0000 to 0.1144 | 0.212 | 0.427 | 0.000 | 1.00 | -2.6 dBFS |
| 48.0 kHz | glide | 0.35 | 220 Hz | 64.7 to 439.8 Hz | 0.0000 to 0.0919 | 0.148 | 0.259 | 0.000 | 1.00 | -2.9 dBFS |
| 48.0 kHz | glide | 0.65 | 220 Hz | 23.5 to 553.2 Hz | 0.0000 to 0.1037 | 0.097 | 0.160 | 0.000 | 1.00 | -2.9 dBFS |
| 48.0 kHz | glide | 1.00 | 220 Hz | 18.2 to 703.6 Hz | 0.0000 to 0.1223 | 0.077 | 0.136 | 0.000 | 1.00 | -2.9 dBFS |
| 48.0 kHz | vibrato | 0.35 | 220 Hz | 91.3 to 353.9 Hz | 0.0000 to 0.0804 | 0.294 | 0.499 | 0.000 | 1.00 | -2.6 dBFS |
| 48.0 kHz | vibrato | 0.65 | 220 Hz | 38.2 to 476.1 Hz | 0.0000 to 0.0948 | 0.278 | 0.460 | 0.000 | 1.00 | -2.6 dBFS |
| 48.0 kHz | vibrato | 1.00 | 220 Hz | 18.0 to 705.6 Hz | 0.0000 to 0.1145 | 0.164 | 0.383 | 0.000 | 1.00 | -2.6 dBFS |
| 96.0 kHz | glide | 0.35 | 220 Hz | 57.7 to 417.7 Hz | 0.0000 to 0.0873 | 0.122 | 0.222 | 0.000 | 1.00 | -2.9 dBFS |
| 96.0 kHz | glide | 0.65 | 220 Hz | 23.4 to 552.0 Hz | 0.0000 to 0.1028 | 0.096 | 0.151 | 0.000 | 1.00 | -2.9 dBFS |
| 96.0 kHz | glide | 1.00 | 220 Hz | 18.2 to 713.9 Hz | 0.0000 to 0.1236 | 0.073 | 0.121 | 0.000 | 1.00 | -2.9 dBFS |
| 96.0 kHz | vibrato | 0.35 | 220 Hz | 82.3 to 399.7 Hz | 0.0000 to 0.0872 | 0.233 | 0.460 | 0.000 | 1.00 | -2.6 dBFS |
| 96.0 kHz | vibrato | 0.65 | 220 Hz | 34.8 to 472.3 Hz | 0.0000 to 0.0938 | 0.232 | 0.397 | 0.000 | 1.00 | -2.6 dBFS |
| 96.0 kHz | vibrato | 1.00 | 220 Hz | 18.0 to 699.5 Hz | 0.0000 to 0.1118 | 0.156 | 0.410 | 0.000 | 1.00 | -2.6 dBFS |

## With the flags Rack builds its plug-ins with

Rack's `compile.mk` builds plug-ins with `-O3 -funsafe-math-optimizations` (and `-march=armv8-a+fp+simd -D_USE_MATH_DEFINES` here), not with the strict flags above. The same probe, built that way, at RATE 0.35 and 1:

| rate | mode | RATE | sine | VCO, last 2 s | loop capacitor, last 2 s | mean lock | highest lock | input stage's `envelope` on silence (max) | tracking on silence (mean) | output on silence, RMS |
|---|---|---|---|---|---|---|---|---|---|---|
| 44.1 kHz | glide | 0.35 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 44.1 kHz | glide | 1.00 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 44.1 kHz | vibrato | 0.35 | 220 Hz | 87.0 to 389.1 Hz | 0.0000 to 0.0855 | 0.292 | 0.494 | 0.000 | 1.00 | -2.6 dBFS |
| 44.1 kHz | vibrato | 1.00 | 220 Hz | 18.0 to 728.8 Hz | 0.0000 to 0.1113 | 0.176 | 0.427 | 0.000 | 1.00 | -2.6 dBFS |
| 48.0 kHz | glide | 0.35 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 48.0 kHz | glide | 1.00 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 48.0 kHz | vibrato | 0.35 | 220 Hz | 551.3 to 968.0 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 48.0 kHz | vibrato | 1.00 | 220 Hz | 18.0 to 705.6 Hz | 0.0000 to 0.1145 | 0.164 | 0.383 | 0.000 | 1.00 | -2.6 dBFS |
| 96.0 kHz | glide | 0.35 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 96.0 kHz | glide | 1.00 | 220 Hz | 754.3 to 754.3 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 96.0 kHz | vibrato | 0.35 | 220 Hz | 551.3 to 967.9 Hz | 0.1200 to 0.1200 | 0.000 | 0.000 | 0.000 | 1.00 | -2.5 dBFS |
| 96.0 kHz | vibrato | 1.00 | 220 Hz | 18.0 to 699.5 Hz | 0.0000 to 0.1118 | 0.156 | 0.410 | 0.000 | 1.00 | -2.6 dBFS |

The same picture: glide frozen at every rate, vibrato escaping at the same settings; the hunting's figures differ a little (so the original's sound in VCV is not bit for bit what KQ-01 compares, which is the source compiled without contraction).

## Reading

- **In glide, the default, the loop never moves,** at every RATE and rate run: the capacitor is 0.1200 throughout, so the master oscillator sits at 754.3 Hz whatever the input, and lock is 0. **Cause:** Rack's `ExponentialFilter` sets its output to its input when a step does not change it (`out = ifelse(out == y, in, y)`). Each sample the charge pump moves the capacitor by about 6e-5 (RATE 0.35, 48 kHz); the leak's step back towards 0.12 is then about 3.5e-10, below half the float spacing near 0.12 (3.7e-9), so the step is lost and the filter "snaps" the capacitor to 0.12, discarding the pump's work. The arithmetic is mine; the frozen capacitor is measured.
- **In vibrato the leak is about nine times stronger,** so the step survives at some settings: the loop moves at 44.1 kHz at every RATE run, at 48 kHz from RATE 0.65, at 96 kHz only at RATE 1. **As written, whether Korupt tracks depends on the sample rate.** Where it is frozen in vibrato, the VCO only wobbles around 754 Hz (the LFO).
- **Without the snap the loop moves but does not settle:** around a 220 Hz input the VCO swings over about two to five octaves; mean lock 0.07 to 0.29, highest 0.5. A charge pump into a capacitor with no proportional path, followed by a further low-pass, is a loop that hunts (an inference from the code, not tested apart). Whether that hunting is the intended corruption is for the ear.
- **Silence:** the core's tracking is 1.00 on silence and the output is −2.5 dBFS RMS (as [VOICE-RESEARCH.md](../../p0/VOICE-RESEARCH.md) found), because the core takes its envelope from the stage's `audio`, which rests at −0.277. The stage's own `envelope` output, taken from the AC-coupled input and not read by the module, is **0.000** on silence. Without the snap, silence also lets the loop run down: the VCO idles at 18 Hz, still sounding.

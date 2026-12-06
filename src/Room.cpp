// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// ROOM (docs/p1/ROOM.md). The delay and the reverb are Wyrd's, from Tapestry: see Room.h for their origin and what changed.
#include "Room.h"

namespace wildband
{
namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr int kInterval = 16;      // samples per control update

// ---- (pilot): set once after the pilot run, before qualification (docs/p1/ROOM.md)
constexpr double kSmoothSeconds = 0.015;
constexpr float kCutoffLowHz = 20.0f, kCutoffRatio = 1000.0f, kCutoffCap = 0.45f;
constexpr float kQLow = 0.5f, kQRatio = 24.0f;
constexpr float kResonantPeak = 1.9f;    // above this Q the filter's output is scaled by it / Q: its peak stays within RM-04's 6 dB
constexpr float kMaxDelaySeconds = 2.75f;
constexpr float kRightTime = 1.03f;
constexpr float kFilterAge = 0.35f;       // Wyrd's FILTER = 1 - 0.35 AGE
constexpr float kWorn = 0.75f;            // the delay's loop gain at AGE 1, relative to AGE 0 (Wyrd's persistence)
constexpr float kBelowStop = 0.9f;        // the delay's loop gain below the stop, at most, relative to what sustains it
constexpr float kLongestDecay = 30.0f;    // seconds for either loop to fall 80 dB, at most, below the stop
constexpr float kDelayPassExtra = 0.1f;   // seconds added to the delay time to bound one pass of its loop
constexpr float kReverbPass = 0.2f;       // seconds per pass of the reverb's tank, at most, per unit of its size
constexpr float kReverbBelowStop = 0.97f; // the reverb's gain per pass, at most, below the stop
constexpr float kReverbShortest = 1.0f;   // seconds to fall 80 dB at DECAY 0
constexpr float kDiffusion = 0.6f;
constexpr float kToneAge = 0.7f;          // the reverb's tone = 1 - 0.7 AGE
constexpr float kModulationSize = 0.3f;   // the reverb's modulation = 0.3 SIZE
constexpr double kSizeSeconds = 0.1;      // SIZE glides slower than the other controls: it moves every length of the reverb
constexpr float kCeiling = 0.5f;          // -6 dBFS: what a loop feeds back, at most
constexpr float kHeard = 3.1622776e-5f;   // -90 dBFS: a loop's input counts as active above it
constexpr double kHeardSeconds = 0.05, kGateAttack = 0.005, kGateLongest = 10.0, kGateShortest = 0.25;
constexpr double kClearSeconds = 0.02;
constexpr double kLimitRelease = 0.05;
constexpr double kLoopDcHz = 8.0, kOutDcHz = 12.0;

/** What sustains the delay's loop: 1 / the largest gain of its open loop over frequency, at AGE 0, 0.1 .. 1, the lowest over
    TIME (0..1 by 0.05), REPEATS (0..1 by 0.1) and both channels, rounded down. Measured by the pilot (2026-12-04) on this
    code with the loop opened; the same at 48 and 96 kHz to three digits. */
constexpr float kSustain[11] = { 0.461f, 0.463f, 0.468f, 0.476f, 0.488f, 0.503f, 0.522f, 0.545f, 0.572f, 0.605f, 0.654f };

inline float clampf (float v, float lo, float hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf (float a, float b, float t) noexcept { return a + (b - a) * clampf (t, 0.0f, 1.0f); }
inline float smoothstep (float t) noexcept { t = clampf (t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
inline float knobToHz (float knob, float lo, float hi) noexcept { return lo * std::pow (hi / lo, clampf (knob, 0.0f, 1.0f)); }
inline float onePole (double hz, double fs) noexcept { return (float) (1.0 - std::exp (-2.0 * (double) kPi * std::min (hz, fs * 0.45) / fs)); }
inline float follow (double seconds, double fs) noexcept { return (float) (1.0 - std::exp (-1.0 / (seconds * fs))); }
inline float dcPole (double hz, double fs) noexcept { return (float) std::exp (-2.0 * (double) kPi * hz / fs); }
inline float dcBlock (float x, float* s, float r) noexcept { const float y = space::flush (x - s[0] + r * s[1]); s[0] = x; s[1] = y; return y; }
inline float sustain (float age) noexcept
{
    const float at = clampf (age, 0.0f, 1.0f) * 10.0f;
    const int i = std::min (9, (int) at);
    return std::min (kSustain[i], kSustain[i + 1]);      // never above what was measured at either end
}
using space::flush;
} // namespace

// ---- the parts -------------------------------------------------------------------------------------------------------------
void space::Level::process (float& a, float& b, float release, float ceiling) noexcept
{
    peak = flush (std::max (std::max (std::abs (a), std::abs (b)), peak * release));
    if (peak > ceiling) { const float down = ceiling / peak; a *= down; b *= down; }
}

void space::TapeDelay::allocate (double fs)
{
    line.allocate ((int) (fs * kMaxDelaySeconds) + 8);
    apA.line.allocate ((int) (fs * 0.031) + 8);
    apB.line.allocate ((int) (fs * 0.047) + 8);
    apC.line.allocate ((int) (fs * 0.021) + 8);
    clear();
}

void space::TapeDelay::clear() noexcept
{
    line.invalidate(); apA.line.invalidate(); apB.line.invalidate(); apC.line.invalidate();
    glide = fbState = ageLp = fbLp = wetLp = dcX = dcY = loop = still = 0.0f;
    glideSet = false;
    rng = seed;
    level.clear();
    gate = 0.0f;
    heard = 0;
}

void space::Reverb::allocate (double fs)
{
    const double s = 1.35, mod = fs * 0.0075;      // the largest size, the deepest modulation
    inA.line.allocate ((int) (fs * 0.0048 * s) + 8);
    inB.line.allocate ((int) (fs * 0.0127 * s) + 8);
    inC.line.allocate ((int) (fs * 0.0219 * s) + 8);
    inD.line.allocate ((int) (fs * 0.0307 * s) + 8);
    tankApL.line.allocate ((int) (fs * 0.026 * s + mod * 0.35) + 8);
    tankApR.line.allocate ((int) (fs * 0.031 * s + mod * 0.35) + 8);
    tankL.allocate ((int) (fs * 0.113 * s + mod) + 8);
    tankR.allocate ((int) (fs * 0.113 * s + mod) + 8);
    clear();
}

void space::Reverb::clear() noexcept
{
    inA.line.invalidate(); inB.line.invalidate(); inC.line.invalidate(); inD.line.invalidate();
    tankApL.line.invalidate(); tankApR.line.invalidate(); tankL.invalidate(); tankR.invalidate();
    dampL = dampR = 0.0f;
    dcL[0] = dcL[1] = dcR[0] = dcR[1] = loopDcL[0] = loopDcL[1] = loopDcR[0] = loopDcR[1] = 0.0f;
    level.clear();
    heard = 0;
}

// ---- ROOM --------------------------------------------------------------------------------------------------------------------
void RoomSection::prepare (double sampleRate)
{
    fs = sampleRate;
    tape[0].seed = 0x8373ca5bu;      // Wyrd's
    tape[1].seed = 0x2f6b1d93u;      // the right channel's noise, apart
    for (auto& t : tape) t.allocate (fs);
    room.allocate (fs);
    aSmooth = follow (kSmoothSeconds, fs / kInterval);
    aSize = follow (kSizeSeconds, fs / kInterval);
    aGlide = follow (0.012, fs);     // Wyrd's glide of the delay time
    limitRelease = (float) std::exp (-1.0 / (kLimitRelease * fs));
    dcLoop = dcPole (kLoopDcHz, fs); dcOut = dcPole (kOutDcHz, fs);
    clearStep = (float) (1.0 / (kClearSeconds * fs));
    heardSamples = (int) (kHeardSeconds * fs);
    gateAttack = (float) (1.0 / (kGateAttack * fs));
    diffusion = lerpf (0.28f, 0.72f, smoothstep (kDiffusion));
    clear();
}

void RoomSection::clear() noexcept
{
    for (auto& t : tape) t.clear();
    room.clear();
    svf1[0] = svf1[1] = svf2[0] = svf2[1] = 0.0f;
    clearGain = 1.0f; inGain = 0.0f; clearing = false;
    wowPhase[0] = 0.0f; wowPhase[1] = 0.25f;
    modPhaseL = 0.0f; modPhaseR = 0.37f;
    gate[0] = gate[1] = loopPeak[0] = loopPeak[1] = 0.0f;
    snap();
}

void RoomSection::startClear() noexcept { clearing = true; }

void RoomSection::set (const float* controls) noexcept
{
    for (int i = 0; i < kNumSpaceParams; ++i) target[i] = std::isfinite (controls[i]) ? clampf (controls[i], 0.0f, 1.0f) : spaceParamDefaults[i];
}

void RoomSection::snap() noexcept
{
    for (int i = 0; i < kNumSpaceParams; ++i) now[i] = target[i];
    sizeNow = target[kSize];
    coefficients (true);
    tick = kInterval - 1;
}

size_t RoomSection::memoryBytes() const noexcept
{
    size_t n = 0;
    for (auto& t : tape) n += t.line.buf.size() + t.apA.line.buf.size() + t.apB.line.buf.size() + t.apC.line.buf.size();
    for (auto* a : { &room.inA, &room.inB, &room.inC, &room.inD, &room.tankApL, &room.tankApR }) n += a->line.buf.size();
    return (n + room.tankL.buf.size() + room.tankR.buf.size()) * sizeof (float);
}

/** Control rate: everything that costs a transcendental. `jump`: at once (snap), else ramped over the next interval. */
void RoomSection::coefficients (bool jump) noexcept
{
    const float f = (float) fs;
    auto go = [&] (Ramp& r, float t) { if (jump) r.snap (t); else r.to (t, kInterval); };
    const float age = now[kAge], rep = now[kRepeats], time = now[kTime];

    // ---- FILTER: TPT state-variable low-pass
    const float fc = std::min (kCutoffLowHz * std::pow (kCutoffRatio, now[kCutoff]), kCutoffCap * f);
    g = std::tan (kPi * fc / f);
    k = 1.0f / (kQLow * std::pow (kQRatio, now[kResonance]));
    a1 = 1.0f / (1.0f + g * (g + k));
    resGain = std::min (1.0f, kResonantPeak * k);

    // ---- DELAY: Wyrd's, with AGE as its ABSORB inverted and its FILTER, REPEATS as its DECAY for everything but the loop's gain
    const float absorb = 1.0f - age, filter = 1.0f - kFilterAge * age;
    seconds[0] = knobToHz (time, 0.005f, 2.45f);
    seconds[1] = seconds[0] * kRightTime;
    wowDepth = 0.0009f + 0.0042f * rep * (1.0f - 0.55f * absorb);
    wowInc = (0.05f + 1.8f * time) / f;
    for (int c = 0; c < 2; ++c)
    {
        if (! jump) { wowPhase[c] += wowInc * (float) kInterval; wowPhase[c] -= std::floor (wowPhase[c]); }
        go (wow[c], std::sin (2.0f * kPi * wowPhase[c]) * wowDepth);
    }
    aAge = onePole (lerpf (380.0f, 14500.0f, absorb), fs);
    aFilter = onePole (knobToHz (filter, 18.0f, 18500.0f), fs);
    passGain = 0.004f + 0.996f * smoothstep (filter);
    gainA = 0.34f + 0.28f * smoothstep (rep);
    gainB = -0.42f + 0.16f * absorb;
    gainC = 0.27f + 0.18f * filter;
    go (lenA, f * lerpf (0.0047f, 0.031f, 1.0f - absorb));
    go (lenB, f * lerpf (0.0075f, 0.047f, filter));
    go (lenC, f * lerpf (0.0029f, 0.021f, rep));
    presentGain = lerpf (0.18f, 1.0f, absorb);
    asym2 = 0.09f * rep;
    asym3 = 0.035f * (1.0f - absorb);
    noiseAmp = (0.000015f + 0.00042f * rep * rep) * (1.45f - absorb);

    // the loop's gain (RM-06): below the stop, a fraction of what sustains it, short enough to fall 80 dB within
    // kLongestDecay; towards the stop, what sustains it, while the hold takes over (RM-07)
    const float holdT = target[kRepeats] >= 1.0f ? 1.0f : 0.0f;
    hold = jump ? holdT : hold + aSmooth * (holdT - hold);
    if (std::abs (hold - holdT) < 1.0e-4f) hold = holdT;
    const float pass = seconds[1] + kDelayPassExtra;
    const float most = std::min (kBelowStop, std::pow (10.0f, -4.0f * pass / kLongestDecay));
    const float r = most * (0.044f + 0.956f * smoothstep (rep)) * lerpf (1.0f, kWorn, age);
    loopGain = sustain (age) * (r + hold * (1.0f - r));
    const float decay = std::min ((float) kGateLongest, (float) kGateShortest + 4.0f * pass / -std::log10 (r));
    gateRelease = 1.0f / ((decay + hold * ((float) kGateLongest - decay)) * f);

    // ---- REVERB: Wyrd's, fed the mid; SIZE as Wyrd's, its tone following AGE, its modulation SIZE
    const float sz = lerpf (0.34f, 1.35f, smoothstep (sizeNow));
    go (sizeScale, sz);
    const float holdRT = target[kDecay] >= 1.0f ? 1.0f : 0.0f;
    holdRev = jump ? holdRT : holdRev + aSmooth * (holdRT - holdRev);
    if (std::abs (holdRev - holdRT) < 1.0e-4f) holdRev = holdRT;
    const float revPass = kReverbPass * sz;
    const float p = std::min (kReverbBelowStop, std::pow (10.0f, -4.0f * revPass / (kReverbShortest * std::pow (kLongestDecay / kReverbShortest, now[kDecay]))));
    decayGain = (p + holdRev * (1.0f - p)) / 1.12f;      // 1.12: the gain of Wyrd's tank write
    aTone = onePole (knobToHz (1.0f - kToneAge * age, 850.0f, 18000.0f), fs);
    const float m = kModulationSize * sizeNow;
    modIncL = (0.035f + 0.46f * m) / f;
    modIncR = (0.049f + 0.37f * m) / f;
    modDepth = f * lerpf (0.00025f, 0.0075f, m);
    if (! jump)
    {
        modPhaseL += modIncL * (float) kInterval; modPhaseL -= std::floor (modPhaseL);
        modPhaseR += modIncR * (float) kInterval; modPhaseR -= std::floor (modPhaseR);
    }
    go (modL, std::sin (2.0f * kPi * modPhaseL) * modDepth);
    go (modR, std::sin (2.0f * kPi * modPhaseR) * modDepth);

    // ---- the amounts: equal-power
    go (mixDry, std::cos (0.5f * kPi * now[kDelay])); go (mixWet, std::sin (0.5f * kPi * now[kDelay]));
    go (revDry, std::cos (0.5f * kPi * now[kReverb])); go (revWet, std::sin (0.5f * kPi * now[kReverb]));
}

float RoomSection::delay (space::TapeDelay& d, float in, float secs, float wowSeconds) noexcept
{
    const float f = (float) fs;
    const float want = clampf (clampf (secs + wowSeconds, 0.003f, kMaxDelaySeconds - 0.01f) * f, 4.0f, (float) (d.line.size - 4));
    const float still = clampf (secs * f, 4.0f, (float) (d.line.size - 4));
    if (! d.glideSet) { d.glide = want; d.still = still; d.glideSet = true; }
    else { d.glide += aGlide * (want - d.glide); d.still += aGlide * (still - d.still); }
    const float D = d.glide;
    const float tA = d.line.cubic (D * 0.37f), tB = d.line.cubic (D * 0.5f), tC = d.line.cubic (D * 0.73f), tD = d.line.cubic (D * 0.91f), tE = d.line.cubic (D);
    const float tapMix = clampf (0.22f * tA - 0.18f * tB + 0.32f * tC + 0.29f * tD + 0.46f * tE, -1.8f, 1.8f);
    d.ageLp = flush (d.ageLp + aAge * (tapMix + 0.09f * d.fbState - d.ageLp));
    d.fbLp = flush (d.fbLp + aFilter * (d.ageLp - d.fbLp));
    const float filtered = d.fbLp * passGain;
    float diffused = d.apA.process (filtered + 0.12f * tD, lenA.v, gainA);
    diffused = d.apB.process (diffused - 0.08f * tA, lenB.v, gainB);
    diffused = d.apC.process (diffused, lenC.v, gainC);
    d.wetLp = flush (d.wetLp + aFilter * (tapMix + 0.42f * diffused - d.wetLp));
    const float presented = d.wetLp * presentGain;

    // the loop: Wyrd's feedback gain and persistence replaced by loopGain; a DC blocker. At the stop (RM-07), the tape
    // recirculated unchanged instead: one pass, a whole number of samples, without the wow, so nothing is lost. The ceiling, always
    float s[2] = { d.dcX, d.dcY };
    d.loop = dcBlock (diffused + 0.18f * filtered, s, dcLoop);
    d.dcX = s[0]; d.dcY = s[1];
    float fw = loopGain * d.loop;
    fw = fw + asym2 * fw * fw - asym3 * fw * fw * fw;
    if (hold > 0.0f) fw += hold * (d.line.at ((int) std::lround (d.still)) - fw);
    float none = 0.0f;
    d.level.process (fw, none, limitRelease, kCeiling);
    loopPeak[0] = std::max (loopPeak[0], std::abs (fw));

    // the noise, gated by the input (RM-08): open while it is heard, closing over the loop's decay, at most kGateLongest
    if (std::abs (in) > kHeard) d.heard = heardSamples;
    else if (d.heard > 0) --d.heard;
    d.gate = d.heard > 0 ? std::min (1.0f, d.gate + gateAttack) : std::max (0.0f, d.gate - gateRelease);
    const float noise = d.nextNoise() * noiseAmp * d.gate;

    const float sum = in + fw + noise, sat = std::tanh (sum);
    d.line.write (flush (clampf (sat + hold * (sum - sat), -1.2f, 1.2f)));      // at the stop, written as it is
    d.fbState = flush (clampf (std::tanh (diffused * 0.92f + filtered * 0.34f), -1.0f, 1.0f));
    return clampf (std::tanh (tA * 0.10f + tB * 0.15f + tC * 0.22f + tD * 0.18f + tE * 0.28f + presented * 0.68f + diffused * 0.22f), -1.0f, 1.0f);
}

void RoomSection::reverb (float in, float& l, float& r) noexcept
{
    auto& v = room;
    const float f = (float) fs, s = sizeScale.v, mL = modL.v * (1.0f - holdRev), mR = modR.v * (1.0f - holdRev);
    // at the stop the tank's own delays are read at whole samples, unmodulated, so that reading them loses nothing
    auto tank = [&] (float d) noexcept { return holdRev >= 1.0f ? std::round (d) : d; };
    in = clampf (in, -2.0f, 2.0f);
    float x = in * 0.38f;
    x = v.inA.process (x, f * 0.0048f * s, diffusion);
    x = v.inB.process (x, f * 0.0127f * s, -diffusion * 0.86f);
    x = v.inC.process (x, f * 0.0219f * s, diffusion * 0.82f);
    x = v.inD.process (x, f * 0.0307f * s, -diffusion * 0.76f);

    const float readL = v.tankL.linear (tank (f * 0.089f * s + mL)), readR = v.tankR.linear (tank (f * 0.113f * s + mR));
    // the loop: per pass at most 1.12 x decayGain below the stop, damped, with a DC blocker; at the stop (RM-07), 1 per pass,
    // undamped and unblocked, so that the tank keeps what it holds. The ceiling, one for both sides
    const float tone = aTone + holdRev * (1.0f - aTone);
    v.dampL = flush (v.dampL + tone * (readR - v.dampL));
    v.dampR = flush (v.dampR + tone * (readL - v.dampR));
    const float blockL = dcBlock (v.dampL, v.loopDcL, dcLoop), blockR = dcBlock (v.dampR, v.loopDcR, dcLoop);
    float backL = (blockL + holdRev * (v.dampL - blockL)) * decayGain, backR = (blockR + holdRev * (v.dampR - blockR)) * decayGain;
    v.level.process (backL, backR, limitRelease, kCeiling);
    loopPeak[1] = std::max (loopPeak[1], std::max (std::abs (backL), std::abs (backR)));
    const float loopL = v.tankApL.process (x + backL, tank (f * 0.026f * s + mR * 0.35f), diffusion * 0.84f);
    const float loopR = v.tankApR.process (-x + backR, tank (f * 0.031f * s + mL * 0.35f), -diffusion * 0.78f);
    const float wL = loopL * 1.12f, wR = loopR * 1.12f, satL = std::tanh (wL), satR = std::tanh (wR);
    v.tankL.write (flush (clampf (satL + holdRev * (wL - satL), -1.2f, 1.2f)));      // at the stop, written as it is
    v.tankR.write (flush (clampf (satR + holdRev * (wR - satR), -1.2f, 1.2f)));

    const float shL = v.tankR.linear (f * 0.057f * s + mR * 0.42f), shR = v.tankL.linear (f * 0.071f * s + mL * 0.42f);
    l = clampf (dcBlock (std::tanh (readL * 0.72f + shL * 0.38f), v.dcL, dcOut), -1.0f, 1.0f);
    r = clampf (dcBlock (std::tanh (readR * 0.72f - shR * 0.38f), v.dcR, dcOut), -1.0f, 1.0f);
    if (std::abs (in) > kHeard) v.heard = heardSamples;
    else if (v.heard > 0) --v.heard;
}

void RoomSection::begin() noexcept
{
    if (tick-- <= 0)
    {
        tick = kInterval - 1;
        for (int i = 0; i < kNumSpaceParams; ++i) now[i] += aSmooth * (target[i] - now[i]);
        sizeNow += aSize * (target[kSize] - sizeNow);
        coefficients (false);
    }
    for (Ramp* p : { &wow[0], &wow[1], &lenA, &lenB, &lenC, &mixDry, &mixWet, &revDry, &revWet, &sizeScale, &modL, &modR }) p->next();
    // the delay's and the reverb's loops hear their input faded in after they were cleared
    inNow = inGain;
    if (inGain < 1.0f) inGain = std::min (1.0f, inGain + clearStep);
}

void RoomSection::filter (float& l, float& r) noexcept
{
    float x[2] = { std::isfinite (l) ? clampf (l, -4.0f, 4.0f) : 0.0f, std::isfinite (r) ? clampf (r, -4.0f, 4.0f) : 0.0f };
    for (int c = 0; c < 2; ++c)
    {
        const float v1 = a1 * (svf1[c] + g * (x[c] - svf2[c])), v2 = svf2[c] + g * v1;
        svf1[c] = flush (2.0f * v1 - svf1[c]);
        svf2[c] = flush (2.0f * v2 - svf2[c]);
        x[c] = v2 * resGain;
    }
    l = x[0]; r = x[1];
}

void RoomSection::delay (float& l, float& r) noexcept
{
    const float in = inNow, x[2] = { l, r };
    float d[2];
    for (int c = 0; c < 2; ++c)
    {
        const float wet = delay (tape[c], in * x[c], seconds[c], wow[c].v);
        d[c] = mixDry.v * x[c] + mixWet.v * clearGain * wet;
        gate[c] = tape[c].gate;
    }
    l = d[0]; r = d[1];
}

void RoomSection::reverb (float& l, float& r) noexcept
{
    const float in = inNow, d[2] = { l, r };
    float rl, rr;
    reverb (in * 0.5f * (d[0] + d[1]), rl, rr);
    l = revDry.v * d[0] + revWet.v * clearGain * rl;
    r = revDry.v * d[1] + revWet.v * clearGain * rr;
}

void RoomSection::end() noexcept
{
    // ---- CLEAR: the wet parts fade out, then the delay's and the reverb's memory is gone
    if (clearing)
    {
        clearGain -= clearStep;
        if (clearGain <= 0.0f)
        {
            for (auto& t : tape) t.clear();
            room.clear();
            clearGain = 1.0f; inGain = 0.0f; clearing = false;
        }
    }
}

} // namespace wildband

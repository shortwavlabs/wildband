// A51, D7's first step: VOICE's arithmetic today (Engine.h at 4803334) against the forms the explicit-cable plan gives it
// (EXPLICIT-PATCHING.md §1), rows 1, 2, 3, 4, 6 and 9, ROOM off. Each old form is written as the engine writes it, one
// statement for one statement, so that the compiler contracts (fuses) the same expressions. A port is a float in memory,
// read back through the engine's sanitize() (gate 1). Build as the tests are: c++ -std=c++20 -O3 (Apple clang's default
// -ffp-contract=on). Output: per row, how many samples differ in value and in bits, and the largest difference.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>

static float sanitize (float x) { return std::isfinite (x) ? std::min (4.0f, std::max (-4.0f, x)) : 0.0f; }   // Engine.h
static volatile float port;      // a cable: the value leaves the expression it was made in
static float viaPort (float v) { port = v; return sanitize (port); }
static volatile float vOne = 1.0f, vZero = 0.0f, vHalf = 0.5f, vTrim = 1.39f;      // weights the engine holds at run time: not folded

struct Tally { const char* row; long n = 0, value = 0, bits = 0; double peak = 0, rel = 0; };
static void count (Tally& t, float a, float b)
{
    ++t.n;
    t.value += a != b;
    t.bits += std::memcmp (&a, &b, sizeof a) != 0;
    const double d = std::fabs ((double) a - (double) b);
    t.peak = std::max (t.peak, d);
    if (a != 0.0f) t.rel = std::max (t.rel, d / std::fabs ((double) a));
}
static void print (const Tally& t)
{
    std::printf ("%-44s %8ld samples, %7ld differ in value (%.2f %%), %7ld in bits, peak %.3g, peak relative %.3g\n",
                 t.row, t.n, t.value, 100.0 * t.value / t.n, t.bits, t.peak, t.rel);
}

int main()
{
    std::mt19937 r (51);
    std::uniform_real_distribution<float> s (-1.0f, 1.0f), u (0.0f, 1.0f);
    const long N = 1000000;
    Tally t1 { "1 VOICE IN (RADIO at 1, LOCAL at 0)" }, t2 { "2 LOOP's place, LEVEL random" },
          t3 { "3 KORUPT, e = 1, form in + e(y - in)" }, t3s { "3' KORUPT, e = 1, output y itself" },
          t3f { "3 KORUPT, e fading (0..1)" }, t4 { "4 DISSOLVE before, m = 1" }, t4h { "4 DISSOLVE half, m = 0.5" },
          t6 { "6 DISSOLVE instead, through m = 1's form" }, t9 { "9 wet and MIX, modes and MIX random" },
          t9e { "9 wet and MIX, ENGINE, MIX random" };
    for (long i = 0; i < N; ++i)
    {
        const float x = s (r), y = s (r), g = s (r), rl = s (r), ref = s (r), ll = s (r), loc = s (r);
        { // 1: f.xl = srcW[R] * wire.l[R] + srcW[L] * wire.l[L]; against the radio's port read by the next input
            const float wR = vOne, wL = vZero;
            float old = wR * x + wL * loc;
            count (t1, old, viaPort (x));
        }
        { // 2: f.xl += level * f.ll; against LOOP OUT (level * ll) summed at the next input with the excitation (RD7)
            const float level = u (r);
            float old = x; old += level * ll;
            const float out = level * ll;
            float l = viaPort (x); l += viaPort (out);
            count (t2, old, l);
        }
        { // 3: f.xl += w * (koruptY - f.xl); against KORUPT's MIXED output, in + e (y - in), read by the next input
            const float w = vOne;
            float old = x; old += w * (y - old);
            count (t3, old, viaPort (x + w * (y - x)));
            count (t3s, old, viaPort (y));
            const float e = u (r);
            float oldf = x; oldf += e * (y - oldf);
            count (t3f, oldf, viaPort (x + e * (y - x)));
        }
        { // 4: f.exL = f.xl + before * (f.dl - f.xl); against DISSOLVE's output in + m (g - in)
            for (const float m : { (float) vOne, (float) vHalf })
            {
                const float old = x + m * (g - x);
                count (m == 1.0f ? t4 : t4h, old, viaPort (x + m * (g - x)));
            }
        }
        { // 6: f.wetL = trim * ((1 - alone) * rl + alone * dl), alone 1; against VOICE WET's trim * ENGINE, ENGINE being
          // DISSOLVE's output in + 1 (g - in)
            const float trim = vTrim, alone = vOne, m = vOne;
            const float old = trim * ((1.0f - alone) * rl + alone * g);
            const float E = viaPort (x + m * (g - x));
            count (t6, old, trim * E);
        }
        { // 9: f.wetL = trim * ((1 - alone) * rl + alone * dl), alone 0;
          //    f.l = dry * xl + (1 - dry) * (1 - mix) * xl + mix * (engine * wetL + reference * refL)
          // against VOICE WET: W = engine * (trim * ENGINE) + reference * REFERENCE, then VOICE BLEND:
          //    out = dry * DRY + (1 - dry) * (1 - mix) * DRY + mix * WET
            for (const bool engineOnly : { false, true })
            {
                const float mix = u (r), trim = vOne, alone = vZero;
                float engine = u (r), dry = u (r), reference = u (r);
                if (engineOnly) { engine = vOne; dry = vZero; reference = vZero; }
                const float wet = trim * ((1.0f - alone) * rl + alone * g);
                const float old = dry * x + (1.0f - dry) * (1.0f - mix) * x + mix * (engine * wet + reference * ref);
                const float E = viaPort (rl), R = viaPort (ref);
                const float w2 = trim * E;
                const float W = engine * w2 + reference * R;
                const float D = viaPort (x), Wd = viaPort (W);
                const float out = dry * D + (1.0f - dry) * (1.0f - mix) * D + mix * Wd;
                count (engineOnly ? t9e : t9, old, out);
            }
        }
    }
    for (const auto* t : { &t1, &t2, &t3, &t3s, &t3f, &t4, &t4h, &t6, &t9, &t9e }) print (*t);
}

// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// P1-R acceptance gates that need no JUCE (docs/p1/RINGS-PRODUCTION-PLAN.md): RP-02 ... RP-07. ctest: wildband_rings_tests.
#include "../src/RingsVoice.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <pthread.h>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace wildband;
using Buf = std::vector<float>;

static int checks = 0, failures = 0;
static void check (bool ok, const std::string& what) { ++checks; failures += ! ok; std::printf ("  %s  %s\n", ok ? "pass" : "FAIL", what.c_str()); }

// ---- allocation on a given thread (malloc_logger, as in Tests.cpp)
using MallocLogger = void (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
extern "C" MallocLogger* malloc_logger;
static std::atomic<int> allocs { 0 };
static pthread_t watched;
static void countAllocs (uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) { if ((type & 2) != 0 && pthread_equal (pthread_self(), watched)) ++allocs; }

static Buf broadcastLike (size_t n, unsigned seed)       // bursts and gaps; what the string model's noise then colours
{
    Buf x (n);
    std::mt19937 g (seed);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    float lp = 0, env = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / 48000.0;
        const float gate = std::fmod (t, 0.45) < 0.28 ? 1.0f : 0.0f;
        env += (gate > env ? 0.004f : 0.0006f) * (gate - env);
        lp += 0.2f * (u (g) - lp);
        x[i] = env * (0.3f * (float) std::sin (2.0 * 3.14159265358979 * 110.0 * t) + 0.4f * lp);
    }
    return x;
}
static RingsVoice::Params stringParams (float note = 48.0f) { RingsVoice::Params p; p.model = RingsVoice::kString; p.note = note; p.structure = 0.95f; p.brightness = 0.6f; p.damping = 0.7f; p.position = 0.3f; return p; }
/** The 8 s the noise of a dispersive string shapes, in two channels one after the other. */
struct Run
{
    RingsVoice voice;
    RingsVoice::Params p = stringParams();
    Buf x = broadcastLike (48000 * 2, 1), y;
    size_t at = 0;
    Run (float note = 48.0f, unsigned seed = 1) { p.note = note; x = broadcastLike (48000 * 2, seed); voice.prepare (48000.0); y.reserve (2 * x.size()); }
    void step (size_t n) { for (size_t i = 0; i < n && at < x.size(); ++i, ++at) { float l, r; voice.process (x[at], l, r, p); y.push_back (l); y.push_back (r); } }
    bool done() const { return at >= x.size(); }
};
static Buf alone (float note = 48.0f, unsigned seed = 1) { Run r (note, seed); while (! r.done()) r.step (480); return r.y; }

static void randomState()      // RP-06, RP-07
{
    std::printf ("RP-06 random state\n");
    const auto a = alone (48.0f, 1), b = alone (55.0f, 2);
    check (a == alone (48.0f, 1), "a fresh instance is deterministic, whatever ran before it in the process");
    {
        Run r; while (! r.done()) r.step (480);
        r.voice.reset(); r.at = 0; r.y.clear(); while (! r.done()) r.step (480);
        check (r.y == a, "reset() restores the same stream");
    }
    {   // interleaved on one thread, at sizes that are not the block size
        Run r1 (48.0f, 1), r2 (55.0f, 2);
        while (! r1.done() || ! r2.done()) { r1.step (37); r2.step (101); }
        check (r1.y == a && r2.y == b, "two instances interleaved on one thread: each as if alone");
    }
    {   // concurrently
        Run r1 (48.0f, 1), r2 (55.0f, 2);
        std::thread t1 ([&] { while (! r1.done()) r1.step (64); }), t2 ([&] { while (! r2.done()) r2.step (64); });
        t1.join(); t2.join();
        check (r1.y == a && r2.y == b, "two instances on two threads at once: each as if alone");
    }
    {   // an instance moving between threads, each of which also runs another instance
        Run r1 (48.0f, 1), r2 (55.0f, 2);
        std::atomic<int> turn { 0 };
        auto worker = [&] (int me) { for (;;) { while (turn.load (std::memory_order_acquire) % 2 != me) { if (turn.load() < 0) return; std::this_thread::yield(); } if (turn.load() < 0) return;
            r1.step (113); r2.step (59); const bool end = r1.done() && r2.done(); turn.store (end ? -2 : turn.load() + 1, std::memory_order_release); if (end) return; } };
        std::thread t1 (worker, 0), t2 (worker, 1);
        t1.join(); t2.join();
        check (r1.y == a && r2.y == b, "an instance moved between threads mid-stream: as if it had stayed");
    }
    {   // the test can tell: the noise does shape this model's output
        Run other; other.voice.reset();
        Run mute; mute.p.structure = 0.5f; while (! mute.done()) mute.step (480);
        check (mute.y != a, "control: the output depends on the settings under which the noise is heard");
    }
    std::printf ("RP-07 first use on a fresh thread\n");
    {
        Run r; int during = -1;
        std::thread t ([&] { watched = pthread_self(); allocs = 0; malloc_logger = countAllocs; for (int i = 0; i < 200; ++i) { for (int k = 0; k < 24; ++k) { float l, q; r.voice.process (r.x[(size_t) (i * 24 + k)], l, q, r.p); } } malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (during == 0, "no allocation when a thread that never ran Rings processes an instance (" + std::to_string (during) + ")");
    }
    {
        int during = -1;
        std::thread t ([&] { watched = pthread_self(); allocs = 0; malloc_logger = countAllocs; { void* volatile q = std::malloc (64); std::free (q); } malloc_logger = nullptr; during = allocs.load(); });
        t.join();
        check (during == 1, "control: the counter sees an allocation on a fresh thread");
    }
    check (stmlib::Random::unbound_calls() == 0, "no draw was ever made outside a binding");
    {
        uint32_t w = stmlib::Random::kSeed, mine = stmlib::Random::kSeed; bool same = true;
        const stmlib::Random::Binding bind (&mine);
        for (int i = 0; i < 1000; ++i) { w = w * 1664525u + 1013904223u; same = same && stmlib::Random::GetWord() == w; uint32_t other = 7; { const stmlib::Random::Binding inner (&other); stmlib::Random::GetWord(); } }
        check (same, "upstream's generator and seed; an inner binding does not disturb the outer");
    }
}

int main()
{
    randomState();
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

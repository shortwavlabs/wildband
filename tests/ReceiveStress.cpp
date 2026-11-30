// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// ThreadSanitizer stress of ReceiverControl.h (docs/p1/PLUGIN-RECEIVE.md): audio, timer, restore and editor threads, 6 s.
// The header shares only atomics and a lock by construction, so the informative figure is the last one: how often a block
// saw a mapping OLDER than its epoch. Any argument swaps the steps of the restore (negative control: it must not be 0).
// Not part of the build:
//   clang++ -std=c++20 -O1 -g -fsanitize=thread tests/ReceiveStress.cpp -o /tmp/receive_stress && /tmp/receive_stress
#include "../src/ReceiverControl.h"
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
using namespace wildband;
int main (int argc, char**)
{
    const bool swapped = argc > 1;
    ReceiveRequests q; ReceiveMapping map; ReceiverControl control; std::mutex lock; std::atomic<bool> stop { false };
    const auto ccOf = [] (uint32_t epoch) { return 20 + (int) (epoch % 64); };
    map.restore (ccOf (0), -1);
    long blocks = 0, older = 0, taken = 0, restores = 0, published = 0;
    std::thread audio ([&] { while (! stop) {
        const auto e = q.beginBlock();
        const auto m = map.current();
        const auto e2 = q.beginBlock();
        const uint32_t ahead = (uint32_t) (m.cc - ccOf (e) + 128) % 64;       // the mapping may be newer than the epoch, never older
        if (e2 + 1 - e < 60 && ahead > e2 + 1 - e) ++older;
        q.publishBlock (e, (uint32_t) (blocks & 1), blocks % 97 == 0); ++blocks; published += blocks & 1; } });
    std::thread timer ([&] { while (! stop) { std::lock_guard<std::mutex> g (lock); const auto t = q.take(); taken += t.toggles; ReceiveRequests::applyTo (control, t); } });
    std::thread host ([&] { uint32_t e = 0; while (! stop) { std::lock_guard<std::mutex> g (lock); ++e;
        if (swapped) { q.discardToggles(); map.restore (ccOf (e), -1); } else { map.restore (ccOf (e), -1); q.discardToggles(); }
        control.revokeAll(); ++restores; } });
    std::thread editor ([&] { while (! stop) { { std::lock_guard<std::mutex> g (lock); (void) control.receiving (0); } std::this_thread::yield(); } });
    std::this_thread::sleep_for (std::chrono::seconds (6));
    stop = true; audio.join(); timer.join(); host.join(); editor.join();
    std::printf ("%s: blocks %ld, restores %ld, toggles published %ld taken %ld, block saw a mapping OLDER than its epoch: %ld\n", swapped ? "swapped (negative control)" : "production order", blocks, restores, published, taken, older);
    return 0;
}

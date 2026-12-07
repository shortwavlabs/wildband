# RT-08b's gain failures and the empty mixer channel: the experiment (A35)

**2026-12-07, at `f3a1997` (`p2/routing`), before the fix.** Development evidence. The held-out sets of A34 were spent at `4c68d34`; they are used here to diagnose, not to qualify, and their recorded failures stand ([RT-08-QUALIFY-2.txt](RT-08-QUALIFY-2.txt)).

## The hypothesis (A34, read from the code)

A mixer channel that has never held a cable keeps its alignment class, "not aligned" (A29: a channel with nothing in it keeps its own). The radio plugged into it therefore crosses over in 5 ms from the undelayed input to the aligned line, and is heard up to `late` samples early. In the replay, the cable has been there all along, so the channel is aligned from the start.

## Method

Two copies of `src/Engine.h`, outside the repository, compiled against the repository's unchanged `tests/RoutingTests.cpp` (included by a driver whose `main` replaces the suite's):

- **A**, the engine as it was, plus two read-only accessors in the probe section (the channel's alignment weight `alignW` and its `drain` count).
- **B**, the same, plus the proposed change: at the plan's adoption, a channel whose line is empty (`drain` at 0) takes its new class at once (`alignW = alignT`). The two copies differ in one line (Appendix 1).

For each set, KORUPT on and off, and each of `mixer.in_2` to `in_4` plugged, pulled and moved (RT-08's own graphs, renders and replay, `rt08Render`, copied with one addition: the weight recorded at every sample), the driver records the following (Appendix 2):

- RT-08b's measure: the largest excess of the transition's 10 ms envelope at the mix over the replay's.
- Every sample where the transition's mix differs from the replay's.
- The weight at the handover in both.

The sets are the development set (1 kHz at 0.5, LOCAL 330 Hz at 0.4, 48 kHz, 64-sample blocks) and A29's twelve held-out sets, which are spent.

## Results

- **A reproduces the five held-out gain failures to the third decimal:** 1.013, 0.509, 0.534, 0.666 and 0.631 dB, as recorded. `mixer.in_3` and `in_4` give the same figures as `in_2` (A34 printed the worst only). `late` is 102 samples at 44.1 kHz, 24 at 48 kHz and 208 at 96 kHz. So at 48 kHz the early copy is 0.5 ms ahead and stays under the bound, which is why no 48 kHz set failed.
- **The mechanism, observed:** at the handover the plugged channel's weight is 0.00 in the transition and 1.00 in the replay, in every plugged case. Its line was empty (`drain` 0).
- **Where the transition differs from its replay:** for every plugged case in A (78 of 78), and only between 5.00 and 10.42 ms after the handover. That is RD10's 5 ms fade before the plan is adopted, then the 5 ms crossover. Pulled and moved: no sample differs (156 of 156).
- **B, the counterfactual:** every plugged transition equals its replay at the mix, sample for sample (78 of 78), and RT-08b's excess is 0.000 dB in all 234 cases. Pulled and moved are the same in A and B, line for line (156 of 156).

**Conclusion:** the cause registered in A34 is confirmed by experiment. The five gain failures, and the three replays that differed from their transition, come from the empty channel's stale class alone.

## The regression tests, then the fix

RT-09 gained two checks at each rate (`tests/RoutingTests.cpp`, `draining()`, A35):

- The radio plugged into channel 3, never used, at 11 moments and blocks, must be exactly its input `late` samples later from its first sample.
- `rings.audio_out` plugged into channel 3 after its line has drained, at 8 moments: the radio exactly delayed before, `rings.audio_out` exactly at once after.

Before the fix (RED), all six checks failed and nothing else did (149 checks, 6 failed):

```
  FAIL  RT-09 44100 Hz: the radio plugged into channel 3 never used, at 11 moments and blocks: exactly delayed from its first sample in every one (11 not)
  FAIL  RT-09 44100 Hz: rings.audio_out plugged into channel 3 after its line drained, at 8 moments: the radio exactly delayed before, rings.audio_out exactly at once after, in every one (8 not)
  FAIL  RT-09 48000 Hz: the radio plugged into channel 3 never used, at 11 moments and blocks: exactly delayed from its first sample in every one (11 not)
  FAIL  RT-09 48000 Hz: rings.audio_out plugged into channel 3 after its line drained, at 8 moments: the radio exactly delayed before, rings.audio_out exactly at once after, in every one (8 not)
  FAIL  RT-09 96000 Hz: the radio plugged into channel 3 never used, at 11 moments and blocks: exactly delayed from its first sample in every one (11 not)
  FAIL  RT-09 96000 Hz: rings.audio_out plugged into channel 3 after its line drained, at 8 moments: the radio exactly delayed before, rings.audio_out exactly at once after, in every one (8 not)
```

After the fix (GREEN), 149 checks, 0 failed:

```
  pass  RT-09 44100 Hz: the radio plugged into channel 3 never used, at 11 moments and blocks: exactly delayed from its first sample in every one (0 not)
  pass  RT-09 44100 Hz: rings.audio_out plugged into channel 3 after its line drained, at 8 moments: the radio exactly delayed before, rings.audio_out exactly at once after, in every one (0 not)
  pass  RT-09 48000 Hz: the radio plugged into channel 3 never used, at 11 moments and blocks: exactly delayed from its first sample in every one (0 not)
  pass  RT-09 48000 Hz: rings.audio_out plugged into channel 3 after its line drained, at 8 moments: the radio exactly delayed before, rings.audio_out exactly at once after, in every one (0 not)
  pass  RT-09 96000 Hz: the radio plugged into channel 3 never used, at 11 moments and blocks: exactly delayed from its first sample in every one (0 not)
  pass  RT-09 96000 Hz: rings.audio_out plugged into channel 3 after its line drained, at 8 moments: the radio exactly delayed before, rings.audio_out exactly at once after, in every one (0 not)
```

The development replays: 33 of 33 now equal their transitions at the mix (30 of 33 before; the others were `mixer.in_2` to `in_4` plugged). RT-08c's development series moved by 0.01 dB in two RMS cycles (that test also plugs into the mixer's channels). Nothing else in the routing suite's output changed. The full ctest suite: 16 of 16.

## Appendix 1: the two engine copies

```diff
 1167c1167
 <             for (int ch = 0; ch < kNumChannels; ++ch) if (ch == 0 || live.source[kMixerIn1 + ch - kFirstInput][0] >= 0) alignT[ch] = a[(size_t) ch] ? 1.0f : 0.0f;
 ---
 >             for (int ch = 0; ch < kNumChannels; ++ch) if (ch == 0 || live.source[kMixerIn1 + ch - kFirstInput][0] >= 0) { alignT[ch] = a[(size_t) ch] ? 1.0f : 0.0f; if (ch > 0 && drain[ch] == 0) alignW[ch] = alignT[ch]; }
```

The accessors added to both (probe section only):

```cpp
    float probeAlignW (int ch) const noexcept { return alignW[ch]; }
    int probeDrain (int ch) const noexcept { return drain[ch]; }
```

## Appendix 2: the driver

Built like `wildband_routing_tests` (the same flags, `libwildband_rings.a` and `libwildband_space.a`), with the engine copy as `src/Engine.h` beside a copy of `tests/` from `f3a1997`.

```cpp
// Scratch experiment (not in the repository): does the empty mixer channel's stale alignment class explain RT-08b's gain
// failures? The held-out sets of A34 are spent, used here as development evidence only.
#define main routing_main
#include "RoutingTests.cpp"
#undef main
// rt08Render, with the alignment weight of channel `ch` recorded at every sample (the copy's only addition)
static Rt08Trace render2 (const Rt08Set& s, bool korupt, int input, const Graph& from, const Graph& to, const Graph* then,
                          size_t n, size_t h, size_t h2, const Buf& radio, const Buf& local, const std::array<Buf, 2>* replay, int ch, std::vector<float>& w, std::vector<int>& dr)
{
    Engine e;
    e.prepare (s.fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.korupt = korupt ? 1 : 0; c.dissolve = 2; c.space = 1;
    Rt08Trace t;
    for (auto* b : { &t.in, &t.mix, &t.out }) for (auto& x : *b) x.assign (n, 0.0f);
    w.assign (n, -1.0f); dr.assign (n, -1);
    size_t k = 0;
    e.eachSample = [&] (const Engine& en) { for (int sd = 0; sd < 2; ++sd) { t.in[(size_t) sd][k] = en.heard (input, sd); t.mix[(size_t) sd][k] = en.output (kMixerMixOut, sd); } w[k] = en.probeAlignW (ch); dr[k] = en.probeDrain (ch); ++k; };
    if (replay != nullptr) e.replace = [&] (int in, float& l, float& r) { if (in == input) { l = (*replay)[0][k]; r = (*replay)[1][k]; } };
    const RoutingPlan pCommon = RoutingPlan::fromGraph (noControl()), pFrom = RoutingPlan::fromGraph (from), pTo = RoutingPlan::fromGraph (to),
                      pThen = RoutingPlan::fromGraph (then ? *then : to);
    const size_t warm = (size_t) s.fs, press1 = (size_t) (s.fs / 6.0);
    for (size_t i = 0; i < n;)
    {
        size_t end = std::min (n, (i / s.block + 1) * s.block);
        if (then != nullptr && replay == nullptr && i < h2) end = std::min (end, h2);
        c.plan = i < warm ? pCommon : (replay != nullptr || i < h) ? pFrom : (then != nullptr && i >= h2) ? pThen : pTo;
        for (const size_t p : { press1, warm }) if (p >= i && p < end) ++c.la[kLoopCapture];
        e.process (&radio[i], &radio[i], &local[i], &t.out[0][i], &t.out[1][i], (int) (end - i), c);
        i = end;
    }
    return t;
}
int main()
{
    struct Timing { const char* name; size_t block, offset; double second; };
    std::vector<Rt08Set> sets;
    sets.push_back ({ "dev 48k/64", 48000.0, 64, 0, 0.0, sine (1000.0, 0.5), sine (330.0, 0.4) });
    const std::pair<const char*, std::function<float (double)>> radios[] = {
        { "199 Hz at 0.7", sine (199.0, 0.7) }, { "3.31 kHz at 0.2", sine (3310.0, 0.2) },
        { "587 Hz and 1.73 kHz at 0.35", [] (double t) { return sine (587.0, 0.35) (t) + sine (1730.0, 0.35) (t); } } };
    const Timing timings[] = { { "1/11", 1, 11, 0.0 }, { "29/3001", 29, 3001, 0.0 }, { "256, 2nd 3 ms", 256, 0, 0.003 }, { "1024, 2nd 7.5 ms", 1024, 0, 0.0075 } };
    const double rates[] = { 44100.0, 48000.0, 96000.0 };
    int k = 0;
    for (const auto& rad : radios) for (const auto& tm : timings)
    {
        const double fs = rates[k % 3];
        sets.push_back ({ std::string ("spent ") + std::to_string (k) + ": " + rad.first + ", " + (fs == 44100.0 ? "44.1" : fs == 48000.0 ? "48" : "96") + " kHz, " + tm.name, fs, tm.block, tm.offset, tm.second, rad.second, sine (277.0, 0.45) });
        ++k;
    }
    for (const auto& s : sets)
    {
        const double fs = s.fs;
        const size_t h = handover (s), h2 = secondChange (s, h), span = (size_t) fs, n = std::max (h, h2) + span + 64;
        Buf radio (n), local (n);
        for (size_t i = 0; i < n; ++i) { radio[i] = s.radio ((double) i / fs); local[i] = s.local ((double) i / fs); }
        for (const bool korupt : { true, false })
            for (int in = kMixerIn2; in <= kMixerIn4; ++in)
            {
                const int ch = in - kMixerIn1;
                Graph g0 = noControl();
                g0.disconnect (kRadioAudioOut, in);
                Graph g1 = g0, g2 = g0;
                g1.connect (kRadioAudioOut, in);
                g2.connect (kLocalAudioOut, in);
                const bool two = h2 > 0;
                struct Change { const char* name; const Graph *from, *to, *then; };
                const Change changes[] = { { "plugged", &g0, &g1, two ? &g2 : nullptr }, { "pulled", &g1, &g0, two ? &g2 : nullptr }, { "moved", &g1, &g2, two ? &g0 : nullptr } };
                for (const auto& c : changes)
                {
                    std::vector<float> wy, wr; std::vector<int> dy, dq;
                    const auto y = render2 (s, korupt, in, *c.from, *c.to, c.then, n, h, h2, radio, local, nullptr, ch, wy, dy);
                    const auto rp = render2 (s, korupt, in, g1, g1, nullptr, n, h, h2, radio, local, &y.in, ch, wr, dq);
                    double db = -1.0e9; long first = -1, last = -1; float most = 0;
                    for (int sd = 0; sd < 2; ++sd)
                    {
                        db = std::max (db, envelopeExcess (y.mix[(size_t) sd], rp.mix[(size_t) sd], h, span, fs));
                        for (size_t i = 0; i < n; ++i) if (y.mix[(size_t) sd][i] != rp.mix[(size_t) sd][i])
                        { const long r = (long) i - (long) h; if (first < 0 || r < first) first = r; last = std::max (last, r); most = std::max (most, std::abs (y.mix[(size_t) sd][i] - rp.mix[(size_t) sd][i])); }
                    }
                    Engine probe; probe.prepare (fs);
                    std::printf ("%-52s K%-3s %s %-7s late %3d | excess %+7.3f dB | mix differs %s [%ld, %ld] (%.2f..%.2f ms) max %.4f | alignW at h-1/h/h+%d: transition %.2f/%.2f/%.2f replay %.2f/%.2f/%.2f, drain at h-1 %d\n",
                                 s.name.c_str(), korupt ? "on" : "off", ports[in].id, c.name, probe.latency(), db, first < 0 ? "nowhere" : "in", first, last,
                                 1000.0 * (double) first / fs, 1000.0 * (double) last / fs, (double) most, probe.latency(),
                                 (double) wy[h - 1], (double) wy[h], (double) wy[h + (size_t) probe.latency()], (double) wr[h - 1], (double) wr[h], (double) wr[h + (size_t) probe.latency()], dy[h - 1]);
                }
            }
    }
    return 0;
}
```

## Appendix 3: A, the plugged cases (the other 156 lines: "mix differs nowhere", the same in B)

```
dev 48k/64                                           Kon  mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs in [256, 495] (5.33..10.31 ms) max 0.2242 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
dev 48k/64                                           Kon  mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs in [256, 495] (5.33..10.31 ms) max 0.2242 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
dev 48k/64                                           Kon  mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs in [256, 495] (5.33..10.31 ms) max 0.2242 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
dev 48k/64                                           Koff mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs in [256, 495] (5.33..10.31 ms) max 0.2242 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
dev 48k/64                                           Koff mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs in [256, 495] (5.33..10.31 ms) max 0.2242 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
dev 48k/64                                           Koff mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs in [256, 495] (5.33..10.31 ms) max 0.2242 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 0: 199 Hz at 0.7, 44.1 kHz, 1/11               Kon  mixer.in_2 plugged late 102 | excess  +1.013 dB | mix differs in [229, 448] (5.19..10.16 ms) max 0.1995 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 0: 199 Hz at 0.7, 44.1 kHz, 1/11               Kon  mixer.in_3 plugged late 102 | excess  +1.013 dB | mix differs in [229, 448] (5.19..10.16 ms) max 0.1995 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 0: 199 Hz at 0.7, 44.1 kHz, 1/11               Kon  mixer.in_4 plugged late 102 | excess  +1.013 dB | mix differs in [229, 448] (5.19..10.16 ms) max 0.1995 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 0: 199 Hz at 0.7, 44.1 kHz, 1/11               Koff mixer.in_2 plugged late 102 | excess  +0.000 dB | mix differs in [229, 448] (5.19..10.16 ms) max 0.1995 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 0: 199 Hz at 0.7, 44.1 kHz, 1/11               Koff mixer.in_3 plugged late 102 | excess  +0.000 dB | mix differs in [229, 448] (5.19..10.16 ms) max 0.1995 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 0: 199 Hz at 0.7, 44.1 kHz, 1/11               Koff mixer.in_4 plugged late 102 | excess  +0.000 dB | mix differs in [229, 448] (5.19..10.16 ms) max 0.1995 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 1: 199 Hz at 0.7, 48 kHz, 29/3001              Kon  mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs in [257, 496] (5.35..10.33 ms) max 0.1024 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 1: 199 Hz at 0.7, 48 kHz, 29/3001              Kon  mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs in [257, 496] (5.35..10.33 ms) max 0.1024 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 1: 199 Hz at 0.7, 48 kHz, 29/3001              Kon  mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs in [257, 496] (5.35..10.33 ms) max 0.1024 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 1: 199 Hz at 0.7, 48 kHz, 29/3001              Koff mixer.in_2 plugged late  24 | excess  +0.287 dB | mix differs in [257, 496] (5.35..10.33 ms) max 0.1024 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 1: 199 Hz at 0.7, 48 kHz, 29/3001              Koff mixer.in_3 plugged late  24 | excess  +0.287 dB | mix differs in [257, 496] (5.35..10.33 ms) max 0.1024 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 1: 199 Hz at 0.7, 48 kHz, 29/3001              Koff mixer.in_4 plugged late  24 | excess  +0.287 dB | mix differs in [257, 496] (5.35..10.33 ms) max 0.1024 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 2: 199 Hz at 0.7, 96 kHz, 256, 2nd 3 ms        Kon  mixer.in_2 plugged late 208 | excess  +0.000 dB | mix differs in [480, 958] (5.00..9.98 ms) max 0.1197 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 2: 199 Hz at 0.7, 96 kHz, 256, 2nd 3 ms        Kon  mixer.in_3 plugged late 208 | excess  +0.000 dB | mix differs in [480, 958] (5.00..9.98 ms) max 0.1197 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 2: 199 Hz at 0.7, 96 kHz, 256, 2nd 3 ms        Kon  mixer.in_4 plugged late 208 | excess  +0.000 dB | mix differs in [480, 958] (5.00..9.98 ms) max 0.1197 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 2: 199 Hz at 0.7, 96 kHz, 256, 2nd 3 ms        Koff mixer.in_2 plugged late 208 | excess  +0.509 dB | mix differs in [480, 958] (5.00..9.98 ms) max 0.1197 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 2: 199 Hz at 0.7, 96 kHz, 256, 2nd 3 ms        Koff mixer.in_3 plugged late 208 | excess  +0.509 dB | mix differs in [480, 958] (5.00..9.98 ms) max 0.1197 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 2: 199 Hz at 0.7, 96 kHz, 256, 2nd 3 ms        Koff mixer.in_4 plugged late 208 | excess  +0.509 dB | mix differs in [480, 958] (5.00..9.98 ms) max 0.1197 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 3: 199 Hz at 0.7, 44.1 kHz, 1024, 2nd 7.5 ms   Kon  mixer.in_2 plugged late 102 | excess  +0.534 dB | mix differs in [224, 443] (5.08..10.05 ms) max 0.1687 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 3: 199 Hz at 0.7, 44.1 kHz, 1024, 2nd 7.5 ms   Kon  mixer.in_3 plugged late 102 | excess  +0.534 dB | mix differs in [224, 443] (5.08..10.05 ms) max 0.1687 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 3: 199 Hz at 0.7, 44.1 kHz, 1024, 2nd 7.5 ms   Kon  mixer.in_4 plugged late 102 | excess  +0.534 dB | mix differs in [224, 443] (5.08..10.05 ms) max 0.1687 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 3: 199 Hz at 0.7, 44.1 kHz, 1024, 2nd 7.5 ms   Koff mixer.in_2 plugged late 102 | excess  +0.000 dB | mix differs in [224, 443] (5.08..10.05 ms) max 0.1687 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 3: 199 Hz at 0.7, 44.1 kHz, 1024, 2nd 7.5 ms   Koff mixer.in_3 plugged late 102 | excess  +0.000 dB | mix differs in [224, 443] (5.08..10.05 ms) max 0.1687 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 3: 199 Hz at 0.7, 44.1 kHz, 1024, 2nd 7.5 ms   Koff mixer.in_4 plugged late 102 | excess  +0.000 dB | mix differs in [224, 443] (5.08..10.05 ms) max 0.1687 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 4: 3.31 kHz at 0.2, 48 kHz, 1/11               Kon  mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs in [261, 500] (5.44..10.42 ms) max 0.0797 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 4: 3.31 kHz at 0.2, 48 kHz, 1/11               Kon  mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs in [261, 500] (5.44..10.42 ms) max 0.0797 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 4: 3.31 kHz at 0.2, 48 kHz, 1/11               Kon  mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs in [261, 500] (5.44..10.42 ms) max 0.0797 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 4: 3.31 kHz at 0.2, 48 kHz, 1/11               Koff mixer.in_2 plugged late  24 | excess  +0.179 dB | mix differs in [261, 500] (5.44..10.42 ms) max 0.0797 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 4: 3.31 kHz at 0.2, 48 kHz, 1/11               Koff mixer.in_3 plugged late  24 | excess  +0.179 dB | mix differs in [261, 500] (5.44..10.42 ms) max 0.0797 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 4: 3.31 kHz at 0.2, 48 kHz, 1/11               Koff mixer.in_4 plugged late  24 | excess  +0.179 dB | mix differs in [261, 500] (5.44..10.42 ms) max 0.0797 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 5: 3.31 kHz at 0.2, 96 kHz, 29/3001            Kon  mixer.in_2 plugged late 208 | excess  +0.169 dB | mix differs in [487, 965] (5.07..10.05 ms) max 0.0487 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 5: 3.31 kHz at 0.2, 96 kHz, 29/3001            Kon  mixer.in_3 plugged late 208 | excess  +0.169 dB | mix differs in [487, 965] (5.07..10.05 ms) max 0.0487 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 5: 3.31 kHz at 0.2, 96 kHz, 29/3001            Kon  mixer.in_4 plugged late 208 | excess  +0.169 dB | mix differs in [487, 965] (5.07..10.05 ms) max 0.0487 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 5: 3.31 kHz at 0.2, 96 kHz, 29/3001            Koff mixer.in_2 plugged late 208 | excess  +0.666 dB | mix differs in [487, 965] (5.07..10.05 ms) max 0.0487 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 5: 3.31 kHz at 0.2, 96 kHz, 29/3001            Koff mixer.in_3 plugged late 208 | excess  +0.666 dB | mix differs in [487, 965] (5.07..10.05 ms) max 0.0487 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 5: 3.31 kHz at 0.2, 96 kHz, 29/3001            Koff mixer.in_4 plugged late 208 | excess  +0.666 dB | mix differs in [487, 965] (5.07..10.05 ms) max 0.0487 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 6: 3.31 kHz at 0.2, 44.1 kHz, 256, 2nd 3 ms    Kon  mixer.in_2 plugged late 102 | excess  +0.043 dB | mix differs in [224, 443] (5.08..10.05 ms) max 0.1229 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 6: 3.31 kHz at 0.2, 44.1 kHz, 256, 2nd 3 ms    Kon  mixer.in_3 plugged late 102 | excess  +0.043 dB | mix differs in [224, 443] (5.08..10.05 ms) max 0.1229 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 6: 3.31 kHz at 0.2, 44.1 kHz, 256, 2nd 3 ms    Kon  mixer.in_4 plugged late 102 | excess  +0.043 dB | mix differs in [224, 443] (5.08..10.05 ms) max 0.1229 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 6: 3.31 kHz at 0.2, 44.1 kHz, 256, 2nd 3 ms    Koff mixer.in_2 plugged late 102 | excess  +0.164 dB | mix differs in [224, 443] (5.08..10.05 ms) max 0.1229 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 6: 3.31 kHz at 0.2, 44.1 kHz, 256, 2nd 3 ms    Koff mixer.in_3 plugged late 102 | excess  +0.164 dB | mix differs in [224, 443] (5.08..10.05 ms) max 0.1229 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 6: 3.31 kHz at 0.2, 44.1 kHz, 256, 2nd 3 ms    Koff mixer.in_4 plugged late 102 | excess  +0.164 dB | mix differs in [224, 443] (5.08..10.05 ms) max 0.1229 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 7: 3.31 kHz at 0.2, 48 kHz, 1024, 2nd 7.5 ms   Kon  mixer.in_2 plugged late  24 | excess  +0.030 dB | mix differs in [256, 494] (5.33..10.29 ms) max 0.0770 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 7: 3.31 kHz at 0.2, 48 kHz, 1024, 2nd 7.5 ms   Kon  mixer.in_3 plugged late  24 | excess  +0.030 dB | mix differs in [256, 494] (5.33..10.29 ms) max 0.0770 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 7: 3.31 kHz at 0.2, 48 kHz, 1024, 2nd 7.5 ms   Kon  mixer.in_4 plugged late  24 | excess  +0.030 dB | mix differs in [256, 494] (5.33..10.29 ms) max 0.0770 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 7: 3.31 kHz at 0.2, 48 kHz, 1024, 2nd 7.5 ms   Koff mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs in [256, 494] (5.33..10.29 ms) max 0.0770 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 7: 3.31 kHz at 0.2, 48 kHz, 1024, 2nd 7.5 ms   Koff mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs in [256, 494] (5.33..10.29 ms) max 0.0770 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 7: 3.31 kHz at 0.2, 48 kHz, 1024, 2nd 7.5 ms   Koff mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs in [256, 494] (5.33..10.29 ms) max 0.0770 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 8: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1/11   Kon  mixer.in_2 plugged late 208 | excess  +0.631 dB | mix differs in [485, 963] (5.05..10.03 ms) max 0.1631 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 8: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1/11   Kon  mixer.in_3 plugged late 208 | excess  +0.631 dB | mix differs in [485, 963] (5.05..10.03 ms) max 0.1631 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 8: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1/11   Kon  mixer.in_4 plugged late 208 | excess  +0.631 dB | mix differs in [485, 963] (5.05..10.03 ms) max 0.1631 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 8: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1/11   Koff mixer.in_2 plugged late 208 | excess  +0.000 dB | mix differs in [485, 963] (5.05..10.03 ms) max 0.1631 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 8: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1/11   Koff mixer.in_3 plugged late 208 | excess  +0.000 dB | mix differs in [485, 963] (5.05..10.03 ms) max 0.1631 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 8: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1/11   Koff mixer.in_4 plugged late 208 | excess  +0.000 dB | mix differs in [485, 963] (5.05..10.03 ms) max 0.1631 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 9: 587 Hz and 1.73 kHz at 0.35, 44.1 kHz, 29/3001 Kon  mixer.in_2 plugged late 102 | excess  +0.476 dB | mix differs in [227, 446] (5.15..10.11 ms) max 0.1506 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 9: 587 Hz and 1.73 kHz at 0.35, 44.1 kHz, 29/3001 Kon  mixer.in_3 plugged late 102 | excess  +0.476 dB | mix differs in [227, 446] (5.15..10.11 ms) max 0.1506 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 9: 587 Hz and 1.73 kHz at 0.35, 44.1 kHz, 29/3001 Kon  mixer.in_4 plugged late 102 | excess  +0.476 dB | mix differs in [227, 446] (5.15..10.11 ms) max 0.1506 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 9: 587 Hz and 1.73 kHz at 0.35, 44.1 kHz, 29/3001 Koff mixer.in_2 plugged late 102 | excess  +0.096 dB | mix differs in [227, 446] (5.15..10.11 ms) max 0.1506 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 9: 587 Hz and 1.73 kHz at 0.35, 44.1 kHz, 29/3001 Koff mixer.in_3 plugged late 102 | excess  +0.096 dB | mix differs in [227, 446] (5.15..10.11 ms) max 0.1506 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 9: 587 Hz and 1.73 kHz at 0.35, 44.1 kHz, 29/3001 Koff mixer.in_4 plugged late 102 | excess  +0.096 dB | mix differs in [227, 446] (5.15..10.11 ms) max 0.1506 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 10: 587 Hz and 1.73 kHz at 0.35, 48 kHz, 256, 2nd 3 ms Kon  mixer.in_2 plugged late  24 | excess  +0.110 dB | mix differs in [256, 495] (5.33..10.31 ms) max 0.0829 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 10: 587 Hz and 1.73 kHz at 0.35, 48 kHz, 256, 2nd 3 ms Kon  mixer.in_3 plugged late  24 | excess  +0.110 dB | mix differs in [256, 495] (5.33..10.31 ms) max 0.0829 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 10: 587 Hz and 1.73 kHz at 0.35, 48 kHz, 256, 2nd 3 ms Kon  mixer.in_4 plugged late  24 | excess  +0.110 dB | mix differs in [256, 495] (5.33..10.31 ms) max 0.0829 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 10: 587 Hz and 1.73 kHz at 0.35, 48 kHz, 256, 2nd 3 ms Koff mixer.in_2 plugged late  24 | excess  +0.064 dB | mix differs in [256, 495] (5.33..10.31 ms) max 0.0829 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 10: 587 Hz and 1.73 kHz at 0.35, 48 kHz, 256, 2nd 3 ms Koff mixer.in_3 plugged late  24 | excess  +0.064 dB | mix differs in [256, 495] (5.33..10.31 ms) max 0.0829 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 10: 587 Hz and 1.73 kHz at 0.35, 48 kHz, 256, 2nd 3 ms Koff mixer.in_4 plugged late  24 | excess  +0.064 dB | mix differs in [256, 495] (5.33..10.31 ms) max 0.0829 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 11: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1024, 2nd 7.5 ms Kon  mixer.in_2 plugged late 208 | excess  +0.298 dB | mix differs in [480, 958] (5.00..9.98 ms) max 0.1450 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 11: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1024, 2nd 7.5 ms Kon  mixer.in_3 plugged late 208 | excess  +0.298 dB | mix differs in [480, 958] (5.00..9.98 ms) max 0.1450 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 11: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1024, 2nd 7.5 ms Kon  mixer.in_4 plugged late 208 | excess  +0.298 dB | mix differs in [480, 958] (5.00..9.98 ms) max 0.1450 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 11: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1024, 2nd 7.5 ms Koff mixer.in_2 plugged late 208 | excess  +0.192 dB | mix differs in [480, 958] (5.00..9.98 ms) max 0.1450 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 11: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1024, 2nd 7.5 ms Koff mixer.in_3 plugged late 208 | excess  +0.192 dB | mix differs in [480, 958] (5.00..9.98 ms) max 0.1450 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 11: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1024, 2nd 7.5 ms Koff mixer.in_4 plugged late 208 | excess  +0.192 dB | mix differs in [480, 958] (5.00..9.98 ms) max 0.1450 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
```

## Appendix 4: B, the plugged cases

```
dev 48k/64                                           Kon  mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
dev 48k/64                                           Kon  mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
dev 48k/64                                           Kon  mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
dev 48k/64                                           Koff mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
dev 48k/64                                           Koff mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
dev 48k/64                                           Koff mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 0: 199 Hz at 0.7, 44.1 kHz, 1/11               Kon  mixer.in_2 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 0: 199 Hz at 0.7, 44.1 kHz, 1/11               Kon  mixer.in_3 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 0: 199 Hz at 0.7, 44.1 kHz, 1/11               Kon  mixer.in_4 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 0: 199 Hz at 0.7, 44.1 kHz, 1/11               Koff mixer.in_2 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 0: 199 Hz at 0.7, 44.1 kHz, 1/11               Koff mixer.in_3 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 0: 199 Hz at 0.7, 44.1 kHz, 1/11               Koff mixer.in_4 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 1: 199 Hz at 0.7, 48 kHz, 29/3001              Kon  mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 1: 199 Hz at 0.7, 48 kHz, 29/3001              Kon  mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 1: 199 Hz at 0.7, 48 kHz, 29/3001              Kon  mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 1: 199 Hz at 0.7, 48 kHz, 29/3001              Koff mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 1: 199 Hz at 0.7, 48 kHz, 29/3001              Koff mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 1: 199 Hz at 0.7, 48 kHz, 29/3001              Koff mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 2: 199 Hz at 0.7, 96 kHz, 256, 2nd 3 ms        Kon  mixer.in_2 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 2: 199 Hz at 0.7, 96 kHz, 256, 2nd 3 ms        Kon  mixer.in_3 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 2: 199 Hz at 0.7, 96 kHz, 256, 2nd 3 ms        Kon  mixer.in_4 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 2: 199 Hz at 0.7, 96 kHz, 256, 2nd 3 ms        Koff mixer.in_2 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 2: 199 Hz at 0.7, 96 kHz, 256, 2nd 3 ms        Koff mixer.in_3 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 2: 199 Hz at 0.7, 96 kHz, 256, 2nd 3 ms        Koff mixer.in_4 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 3: 199 Hz at 0.7, 44.1 kHz, 1024, 2nd 7.5 ms   Kon  mixer.in_2 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 3: 199 Hz at 0.7, 44.1 kHz, 1024, 2nd 7.5 ms   Kon  mixer.in_3 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 3: 199 Hz at 0.7, 44.1 kHz, 1024, 2nd 7.5 ms   Kon  mixer.in_4 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 3: 199 Hz at 0.7, 44.1 kHz, 1024, 2nd 7.5 ms   Koff mixer.in_2 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 3: 199 Hz at 0.7, 44.1 kHz, 1024, 2nd 7.5 ms   Koff mixer.in_3 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 3: 199 Hz at 0.7, 44.1 kHz, 1024, 2nd 7.5 ms   Koff mixer.in_4 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 4: 3.31 kHz at 0.2, 48 kHz, 1/11               Kon  mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 4: 3.31 kHz at 0.2, 48 kHz, 1/11               Kon  mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 4: 3.31 kHz at 0.2, 48 kHz, 1/11               Kon  mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 4: 3.31 kHz at 0.2, 48 kHz, 1/11               Koff mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 4: 3.31 kHz at 0.2, 48 kHz, 1/11               Koff mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 4: 3.31 kHz at 0.2, 48 kHz, 1/11               Koff mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 5: 3.31 kHz at 0.2, 96 kHz, 29/3001            Kon  mixer.in_2 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 5: 3.31 kHz at 0.2, 96 kHz, 29/3001            Kon  mixer.in_3 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 5: 3.31 kHz at 0.2, 96 kHz, 29/3001            Kon  mixer.in_4 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 5: 3.31 kHz at 0.2, 96 kHz, 29/3001            Koff mixer.in_2 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 5: 3.31 kHz at 0.2, 96 kHz, 29/3001            Koff mixer.in_3 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 5: 3.31 kHz at 0.2, 96 kHz, 29/3001            Koff mixer.in_4 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 6: 3.31 kHz at 0.2, 44.1 kHz, 256, 2nd 3 ms    Kon  mixer.in_2 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 6: 3.31 kHz at 0.2, 44.1 kHz, 256, 2nd 3 ms    Kon  mixer.in_3 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 6: 3.31 kHz at 0.2, 44.1 kHz, 256, 2nd 3 ms    Kon  mixer.in_4 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 6: 3.31 kHz at 0.2, 44.1 kHz, 256, 2nd 3 ms    Koff mixer.in_2 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 6: 3.31 kHz at 0.2, 44.1 kHz, 256, 2nd 3 ms    Koff mixer.in_3 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 6: 3.31 kHz at 0.2, 44.1 kHz, 256, 2nd 3 ms    Koff mixer.in_4 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 7: 3.31 kHz at 0.2, 48 kHz, 1024, 2nd 7.5 ms   Kon  mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 7: 3.31 kHz at 0.2, 48 kHz, 1024, 2nd 7.5 ms   Kon  mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 7: 3.31 kHz at 0.2, 48 kHz, 1024, 2nd 7.5 ms   Kon  mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 7: 3.31 kHz at 0.2, 48 kHz, 1024, 2nd 7.5 ms   Koff mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 7: 3.31 kHz at 0.2, 48 kHz, 1024, 2nd 7.5 ms   Koff mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 7: 3.31 kHz at 0.2, 48 kHz, 1024, 2nd 7.5 ms   Koff mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 8: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1/11   Kon  mixer.in_2 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 8: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1/11   Kon  mixer.in_3 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 8: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1/11   Kon  mixer.in_4 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 8: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1/11   Koff mixer.in_2 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 8: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1/11   Koff mixer.in_3 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 8: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1/11   Koff mixer.in_4 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 9: 587 Hz and 1.73 kHz at 0.35, 44.1 kHz, 29/3001 Kon  mixer.in_2 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 9: 587 Hz and 1.73 kHz at 0.35, 44.1 kHz, 29/3001 Kon  mixer.in_3 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 9: 587 Hz and 1.73 kHz at 0.35, 44.1 kHz, 29/3001 Kon  mixer.in_4 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 9: 587 Hz and 1.73 kHz at 0.35, 44.1 kHz, 29/3001 Koff mixer.in_2 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 9: 587 Hz and 1.73 kHz at 0.35, 44.1 kHz, 29/3001 Koff mixer.in_3 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 9: 587 Hz and 1.73 kHz at 0.35, 44.1 kHz, 29/3001 Koff mixer.in_4 plugged late 102 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+102: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 10: 587 Hz and 1.73 kHz at 0.35, 48 kHz, 256, 2nd 3 ms Kon  mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 10: 587 Hz and 1.73 kHz at 0.35, 48 kHz, 256, 2nd 3 ms Kon  mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 10: 587 Hz and 1.73 kHz at 0.35, 48 kHz, 256, 2nd 3 ms Kon  mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 10: 587 Hz and 1.73 kHz at 0.35, 48 kHz, 256, 2nd 3 ms Koff mixer.in_2 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 10: 587 Hz and 1.73 kHz at 0.35, 48 kHz, 256, 2nd 3 ms Koff mixer.in_3 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 10: 587 Hz and 1.73 kHz at 0.35, 48 kHz, 256, 2nd 3 ms Koff mixer.in_4 plugged late  24 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.02..-0.02 ms) max 0.0000 | alignW at h-1/h/h+24: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 11: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1024, 2nd 7.5 ms Kon  mixer.in_2 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 11: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1024, 2nd 7.5 ms Kon  mixer.in_3 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 11: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1024, 2nd 7.5 ms Kon  mixer.in_4 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 11: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1024, 2nd 7.5 ms Koff mixer.in_2 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 11: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1024, 2nd 7.5 ms Koff mixer.in_3 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
spent 11: 587 Hz and 1.73 kHz at 0.35, 96 kHz, 1024, 2nd 7.5 ms Koff mixer.in_4 plugged late 208 | excess  +0.000 dB | mix differs nowhere [-1, -1] (-0.01..-0.01 ms) max 0.0000 | alignW at h-1/h/h+208: transition 0.00/0.00/0.00 replay 1.00/1.00/1.00, drain at h-1 0
```

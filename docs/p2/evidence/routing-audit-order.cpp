// The routing audit's order experiment (docs/p2/ARCHITECTURE-AUDIT.md, section 3.3), kept as evidence; not built by CMake.
// Built from the checkout's root, against build/'s libraries:
//   c++ -O3 -DNDEBUG -std=gnu++20 -arch arm64 -mmacosx-version-min=12.0 -Wall -Wextra -DTEST \
//     -DWILDBAND_FIXTURES=\"$PWD/tests/fixtures\" -I src -I tests -isystem third_party/overrides \
//     -isystem build/_deps/eurorack-src docs/p2/evidence/routing-audit-order.cpp -o order \
//     build/libwildband_rings.a build/libwildband_space.a
// Does the engine's output depend on anything but the plan's declared edges? Each patch is rendered with the plan's own order, then with random orders consistent with every edge
// RoutingPlan::forEachEdge reports (late edges impose no order, as in fromGraph). Every audio output and the master are
// compared sample for sample.
#define WILDBAND_ENGINE_PROBE 1
#include "Engine.h"
#include "DemoPatches.h"

#include <cstdio>
#include <random>
#include <string>
#include <vector>

using namespace wildband;

struct Case { std::string name; Graph g; int space = 0, korupt = 0, koruptVoice = 1, loopVoice = 1, dissolve = 0; std::array<float, kNumMixerParams> mx = mixerDefaults(); bool loop = false; };

static std::vector<int8_t> randomOrder (const RoutingPlan& p, std::mt19937& rng)
{
    uint32_t next[kNumSteps] = {};
    p.forEachEdge ([&] (int from, int to, bool late, int) { if (! late && from >= 0 && to >= 0) next[from] |= 1u << to; });
    int waiting[kNumSteps] = {};
    for (int s = 0; s < kNumSteps; ++s) for (int t = 0; t < kNumSteps; ++t) waiting[t] += (int) ((next[s] >> t) & 1u);
    std::vector<int8_t> order;
    uint32_t done = 0;
    for (int k = 0; k < kNumSteps; ++k)
    {
        std::vector<int> ready;
        for (int s = 0; s < kNumSteps; ++s) if (((done >> s) & 1u) == 0 && waiting[s] == 0) ready.push_back (s);
        if (ready.empty()) return {};
        const int s = ready[(size_t) std::uniform_int_distribution<int> (0, (int) ready.size() - 1) (rng)];
        order.push_back ((int8_t) s); done |= 1u << s;
        for (int t = 0; t < kNumSteps; ++t) if (((next[s] >> t) & 1u) != 0) --waiting[t];
    }
    return order;
}

struct Render { std::vector<float> out; };

static Render render (const Case& k, const int8_t* order, double fs, int n)
{
    Engine e; e.prepare (fs);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.space = k.space; c.korupt = k.korupt; c.koruptVoice = k.koruptVoice; c.loopVoice = k.loopVoice; c.dissolve = k.dissolve; c.mx = k.mx;
    c.room = { 0.4f, 0.3f, 0.5f };
    c.plan = RoutingPlan::fromGraph (k.g);
    if (order != nullptr) std::copy (order, order + kNumSteps, c.plan.order);
    Render r;
    std::vector<float> rl (64), rr (64), loc (64), ol (64), orr (64);
    size_t t = 0;
    e.eachSample = [&r] (const Engine& en) { for (int o = 0; o < kFirstCvOut; ++o) { r.out.push_back (en.output (o, 0)); r.out.push_back (en.output (o, 1)); } };
    for (int at = 0; at < n; at += 64)
    {
        if (k.loop && at >= (int) (0.2 * fs) && c.la[kLoopCapture] == 0) c.la[kLoopCapture] = 1;
        if (k.loop && at >= (int) (0.9 * fs) && c.la[kLoopPlay] == 0) c.la[kLoopPlay] = 1;
        for (int i = 0; i < 64; ++i, ++t)
        {
            const double x = (double) t / fs;
            rl[(size_t) i] = (float) (0.3 * std::sin (2 * M_PI * 223.0 * x) + 0.15 * std::sin (2 * M_PI * 1331.0 * x));
            rr[(size_t) i] = (float) (0.3 * std::sin (2 * M_PI * 227.0 * x));
            loc[(size_t) i] = (float) (0.3 * std::sin (2 * M_PI * 331.0 * x));
        }
        e.process (rl.data(), rr.data(), loc.data(), ol.data(), orr.data(), 64, c);
        for (int i = 0; i < 64; ++i) { r.out.push_back (ol[(size_t) i]); r.out.push_back (orr[(size_t) i]); }
    }
    return r;
}

int main()
{
    std::vector<Case> cases;
    auto add = [&] (std::string name, Graph g, auto&& set) { Case k; k.name = std::move (name); k.g = g; set (k); cases.push_back (k); };
    auto none = [] (Case&) {};
    add ("default", Graph::defaultPatch(), none);
    add ("default, ROOM on, KORUPT on, DISSOLVE half", Graph::defaultPatch(), [] (Case& k) { k.space = 1; k.korupt = 1; k.dissolve = 4; });
    add ("default, DISSOLVE instead", Graph::defaultPatch(), [] (Case& k) { k.dissolve = 1; });
    add ("default, LOOP capturing then playing", Graph::defaultPatch(), [] (Case& k) { k.loop = true; });
    {
        Graph g = Graph::defaultPatch(); g.disconnect (kRadioAudioOut, kResAudioIn); g.connect (kLocalAudioOut, kResAudioIn);
        add ("LOCAL alone into VOICE IN (the radio cabled nowhere)", g, none);
        Graph h = g; h.connect (kRadioAudioOut, kMixerIn2);
        add ("LOCAL into VOICE IN, the radio into IN 2", h, none);
    }
    {
        Graph g = Graph::defaultPatch(); g.setNormal (kMixerIn1, false); g.connect (kRadioAudioOut, kMixerIn2); g.connect (kMixerMixOut, kFilterAudioIn);
        add ("F19 (a): IN 1 off, radio into IN 2, MIX OUT into FILTER IN", g, none);
        Graph h = Graph::defaultPatch(); h.connect (kLocalAudioOut, kMixerIn1); h.connect (kMixerMixOut, kKoruptAudioIn);
        add ("F19 (b): LOCAL into IN 1, MIX OUT into KORUPT IN", h, [] (Case& k) { k.korupt = 1; });
        Graph m = Graph::defaultPatch(); m.connect (kMixerMixOut, kFilterAudioIn); m.connect (kReverbAudioOut, kMasterAudioIn);
        add ("MASTER IN insert, ROOM on", m, [] (Case& k) { k.space = 1; });
    }
    for (int n = 1; n <= kNumDemoPatches; ++n)
    {
        const auto d = loadDemoPatch (WILDBAND_FIXTURES "/patches", n);
        if (! d.ok) { std::printf ("could not load DP-%d\n", n); return 2; }
        add (d.name, d.graph, [&d] (Case& k) { k.mx = d.mx; k.loopVoice = d.loopVoice; k.korupt = d.korupt; k.koruptVoice = d.koruptVoice; k.loop = true; });
    }
    const double fs = 48000.0;
    const int n = (int) (1.6 * fs);
    int differing = 0;
    for (const auto& k : cases)
    {
        const auto base = render (k, nullptr, fs, n);
        std::mt19937 rng (12345u);
        const auto plan = RoutingPlan::fromGraph (k.g);
        int tried = 0, diff = 0; std::string first;
        for (int trial = 0; trial < 12; ++trial)
        {
            const auto order = randomOrder (plan, rng);
            if (order.empty()) { first = "no order"; break; }
            ++tried;
            const auto r = render (k, order.data(), fs, n);
            if (r.out != base.out)
            {
                ++diff;
                if (first.empty())
                {
                    size_t at = 0; while (at < r.out.size() && r.out[at] == base.out[at]) ++at;
                    std::string o; for (auto s : order) o += std::to_string ((int) s) + " ";
                    first = "first difference at value " + std::to_string (at) + "; order " + o;
                }
            }
        }
        std::string p; for (auto s : plan.order) p += std::to_string ((int) s) + " ";
        std::printf ("%-62s %2d of %2d orders differ%s%s  [plan: %s]\n", k.name.c_str(), diff, tried, first.empty() ? "" : ": ", first.c_str(), p.c_str());
        differing += diff > 0;
    }
    std::printf ("%d of %zu cases depend on more than the declared edges\n", differing, cases.size());
    return 0;
}

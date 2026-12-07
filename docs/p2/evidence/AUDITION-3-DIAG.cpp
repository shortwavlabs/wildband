// Scratch diagnostics for the owner's audition findings on 4c68d34 (not a test; development evidence only).
#define WILDBAND_ENGINE_PROBE 1
#include "src/Engine.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <functional>
#include <string>
using namespace wildband;
using Buf = std::vector<float>;
struct Cable { int from, to; };

struct Run
{
    Graph g;
    Buf radioL, radioR, local;
    int korupt = 0, dissolve = 0, space = 0, loopVoice = 1;
    bool koruptOriginal = false;
    std::array<float, kNumMixerParams> mx = mixerDefaults();
    bool capture = false;      // CAPTURE at n/12, again at n/2 (then it plays)
    std::vector<int> outs;     // output ports to record
    std::vector<int> ins;      // inputs to record (heard)
};
struct Out { Buf l, r; std::vector<Buf> o; std::vector<Buf> in; };
static Out go (const Run& s)
{
    const size_t n = s.radioL.size();
    Engine e; e.prepare (48000.0);
    Controls c;
    for (int i = 0; i < kNumParams; ++i) c.p[i] = paramDefaults[i];
    c.korupt = s.korupt; c.dissolve = s.dissolve; c.space = s.space; c.loopVoice = s.loopVoice; c.koruptOriginal = s.koruptOriginal; c.mx = s.mx;
    c.plan = RoutingPlan::fromGraph (s.g);
    Out o; o.l.resize (n); o.r.resize (n);
    o.o.assign (2 * s.outs.size(), Buf (n)); o.in.assign (2 * s.ins.size(), Buf (n));
    for (size_t i = 0; i < n; ++i)
    {
        if (s.capture && (i == n / 12 || i == n / 2)) ++c.la[kLoopCapture];
        e.process (&s.radioL[i], &s.radioR[i], &s.local[i], &o.l[i], &o.r[i], 1, c);
        size_t k = 0;
        for (const int p : s.outs) { o.o[k][i] = e.output (p, 0); o.o[k + 1][i] = e.output (p, 1); k += 2; }
        k = 0;
        for (const int p : s.ins) { o.in[k][i] = e.heard (p, 0); o.in[k + 1][i] = e.heard (p, 1); k += 2; }
    }
    return o;
}
static double rms (const Buf& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i]; return std::sqrt (s / (double) (b - a)); }
static double db (double x) { return 20.0 * std::log10 (x + 1e-12); }
static double maxDiff (const Buf& a, const Buf& b, size_t from = 0) { double m = 0; for (size_t i = from; i < a.size(); ++i) m = std::max (m, (double) std::abs (a[i] - b[i])); return m; }
static Graph cabled (std::initializer_list<Cable> list, bool withDefault = true)
{
    Graph g = withDefault ? Graph::defaultPatch() : Graph();
    if (! withDefault) g.connect (kRadioAudioOut, kResAudioIn);
    for (const auto& k : list) { const auto err = g.check (k.from, k.to); if (err != ConnectError::None) std::printf ("    (refused %s -> %s: %d)\n", ports[k.from].id, ports[k.to].id, (int) err); g.connect (k.from, k.to); }
    return g;
}
static std::array<float, kNumMixerParams> muted1() { auto m = mixerDefaults(); m[kMixMute1] = 1.0f; return m; }

int main()
{
    const size_t n = 48000 * 3;
    Buf rl (n), rr (n), loc (n), zero (n, 0.0f), rlCut (n), rrCut (n);
    TestSource a, b; a.prepare (48000.0); b.prepare (48000.0 * 0.73);
    for (size_t i = 0; i < n; ++i) { const float x = a.next(); rl[i] = x; rr[i] = 0.7f * x + 0.3f * std::sin (0.01f * (float) i); loc[i] = 0.4f * b.next(); }
    for (size_t i = 0; i < n; ++i) { rlCut[i] = i < n / 2 ? rl[i] : 0.0f; rrCut[i] = i < n / 2 ? rr[i] : 0.0f; }
    const size_t h = n / 2 + 4800, e = n;      // the second half, after LOOP starts playing

    std::printf ("D1 KORUPT, switched off, patched\n");
    {
        // (a) LOOP OUT -> KORUPT IN, KORUPT MIXED -> MIXER 2, channel 1 muted, KORUPT off, LOOP out of the voice
        Run s; s.radioL = rlCut; s.radioR = rrCut; s.local = zero; s.capture = true; s.loopVoice = 0; s.mx = muted1();
        s.g = cabled ({ { kLoopAudioOut, kKoruptAudioIn }, { kKoruptMixedOut, kMixerIn2 } });
        s.outs = { kLoopAudioOut, kKoruptMixedOut, kKoruptSubharmonicOut };
        const auto o = go (s);
        std::printf ("  (a) KORUPT off, MIXED cabled to mixer 2: loop.audio_out %.1f dB, korupt.mixed_out %.1f dB, |mixed - loop*trim| max %.3g; sub %.1f dB; master %.1f dB\n",
                     db (rms (o.o[0], h, e)), db (rms (o.o[2], h, e)), [&] { double m = 0; for (size_t i = h; i < e; ++i) m = std::max (m, (double) std::abs (o.o[2][i] - kKoruptOutTrim * o.o[0][i])); return m; }(),
                     db (rms (o.o[4], h, e)), db (rms (o.l, h, e)));
        // (b) LOOP OUT -> KORUPT IN only, KORUPT off, channel 1 on, LOOP out of the voice: is LOOP heard?
        Run t = s; t.mx = mixerDefaults(); t.g = cabled ({ { kLoopAudioOut, kKoruptAudioIn } }); t.outs = { kLoopAudioOut, kKoruptMixedOut };
        const auto p = go (t);
        Run u = t; u.g = Graph::defaultPatch();
        const auto q = go (u);
        std::printf ("  (b) KORUPT off, nothing from KORUPT: loop.audio_out %.1f dB; master with the cable %.1f dB, without %.1f dB, max |diff| %.3g (0: LOOP unheard)\n",
                     db (rms (p.o[0], h, e)), db (rms (p.l, h, e)), db (rms (q.l, h, e)), maxDiff (p.l, q.l));
    }
    std::printf ("D2 the resonator patched alone: rings.audio_out with every switch moved\n");
    {
        Run base; base.radioL = rl; base.radioR = rr; base.local = loc; base.g = cabled ({ { kLocalAudioOut, kRingsAudioIn }, { kRingsAudioOut, kMixerIn2 } }); base.outs = { kRingsAudioOut }; base.ins = { kRingsAudioIn };
        const auto r0 = go (base);
        double inErr = 0; for (size_t i = 0; i < n; ++i) inErr = std::max (inErr, (double) std::abs (r0.in[0][i] - loc[i]));
        std::printf ("  rings.audio_in heard vs LOCAL: max |diff| %.3g; rings.audio_out %.1f dB\n", inErr, db (rms (r0.o[0], 4800, n)));
        struct V { const char* name; std::function<void (Run&)> f; };
        const V vs[] = { { "KORUPT on", [] (Run& r) { r.korupt = 1; } }, { "DISSOLVE before", [] (Run& r) { r.dissolve = 2; } }, { "DISSOLVE instead", [] (Run& r) { r.dissolve = 1; } },
                         { "DISSOLVE half", [] (Run& r) { r.dissolve = 4; } }, { "ROOM on", [] (Run& r) { r.space = 1; } }, { "LOOP capturing, in voice", [] (Run& r) { r.capture = true; } },
                         { "all", [] (Run& r) { r.korupt = 1; r.dissolve = 4; r.space = 1; r.capture = true; } } };
        for (const auto& v : vs) { Run x = base; v.f (x); const auto o = go (x); std::printf ("  %-26s max |diff| %.3g\n", v.name, maxDiff (o.o[0], r0.o[0])); }
        // and the voice's wet: with the cable, is the voice still hearing Rings of LOCAL? (the one instance)
        Run d = base; d.outs = { kResAudioOut, kRingsAudioOut }; const auto w = go (d);
        Run dn; dn.radioL = rl; dn.radioR = rr; dn.local = loc; dn.g = Graph::defaultPatch(); dn.outs = { kResAudioOut, kRingsAudioOut }; const auto w0 = go (dn);
        std::printf ("  the voice (resonator.audio_out) with rings.audio_in <- LOCAL vs default: max |diff| %.3g (nonzero: the voice's resonator is the patched one)\n", maxDiff (w.o[0], w0.o[0]));
    }
    std::printf ("D3 the normal of channel 1 coming back\n");
    {
        Run s; s.radioL = rl; s.radioR = rr; s.local = loc;
        s.g = cabled ({ { kResAudioOut, kMixerIn2 } }); s.outs = { kResAudioOut };
        const auto two = go (s);                    // voice on 2 and by normal on 1
        Run t = s; t.g = cabled ({ { kResAudioOut, kMixerIn2 }, { kKoruptMixedOut, kMixerIn1 } }); const auto one = go (t);      // KORUPT (off, runs by cable) on 1
        Run u = s; u.g = Graph::defaultPatch(); const auto base = go (u);
        std::printf ("  master: voice by normal only %.1f dB; voice on 2 + normal on 1 %.1f dB (+%.1f dB: two copies); KORUPT on 1, voice on 2 %.1f dB\n",
                     db (rms (base.l, 4800, n)), db (rms (two.l, 4800, n)), db (rms (two.l, 4800, n)) - db (rms (base.l, 4800, n)), db (rms (one.l, 4800, n)));
    }
    std::printf ("D4 LOOP and IN VOICE (the radio silent once LOOP plays)\n");
    {
        for (const bool cable : { false, true })
            for (const int voice : { 0, 1 })
                for (const bool mute1 : { false, true })
                {
                    if (! cable && mute1) continue;
                    Run s; s.radioL = rlCut; s.radioR = rrCut; s.local = zero; s.capture = true; s.loopVoice = voice;
                    s.g = cable ? cabled ({ { kLoopAudioOut, kMixerIn2 } }) : Graph::defaultPatch();
                    if (mute1) s.mx = muted1();
                    s.outs = { kLoopAudioOut, kResAudioOut };
                    const auto o = go (s);
                    std::printf ("  cable to 2 %-3s IN VOICE %-3s ch1 %-5s: loop.audio_out %.2f dB, the voice %.2f dB, master %.2f dB\n", cable ? "yes" : "no", voice ? "on" : "off", mute1 ? "muted" : "on",
                                 db (rms (o.o[0], h, e)), db (rms (o.o[2], h, e)), db (rms (o.l, h, e)));
                }
    }
    std::printf ("D5 the mixer: the same source into each channel; the voice by normal and by cable\n");
    {
        double ref = 0;
        for (int ch = 0; ch < 4; ++ch)
        {
            Run s; s.radioL = rl; s.radioR = rr; s.local = loc;
            Graph g = Graph::defaultPatch(); g.connect (kLocalAudioOut, kMixerIn1 + ch);
            if (ch != 0) { auto m = mixerDefaults(); m[kMixMute1] = 1.0f; s.mx = m; }
            s.g = g; const auto o = go (s);
            const double r = rms (o.l, 4800, n); if (ch == 0) ref = r;
            std::printf ("  LOCAL into IN %d alone: master %.3f dB (%+.4f against IN 1)\n", ch + 1, db (r), db (r) - db (ref));
        }
        Run s; s.radioL = rl; s.radioR = rr; s.local = loc; s.g = Graph::defaultPatch(); const auto byNormal = go (s);
        Run t = s; t.g = cabled ({ { kResAudioOut, kMixerIn1 } }); const auto byCable = go (t);
        std::printf ("  the voice into IN 1 by normal %.3f dB, by cable %.3f dB, max |diff| %.3g (after 0.1 s)\n", db (rms (byNormal.l, 4800, n)), db (rms (byCable.l, 4800, n)), maxDiff (byNormal.l, byCable.l, 4800));
        // each output into IN 1 alone, against the voice by normal, radio fixture at the defaults
        const int outs[] = { kRadioAudioOut, kLocalAudioOut, kLoopAudioOut, kKoruptMixedOut, kKoruptSubharmonicOut, kDissolveAudioOut, kRingsAudioOut, kFilterAudioOut, kDelayAudioOut, kReverbAudioOut };
        for (const int o : outs)
        {
            Run x = s; x.g = cabled ({ { o, kMixerIn1 } }); x.capture = o == kLoopAudioOut;
            const auto y = go (x);
            std::printf ("  %-24s into IN 1: master %.2f dB (voice by normal %.2f dB)\n", ports[o].id, db (rms (y.l, h, e)), db (rms (byNormal.l, h, e)));
        }
        Run k = s; k.korupt = 1; k.g = cabled ({ { kRadioAudioOut, kKoruptAudioIn }, { kKoruptMixedOut, kMixerIn2 } }); k.mx = muted1(); k.loopVoice = 1;
        const auto ko = go (k);
        Run kv = s; kv.korupt = 1; const auto kvo = go (kv);
        std::printf ("  KORUPT on the radio: by cable on 2 %.2f dB; in the voice (normal on 1) %.2f dB\n", db (rms (ko.l, 4800, n)), db (rms (kvo.l, 4800, n)));
    }
    std::printf ("D6 MIX OUT\n");
    {
        Run s; s.radioL = rl; s.radioR = rr; s.local = loc; s.g = cabled ({ { kLocalAudioOut, kMixerIn2 } }); s.outs = { kMixerMixOut };
        const auto o = go (s);
        double m = 0; for (size_t i = 0; i < n; ++i) m = std::max (m, (double) std::abs (o.l[i] - Engine::kCeiling * std::tanh (2.0f * paramDefaults[kLevel] * paramDefaults[kLevel] * o.o[0][i] / Engine::kCeiling)));
        std::printf ("  master = ceiling(2 LEVEL^2 x MIX OUT) at LEVEL's default (%.2f): max |diff| %.3g; MIX OUT %.2f dB\n", paramDefaults[kLevel], m, db (rms (o.o[0], 4800, n)));
        for (int in = kLoopAudioIn; in <= kMixerIn4; ++in)
        {
            const auto err = Graph::defaultPatch().check (kMixerMixOut, in);
            std::printf ("  mixer.mix_out -> %-18s %s\n", ports[in].id, err == ConnectError::None ? "accepted" : "refused");
        }
    }
    return 0;
}

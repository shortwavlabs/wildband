// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// Stage 2 (docs/p2/ROUTING.md, section 16, A51; docs/p2/EXPLICIT-PATCHING.md, sections 1, 4 and 5): a patch is its cables
// and its modules' own settings, nothing else. An older state's normals, places, IN VOICE switches and DISSOLVE's place
// become the cables they meant here, once, when it is read. The same function builds the factory "WILDBAND" from the
// default instrument. Depends on Patch.h only.
#pragma once

#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "Patch.h"

namespace wildband
{

/** What a patch holds: its cables, and each module's own settings (EXPLICIT-PATCHING.md, section 1). Switches: 1 on,
    anything else bypassed (D3). */
struct PatchState
{
    Graph graph;
    int dissolveA = 0, dissolveB = 0, reference = 1;
    float wetA = 1.0f, wetB = 1.0f;          // how much of each DISSOLVE's grains its output carries: in + wet (grains - in) (Q2)
    float voiceLevel = 1.0f;                 // VOICE WET's LEVEL (Q6): what DISSOLVE's place chose before (kVoiceTrim)
    std::array<int, 3> spaceOn {};           // FILTER, DELAY and REVERB
    int dropped = 0;                         // cables a migration could not keep (a loop, a full input); reported, never silent
};

/** The voice's wet level by DISSOLVE's old place (nowhere, instead of, before, after the resonator, half and half): as
    auditioned and preferred (docs/p1/RINGS-R6.md) */
inline constexpr float kVoiceTrim[5] = { 1.0f, 1.39f, 1.16f, 1.43f, 1.58f };

/** An older state, as its build read it: its cables, its disconnected normals (`off|`, A42), DISSOLVE's place, ROOM's
    switch and the two IN VOICE switches */
struct Legacy
{
    Graph cables;
    Mask normalsOff = 0;      // one bit per input, from kFirstInput
    int dissolve = 0, space = 0, koruptVoice = 1, loopVoice = 1;
    bool operator== (const Legacy&) const noexcept = default;
    /** The shells' gesture until the patch field (Stage 2, step 2c): an input's old normal, connected or not */
    bool normalConnected (int input) const noexcept { return input < kFirstInput || (normalsOff & maskBit (input - kFirstInput)) == 0; }
};

/** An older patch's text, as its build wrote it: its cables, then `off|input` for each disconnected normal (A42). An
    older build drops the `off|` entries, which name no port */
inline std::string saveLegacy (const Graph& cables, Mask normalsOff, bool withDepths = false)
{
    std::string text = savePatch (cables, withDepths);
    for (int in = kFirstInput; in < kNumPorts; ++in)
        if ((normalsOff & maskBit (in - kFirstInput)) != 0) text += std::string (text.empty() ? "" : ";") + "off|" + ports[in].id;
    return text;
}

/** The inputs that had a normal before Stage 2 (section 3, RD6; A42, S3; A45, S7) */
inline bool hadNormal (int input) noexcept
{
    return input == kLoopAudioIn || input == kKoruptAudioIn || input == kDissolveAudioIn || input == kRingsAudioIn || input == kFilterAudioIn
        || input == kDelayAudioIn || input == kReverbAudioIn || input == kMixerIn1 || input == kMasterAudioIn;
}

/** The default patch before Stage 2: the radio into VOICE IN and the six control cables. An older build with no saved
    patch played this */
inline Graph legacyDefault() noexcept
{
    Graph g;
    g.connect (kRadioAudioOut, kResAudioIn);
    g.connect (kRadioActivityOut, kResExciteIn);
    g.connect (kRadioLevelOut, kResDampIn);
    g.connect (kRadioLevelOut, kResDriftIn);
    g.connect (kRoomLevelOut, kResFeedbackIn);
    g.connect (kRoomActivityOut, kResPitchIn);
    g.connect (kRoomBrightnessOut, kResShapeIn);
    return g;
}

/** An older patch's `off|input` entries, where that input had a normal */
inline Mask legacyNormalsOff (const std::string& text)
{
    Mask m = 0;
    for (size_t at = text.find ("off|"); at != std::string::npos; at = text.find ("off|", at + 1))
    {
        if (at > 0 && text[at - 1] != ';') continue;
        const size_t end = std::min (text.find (';', at), text.size());
        const int in = findPort (text.substr (at + 4, end - at - 4).c_str());
        if (in >= kFirstInput && hadNormal (in)) m |= maskBit (in - kFirstInput);
    }
    return m;
}

namespace migration
{
/** The places of the old voice, in its order: where a module was heard while its switch was on (RD2) */
enum Place : int { kLoop, kKorupt, kDissolve, kRings, kRoom, kNumPlaces };

struct Build { Graph g; int dropped = 0, loops = 0; Mask normalsRefused = 0; };

/** The explicit patch an older state meant, with the places in `on` and the normals in `skip` left out. A cable the
    graph refuses as a loop is counted (`loops`), as the old plan suspended what would close one (A1); other refusals
    (a full input) are dropped and counted */
inline Build build (const Legacy& L, int on, Mask skip, int place)
{
    Build b;
    auto heard = [&L] (int input) { for (int i = 0; i < L.cables.size(); ++i) if (L.cables[i].to == input) return true; return false; };
    auto from = [&L] (int output) { for (int i = 0; i < L.cables.size(); ++i) if (L.cables[i].from == output) return true; return false; };
    // the kept cables: all but those into VOICE IN, which are the excitation (E) below
    int E[kMaxFanIn], nE = 0;
    for (int i = 0; i < L.cables.size(); ++i)
    {
        const auto& c = L.cables[i];
        if (c.to == kResAudioIn) { if (nE < kMaxFanIn) E[nE++] = c.from; continue; }
        if (b.g.connect (c.from, c.to, c.depth) != ConnectError::None) ++b.dropped;
    }
    auto link = [&b] (const int* src, int n, int input, bool normal)
    {
        for (int k = 0; k < n; ++k)
        {
            const auto e = b.g.connect (src[k], input);
            if (e == ConnectError::Cycle) { ++b.loops; if (normal) b.normalsRefused |= maskBit (input - kFirstInput); }
            else if (e != ConnectError::None && e != ConnectError::Duplicate && e != ConnectError::SelfConnection) ++b.dropped;
        }
    };
    auto normal = [&] (int input, const int* src, int n)      // an input's old normal: where it has no cable and was not disconnected
    {
        const int i = input - kFirstInput;
        if (! heard (input) && ! inMask (L.normalsOff, i) && ! inMask (skip, i)) link (src, n, input, true);
    };
    auto isOn = [on] (int p) { return (on >> p & 1) != 0; };

    normal (kLoopAudioIn, E, nE);
    int X1[kMaxFanIn + 1], n1 = 0;                                       // the excitation after LOOP's place
    for (int k = 0; k < nE; ++k) X1[n1++] = E[k];
    if (L.loopVoice != 0 && isOn (kLoop)) X1[n1++] = kLoopAudioOut;
    normal (kKoruptAudioIn, X1, n1);
    const int mixed[] = { kKoruptMixedOut };
    const bool koruptPlaced = L.koruptVoice != 0 && isOn (kKorupt);
    const int* X2 = koruptPlaced ? mixed : X1;                          // after KORUPT's place
    const int n2 = koruptPlaced ? 1 : n1;
    normal (kDissolveAudioIn, X2, n2);
    // DISSOLVE's place: a suspended place counts INSTEAD and BEFORE as nowhere, HALF as AFTER (A9)
    const int pe = isOn (kDissolve) ? place : place == 3 || place == 4 ? 3 : 0;
    const bool outCabled = from (kDissolveAudioOut), instead = pe == 1;
    const int dissolveOut[] = { kDissolveAudioOut };
    const bool viaA = isOn (kDissolve) && ! instead && ! (outCabled && (pe == 0 || pe == 3));
    normal (kRingsAudioIn, viaA ? dissolveOut : X2, viaA ? 1 : n2);
    link (X2, n2, kReferenceAudioIn, false);
    const int ringsOut[] = { kRingsAudioOut }, bOut[] = { kDissolveBAudioOut }, refOut[] = { kReferenceAudioOut };
    if (instead && isOn (kDissolve)) link (dissolveOut, 1, kVoiceWetEngineIn, false);
    else if (isOn (kRings)) { link (ringsOut, 1, kDissolveBAudioIn, false); link (bOut, 1, kVoiceWetEngineIn, false); }
    link (refOut, 1, kVoiceWetReferenceIn, false);
    link (X2, n2, kResAudioIn, false);                                   // VOICE BLEND's DRY
    const int wetOut[] = { kVoiceWetAudioOut }, filterOut[] = { kFilterAudioOut }, delayOut[] = { kDelayAudioOut }, reverbOut[] = { kReverbAudioOut };
    normal (kFilterAudioIn, wetOut, 1);
    normal (kDelayAudioIn, filterOut, 1);
    normal (kReverbAudioIn, delayOut, 1);
    const bool roomHeard = from (kFilterAudioOut) || from (kDelayAudioOut) || from (kReverbAudioOut);
    const bool roomIntact = ! heard (kFilterAudioIn) && ! heard (kDelayAudioIn) && ! heard (kReverbAudioIn)
                         && ((L.normalsOff >> (kFilterAudioIn - kFirstInput)) & 7) == 0;
    const bool roomPlaced = isOn (kRoom) && (L.space == 1 || (! roomHeard && roomIntact));
    link (roomPlaced ? reverbOut : wetOut, 1, kVoiceBlendWetIn, false);
    const int blendOut[] = { kResAudioOut }, mixOut[] = { kMixerMixOut };
    normal (kMixerIn1, blendOut, 1);
    normal (kMasterAudioIn, mixOut, 1);
    return b;
}
} // namespace migration

/** Old to new (EXPLICIT-PATCHING.md, section 5): the explicit patch an older state meant. The old plan's rule for what
    would close a loop is kept (A1): its normals first, then its places in the voice's order, each left out if it would.
    What it cannot express is reported in docs/p2/ROUTING.md (RT-41): DISSOLVE at HALF with a cable into its input or from
    its output, and where a suspended place left the voice */
inline PatchState migrate (const Legacy& L)
{
    using namespace migration;
    const int place = L.dissolve >= 0 && L.dissolve < 5 ? L.dissolve : 0;
    const Mask skip = build (L, 0, 0, place).normalsRefused;
    int on = 0, loops = build (L, 0, skip, place).loops;      // a loop the patch closes with no place counts against none of them
    for (int p = 0; p < kNumPlaces; ++p)
        if (const int n = build (L, on | 1 << p, skip, place).loops; n <= loops) { on |= 1 << p; loops = n; }
    const auto b = build (L, on, skip, place);
    PatchState s;
    s.graph = b.g;
    s.dropped = b.dropped;
    const int pe = (on >> kDissolve & 1) != 0 ? place : place == 3 || place == 4 ? 3 : 0;
    bool outCabled = false;
    for (int i = 0; i < L.cables.size(); ++i) outCabled = outCabled || L.cables[i].from == kDissolveAudioOut;
    s.dissolveA = pe == 1 || pe == 2 || pe == 4 || outCabled ? 1 : 0;
    s.dissolveB = pe == 3 || pe == 4 ? 1 : 0;
    s.wetA = s.wetB = pe == 4 ? 0.5f : 1.0f;
    s.voiceLevel = kVoiceTrim[pe];
    bool roomHeard = false;
    for (int i = 0; i < L.cables.size(); ++i)
        roomHeard = roomHeard || L.cables[i].from == kFilterAudioOut || L.cables[i].from == kDelayAudioOut || L.cables[i].from == kReverbAudioOut;
    const int room = L.space == 1 || roomHeard ? 1 : 0;
    s.spaceOn = { room, room, room };
    return s;
}

/** Two patches the same: their cables in the same order, depths and settings bit for bit (`dropped`, a report, aside) */
inline bool samePatch (const PatchState& a, const PatchState& b) noexcept
{
    auto bits = [] (float x) { return std::bit_cast<uint32_t> (x); };
    return a.graph == b.graph && a.dissolveA == b.dissolveA && a.dissolveB == b.dissolveB && a.reference == b.reference && a.spaceOn == b.spaceOn
        && bits (a.wetA) == bits (b.wetA) && bits (a.wetB) == bits (b.wetB) && bits (a.voiceLevel) == bits (b.voiceLevel);
}

/** What the shells hold (Stage 2, step 2b; docs/p2/ROUTING.md, RT-41): a patch in its older form, which the patch bay edits
    until the patch field (step 2c) and the engine plays migrated; or an explicit patch no older form expresses (Clear, New) */
struct HeldPatch
{
    Legacy legacy {};           // the older form, with its four settings
    PatchState state {};        // the explicit patch, when isExplicit
    bool isExplicit = false;
    bool operator== (const HeldPatch& o) const noexcept { return isExplicit == o.isExplicit && (isExplicit ? samePatch (state, o.state) : legacy == o.legacy); }
};

/** What the engine plays */
inline PatchState playedOf (const HeldPatch& h) { return h.isExplicit ? h.state : migrate (h.legacy); }

/** The older form of a patch no older form expresses (EXPLICIT-PATCHING.md, section 9.3): no cable, every old normal
    disconnected (`off|`, which a build before A42 drops), DISSOLVE nowhere, ROOM and both IN VOICE off. Every sealed build
    with a patch reads an empty patch as no cable, never as its default; what each then plays, RT-41 measures */
inline Legacy silentLegacy() noexcept
{
    Legacy L;
    for (int in = kFirstInput; in < kNumPorts; ++in)
        if (hadNormal (in)) L.normalsOff |= maskBit (in - kFirstInput);
    L.koruptVoice = L.loopVoice = 0;
    return L;
}

/** What an older build reads of a held patch: its older form, or the silent one */
inline Legacy olderOf (const HeldPatch& h) noexcept { return h.isExplicit ? silentLegacy() : h.legacy; }

/** An edit in the patch field (step 2c; docs/p2/ROUTING.md, section 16.6, A53): made to the patch the engine plays, which
    is then held explicit, even where the older form could express it (RT-10, obligation C). `h` carries an older form's
    four settings. What a migration did not keep stays reported until this edit, which starts from what is played */
template <typename Change>
HeldPatch editPatch (const HeldPatch& h, Change&& change)
{
    PatchState s = playedOf (h);
    s.dropped = 0;
    change (s);
    return { {}, s, true };
}

namespace migration
{
/** The older form as every older build keeps it on re-saving: its cables, depths and four settings, `off|` aside (a build
    before A42 drops them), its cables in any order (RT-42c, A52). FNV-1a, 64 bits */
inline uint64_t fingerprint (const Legacy& L)
{
    std::vector<std::string> cables;
    for (int i = 0; i < L.cables.size(); ++i)
    {
        char depth[32];
        std::snprintf (depth, sizeof (depth), "|%.4f", (double) L.cables[i].depth);      // as savePatch writes it
        cables.push_back (std::string (ports[L.cables[i].from].id) + "|" + ports[L.cables[i].to].id + depth);
    }
    std::sort (cables.begin(), cables.end());
    std::string text;
    for (const auto& c : cables) text += (text.empty() ? "" : ";") + c;
    text += "#" + std::to_string (L.dissolve) + "," + std::to_string (L.space) + "," + std::to_string (L.koruptVoice) + "," + std::to_string (L.loopVoice);
    uint64_t h = 14695981039346656037ull;
    for (const char c : text) { h ^= (uint8_t) c; h *= 1099511628211ull; }
    return h;
}
inline constexpr const char* kSettings[] = { "dissolveA", "dissolveB", "reference", "wetA", "wetB", "voiceLevel", "filter", "delay", "reverb" };
inline bool number (const std::string& text, double& value)
{
    if (text.empty()) return false;
    char* end = nullptr;
    value = std::strtod (text.c_str(), &end);
    return end == text.c_str() + text.size() && std::isfinite (value);
}
} // namespace migration

/** The new attribute (RT-41), which older builds never read: the explicit patch's cables as `from|to|depth`, every depth
    exact, then its settings as `key=value`, and `beside=`, the fingerprint of the older form written beside it */
inline std::string saveExplicit (const PatchState& s, const Legacy& beside)
{
    std::string text;
    char v[40];
    for (int i = 0; i < s.graph.size(); ++i)
    {
        std::snprintf (v, sizeof (v), "|%.9g;", (double) s.graph[i].depth);
        text += std::string (ports[s.graph[i].from].id) + "|" + ports[s.graph[i].to].id + v;
    }
    const double values[] = { (double) s.dissolveA, (double) s.dissolveB, (double) s.reference, s.wetA, s.wetB, s.voiceLevel,
                              (double) s.spaceOn[0], (double) s.spaceOn[1], (double) s.spaceOn[2] };
    for (size_t k = 0; k < std::size (values); ++k)
    {
        std::snprintf (v, sizeof (v), "=%.9g;", values[k]);
        text += std::string (migration::kSettings[k]) + v;
    }
    std::snprintf (v, sizeof (v), "beside=%016llx", (unsigned long long) migration::fingerprint (beside));
    return text + v;
}

/** The new attribute read back. False, and nothing guessed, unless every entry reads and every setting and `beside` are
    there. A cable this build cannot make (a port it does not know) is counted in `dropped` */
inline bool readExplicit (const std::string& text, PatchState& s, uint64_t& beside)
{
    s = {};
    int seen = 0;
    bool besideSeen = false;
    double settings[std::size (migration::kSettings)] {};
    for (size_t at = 0; at < text.size();)
    {
        const size_t end = std::min (text.find (';', at), text.size());
        const std::string e = text.substr (at, end - at);
        at = end + 1;
        if (const size_t eq = e.find ('='); eq != std::string::npos)
        {
            const std::string key = e.substr (0, eq), value = e.substr (eq + 1);
            if (key == "beside")
            {
                char* stop = nullptr;
                beside = std::strtoull (value.c_str(), &stop, 16);
                if (value.size() != 16 || stop != value.c_str() + value.size()) return false;
                besideSeen = true;
                continue;
            }
            double x = 0;
            if (key.empty() || ! migration::number (value, x)) return false;
            for (size_t k = 0; k < std::size (migration::kSettings); ++k)
                if (key == migration::kSettings[k]) { settings[k] = x; seen |= 1 << k; }
            continue;      // an unknown key: a later build's setting
        }
        const size_t bar1 = e.find ('|'), bar2 = bar1 == std::string::npos ? bar1 : e.find ('|', bar1 + 1);
        double depth = 0;
        if (bar2 == std::string::npos || ! migration::number (e.substr (bar2 + 1), depth)) return false;
        if (s.graph.connect (findPort (e.substr (0, bar1).c_str()), findPort (e.substr (bar1 + 1, bar2 - bar1 - 1).c_str()), (float) depth) != ConnectError::None) ++s.dropped;
    }
    if (! besideSeen || seen != (1 << std::size (migration::kSettings)) - 1) return false;
    s.dissolveA = (int) settings[0]; s.dissolveB = (int) settings[1]; s.reference = (int) settings[2];
    s.wetA = (float) settings[3]; s.wetB = (float) settings[4]; s.voiceLevel = (float) settings[5];
    s.spaceOn = { (int) settings[6], (int) settings[7], (int) settings[8] };
    return true;
}

/** Which patch a saved state restores (RT-41, RT-42): the explicit patch, unless an older build changed the older form
    beside it (a cable, a depth or one of its four settings), whose edit then wins. Held in its older form where that form
    is the patch exactly; with no new attribute, or one that does not read, the older form. A state with the new attribute
    and no older form saved (`olderSaved` false) has nothing an older build could have edited: its explicit patch, or
    Clear if that does not read, never the default `older` the shells start from (RT-42d) */
inline HeldPatch restorePatch (const std::string* explicitText, const Legacy& older, bool olderSaved = true)
{
    PatchState s;
    uint64_t beside = 0;
    const bool reads = explicitText != nullptr && readExplicit (*explicitText, s, beside);
    if (explicitText != nullptr && ! olderSaved) return { {}, reads ? s : PatchState {}, true };
    if (reads && beside == migration::fingerprint (older))
        return samePatch (migrate (older), s) ? HeldPatch { older } : HeldPatch { {}, s, true };
    return { older };
}

/** The P1 instrument, as an older build started it: the default patch, DISSOLVE at `dissolve`, ROOM's switch `space` */
inline PatchState legacyInstrument (int dissolve = 0, int space = 0)
{
    Legacy L;
    L.cables = legacyDefault();
    L.dissolve = dissolve;
    L.space = space;
    return migrate (L);
}

/** The New patch (provisional, EXPLICIT-PATCHING.md section 9.2): LOCAL through the resonator and VOICE WET into VOICE
    BLEND, LOCAL its dry, into the mixer and the master. It needs neither RECEIVE nor MIC */
inline PatchState newPatch()
{
    PatchState s;
    s.graph.connect (kLocalAudioOut, kRingsAudioIn);
    s.graph.connect (kRingsAudioOut, kVoiceWetEngineIn);
    s.graph.connect (kVoiceWetAudioOut, kVoiceBlendWetIn);
    s.graph.connect (kLocalAudioOut, kResAudioIn);
    s.graph.connect (kResAudioOut, kMixerIn1);
    s.graph.connect (kMixerMixOut, kMasterAudioIn);
    return s;
}

} // namespace wildband

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Stephane P. Pericat
//
// LOOP (docs/p1/LOOP.md): a port of Tapestry's reel, splices and grains from shortwavlabs/vcv-tapestry at 48517c8
// (src/dsp/tapestry-core.h, tapestry-buffer.h, tapestry-splice.h, tapestry-grain.h and tapestry-dsp.h), the owner's code,
// GPL-3.0-or-later. Combined with WILDBAND's AGPL-3.0 code under GPLv3 section 13 (docs/LICENSING.md).
// Modified: only what WILDBAND drives is ported (a capture replaces, or with OVERDUB on is layered over the loop; PLAY
// normalled high; Mix 1; Select 0, where ORGANIZE is inert; no clock, CV, sound-on-sound blend, new-splice recording,
// auto-level, envelope, effects, deletion or reels). Bounded by
// construction (LOOP.md, S1, S2, S4): 8 s at the prepared rate, allocated in prepare(), cleared logically; 16 splices in a
// fixed array; every wrap in O(1) with the loop's own result. Floating-point contraction is off in this file, so that as
// written the port equals the original sample for sample (LQ-01). The corrections (C1, M1, N1 to N5) are switches, all off by
// default: off is as written; Corrections::all() is what the candidate plays.
// Added (2026-12-09, docs/p1/LOOP.md section 11, LD12): OVERDUB, the original's overdub mode (setOverdubMode, and the
// SameSplice path of clearAndStartRecording, startRecording and processRecording), ported as written; and N5, WILDBAND's
// own correction of where and how a layer is written.
// Added (2026-12-06, docs/p1/LOOP-EDITOR.md): the editor's operations (Edit, the splice list's revision, Splices' indexOf to
// apply, LoopT's edit and busy), WILDBAND's own, under this file's licence. Bookkeeping on the splice list, not DSP.
// Added (2026-12-11, A72 step 7, OD-17): ends(), a count of the ends the original's EOSG marks (a gene's in the grains; in the
// plain loop, N1's, the period's or a one-shot's), WILDBAND's own. The envelope (ENV) is the engine's, on this file's output.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#pragma STDC FP_CONTRACT OFF
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wfloat-equal"      // prepare() compares the rate exactly on purpose: the same rate keeps the loop (LD8)

namespace loop {

inline float clamp (float x, float lo, float hi) noexcept { return std::max (lo, std::min (hi, x)); }
inline float clamp01 (float x) noexcept { return clamp (x, 0.0f, 1.0f); }

inline float hann (float phase) noexcept { return 0.5f * (1.0f - std::cos (2.0f * 3.14159265359f * phase)); }

inline float cubic (float y0, float y1, float y2, float y3, float t) noexcept
{
    const float t2 = t * t;
    const float t3 = t2 * t;
    const float a0 = -0.5f * y0 + 1.5f * y1 - 1.5f * y2 + 0.5f * y3;
    const float a1 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float a2 = -0.5f * y0 + 0.5f * y2;
    const float a3 = y1;
    return a0 * t3 + a1 * t2 + a2 * t + a3;
}

inline constexpr float kMinGene = 48.0f;      // samples, at any rate, as written (F1)

/** The original's calculateGeneSizeSamples; C1 passes its own minimum. */
inline float geneSizeSamples (float param, float spliceLength, float minGene = kMinGene) noexcept
{
    const float maxGene = std::max (minGene, spliceLength);
    const float normalized = 1.0f - clamp01 (param);
    const float exponent = 4.0f;
    return minGene + std::pow (normalized, exponent) * (maxGene - minGene);
}

/** The original's VariSpeedState, as far as playback reads it. */
struct Speed
{
    float ratio = 1.0f;      // negative in reverse
    bool stopped = false;
};

/** The original's calculateVariSpeed, for b = 2 x (SPEED - 0.5) (F2). */
inline Speed variSpeed (float combined) noexcept
{
    Speed s;
    combined = clamp (combined, -1.0f, 1.0f);
    if (std::fabs (combined) < 0.02f)
    {
        s.ratio = 0.0f;
        s.stopped = true;
        return s;
    }
    const bool forward = combined > 0.0f;
    const float absParam = std::fabs (combined);
    const float semitones = forward ? absParam * 12.0f : absParam * 26.0f;
    s.ratio = std::pow (2.0f, semitones / 12.0f);
    if (! forward)
        s.ratio = -s.ratio;
    return s;
}

/** M1: unity at |b| = 0.5 both ways, -24 semitones at the dead zone's edge, +12 at the ends, linear in semitones, a detent of
    +-0.1 semitone at unity. */
inline Speed variSpeedM1 (float speed) noexcept
{
    Speed s;
    const float b = clamp ((speed - 0.5f) * 2.0f, -1.0f, 1.0f);
    const float a = std::fabs (b);
    if (! (a >= 0.02f))
    {
        s.ratio = 0.0f;
        s.stopped = true;
        return s;
    }
    float semis = a <= 0.5f ? -24.0f + 24.0f * (a - 0.02f) / 0.48f : 12.0f * (a - 0.5f) / 0.5f;
    if (std::fabs (semis) < 0.1f)
        semis = 0.0f;
    s.ratio = std::pow (2.0f, semis / 12.0f);
    if (b < 0.0f)
        s.ratio = -s.ratio;
    return s;
}

/** The original's MorphState, as far as playback reads it. */
struct Morph
{
    float overlap = 1.0f;
    int voices = 1;
    bool panning = false, pitchRand = false;
};

/** The original's calculateMorphState. */
inline Morph morphState (float m) noexcept
{
    Morph s;
    m = clamp01 (m);
    if (m < 0.15f)
        s.overlap = -0.5f + m * 3.33f;
    else if (m < 0.35f)
        s.overlap = (m - 0.15f) * 5.0f;
    else if (m < 0.50f)
    {
        s.overlap = 1.0f + (m - 0.35f) * 6.67f;
        s.voices = 2;
    }
    else if (m < 0.70f)
    {
        s.overlap = 2.0f + (m - 0.50f) * 5.0f;
        s.voices = 3;
        s.panning = true;
    }
    else
    {
        s.overlap = 3.0f + (m - 0.70f) * 3.33f;
        s.voices = 4;
        s.panning = s.pitchRand = true;
    }
    return s;
}

/** S4: the original's `while (x < 0) x += len; while (x >= len) x -= len;`, in O(1) with the loops' own result. The
    positions are below 2^53 and len is a whole number of frames, so every step that does not grow |x| is exact: the value
    before the last addition is fmod's, and the last addition is the loop's own; the subtractions end at fmod's value. */
inline double wrapRelative (double x, double len) noexcept
{
    if (x < 0.0)
    {
        const double r = std::fmod (x, len);
        x = (r < 0.0 ? r : -len) + len;
    }
    if (x >= len)
        x = std::fmod (x, len);
    return x;
}

/** S4 for the playhead, wrapped into [lo, lo + len) in absolute frames. Above, as wrapRelative (x - lo is exact). Below, an
    addition can round where |x| grows past a power of two, so the original loop runs while it is short (a voice starts at
    most a few genes before the splice). ponytail: past 64 steps, which a DENSITY jump from just above 0.15 can cause, the
    closed form, which may differ from the loop in the last bit of a position only MARK reads, truncated to a frame. */
inline double wrapAbsolute (double x, double lo, double hi, double len) noexcept
{
    if (x < lo)
    {
        if (lo - x <= 64.0 * len)
            while (x < lo)
                x += len;
        else
        {
            const double r = std::fmod (x - lo, len);
            x = (r < 0.0 ? lo + r : lo - len) + len;
        }
    }
    if (x >= hi)
        x = lo + std::fmod (x - lo, len);
    return x;
}

struct Splice
{
    size_t start = 0, end = 0;
    bool valid() const noexcept { return end > start; }
};

/** An editor operation (docs/p1/LOOP-EDITOR.md, WILDBAND's own): by frame, for one revision of the splice list. */
struct Edit
{
    enum Op : int { add, remove, move, select };
    Op op = add;
    size_t frame = 0, to = 0;
    uint32_t revision = 0;
};

/** S2: the original's splice list, at most kMax in a fixed array. Only what WILDBAND drives: a capture's first splice, MARK
    and NEXT. */
class Splices
{
public:
    static constexpr int kMax = 16;

    void clear() noexcept { count_ = 0; current_ = 0; ++revision_; }
    int count() const noexcept { return count_; }
    int current() const noexcept { return current_; }
    const Splice* at (int i) const noexcept { return i < 0 || i >= count_ ? nullptr : &s_[(size_t) i]; }
    const Splice* currentSplice() const noexcept { return at (current_); }
    /** Advances on every change of the list (not of the current splice): the editor's edits are for one revision. */
    uint32_t revision() const noexcept { return revision_; }

    /** MARK: splits the splice strictly containing frame. Refused on a boundary, outside every splice and at kMax. */
    bool addMarker (size_t frame) noexcept
    {
        if (count_ >= kMax || count_ == 0)
            return false;
        int at = -1;
        for (int i = 0; i < count_; ++i)
            if (frame > s_[(size_t) i].start && frame < s_[(size_t) i].end)
            {
                at = i;
                break;
            }
        if (at < 0)
            return false;
        for (int i = count_; i > at + 1; --i)
            s_[(size_t) i] = s_[(size_t) i - 1];
        s_[(size_t) at + 1] = { frame, s_[(size_t) at].end };
        s_[(size_t) at].end = frame;
        ++count_;
        ++revision_;
        return true;
    }

    /** NEXT: the following splice, wrapping. */
    void shiftImmediate() noexcept
    {
        if (count_ != 0)
            current_ = (current_ + 1) % count_;
    }

    void extendLast (size_t end) noexcept
    {
        if (count_ != 0)
            s_[(size_t) count_ - 1].end = end;
        ++revision_;
    }

    /** CLEAR MARKERS (the original's deleteAllMarkers): one splice, from the first one's start to the last one's end, current */
    void clearMarkers() noexcept
    {
        if (count_ < 2)
            return;
        s_[0].end = s_[(size_t) count_ - 1].end;
        count_ = 1;
        current_ = 0;
        ++revision_;
    }

    bool addAtEnd (size_t start, size_t end) noexcept
    {
        if (count_ >= kMax || start >= end)
            return false;
        s_[(size_t) count_++] = { start, end };
        ++revision_;
        return true;
    }

    // ---- The editor's operations (docs/p1/LOOP-EDITOR.md), WILDBAND's own
    /** The splice containing frame, or -1. */
    int indexOf (size_t frame) const noexcept
    {
        for (int i = 0; i < count_; ++i)
            if (frame >= s_[(size_t) i].start && frame < s_[(size_t) i].end)
                return i;
        return -1;
    }

    /** The splice a marker at frame starts (the loop's start is no marker), or -1. */
    int markerAt (size_t frame) const noexcept
    {
        for (int i = 1; i < count_; ++i)
            if (s_[(size_t) i].start == frame)
                return i;
        return -1;
    }

    /** The first splice an edit changes (a marker's: the one before it), or -1 if the list refuses it. */
    int target (const Edit& e) const noexcept
    {
        switch (e.op)
        {
            case Edit::add:
            {
                const int k = indexOf (e.frame);
                return count_ < kMax && k >= 0 && e.frame > s_[(size_t) k].start ? k : -1;
            }
            case Edit::remove:
            case Edit::move:
            {
                const int i = markerAt (e.frame);
                return i > 0 ? i - 1 : -1;
            }
            case Edit::select:
                return indexOf (e.frame);
        }
        return -1;
    }

    /** Carries out an edit the list accepts. The current splice stays the same one (a split of it: its first half, as with
        MARK); select makes the edit's current. */
    void apply (const Edit& e) noexcept
    {
        const int k = target (e);
        if (k < 0)
            return;
        const size_t u = (size_t) k;
        switch (e.op)
        {
            case Edit::add:
                addMarker (e.frame);
                if (k < current_)
                    ++current_;
                break;
            case Edit::remove:
                s_[u].end = s_[u + 1].end;
                for (size_t i = u + 1; i + 1 < (size_t) count_; ++i)
                    s_[i] = s_[i + 1];
                --count_;
                if (current_ > k)
                    --current_;
                ++revision_;
                break;
            case Edit::move:
                s_[u].end = s_[u + 1].start = std::clamp (e.to, s_[u].start + 1, s_[u + 1].end - 1);
                ++revision_;
                break;
            case Edit::select:
                current_ = k;
                break;
        }
    }

private:
    std::array<Splice, kMax> s_ {};
    int count_ = 0, current_ = 0;
    uint32_t revision_ = 0;
};

/** The original's FastRandom. */
struct Random
{
    uint32_t state = 0x1234567u;
    float next() noexcept
    {
        state = state * 1664525u + 1013904223u;
        return static_cast<float> ((state >> 8) & 0x00FFFFFFu) / static_cast<float> (0x01000000u);
    }
    float bipolar() noexcept { return next() * 2.0f - 1.0f; }
    float range (float lo, float hi) noexcept { return lo + next() * (hi - lo); }
};

/** S1: the original's TapestryBuffer, stereo, its size set by allocate() and its clear logical. The port writes it in order
    from frame 0, so nothing past used() is ever written and none of it is read: a frame past it reads 0, as in the
    original, whose reel is zeroed (only a 1-frame splice at the end of a capture reaches one). */
class Reel
{
public:
    /** Off the audio thread. */
    void allocate (size_t frames)
    {
        data_.assign (2 * frames, 0.0f);
        capacity_ = frames;
        used_ = 0;
    }

    void clear() noexcept { used_ = 0; }
    size_t used() const noexcept { return used_; }
    void read (size_t frame, float& l, float& r) const noexcept { l = at (frame, 0); r = at (frame, 1); }
    size_t capacity() const noexcept { return capacity_; }

    bool write (size_t frame, float l, float r) noexcept
    {
        if (frame >= capacity_)
            return false;
        data_[2 * frame] = l;
        data_[2 * frame + 1] = r;
        if (frame >= used_)
            used_ = frame + 1;
        return true;
    }

    /** The original's readStereoInterpolatedBounded, its wraps in O(1) (S4). `step`, the read's advance per sample, is not used here: LQ-11(b)'s
        band-limited reference (tests/RingsTests.cpp) reads through a reel of its own that needs it. */
    void readBounded (double position, size_t startFrame, size_t endFrame, [[maybe_unused]] float step, float& outL, float& outR) const noexcept
    {
        if (used_ == 0 || startFrame >= endFrame)
        {
            outL = outR = 0.0f;
            return;
        }
        endFrame = std::min (endFrame, used_);
        const size_t length = endFrame - startFrame;
        const double relPos = wrapRelative (position - static_cast<double> (startFrame), static_cast<double> (length));
        const double absPos = static_cast<double> (startFrame) + relPos;
        const size_t idx = static_cast<size_t> (absPos);
        const float frac = static_cast<float> (absPos - static_cast<double> (idx));
        const auto wrapInSplice = [startFrame, endFrame, length] (size_t i) -> size_t
        {
            if (i < startFrame)
                return endFrame - (startFrame - i) % length;
            if (i >= endFrame)
                return startFrame + (i - startFrame) % length;
            return i;
        };
        const size_t i0 = wrapInSplice (idx > 0 ? idx - 1 : endFrame - 1);
        const size_t i1 = wrapInSplice (idx);
        const size_t i2 = wrapInSplice (idx + 1);
        const size_t i3 = wrapInSplice (idx + 2);
        outL = cubic (at (i0, 0), at (i1, 0), at (i2, 0), at (i3, 0), frac);
        outR = cubic (at (i0, 1), at (i1, 1), at (i2, 1), at (i3, 1), frac);
    }

private:
    float at (size_t frame, size_t channel) const noexcept { return frame < used_ ? data_[2 * frame + channel] : 0.0f; }

    std::vector<float> data_;
    size_t capacity_ = 0, used_ = 0;
};

/** Each a switch (LOOP.md, section 3); all off is as written. */
struct Corrections
{
    bool deviceRate = false;     // C1: speed in device samples; the minimum gene 1 ms
    bool speedLaw = false;       // M1
    bool plainLoop = false;      // N1: SIZE below 0.01 plays the splice with one head and a crossfaded seam
    bool cleanStart = false;     // N2: silent while capturing; playback starts afresh when it stops
    bool declick = false;        // N3: 5 ms fades around the gestures
    bool stopPlay = false;       // N4: PLAY toggles STOP
    bool layer = false;          // N5: a layer is written where the loop is heard; OVERDUB off replaces; a gesture ends it
    static Corrections all() noexcept { return { true, true, true, true, true, true, true }; }
};

enum class State { empty, capturing, playing, stopped, overdubbing };      // overdubbing: a layer is written while the loop plays (appended)

/** LOOP. ReelT is Reel in the product (`Loop`, below); LQ-11(b)'s reference gives it a reel that interpolates without the cubic's products, so
    that everything else (positions, windows, fades, pans, random pitches) is the same code. */
template <class ReelT>
class LoopT
{
public:
    static constexpr double kSeconds = 8.0;      // S1
    static constexpr int kVoices = 4;

    Corrections corrections;

    /** Allocates the reel (8 s at the rate), off the audio thread, and empties the loop. At the rate it was prepared at,
        nothing changes and nothing is allocated (S1, LD8). */
    void prepare (double rate)
    {
        const float r = (float) rate;
        const float fs = r > 0.0f ? r : 48000.0f;
        if (fs == sampleRate_ && reel_.capacity() != 0)
            return;
        emptiedByRate_ = reel_.used() != 0 || recording_;
        layering_ = layerSync_ = false;
        sampleRate_ = fs;
        rateRatio_ = 48000.0f / sampleRate_;
        fiveMs_ = (size_t) std::max (1L, std::lround (0.005 * (double) sampleRate_));
        reel_.allocate ((size_t) std::max (0L, std::lround (kSeconds * (double) sampleRate_)));
        splices_.clear();
        recording_ = false;
        recordPosition_ = 0;
        for (auto& v : voices_)
            v = Voice {};
        currentVoice_ = 0;
        grainPhase_ = 0.0f;
        grainStart_ = lastAbsolute_ = plainPos_ = 0.0;
        playing_ = true;
        oneShot_ = false;
        stopFade();
    }

    // The knobs, 0 to 1 (the original's Vari-Speed, Gene-Size, Morph and Slide)
    void setSpeed (float v) noexcept { speed_ = clamp01 (v); }
    void setSize (float v) noexcept { size_ = clamp01 (v); }
    void setDensity (float v) noexcept { density_ = clamp01 (v); }
    void setScan (float v) noexcept { scan_ = clamp01 (v); }

    /** OVERDUB (the original's switch beside REC): how CAPTURE records into a loop that is there. It starts, stops and
        clears nothing. */
    void setOverdub (bool on) noexcept { overdub_ = on; }
    bool overdub() const noexcept { return overdub_; }

    /** CAPTURE: starts a capture that replaces the loop (a logical clear), or stops the one in progress. It cuts at once.
        With OVERDUB on and a loop there (the original's clearAndStartRecording in overdub mode): nothing is cleared and a
        layer starts in the current splice while the loop plays on, as written from the playhead (the splice's start from
        frame 0). N5: from the frame heard in its first sample; from STOPPED the splice plays from its start. */
    void capture() noexcept
    {
        oneShot_ = false;      // the player's (LT-09)
        if (recording_)
        {
            stopCapture();
            return;
        }
        const Splice* s = splices_.currentSplice();
        if (overdub_ && s != nullptr && s->valid() && reel_.used() != 0)
        {
            const size_t at = (size_t) lastAbsolute_;
            recordPosition_ = at > 0 ? at : s->start;
            recording_ = layering_ = true;
            layerSync_ = corrections.layer;
            if (corrections.layer && ! playing_)
                restart();
            return;
        }
        reel_.clear();
        splices_.clear();
        recordPosition_ = 0;
        splices_.addAtEnd (0, 1);
        recording_ = true;
        emptiedByRate_ = false;
        stopFade();
    }

    /** PLAY. As written (the original's startPlayback): if no grain plays, they start again from the splice's start. N4: a
        toggle; from STOPPED the splice plays from its start; while playing, STOP (after N3's fade, which PLAY cancels). */
    void play() noexcept
    {
        oneShot_ = endingShot_ = false;      // the player's: a stop, or a start that loops (LT-09)
        if (! corrections.stopPlay)
        {
            playing_ = true;
            if (reel_.used() != 0 && ! anyVoiceActive())
                retrigger (scan_);
            return;
        }
        if (layering_)
            endCapture();
        if (recording_ || reel_.used() == 0)
            return;
        if (! playing_)
            restart();
        else if (pendingStop_)
        {
            pendingStop_ = false;
            if (! pendingMark_ && ! pendingNext_ && ! pendingClear_ && ! pendingEdit_ && ! pendingUnmark_)
                fadeDir_ = 1;
        }
        else if (fadesGestures())
        {
            pendingStop_ = true;
            fadeDir_ = -1;
        }
        else
            playing_ = false;
    }

    /** The slice trigger (`loop.play_in`; MODULATION-DESIGN-REVIEW.md, section 7, D14 (B), A69). The current splice from its
        start, as PLAY's restart (SCAN's offset in the grains, N3's fade in), played to the end of the current gene, and then
        it stops with N3's fade (the original's Play Gate with a short trigger). From STOPPED at once; while PLAYING, after
        N3's fade out. EMPTY, CAPTURING, OVERDUBBING, or a gesture waiting for its fade: nothing, never queued; but an event
        in a one-shot's closing fade plays the splice again at the fade's end. The gene is the
        splice in the plain loop (N1), one grain's length otherwise; measured by the distance played, so in reverse too.
        PLAY, NEXT, CAPTURE, CLEAR and PANIC are the player's and end a one-shot (LT-09) */
    void trigger() noexcept
    {
        if (recording_ || reel_.used() == 0)      // CAPTURING, OVERDUBBING (a layer is recording_ too), EMPTY: nothing (C7.5)
            return;
        const bool moving = pendingMark_ || pendingNext_ || pendingUnmark_;      // a MARK, a NEXT (A72, OD-9) or CLEAR MARKERS (A74) waiting for N3's fade
        if (! (pendingClear_ || pendingEdit_ || pendingRetrigger_) && (moving || (endingShot_ && pendingStop_)) && (! pendingStop_ || endingShot_))
        {
            // An event in a one-shot's closing fade is not dropped: at the fade's silent end, the splice again. So events
            // at the gene's own rate play every gene, none falling into the fade and lost. Nor one while a MARK or NEXT
            // waits: at the fade's end, after them, the splice they leave current (OD-9: a NEXT and a slice in one
            // interval play the new splice). A stop the player asked for still drops it
            pendingStop_ = endingShot_ = false;
            pendingRetrigger_ = true;
            return;
        }
        if (busy())
            return;
        if (playing_ && fadesGestures())
        {
            pendingRetrigger_ = true;
            fadeDir_ = -1;
            return;
        }
        restart();
        oneShot_ = true;
    }

    /** MARK at the playhead. Under N1 with N3, after the fade. */
    void mark() noexcept { markAt ((size_t) lastAbsolute_); }
    void markAt (size_t frame) noexcept
    {
        if (recording_)
            return;
        if (fadesGestures() && plainMode())
        {
            pendingMark_ = true;
            markFrame_ = frame;
            fadeDir_ = -1;
        }
        else
            splices_.addMarker (frame);
    }

    /** NEXT: the following splice, from its start. Under N1 with N3, after the fade. `player` false is NEXT IN's (A72,
        OD-9): dropped while CAPTURING or OVERDUBBING, and a one-shot goes on in the new splice, its gene counted from there */
    void next (bool player = true) noexcept
    {
        if (! player && recording_)
            return;
        if (player)
            oneShot_ = false;      // the player's (LT-09)
        if (corrections.layer && layering_)
            endCapture();
        if (fadesGestures() && plainMode())
        {
            pendingNext_ = true;
            fadeDir_ = -1;
            return;
        }
        splices_.shiftImmediate();
        retrigger (scan_);
        if (const Splice* s = splices_.currentSplice())
            setAbsolutePosition ((double) s->start);
        plainPos_ = 0.0;
        played_ = 0.0;
    }

    /** CLEAR MARKERS (section 13, A74; the original's CLEAR SPLICES): one splice, the whole recording, every sample kept. As
        the original, nothing while CAPTURING or OVERDUBBING. Without a marker, nothing, not even a fade. While playing the
        plain loop, after N3's fade, as MARK; the playhead keeps its place (WILDBAND's: the original's jumps). It takes the
        MARK and the edit waiting before it; one after it stays. It starts nothing: STOPPED stays STOPPED */
    void clearMarkers() noexcept
    {
        if (recording_ || (splices_.count() < 2 && ! pendingMark_ && ! pendingEdit_))
            return;
        pendingMark_ = pendingEdit_ = false;
        if (fadesGestures() && plainMode())
        {
            pendingUnmark_ = true;
            fadeDir_ = -1;
        }
        else
            unmark();
    }

    /** CLEAR, as written (the original's clearReel): a capture stops, the loop empties, the grains stop. N3: after the fade. */
    void clear() noexcept
    {
        oneShot_ = false;
        if (corrections.layer && layering_)
            endCapture();
        if (fadesGestures())
        {
            pendingClear_ = true;
            fadeDir_ = -1;
            return;
        }
        if (recording_)
            endCapture();
        emptiedByRate_ = false;      // the status says why it is empty: this was not a rate change
        empty();
    }

    /** PANIC (IR8): exact silence from the next sample; a capture stops and keeps what it has; the loop is kept, STOPPED. A
        gesture whose fade it cuts short still acts: a CLEAR empties the loop. */
    void panic() noexcept
    {
        if (recording_)
            endCapture();
        applyPending();
        playing_ = false;
        oneShot_ = false;
        stopFade();
    }

    void process (float inL, float inR, float& outL, float& outR) noexcept
    {
        speedState_ = corrections.speedLaw ? variSpeedM1 (speed_) : variSpeed ((speed_ - 0.5f) * 2.0f);
        morph_ = morphState (density_);
        const Splice* splice = splices_.currentSplice();
        size_t start = 0, end = reel_.used();
        if (splice != nullptr && splice->valid())
        {
            start = splice->start;
            end = std::min (splice->end, reel_.used());
        }
        const float minGene = corrections.deviceRate ? 0.001f * sampleRate_ : kMinGene;
        geneSize_ = std::max (minGene, geneSizeSamples (size_, static_cast<float> (end - start), minGene));
        slide_ = scan_;
        float l = 0.0f, r = 0.0f;
        if (reel_.used() != 0 && playing_ && ! (recording_ && ! layering_ && corrections.cleanStart))
        {
            const bool plain = plainMode();
            if (plain != plain_)      // N1: crossing SIZE 0.01 starts the other at the splice's start, abruptly
            {
                plain_ = plain;
                plainPos_ = 0.0;
                if (! plain)
                {
                    retrigger (0.0f);
                    setAbsolutePosition ((double) start);
                }
            }
            geneEnded_ = false;
            const bool oneShot = oneShot_;      // one started in this sample (at a fade's end) counts from the next
            const bool unmarks = pendingUnmark_;
            if (plain)
                plainLoop (start, end, l, r);
            else
                grains (start, end, l, r);
            if (corrections.declick)
                fade (l, r);
            if (oneShot && oneShot_ && playing_ && ! (unmarks && ! pendingUnmark_))      // not in the sample CLEAR MARKERS acts in: start and end are the old splice's
                endOfGene (start, end);
        }
        if (recording_)
            record (inL, inR);
        outL = l;
        outR = r;
    }

    State state() const noexcept
    {
        if (recording_)
            return layering_ ? State::overdubbing : State::capturing;
        if (reel_.used() == 0)
            return State::empty;
        return playing_ ? State::playing : State::stopped;
    }

    /** process() may return something other than silence. */
    bool sounding() const noexcept { return reel_.used() != 0 && playing_ && ! (recording_ && ! layering_ && corrections.cleanStart); }
    /** A prepare at another rate emptied the loop; cleared by the next capture. */
    bool emptiedByRate() const noexcept { return emptiedByRate_; }

    bool capturing() const noexcept { return recording_; }
    /** How many ends LOOP has played (A72, step 7; OD-17): a voice's gene ending in the grains (the original's endOfGene),
        the splice's period in the plain loop, or a plain one-shot's end. It only grows: END> is an interval in which it moved */
    uint32_t ends() const noexcept { return ends_; }
    /** A layer is being written (State::overdubbing), and the frame its last sample went to (for the overview). */
    bool layering() const noexcept { return layering_; }
    size_t layerFrame() const noexcept { return layerFrame_; }
    size_t capturedFrames() const noexcept { return reel_.used(); }
    size_t capacityFrames() const noexcept { return reel_.capacity(); }
    const Splices& splices() const noexcept { return splices_; }
    const ReelT& reel() const noexcept { return reel_; }
    double playhead() const noexcept { return lastAbsolute_; }

    /** An editor operation (docs/p1/LOOP-EDITOR.md, WILDBAND's own: bookkeeping, not DSP; never saved). Refused while EMPTY,
        CAPTURING or busy (one edit waits at a time), for another revision of the splice list, or where the list refuses it.
        In plain mode while sounding, one that touches the current splice (and every select) acts after N3's fade, as MARK
        and NEXT do there; otherwise at once, as they do. Select plays its splice from the start, as NEXT does; from STOPPED,
        as PLAY does. */
    bool edit (const Edit& e) noexcept
    {
        if (recording_ || reel_.used() == 0 || busy() || e.revision != splices_.revision())
            return false;
        const int k = splices_.target (e);
        if (k < 0)
            return false;
        const int c = splices_.current();
        const bool touches = e.op == Edit::select || k == c || (e.op != Edit::add && k + 1 == c);
        if (touches && fadesGestures() && plainMode())
        {
            pendingEdit_ = true;
            pending_ = e;
            fadeDir_ = -1;
            return true;
        }
        splices_.apply (e);
        if (e.op == Edit::select)
        {
            if (! playing_)
                restart();
            else
            {
                retrigger (scan_);
                if (const Splice* s = splices_.currentSplice())
                    setAbsolutePosition ((double) s->start);
                plainPos_ = 0.0;
            }
        }
        return true;
    }

    // For the editor's display: as the last sample left them
    float ratio() const noexcept { return speedState_.stopped ? 0.0f : speedState_.ratio; }      // signed; 0 in the dead zone
    bool plain() const noexcept { return plainMode(); }
    int grainVoices() const noexcept { return morph_.voices; }
    /** Each grain's absolute position, as grains() reads it, and its window (0 when silent). */
    void grainsView (double (&position)[kVoices], float (&window)[kVoices]) const noexcept
    {
        const Splice* s = splices_.currentSplice();
        const size_t start = s != nullptr && s->valid() ? s->start : 0, end = s != nullptr && s->valid() ? std::min (s->end, reel_.used()) : reel_.used();
        for (int i = 0; i < kVoices; ++i)
        {
            const Voice& v = voices_[(size_t) i];
            position[i] = (double) start;
            window[i] = 0.0f;
            if (end <= start || ! v.active || i >= morph_.voices)
                continue;
            const double len = static_cast<double> (end - start);
            const float gene = std::min (geneSize_, static_cast<float> (end - start));
            const float slideOffset = slide_ * (static_cast<float> (end - start) - gene);
            position[i] = static_cast<double> (start) + wrapRelative (slideOffset + v.position, len);
            window[i] = hann (v.phase);
        }
    }

    /** A gesture or an edit waits for N3's fade. */
    bool busy() const noexcept { return pendingClear_ || pendingUnmark_ || pendingMark_ || pendingNext_ || pendingStop_ || pendingEdit_ || pendingRetrigger_; }

private:
    struct Voice
    {
        double position = 0.0;
        float phase = 0.0f;
        float pan = 0.0f;
        float pitchMod = 1.0f;
        bool active = false;
    };

    /** A layer (the original's SameSplice recording over a loop). As written: at the record head OVERDUB on adds the input
        to the frame, and off blends it by Mix, which the port fixes at 1, so the frame is kept; the head advances a frame a
        sample and wraps at the splice's end. N5: the head starts at the frame heard in the layer's first sample and, in the
        plain loop, wraps with N1's period and writes the seam's two frames, so a layer is heard where it was played;
        OVERDUB off replaces the frame; the head never leaves the splice. */
    void layer (float l, float r) noexcept
    {
        if (! std::isfinite (l) || ! std::isfinite (r))      // S3
            l = r = 0.0f;
        const Splice* s = splices_.currentSplice();
        if (! corrections.layer)
        {
            if (recordPosition_ >= reel_.capacity())
            {
                stopCapture();
                return;
            }
            if (overdub_)
                put (recordPosition_, l, r);
            ++recordPosition_;
            if (s != nullptr && s->valid() && recordPosition_ >= s->end)
                recordPosition_ = s->start;
            return;
        }
        size_t start = 0, end = reel_.used();
        if (s != nullptr && s->valid())
        {
            start = s->start;
            end = std::min (s->end, reel_.used());
        }
        if (end <= start)
            return;
        if (layerSync_)
        {
            recordPosition_ = (size_t) lastAbsolute_;
            layerSync_ = false;
        }
        const size_t length = end - start;
        const size_t seam = plainMode() ? std::min (fiveMs_, length / 4) : 0;
        const size_t period = length - seam;
        if (recordPosition_ < start || recordPosition_ >= start + period)
            recordPosition_ = start;
        put (recordPosition_, l, r);
        if (recordPosition_ - start < seam)
            put (recordPosition_ + period, l, r);
        if (++recordPosition_ >= start + period)
            recordPosition_ = start;
    }

    /** OVERDUB on: the frame plus the input (the original's sum: no coefficient, no limit). Off (N5): the input. */
    void put (size_t frame, float l, float r) noexcept
    {
        if (overdub_)
        {
            float a, b;
            reel_.read (frame, a, b);
            l += a;
            r += b;
        }
        reel_.write (frame, l, r);
        layerFrame_ = frame;
    }

    void record (float l, float r) noexcept
    {
        if (layering_)
        {
            layer (l, r);
            return;
        }
        if (recordPosition_ >= reel_.capacity())
        {
            stopCapture();
            return;
        }
        if (! std::isfinite (l) || ! std::isfinite (r))      // S3
            l = r = 0.0f;
        reel_.write (recordPosition_, l, r);
        ++recordPosition_;
        splices_.extendLast (recordPosition_);
    }

    void stopCapture() noexcept
    {
        const bool layer = layering_;
        endCapture();
        if (corrections.cleanStart && ! layer)      // a layer ends and the loop plays on
            restart();
    }

    void endCapture() noexcept
    {
        if (! layering_)
            splices_.extendLast (recordPosition_);
        recording_ = layering_ = layerSync_ = false;
    }

    void empty() noexcept
    {
        reel_.clear();
        splices_.clear();
        for (auto& v : voices_)
            v = Voice {};
        currentVoice_ = 0;
        grainPhase_ = 0.0f;
        oneShot_ = false;
        stopFade();
    }

    bool plainMode() const noexcept { return corrections.plainLoop && size_ < 0.01f; }
    bool fadesGestures() const noexcept { return corrections.declick && sounding(); }

    /** N2 (and N4's PLAY): the current splice from its start, the grains reset and the random generator reseeded, so a loop
        plays the same on a used instance as on a fresh one; N3's fade in. */
    void restart() noexcept
    {
        random_ = Random {};
        morph_ = morphState (density_);
        retrigger (0.0f);
        const Splice* s = splices_.currentSplice();
        setAbsolutePosition (s != nullptr ? (double) s->start : 0.0);
        plainPos_ = 0.0;
        plain_ = plainMode();
        playing_ = true;
        oneShot_ = false;
        played_ = 0.0;
        stopFade();
        if (corrections.declick)
        {
            fade_ = 0;
            fadeDir_ = 1;
        }
    }

    /** A one-shot's end (D14 (B)): in the grains, a gene's (a voice's window) ended this sample; in the plain loop, the
        splice's period has been played, counted by distance, so a stopped dead zone waits and reverse plays it too, less
        N3's fade at the current speed, so that the fade ends at the period's end and nothing of the splice's start is heard
        again (a splice shorter than two fades excepted: half its period, then the fade). Then it stops as PLAY's stop does:
        after N3's fade, or at once without it (the original) */
    void endOfGene (size_t start, size_t end) noexcept
    {
        bool ended = geneEnded_;
        if (plainMode() && end > start)
        {
            const size_t length = end - start;
            const double ratio = speedState_.stopped ? 0.0 : std::fabs (static_cast<double> (speedState_.ratio));
            const double period = static_cast<double> (length - std::min (fiveMs_, length / 4));
            played_ += ratio;
            // N3's closing fade lasts fiveMs_ samples, so fiveMs_ x the speed of the splice: it starts that far before the
            // period's end. At most half the period: a splice shorter than two fades still sounds, its fade then running on
            const double lead = fadesGestures() ? std::min (static_cast<double> (fiveMs_) * ratio, 0.5 * period) : 0.0;
            ended = played_ + lead >= period;
        }
        if (! ended || pendingStop_)
            return;
        if (plainMode())
            ++ends_;      // A72: a plain one-shot stops before its period wraps; its end is here (a gene's was counted in grains())
        oneShot_ = false;
        if (fadesGestures())
        {
            pendingStop_ = endingShot_ = true;
            fadeDir_ = -1;
        }
        else
            playing_ = false;
    }

    // N3: a raised cosine over 5 ms, by an integer count, exactly 1 at its end; the gestures it delays act at its silent end
    void stopFade() noexcept
    {
        fade_ = fiveMs_;
        fadeDir_ = 0;
        pendingClear_ = pendingUnmark_ = pendingMark_ = pendingNext_ = pendingStop_ = pendingEdit_ = pendingRetrigger_ = endingShot_ = false;
    }

    void fade (float& l, float& r) noexcept
    {
        if (fadeDir_ > 0 && fade_ < fiveMs_)
            ++fade_;
        else if (fadeDir_ < 0 && fade_ > 0)
            --fade_;
        if (fade_ < fiveMs_)
        {
            const float g = 0.5f - 0.5f * std::cos (3.14159265359f * (float) fade_ / (float) fiveMs_);
            l *= g;
            r *= g;
        }
        else if (fadeDir_ > 0)
            fadeDir_ = 0;
        if (fadeDir_ < 0 && fade_ == 0)
            act();
    }

    /** The gestures a fade delayed, in this order; true if CLEAR emptied the loop. */
    bool applyPending() noexcept
    {
        if (pendingClear_)
        {
            empty();
            return true;
        }
        if (pendingEdit_)      // the editor's: it came before any gesture waiting with it
            splices_.apply (pending_);
        if (pendingUnmark_)      // what waited before it went with it (clearMarkers()); a MARK or NEXT here came after
            unmark();
        if (pendingMark_)
            splices_.addMarker (markFrame_);
        if (pendingNext_)
            splices_.shiftImmediate();
        return false;
    }

    /** CLEAR MARKERS on the list, the playheads kept where they are: every position is counted from the current splice's start
        (and SCAN's offset, which follows the splice's and the gene's lengths), so each is counted again from the recording's.
        A one-shot plays on to the recording's end */
    void unmark() noexcept
    {
        const Splice* s = splices_.currentSplice();
        if (s == nullptr)
            return;
        const auto slideIn = [this] (size_t length) {
            const float len = static_cast<float> (length), least = corrections.deviceRate ? 0.001f * sampleRate_ : kMinGene;
            return static_cast<double> (slide_ * (len - std::min (std::max (least, geneSizeSamples (size_, len, least)), len)));
        };
        const size_t start = s->start, length = std::min (s->end, reel_.used()) - start;
        const double was = slideIn (length);
        splices_.clearMarkers();
        const size_t whole = std::min (splices_.currentSplice()->end, reel_.used());
        const double now = slideIn (whole);
        const auto place = [&] (double p) { return static_cast<double> (start) + wrapRelative (was + p, static_cast<double> (length)) - now; };
        for (auto& v : voices_)
            v.position = place (v.position);
        grainStart_ = place (grainStart_);
        const double period = static_cast<double> (whole - std::min (fiveMs_, whole / 4));
        plainPos_ = wrapRelative (static_cast<double> (start) + plainPos_, period);
        played_ = speedState_.ratio < 0.0f ? period - plainPos_ : plainPos_;
    }

    void act() noexcept
    {
        if (layering_)      // a layer started while a gesture waited for its fade
            endCapture();
        const bool stop = pendingStop_, retrigger = pendingRetrigger_, shifted = pendingNext_, keepsPlace = pendingUnmark_ && ! pendingMark_ && ! pendingNext_;
        if (applyPending())
            return;
        pendingUnmark_ = pendingMark_ = pendingNext_ = pendingStop_ = pendingEdit_ = pendingRetrigger_ = endingShot_ = false;
        if (stop)
        {
            playing_ = false;
            fadeDir_ = 0;
            return;
        }
        if (retrigger)      // the slice trigger, at the fade's silent end
        {
            restart();
            oneShot_ = true;
            return;
        }
        if (keepsPlace)      // CLEAR MARKERS (A74): unmark() has put the playhead where it was, in the whole recording
        {
            fadeDir_ = 1;
            return;
        }
        const Splice* s = splices_.currentSplice();
        lastAbsolute_ = s != nullptr ? (double) s->start : 0.0;
        plainPos_ = 0.0;
        if (shifted)      // a one-shot NEXT IN kept plays the new splice's gene (A72)
            played_ = 0.0;
        fadeDir_ = 1;
    }

    /** N1: one head through the splice at SPEED; the seam an equal-gain raised-cosine crossfade of min (5 ms, splice / 4),
        so the period is the splice less the fade. Silent in the dead zone. */
    void plainLoop (size_t start, size_t end, float& outL, float& outR) noexcept
    {
        if (end <= start)
            return;
        const size_t length = end - start;
        const size_t seam = std::min (fiveMs_, length / 4);
        const double period = static_cast<double> (length - seam);
        const double p = plainPos_;
        lastAbsolute_ = static_cast<double> (start) + p;
        if (speedState_.stopped)
            return;
        float l, r;
        reel_.readBounded (static_cast<double> (start) + p, start, end, speedState_.ratio, l, r);
        if (p < static_cast<double> (seam))
        {
            const float w = 0.5f - 0.5f * std::cos (3.14159265359f * static_cast<float> (p / static_cast<double> (seam)));
            float l2, r2;
            reel_.readBounded (static_cast<double> (start) + p + period, start, end, speedState_.ratio, l2, r2);
            l = w * l + (1.0f - w) * l2;
            r = w * r + (1.0f - w) * r2;
        }
        outL = l;
        outR = r;
        const double next = p + static_cast<double> (speedState_.ratio);
        if ((next >= period || next < 0.0) && ! endingShot_)      // the period played, forward or back (A72): an end, unless a one-shot's
            ++ends_;                                               // own end was counted (endOfGene()) and its fade runs on
        plainPos_ = wrapRelative (next, period);
    }

    // The grains (the original's GrainEngine), as written
    bool anyVoiceActive() const noexcept
    {
        for (const auto& v : voices_)
            if (v.active)
                return true;
        return false;
    }

    double playheadRelative() const noexcept
    {
        for (int i = 0; i < kVoices; ++i)
        {
            const int idx = (currentVoice_ - i + kVoices) % kVoices;
            if (voices_[(size_t) idx].active)
                return voices_[(size_t) idx].position;
        }
        return grainStart_;
    }

    void setAbsolutePosition (double pos) noexcept
    {
        lastAbsolute_ = pos;
        grainStart_ = 0.0;
        for (auto& v : voices_)
            v.position = 0.0;
    }

    void retrigger (float offset) noexcept
    {
        for (auto& v : voices_)
            v = Voice {};
        currentVoice_ = 0;
        grainPhase_ = 0.0f;
        grainStart_ = 0.0;
        triggerVoice (0, offset);
    }

    void triggerVoice (int i, float offset) noexcept
    {
        Voice& v = voices_[(size_t) i];
        v.position = grainStart_ + offset;
        v.phase = 0.0f;
        v.active = true;
        v.pitchMod = morph_.pitchRand ? random_.range (1.0f, 2.0f) : 1.0f;
        v.pan = morph_.panning ? random_.bipolar() : 0.0f;
    }

    void triggerNextGene() noexcept
    {
        grainStart_ += geneSize_;
        grainPhase_ = 0.0f;
        triggerVoice (currentVoice_, 0.0f);
        currentVoice_ = (currentVoice_ + 1) % kVoices;
    }

    void grains (size_t start, size_t end, float& outL, float& outR) noexcept
    {
        if (end <= start)
            return;
        const size_t length = end - start;
        const double len = static_cast<double> (length);
        const float gene = std::min (geneSize_, static_cast<float> (length));
        const float slideOffset = slide_ * (static_cast<float> (length) - gene);
        const float speed = corrections.deviceRate ? speedState_.ratio : speedState_.ratio * rateRatio_;
        lastAbsolute_ = wrapAbsolute (static_cast<double> (start) + slideOffset + playheadRelative(),
                                      static_cast<double> (start), static_cast<double> (start + length), len);
        if (speedState_.stopped)
            return;
        const int numVoices = morph_.voices;
        const float voiceGain = 1.0f / std::sqrt (static_cast<float> (numVoices));
        for (int i = 0; i < numVoices && i < kVoices; ++i)
        {
            Voice& v = voices_[(size_t) i];
            if (! v.active)
                continue;
            const float window = hann (v.phase);
            const double readPos = static_cast<double> (start) + slideOffset + v.position;
            const double relPos = wrapRelative (readPos - static_cast<double> (start), len);
            float l, r;
            reel_.readBounded (static_cast<double> (start) + relPos, start, end, speed * v.pitchMod, l, r);
            l *= window * voiceGain;
            r *= window * voiceGain;
            if (morph_.panning && numVoices > 2)
            {
                const float panL = std::cos ((v.pan + 1.0f) * 0.25f * 3.14159265359f);
                const float panR = std::sin ((v.pan + 1.0f) * 0.25f * 3.14159265359f);
                const float mono = (l + r) * 0.5f;
                l = mono * panL;
                r = mono * panR;
            }
            outL += l;
            outR += r;
            v.position += speed * v.pitchMod;
            v.phase += std::fabs (speed) / gene;
            v.position = wrapRelative (v.position, len);
            if (v.phase >= 1.0f)
            {
                v.active = false;
                geneEnded_ = true;      // the original's endOfGene
                ++ends_;                // and its EOSG (A72)
            }
        }
        triggers (gene, speed);
    }

    void triggers (float gene, float speed) noexcept
    {
        const float overlap = morph_.overlap;
        if (overlap <= 0.0f)
        {
            if (! voices_[0].active)
            {
                grainPhase_ += std::fabs (speed) / gene;
                if (grainPhase_ >= 1.0f - overlap)
                {
                    grainPhase_ = 0.0f;
                    triggerNextGene();
                }
            }
            return;
        }
        const float interval = 1.0f / overlap;
        grainPhase_ += std::fabs (speed) / gene;
        if (grainPhase_ >= interval)
        {
            grainPhase_ -= interval;
            const int nextVoice = (currentVoice_ + 1) % kVoices;
            for (int i = 0; i < kVoices; ++i)
            {
                const int idx = (nextVoice + i) % kVoices;
                if (! voices_[(size_t) idx].active)
                {
                    triggerVoice (idx, (1.0f - grainPhase_) * gene);
                    currentVoice_ = idx;
                    break;
                }
            }
        }
    }

    ReelT reel_;
    float sampleRate_ = 48000.0f, rateRatio_ = 1.0f;
    Splices splices_;
    bool recording_ = false, overdub_ = false, layering_ = false, layerSync_ = false;
    size_t recordPosition_ = 0, layerFrame_ = 0;

    // The knobs
    float speed_ = 0.5f, size_ = 0.0f, density_ = 0.3f, scan_ = 0.0f;

    // The grains' parameters, as the original sets them each sample
    float geneSize_ = 48000.0f, slide_ = 0.0f;
    Speed speedState_;
    Morph morph_;

    // The grains' state
    std::array<Voice, kVoices> voices_ {};
    int currentVoice_ = 0;
    double grainStart_ = 0.0;
    float grainPhase_ = 0.0f;
    double lastAbsolute_ = 0.0;
    Random random_;

    // The corrections' state
    bool playing_ = true, plain_ = false, emptiedByRate_ = false;
    double plainPos_ = 0.0;
    size_t fiveMs_ = 240, fade_ = 240, markFrame_ = 0;
    int fadeDir_ = 0;
    bool pendingClear_ = false, pendingUnmark_ = false, pendingMark_ = false, pendingNext_ = false, pendingStop_ = false, pendingEdit_ = false;
    // The slice trigger (A69): one waiting for its fade out; a one-shot playing, and how far it has played; a gene's end
    uint32_t ends_ = 0;      // ends() (A72)
    bool pendingRetrigger_ = false, oneShot_ = false, geneEnded_ = false, endingShot_ = false;      // endingShot_: the pending stop is a one-shot's end
    double played_ = 0.0;
    Edit pending_;
};
using Loop = LoopT<Reel>;

} // namespace loop

#pragma clang diagnostic pop
#pragma STDC FP_CONTRACT DEFAULT

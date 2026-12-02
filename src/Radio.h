// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// WILDBAND P0 radio receiver: one HTTP(S) Icecast/Shoutcast-style stream -> AudioToolbox decode and resample ->
// bounded PCM ring -> audio thread. Everything except read() runs on the receiver's own thread.
// What is and is not supported: docs/p0/RADIO-COMPATIBILITY.md
#pragma once

#include <juce_core/juce_core.h>

namespace wildband
{

class Radio final : private juce::Thread
{
public:
    enum class State { Idle, Connecting, Buffering, Playing, Reconnecting, Failed };

    Radio();
    ~Radio() override;

    /** Any non-audio thread. Switches to `url` (empty = stop); whatever is playing fades out at once. */
    void tune (const juce::String& url);
    /** Like tune(), but not a station request by the player: no tuner static, no request count. For resuming a station
        after the plugin was suspended or re-prepared, which is housekeeping, not a musical retune. */
    void resume (const juce::String& url);
    /** Sample rate read() must deliver. A change restarts the stream; the audio thread is never involved. */
    void setOutputRate (double fs);

    /** Audio thread only: always fills n samples; silence while nothing is playing. Wait-free. */
    void read (float* left, float* right, int n) noexcept;
    /** The plug-in's PANIC, from any thread, the audio thread included: from now on read() delivers silence, whatever
        is playing or buffered, and no tuner static, until unhush() answers it after the revocation that stopped the
        receiver; then whatever is still fading is cut, and only a station asked for after that is heard. Wait-free.
        The standalone never calls it. docs/p1/PANIC-FIX.md, tools/panic_interleavings.py */
    void hush() noexcept { hushes.fetch_add (1); }
    /** How many hush() calls so far: read just before the revocation that answers them. */
    int hushCount() const noexcept { return hushes.load(); }
    /** Any non-audio thread, after that revocation: the first `answered` hushes may end, once what was playing has faded. */
    void unhush (int answered) noexcept { int r = released.load(); while (r < answered && ! released.compare_exchange_weak (r, answered)) {} }

    State state() const noexcept;
    juce::String detail() const;                 // codec and station on success, the reason on failure
    double bufferedSeconds() const noexcept;
    std::atomic<int> underruns { 0 }, reconnects { 0 }, connects { 0 };   // connects: connection attempts started

    /** How much of the sound is missing because the receiver is fetching a station the player just asked for:
        0 while a station plays, rising to 1 as the old one fades, back to 0 as the new one fades in. Stays 0 for a
        spontaneous dropout of a station that was playing, and when idle or failed. The tuner static follows this,
        so it lasts exactly as long as the real wait. Written by read(). */
    std::atomic<float> tuneGap { 0.0f };
    /** Changes with every STATION request (tune), and only then: a restart caused by a sample-rate or device change
        is not a request. The engine restarts the static's time limit on it. */
    int request() const noexcept { return tuneCount.load (std::memory_order_relaxed); }

    static const char* name (State) noexcept;

private:
    struct Session;
    enum class Phase { Idle, Connecting, Streaming, Reconnecting, Failed };
    enum class End { Superseded, Retry, Fatal };

    void run() override;
    void request (const juce::String& url, bool deliberate);
    End runSession (const juce::String& url, double fs, int myGen, int depth);
    bool push (const float* interleaved, int frames, int channels, int myGen);
    void setDetail (const juce::String&);
    bool current (int myGen) const noexcept { return ! threadShouldExit() && gen.load() == myGen; }

    static constexpr int kCapacity = 192000 * 8;     // ring size; 6 s of it is used at any rate
    juce::AbstractFifo fifo { kCapacity };
    juce::HeapBlock<float> ringL, ringR;

    juce::CriticalSection lock;                      // url, detailText, activeStream; never taken by read()
    juce::String url, detailText;
    juce::WebInputStream* activeStream = nullptr;

    std::atomic<int> gen { 0 };                      // bumped by tune() / setOutputRate()
    std::atomic<int> hushes { 0 }, released { 0 };   // hush() calls, and how many of them a revocation has answered
    std::atomic<int> sessionGen { -1 };              // generation the receiver thread is now decoding
    std::atomic<int> ackGen { -1 };                  // generation the audio thread has flushed for
    std::atomic<double> rate { 48000.0 };
    std::atomic<Phase> phase { Phase::Idle };
    std::atomic<bool> readerPlaying { false }, gotAudio { false };

    static constexpr int kSettleMs = 150;            // requests closer together than this are coalesced into the last one
    std::atomic<bool> burst { false };
    std::atomic<int> tuneCount { 0 };
    std::atomic<int> wantedGen { -1 };               // generation of the latest station request (set by tune only)
    std::atomic<juce::uint32> lastTuneMs { 0 };

    // audio thread state
    int readerGen = -1;
    bool playing = false, playedThisGen = false;
    int playedGen = -1;                              // newest generation that has actually played
    float gain = 0.0f;
    int quietThrough = 0;                            // hushes whose silence has ended
};

} // namespace wildband

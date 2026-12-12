// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// May a receiver hold a network connection right now? docs/p1/PLUGIN-RECEIVE.md
// Two independent parts: AUTHORISATION (the user explicitly asked receiver i to receive - only RECEIVE on/off, PANIC,
// state restore and destruction change it) and HOST (is the host processing in real time, so a connection is useful).
// A receiver connects iff it is authorised AND the host is live. Host activity never authorises anything.
// Pure logic, no JUCE, message thread only; written for several receivers (A, B).
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <utility>

namespace wildband
{

class ReceiverControl
{
public:
    static constexpr int kReceivers = 2;
    static constexpr double kStartWithinSeconds = 0.5;     // the host counts as live if it called back this recently
    static constexpr double kSuspendAfterSeconds = 5.0;    // ...and stops counting after this long without a callback
    static constexpr double kReleaseGraceSeconds = 0.5;    // a release followed at once by a prepare keeps the connection

    // ---- authorisation: explicit user intent, runtime only
    void setReceive (int receiver, bool on) noexcept { if (valid (receiver)) authorise (receiver, on); }
    void toggleReceive (int receiver) noexcept { if (valid (receiver)) authorise (receiver, ! authorised[(size_t) receiver]); }
    void revokeAll() noexcept { authorised.fill (false); }                 // RECEIVE off everywhere: restore, destruction, PANIC
    bool receiving (int receiver) const noexcept { return valid (receiver) && authorised[(size_t) receiver]; }
    /** How many times RECEIVE has been turned on: the user's button or MIDI toggle, nothing else (PR-5). The instrument
        releases STRIKE's PANIC hold when it changes (PR-4) */
    int grants() const noexcept { return granted; }

    // ---- host activity: resource management only
    struct HostSnapshot
    {
        bool prepared = false;          // between prepareToPlay and releaseResources
        bool offline = false;           // prepared for offline, or the host says it is rendering offline now
        double lastCallback = -1.0;     // seconds, wall clock; negative if none since construction
        double releasedAt = -1.0;       // seconds, wall clock, of the latest releaseResources; negative if none
    };
    void updateHost (double now, const HostSnapshot& h) noexcept
    {
        if (h.offline) { live = false; return; }
        if (! h.prepared)
        {
            if (live && h.releasedAt >= 0.0 && now - h.releasedAt < kReleaseGraceSeconds) return;   // grace: a re-initialise
            live = false;
            return;
        }
        const bool recent = h.lastCallback >= 0.0 && now - h.lastCallback <= kStartWithinSeconds;
        if (live) { if (h.lastCallback < 0.0 || now - h.lastCallback > kSuspendAfterSeconds) live = false; }
        else live = recent;
    }
    bool hostLive() const noexcept { return live; }

    /** The decision: should receiver i hold a connection now? */
    bool shouldConnect (int receiver) const noexcept { return receiving (receiver) && live; }

private:
    static bool valid (int r) noexcept { return r >= 0 && r < kReceivers; }
    void authorise (int r, bool on) noexcept { granted += on && ! authorised[(size_t) r]; authorised[(size_t) r] = on; }
    std::array<bool, kReceivers> authorised {};
    int granted = 0;
    bool live = false;
};

/** C6.5 (D13, provisional): when a receiver may ask for a station that a trigger chose: 1 s after its last request, and at
    most 20 requests in any 60 s. A request the user makes counts here and never waits. It only ever delays a request:
    RECEIVE alone allows one. The receiver's own retries, and the second connection a playlist takes, are not counted.
    Message thread only; `now` in seconds, any steady clock. */
class RequestBudget
{
public:
    static constexpr double kApart = 1.0, kWindow = 60.0;
    static constexpr size_t kMost = 20;
    RequestBudget() noexcept { asked.fill (-1.0e9); }
    bool allows (double now) const noexcept { return now - asked[(oldest + kMost - 1) % kMost] >= kApart && now - asked[oldest] >= kWindow; }
    void spend (double now) noexcept { asked[oldest] = now; oldest = (oldest + 1) % kMost; }

private:
    std::array<double, kMost> asked;      // the last requests' times, the oldest at `oldest`
    size_t oldest = 0;
};

/** RECEIVE requests from MIDI: the audio thread publishes, the message thread takes. One atomic word, so the order of
    PANIC, toggles and revocations is never lost between two atomics:
      bits 32-63 epoch: how many times an explicit RECEIVE on/off, PANIC or state restore has superseded MIDI requests
      bit 31     a PANIC (CC 120) was seen
      bits 0-30  toggles of the mapped control seen AFTER the latest PANIC, in this epoch
    A block notes the epoch when it begins, before it looks at any MIDI, and publishes its toggles only if the epoch is
    still the same: what it scanned before (or while) being superseded is stale and is dropped, however late it
    publishes. A block that begins afterwards carries new gestures. A block's events count as made when it begins: a
    plugin cannot know better.
    Precedence is deterministic. A PANIC anywhere in a block discards every toggle of that block, whatever their order
    within it, and every toggle still pending from earlier blocks. Toggles in later blocks count again. A PANIC is never
    stale: it only ever takes RECEIVE away, so it lands whatever the epoch, and outlives discardToggles().
    The message thread calls take() and discardToggles() only under the lock that also guards ReceiverControl, so what
    was taken before a revocation is applied before it. */
class ReceiveRequests
{
public:
    static constexpr uint32_t kPanic = 0x80000000u, kCount = 0x7fffffffu;
    struct Taken { bool panic = false; uint32_t toggles = 0; };

    /** Audio thread, first thing in a block (before the MIDI and the mapping are read): the epoch its toggles belong to. */
    uint32_t beginBlock() const noexcept { return (uint32_t) (word.load (std::memory_order_acquire) >> 32); }
    /** Audio thread, once per block, after scanning the block's MIDI, with what beginBlock() returned. Lock-free: it
        repeats only if another thread changed the word in between (a timer pass at 30 Hz, or a user's revocation). */
    void publishBlock (uint32_t epoch, uint32_t toggles, bool panic) noexcept
    {
        if (toggles == 0 && ! panic) return;
        auto v = word.load (std::memory_order_acquire);
        uint64_t next;
        do
        {
            if (panic) next = (v & kEpoch) | kPanic;
            else if ((uint32_t) (v >> 32) != epoch) return;             // superseded since the block began
            else next = (v & (kEpoch | kPanic)) | (((uint32_t) v + toggles) & kCount);
        }
        while (! word.compare_exchange_weak (v, next, std::memory_order_acq_rel, std::memory_order_acquire));
    }
    /** Message thread (or any non-audio thread), under the receiver lock: supersedes every toggle made so far, published
        or still inside a block in progress. A new epoch begins. A pending PANIC stays. */
    void discardToggles() noexcept
    {
        auto v = word.load (std::memory_order_acquire);
        while (! word.compare_exchange_weak (v, ((v & kEpoch) + kOneEpoch) | (v & kPanic), std::memory_order_acq_rel, std::memory_order_acquire)) {}
    }
    /** Message thread, under the receiver lock. Not a revocation: the epoch stays, so a block in progress still counts. */
    Taken take() noexcept
    {
        const auto v = word.fetch_and (kEpoch, std::memory_order_acq_rel);
        return { (v & kPanic) != 0, (uint32_t) v & kCount };
    }
    /** Applies what was taken to receiver 0: a PANIC revokes first, then an odd number of later toggles turns
        RECEIVE on (or off). Returns true if a PANIC was applied. */
    static bool applyTo (ReceiverControl& control, Taken t) noexcept
    {
        if (t.panic) control.revokeAll();
        if ((t.toggles & 1u) != 0) control.toggleReceive (0);
        return t.panic;
    }

private:
    static constexpr uint64_t kOneEpoch = 1ull << 32, kEpoch = ~(kOneEpoch - 1);
    std::atomic<uint64_t> word { 0 };
    static_assert (std::atomic<uint64_t>::is_always_lock_free);         // the audio thread never waits for a lock
};

/** The MIDI control mapped to RECEIVE, and whether LEARN is waiting for one. One atomic word, written by LEARN (audio
    thread), by a state restore and by the test aid (any non-audio thread):
      bits 0-7 controller + 1 (0 = none), bits 8-15 note + 1 (0 = none), bit 16 LEARN armed
    restore() always wins: it stores a whole new word with LEARN cleared, so a LEARN capture that has not completed
    can no longer land (captureLearn succeeds only while the LEARN bit is still set). */
class ReceiveMapping
{
public:
    void restore (int cc, int note) noexcept { word.store (pack (cc, note, false), std::memory_order_release); }
    void armLearn() noexcept
    {
        auto v = word.load (std::memory_order_acquire);
        while (! word.compare_exchange_weak (v, v | kLearn, std::memory_order_acq_rel)) {}
    }
    /** Audio thread: if LEARN is armed, map this control (cc or note, the other -1) and disarm. */
    bool captureLearn (int cc, int note) noexcept
    {
        auto v = word.load (std::memory_order_acquire);
        while ((v & kLearn) != 0)
            if (word.compare_exchange_weak (v, pack (cc, note, false), std::memory_order_acq_rel)) return true;
        return false;
    }
    bool learning() const noexcept { return (word.load (std::memory_order_acquire) & kLearn) != 0; }
    struct Mapped { int cc = -1, note = -1; };
    Mapped current() const noexcept          // both from one load: never one control of two different mappings
    {
        const auto v = word.load (std::memory_order_acquire);
        return { (int) (v & 0xffu) - 1, (int) ((v >> 8) & 0xffu) - 1 };
    }
    int cc() const noexcept { return current().cc; }
    int note() const noexcept { return current().note; }

private:
    static constexpr uint32_t kLearn = 0x10000u;
    static uint32_t field (int v, int max) noexcept { return v >= 0 && v <= max ? (uint32_t) (v + 1) : 0u; }
    static uint32_t pack (int cc, int note, bool learn) noexcept { return field (cc, 119) | (field (note, 127) << 8) | (learn ? kLearn : 0u); }
    std::atomic<uint32_t> word { 0 };
};

/** One MIDI message against RECEIVE's mapping, for both formats: the plug-ins scan each audio block with it, the
    standalone each message from its MIDI inputs (docs/p1/STANDALONE-RECEIVE.md, SR-01). It only counts: the caller
    publishes once (ReceiveRequests::publishBlock). Returns true if the message was RECEIVE's or PANIC's, which the
    instrument must then not see. cc: the controller number or -1; noteOn / noteOff: the note or -1.
    While offline (a plug-in rendering faster than real time) the mapped control is consumed but never counts and LEARN
    does not capture, so offline MIDI can neither grant RECEIVE nor leave an authorisation behind. PANIC (CC 120) counts
    offline too: it only ever takes RECEIVE away. One thread only (the audio thread, or the standalone's MIDI thread). */
class ReceiveMidi
{
public:
    bool scan (ReceiveMapping& mapping, int cc, int value, int noteOn, int noteOff, bool offline, uint32_t& toggles, bool& panicSeen) noexcept
    {
        const int previous = cc >= 0 ? std::exchange (lastCc[(size_t) cc], (uint8_t) value) : 0;   // every controller, mapped or not
        if (cc == 120) { panicSeen = true; return true; }
        if (! offline && (cc >= 0 || noteOn >= 0) && mapping.captureLearn (cc, noteOn))
        {
            if (cc >= 0) lastCc[(size_t) cc] = 127;     // the message that taught it does not also toggle it
            return true;
        }
        if (cc >= 0 && cc == mapping.cc())
        {
            if (! offline && value >= 64 && previous < 64) ++toggles;
            return true;
        }
        if (noteOn >= 0 && noteOn == mapping.note()) { if (! offline) ++toggles; return true; }
        if (noteOff >= 0 && noteOff == mapping.note()) return true;
        return false;
    }

private:
    std::array<uint8_t, 128> lastCc {};      // each controller's last value, so a new mapping never inherits another control's
};

} // namespace wildband

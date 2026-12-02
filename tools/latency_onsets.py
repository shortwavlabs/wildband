#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
"""What a host did with a plug-in's latency, measured from a bounce (docs/p1/LOGIC-OWNER-CHECKLIST.md, part C). It assumes nothing about which track a
host delays or advances: it reports where each of the two is.

One stereo PCM WAV: the left channel a click at every gate, the right channel the plug-in, its LEVEL automated from 0 up at every gate and down again
half way to the next. Positions are relative to where the gates were written (--first, --every, seconds from the start of the file):
  click    the sample of its peak, exactly
  plug-in  where the mean power over the gates first reaches a tenth of its plateau (mean over 40 to 60 ms), with the standard error from 200 resamples
LEVEL is smoothed over 15 ms and the host may place automation per buffer, so the plug-in's figure by itself is not a latency. The difference
between two bounces that differ only in the host's compensation is what the host did.
  latency_onsets.py --first 4 --every 1 --count 32 off.wav on.wav ...
  latency_onsets.py --self-test
"""
import argparse, math, os, random, struct, sys, tempfile, wave


def window(w, start, count):
    """`count` frames from `start` as two lists of floats (silence outside the file)."""
    left, right = [0.0] * count, [0.0] * count
    first, last = max(0, start), min(w.getnframes(), start + count)
    if first >= last:
        return left, right
    w.setpos(first)
    raw, size, channels = w.readframes(last - first), w.getsampwidth(), w.getnchannels()
    scale = float(1 << (8 * size - 1))
    for i in range(last - first):
        at = i * size * channels
        left[first - start + i] = int.from_bytes(raw[at:at + size], "little", signed=True) / scale
        right[first - start + i] = int.from_bytes(raw[at + size:at + 2 * size], "little", signed=True) / scale
    return left, right


def onset(gates, step, before):
    """Samples after the gate at which the mean power reaches a tenth of its plateau; `gates`: lists of power per bin of `step` samples."""
    bins = len(gates[0])
    mean = [sum(g[b] for g in gates) / len(gates) for b in range(bins)]
    plateau = [m for b, m in enumerate(mean) if 0.04 <= (b * step - before) / RATE[0] < 0.06]
    if not plateau or sum(plateau) <= 0.0:
        return None
    limit = 0.1 * sum(plateau) / len(plateau)
    for b in range(1, bins):
        if mean[b] >= limit:
            part = (limit - mean[b - 1]) / max(1e-30, mean[b] - mean[b - 1])
            return (b - 0.5 + min(1.0, max(0.0, part))) * step - before
    return None


RATE = [44100]


def measure(path, first, every, count):
    with wave.open(path, "rb") as w:
        if w.getnchannels() != 2:
            raise SystemExit(path + ": not stereo")
        fs = RATE[0] = w.getframerate()
        before, length, step = int(0.02 * fs), int(0.08 * fs), max(1, fs // 4000)
        clicks, gates = [], []
        for k in range(count):
            at = round((first + k * every) * fs)
            left, right = window(w, at - before, length)
            peak = max(range(length), key=lambda i: abs(left[i]))
            if abs(left[peak]) > 0.01:
                clicks.append(peak - before)
            gates.append([sum(right[b * step + i] ** 2 for i in range(step)) for b in range(length // step)])
    value = onset(gates, step, before)
    rng, resampled = random.Random(1), []
    for _ in range(200):
        r = onset([gates[rng.randrange(count)] for _ in range(count)], step, before)
        if r is not None:
            resampled.append(r)
    if value is None or len(resampled) < 150 or len(clicks) != count:
        return {"fs": fs, "click": None, "gate": None, "error": "clicks found %d of %d; onset %s" % (len(clicks), count, value)}
    m = sum(resampled) / len(resampled)
    return {"fs": fs, "click": sum(clicks) / count, "spread": max(clicks) - min(clicks), "gate": value, "se": math.sqrt(sum((r - m) ** 2 for r in resampled) / len(resampled)), "error": None}


def report(paths, first, every, count):
    base, ok = None, True
    for path in paths:
        r = measure(path, first, every, count)
        if r["error"]:
            print("%-28s INCONCLUSIVE: %s" % (os.path.basename(path), r["error"]))
            ok = False
            continue
        d = r["gate"] - r["click"]
        line = "%-28s %d Hz: click %+.1f samples from its place (spread %d); plug-in %+.1f (standard error %.1f); plug-in after click %+.1f" % (os.path.basename(path), r["fs"], r["click"], r["spread"], r["gate"], r["se"], d)
        if r["se"] > 0.0005 * r["fs"]:
            line += "  INCONCLUSIVE: the standard error is over half a millisecond; more gates, or a steadier station"
            ok = False
        if base is None:
            base = (r, d)
        else:
            e = math.hypot(r["se"], base[0]["se"])
            line += "\n%-28s against the first: click moved %+.1f, plug-in moved %+.1f (+-%.1f), so the plug-in stands %+.1f (+-%.1f) samples elsewhere relative to the click" % ("", r["click"] - base[0]["click"], r["gate"] - base[0]["gate"], 2 * e, d - base[1], 2 * e)
        print(line)
    return 0 if ok else 1


def self_test():
    """Synthetic bounces: the click moved, the plug-in moved, both, neither. The tool has to say which."""
    fs, count, every, first = 44100, 32, 0.25, 0.5
    failures = 0
    with tempfile.TemporaryDirectory() as folder:
        def write(name, click, gate, seed):
            rng = random.Random(seed)
            n = int((first + count * every + 0.5) * fs)
            left, right = [0.0] * n, [0.0] * n
            for k in range(count):
                at = round((first + k * every) * fs)
                left[at + click] = 0.9
                for i in range(int(0.5 * every * fs)):
                    e = 1.0 - math.exp(-i / (0.015 * fs))
                    right[at + gate + i] = 0.3 * e * e * rng.gauss(0, 1)
            path = os.path.join(folder, name)
            with wave.open(path, "wb") as w:
                w.setnchannels(2); w.setsampwidth(3); w.setframerate(fs)
                w.writeframes(b"".join(struct.pack("<i", int(max(-1.0, min(1.0, v)) * 8388607))[:3] for pair in zip(left, right) for v in pair))
            return path
        base = measure(write("base.wav", 0, 102, 1), first, every, count)
        for name, click, gate, moved in (("the click delayed", 102, 102, -102), ("the plug-in advanced", 0, 0, -102), ("nothing moved", 0, 102, 0), ("both by 50", 50, 152, 0)):
            r = measure(write("x.wav", click, gate, 2), first, every, count)
            e = 3 * math.hypot(r["se"], base["se"])
            got = (r["gate"] - r["click"]) - (base["gate"] - base["click"])
            good = r["error"] is None and r["click"] - base["click"] == click and abs(got - moved) <= e and e < 0.0015 * fs and abs((r["gate"] - base["gate"]) - (gate - 102)) <= e
            failures += not good
            print("  %s  %s: click moved %+.0f, plug-in %+.1f, relative %+.1f (wanted %+d, within %.1f)" % ("pass" if good else "FAIL", name, r["click"] - base["click"], r["gate"] - base["gate"], got, moved, e))
        empty = measure(write("y.wav", 0, 102, 3), 100.0, every, count)
        failures += empty["error"] is None
        print("  %s  nothing where the gates should be is inconclusive, not a number" % ("pass" if empty["error"] else "FAIL"))
    return 1 if failures else 0


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--first", type=float, default=4.0)
    p.add_argument("--every", type=float, default=1.0)
    p.add_argument("--count", type=int, default=32)
    p.add_argument("--self-test", action="store_true")
    p.add_argument("files", nargs="*")
    a = p.parse_args()
    sys.exit(self_test() if a.self_test else report(a.files, a.first, a.every, a.count) if a.files else 2)

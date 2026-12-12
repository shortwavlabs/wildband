#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
"""D7's measures (docs/p2/ROUTING.md, section 16.3): how a render differs from the one it is compared with.

  python3 -I tools/d7_measures.py verify DIGESTS ORACLE_INC A51_RECORD
      A51's samples against what was recorded: DIGESTS is `wildband_routing_tests --digests <a51 folder>`'s output;
      RT-01's files against the oracle (tests/RoutingOracleDigests.inc), the others against A51-oracle-renders.txt.
  python3 -I tools/d7_measures.py compare OLD_DIR NEW_DIR [--wav DIR]
      every .f32 file (stereo interleaved, 32-bit float) present in both, OLD the reference. With --wav, each case that
      is not exact or rounding-level is written as a level-matched pair for listening (16-bit WAV, the new one scaled by
      the least-squares gain).
  python3 -I tools/d7_measures.py pack OUT_DIR LIST
      the listening pack (section 16.9): LIST has one line per pair, `label old.f32 new.f32 [original]`. Each pair is
      written as <label>-a.wav (the old render) and <label>-b-matched.wav (the new one times the ratio of the two
      renders' RMS over the whole render, not a least-squares gain); with `original`, also <label>-b-original.wav (the
      new one at its own level). Where a file would pass 0 dBFS, every file of that pair is scaled by the same headroom.
      Prints each file's sha256, the gain and the headroom.

The classes describe; they decide nothing (the re-baseline is the owner's, R3).
"""
import re
import sys
import wave
from pathlib import Path

import numpy as np

RATES = (44100, 48000, 96000)


def db(x):
    return 20.0 * np.log10(x) if x > 0 else float("-inf")


def read(path):
    a = np.fromfile(path, dtype="<f4")
    return a.reshape(-1, 2).astype(np.float64)


def rate_of(name):
    m = re.search(r"-(\d+)\.f32$", name)
    return int(m.group(1)) if m else 48000


def third_octaves(x, fs):
    """Energy per third-octave band (centres 25 Hz to 20 kHz, below Nyquist), from the mono sum's spectrum."""
    mono = x.sum(axis=1)
    spec = np.abs(np.fft.rfft(mono)) ** 2
    freqs = np.fft.rfftfreq(len(mono), 1.0 / fs)
    centres = [1000.0 * 2.0 ** (k / 3.0) for k in range(-16, 14)]
    out = []
    for c in centres:
        lo, hi = c / 2.0 ** (1 / 6), c * 2.0 ** (1 / 6)
        if hi >= fs / 2:
            break
        out.append((c, spec[(freqs >= lo) & (freqs < hi)].sum()))
    return out


def measure(old, new, fs):
    n = min(len(old), len(new))
    old, new = old[:n], new[:n]
    d = new - old
    differ = np.any(d != 0, axis=1)
    if not differ.any():
        return {"class": "exact", "frames": n}
    first = int(np.argmax(differ))
    sig_rms = np.sqrt(np.mean(old ** 2))
    d_rms, d_peak = np.sqrt(np.mean(d ** 2)), np.max(np.abs(d))
    nn = float(np.sum(new * new))
    g = float(np.sum(old * new) / nn) if nn > 0 else 0.0
    res = old - g * new
    res_rms = np.sqrt(np.mean(res ** 2))
    a, b = old.sum(axis=1), new.sum(axis=1)
    size = 1 << int(np.ceil(np.log2(2 * n)))
    xc = np.fft.irfft(np.fft.rfft(a, size) * np.conj(np.fft.rfft(b, size)), size)
    k = int(np.argmax(xc))
    lag = k if k < size // 2 else k - size          # > 0: the new render is early
    w = max(1, int(round(0.010 * fs)))
    windows = []
    for s in range(0, n - w + 1, w):
        r = np.sqrt(np.mean(d[s:s + w] ** 2))
        if sig_rms > 0 and r > sig_rms * 10 ** (-60 / 20):
            windows.append(s / fs)
    bands = []
    if sig_rms > 0:
        for (c, es), (_, er) in zip(third_octaves(old, fs), third_octaves(res, fs)):
            if es > 0:
                bands.append((c, 10 * np.log10(er / es) if er > 0 else float("-inf")))
    gain_db = db(abs(g)) if g != 0 else float("-inf")
    rel_res = db(res_rms / sig_rms) if sig_rms > 0 else float("inf")
    rounding = lag == 0 and abs(gain_db) <= 0.01 and rel_res <= -90.0
    worst = max(bands, key=lambda t: t[1]) if bands else (0, float("-inf"))
    return {
        "class": "rounding-level" if rounding else "change in sound",
        "frames": n, "first": first, "first_s": first / fs, "share": float(differ.mean()),
        "d_peak_dbfs": db(d_peak), "d_rms_dbfs": db(d_rms), "d_rel_db": db(d_rms / sig_rms) if sig_rms > 0 else float("inf"),
        "gain": g, "gain_db": gain_db, "res_rel_db": rel_res, "lag": lag,
        "windows": len(windows), "first_window_s": windows[0] if windows else None, "last_window_s": windows[-1] if windows else None,
        "worst_band_hz": worst[0], "worst_band_db": worst[1], "sig_rms_dbfs": db(sig_rms),
    }


def write_wav(path, x, fs):
    y = np.clip(x, -1.0, 1.0)
    with wave.open(str(path), "wb") as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(fs)
        f.writeframes((y * 32767.0).astype("<i2").tobytes())


def compare(old_dir, new_dir, wav_dir=None):
    old_dir, new_dir = Path(old_dir), Path(new_dir)
    names = sorted({p.name for p in old_dir.glob("*.f32")} & {p.name for p in new_dir.glob("*.f32")})
    counts = {}
    for name in names:
        fs = rate_of(name)
        old, new = read(old_dir / name), read(new_dir / name)
        m = measure(old, new, fs)
        counts[m["class"]] = counts.get(m["class"], 0) + 1
        if m["class"] == "exact":
            print(f"{name:24s} exact ({m['frames']} frames)")
            continue
        fw = "-" if m["first_window_s"] is None else f"{m['first_window_s']:.2f}..{m['last_window_s']:.2f} s"
        print(f"{name:24s} {m['class']}: from {m['first_s']:.4f} s, {100 * m['share']:.1f} % differ; "
              f"diff peak {m['d_peak_dbfs']:.1f} dBFS, RMS {m['d_rms_dbfs']:.1f} dBFS ({m['d_rel_db']:.1f} dB re signal {m['sig_rms_dbfs']:.1f} dBFS); "
              f"gain {m['gain_db']:+.3f} dB, residual {m['res_rel_db']:.1f} dB; lag {m['lag']}; "
              f"{m['windows']} windows over -60 dB ({fw}); worst third-octave {m['worst_band_hz']:.0f} Hz at {m['worst_band_db']:.1f} dB")
        if wav_dir is not None and m["class"] != "rounding-level":
            Path(wav_dir).mkdir(parents=True, exist_ok=True)
            stem = name[:-4]
            write_wav(Path(wav_dir) / f"{stem}-old.wav", old, fs)
            write_wav(Path(wav_dir) / f"{stem}-new-matched.wav", m["gain"] * new[: len(old)], fs)
    print("summary: " + ", ".join(f"{v} {k}" for k, v in sorted(counts.items())) + f" ({len(names)} compared)")
    return 0


def pack(out_dir, listing):
    import hashlib
    out = Path(out_dir)
    out.mkdir(parents=True, exist_ok=True)
    for line in Path(listing).read_text().splitlines():
        parts = line.split()
        if not parts or parts[0].startswith("#"):
            continue
        label, old_path, new_path, original = parts[0], parts[1], parts[2], parts[3:] == ["original"]
        fs = rate_of(Path(old_path).name)
        old, new = read(old_path), read(new_path)
        n = min(len(old), len(new))
        old, new = old[:n], new[:n]
        rms = lambda x: float(np.sqrt(np.mean(x * x)))
        g = rms(old) / rms(new) if rms(new) > 0 else 1.0
        files = {"a": old, "b-matched": g * new}
        if original:
            files["b-original"] = new
        peak = max(float(np.max(np.abs(x))) for x in files.values())
        h = min(1.0, 0.98 / peak) if peak > 0 else 1.0
        print(f"{label}: {Path(old_path).name} against {Path(new_path).name}; gain {db(g):+.2f} dB on the new render, headroom {db(h):+.2f} dB on all")
        for suffix, x in files.items():
            path = out / f"{label}-{suffix}.wav"
            write_wav(path, h * x, fs)
            print(f"  {hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}")
    return 0


def verify(digests, inc, record):
    got = {}
    for line in Path(digests).read_text().splitlines():
        parts = line.split()
        if len(parts) == 3:
            got[parts[0]] = (parts[1], int(parts[2]))
    oracle = re.findall(r"0x([0-9a-f]{16})ull", Path(inc).read_text())
    want = {}
    for ri, fs in enumerate(RATES):
        for c in range(12):
            want[f"rt01-{c}-{fs}.f32"] = oracle[ri * 12 + c]
    for m in re.finditer(r"/([a-z]+-\d+-\d+\.f32): rendered twice, the same, digest ([0-9a-f]{16})", Path(record).read_text()):
        want[m.group(1)] = m.group(2)
    bad = 0
    for name in sorted(set(want) | set(got)):
        w, g = want.get(name), got.get(name, (None, 0))[0]
        ok = w is not None and g == w
        bad += not ok
        if not ok:
            print(f"MISMATCH {name}: recorded {w}, file {g}")
    print(f"{len(got)} files, {len(want)} recorded digests, {bad} mismatches")
    return 0 if bad == 0 else 1


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["verify"] and len(a) == 4:
        sys.exit(verify(*a[1:]))
    if a[:1] == ["compare"] and len(a) in (3, 5):
        sys.exit(compare(a[1], a[2], a[4] if len(a) == 5 and a[3] == "--wav" else None))
    if a[:1] == ["pack"] and len(a) == 3:
        sys.exit(pack(a[1], a[2]))
    print(__doc__)
    sys.exit(2)

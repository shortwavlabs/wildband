# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
"""KORUPT's sub-oscillator investigation (docs/p1/KORUPT.md, section 10, KS): the measures, applied the same way to every
implementation's files. Reads what `wildband_voice_lab <run> korupt-sub` and research/KoruptRackHost.cpp wrote into <run>.

    python3 -I research/korupt_sub_analysis.py <run> measures   -> <run>/measures.tsv (one row per implementation and case)
    python3 -I research/korupt_sub_analysis.py <run> stages     -> <run>/stages.tsv   (the instrument, stage by stage)
    python3 -I research/korupt_sub_analysis.py <run> stages2    -> <run>/stages2.tsv  (programme through it; the staging control)

Units: the module's normalized scale (1 = 5 V; the instrument's 1 = full scale). Steady cases are measured over their last
1.0 s, programme over all but the first 0.5 s, the instrument's renders over their last 2.0 s."""
import sys
import numpy as np

IMPLS = ["r1", "r1nr", "pv", "pc"]


def load(run, impl, cid, out):
    return np.fromfile(f"{run}/{impl}/{cid}.{out}.f16", dtype="<f2").astype(np.float64) / 5.0


def rising(v):
    return np.flatnonzero((v[:-1] <= 0.0) & (v[1:] > 0.0)) + 1


def period_stats(v, rate):
    """The median period between rising zero crossings (Hz), the crossings, and the spread (IQR / median)."""
    r = rising(v)
    if len(r) < 3:
        return 0.0, r, float("nan")
    p = np.diff(r).astype(np.float64)
    med = float(np.median(p))
    return rate / med, r, float((np.percentile(p, 75) - np.percentile(p, 25)) / med)


def amp_at(v, hz, rate):
    """Amplitude of the component at hz: a DFT over the segment as given (whole periods, where the caller has them)."""
    if hz <= 0.0 or len(v) < 8:
        return 0.0
    n = np.arange(len(v))
    return float(2.0 * abs(np.dot(v, np.exp(-2j * np.pi * hz * n / rate))) / len(v))


def amp_hann(v, hz, rate):
    """Amplitude at hz with a Hann window (for signals that are not whole periods of hz)."""
    if hz <= 0.0:
        return 0.0
    w = np.hanning(len(v))
    n = np.arange(len(v))
    return float(2.0 * abs(np.dot(v * w, np.exp(-2j * np.pi * hz * n / rate))) / w.sum())


def db(x, ref=1.0):
    return 20.0 * np.log10(max(x, 1e-12) / ref)


def voice(v, rate):
    """The isolated sub voice: frequency, duty, harmonics 2..9 against the fundamental, DC, RMS, peak, its 50 ms envelope."""
    f, r, spread = period_stats(v, rate)
    out = {"f_sub": f, "spread": spread, "duty": float(np.mean(v > 0.0)), "dc": float(np.mean(v)),
           "rms_db": db(float(np.sqrt(np.mean(v * v)))), "peak_db": db(float(np.max(np.abs(v))))}
    if f > 0.0 and len(r) >= 3:
        seg = v[r[0]:r[-1]]
        a1 = amp_at(seg, f, rate)
        out["a1_db"] = db(a1)
        for k in range(2, 10):
            out[f"h{k}"] = db(amp_at(seg, k * f, rate), a1) if a1 > 0 else float("nan")
    w = int(0.05 * rate)
    env = np.sqrt(np.mean(v[: len(v) // w * w].reshape(-1, w) ** 2, axis=1))
    out["env_med_db"] = db(float(np.median(env)))
    out["env_p10_db"] = db(float(np.percentile(env, 10)))
    out["env_low"] = float(np.mean(env < np.median(env) * 0.1))      # windows more than 20 dB below the median
    return out


def measures(run):
    meta = [l.rstrip("\n").split("\t") for l in open(f"{run}/meta.tsv")][1:]
    rows = []
    for m in meta:
        cid, rate, fixture, f_in, mix, prog, src, mode, secs = m
        rate, f_in = float(rate), float(f_in)
        start = int(rate * (float(secs) - 1.0)) if f_in > 0 else int(0.5 * rate)
        for impl in IMPLS:
            try:
                sub, audio, osc = (load(run, impl, cid, o)[start:] for o in ("sub", "audio", "osc"))
            except FileNotFoundError:
                continue
            row = {"impl": impl, "id": cid, "rate": rate, "fixture": fixture, "f_in": f_in, "mix": mix, "divisor": int(prog) + 2, "source": src, "mode": mode}
            row.update(voice(sub, rate))
            f_osc, _, _ = period_stats(osc, rate)
            row["f_osc"] = f_osc
            base = f_in if src == "in" else f_osc
            row["ratio"] = base / row["f_sub"] if row["f_sub"] > 0 and base > 0 else float("nan")
            rms = float(np.sqrt(np.mean(audio * audio)))
            row["mix_rms_db"] = db(rms)
            row["mix_peak_db"] = db(float(np.max(np.abs(audio))))
            row["mix_sub_share_db"] = db(amp_hann(audio, row["f_sub"], rate) / np.sqrt(2.0), rms) if row["f_sub"] > 0 else float("nan")
            row["mix_in_share_db"] = db(amp_hann(audio, f_in, rate) / np.sqrt(2.0), rms) if f_in > 0 else float("nan")
            rows.append(row)
    keys = list(dict.fromkeys(k for r in rows for k in r))
    with open(f"{run}/measures.tsv", "w") as f:
        f.write("\t".join(keys) + "\n")
        for r in rows:
            f.write("\t".join(("%.6g" % r[k]) if isinstance(r.get(k), float) else str(r.get(k, "")) for k in keys) + "\n")
    print(f"measures: {len(rows)} rows")


def stages(run):
    w = [l.rstrip("\n").split("\t") for l in open(f"{run}/w.tsv")][1:]
    rows = []
    for cid, fixture, f_in, setting, divisor, version, config, gain in w:
        rate, f_in, gain, d = 48000.0, float(f_in), float(gain), int(divisor)
        v = np.fromfile(f"{run}/w/{cid}.f16", dtype="<f2").astype(np.float64)[int(rate):]
        lin = v / gain      # what the stage gives before LEVEL (exact only where the ceiling is linear: the -lin configurations)
        rms = float(np.sqrt(np.mean(v * v)))
        rows.append({"id": cid, "fixture": fixture, "setting": setting, "divisor": d, "version": version, "config": config, "gain": gain,
                     "heard_rms_db": db(rms), "heard_peak_db": db(float(np.max(np.abs(v)))),
                     "stage_rms_db": db(rms / gain), "stage_sub_db": db(amp_hann(lin, f_in / d, rate) / np.sqrt(2.0)),
                     "stage_in_db": db(amp_hann(lin, f_in, rate) / np.sqrt(2.0)),
                     "heard_sub_db": db(amp_hann(v, f_in / d, rate) / np.sqrt(2.0)), "heard_in_db": db(amp_hann(v, f_in, rate) / np.sqrt(2.0))})
    keys = list(rows[0].keys())
    with open(f"{run}/stages.tsv", "w") as f:
        f.write("\t".join(keys) + "\n")
        for r in rows:
            f.write("\t".join(("%.6g" % r[k]) if isinstance(r[k], float) else str(r[k]) for k in keys) + "\n")
    print(f"stages: {len(rows)} rows")


def stages2(run):
    """The second pass: per render, its level (as the stage gives it, and as heard), and two decompositions. Programme: the least-
    squares part of each render that is DRY's own signal (KORUPT's output, or the radio where KORUPT is off), as a gain (self_db),
    and what remains beside it, against that part (rest_db): every stage waits for the resonator, so DRY is aligned with it.
    The 55 Hz square (KORUPT off): the stage's gain at 55 Hz and in RMS, against the square where it enters."""
    w = [l.rstrip("\n").split("\t") for l in open(f"{run}/w2.tsv")][1:]
    rate = 48000.0
    get = lambda cid: np.fromfile(f"{run}/w2/{cid}.f16", dtype="<f2").astype(np.float64)[int(rate):]
    rows = []
    for cid, fixture, setting, version, config, gain, in_rms in w:
        gain, in_rms = float(gain), float(in_rms)
        v = get(cid)
        lin = v / gain
        row = {"id": cid, "fixture": fixture, "setting": setting, "version": version, "config": config,
               "rms_db": db(float(np.sqrt(np.mean(lin * lin)))), "heard_rms_db": db(float(np.sqrt(np.mean(v * v)))), "heard_peak_db": db(float(np.max(np.abs(v))))}
        if fixture.startswith("square55"):
            a = 4.0 / np.pi * in_rms
            row["gain55_db"] = db(amp_hann(lin, 55.0, rate), a)
            row["gain_rms_db"] = db(float(np.sqrt(np.mean(lin * lin))), in_rms)
        else:
            d = get(f"{fixture}_{setting}_{version}_dry-lin") / 0.02
            c = float(np.dot(lin, d) / np.dot(d, d))
            rest = lin - c * d
            row["self_db"] = db(abs(c))
            row["rest_db"] = db(float(np.sqrt(np.mean(rest * rest))), abs(c) * float(np.sqrt(np.mean(d * d))))
        rows.append(row)
    keys = list(dict.fromkeys(k for r in rows for k in r))
    with open(f"{run}/stages2.tsv", "w") as f:
        f.write("\t".join(keys) + "\n")
        for r in rows:
            f.write("\t".join(("%.6g" % r[k]) if isinstance(r.get(k), float) else str(r.get(k, "")) for k in keys) + "\n")
    print(f"stages2: {len(rows)} rows")


if __name__ == "__main__":
    {"measures": measures, "stages": stages, "stages2": stages2}[sys.argv[2]](sys.argv[1])

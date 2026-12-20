"""Vocal-effort cues on real voices (VocalSet, CC BY 4.0; local copy, never committed).

For every singer and vowel, the sustained part of the pianissimo and forte long tones is measured
with the distance engine's own definitions (docs/DSP_MATHEMATICS.md section 12):
  L   broadband level (dB),
  T   spectral tilt = L(> 3 kHz) - L(body band, 600 Hz, Q 0.5) (dB),
  H   H1 - H2: level of the first minus the second harmonic (dB), a glottal-source cue,
  F0  fundamental (semitones re 100 Hz).
The messa di voce tones (one sustained vowel, crescendo and decrescendo) give the slope of each cue
against level without any vowel change.

Usage: .venv\\Scripts\\python.exe Analysis\\Python\\run_vocalset_effort.py [--root <VocalSet FULL folder>]
Writes Analysis/Reports/generated/vocalset_effort/results.json and prints a summary.
"""
from __future__ import annotations

import json
import sys
from pathlib import Path

import numpy as np
from scipy import signal
from scipy.io import wavfile

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_SET = ROOT.parent / "ZYGOTE-TUNE" / "Research" / "Datasets" / "VocalSet" / "extracted" / "FULL"
OUT = ROOT / "Analysis" / "Reports" / "generated" / "vocalset_effort"
VOWELS = "aeiou"
FRAME, HOP = 0.040, 0.010


def load(path: Path):
    fs, x = wavfile.read(path)
    if np.issubdtype(x.dtype, np.integer):
        x = x.astype(np.float64) / float(np.iinfo(x.dtype).max + 1)
    else:
        x = x.astype(np.float64)
    if x.ndim > 1:
        x = x.mean(axis=1)
    return float(fs), x


def yin_f0(frame: np.ndarray, fs: float, fmin=70.0, fmax=1000.0) -> tuple[float, float]:
    """YIN on one frame (same definition as the plug-in's tracker): f0 and periodicity."""
    w = frame.size // 2
    lag_min, lag_max = int(fs / fmax), min(int(fs / fmin), w - 1)
    d = np.array([np.sum((frame[:w] - frame[t:t + w]) ** 2) for t in range(lag_max + 1)])
    cm = np.cumsum(d[1:])
    dp = np.ones_like(d)
    dp[1:] = d[1:] * np.arange(1, d.size) / np.maximum(cm, 1e-20)
    cand = np.where(dp[lag_min:lag_max] < 0.15)[0]
    if cand.size:
        t = lag_min + cand[0]
        while t + 1 < lag_max and dp[t + 1] < dp[t]:
            t += 1
    else:
        t = lag_min + int(np.argmin(dp[lag_min:lag_max]))
    if 0 < t < d.size - 1:
        a, b, c = dp[t - 1], dp[t], dp[t + 1]
        den = a - 2 * b + c
        shift = 0.5 * (a - c) / den if den > 1e-12 else 0.0
    else:
        shift = 0.0
    return fs / (t + shift), float(np.clip(1.0 - dp[t], 0.0, 1.0))


def measure(path: Path) -> dict | None:
    fs, x = load(path)
    # Decimated copy for YIN (as in the plug-in: about 8 kHz).
    dec = max(1, int(round(fs / 8000.0)))
    lp = signal.butter(4, 900.0, fs=fs, output="sos")
    xd = signal.sosfilt(lp, x)[::dec]
    fsd = fs / dec
    hi = signal.sosfilt(signal.butter(2, 3000.0, "high", fs=fs, output="sos"), x)
    b, a = signal.iirpeak(600.0, 0.5, fs=fs)
    body = signal.lfilter(b, a, x)
    n, h = int(FRAME * fs), int(HOP * fs)
    nd = int(FRAME * fsd)
    win = np.hanning(n)
    rows = []
    for i in range(0, x.size - n, h):
        seg = x[i:i + n]
        p = np.mean(seg ** 2)
        if p < 1e-10:
            continue
        j = int(i / dec)
        if j + nd > xd.size:
            break
        f0, per = yin_f0(xd[j:j + nd], fsd)
        L = 10 * np.log10(p)
        T = 10 * np.log10(np.mean(hi[i:i + n] ** 2) + 1e-20) - 10 * np.log10(np.mean(body[i:i + n] ** 2) + 1e-20)
        spec = np.abs(np.fft.rfft(seg * win, 8 * n))
        freqs = np.fft.rfftfreq(8 * n, 1 / fs)

        def harm(k):
            band = (freqs > k * f0 * 0.9) & (freqs < k * f0 * 1.1)
            return 20 * np.log10(np.max(spec[band]) + 1e-20) if np.any(band) else np.nan
        rows.append((L, T, harm(1) - harm(2), 12 * np.log2(f0 / 100.0), per))
    if not rows:
        return None
    r = np.array(rows)
    keep = (r[:, 0] > np.max(r[:, 0]) - 12.0) & (r[:, 4] > 0.8)
    if keep.sum() < 10:
        return None
    r = r[keep]
    return {"L": r[:, 0], "T": r[:, 1], "H": r[:, 2], "P": r[:, 3]}


def main():
    root = DEFAULT_SET
    if "--root" in sys.argv:
        root = Path(sys.argv[sys.argv.index("--root") + 1])
    singers = sorted(p.name for p in root.iterdir() if p.is_dir())
    pairs, messa, per_vowel_T = [], [], {}
    for s in singers:
        tag = s[0] + s[len(s.rstrip("0123456789")):]  # female1 -> f1, male10 -> m10
        for v in VOWELS:
            f = root / s / "long_tones" / "forte" / f"{tag}_long_forte_{v}.wav"
            p = root / s / "long_tones" / "pp" / f"{tag}_long_pp_{v}.wav"
            if f.exists() and p.exists():
                mf, mp = measure(f), measure(p)
                if mf and mp:
                    pairs.append({"singer": s, "vowel": v,
                                  **{f"d{k}": float(np.median(mf[k]) - np.median(mp[k])) for k in "LTHP"},
                                  "T_forte": float(np.median(mf["T"])), "T_pp": float(np.median(mp["T"]))})
                    per_vowel_T.setdefault(s, {})[v] = (float(np.median(mp["T"])), float(np.median(mf["T"])))
            m = root / s / "long_tones" / "messa" / f"{tag}_long_messa_{v}.wav"
            if m.exists():
                mm = measure(m)
                if mm and np.ptp(mm["L"]) > 8.0:
                    sl = {k: float(np.polyfit(mm["L"], mm[k], 1)[0]) for k in "THP"}
                    messa.append({"singer": s, "vowel": v, "range": float(np.ptp(mm["L"])), **{f"slope{k}": sl[k] for k in "THP"}})
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "results.json").write_text(json.dumps({"pairs": pairs, "messa": messa}, indent=2), encoding="utf-8")

    dL = np.array([q["dL"] for q in pairs])
    print(f"pp -> forte pairs: {len(pairs)} (singers {len(set(q['singer'] for q in pairs))})")
    print(f"  level change      median {np.median(dL):5.1f} dB (IQR {np.percentile(dL,25):.1f}..{np.percentile(dL,75):.1f})")
    for k, name in (("T", "tilt"), ("H", "H1-H2"), ("P", "pitch")):
        d = np.array([q[f"d{k}"] for q in pairs])
        slope = d / np.maximum(dL, 1.0)
        print(f"  {name:6s} change   median {np.median(d):+5.2f}  slope per dB median {np.median(slope):+.3f}"
              f" (IQR {np.percentile(slope,25):+.3f}..{np.percentile(slope,75):+.3f}), same sign as level in {np.mean(d * np.sign(dL) > 0)*100:.0f} %")
    # Vowel dependence of the tilt against the effort effect, within singer and effort.
    sd_vowel = [np.std([t[0] for t in vv.values()]) for vv in per_vowel_T.values() if len(vv) >= 4]
    dT = np.array([q["dT"] for q in pairs])
    print(f"  tilt spread across the 5 vowels (same singer, pp): median SD {np.median(sd_vowel):.2f} dB;"
          f" pp->forte tilt change median {np.median(dT):.2f} dB")
    if messa:
        print(f"messa di voce tones: {len(messa)} (level range median {np.median([m['range'] for m in messa]):.1f} dB)")
        for k, name in (("T", "tilt"), ("H", "H1-H2"), ("P", "pitch")):
            s = np.array([m[f"slope{k}"] for m in messa])
            print(f"  {name:6s} slope vs level: median {np.median(s):+.3f} per dB (IQR {np.percentile(s,25):+.3f}..{np.percentile(s,75):+.3f}),"
                  f" positive in {np.mean(s > 0)*100:.0f} %")


if __name__ == "__main__":
    main()

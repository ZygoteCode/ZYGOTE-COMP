"""Effort guard on real voices (VocalSet, CC BY 4.0; local copy, never committed).

For each singer: five forte long tones (a e i o u, 2 s each, twice) establish the close reference;
then either
  EFFORT   the five pianissimo long tones of the same vowels (a real change of vocal effort), or
  LEVEL    the five forte tones again, attenuated by the measured forte -> pp level difference
           (the level drop of a talker moving away from an omni microphone, without its timbre),
over a -70 dBFS noise floor. The distance engine (Distance 100 %, Effort Guard 75 %) should leave the
first mostly alone and restore the second. Reports the mean distance gain over the second part.

Usage: .venv\\Scripts\\python.exe Analysis\\Python\\run_vocalset_guard.py [--singers N] [--mode Singing|Studio]
(both modes by default: since v0.3.1 the distance engine is the same in every mode).
"""
from __future__ import annotations

import os
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly

sys.path.insert(0, str(Path(__file__).resolve().parent))
from zc.render import render  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
SET = ROOT.parent / "ZYGOTE-TUNE" / "Research" / "Datasets" / "VocalSet" / "extracted" / "FULL"
FS = 48000.0
EVERY = 48  # telemetry: one row per millisecond


def load(path: Path) -> np.ndarray:
    fs, x = wavfile.read(path)
    x = x.astype(np.float64) / (32768.0 if x.dtype == np.int16 else 1.0)
    if x.ndim > 1:
        x = x.mean(axis=1)
    if int(fs) != int(FS):
        x = resample_poly(x, 160, 147) if int(fs) == 44100 else x
    return x


def middle(x: np.ndarray, seconds: float) -> np.ndarray:
    """The loudest `seconds` of a long tone (its sustained part), with 20 ms fades."""
    n = int(seconds * FS)
    if x.size <= n:
        y = x.copy()
    else:
        # Window of n samples with the most energy (moving sum by cumulative sums: O(N)).
        c = np.concatenate([[0.0], np.cumsum(x ** 2)])
        a = int(np.argmax(c[n:] - c[:-n]))
        y = x[a:a + n].copy()
    f = int(0.02 * FS)
    w = 0.5 - 0.5 * np.cos(np.pi * np.arange(f) / f)
    y[:f] *= w
    y[-f:] *= w[::-1]
    return y


def level_db(x: np.ndarray) -> float:
    return 10 * np.log10(np.mean(x ** 2) + 1e-20)


def measure(singer: str, mode: str) -> tuple | None:
    """Drop (dB) and mean distance gain / effort evidence of both cases for one singer."""
    tag = singer[0] + singer[len(singer.rstrip("0123456789")):]
    forte, pp = [], []
    for v in "aeiou":
        f = SET / singer / "long_tones" / "forte" / f"{tag}_long_forte_{v}.wav"
        p = SET / singer / "long_tones" / "pp" / f"{tag}_long_pp_{v}.wav"
        if not (f.exists() and p.exists()):
            return None
        forte.append(middle(load(f), 2.0))
        pp.append(middle(load(p), 2.0))
    gap = np.zeros(int(0.25 * FS))
    drop = float(np.median([level_db(a) - level_db(b) for a, b in zip(forte, pp)]))
    ref = np.concatenate([np.concatenate([t, gap]) for t in forte + forte])
    effort = np.concatenate([np.concatenate([t, gap]) for t in pp])
    level = np.concatenate([np.concatenate([t * 10 ** (-drop / 20), gap]) for t in forte])
    peak = max(np.max(np.abs(ref)), 1e-9)
    res = {}
    for name, tail in (("effort", effort), ("level", level)):
        x = np.concatenate([ref, tail]) / peak * 10 ** (-6 / 20)
        x = x + np.random.default_rng(1).normal(0, 10 ** (-70 / 20), x.size)
        out = render("avda", x[None, :], FS, dict(defaults=mode, distance=1.0, distanceGuard=0.75, lift=0.0), telemetry_every=EVERY)
        a = (ref.size + int(2.0 * FS)) // EVERY
        res[name] = float(np.mean(out.column("distance_gain")[a:]))
        res[name + "_eps"] = float(np.mean(out.column("distance_effort")[a:]))
    return singer, drop, res


def main():
    singers = sorted(p.name for p in SET.iterdir() if p.is_dir())
    modes = [sys.argv[sys.argv.index("--mode") + 1]] if "--mode" in sys.argv else ["Singing", "Studio"]
    if "--singers" in sys.argv:
        singers = singers[: int(sys.argv[sys.argv.index("--singers") + 1])]
    for mode in modes:
        with ThreadPoolExecutor(min(8, max(2, (os.cpu_count() or 4) * 2 // 3))) as ex:
            rows = [r for r in ex.map(lambda s: measure(s, mode), singers) if r]
        for s, drop, res in rows:
            print(f"{s:9s} forte->pp {drop:5.1f} dB | gain: effort {res['effort']:5.2f} dB (evidence {res['effort_eps']:.2f}),"
                  f" level-only {res['level']:5.2f} dB (evidence {res['level_eps']:.2f})")
        if rows:
            e = np.array([r[2]["effort"] for r in rows]); lv = np.array([r[2]["level"] for r in rows]); d = np.array([r[1] for r in rows])
            print(f"\n{len(rows)} singers ({mode} mode), forte->pp drop median {np.median(d):.1f} dB")
            print(f"  mean distance gain: effort {np.mean(e):.2f} dB (median {np.median(e):.2f}), level-only {np.mean(lv):.2f} dB (median {np.median(lv):.2f})")
            print(f"  fraction of the drop undone: effort {np.median(e / d) * 100:.0f} %, level-only {np.median(lv / d) * 100:.0f} %\n")


if __name__ == "__main__":
    main()

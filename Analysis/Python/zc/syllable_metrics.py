"""Metrics for syllable-level equalisation and distance compensation (M10).

All levels in dB. Vowel segments of the labelled corpus are the syllable nuclei; their level is
the RMS over the segment without its first and last 30 ms (onset/offset ramps). Output signals
are aligned with the input by `shift` samples (the processor latency) before measuring.
"""
from __future__ import annotations

import numpy as np

from .voice import Corpus

VOWEL = ("vowel", "vowel_end")
FRAME_S = 0.010


def _db(p) -> np.ndarray:
    return 10.0 * np.log10(np.maximum(p, 1e-20))


def align(y: np.ndarray, shift: int) -> np.ndarray:
    """Output delayed by `shift` samples -> aligned with the input (zero-padded at the end)."""
    if shift <= 0:
        return y
    return np.concatenate([y[shift:], np.zeros(shift)])


def vowel_table(corpus: Corpus, x: np.ndarray, edge_s: float = 0.03) -> list[dict]:
    """One row per vowel: phrase index, start, end, level (dB)."""
    fs = corpus.fs
    edge = int(edge_s * fs)
    rows = []
    for s in corpus.segments:
        if s.label not in VOWEL:
            continue
        a, b = s.start + edge, s.end - edge
        if b - a < int(0.02 * fs):
            continue
        phrase = next((i for i, p in enumerate(corpus.phrases) if p.start <= s.start < p.end), -1)
        rows.append({"phrase": phrase, "start": a, "end": b, "offset": s.value,
                     "level": float(_db(np.mean(x[a:b] ** 2)))})
    return rows


def syllable_stats(corpus: Corpus, x_in: np.ndarray, x_out: np.ndarray, mask=None) -> dict:
    """Within-phrase spread of syllable levels, adjacent contrast, intra-syllable gain variation.
    mask(row) -> bool selects vowels (e.g. by region)."""
    rin = vowel_table(corpus, x_in)
    rout = vowel_table(corpus, x_out)
    if mask is not None:
        keep = [mask(r) for r in rin]
        rin = [r for r, k in zip(rin, keep) if k]
        rout = [r for r, k in zip(rout, keep) if k]
    spread_in, spread_out, adj_in, adj_out = [], [], [], []
    for ph in sorted({r["phrase"] for r in rin}):
        li = np.array([r["level"] for r in rin if r["phrase"] == ph])
        lo = np.array([r["level"] for r in rout if r["phrase"] == ph])
        if li.size >= 3:
            spread_in.append(np.std(li))
            spread_out.append(np.std(lo))
            adj_in.append(np.mean(np.abs(np.diff(li))))
            adj_out.append(np.mean(np.abs(np.diff(lo))))
    # Intra-syllable gain variation: std over 10 ms frames of (out - in) within each nucleus.
    hop = int(FRAME_S * corpus.fs)
    intra, gains, offs = [], [], []
    for r in rin:
        a, b = r["start"], r["end"]
        nfr = (b - a) // hop
        if nfr < 3:
            continue
        pi = np.mean(x_in[a:a + nfr * hop].reshape(nfr, hop) ** 2, axis=1)
        po = np.mean(x_out[a:a + nfr * hop].reshape(nfr, hop) ** 2, axis=1)
        g = _db(po) - _db(pi)
        intra.append(np.std(g))
        gains.append(np.mean(g))
        offs.append(r["level"])
    gains, offs = np.array(gains), np.array(offs)
    corr = float(np.corrcoef(offs - offs.mean(), gains)[0, 1]) if gains.size > 3 else float("nan")
    return {
        "syl_spread_in_db": float(np.mean(spread_in)) if spread_in else float("nan"),
        "syl_spread_out_db": float(np.mean(spread_out)) if spread_out else float("nan"),
        "syl_adjacent_in_db": float(np.mean(adj_in)) if adj_in else float("nan"),
        "syl_adjacent_out_db": float(np.mean(adj_out)) if adj_out else float("nan"),
        "syl_intra_gain_std_db": float(np.mean(intra)) if intra else float("nan"),
        "syl_gain_vs_level_corr": corr,
    }


def vowel_powers(corpus: Corpus, x: np.ndarray, with_bands: bool = True) -> list[dict]:
    """Vowel table with, per vowel, the mean power below 250 Hz and in 250-2000 Hz (the signal is
    filtered once)."""
    rows = vowel_table(corpus, x)
    if with_bands:
        from scipy import signal
        fs = corpus.fs
        lo = signal.sosfilt(signal.butter(4, 250.0, btype="low", fs=fs, output="sos"), x)
        mid = signal.sosfilt(signal.butter(4, [250.0, 2000.0], btype="band", fs=fs, output="sos"), x)
        for r in rows:
            r["p_lo"] = float(np.mean(lo[r["start"]:r["end"]] ** 2))
            r["p_mid"] = float(np.mean(mid[r["start"]:r["end"]] ** 2))
    return rows


def region_level(rows: list[dict], region_mask) -> float:
    """Mean power (dB) of the vowel cores whose centre lies in a region."""
    sel = [r for r in rows if region_mask((r["start"] + r["end"]) // 2)]
    if not sel:
        return float("nan")
    return float(_db(np.mean([10.0 ** (r["level"] / 10.0) for r in sel])))


def band_balance(rows: list[dict], region_mask) -> float:
    """Low-frequency balance of vowels in a region: L(< 250 Hz) - L(250-2000 Hz), dB."""
    sel = [r for r in rows if region_mask((r["start"] + r["end"]) // 2)]
    if not sel:
        return float("nan")
    return float(_db(np.mean([r["p_lo"] for r in sel])) - _db(np.mean([r["p_mid"] for r in sel])))


def pause_level(corpus: Corpus, x: np.ndarray, region_mask) -> float:
    rows = [s for s in corpus.segments if s.label == "pause" and region_mask((s.start + s.end) // 2) and s.end - s.start > 0]
    if not rows:
        return float("nan")
    return float(_db(np.mean(np.concatenate([x[s.start:s.end] ** 2 for s in rows]))))


def regions_from_schedule(schedule: list[tuple[float, float]], total_s: float, fs: float, guard_s: float = 2.0):
    """Sample masks per schedule value, excluding guard_s after each change (fades and the time
    adaptive processors need to settle)."""
    out = {}
    times = [s for s, _ in schedule] + [total_s]
    for i, (s, v) in enumerate(schedule):
        a, b = int((s + guard_s) * fs), int(times[i + 1] * fs)
        out.setdefault(v, []).append((a, b))

    def mask_for(v):
        spans = out.get(v, [])
        return lambda n: any(a <= n < b for a, b in spans)

    return {v: mask_for(v) for v in out}

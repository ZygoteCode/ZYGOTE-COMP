"""Measurement primitives (docs/MEASUREMENT_PROTOCOL.md, section 4)."""
from __future__ import annotations

from dataclasses import dataclass

import numpy as np


def rms_db(x: np.ndarray) -> float:
    return float(10.0 * np.log10(max(np.mean(np.square(x)), 1e-24)))


def segment_gain_db(x: np.ndarray, y: np.ndarray, start: int, end: int, tail_s: float, fs: float) -> float:
    """Steady-state gain (dB) over the last `tail_s` seconds of a segment, from the audio itself."""
    a = max(start, end - int(round(tail_s * fs)))
    return rms_db(y[..., a:end]) - rms_db(x[..., a:end])


@dataclass
class TransitionTiming:
    tau63_ms: float
    t10_90_ms: float
    settle_ms: float        # time to stay within `settle_db` of the final value
    delta_db: float         # size of the GR change


def transition_timing(gr: np.ndarray, start: int, end: int, fs: float, settle_db: float) -> TransitionTiming:
    """Timing of a GR transition beginning at `start` (input step) inside [start, end).

    tau63: first time the GR has covered 63.2 % of the change; t10_90: time between covering 10 %
    and 90 %; settle: first time after which |GR - final| stays below settle_db
    (ANSI S3.22-style definition, by analogy)."""
    seg = gr[start:end]
    g0 = float(gr[start - 1]) if start > 0 else float(seg[0])
    g1 = float(np.mean(seg[-max(1, int(0.02 * fs)):]))
    delta = g1 - g0
    if abs(delta) < 1e-9:
        return TransitionTiming(float("nan"), float("nan"), float("nan"), 0.0)
    progress = (seg - g0) / delta

    def first_cross(p: float) -> float:
        idx = np.flatnonzero(progress >= p)
        return float(idx[0]) if idx.size else float("nan")

    i10, i63, i90 = first_cross(0.10), first_cross(1.0 - np.exp(-1.0)), first_cross(0.90)
    outside = np.flatnonzero(np.abs(seg - g1) > settle_db)
    settle = float(outside[-1] + 1) if outside.size else 0.0
    to_ms = 1000.0 / fs
    return TransitionTiming(i63 * to_ms, (i90 - i10) * to_ms, settle * to_ms, delta)

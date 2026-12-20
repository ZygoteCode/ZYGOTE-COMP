"""Deterministic test-signal generators (docs/MEASUREMENT_PROTOCOL.md, section 3).

All generators return float64 arrays shaped (channels, samples) plus, where relevant, a list of
labelled segments so that metrics can be computed against known ground truth.
"""
from __future__ import annotations

from dataclasses import dataclass

import numpy as np


@dataclass(frozen=True)
class Segment:
    label: str
    start: int
    end: int
    value: float = 0.0


def db_to_amp(db: float) -> float:
    return float(10.0 ** (db / 20.0))


def stepped_sine(fs: float, levels_db, freq: float = 1000.0, step_s: float = 0.5,
                 channels: int = 1) -> tuple[np.ndarray, list[Segment]]:
    """Sine whose peak amplitude steps through `levels_db` (dB re full scale peak)."""
    n_step = int(round(step_s * fs))
    t = np.arange(n_step * len(levels_db)) / fs
    carrier = np.sin(2.0 * np.pi * freq * t)
    env = np.repeat([db_to_amp(l) for l in levels_db], n_step)
    segs = [Segment("step", i * n_step, (i + 1) * n_step, float(l)) for i, l in enumerate(levels_db)]
    x = np.tile(carrier * env, (channels, 1))
    return x, segs


def tone_burst(fs: float, low_db: float, high_db: float, freq: float = 1000.0,
               t_low: float = 0.5, t_high: float = 0.5, repeats: int = 2,
               channels: int = 1) -> tuple[np.ndarray, list[Segment]]:
    """Alternating low/high level sine; segments mark each high (attack) and low (release) part."""
    n_lo, n_hi = int(round(t_low * fs)), int(round(t_high * fs))
    env_parts, segs, pos = [], [], 0
    for _ in range(repeats):
        env_parts.append(np.full(n_lo, db_to_amp(low_db)))
        segs.append(Segment("low", pos, pos + n_lo, low_db))
        pos += n_lo
        env_parts.append(np.full(n_hi, db_to_amp(high_db)))
        segs.append(Segment("high", pos, pos + n_hi, high_db))
        pos += n_hi
    env_parts.append(np.full(n_lo, db_to_amp(low_db)))
    segs.append(Segment("low", pos, pos + n_lo, low_db))
    env = np.concatenate(env_parts)
    t = np.arange(env.size) / fs
    x = np.tile(np.sin(2.0 * np.pi * freq * t) * env, (channels, 1))
    return x, segs


def white_noise(fs: float, seconds: float, rms_db: float, seed: int, channels: int = 1) -> np.ndarray:
    rng = np.random.default_rng(seed)
    n = int(round(seconds * fs))
    return rng.normal(0.0, db_to_amp(rms_db), size=(channels, n))


def pink_noise(fs: float, seconds: float, rms_db: float, seed: int, channels: int = 1) -> np.ndarray:
    """Pink noise by 1/sqrt(f) spectral shaping of white noise, normalised to the requested RMS."""
    rng = np.random.default_rng(seed)
    n = int(round(seconds * fs))
    out = np.empty((channels, n))
    for c in range(channels):
        spec = np.fft.rfft(rng.normal(size=n))
        f = np.fft.rfftfreq(n, 1.0 / fs)
        shaping = np.ones_like(f)
        shaping[1:] = 1.0 / np.sqrt(f[1:])
        shaping[0] = 0.0
        y = np.fft.irfft(spec * shaping, n)
        out[c] = y / np.sqrt(np.mean(y ** 2)) * db_to_amp(rms_db)
    return out

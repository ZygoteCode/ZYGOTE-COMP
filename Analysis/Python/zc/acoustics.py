"""Talker-to-microphone distance and vocal-effort simulation for the M10 measurements.

Physics (sources in docs/research/research_notes/Livellamento sillabe e distanza voce/
distance_compensation.md):
- Direct sound falls with 1/r (inverse-square law, -6 dB per doubling of distance).
- The reverberant field of a room is, to first order, independent of the distance; it equals
  the direct sound at the critical distance rc, so DRR(r) = 20 log10(rc / r) (Etter 2013 room
  model). The total level therefore stops falling beyond rc.
- A cardioid (first-order gradient + pressure) microphone adds the proximity effect to the direct
  sound: |H| = sqrt(1 + (fc / f)^2) with fc = c / (4 pi r) (kr = 0.5), i.e. about 14.7 dB at
  100 Hz at 5 cm, 9.1 dB at 10 cm, 2.6 dB at 30 cm. Modelled here as the first-order low shelf
  (s + wc) / (s + wl), with a 20 Hz plateau so that the gain stays finite.
- Lower vocal effort lowers the level and steepens the spectral tilt: the alpha ratio rises by
  0.4-0.7 dB per dB of level with effort (Sundberg & Nordenberg 2006); 0.5 dB/dB is used.

This is a deterministic first-order model for repeatable tests, not a room simulator: early
reflections, source directivity and microphone off-axis colouration are not modelled.
"""
from __future__ import annotations

import numpy as np
from scipy import signal

SPEED_OF_SOUND = 343.0


def smooth_weights(w: np.ndarray, win: np.ndarray) -> np.ndarray:
    """Crossfade weights: w convolved with a normalised window, with the edges extended (a plain
    'same' convolution would fade the first and last half-window towards 0.5)."""
    h = win.size // 2
    return signal.fftconvolve(np.pad(w, h, mode="edge"), win, mode="valid")


def proximity_corner_hz(r: float) -> float:
    """Corner of the cardioid proximity boost at distance r (m): kr = 0.5."""
    return SPEED_OF_SOUND / (4.0 * np.pi * r)


def proximity_filter(r: float, fs: float, plateau_hz: float = 20.0):
    """First-order low shelf (s + wc) / (s + wl) (unity at high frequencies), bilinear."""
    wc = 2.0 * np.pi * proximity_corner_hz(r)
    wl = 2.0 * np.pi * plateau_hz
    b, a = signal.bilinear([1.0, wc], [1.0, wl], fs=fs)
    return b, a


def proximity_gain_db(r: float, f: float) -> float:
    """Exact first-order cardioid proximity gain (on axis) at frequency f."""
    fc = proximity_corner_hz(r)
    return float(10.0 * np.log10(1.0 + (fc / f) ** 2))


def room_tail(fs: float, t60: float, seed: int, predelay_s: float = 0.004) -> np.ndarray:
    """Late reverberation impulse response: exponentially decaying Gaussian noise (60 dB decay in
    t60), gently low-passed (air and wall absorption), normalised to unit energy."""
    rng = np.random.default_rng(seed)
    n = int((predelay_s + 1.5 * t60) * fs)
    t = np.arange(n) / fs
    h = rng.normal(size=n) * np.exp(-6.9078 * t / t60)
    h[: int(predelay_s * fs)] = 0.0
    h = signal.sosfilt(signal.butter(1, 5000.0, fs=fs, output="sos"), h)
    return h / np.sqrt(np.sum(h ** 2))


def at_distance(x: np.ndarray, fs: float, schedule: list[tuple[float, float]], r_ref: float = 0.08,
                rc: float = 0.8, t60: float = 0.45, cardioid: bool = True, fade_s: float = 0.6,
                seed: int = 1) -> np.ndarray:
    """Microphone signal for a talker whose distance follows `schedule` = [(start_s, r_m), ...]
    (piecewise constant, crossfaded over fade_s). x is the voice as radiated (flat, far-field
    spectrum). Level reference: the direct sound at r_ref has gain 1 (before the proximity boost).
        y = sum_r w_r(t) (r_ref / r) P_r(x)  +  (r_ref / rc) (tail * x)"""
    n = x.size
    distances = sorted({r for _, r in schedule})
    direct = {}
    for r in distances:
        d = x * (r_ref / r)
        if cardioid:
            b, a = proximity_filter(r, fs)
            d = signal.lfilter(b, a, d)
        direct[r] = d
    # Crossfade weights per distance.
    weights = {r: np.zeros(n) for r in distances}
    starts = [int(s * fs) for s, _ in schedule] + [n]
    for i, (s, r) in enumerate(schedule):
        a, b = starts[i], starts[i + 1]
        weights[r][a:b] = 1.0
    nf = max(1, int(fade_s * fs))
    win = np.hanning(2 * nf + 1)
    win /= win.sum()
    y = np.zeros(n)
    for r in distances:
        w = smooth_weights(weights[r], win)
        y += w * direct[r]
    tail = room_tail(fs, t60, seed)
    rev = signal.fftconvolve(x, tail)[:n] * (r_ref / rc)
    return y + rev


def alpha_ratio_db(y: np.ndarray, fs: float) -> float:
    """Alpha ratio: level in 1-5 kHz minus level in 50 Hz-1 kHz (dB)."""
    hi = signal.sosfilt(signal.butter(4, [1000.0, 5000.0], btype="band", fs=fs, output="sos"), y)
    lo = signal.sosfilt(signal.butter(4, [50.0, 1000.0], btype="band", fs=fs, output="sos"), y)
    return float(10.0 * np.log10(np.mean(hi ** 2) / max(np.mean(lo ** 2), 1e-30)))


def high_shelf(x: np.ndarray, fs: float, gain_db: float, f0: float = 1000.0, q: float = 0.7071) -> np.ndarray:
    """Second-order high shelf (RBJ cookbook): unity at low frequencies, gain_db above f0."""
    A = 10.0 ** (gain_db / 40.0)
    w0 = 2.0 * np.pi * f0 / fs
    alpha = np.sin(w0) / (2.0 * q)
    cw = np.cos(w0)
    b = np.array([A * ((A + 1) + (A - 1) * cw + 2 * np.sqrt(A) * alpha),
                  -2 * A * ((A - 1) + (A + 1) * cw),
                  A * ((A + 1) + (A - 1) * cw - 2 * np.sqrt(A) * alpha)])
    a = np.array([(A + 1) - (A - 1) * cw + 2 * np.sqrt(A) * alpha,
                  2 * ((A - 1) - (A + 1) * cw),
                  (A + 1) - (A - 1) * cw - 2 * np.sqrt(A) * alpha])
    return signal.lfilter(b / a[0], a / a[0], x)


def effort_change(x: np.ndarray, fs: float, schedule: list[tuple[float, float]], tilt_db_per_db: float = 0.5,
                  fade_s: float = 0.4) -> np.ndarray:
    """Applies vocal-effort changes: schedule = [(start_s, delta_db), ...] (piecewise constant,
    crossfaded). A change of delta dB (negative = softer) scales the level by delta and changes the
    alpha ratio by tilt_db_per_db * delta: a second-order high shelf at 1 kHz whose gain is found
    numerically (bisection on this very signal), so the spectral change matches the literature
    slope by construction instead of by a filter-shape guess. (A first-order shelf with gain
    0.5 delta, used first, changed the alpha ratio by only ~0.2-0.25 dB per dB: half the target.)"""
    n = x.size
    deltas = sorted({d for _, d in schedule})
    a0 = alpha_ratio_db(x, fs)
    versions = {}
    for d in deltas:
        if d == 0.0:
            versions[d] = x.copy()
            continue
        target = tilt_db_per_db * d
        lo, hi = 4.0 * target, 0.0          # shelf gain search interval (dB)
        for _ in range(30):
            mid = 0.5 * (lo + hi)
            change = alpha_ratio_db(high_shelf(x, fs, mid), fs) - a0
            if change > target:
                hi = mid
            else:
                lo = mid
        shelved = high_shelf(x, fs, 0.5 * (lo + hi))
        # Level: scale so that the overall level changes by exactly delta dB.
        g = 10.0 ** (d / 20.0) * np.sqrt(np.mean(x ** 2) / max(np.mean(shelved ** 2), 1e-30))
        versions[d] = shelved * g
    weights = {d: np.zeros(n) for d in deltas}
    starts = [int(s * fs) for s, _ in schedule] + [n]
    for i, (s, d) in enumerate(schedule):
        weights[d][starts[i]:starts[i + 1]] = 1.0
    nf = max(1, int(fade_s * fs))
    win = np.hanning(2 * nf + 1)
    win /= win.sum()
    y = np.zeros(n)
    for d in deltas:
        y += smooth_weights(weights[d], win) * versions[d]
    return y

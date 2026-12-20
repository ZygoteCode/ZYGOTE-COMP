"""Independent ITU-R BS.1770-4 / EBU R128 measurements for the analysis harness (numpy/scipy),
used to check the plug-in's own meter, loudness target and true-peak ceiling from the outside.

K-weighting: the two biquads of BS.1770-4 designed for any sample rate from the analog parameters
used by libebur128 (at 48 kHz they reproduce the standard's table). Integrated loudness: 400 ms
blocks every 100 ms, absolute gate -70 LUFS, relative gate -10 LU. True peak: 4x polyphase
resampling (scipy resample_poly, long Kaiser filter) -- a reference, not the BS.1770 filter."""
from __future__ import annotations

import numpy as np
from scipy import signal


def k_weighting(fs: float):
    f0, G, Q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    K = np.tan(np.pi * f0 / fs)
    Vh = 10 ** (G / 20)
    Vb = Vh ** 0.4996667741545416
    a0 = 1 + K / Q + K * K
    b1 = [(Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0]
    a1 = [1.0, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0]
    f0, Q = 38.13547087602444, 0.5003270373238773
    K = np.tan(np.pi * f0 / fs)
    a0 = 1 + K / Q + K * K
    b2 = [1.0, -2.0, 1.0]
    a2 = [1.0, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0]
    return (b1, a1), (b2, a2)


def integrated_lufs(x: np.ndarray, fs: float) -> float:
    """x: (channels, samples) or (samples,)."""
    x = np.atleast_2d(x)
    (b1, a1), (b2, a2) = k_weighting(fs)
    z = np.array([signal.lfilter(b2, a2, signal.lfilter(b1, a1, ch)) ** 2 for ch in x])
    step, block = int(round(0.1 * fs)), int(round(0.4 * fs))
    starts = range(0, z.shape[1] - block + 1, step)
    e = np.array([z[:, s:s + block].mean(axis=1).sum() for s in starts])
    if e.size == 0:
        return float("nan")
    L = -0.691 + 10 * np.log10(np.maximum(e, 1e-30))
    g = e[L > -70.0]
    if g.size == 0:
        return float("nan")
    rel = -0.691 + 10 * np.log10(g.mean()) - 10.0
    g2 = g[(-0.691 + 10 * np.log10(g)) > rel]
    return float(-0.691 + 10 * np.log10(g2.mean()))


def true_peak_dbtp(x: np.ndarray, factor: int = 4) -> float:
    x = np.atleast_2d(x)
    peak = max(np.max(np.abs(signal.resample_poly(ch, factor, 1, window=("kaiser", 10.0)))) for ch in x)
    return float(20 * np.log10(max(peak, 1e-12)))

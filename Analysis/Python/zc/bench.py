"""Rendering through installed VST3 plug-ins with `zygote_bench_host` (Tools/BenchHost), for the
comparison with other processors (run_m13_competitors.py).

A Processor is a plug-in plus fixed settings and one "drive" control that sets how much it works
(a threshold, an input level, an amount). `calibrate` finds the drive value at which a metric of the
output reaches a target: the equal-work rule of MEASUREMENT_PROTOCOL section 8.3.
"""
from __future__ import annotations

import json
import os
import subprocess
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np
from scipy.io import wavfile

ROOT = Path(__file__).resolve().parents[3]
HOST = Path(os.environ.get("ZYGOTE_BENCH_HOST", ROOT / "build" / "release" / "Tools" / "zygote_bench_host.exe"))
FS = 48000


@dataclass
class Processor:
    name: str
    path: str
    cls: str = ""
    fixed: dict = field(default_factory=dict)
    drive: tuple | None = None          # (parameter, weakest value, strongest value)
    cache: str = ""                     # class cache of a plug-in shell (Waves)
    note: str = ""
    realtime: bool = False              # render in real-time mode, paced at the audio rate
    preroll: float = 0.0                # seconds of the input run first, then the settings applied again

    def render(self, x: np.ndarray, extra: dict | None = None, timeout: float = 900.0, stereo: bool = False) -> tuple[np.ndarray, dict]:
        """Processes mono x (sent to both channels); returns the mono output (or, with stereo, the (2, n)
        output: loudness is measured on both channels, as BS.1770 sums them), latency removed, and the
        meta data."""
        settings = dict(self.fixed, **(extra or {}))
        with tempfile.TemporaryDirectory(prefix="zc_bench_") as tmp:
            src, dst = Path(tmp) / "in.wav", Path(tmp) / "out.wav"
            wavfile.write(src, FS, np.column_stack([x, x]).astype(np.float32))
            cmd = [str(HOST), "--render", self.path, "--in", str(src), "--out", str(dst)]
            if self.cls:
                cmd += ["--class", self.cls]
            if self.cache:
                cmd += ["--cache", self.cache]
            if self.realtime:
                cmd += ["--realtime"]
            if self.preroll > 0:
                cmd += ["--preroll", f"{self.preroll:g}"]
            for k, v in settings.items():
                cmd += ["--set", f"{k}={v}"]
            done = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout, encoding="utf-8", errors="replace")
            lines = [ln for ln in done.stdout.splitlines() if ln.startswith('{"plugin"')]
            if done.returncode != 0 or not lines:
                raise RuntimeError(f"{self.name}: host failed ({done.returncode}): {done.stderr.strip()[-300:]}")
            meta = json.loads(lines[-1])
            # A plug-in that rewrote one of the requested settings while it ran is flagged.
            start, end = meta.get("parameters", {}), meta.get("parameters_end", {})
            meta["drift"] = {k: (start[k], end[k]) for k in start if k in end and start[k] != end[k]}
            _, y = wavfile.read(dst)
        y = y.astype(np.float64)
        y2 = y.T if y.ndim > 1 else np.vstack([y, y])
        lag = residual_lag(x, y2.mean(axis=0))
        meta["residual_lag"] = lag
        if lag > 0:   # some plug-ins report less latency than they have
            y2 = np.concatenate([y2[:, lag:], np.zeros((2, lag))], axis=1)
        y2 = y2[:, : x.size]
        return (y2 if stereo else y2.mean(axis=0)), meta


def residual_lag(x: np.ndarray, y: np.ndarray, max_lag: int = 4800) -> int:
    """Delay of y against x that the reported latency did not remove (cross-correlation of the
    signals over the loudest 8 s; 0 if not clearly positive)."""
    n = min(x.size, y.size, 8 * FS)
    a, b = x[:n] - np.mean(x[:n]), y[:n] - np.mean(y[:n])
    spec = np.fft.rfft(b, 2 * n) * np.conj(np.fft.rfft(a, 2 * n))
    cc = np.fft.irfft(spec, 2 * n)
    lags = np.concatenate([cc[:max_lag + 1], cc[-max_lag:]])
    k = int(np.argmax(np.abs(lags)))
    lag = k if k <= max_lag else k - 2 * max_lag - 1
    return lag if lag > 0 and np.abs(lags[k]) > 3.0 * np.median(np.abs(lags)) else 0


def interpolate_drive(p: Processor, s: float) -> float:
    """Drive value at strength s in [0, 1] (0 = weakest, 1 = strongest)."""
    weak, strong = p.drive[1], p.drive[2]
    return weak + s * (strong - weak)


def calibrate(p: Processor, x: np.ndarray, metric, target: float, extra: dict | None = None, iterations: int = 7,
              decreasing: bool = True, grid: int = 7, stereo: bool = False):
    """The weakest drive at which metric(output) reaches target. `decreasing`: the metric falls as the
    processor works harder (a level spread); otherwise it rises (an attenuation). A coarse grid from
    the weak end finds the first crossing (some processors are not monotonic: past a point, harder
    work makes the spread grow again), then bisection refines it. Without a crossing the grid point
    closest to the target is returned, not reached.
    Returns (drive value, output, meta, metric value, reached)."""
    best = None

    def run(s: float):
        nonlocal best
        value = interpolate_drive(p, s)
        y, meta = p.render(x, dict(extra or {}, **{p.drive[0]: f"{value:.3f}"}), stereo=stereo)
        m = metric(y)
        if best is None or abs(m - target) < abs(best[3] - target):
            best = (value, y, meta, m)
        return (m > target) if decreasing else (m < target)  # True: works too little

    lo = hi = None
    previous = 0.0
    for k in range(1, grid + 1):
        s = k / grid
        if not run(s):
            lo, hi = previous, s
            break
        previous = s
    if lo is not None:
        for _ in range(iterations):
            s = 0.5 * (lo + hi)
            if run(s):
                lo = s
            else:
                hi = s
    reached = abs(best[3] - target) <= 0.1 * max(1.0, abs(target)) * 0.5
    return best[0], best[1], best[2], best[3], reached

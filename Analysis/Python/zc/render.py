"""Thin wrapper around the offline renderer `zygote_render`."""
from __future__ import annotations

import json
import os
import subprocess
import tempfile
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from scipy.io import wavfile

ROOT = Path(__file__).resolve().parents[3]
DEFAULT_EXE = ROOT / "build" / "release" / "Tools" / "zygote_render.exe"


@dataclass
class RenderResult:
    output: np.ndarray          # (channels, samples) float64
    telemetry: np.ndarray       # (samples, columns) float32
    columns: list[str]
    meta: dict

    def column(self, name: str) -> np.ndarray:
        return self.telemetry[:, self.columns.index(name)].astype(np.float64)


def renderer_path() -> Path:
    exe = Path(os.environ.get("ZYGOTE_RENDER", DEFAULT_EXE))
    if not exe.exists():
        raise FileNotFoundError(f"zygote_render not found at {exe}; build it with scripts/build.ps1")
    return exe


def render(proc: str, x: np.ndarray, fs: float, settings: dict | None = None,
           block: int | None = None, random_blocks: int | None = None, telemetry_every: int = 1) -> RenderResult:
    """Processes x (channels, samples) with processor `proc` and returns output + telemetry (one row per
    sample, or every `telemetry_every`-th sample: much faster on long material)."""
    settings = settings or {}
    with tempfile.TemporaryDirectory(prefix="zc_render_") as tmp:
        tmp = Path(tmp)
        src, dst, tel = tmp / "in.wav", tmp / "out.wav", tmp / "tel.npy"
        wavfile.write(src, int(round(fs)), np.ascontiguousarray(x.T.astype(np.float32)))
        cmd = [str(renderer_path()), "--in", str(src), "--out", str(dst), "--proc", proc,
               "--telemetry", str(tel)] + (["--telemetry-every", str(telemetry_every)] if telemetry_every > 1 else [])
        for k, v in settings.items():
            cmd += ["--set", f"{k}={v}"]
        if random_blocks is not None:
            cmd += ["--random-blocks", str(random_blocks)]
        elif block is not None:
            cmd += ["--block", str(block)]
        done = subprocess.run(cmd, capture_output=True, text=True)
        if done.returncode != 0:
            raise RuntimeError(f"zygote_render failed ({done.returncode}): {done.stderr.strip()}")
        _, y = wavfile.read(dst)
        y = np.atleast_2d(y.astype(np.float64))
        y = y.T if y.shape[0] != x.shape[0] else y
        meta = json.loads((tmp / "tel.npy.json").read_text())
        telemetry = np.load(tel)
    return RenderResult(output=y, telemetry=telemetry, columns=meta["columns"], meta=meta)

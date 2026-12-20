"""Milestone 2 validation of the conventional baselines (docs/MEASUREMENT_PROTOCOL.md 4.1-4.3).

Run:  .venv\\Scripts\\python.exe Analysis\\Python\\run_m2_baselines.py
Writes Analysis/Reports/generated/m2_baselines/report.md plus figures.
"""
from __future__ import annotations

import datetime as dt
import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402

sys.path.insert(0, str(Path(__file__).resolve().parent))
from zc import metrics, signals  # noqa: E402
from zc.render import ROOT, render  # noqa: E402

OUT = ROOT / "Analysis" / "Reports" / "generated" / "m2_baselines"
FS = 48000.0
BASE = {"threshold": -24.0, "ratio": 4.0, "knee": 0.0, "attack": 5.0, "release": 100.0, "rms": 10.0}
NAMES = {"A": "A  peak, smooth decoupled", "Ap": "A' peak, smooth branching", "B": "B  RMS",
         "C": "C  crest-factor adaptive", "D": "D  dual release", "E": "E  dual front-end"}
RMS_TYPES = {"B", "D", "E"}


def analytic_gr(level_db: np.ndarray, t: float, r: float, w: float) -> np.ndarray:
    over = level_db - t
    slope = 1.0 - 1.0 / r
    gr = np.where(over > 0.0, slope * over, 0.0)
    if w > 0:
        inknee = np.abs(2.0 * over) <= w
        gr = np.where(2.0 * over < -w, 0.0, gr)
        gr = np.where(inknee, slope * (over + w / 2.0) ** 2 / (2.0 * w), gr)
    return gr


def static_curves(lines: list[str]) -> None:
    levels = np.arange(-60.0, 0.1, 2.0)
    x, segs = signals.stepped_sine(FS, levels, step_s=2.0)
    fig, ax = plt.subplots(figsize=(7, 4.5))
    lines += ["## 1. Curva statica (sinusoide 1 kHz a gradini, 2 s per gradino)", "",
              "Livello di rivelazione: picco per A/A'/C; potenza (sinusoide = picco − 3,01 dB) per B/D/E.",
              "", "| Baseline | knee | errore max audio vs analitico (dB) | errore max telemetria vs analitico (dB) |",
              "|---|---|---|---|"]
    for knee in (0.0, 6.0):
        for proc in NAMES:
            s = dict(BASE, knee=knee)
            res = render(proc, x, FS, s)
            gr_tel = res.column("gr_db")
            det = levels - (10 * np.log10(2.0) if proc in RMS_TYPES else 0.0)
            expect = analytic_gr(det, s["threshold"], s["ratio"], knee)
            meas_audio = np.array([-metrics.segment_gain_db(x, res.output, g.start, g.end, 0.2, FS) for g in segs])
            meas_tel = np.array([np.mean(gr_tel[g.end - int(0.2 * FS):g.end]) for g in segs])
            lines.append(f"| {NAMES[proc]} | {knee:.0f} dB | {np.max(np.abs(meas_audio - expect)):.4f} | "
                         f"{np.max(np.abs(meas_tel - expect)):.4f} |")
            if knee == 6.0:
                ax.plot(levels, levels - meas_audio, label=NAMES[proc], lw=1.2)
    lines += ["", "Nota su A': su una sinusoide il rivelatore *smooth branching* rilascia verso la domanda istantanea fra un "
              "picco e il successivo e l'attack lo riporta su a ogni picco; l'equilibrio resta sotto la domanda di picco "
              "(qui ~0,8 dB con τR/τA = 20). È il comportamento noto del rivelatore (Giannoulis et al. 2012: il picco "
              "corretto si raggiunge solo con τR ≫ τA), non un errore d'implementazione: con ingresso DC il test unitario "
              "C++ verifica la curva esatta entro 0,01 dB per tutte le baseline."]
    ax.plot(levels, levels - analytic_gr(levels, -24.0, 4.0, 6.0), "k--", lw=0.8, label="analitica (picco)")
    ax.set_xlabel("livello di picco in ingresso (dBFS)")
    ax.set_ylabel("livello d'uscita (dB)")
    ax.set_title("Curve statiche misurate, T = -24 dB, R = 4:1, knee 6 dB")
    ax.grid(alpha=0.3)
    ax.legend(fontsize=7)
    fig.tight_layout()
    fig.savefig(OUT / "static_curves.png", dpi=130)
    plt.close(fig)
    lines += ["", "![curve statiche](static_curves.png)", ""]


def timing(lines: list[str]) -> None:
    x, segs = signals.tone_burst(FS, -40.0, -10.0, t_low=8.0, t_high=3.0, repeats=1)
    lines += ["## 2. Tempi (gradino di tono 1 kHz −40 → −10 dBFS, attack 5 ms, release 100 ms; 3 s alto, 8 s basso)", "",
              "Tre definizioni (MEASUREMENT_PROTOCOL §4.2): τ63, 10–90 %, assestamento entro 3 dB (attack) / 4 dB (release).",
              "", "| Baseline | ΔGR (dB) | attack τ63 | attack 10–90 | attack settle 3 dB | release τ63 | release 10–90 | release settle 4 dB |",
              "|---|---|---|---|---|---|---|---|"]
    fig, ax = plt.subplots(figsize=(7, 4))
    hi = next(s for s in segs if s.label == "high")
    lo = segs[-1]
    for proc in NAMES:
        res = render(proc, x, FS, BASE)
        gr = res.column("gr_db")
        a = metrics.transition_timing(gr, hi.start, hi.end, FS, 3.0)
        r = metrics.transition_timing(gr, lo.start, lo.end, FS, 4.0)
        lines.append(f"| {NAMES[proc]} | {a.delta_db:.1f} | {a.tau63_ms:.2f} ms | {a.t10_90_ms:.2f} ms | {a.settle_ms:.2f} ms | "
                     f"{r.tau63_ms:.1f} ms | {r.t10_90_ms:.1f} ms | {r.settle_ms:.1f} ms |")
        t = (np.arange(gr.size) - hi.start) / FS * 1000.0
        ax.plot(t, gr, label=NAMES[proc], lw=1.0)
    ax.set_xlim(-50, 5000)
    ax.set_xlabel("tempo dal gradino (ms)")
    ax.set_ylabel("GR (dB)")
    ax.grid(alpha=0.3)
    ax.legend(fontsize=7)
    fig.tight_layout()
    fig.savefig(OUT / "timing.png", dpi=130)
    plt.close(fig)
    lines += ["", "Note: B/D/E includono il ritardo del rivelatore RMS (τ = 10 ms); C sceglie i tempi dal fattore di "
              "cresta (Giannoulis 2013); E ha un attack lento (300 ms) con override veloce oltre +8 dB.", "",
              "![tempi](timing.png)", ""]


def sample_rate_invariance(lines: list[str]) -> None:
    lines += ["## 3. Invarianza delle costanti di tempo alla frequenza di campionamento (A', attack 5 ms, release 100 ms)", "",
              "| fs (Hz) | attack τ63 (ms) | errore | release τ63 (ms) | errore |", "|---|---|---|---|---|"]
    for fs in (44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0):
        # DC-like step (very low frequency square) keeps the peak demand exact.
        n_lo, n_hi = int(1.5 * fs), int(0.5 * fs)  # release segment = 15 time constants
        env = np.concatenate([np.full(n_lo, 10 ** (-40 / 20)), np.full(n_hi, 10 ** (-10 / 20)), np.full(n_lo, 10 ** (-40 / 20))])
        x = env[None, :]
        res = render("Ap", x, fs, dict(BASE, ratio=1e9))
        gr = res.column("gr_db")
        a = metrics.transition_timing(gr, n_lo, n_lo + n_hi, fs, 3.0)
        r = metrics.transition_timing(gr, n_lo + n_hi, gr.size, fs, 4.0)
        lines.append(f"| {fs:.0f} | {a.tau63_ms:.3f} | {100 * (a.tau63_ms / 5.0 - 1):+.2f} % | {r.tau63_ms:.2f} | "
                     f"{100 * (r.tau63_ms / 100.0 - 1):+.2f} % |")
    lines.append("")


def accuracy_and_blocks(lines: list[str]) -> None:
    x = signals.pink_noise(FS, 6.0, -18.0, seed=7, channels=2)
    lines += ["## 4. Accuratezza della GR applicata e invarianza a blocchi (rumore rosa stereo, −18 dBFS RMS)", "",
              "| Baseline | max |GR telemetria − GR dall'audio| (dB) | blocchi 512 vs casuali: max |Δ| |", "|---|---|---|"]
    for proc in NAMES:
        s = dict(BASE, threshold=-30.0)
        a = render(proc, x, FS, s, block=512)
        b = render(proc, x, FS, s, random_blocks=1234)
        mask = np.abs(x[0]) > 1e-3
        applied = -20.0 * np.log10(np.abs(a.output[0][mask]) / np.abs(x[0][mask]))
        err = np.max(np.abs(applied - a.column("gr_db")[mask]))
        lines.append(f"| {NAMES[proc]} | {err:.2e} | {np.max(np.abs(a.output - b.output)):.1e} |")
    lines += ["", "La differenza residua fra GR in telemetria e GR ricavata dall'audio è dovuta alla quantizzazione "
              "float32 di ingresso/uscita.", ""]


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    lines = ["# M2 — Validazione delle baseline convenzionali", "",
             f"Generato: {dt.datetime.now().isoformat(timespec='seconds')} · fs = {FS:.0f} Hz (salvo §3) · "
             f"impostazioni base: {BASE}", "",
             "Comando: `.venv\\Scripts\\python.exe Analysis\\Python\\run_m2_baselines.py`", ""]
    static_curves(lines)
    timing(lines)
    sample_rate_invariance(lines)
    accuracy_and_blocks(lines)
    (OUT / "report.md").write_text("\n".join(lines), encoding="utf-8")
    print((OUT / "report.md").read_text(encoding="utf-8"))


if __name__ == "__main__":
    main()

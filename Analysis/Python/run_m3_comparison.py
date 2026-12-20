"""Milestone 3 evidence: AVDA vs conventional baselines and per-engine ablation on the labelled
synthetic vocal corpus (docs/MEASUREMENT_PROTOCOL.md section 5).

Equal-work rule: every processor's threshold is calibrated so that the mean gain reduction over
vowel frames equals TARGET_GR; side effects are then compared at the same amount of compression.

Run:  .venv\\Scripts\\python.exe Analysis\\Python\\run_m3_comparison.py [--quick]
"""
from __future__ import annotations

import datetime as dt
import json
import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402

sys.path.insert(0, str(Path(__file__).resolve().parent))
from zc import vocal_metrics, voice  # noqa: E402
from zc.render import ROOT, render  # noqa: E402

OUT = ROOT / "Analysis" / "Reports" / "generated" / "m3_comparison"
FS = 48000.0
TARGET_GR = 6.0
COMMON = {"ratio": 4.0, "knee": 6.0, "attack": 8.0, "release": 120.0}

PROCESSORS = {
    "A picco decoupled": ("A", dict(COMMON)),
    "A' picco branching": ("Ap", dict(COMMON)),
    "B RMS": ("B", dict(COMMON, rms=10.0)),
    "C cresta adattivo": ("C", {"ratio": 4.0, "knee": 6.0}),
    "D doppio release": ("D", dict(COMMON, rms=10.0)),
    "E doppio front-end": ("E", dict(COMMON, rms=10.0)),
    "B RMS + HPF sidechain 80 Hz": ("B", dict(COMMON, rms=10.0, hpf=80.0)),
    "E doppio front-end + HPF 80 Hz": ("E", dict(COMMON, rms=10.0, hpf=80.0)),
    "AVDA (Studio)": ("avda", dict(COMMON, defaults="Studio", lift=0.0)),
}
ABLATIONS = {
    "AVDA completo": {},
    "− plosive": {"plosive": 0.0, "plosiveCut": 0.0},
    "− sibilanti": {"sibilance": 0.0, "deEss": 0.0},
    "− articolazione": {"articulation": 0.0},
    "− phrase memory": {"memory": 0.0},
    "− peak engine": {"ceiling": 40.0},
    "strategia Transparent": {"mode": "Transparent"},
}
METRICS = [
    ("vowel_gr_db", "GR vocali"), ("sibilant_extra_gr_db", "GR extra sibilanti ↓"), ("pop_extra_gr_db", "GR extra pop ↓"),
    ("post_pop_duck_db", "duck dopo pop ↓"), ("pop_residual_db", "pop residuo ↓"), ("breath_rel_gain_db", "respiri alzati ↓"), ("pause_rel_gain_db", "rumore pause alzato ↓"),
    ("ending_rel_gain_db", "code di frase alzate"), ("level_std_out_db", "dev. std livello ↓"), ("delta_cvr_db", "ΔCVR"),
    ("delta_cvr_sibilant_db", "ΔCVR sibilanti"), ("delta_cvr_stop_db", "ΔCVR occlusive"), ("phrase_range_out_db", "range frasi"),
]


def gr_of(proc: str, res) -> np.ndarray:
    return -res.column("total_gain") if proc == "avda" else res.column("gr_db")


def vowel_gr(corpus, proc, settings) -> tuple[float, object]:
    res = render(proc, corpus.audio[None, :], FS, settings)
    hop = int(vocal_metrics.FRAME_S * FS)
    labels, _ = voice.frame_labels(corpus, vocal_metrics.FRAME_S)
    grf = vocal_metrics.per_frame(gr_of(proc, res), hop, labels.size)
    return float(np.mean(grf[np.isin(labels, vocal_metrics.VOWEL)])), res


def calibrate(corpus, proc, settings) -> tuple[float, object]:
    """Secant search on the threshold so that the mean vowel GR equals TARGET_GR."""
    t0, t1 = -30.0, -20.0
    g0, r0 = vowel_gr(corpus, proc, dict(settings, threshold=t0))
    g1, r1 = vowel_gr(corpus, proc, dict(settings, threshold=t1))
    for _ in range(8):
        if abs(g1 - TARGET_GR) < 0.05:
            break
        if abs(g1 - g0) < 1e-6:
            t2 = t1 - 3.0
        else:
            t2 = t1 + (TARGET_GR - g1) * (t1 - t0) / (g1 - g0)
        t2 = float(np.clip(t2, -70.0, 0.0))
        t0, g0 = t1, g1
        t1 = t2
        g1, r1 = vowel_gr(corpus, proc, dict(settings, threshold=t1))
    return t1, r1


def run_set(corpus, entries: dict) -> dict:
    results = {}
    for name, (proc, settings) in entries.items():
        thr, res = calibrate(corpus, proc, settings)
        tel = {c: res.column(c) for c in res.columns} if proc == "avda" else None
        m = vocal_metrics.evaluate(corpus, gr_of(proc, res), res.output[0], tel)
        m["threshold_db"] = thr
        results[name] = m
        print(f"    {name:24s} thr {thr:7.2f}  vowelGR {m['vowel_gr_db']:5.2f}", flush=True)
    return results


def table(results: dict, metrics=METRICS) -> list[str]:
    head = "| Processore | soglia | " + " | ".join(lbl for _, lbl in metrics) + " |"
    lines = [head, "|" + "---|" * (len(metrics) + 2)]
    for name, m in results.items():
        cells = " | ".join(f"{m.get(k, float('nan')):.2f}" for k, _ in metrics)
        lines.append(f"| {name} | {m['threshold_db']:.1f} | {cells} |")
    return lines


def excerpt_plot(corpus, path: Path) -> None:
    a, b = int(2.0 * FS), int(8.0 * FS)
    t = np.arange(a, b) / FS
    fig, axes = plt.subplots(2, 1, figsize=(10, 5.5), sharex=True)
    axes[0].plot(t, corpus.audio[a:b], lw=0.4, color="0.3")
    colors = {"sibilant": "tab:orange", "pop": "tab:red", "stop_burst": "tab:purple", "aspiration": "tab:pink",
              "breath": "tab:green", "pause": "0.85"}
    for s in corpus.segments:
        if s.label in colors and s.end > a and s.start < b:
            for ax in axes:
                ax.axvspan(max(a, s.start) / FS, min(b, s.end) / FS, color=colors[s.label], alpha=0.25, lw=0)
    axes[0].set_ylabel("ingresso")
    for name in ("B RMS", "E doppio front-end", "AVDA (Studio)"):
        proc, settings = PROCESSORS[name]
        _, res = calibrate(corpus, proc, settings)
        axes[1].plot(t, gr_of(proc, res)[a:b], lw=1.0, label=name)
    axes[1].set_ylabel("GR broadband (dB)")
    axes[1].set_xlabel("tempo (s)  —  arancio: sibilanti, rosso: pop, viola/rosa: occlusive, verde: respiri, grigio: pause")
    axes[1].legend(fontsize=8)
    axes[1].grid(alpha=0.3)
    fig.tight_layout()
    fig.savefig(path, dpi=130)
    plt.close(fig)


def main() -> None:
    quick = "--quick" in sys.argv
    seconds = 12.0 if quick else 30.0
    OUT.mkdir(parents=True, exist_ok=True)
    corpora = [("parlato, voce maschile", voice.MALE, "speech", 1, {}),
               ("parlato, voce femminile", voice.FEMALE, "speech", 2, {}),
               ("canto, voce femminile", voice.FEMALE, "singing", 3, {}),
               ("canto, voce maschile", voice.MALE, "singing", 4, {}),
               ("STRESS parlato M, sibilanti aspre (+3 dB)", voice.MALE, "speech", 5, {"sibilance_offset_db": 3.0}),
               ("STRESS parlato F, pop forti (+10…+18 dB, impulso di pressione)", voice.FEMALE, "speech", 6,
                {"pop_probability": 0.9, "pop_level_db": (10.0, 18.0)}),
               ("STRESS (caso limite) parlato M, pop sinusoidali 60–150 Hz (+10…+18 dB)", voice.MALE, "speech", 7,
                {"pop_probability": 0.9, "pop_level_db": (10.0, 18.0), "pop_freq_hz": (60.0, 150.0), "pop_model": "sine"})]
    report = ["# M3 — AVDA vs baseline convenzionali e ablazione (corpus sintetico etichettato)", "",
              f"Generato: {dt.datetime.now().isoformat(timespec='seconds')} · fs {FS:.0f} Hz · {seconds:.0f} s per corpus · "
              f"regola di pari lavoro: GR media sulle vocali = {TARGET_GR} dB (soglia calibrata per ogni processore)", "",
              f"Impostazioni comuni: {COMMON}. AVDA: default del modo Studio con ratio/knee/tempi comuni, lift 0.", "",
              "Lettura: ↓ = più basso è meglio. *GR extra* = GR in più sull'evento rispetto alle vocali vicine; "
              "*respiri/rumore alzati* = di quanto il guadagno su respiri/pause supera quello sulle vocali (rilascio che "
              "porta su respiri e rumore); ΔCVR = variazione del rapporto consonante/vocale (negativo = consonanti "
              "attenuate). Il corpus è sintetico: i numeri valgono per questi segnali e **non** sostituiscono il corpus reale.", ""]
    raw = {}
    for title, profile, style, seed, extra in corpora:
        print(f"[{title}]", flush=True)
        corpus = voice.synthesize(profile, style, seconds, seed, FS, **extra)
        res = run_set(corpus, PROCESSORS)
        abl = run_set(corpus, {k: ("avda", dict(PROCESSORS["AVDA (Studio)"][1], **v)) for k, v in ABLATIONS.items()})
        raw[title] = {"processors": res, "ablations": abl}
        report += [f"## {title}", "", "### Confronto con le baseline", ""] + table(res) + ["", "### Ablazione AVDA", ""] + table(abl)
        det = res["AVDA (Studio)"]
        report += ["", "### Rivelatori AVDA (frame da 10 ms, soglia 0,5)", "",
                   "| Rivelatore | precisione | recall (frame) | recall (eventi) | falsi positivi / min |", "|---|---|---|---|---|"]
        for d in ("plosive", "sibilance", "sibilance_vs_hf_noise", "articulation", "lowlevel_vs_breath_pause"):
            report.append(f"| {d} | {det[f'det_{d}_precision']:.2f} | {det[f'det_{d}_recall']:.2f} | "
                          f"{det[f'det_{d}_event_recall']:.2f} | {det[f'det_{d}_fp_per_min']:.1f} |")
        report.append(f"| activity | {det['det_activity_precision']:.2f} | {det['det_activity_recall']:.2f} | — | — |")
        report.append("")
        if seed == 1:
            excerpt_plot(corpus, OUT / "excerpt_male_speech.png")
            report += ["![estratto](excerpt_male_speech.png)", ""]
    (OUT / "metrics.json").write_text(json.dumps(raw, indent=1), encoding="utf-8")
    (OUT / "report.md").write_text("\n".join(report), encoding="utf-8")
    print("\n".join(report))


if __name__ == "__main__":
    main()

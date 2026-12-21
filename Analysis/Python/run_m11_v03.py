"""M11 (v0.3): breath control, room reduction and delivery loudness, measured on labelled synthetic
material through the production DSP (zygote_render). Writes Analysis/Reports/M11_REPORT.md and
Analysis/Reports/generated/m11/results.json. Protocol: docs/MEASUREMENT_PROTOCOL.md section 9.

Usage: .venv\\Scripts\\python.exe Analysis\\Python\\run_m11_v03.py
"""
from __future__ import annotations

import json
import time
from pathlib import Path

import numpy as np

import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from zc import acoustics, loudness, voice  # noqa: E402
from zc.render import render  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / "Analysis" / "Reports" / "M11_REPORT.md"
OUT = ROOT / "Analysis" / "Reports" / "generated" / "m11"
FS = 48000.0
NEUTRAL = dict(defaults="Transparent", ratio=1.0, knee=0.0, ceiling=40.0, deEss=0.0, plosiveCut=0.0, sibilance=0.0,
               plosive=0.0, articulation=0.0, memory=0.0, lift=0.0)


def labels_of(c, n):
    lab = np.array(["other"] * n, dtype=object)
    for s in c.segments:
        lab[s.start:min(s.end, n)] = s.label
    return lab


def level(sig, mask):
    return 10 * np.log10(np.mean(sig[mask] ** 2) + 1e-20)


def aligned(res, n, lookahead_ms):
    lat = int(round(lookahead_ms * 1e-3 * FS))
    y = np.zeros(n)
    y[:n - lat] = res.output[0][lat:n]
    return y


def experiment_breath():
    corpora = {"voce maschile, parlato": voice.synthesize(voice.MALE, "speech", 60.0, seed=5, noise_floor_db=-66.0),
               "voce femminile, parlato": voice.synthesize(voice.FEMALE, "speech", 60.0, seed=6, noise_floor_db=-66.0),
               "voce maschile, canto": voice.synthesize(voice.MALE, "singing", 60.0, seed=7, noise_floor_db=-66.0)}
    out = {}
    for name, c in corpora.items():
        x = c.audio
        n = x.size
        lab = labels_of(c, n)
        vow = lab == "vowel"
        rows = {}
        for depth in (0.0, 6.0, 12.0, 20.0):
            for la in (0.0, 20.0, 40.0):
                if depth == 0.0 and la > 0.0:
                    continue
                res = render("avda", x[None, :], FS, dict(NEUTRAL, breath=depth, lookahead=la))
                y = aligned(res, n, la)
                m = {}
                for L in ("breath", "aspiration", "sibilant", "stop_burst", "vowel_end", "pause"):
                    mask = lab == L
                    if mask.sum() > 100:
                        m[L] = float((level(y, mask) - level(y, vow)) - (level(x, mask) - level(x, vow)))
                m["vowel"] = float(level(y, vow) - level(x, vow))
                rows[f"{depth:g}/{la:g}"] = m
        out[name] = rows
    return out


def experiment_room():
    seg = 15.0
    dists = [0.08, 0.8, 0.08, 0.4]
    sched = [(i * seg, d) for i, d in enumerate(dists)]
    total = seg * len(dists)
    dry = voice.synthesize(voice.MALE, "speech", total, seed=211, noise_floor_db=-150.0)
    rng = np.random.default_rng(5)
    x = acoustics.at_distance(dry.audio, FS, sched, cardioid=True)
    x = x + rng.normal(0.0, 10 ** (-66 / 20), x.size)
    n = x.size
    lab = labels_of(dry, n)
    tail = np.zeros(n, bool)
    for ph in dry.phrases:
        tail[min(n, ph.end + int(0.03 * FS)):min(n, ph.end + int(0.15 * FS))] = True
    tail &= (lab == "pause") | (lab == "other")
    vow = lab == "vowel"
    out = {}
    for room in (0.0, 0.5, 1.0):
        res = render("avda", x[None, :], FS, dict(NEUTRAL, lookahead=20.0, room=room))
        y = aligned(res, n, 20.0)
        segs = []
        for t0, d in sched:
            m = np.zeros(n, bool)
            m[int((t0 + 3) * FS):int((t0 + seg) * FS)] = True
            segs.append({"distance": d, "tail_in": float(level(x, m & tail) - level(x, m & vow)),
                         "tail_out": float(level(y, m & tail) - level(y, m & vow)),
                         "vowel": float(level(y, m & vow) - level(x, m & vow))})
        out[f"{room:g}"] = {"segments": segs, "t60_end": float(res.column("room_t60")[-1])}
    return out


def experiment_delivery():
    corpora = {"voce maschile, parlato": voice.synthesize(voice.MALE, "speech", 90.0, seed=8, noise_floor_db=-66.0),
               "voce femminile, parlato": voice.synthesize(voice.FEMALE, "speech", 90.0, seed=9, noise_floor_db=-66.0),
               "voce maschile, canto": voice.synthesize(voice.MALE, "singing", 90.0, seed=10, noise_floor_db=-66.0)}
    out = {}
    for name, c in corpora.items():
        x = c.audio * 10 ** (-6 / 20)
        rows = {}
        for idx, target in ((1, -23.0), (3, -16.0), (4, -14.0)):
            res = render("avda", x[None, :], FS, dict(defaults="Broadcast", syllable=0.0, distance=0.0, proximity=0.0,
                                                      loudnessTarget=idx, truePeak=1, truePeakCeiling=-1.0))
            y = res.output[0][int(20 * FS):]
            rows[f"{target:g}"] = {"integrated": loudness.integrated_lufs(y, FS), "true_peak": loudness.true_peak_dbtp(y),
                                   "tp_gr_max": float(res.column("tp_gr").max())}
        out[name] = rows
    return out


def fmt(v, d=1):
    return "—" if v is None or not np.isfinite(v) else f"{v:.{d}f}"


def write_report(b, r, d, started):
    L = ["# M11 — Respiri, riduzione della stanza e loudness di consegna (v0.3)", "",
         f"Generato da `Analysis/Python/run_m11_v03.py` il {time.strftime('%Y-%m-%d %H:%M', started)}. Materiale "
         "**sintetico ed etichettato** e misure BS.1770 indipendenti (`zc/loudness.py`): i numeri valgono per questi modelli "
         "di voce e di stanza. Protocollo: docs/MEASUREMENT_PROTOCOL.md sezione 8.1. Le verifiche su voci vere (VocalSet) "
         "sono in DSP_MATHEMATICS §12.8 e nel DEVELOPMENT_LOG.", "",
         "## A. Breath", "",
         "Variazione di livello di ogni categoria **rispetto alle vocali**, uscita contro ingresso (dB; negativo = abbassata "
         "rispetto alla voce). Elaborazione neutra a parte Breath; profondità e lookahead nelle righe.", ""]
    for name, rows in b.items():
        L.append(f"### {name}\n")
        L.append("| Breath / lookahead | respiri | aspirazione | sibilanti | occlusive | fine frase | pause | vocali (assoluto) |")
        L.append("|---|---|---|---|---|---|---|---|")
        for k, m in rows.items():
            dep, la = k.split("/")
            L.append(f"| {dep} dB / {la} ms | **{fmt(m.get('breath'))}** | {fmt(m.get('aspiration'))} | {fmt(m.get('sibilant'))} | "
                     f"{fmt(m.get('stop_burst'))} | {fmt(m.get('vowel_end'))} | {fmt(m.get('pause'))} | {fmt(m.get('vowel'), 2)} |")
        L.append("")
    L += ["## B. Room Reduction", "",
          "Percorso del parlante 8 cm → 80 cm → 8 cm → 40 cm da un cardioide (stanza del protocollo M10: T60 0,45 s, distanza "
          "critica 0,8 m), rumore −66 dBFS, LOOKAHEAD 20 ms, elaborazione neutra a parte Room. *Coda* = livello da 30 a 150 ms "
          "dopo la fine di ogni frase, relativo alle vocali dello stesso tratto (include il rumore della stanza, che la riduzione "
          "lascia stare).", "",
          "| Room | 8 cm: coda in → out | 80 cm | 8 cm | 40 cm | vocali (variazione) | T60 stimato a fine file |",
          "|---|---|---|---|---|---|---|"]
    for k, v in r.items():
        cells = [f"{fmt(s['tail_in'])} → {fmt(s['tail_out'])}" for s in v["segments"]]
        vw = " / ".join(fmt(s["vowel"], 2) for s in v["segments"])
        L.append(f"| {float(k) * 100:.0f} % | " + " | ".join(cells) + f" | {vw} | {fmt(v['t60_end'], 2)} s |")
    L += ["", "## C. Loudness Target e True Peak", "",
          "Modo Broadcast, TRUE PEAK attivo con ceiling −1 dBTP; loudness integrata dell'uscita dopo i primi 20 s e true peak "
          "misurati con l'implementazione indipendente (BS.1770, gating −70 / −10; true peak su ricampionamento 4× a filtro lungo).", "",
          "| Materiale | Target | Integrata misurata | True peak | Riduzione TP massima |", "|---|---|---|---|---|"]
    for name, rows in d.items():
        for t, m in rows.items():
            L.append(f"| {name} | {t} LUFS | **{fmt(m['integrated'], 2)} LUFS** | {fmt(m['true_peak'], 2)} dBTP | {fmt(m['tp_gr_max'])} dB |")
    L.append("")
    REPORT.write_text("\n".join(L) + "\n", encoding="utf-8")


def main():
    started = time.localtime()
    b = experiment_breath(); print("A done", flush=True)
    r = experiment_room(); print("B done", flush=True)
    d = experiment_delivery(); print("C done", flush=True)
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "results.json").write_text(json.dumps({"breath": b, "room": r, "delivery": d}, indent=2, ensure_ascii=False), encoding="utf-8")
    write_report(b, r, d, started)
    print(f"report: {REPORT}")


if __name__ == "__main__":
    main()

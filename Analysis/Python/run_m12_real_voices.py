"""Milestone 12 evidence: distance compensation on real voices (docs/MEASUREMENT_PROTOCOL.md section 8.2).

Every case is a close reference followed by one change:
  LEVEL     the same performance with a level drop and nothing else (a talker moving away from an
            omni microphone, without the room);
  DISTANCE  the same, moved from 8 to 40 cm with the acoustic model of M10 (cardioid or omni, room);
  EFFORT    a real change of vocal effort (forte -> piano / pianissimo of the same singer), or, for
            speech, a simulated one (0.5 and 0.3 dB of alpha ratio per dB of level).
The distance engine (Distance 100 %, Effort Guard 75 %) should undo the first two and leave the third.

Material: local copies of VocalSet (CC BY 4.0), vocadito (CC BY 4.0) and PTDB-TUG (ODbL 1.0), read from
--data (default: ../ZYGOTE-TUNE/Research/Datasets). Nothing from them is stored in this repository:
only the numbers. Speakers with an even index were used to choose the engine's constants, the odd ones
only to check them; both halves are reported.

Usage:  .venv\\Scripts\\python.exe Analysis\\Python\\run_m12_real_voices.py [--baseline old_render.exe]
        (--quick: every fourth speaker, printed only: the report is left alone). The baseline is an older engine built with the present
        zygote_render tool (it needs --telemetry-every).
"""
from __future__ import annotations

import datetime as dt
import json
import os
import sys
import zlib
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, resample_poly, sosfilt

sys.path.insert(0, str(Path(__file__).resolve().parent))
from zc import acoustics  # noqa: E402
from zc.render import ROOT, render, renderer_path  # noqa: E402

FS = 48000
EVERY = 48  # telemetry: one row per millisecond
OUT = ROOT / "Analysis" / "Reports" / "generated" / "m12"
REPORT = ROOT / "Analysis" / "Reports" / "M12_REPORT.md"
SETTINGS = dict({"distance": 1.0, "distanceGuard": 0.75, "lift": 0.0}, **json.loads(os.environ.get("M12_SETTINGS", "{}")))
# M12_BAND=telephone: every case through a narrowband call (resampled to 8 kHz, 300-3400 Hz band-pass of
# the 4th order, back to 48 kHz): no energy above 4 kHz, no high band for the tilt cue.
BAND = os.environ.get("M12_BAND", "")
TELEPHONE = butter(4, [300.0, 3400.0], btype="bandpass", fs=8000, output="sos")
GROUPS = [  # key, kind, description
    ("LT", "level", "canto, note lunghe (stesse vocali)"), ("LS", "level", "canto, note lunghe, vocali in altro ordine, −10 dB"),
    ("SC", "level", "canto, scale lente, −10 dB"), ("AR", "level", "canto, arpeggi, −10 dB"),
    ("EX", "level", "canzoni con testo, −10 dB"), ("EX6", "level", "canzoni con testo, −6 dB"),
    ("VD", "level", "canzoni di dilettanti (vocadito), −10 dB"),
    ("SP", "level", "parlato (PTDB-TUG), −10 dB"), ("SP6", "level", "parlato, −6 dB"),
    ("EXC", "distance", "canzoni, 8 → 40 cm, cardioide"), ("EXO", "distance", "canzoni, 8 → 40 cm, omni"),
    ("SPC", "distance", "parlato, 8 → 40 cm, cardioide"), ("SPO", "distance", "parlato, 8 → 40 cm, omni"),
    ("LT", "effort", "canto, note lunghe, forte → pianissimo"), ("LS", "effort", "canto, note lunghe, forte → pp, vocali in altro ordine"),
    ("SC", "effort", "canto, scale lente, forte → piano"), ("AR", "effort", "canto, arpeggi, forte → piano"),
    ("SPE5", "effort", "parlato, −10 dB con inclinazione 0,5 dB/dB (simulato)"),
    ("SPE3", "effort", "parlato, −10 dB con inclinazione 0,3 dB/dB (simulato)")]


def data_root() -> Path:
    if "--data" in sys.argv:
        return Path(sys.argv[sys.argv.index("--data") + 1])
    return ROOT.parent / "ZYGOTE-TUNE" / "Research" / "Datasets"


def seed_of(s: str) -> int:
    return zlib.crc32(s.encode()) & 0x7FFFFFFF


def load(p: Path) -> np.ndarray:
    fs, x = wavfile.read(p)
    x = x.astype(np.float64) / {"int16": 32768.0, "int32": 2147483648.0}.get(x.dtype.name, 1.0)
    if x.ndim > 1:
        x = x.mean(axis=1)
    return resample_poly(x, 160, 147) if fs == 44100 else x


def frames_db(x: np.ndarray, seconds: float) -> tuple[np.ndarray, int]:
    n = int(seconds * FS)
    m = x.size // n
    return 10 * np.log10(np.mean(x[: m * n].reshape(m, n) ** 2, axis=1) + 1e-20), n


def trim(x: np.ndarray, below_db: float = 35.0) -> np.ndarray:
    e, n = frames_db(x, 0.02)
    k = np.flatnonzero(e > np.percentile(e, 95) - below_db)
    return x[max(0, k[0] - 2) * n: min(e.size, k[-1] + 3) * n] if k.size else x


def active_db(x: np.ndarray) -> float:
    e, _ = frames_db(x, 0.05)
    return float(10 * np.log10(np.mean(10 ** (e[e > np.percentile(e, 95) - 20] / 10))))


def level_db(x: np.ndarray) -> float:
    return float(10 * np.log10(np.mean(x ** 2) + 1e-20))


def fade(x: np.ndarray, s: float = 0.02) -> np.ndarray:
    f = int(s * FS)
    w = 0.5 - 0.5 * np.cos(np.pi * np.arange(f) / f)
    y = x.copy()
    y[:f] *= w
    y[-f:] *= w[::-1]
    return y


def middle(x: np.ndarray, seconds: float) -> np.ndarray:
    """The loudest `seconds` of a long tone."""
    n = int(seconds * FS)
    if x.size <= n:
        return fade(x)
    c = np.concatenate([[0.0], np.cumsum(x ** 2)])
    a = int(np.argmax(c[n:] - c[:-n]))
    return fade(x[a:a + n])


def cat(parts: list[np.ndarray], gap: float = 0.25) -> np.ndarray:
    g = np.zeros(int(gap * FS))
    return np.concatenate([np.concatenate([p, g]) for p in parts])


def case(name: str, group: str, kind: str, split: str, mode: str, ref: np.ndarray, tail: np.ndarray, drop: float,
         noise_db: float = -70.0) -> dict:
    """Reference at -20 dBFS (active level, peak <= -1 dBFS), then the tail; stationary room noise."""
    x = np.concatenate([ref, tail])
    g = min(-20.0 - active_db(ref), -1.0 - 20 * np.log10(np.max(np.abs(x)) + 1e-12))
    noise_db = float(os.environ.get("M12_NOISE_DB", noise_db))  # M12_NOISE_DB: a noisier room for every case
    x = x * 10 ** (g / 20) + np.random.default_rng(seed_of(name)).normal(0, 10 ** (noise_db / 20), x.size)
    if BAND == "telephone":  # the whole signal through a narrowband call: 8 kHz sampling, 300-3400 Hz
        x = resample_poly(sosfilt(TELEPHONE, resample_poly(x, 1, 6)), 6, 1)[: x.size]
    return {"name": name, "group": group, "kind": kind, "split": split, "mode": mode, "x": x, "change": ref.size, "drop": drop}


def songlike(name: str, group: str, split: str, mode: str, y: np.ndarray, ref_s: int, distance: bool, effort: bool) -> list[dict]:
    a, b = ref_s * FS, min(y.size, (ref_s + 15) * FS)
    out = [case(f"{name}_{d}", group + ("" if d == 10 else "6"), "level", split, mode, y[:a], y[a:b] * 10 ** (-d / 20), d) for d in (10, 6)]
    if distance:
        for card in (True, False):
            w = acoustics.at_distance(y[:b], FS, [(0.0, 0.08), (float(ref_s), 0.4)], cardioid=card, seed=seed_of(name) % 1000)
            out.append(case(f"{name}_{card}", group + ("C" if card else "O"), "distance", split, mode, w[:a], w[a:b], float("nan"), -66.0))
    if effort:
        for slope in (0.5, 0.3):
            w = acoustics.effort_change(y[:b], FS, [(0.0, 0.0), (float(ref_s), -10.0)], tilt_db_per_db=slope)
            out.append(case(f"{name}_e{slope}", group + f"E{int(10 * slope)}", "effort", split, mode, w[:a], w[a:b], 10.0, -66.0))
    return out


def vocalset(i: int, singer: str) -> list[dict]:
    d = data_root() / "VocalSet" / "extracted" / "FULL" / singer
    tag, split, out = singer[0] + singer[len(singer.rstrip("0123456789")):], ("A" if i % 2 == 0 else "B"), []
    forte, pp = [], []
    for v in "aeiou":
        f, p = d / "long_tones" / "forte" / f"{tag}_long_forte_{v}.wav", d / "long_tones" / "pp" / f"{tag}_long_pp_{v}.wav"
        if f.exists() and p.exists():
            forte.append(middle(load(f), 2.0))
            pp.append(middle(load(p), 2.0))
    if len(forte) == 5:
        drop = float(np.median([level_db(a) - level_db(b) for a, b in zip(forte, pp)]))
        ref, order = cat(forte + forte), np.random.default_rng(seed_of(singer)).permutation(5)
        out += [case(f"LT_{singer}_e", "LT", "effort", split, "Singing", ref, cat(pp), drop),
                case(f"LT_{singer}_l", "LT", "level", split, "Singing", ref, cat([t * 10 ** (-drop / 20) for t in forte]), drop),
                case(f"LS_{singer}_e", "LS", "effort", split, "Singing", ref, cat([pp[k] for k in order]), drop),
                case(f"LS_{singer}_l", "LS", "level", split, "Singing", ref, cat([forte[k] * 10 ** -0.5 for k in order]), 10.0)]
    for group, context, loud, soft in (("SC", "scales", "slow_forte", "slow_piano"), ("AR", "arpeggios", "fast_forte", "fast_piano")):
        F, P = {}, {}
        for k in "cf":
            for v in "aeiou":
                f, p = d / context / loud / f"{tag}_{context}_{k}_{loud}_{v}.wav", d / context / soft / f"{tag}_{context}_{k}_{soft}_{v}.wav"
                if f.exists() and p.exists():
                    F[k + v], P[k + v] = trim(load(f)), trim(load(p))
        keys = list(F)
        if len(keys) < 6:
            continue
        drop = float(np.median([active_db(F[k]) - active_db(P[k]) for k in keys]))
        order = np.random.default_rng(seed_of(singer + context)).permutation(len(keys))
        ref, n = [], 0
        for j in order:
            ref.append(fade(F[keys[j]]))
            n += ref[-1].size
            if n > 24 * FS:
                break
        level, effort, n = [], [], 0
        for k in [keys[j] for j in order[len(ref):]] + [keys[j] for j in order[::-1]]:
            level.append(fade(F[k]) * 10 ** -0.5)
            effort.append(fade(P[k]))
            n += level[-1].size
            if n > 14 * FS:
                break
        out += [case(f"{group}_{singer}_e", group, "effort", split, "Singing", cat(ref), cat(effort), drop),
                case(f"{group}_{singer}_l", group, "level", split, "Singing", cat(ref), cat(level), 10.0)]
    songs = sorted((d / "excerpts" / "straight").glob("*.wav"))
    if songs:
        y = cat([trim(load(f)) for f in songs], 0.4)
        if y.size > 36 * FS:
            out += songlike(f"EX_{singer}", "EX", split, "Singing", y, 24, True, False)
    return out


def speech(i: int, who: str) -> list[dict]:
    d = data_root() / "PTDB-TUG" / "extracted" / "SPEECH DATA" / ("FEMALE" if who[0] == "F" else "MALE") / "MIC" / who
    files, y, n = sorted(d.glob("*.wav")), [], 0
    for j in np.random.default_rng(seed_of(who)).permutation(len(files)):
        t = fade(trim(load(files[j]), 40.0))
        y.append(t)
        n += t.size + int(0.35 * FS)
        if n > 41 * FS:
            break
    return songlike(f"SP_{who}", "SP", "A" if i % 2 == 0 else "B", "Studio", cat(y, 0.35), 24, True, True) if y else []


def vocadito(i: int, path: str) -> list[dict]:
    y = trim(load(Path(path)))
    if y.size < 24 * FS:
        return []
    return songlike(f"VD_{Path(path).stem}", "VD", "A" if i % 2 == 0 else "B", "Singing", y, int(min(20, 0.6 * y.size / FS)), False, False)


def measure(c: dict, exe: str) -> dict:
    """Mean distance gain on the vowels from 2 s after the change, as a fraction of the level drop."""
    os.environ["ZYGOTE_RENDER"] = exe
    r = render("avda", c["x"][None, :], float(FS), dict(SETTINGS, defaults=c["mode"]), telemetry_every=EVERY)
    g, nuclei = r.column("distance_gain"), r.column("nucleus") > 0.5
    t = np.arange(g.size) * EVERY
    after, before = nuclei & (t > c["change"] + 2 * FS), nuclei & (t > 4 * FS) & (t < c["change"])
    drop = c["drop"]
    if not np.isfinite(drop):  # distance: the drop is the measured one
        env = np.add.reduceat(c["x"] ** 2, np.arange(0, c["x"].size, EVERY))[: g.size] / EVERY
        drop = float(10 * np.log10(np.mean(env[before]) / np.mean(env[after])))
    late = []
    for s in (1, 2, 3, 5, 8, 12):
        window = g[(t >= c["change"] + int(s * FS)) & (t < c["change"] + int((s + 0.5) * FS))]
        late.append(float(np.mean(window)) / drop if window.size else float("nan"))
    settled = nuclei & (t > c["change"] + 5 * FS)
    return {"name": c["name"], "group": c["group"], "kind": c["kind"], "split": c["split"], "drop": drop,
            "fraction": float(np.mean(g[after])) / drop if after.any() else float("nan"),
            "false_gain": float(np.mean(g[before])) if before.any() else 0.0, "course": late,
            # how much the gain moves once settled (standard deviation over the vowels from 5 s on, dB)
            "wobble": float(np.std(g[settled])) if settled.sum() > 10 else float("nan")}


def job(a) -> list[dict]:
    kind, i, who, engines = a
    out = []
    for c in {"vs": vocalset, "sp": speech, "vd": vocadito}[kind](i, who):
        for label, exe in engines:
            out.append(dict(measure(c, exe), engine=label))
    return out


def fmt(v: float) -> str:
    return "n/d" if not np.isfinite(v) else f"{100 * v:.0f}"


def main():
    started = dt.datetime.now()
    engines = [("0.4.0", str(renderer_path()))]
    if "--baseline" in sys.argv:
        engines.insert(0, ("0.3.1", sys.argv[sys.argv.index("--baseline") + 1]))
    quick = "--quick" in sys.argv
    root, step = data_root(), int(os.environ.get("M12_STEP", 4 if quick else 1))
    singers = sorted(p.name for p in (root / "VocalSet" / "extracted" / "FULL").iterdir() if p.is_dir())
    songs = sorted(str(p) for p in (root / "vocadito" / "extracted" / "Audio").glob("vocadito_*.wav"))
    speakers = [f"{g}{k:02d}" for g in "FM" for k in range(1, 11)]
    jobs = [("vs", i, s, engines) for i, s in enumerate(singers)][::step] + [("sp", i, s, engines) for i, s in enumerate(speakers)][::step] \
        + [("vd", i, s, engines) for i, s in enumerate(songs)][::step]
    if os.environ.get("M12_ONLY"):  # e.g. M12_ONLY=sp: speech only (experiments)
        jobs = [j for j in jobs if j[0] in os.environ["M12_ONLY"].split(",")]
    with ProcessPoolExecutor(min(8, max(2, (os.cpu_count() or 4) * 2 // 3))) as ex:
        rows = [r for part in ex.map(job, jobs) for r in part]
    if not quick:
        OUT.mkdir(parents=True, exist_ok=True)
        (OUT / "results.json").write_text(json.dumps(rows, indent=1), encoding="utf-8")

    def med(engine, group, kind, split=None, key="fraction"):
        v = [r[key] for r in rows if r["engine"] == engine and r["group"] == group and r["kind"] == kind and (split is None or r["split"] == split)]
        return float(np.median(v)) if v else float("nan")

    names = [e[0] for e in engines]
    L = ["# M12 — Compensazione della distanza su voci vere\n",
         f"Generato da `Analysis/Python/run_m12_real_voices.py` il {started:%Y-%m-%d %H:%M}"
         f". Protocollo: docs/MEASUREMENT_PROTOCOL.md sezione 8.2. Materiale: VocalSet (20 cantanti, "
         "CC BY 4.0), vocadito (canzoni di dilettanti, CC BY 4.0), PTDB-TUG (20 parlanti, ODbL 1.0), copie locali non incluse nel "
         "repository. Distance 100 %, Effort Guard 75 %, zero latenza; canto in modo Singing, parlato in modo Studio.\n",
         "Ogni caso: circa 20–30 s di voce vicina, poi **un solo cambiamento**. La misura è il guadagno medio del motore sulle vocali da "
         "2 s dopo il cambio, diviso per il calo di livello; mediana sui parlanti. **A** = metà dei parlanti usata per scegliere le "
         "costanti del motore, **B** = metà usata solo per verificarle.\n"]
    for kind, title, text in (("level", "Cali di solo livello (da recuperare: più alto è meglio)", "La stessa esecuzione, più piano di quanto indicato e senza cambio di timbro."),
                              ("distance", "Allontanamento simulato con stanza (da recuperare: più alto è meglio)", "Modello acustico di M10 (campo diretto 1/r, prossimità del cardioide, campo riverberante, rumore a −66 dBFS)."),
                              ("effort", "Cambi di sforzo vocale (da lasciare: più basso è meglio)", "Veri per il canto (forte → piano dello stesso cantante), simulati per il parlato (non esistono coppie forte/piano nel corpus parlato).")):
        L += [f"## {title}\n", text + "\n", "| Materiale | " + " | ".join(f"{n}: tutti (A / B), %" for n in names) + " |", "|---|" + "---|" * len(names)]
        for g, k, d in GROUPS:
            if k == kind:
                L.append(f"| {d} | " + " | ".join(f"**{fmt(med(n, g, k))}** ({fmt(med(n, g, k, 'A'))} / {fmt(med(n, g, k, 'B'))})" for n in names) + " |")
        L.append("")
    L += ["## Andamento nel tempo\n", "Guadagno mediano, in % del calo, negli intervalli di 0,5 s che iniziano 1, 2, 3, 5, 8 e 12 s dopo il cambio (pause comprese: nelle pause il guadagno resta fermo).\n",
          "| Materiale | Versione | 1 s | 2 s | 3 s | 5 s | 8 s | 12 s |", "|---|---|---|---|---|---|---|---|"]
    for g, k, d in GROUPS:
        if (g, k) in (("EX", "level"), ("SP", "level"), ("SPO", "distance"), ("LT", "effort"), ("SPE5", "effort")):
            for n in names:
                c = [r["course"] for r in rows if r["engine"] == n and r["group"] == g and r["kind"] == k]
                L.append(f"| {d} | {n} | " + " | ".join(fmt(float(np.nanmedian([x[q] for x in c])) if np.isfinite([x[q] for x in c]).any() else float("nan")) for q in range(6)) + " |")
    L += ["", "## Guadagno falso prima del cambio\n", "Guadagno medio (dB) sulle vocali della parte vicina, da 4 s in poi, dove non serve alcun guadagno.\n",
          "| Materiale | " + " | ".join(names) + " |", "|---|" + "---|" * len(names)]
    for g, k, d in GROUPS:
        if k == "level" and g in ("LT", "SC", "AR", "EX", "VD", "SP"):
            v = {n: np.mean([r["false_gain"] for r in rows if r["engine"] == n and r["group"] == g and r["kind"] == k]) for n in names}
            L.append(f"| {d.split(',')[0]}, {d.split(',')[1].strip()} | ".replace("−10 dB", "vicino") + " | ".join(f"{v[n]:.2f}" for n in names) + " |")
    L += ["", "## Limiti\n",
          "- Il parlato non ha cambi di sforzo veri: quelli simulati spostano solo l'inclinazione spettrale.",
          "- La distanza è un modello del primo ordine (vedi M10), non registrazioni a più distanze.",
          "- Le mediane nascondono i singoli: alcuni cantanti non scuriscono il *piano*, e per loro il motore lo tratta come distanza.",
          "- I numeri sono guadagni del motore, non un giudizio d'ascolto.", ""]
    if not quick:
        REPORT.write_text("\n".join(L) + "\n", encoding="utf-8")
    print("\n".join(L[4:]))
    print(f"{len(rows)} renders, {(dt.datetime.now() - started).total_seconds():.0f} s" + (f"; report: {REPORT}" if not quick else ""))


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()

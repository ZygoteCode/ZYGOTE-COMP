"""Milestone 10 evidence: syllable-synchronous gain (H) and distance compensation (I) on labelled
synthetic material (docs/MEASUREMENT_PROTOCOL.md section 8).

A. Syllable equalisation: corpora with alternating stress (+-4 dB) and random per-syllable jitter
   (2 dB). AVDA's syllable engine alone (leveler at ratio 1, everything else neutral) is compared
   with fast conventional compressors calibrated to the SAME within-phrase syllable spread
   (equal-work rule); side effects are then compared: intra-syllable gain variation (envelope
   distortion inside a nucleus), consonant-vowel ratio change, noise lift in pauses.
B. Distance: a talker moving between 8 cm and 25-80 cm from a cardioid in a room (rc 0.8 m,
   T60 0.45 s), and a separate corpus where only the vocal effort changes (-5..-12 dB with the
   spectral tilt of lower effort). AVDA's distance engine alone vs a slow compressor calibrated to
   the same near/far correction; effort leakage = fraction of an effort drop that is undone.
C. The complete Broadcast chain with the v0.2 engines on and off.
D. Ablations of the syllable engine's controls.

Run:  .venv\\Scripts\\python.exe Analysis\\Python\\run_m10_syllable_distance.py [--quick]
"""
from __future__ import annotations

import datetime as dt
import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from zc import acoustics, syllable_metrics as sm, vocal_metrics, voice  # noqa: E402
from zc.render import ROOT, render  # noqa: E402

OUT = ROOT / "Analysis" / "Reports" / "generated" / "m10"
REPORT = ROOT / "Analysis" / "Reports" / "M10_REPORT.md"
FS = 48000.0
QUICK = "--quick" in sys.argv
SECONDS = 40.0 if QUICK else 75.0

ISOLATED = {"defaults": "Transparent", "ratio": 1.0, "knee": 0.0, "ceiling": 40.0, "deEss": 0.0, "plosiveCut": 0.0,
            "sibilance": 0.0, "plosive": 0.0, "articulation": 0.0, "memory": 0.0, "lift": 0.0, "amount": 1.0}
SSG = dict(ISOLATED, syllable=1.0, syllableTolerance=0.0, syllableBoost=12.0, syllableCut=12.0)
DIST = dict(ISOLATED, distance=1.0, distanceMaxGain=18.0, distanceGuard=0.75)
FAST_COMP = {"ratio": 4.0, "knee": 6.0, "attack": 5.0, "release": 60.0}
SLOW_COMP = {"ratio": 4.0, "knee": 6.0, "attack": 50.0, "release": 1000.0}


def add_noise(x: np.ndarray, db: float, seed: int) -> np.ndarray:
    from scipy import signal
    rng = np.random.default_rng(seed)
    noise = rng.normal(size=x.size + 4096)
    pink = signal.lfilter([0.049922035, -0.095993537, 0.050612699, -0.004408786],
                          [1, -2.494956002, 2.017265875, -0.522189400], noise)[4096:]
    return x + pink / np.sqrt(np.mean(pink ** 2)) * 10.0 ** (db / 20.0)


def run(proc: str, x: np.ndarray, settings: dict):
    """Renders mono x; returns (aligned output, aligned GR in dB)."""
    res = render(proc, x[None, :], FS, settings)
    shift = int(res.meta.get("latency_samples", 0))
    y = sm.align(res.output[0], shift)
    gr = -res.column("total_gain") if proc == "avda" else res.column("gr_db")
    return y, sm.align(gr, shift)


def calibrate(proc: str, x: np.ndarray, base: dict, metric, target: float, lo=-70.0, hi=-5.0, iters=11):
    """Bisection on the threshold so that metric(output) == target (metric decreasing with work)."""
    best = None
    for _ in range(iters):
        mid = 0.5 * (lo + hi)
        y, gr = run(proc, x, dict(base, threshold=mid))
        v = metric(y)
        best = (mid, y, gr, v)
        if v > target:   # not enough work: lower the threshold
            hi = mid
        else:
            lo = mid
    return best


# --------------------------------------------------------------------------------------------------
def syllable_corpora() -> dict:
    out = {}
    for name, prof, style, stress in (("voce maschile, parlato", voice.MALE, "speech", 4.0),
                                      ("voce femminile, parlato", voice.FEMALE, "speech", 4.0),
                                      ("voce maschile, canto", voice.MALE, "singing", 3.0)):
        c = voice.synthesize(prof, style, SECONDS, seed=101 + len(out), stress_db=stress, syllable_jitter_db=2.0,
                             noise_floor_db=-66.0)
        out[name] = c
    return out


def experiment_a(corpora: dict) -> dict:
    results = {}
    for name, c in corpora.items():
        x = c.audio
        rows = {}

        def metrics(y, gr):
            m = sm.syllable_stats(c, x, y)
            v = vocal_metrics.evaluate(c, gr, y)
            m.update({k: v[k] for k in ("delta_cvr_db", "pause_rel_gain_db", "breath_rel_gain_db", "vowel_gr_db")})
            return m

        # Singing uses the Singing mode's syllable sensitivity (6 dB): vibrato of 23-38 %
        # intensity modulation is 4-7 dB peak to peak and would split notes at 4 dB.
        ssg = dict(SSG, syllableSensitivity=6.0) if "canto" in name else dict(SSG)
        for la in (0, 20, 40):
            y, gr = run("avda", x, dict(ssg, lookahead=la))
            rows[f"AVDA sillabe, lookahead {la} ms"] = metrics(y, gr)
        if "canto" in name:
            y, gr = run("avda", x, dict(SSG, lookahead=20))
            rows["AVDA sillabe, lookahead 20 ms, sensibilità 4 dB (impostazione da parlato)"] = metrics(y, gr)
        target = rows["AVDA sillabe, lookahead 20 ms"]["syl_spread_out_db"]
        spread = lambda y: sm.syllable_stats(c, x, y)["syl_spread_out_db"]  # noqa: E731
        for label, proc, base in (("B RMS veloce (5/60 ms, 4:1)", "B", dict(FAST_COMP, rms=10.0)),
                                  ("A picco veloce (1/60 ms, 4:1)", "A", dict(FAST_COMP, attack=1.0)),
                                  ("AVDA leveler v0.1 (Studio, 4:1, sillabe off)", "avda",
                                   {"defaults": "Studio", "ratio": 4.0, "attack": 5.0, "release": 60.0, "lift": 0.0})):
            thr, y, gr, v = calibrate(proc, x, base, spread, target)
            m = metrics(y, gr)
            m["threshold_db"] = thr
            rows[label + " - stessa dispersione"] = m
        results[name] = rows
    return results


# --------------------------------------------------------------------------------------------------
def distance_material():
    dry = voice.synthesize(voice.MALE, "speech", SECONDS + 15.0, seed=211, noise_floor_db=-150.0)
    total = dry.audio.size / FS
    step = total / 6.0
    sched = [(0.0, 0.08), (step, 0.4), (2 * step, 0.08), (3 * step, 0.8), (4 * step, 0.08), (5 * step, 0.25)]
    card = add_noise(acoustics.at_distance(dry.audio, FS, sched, cardioid=True), -66.0, 5)
    omni = add_noise(acoustics.at_distance(dry.audio, FS, sched, cardioid=False), -66.0, 6)
    eff_sched = [(0.0, 0.0), (step, -8.0), (2 * step, 0.0), (3 * step, -12.0), (4 * step, 0.0), (5 * step, -5.0)]
    near = acoustics.at_distance(acoustics.effort_change(dry.audio, FS, eff_sched), FS, [(0.0, 0.08)], cardioid=True)
    effort = add_noise(near, -66.0, 7)
    # Same content with the pitch of lower effort as well: 0.25 semitones per dB (half of the low end
    # of the ~5 Hz/dB reported by Lienard & Di Benedetto 1999; deliberately conservative).
    dry_f0 = voice.synthesize_f0_schedule(voice.MALE, "speech", SECONDS + 15.0, 211, [(t, 0.25 * d) for t, d in eff_sched])
    near_f0 = acoustics.at_distance(acoustics.effort_change(dry_f0.audio, FS, eff_sched), FS, [(0.0, 0.08)], cardioid=True)
    effort_f0 = add_noise(near_f0, -66.0, 7)
    return dry, total, sched, card, omni, eff_sched, effort, effort_f0


def distance_metrics(c, total, sched, x, y, values, light: bool = False) -> dict:
    regions = sm.regions_from_schedule(sched, total, FS)
    rx, ry = sm.vowel_powers(c, x, not light), sm.vowel_powers(c, y, not light)
    m = {}
    ref_in = sm.region_level(rx, regions[values[0]])
    ref_out = sm.region_level(ry, regions[values[0]])
    for v in values[1:]:
        m[f"diff_in_{v}"] = ref_in - sm.region_level(rx, regions[v])
        m[f"diff_out_{v}"] = ref_out - sm.region_level(ry, regions[v])
    if light:
        return m
    bal_in0, bal_out0 = sm.band_balance(rx, regions[values[0]]), sm.band_balance(ry, regions[values[0]])
    p_in0, p_out0 = sm.pause_level(c, x, regions[values[0]]), sm.pause_level(c, y, regions[values[0]])
    for v in values[1:]:
        m[f"lf_in_{v}"] = bal_in0 - sm.band_balance(rx, regions[v])
        m[f"lf_out_{v}"] = bal_out0 - sm.band_balance(ry, regions[v])
        m[f"pause_rise_{v}"] = (sm.pause_level(c, y, regions[v]) - sm.pause_level(c, x, regions[v])) - (p_out0 - p_in0)
    return m


def experiment_b():
    dry, total, sched, card, omni, eff_sched, effort, effort_f0 = distance_material()
    far_values = [0.08, 0.4, 0.8, 0.25]
    eff_values = [0.0, -8.0, -12.0, -5.0]
    res = {"cardioide": {}, "omni": {}, "sforzo": {}, "sforzo_f0": {}}
    configs = {"AVDA distanza, guard 75 %": dict(DIST),
               "AVDA distanza, guard 0 %": dict(DIST, distanceGuard=0.0),
               "AVDA distanza, guard 100 %": dict(DIST, distanceGuard=1.0),
               "AVDA distanza, guard 75 %, prossimità 50 %": dict(DIST, proximity=0.5)}
    for label, s in configs.items():
        y, _ = run("avda", card, s)
        res["cardioide"][label] = distance_metrics(dry, total, sched, card, y, far_values)
        y, _ = run("avda", effort, s)
        res["sforzo"][label] = distance_metrics(dry, total, eff_sched, effort, y, eff_values)
        y, _ = run("avda", effort_f0, s)
        res["sforzo_f0"][label] = distance_metrics(dry, total, eff_sched, effort_f0, y, eff_values)
    y, _ = run("avda", omni, DIST)
    res["omni"]["AVDA distanza, guard 75 %"] = distance_metrics(dry, total, sched, omni, y, far_values)

    # Slow compressor at the same mean near/far correction as AVDA (guard 75 %), then on effort.
    target = np.mean([res["cardioide"]["AVDA distanza, guard 75 %"][f"diff_out_{v}"] for v in far_values[1:]])

    def mean_diff(yy):
        mm = distance_metrics(dry, total, sched, card, yy, far_values, light=True)
        return np.mean([mm[f"diff_out_{v}"] for v in far_values[1:]])

    thr, y, _, _ = calibrate("B", card, dict(SLOW_COMP, rms=50.0), mean_diff, target)
    label = "B RMS lento (50/1000 ms, 4:1) - stessa correzione"
    res["cardioide"][label] = distance_metrics(dry, total, sched, card, y, far_values)
    res["cardioide"][label]["threshold_db"] = thr
    y, _ = run("B", effort, dict(SLOW_COMP, rms=50.0, threshold=thr))
    res["sforzo"][label] = distance_metrics(dry, total, eff_sched, effort, y, eff_values)
    y, _ = run("B", effort_f0, dict(SLOW_COMP, rms=50.0, threshold=thr))
    res["sforzo_f0"][label] = distance_metrics(dry, total, eff_sched, effort_f0, y, eff_values)
    return res


# --------------------------------------------------------------------------------------------------
def experiment_c(corpora: dict):
    dry, total, sched, card, _, eff_sched, _, effort = distance_material()
    c = corpora["voce maschile, parlato"]
    out = {}
    for label, extra in (("Broadcast con H/I (default di modo)", {}),
                         ("Broadcast con H/I spenti", {"syllable": 0.0, "distance": 0.0, "proximity": 0.0})):
        s = dict({"defaults": "Broadcast"}, **extra)
        y, gr = run("avda", c.audio, s)
        m = sm.syllable_stats(c, c.audio, y)
        v = vocal_metrics.evaluate(c, gr, y)
        m.update({k: v[k] for k in ("delta_cvr_db", "pause_rel_gain_db", "vowel_gr_db", "level_std_out_db")})
        y, _ = run("avda", card, s)
        dm = distance_metrics(dry, total, sched, card, y, [0.08, 0.4, 0.8, 0.25])
        m["near_far_out_mean"] = float(np.mean([dm[f"diff_out_{v}"] for v in (0.4, 0.8, 0.25)]))
        m["near_far_in_mean"] = float(np.mean([dm[f"diff_in_{v}"] for v in (0.4, 0.8, 0.25)]))
        y, _ = run("avda", effort, s)
        em = distance_metrics(dry, total, eff_sched, effort, y, [0.0, -8.0, -12.0, -5.0])
        m["effort_out_mean"] = float(np.mean([em[f"diff_out_{v}"] for v in (-8.0, -12.0, -5.0)]))
        m["effort_in_mean"] = float(np.mean([em[f"diff_in_{v}"] for v in (-8.0, -12.0, -5.0)]))
        out[label] = m
    return out


def experiment_d(corpora: dict):
    c = corpora["voce maschile, parlato"]
    x = c.audio
    variants = {
        "riferimento (tolleranza 0, speed 10 ms, target 50 %, contesto 9, sens. 4 dB)": {},
        "tolleranza 1 dB": {"syllableTolerance": 1.0},
        "tolleranza 3 dB": {"syllableTolerance": 3.0},
        "speed 5 ms": {"syllableSpeed": 5.0},
        "speed 25 ms": {"syllableSpeed": 25.0},
        "target 0 % (solo tagli)": {"syllableTarget": 0.0, "syllableBoost": 0.0},
        "target 100 % (solo boost)": {"syllableTarget": 1.0, "syllableCut": 0.0},
        "contesto 5 sillabe": {"syllableContext": 5},
        "contesto 17 sillabe": {"syllableContext": 17},
        "sensibilità 3 dB": {"syllableSensitivity": 3.0},
        "sensibilità 6 dB": {"syllableSensitivity": 6.0},
        "amount 50 %": {"syllable": 0.5},
    }
    out = {}
    for label, extra in variants.items():
        y, gr = run("avda", x, dict(SSG, lookahead=20, **extra))
        m = sm.syllable_stats(c, x, y)
        v = vocal_metrics.evaluate(c, gr, y)
        m["delta_cvr_db"] = v["delta_cvr_db"]
        m["mean_gain_db"] = -v["vowel_gr_db"]
        out[label] = m
    return out


# --------------------------------------------------------------------------------------------------
def fmt(v, d=2):
    return "n/d" if v is None or (isinstance(v, float) and not np.isfinite(v)) else f"{v:.{d}f}"


def write_report(a, b, c, d, started):
    L = []
    L.append("# M10 — Livellamento sillabico (H) e compensazione della distanza (I)\n")
    L.append(f"Generato da `Analysis/Python/run_m10_syllable_distance.py` il {started:%Y-%m-%d %H:%M} "
             f"({'rapido' if QUICK else 'completo'}, {SECONDS:.0f} s per corpus). Materiale **sintetico ed etichettato** "
             "(nessuna registrazione reale): i numeri valgono per questo modello di voce e di stanza, non come garanzia "
             "su ogni sorgente. Protocollo: docs/MEASUREMENT_PROTOCOL.md sezione 8.\n")
    L.append("## A. Sillabe forti e deboli allo stesso livello\n")
    L.append("Corpus con accento alternato (±4 dB, canto ±3 dB) e variazione casuale per sillaba (σ 2 dB). "
             "*Dispersione* = deviazione standard dei livelli dei nuclei vocalici dentro ogni frase (media sulle frasi); "
             "*adiacente* = differenza media tra sillabe consecutive; *variazione interna* = deviazione standard del "
             "guadagno su finestre di 10 ms dentro ogni nucleo (quanto il processore deforma la sillaba stessa); "
             "*ΔCVR* = variazione del rapporto consonanti/vocali; *pause* = rumore nelle pause alzato rispetto alle vocali. "
             "I compressori sono calibrati (soglia) per ottenere **la stessa dispersione** di AVDA con lookahead 20 ms.\n")
    for corpus, rows in a.items():
        L.append(f"### {corpus}\n")
        L.append("| Processore | Dispersione in → out (dB) | Adiacente in → out (dB) | Variazione interna (dB) ↓ | Corr. guadagno/livello | ΔCVR (dB) | Pause alzate (dB) ↓ |")
        L.append("|---|---|---|---|---|---|---|")
        for k, m in rows.items():
            L.append(f"| {k} | {fmt(m['syl_spread_in_db'])} → {fmt(m['syl_spread_out_db'])} | "
                     f"{fmt(m['syl_adjacent_in_db'])} → {fmt(m['syl_adjacent_out_db'])} | {fmt(m['syl_intra_gain_std_db'])} | "
                     f"{fmt(m['syl_gain_vs_level_corr'])} | {fmt(m['delta_cvr_db'])} | {fmt(m['pause_rel_gain_db'])} |")
        L.append("")
    L.append("## B. Voce lontana allo stesso livello della voce vicina\n")
    L.append("Il parlante alterna 8 cm (riferimento) e 40 / 80 / 25 cm da un cardioide in una stanza con distanza critica "
             "0,8 m e T60 0,45 s (modello: campo diretto 1/r con effetto di prossimità del primo ordine + campo riverberante "
             "costante, DRR = 20 log10(rc/r)). Differenze vicino − lontano sui nuclei vocalici, misurate da 2 s dopo ogni "
             "cambio. *LF* = variazione del bilanciamento (<250 Hz contro 250–2000 Hz) tra vicino e lontano. *Pause* = rumore "
             "di fondo nelle pause dei tratti lontani, rispetto ai tratti vicini (quanto il rumore viene alzato).\n")
    L.append("| Processore | 40 cm: in → out (dB) | 80 cm: in → out | 25 cm: in → out | LF 40 cm in → out | Pause 40/80 cm (dB) ↓ |")
    L.append("|---|---|---|---|---|---|")
    for k, m in b["cardioide"].items():
        L.append(f"| {k} | {fmt(m['diff_in_0.4'])} → {fmt(m['diff_out_0.4'])} | {fmt(m['diff_in_0.8'])} → {fmt(m['diff_out_0.8'])} | "
                 f"{fmt(m['diff_in_0.25'])} → {fmt(m['diff_out_0.25'])} | {fmt(m['lf_in_0.4'])} → {fmt(m['lf_out_0.4'])} | "
                 f"{fmt(m['pause_rise_0.4'])} / {fmt(m['pause_rise_0.8'])} |")
    for k, m in b["omni"].items():
        L.append(f"| {k} (microfono omni) | {fmt(m['diff_in_0.4'])} → {fmt(m['diff_out_0.4'])} | {fmt(m['diff_in_0.8'])} → {fmt(m['diff_out_0.8'])} | "
                 f"{fmt(m['diff_in_0.25'])} → {fmt(m['diff_out_0.25'])} | {fmt(m['lf_in_0.4'])} → {fmt(m['lf_out_0.4'])} | "
                 f"{fmt(m['pause_rise_0.4'])} / {fmt(m['pause_rise_0.8'])} |")
    L.append("")
    for key, title, text in (
            ("sforzo", "Cambi di sforzo vocale, solo inclinazione (non devono essere annullati)",
             "Stesso parlante, sempre a 8 cm, che parla più piano di 8 / 12 / 5 dB con l'inclinazione spettrale dello "
             "sforzo ridotto (0,5 dB di alpha ratio per dB) ma **senza** cambiare il pitch: il caso del canto, dove "
             "l'indizio di pitch non si usa. *Perdita* = frazione del calo di sforzo annullata dal processore "
             "(0 % = dinamica espressiva intatta, 100 % = appiattita)."),
            ("sforzo_f0", "Cambi di sforzo vocale, inclinazione e pitch (parlato)",
             "Stesso contenuto, con anche il pitch che scende di 0,25 semitoni per dB (metà del limite basso dei ~5 Hz/dB "
             "di Liénard & Di Benedetto 1999: ipotesi prudente).")):
        L.append(f"### {title}\n")
        L.append(text + "\n")
        L.append("| Processore | −8 dB: in → out (perdita) | −12 dB: in → out (perdita) | −5 dB: in → out (perdita) |")
        L.append("|---|---|---|---|")
        for k, m in b[key].items():
            cells = []
            for v in (-8.0, -12.0, -5.0):
                i, o = m[f"diff_in_{v}"], m[f"diff_out_{v}"]
                cells.append(f"{fmt(i)} → {fmt(o)} ({fmt(100.0 * (1.0 - o / i), 0)} %)")
            L.append(f"| {k} | " + " | ".join(cells) + " |")
        L.append("")
    L.append("## C. Catena completa (modo Broadcast)\n")
    L.append("Sillabe: voce maschile parlata; distanza: percorso cardioide di B; sforzo: corpus con pitch (Broadcast è un modo da parlato; fino alla v0.2.0 qui si usava il corpus con la sola inclinazione). Nella catena completa il leveler riduce comunque i cambi di sforzo come ogni compressore: la guardia protegge solo dalla compensazione di distanza.\n")
    L.append("| Configurazione | Dispersione sillabe out (dB) | Var. interna (dB) | ΔCVR (dB) | Pause alzate (dB) | Vicino−lontano in → out (media, dB) | Sforzo in → out (media, dB) |")
    L.append("|---|---|---|---|---|---|---|")
    for k, m in c.items():
        L.append(f"| {k} | {fmt(m['syl_spread_in_db'])} → {fmt(m['syl_spread_out_db'])} | {fmt(m['syl_intra_gain_std_db'])} | "
                 f"{fmt(m['delta_cvr_db'])} | {fmt(m['pause_rel_gain_db'])} | {fmt(m['near_far_in_mean'])} → {fmt(m['near_far_out_mean'])} | "
                 f"{fmt(m['effort_in_mean'])} → {fmt(m['effort_out_mean'])} |")
    L.append("")
    L.append("## D. Ablazione dei controlli del motore sillabico (voce maschile, lookahead 20 ms)\n")
    L.append("| Variante | Dispersione in → out (dB) | Adiacente out (dB) | Var. interna (dB) | Guadagno medio vocali (dB) | ΔCVR (dB) |")
    L.append("|---|---|---|---|---|---|")
    for k, m in d.items():
        L.append(f"| {k} | {fmt(m['syl_spread_in_db'])} → {fmt(m['syl_spread_out_db'])} | {fmt(m['syl_adjacent_out_db'])} | "
                 f"{fmt(m['syl_intra_gain_std_db'])} | {fmt(m['mean_gain_db'])} | {fmt(m['delta_cvr_db'])} |")
    L.append("")
    REPORT.write_text("\n".join(L) + "\n", encoding="utf-8")


def main():
    started = dt.datetime.now()
    OUT.mkdir(parents=True, exist_ok=True)
    corpora = syllable_corpora()
    a = experiment_a(corpora)
    print("A done")
    b = experiment_b()
    print("B done")
    c = experiment_c(corpora)
    print("C done")
    d = experiment_d(corpora)
    print("D done")
    (OUT / "results.json").write_text(json.dumps({"A": a, "B": b, "C": c, "D": d}, indent=2, ensure_ascii=False), encoding="utf-8")
    write_report(a, b, c, d, started)
    print(f"report: {REPORT}")


if __name__ == "__main__":
    sys.stdout.reconfigure(line_buffering=True)
    main()

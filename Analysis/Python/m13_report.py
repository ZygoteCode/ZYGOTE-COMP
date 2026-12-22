"""M13 report: ZYGOTE COMP against installed commercial plug-ins (results of run_m13_competitors.py).

The report names the products, so it is written to Analysis/Reports/private/ (outside git: licence
terms of the products measured). Usage:
    .venv\\Scripts\\python.exe Analysis\\Python\\m13_report.py results.json [report.md] [--title "..."]
"""
from __future__ import annotations

import datetime as dt
import json
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]


def f(v, d=1, signed=False):
    if v is None or (isinstance(v, float) and not np.isfinite(v)):
        return "—"
    return f"{v:+.{d}f}" if signed else f"{v:.{d}f}"


def comp_section(r: dict) -> list[str]:
    L = ["## 1. Compressori a parità di lavoro", "",
         "Ogni processore è tarato (bisezione sul primo attraversamento, dal lato debole) per ottenere la **stessa "
         "uniformità di livello** (deviazione standard del livello per frame) che ZYGOTE COMP (modo Studio) ottiene con "
         "6 dB di riduzione media sulle vocali. A parità di risultato si confrontano gli effetti collaterali. Ratio 4:1, "
         "knee 6 dB, attacco 8 ms e rilascio 120 ms dove il processore ha questi controlli; LA-2A e 1176 con i loro tempi.",
         "", "Lettura (↓ = più basso è meglio): **GR vocali** = riduzione che serve per lo stesso risultato; **frasi** = "
         "escursione dei livelli di frase in uscita; **sillabe** = dispersione delle sillabe; **modulaz.** = variazione del "
         "guadagno dentro le sillabe; **respiri / pause** = di quanto il guadagno su respiri e pause supera quello sulle "
         "vocali (rilascio che alza respiri e rumore); **pop** = GR in più sui pop; **duck** = abbassamento dopo il pop; "
         "**ΔCVR** = variazione del rapporto consonanti/vocali (vicino a 0 = articolazione intatta); **G −50** = guadagno "
         "statico a −50 dBFS (0 = trasparente a basso livello).", ""]
    names = [n for n in r if not r[n].get("error")]
    corpora = list(next(iter(r[n]["rows"] for n in names)).keys()) if names else []
    cols = [("vowel_gr_db", "GR vocali ↓", 1), ("phrase_range_out_db", "frasi ↓", 2), ("syl_spread_out_db", "sillabe ↓", 2),
            ("syl_intra_gain_std_db", "modulaz. ↓", 2), ("breath_rel_gain_db", "respiri ↓", 1), ("pause_rel_gain_db", "pause ↓", 1),
            ("pop_extra_gr_db", "pop ↓", 1), ("post_pop_duck_db", "duck ↓", 1), ("delta_cvr_db", "ΔCVR", 1), ("static_gain_db", "G −50", 1)]
    for c in corpora:
        L += [f"### {c}", "", "| Processore | tarato | " + " | ".join(t for _, t, _ in cols) + " |", "|---|---|" + "---|" * len(cols)]
        for n in names:
            row = r[n]["rows"].get(c)
            if not row:
                continue
            L.append(f"| {n} | {'sì' if row.get('reached') else '**no**'} | " + " | ".join(f(row.get(k), d) for k, _, d in cols) + " |")
        L.append("")
    # Averages over the corpora where the processor reached the target.
    L += ["### Media sui quattro materiali (solo dove la taratura è riuscita)", "",
          "| Processore | materiali | " + " | ".join(t for _, t, _ in cols[:8]) + " | THD+N (dB) | carico CPU | latenza |", "|---|---|" + "---|" * 11]
    for n in names:
        rows = [v for v in r[n]["rows"].values() if v.get("reached")]
        if not rows:
            L.append(f"| {n} | 0 | " + " | ".join("—" for _ in range(11)) + " |")
            continue
        avg = {k: float(np.mean([x[k] for x in rows if k in x])) for k, _, _ in cols[:8]}
        first = next(iter(r[n]["rows"].values()))
        load = float(np.mean([x.get("load", np.nan) for x in r[n]["rows"].values()]))
        L.append(f"| {n} | {len(rows)} | " + " | ".join(f(avg[k], d) for k, _, d in cols[:8])
                 + f" | {f(first.get('thd_n_db'), 0)} | {100 * load:.1f} % | {first.get('latency', 0)} |")
    L.append("")
    for n in r:
        if r[n].get("error"):
            L.append(f"- {n}: non misurabile ({r[n]['error'].splitlines()[0][:160]})")
    return L + [""]


def distance_section(r: dict) -> list[str]:
    L = ["## 2. Voce lontana: compensazione della distanza", "",
         "Casi reali di M12 (VocalSet, PTDB-TUG): voce vicina, poi un solo cambiamento. Ogni processore è tarato per "
         "recuperare la stessa frazione di un calo di livello sulle note lunghe (quella di ZYGOTE Distance); poi si guarda "
         "quanto recupera degli altri cali (**più alto è meglio**) e quanto **sfà** dei cambi di sforzo vocale veri "
         "(forte → piano: **più basso è meglio**). Frazione = livello recuperato sul calo, mediana dei casi.", ""]
    names = [n for n in r if not r[n].get("error")]
    groups = sorted({(row["kind"], row["group"]) for n in names for row in r[n]["rows"]})
    kinds = {"level": "calo di livello", "distance": "allontanamento", "effort": "sforzo (da lasciare)"}
    header = [f"{kinds.get(k, k)} {g}" for k, g in groups]
    L += ["| Processore | tarato | " + " | ".join(header) + " |", "|---|---|" + "---|" * len(header)]
    for n in names:
        cells = []
        for k, g in groups:
            v = [row["undone"] for row in r[n]["rows"] if row["kind"] == k and row["group"] == g and np.isfinite(row["undone"])]
            cells.append(f"{100 * float(np.median(v)):.0f} %" if v else "—")
        L.append(f"| {n} | {f(r[n].get('calibrated'), 2)} | " + " | ".join(cells) + " |")
    L.append("")
    return L


def breath_section(r: dict) -> list[str]:
    L = ["## 3. Respiri", "",
         "Corpus sintetico etichettato. Ogni processore è tarato per abbassare i respiri quanto ZYGOTE Breath 12 dB "
         "con 40 ms di lookahead; poi si misura quanto tocca il resto, sempre rispetto alle vocali (dB; **vicino a 0 è "
         "meglio**).", ""]
    names = [n for n in r if not r[n].get("error")]
    cats = ["breath", "aspiration", "sibilant", "stop_burst", "vowel_end", "pause", "vowel"]
    titles = {"breath": "respiri", "aspiration": "aspirazioni", "sibilant": "sibilanti", "stop_burst": "esplosive",
              "vowel_end": "fine frase", "pause": "pause", "vowel": "vocali (assoluto)"}
    corpora = list(next(iter(r[n]["rows"] for n in names)).keys()) if names else []
    for c in corpora:
        L += [f"### {c}", "", "| Processore | tarato | " + " | ".join(titles[k] for k in cats) + " | latenza |", "|---|---|" + "---|" * (len(cats) + 1)]
        for n in names:
            row = r[n]["rows"].get(c)
            if row:
                L.append(f"| {n} | {'sì' if row.get('reached') else '**no**'} | " + " | ".join(f(row.get(k), 2, True) for k in cats)
                         + f" | {row.get('latency', 0)} |")
        L.append("")
    return L


def room_section(r: dict) -> list[str]:
    L = ["## 4. Stanza (riverbero)", "",
         "Voce sintetica, cardioide, 8 → 80 → 8 → 40 cm in una stanza simulata. **Coda** = livello della coda di frase "
         "(30–150 ms dopo la fine) rispetto alle vocali, uscita meno ingresso (dB, **più negativo = più riverbero tolto**). "
         "**CD** = distanza cepstrale dal suono diretto, uscita meno ingresso (dB, **negativo = più vicino al suono "
         "diretto**, positivo = colorazione o artefatti).", ""]
    names = [n for n in r if not r[n].get("error")]
    L += ["| Processore | impostazione | " + " | ".join(f"coda {d}" for d in ("8 cm", "80 cm", "8 cm", "40 cm")) + " | "
          + " | ".join(f"CD {d}" for d in ("8 cm", "80 cm", "8 cm", "40 cm")) + " | latenza | CPU |", "|---|---|" + "---|" * 10]
    for n in names:
        for key, row in r[n]["rows"].items():
            seg = row["segments"]
            L.append(f"| {n} | {key.split('|')[-1].strip()} | " + " | ".join(f(s['tail_out'] - s['tail_in'], 1, True) for s in seg) + " | "
                     + " | ".join(f(s['cd_out'] - s['cd_in'], 2, True) for s in seg) + f" | {row['latency']} | {100 * row['load']:.1f} % |")
    L.append("")
    return L


def delivery_section(r: dict) -> list[str]:
    L = ["## 5. Consegna (loudness e true peak)", "",
         "Coppia stereo (la voce su entrambi i canali, come la legge una piattaforma), integrata dopo i primi 20 s. "
         "ZYGOTE: modo Broadcast, target e TRUE PEAK −1 dBTP. Pro-L 2: True Peak Limiting, uscita −1 dBTP, guadagno "
         "tarato per arrivare al target (un limiter non ha un target: la taratura fa il lavoro di un operatore).", "",
         "| Processore | materiale | target | integrata | errore | true peak | PLR | latenza |", "|---|---|---|---|---|---|---|---|"]
    for n, v in r.items():
        if v.get("error"):
            continue
        for key, row in v["rows"].items():
            mat, target = key.split("|")
            t = float(target)
            L.append(f"| {n} | {mat.strip()} | {t:g} | {f(row['integrated'], 2)} | {f(row['integrated'] - t, 2, True)} | "
                     f"{f(row['true_peak'], 2)} | {f(row['plr'], 1)} | {row['latency']} |")
    L.append("")
    return L


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    src = Path(args[0]) if args else ROOT / "Analysis" / "Reports" / "generated" / "m13" / "results.json"
    dst = Path(args[1]) if len(args) > 1 else ROOT / "Analysis" / "Reports" / "private" / "M13_REPORT.md"
    title = sys.argv[sys.argv.index("--title") + 1] if "--title" in sys.argv else "ZYGOTE COMP"
    r = json.loads(src.read_text(encoding="utf-8"))
    L = [f"# M13 — {title} contro i plug-in commerciali installati", "",
         f"Generato da `Analysis/Python/m13_report.py` il {dt.datetime.now():%Y-%m-%d %H:%M} da `{src.name}`. **Documento privato**: "
         "nomina prodotti commerciali e resta fuori dal repository pubblico.", "",
         "**Metodo.** Host VST3 senza interfaccia (`Tools/BenchHost`), stessi file per tutti, latenza dichiarata e residua "
         "tolte, impostazioni rilette a fine render (un plug-in che riscrive da solo le sue impostazioni viene segnalato: "
         "smart:comp 3 lo fa dopo circa 6 s, quindi riceve 10 s di pre-roll e le impostazioni di nuovo). Taratura a parità "
         "di lavoro, poi effetti collaterali. Corpus sintetici etichettati per compressione, respiri e stanza (verità nota, "
         "ma voci modellate); voci vere per la distanza.", "",
         "**Limiti.** Nessun ascolto: sono misure, non giudizi percettivi. I plug-in Waves V16 (CLA-2A, CLA-76, RVox, "
         "Clarity Vx DeReverb, Vocal Rider) non si caricano senza interfaccia e non sono misurati. Youlean Loudness Meter "
         "è un misuratore senza parametri leggibili da un host: le sue misure sono state rifatte con l'implementazione "
         "BS.1770 del progetto. Un solo set di impostazioni per prodotto (quelle indicate); altri preset possono "
         "comportarsi diversamente. Il carico CPU è indicativo (macchina condivisa con altri processi).", ""]
    for part, fn in (("comp", comp_section), ("distance", distance_section), ("breath", breath_section),
                     ("room", room_section), ("delivery", delivery_section)):
        if part in r:
            L += fn(r[part])
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_text("\n".join(L) + "\n", encoding="utf-8")
    print(f"report: {dst}")


if __name__ == "__main__":
    main()

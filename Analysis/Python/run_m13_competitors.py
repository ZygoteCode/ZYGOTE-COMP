"""Milestone 13: ZYGOTE COMP against commercial processors installed on the development machine
(docs/MEASUREMENT_PROTOCOL.md section 8.3). The plug-ins, their licences and the real-voice corpora are
local: this script documents the method and the settings; it runs only where they are installed.

Parts (run all, or name some):
  comp      vocal compression at equal work: every processor reaches the same level evenness
            (400 ms windows of vowels) as ZYGOTE COMP at 6 dB of vowel gain reduction; then the side
            effects are compared (labelled synthetic corpora of M3)
  distance  real voices (M12 cases): equal correction of a level drop, then how much of a real change
            of vocal effort each processor also undoes
  breath    equal breath attenuation, then the collateral changes (labelled corpora of M11)
  room      late reverberation (modelled room on synthetic and real voices), each tool at its default
            and strongest setting; tail level and distance to the dry direct sound
  delivery  loudness target and true-peak ceiling against a mastering limiter

Usage: .venv\\Scripts\\python.exe Analysis\\Python\\run_m13_competitors.py [parts...] [--quick]
Environment: ZYGOTE_BENCH_HOST (host binary), M13_ZYGOTE (the ZYGOTE COMP.vst3 under test, default: the build),
M13_WAVES_CACHE (class cache of the Waves shell), M13_WORKERS.
"""
from __future__ import annotations

import datetime as dt
import json
import os
import sys
import traceback
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from zc import acoustics, loudness, syllable_metrics as sm, vocal_metrics, voice  # noqa: E402
from zc.bench import FS, Processor, calibrate  # noqa: E402
from zc.render import ROOT, render  # noqa: E402

OUT = Path(os.environ.get("M13_OUT", ROOT / "Analysis" / "Reports" / "generated" / "m13"))
REPORT = ROOT / "Analysis" / "Reports" / "private" / "M13_REPORT.md"
QUICK = "--quick" in sys.argv
V = "C:/Program Files/Common Files/VST3/"
ZYGOTE = os.environ.get("M13_ZYGOTE", str(ROOT / "build" / "release" / "Source" / "ZygoteComp_artefacts" / "Release" / "VST3" / "ZYGOTE COMP.vst3"))
WAVES = V + "WaveShell1-VST3 16.7_x64.vst3"
WAVES_CACHE = os.environ.get("M13_WAVES_CACHE", "")
TIMES = {"attack_ms": 8, "release_ms": 120, "ratio": 4, "knee_db": 6}  # shared where a processor has the control



def selected(names) -> list[str]:
    """M13_ONLY=ZYGOTE: run only the processors whose name contains one of the comma-separated words
    (the stored results of the others are kept)."""
    only = [w.strip() for w in os.environ.get("M13_ONLY", "").split(",") if w.strip()]
    return [n for n in names if not only or any(w in n for w in only)]


def compressors() -> dict[str, Processor]:
    """Every processor at ratio 4:1, attack 8 ms, release 120 ms, knee 6 dB where it has those controls
    (fixed-character units keep their own), make-up off; the drive sets how hard it works."""
    p = {
        "ZYGOTE COMP (Studio)": Processor("ZYGOTE COMP (Studio)", ZYGOTE, fixed={"Mode": "Studio", "Ratio": "4", "Knee": "6", "Attack": "8", "Release": "120", "Lift": "0"},
                                          drive=("Threshold", -10.0, -55.0)),
        "Pro-C 2 (Vocal)": Processor("Pro-C 2 (Vocal)", V + "FabFilter/FabFilter Pro-C 2.vst3", fixed={"Style": "Vocal", "Ratio": "4", "Knee": "6", "Attack": "8", "Release": "120", "Auto Gain": "Off"},
                                     drive=("Threshold", -10.0, -55.0)),
        "Pro-C 3 (Vocal)": Processor("Pro-C 3 (Vocal)", V + "FabFilter/FabFilter Pro-C 3.vst3", fixed={"Style": "Vocal", "Ratio": "4", "Knee": "6", "Attack": "8", "Release": "120", "Auto Gain": "Off"},
                                     drive=("Threshold", -10.0, -55.0)),
        "UA Teletronix LA-2A": Processor("UA Teletronix LA-2A", V + "uaudio_teletronix_la-2a_tc.vst3", fixed={"Comp/Limit": "Comp"}, drive=("Peak Reduct", 0.0, 100.0),
                                         note="ottico: attacco e rilascio propri"),
        "UA 1176": Processor("UA 1176", V + "uaudio_ua_1176.vst3", fixed={"Ratio": "4:1"}, drive=("Input", -40.0, 0.0), note="attacco e rilascio di default (4 e 5)"),
        "smart:comp 3": Processor("smart:comp 3", V + "Sonible/smartcomp3.vst3", fixed={"Ratio": "4", "Attack Time": "8", "Release Time": "120", "Input Riding Intensity": "0",
                                                                                        "Auto Gain On/Off": "Off", "Spectral Compression On/Off": "Off", "Learning On/Off": "Off"},
                                  drive=("Threshold", -10.0, -55.0), preroll=10.0,
                                  note="senza riding e senza compressione spettrale; 10 s di pre-roll: il plug-in riscrive da solo le proprie impostazioni dopo circa 6 s, poi le reimpostiamo"),
        "Nectar 4 Compressor": Processor("Nectar 4 Compressor", V + "iZotope/Nectar 4 Compressor.vst3", fixed={"COMP: Ratio": "4", "COMP: Attack": "8", "COMP: Release": "120", "COMP: Auto Gain": "Off"},
                                         drive=("COMP: Threshold", -10.0, -40.0)),
    }
    if WAVES_CACHE:
        p["Waves CLA-2A"] = Processor("Waves CLA-2A", WAVES, "CLA-2A Stereo", cache=WAVES_CACHE, drive=("Compress", 0.0, 10.0), note="ottico: tempi propri")
        p["Waves CLA-76"] = Processor("Waves CLA-76", WAVES, "CLA-76 Stereo", fixed={"Ratio": "4"}, cache=WAVES_CACHE, drive=("Input", -40.0, 0.0), note="tempi di default")
        p["Waves RVox"] = Processor("Waves RVox", WAVES, "RVox Stereo", fixed={"Gate": "-90"}, cache=WAVES_CACHE, drive=("Comp", 0.0, -40.0), note="tempi fissi")
    return p


# ------------------------------------------------------------------------------------------------- helpers
def frames_db(sig: np.ndarray, hop: int, nf: int) -> np.ndarray:
    return 10 * np.log10(vocal_metrics.per_frame(sig ** 2, hop, nf) + 1e-20)


def gr_samples(x: np.ndarray, y: np.ndarray, nf: int) -> np.ndarray:
    """Broadband gain reduction (dB, positive = attenuation) per 10 ms frame, repeated per sample."""
    hop = int(vocal_metrics.FRAME_S * FS)
    g = frames_db(x, hop, nf) - frames_db(y, hop, nf)
    out = np.repeat(g, hop)
    return np.concatenate([out, np.full(max(0, x.size - out.size), out[-1] if out.size else 0.0)])[: x.size]


def static_gain(p: Processor, extra: dict) -> float:
    """Gain at -50 dBFS, below any threshold (make-up and colouration), from a 1 kHz tone."""
    t = np.arange(int(1.5 * FS)) / FS
    x = 10 ** (-50 / 20) * np.sqrt(2) * np.sin(2 * np.pi * 1000 * t)
    y, _ = p.render(x, extra)
    a = slice(int(0.7 * FS), int(1.4 * FS))
    return float(10 * np.log10(np.mean(y[a] ** 2) / np.mean(x[a] ** 2)))


def thd_n(p: Processor, extra: dict, level_db: float = -18.0) -> float:
    """THD+N (dB) of a 1 kHz tone at level_db through the processor: everything that is not the tone.
    6 s of tone, measured over the last 2 s: a leveler or an optical cell still settling 1-2 s after the
    start would otherwise count its gain movement as distortion (a first version measured 1.2-1.9 s and
    read the same build at -141 or -105 dB depending on when the settings reached the plug-in)."""
    t = np.arange(int(6.0 * FS)) / FS
    x = 10 ** (level_db / 20) * np.sqrt(2) * np.sin(2 * np.pi * 1000 * t)
    y, _ = p.render(x, extra)
    seg = y[int(3.9 * FS):int(5.9 * FS)]
    tt = t[int(3.9 * FS):int(5.9 * FS)]
    basis = np.column_stack([np.sin(2 * np.pi * 1000 * tt), np.cos(2 * np.pi * 1000 * tt), np.ones_like(tt)])
    coef, *_ = np.linalg.lstsq(basis, seg, rcond=None)
    fundamental = basis[:, :2] @ coef[:2]
    return float(10 * np.log10(np.mean((seg - basis @ coef) ** 2) / np.mean(fundamental ** 2) + 1e-30))


def label_mask(c, n: int) -> np.ndarray:
    lab = np.array(["other"] * n, dtype=object)
    for s in c.segments:
        lab[s.start:min(s.end, n)] = s.label
    return lab


def level(sig: np.ndarray, mask: np.ndarray) -> float:
    return float(10 * np.log10(np.mean(sig[mask] ** 2) + 1e-20))


# ------------------------------------------------------------------------------------------------- comp
COMP_CORPORA = [("parlato, voce maschile", "MALE", "speech", 1), ("parlato, voce femminile", "FEMALE", "speech", 2),
                ("canto, voce femminile", "FEMALE", "singing", 3), ("canto, voce maschile", "MALE", "singing", 4)]


def comp_corpus(i: int):
    title, prof, style, seed = COMP_CORPORA[i]
    return title, voice.synthesize(getattr(voice, prof), style, 12.0 if QUICK else 30.0, seed, FS)


def comp_metrics(c, y: np.ndarray) -> dict:
    x = c.audio
    hop = int(vocal_metrics.FRAME_S * FS)
    labels, _ = voice.frame_labels(c, vocal_metrics.FRAME_S)
    m = vocal_metrics.evaluate(c, gr_samples(x, y, labels.size), y)
    s = sm.syllable_stats(c, x, y)
    m.update({k: s[k] for k in ("syl_spread_in_db", "syl_spread_out_db", "syl_intra_gain_std_db")})
    return m


def comp_job(name: str) -> dict:
    """One processor over every corpus; the targets come from ZYGOTE COMP, computed first."""
    try:
        p = compressors()[name]
        targets = json.loads((OUT / "comp_targets.json").read_text())
        rows = {}
        for i in range(len(COMP_CORPORA)):
            title, c = comp_corpus(i)
            target = targets[title]
            metric = lambda y: comp_metrics(c, y)["level_std_out_db"]  # noqa: E731
            value, y, meta, got, reached = calibrate(p, c.audio, metric, target, decreasing=True)
            m = comp_metrics(c, y)
            m.update(drive=value, reached=reached, latency=meta["latency_samples"], load=meta["realtime_load"], lag=meta["residual_lag"])
            g0 = static_gain(p, {p.drive[0]: f"{value:.3f}"})
            labels, _ = voice.frame_labels(c, vocal_metrics.FRAME_S)
            grf = vocal_metrics.per_frame(gr_samples(c.audio, y, labels.size), int(vocal_metrics.FRAME_S * FS), labels.size)
            m["vowel_gr_db"] = float(np.mean(grf[np.isin(labels, vocal_metrics.VOWEL)]) + g0)
            m["static_gain_db"] = g0
            if i == 0:
                m["thd_n_db"] = thd_n(p, {p.drive[0]: f"{value:.3f}"})
            rows[title] = m
            print(f"  [comp] {name:24s} {title:26s} drive {value:8.2f} spread {got:5.2f} (target {target:5.2f}) {'ok' if reached else 'NOT REACHED'}", flush=True)
        return {"name": name, "rows": rows, "settings": p.fixed, "drive": p.drive[0], "note": p.note}
    except Exception as e:  # a plug-in that fails is reported, not fatal
        return {"name": name, "error": f"{e}\n{traceback.format_exc()[-600:]}"}


def part_comp(pool) -> dict:
    """Targets: ZYGOTE COMP (Studio) at 6 dB of vowel gain reduction (the M3 rule)."""
    z = compressors()["ZYGOTE COMP (Studio)"]
    targets = {}
    for i in range(len(COMP_CORPORA)):
        title, c = comp_corpus(i)
        labels, _ = voice.frame_labels(c, vocal_metrics.FRAME_S)
        hop = int(vocal_metrics.FRAME_S * FS)
        vow = np.isin(labels, vocal_metrics.VOWEL)
        gr = lambda y: float(np.mean(vocal_metrics.per_frame(gr_samples(c.audio, y, labels.size), hop, labels.size)[vow]))  # noqa: E731
        value, y, _, got, _ = calibrate(z, c.audio, gr, 6.0, decreasing=False)
        targets[title] = comp_metrics(c, y)["level_std_out_db"]
        print(f"  [comp] target {title}: threshold {value:.2f} dB -> vowel GR {got:.2f} dB, level spread {targets[title]:.2f} dB", flush=True)
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "comp_targets.json").write_text(json.dumps(targets))
    return {r["name"]: r for r in pool.map(comp_job, selected(compressors()))}


# ------------------------------------------------------------------------------------------------- distance
def distance_cases() -> list[dict]:
    """Real-voice cases of M12 (VocalSet singers, PTDB-TUG speakers): a level drop and a real or
    simulated effort drop, each after a close reference."""
    import run_m12_real_voices as m12
    root = m12.data_root()
    singers = sorted(p.name for p in (root / "VocalSet" / "extracted" / "FULL").iterdir() if p.is_dir())[:: 4 if QUICK else 2]
    speakers = [f"{g}{k:02d}" for g in "FM" for k in range(1, 11)][:: 4 if QUICK else 2]
    keep = {("LT", "level"), ("LT", "effort"), ("SC", "level"), ("SC", "effort"), ("EX", "level"), ("SP", "level"), ("SPE5", "effort")}
    cases = []
    for i, s in enumerate(singers):
        cases += [c for c in m12.vocalset(i, s) if (c["group"], c["kind"]) in keep]
    for i, s in enumerate(speakers):
        cases += [c for c in m12.speech(i, s) if (c["group"], c["kind"]) in keep]
    return cases


def nuclei_of(x: np.ndarray, mode: str) -> np.ndarray:
    """Vowel-nucleus mask of the input (ZYGOTE's own detector on the unprocessed signal), per sample."""
    r = render("avda", x[None, :], float(FS), {"defaults": mode}, telemetry_every=48)
    return np.repeat(r.column("nucleus") > 0.5, 48)[: x.size]


def undone(x: np.ndarray, y: np.ndarray, change: int, nuc: np.ndarray) -> float:
    t = np.arange(x.size)
    before, after = nuc & (t > 4 * FS) & (t < change), nuc & (t > change + 2 * FS)
    d_in = level(x, before) - level(x, after)
    return float(1.0 - (level(y, before) - level(y, after)) / d_in)


def distance_processors() -> dict[str, Processor]:
    p = {k: v for k, v in compressors().items() if not k.startswith("ZYGOTE")}
    p["ZYGOTE COMP (Distance)"] = Processor("ZYGOTE COMP (Distance)", ZYGOTE, fixed={"Ratio": "1", "Lift": "0", "Effort Guard": "75"}, drive=("Distance", 0.0, 100.0),
                                            note="leveler a 1:1, solo la compensazione della distanza")
    p["Nectar 4 Auto-Level"] = Processor("Nectar 4 Auto-Level", V + "iZotope/Nectar 4 Auto-Level.vst3", fixed={"ALM: Target Level": "-20", "ALM: Range": "12"},
                                         drive=("ALM: Strength", 0.0, 100.0), note="obiettivo −20 dB, escursione 12 dB")
    p["smart:comp 3 (riding)"] = Processor("smart:comp 3 (riding)", V + "Sonible/smartcomp3.vst3", fixed={"Ratio": "1", "Auto Gain On/Off": "Off", "Learning On/Off": "Off",
                                                                                                          "Spectral Compression On/Off": "Off"},
                                           drive=("Input Riding Intensity", 0.0, 100.0), preroll=10.0, note="solo input riding, rapporto 1:1; 10 s di pre-roll")
    if WAVES_CACHE:
        p["Waves Vocal Rider"] = Processor("Waves Vocal Rider", WAVES, "Vocal Rider Stereo", cache=WAVES_CACHE, drive=("Range", 0.0, 12.0), note="obiettivo di default")
    return p


def distance_job(name: str) -> dict:
    try:
        p = distance_processors()[name]
        cases = distance_cases()
        nuclei = {c["name"]: nuclei_of(c["x"], c["mode"]) for c in cases}
        target = json.loads((OUT / "distance_target.json").read_text())["target"]
        calib = [c for c in cases if c["group"] == "LT" and c["kind"] == "level"][:3]
        x_cal = np.concatenate([c["x"] for c in calib])
        offsets = np.cumsum([0] + [c["x"].size for c in calib])

        def metric(y):
            return float(np.median([undone(c["x"], y[o:o + c["x"].size], c["change"], nuclei[c["name"]]) for c, o in zip(calib, offsets)]))

        mode_extra = {"Mode": "Singing"} if name.startswith("ZYGOTE") else {}
        value, _, _, got, reached = calibrate(p, x_cal, metric, target, extra=mode_extra, decreasing=False, iterations=8)
        rows = []
        for c in cases:
            extra = {p.drive[0]: f"{value:.3f}"}
            if name.startswith("ZYGOTE"):
                extra["Mode"] = c["mode"]
            y, meta = p.render(c["x"], extra)
            rows.append({"case": c["name"], "group": c["group"], "kind": c["kind"], "undone": undone(c["x"], y, c["change"], nuclei[c["name"]]), "load": meta["realtime_load"]})
        print(f"  [distance] {name:26s} drive {value:7.2f} calibration {got:.2f} (target {target:.2f}) {'ok' if reached else 'NOT REACHED'}", flush=True)
        return {"name": name, "drive": value, "calibrated": got, "rows": rows, "note": p.note}
    except Exception as e:
        return {"name": name, "error": f"{e}\n{traceback.format_exc()[-600:]}"}


def part_distance(pool) -> dict:
    """Target: ZYGOTE COMP's own correction of the level drop (Distance 100 %) on the calibration cases."""
    cases = [c for c in distance_cases() if c["group"] == "LT" and c["kind"] == "level"][:3]
    z = distance_processors()["ZYGOTE COMP (Distance)"]
    vals = []
    for c in cases:
        y, _ = z.render(c["x"], {"Distance": "100", "Mode": c["mode"]})
        vals.append(undone(c["x"], y, c["change"], nuclei_of(c["x"], c["mode"])))
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "distance_target.json").write_text(json.dumps({"target": float(np.median(vals))}))
    print(f"  [distance] target: {np.median(vals):.2f} of the level drop undone", flush=True)
    return {r["name"]: r for r in pool.map(distance_job, selected(distance_processors()))}


# ------------------------------------------------------------------------------------------------- breath
NEUTRAL = {"Mode": "Transparent", "Ratio": "1", "Knee": "0", "Peak Ceiling": "30", "De-Ess": "0", "Plosive Cut": "0",
           "Sibilance Protection": "0", "Plosive Protection": "0", "Articulation": "0", "Phrase Memory": "0", "Lift": "0"}


def breath_processors() -> dict[str, Processor]:
    return {
        "ZYGOTE COMP (Breath, 40 ms)": Processor("ZYGOTE COMP (Breath, 40 ms)", ZYGOTE, fixed=dict(NEUTRAL, Lookahead="40 ms"), drive=("Breath", 0.0, 20.0)),
        "ZYGOTE COMP (Breath, 0 ms)": Processor("ZYGOTE COMP (Breath, 0 ms)", ZYGOTE, fixed=dict(NEUTRAL), drive=("Breath", 0.0, 20.0)),
        "Nectar 4 Breath Control": Processor("Nectar 4 Breath Control", V + "iZotope/Nectar 4 Breath Control.vst3", fixed={"BREATH: Algorithm": "Gain"}, drive=("BREATH: Gain", 0.0, -40.0)),
        "ERA6 DeBreath": Processor("ERA6 DeBreath", V + "Accusonus/ERA6_DeBreath.vst3", drive=("Processing", 0.0, 100.0)),
    }


def breath_corpora():
    return {"voce maschile, parlato": voice.synthesize(voice.MALE, "speech", 30.0 if QUICK else 60.0, seed=5, noise_floor_db=-66.0),
            "voce femminile, parlato": voice.synthesize(voice.FEMALE, "speech", 30.0 if QUICK else 60.0, seed=6, noise_floor_db=-66.0),
            "voce maschile, canto": voice.synthesize(voice.MALE, "singing", 30.0 if QUICK else 60.0, seed=7, noise_floor_db=-66.0)}


def breath_metrics(c, y) -> dict:
    x = c.audio
    lab = label_mask(c, x.size)
    vow = lab == "vowel"
    m = {L: float((level(y, lab == L) - level(y, vow)) - (level(x, lab == L) - level(x, vow)))
         for L in ("breath", "aspiration", "sibilant", "stop_burst", "vowel_end", "pause") if (lab == L).sum() > 100}
    m["vowel"] = float(level(y, vow) - level(x, vow))
    return m


def breath_job(name: str) -> dict:
    try:
        p = breath_processors()[name]
        target = json.loads((OUT / "breath_target.json").read_text())
        rows = {}
        for title, c in breath_corpora().items():
            value, y, meta, got, reached = calibrate(p, c.audio, lambda y: -breath_metrics(c, y)["breath"], target[title], decreasing=False)
            m = breath_metrics(c, y)
            m.update(drive=value, reached=reached, latency=meta["latency_samples"], load=meta["realtime_load"])
            rows[title] = m
            print(f"  [breath] {name:28s} {title:24s} drive {value:7.2f} breaths {m['breath']:6.2f} dB {'ok' if reached else 'NOT REACHED'}", flush=True)
        return {"name": name, "rows": rows}
    except Exception as e:
        return {"name": name, "error": f"{e}\n{traceback.format_exc()[-600:]}"}


def part_breath(pool) -> dict:
    """Target: ZYGOTE COMP's breath attenuation at Breath 12 dB with 40 ms of lookahead."""
    z = breath_processors()["ZYGOTE COMP (Breath, 40 ms)"]
    target = {}
    for title, c in breath_corpora().items():
        y, _ = z.render(c.audio, {"Breath": "12"})
        target[title] = -breath_metrics(c, y)["breath"]
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "breath_target.json").write_text(json.dumps(target))
    print(f"  [breath] targets: {target}", flush=True)
    return {r["name"]: r for r in pool.map(breath_job, selected(breath_processors()))}


# ------------------------------------------------------------------------------------------------- room
def room_processors() -> dict[str, tuple[Processor, dict, dict]]:
    """name -> (processor, default settings, strongest settings)."""
    p = {
        "ZYGOTE COMP (Room)": (Processor("ZYGOTE COMP (Room)", ZYGOTE, fixed=dict(NEUTRAL, Lookahead="20 ms")), {"Room Reduction": "50"}, {"Room Reduction": "100"}),
        "DeRoom Pro 2": (Processor("DeRoom Pro 2", V + "Accentize/Accentize-DeRoomPro2.vst3"), {}, {"Reduction": "40", "Sensitivity": "100"}),
        "dxRevive Pro": (Processor("dxRevive Pro", V + "Accentize/Accentize-dxRevivePro.vst3"), {}, {"Mix": "100"}),
        "ERA6 Reverb Remover": (Processor("ERA6 Reverb Remover", V + "Accusonus/ERA6_ReverbRemover.vst3"), {}, {"Processing": "100"}),
    }
    if WAVES_CACHE:
        p["Waves Clarity Vx DeReverb"] = (Processor("Waves Clarity Vx DeReverb", WAVES, "Clarity Vx DeReverb Stereo", cache=WAVES_CACHE), {}, {})
    return p


def room_material():
    """(name, reverberant input, dry direct sound at the same distance, labels source, schedule)."""
    out = []
    seg = 15.0
    sched = [(i * seg, d) for i, d in enumerate([0.08, 0.8, 0.08, 0.4])]
    dry = voice.synthesize(voice.MALE, "speech", seg * 4, seed=211, noise_floor_db=-150.0)
    x = acoustics.at_distance(dry.audio, FS, sched, cardioid=True) + np.random.default_rng(5).normal(0, 10 ** (-66 / 20), dry.audio.size)
    direct = acoustics.at_distance(dry.audio, FS, sched, cardioid=True, rc=1e9)
    out.append(("voce sintetica, 8 → 80 → 8 → 40 cm, cardioide", x, direct, dry, sched))
    return out


def cepstral_distance(ref: np.ndarray, y: np.ndarray, order: int = 24) -> float:
    """Mean cepstral distance (dB) on 25 ms frames where the reference is active (REVERB challenge style)."""
    n, hop = int(0.025 * FS), int(0.010 * FS)
    w = np.hanning(n)
    d = []
    e = 10 * np.log10(np.convolve(ref ** 2, np.ones(n) / n, "same") + 1e-20)
    thr = np.percentile(e, 95) - 35
    for s in range(0, min(ref.size, y.size) - n, hop):
        if e[s + n // 2] < thr:
            continue
        a, b = ref[s:s + n] * w, y[s:s + n] * w
        ca = np.fft.irfft(np.log(np.abs(np.fft.rfft(a)) + 1e-9))[1:order + 1]
        cb = np.fft.irfft(np.log(np.abs(np.fft.rfft(b)) + 1e-9))[1:order + 1]
        d.append(10 / np.log(10) * np.sqrt(2 * np.sum((ca - cb) ** 2)))
    return float(np.mean(d))


def room_job(name: str) -> dict:
    try:
        p, default, strongest = room_processors()[name]
        rows = {}
        for title, x, direct, dry, sched in room_material():
            n = x.size
            lab = label_mask(dry, n)
            tail = np.zeros(n, bool)
            for ph in dry.phrases:
                tail[min(n, ph.end + int(0.03 * FS)):min(n, ph.end + int(0.15 * FS))] = True
            tail &= (lab == "pause") | (lab == "other")
            vow = lab == "vowel"
            for setting, extra in (("default", default), ("max", strongest)):
                y, meta = p.render(x, extra)
                y = y * 10 ** ((level(x, vow) - level(y, vow)) / 20)  # same vowel level: the metrics compare shapes, not gain
                segs = []
                for t0, d in sched:
                    m = np.zeros(n, bool)
                    m[int((t0 + 3) * FS):int((t0 + 15) * FS)] = True
                    segs.append({"distance": d, "tail_in": level(x, m & tail) - level(x, m & vow), "tail_out": level(y, m & tail) - level(y, m & vow),
                                 "cd_in": cepstral_distance(direct[m], x[m]), "cd_out": cepstral_distance(direct[m], y[m])})
                rows[f"{title} | {setting}"] = {"segments": segs, "latency": meta["latency_samples"], "load": meta["realtime_load"], "settings": extra}
                print(f"  [room] {name:26s} {setting:7s} done", flush=True)
        return {"name": name, "rows": rows}
    except Exception as e:
        return {"name": name, "error": f"{e}\n{traceback.format_exc()[-600:]}"}


def part_room(pool) -> dict:
    return {r["name"]: r for r in pool.map(room_job, selected(room_processors()))}


# ------------------------------------------------------------------------------------------------- delivery
def delivery_corpora():
    return {"voce maschile, parlato": voice.synthesize(voice.MALE, "speech", 45.0 if QUICK else 90.0, seed=8, noise_floor_db=-66.0).audio * 10 ** (-6 / 20),
            "voce femminile, parlato": voice.synthesize(voice.FEMALE, "speech", 45.0 if QUICK else 90.0, seed=9, noise_floor_db=-66.0).audio * 10 ** (-6 / 20),
            "voce maschile, canto": voice.synthesize(voice.MALE, "singing", 45.0 if QUICK else 90.0, seed=10, noise_floor_db=-66.0).audio * 10 ** (-6 / 20)}


def delivery_job(name: str) -> dict:
    try:
        rows = {}
        for title, x in delivery_corpora().items():
            for target, idx in ((-16.0, "-16 LUFS"), (-14.0, "-14 LUFS")):
                if name == "ZYGOTE COMP (Delivery)":
                    p = Processor(name, ZYGOTE, fixed={"Mode": "Broadcast", "Syllable": "0", "Distance": "0", "Proximity Restore": "0", "Loudness Target": idx,
                                                       "True Peak": "On", "True Peak Ceiling": "-1"})
                    y, meta = p.render(x, stereo=True)
                    drive = None
                else:
                    p = Processor(name, V + "FabFilter/FabFilter Pro-L 2.vst3", fixed={"True Peak Limiting": "On", "Output Level": "-1"}, drive=("Gain", 0.0, 30.0))
                    metric = lambda y: loudness.integrated_lufs(y[:, int(20 * FS):], FS)  # noqa: E731
                    drive, y, meta, got, _ = calibrate(p, x, metric, target, decreasing=False, iterations=10, stereo=True)
                # The programme is the stereo pair (the voice on both channels): BS.1770 sums the channels.
                tail = y[:, int(20 * FS):]
                rows[f"{title} | {target:g}"] = {"integrated": loudness.integrated_lufs(tail, FS), "true_peak": loudness.true_peak_dbtp(tail),
                                                 "plr": loudness.true_peak_dbtp(tail) - loudness.integrated_lufs(tail, FS),
                                                 "latency": meta["latency_samples"], "load": meta["realtime_load"], "drive": drive}
                print(f"  [delivery] {name:24s} {title:24s} {target:g}: {rows[f'{title} | {target:g}']['integrated']:.2f} LUFS", flush=True)
        return {"name": name, "rows": rows}
    except Exception as e:
        return {"name": name, "error": f"{e}\n{traceback.format_exc()[-600:]}"}


def part_delivery(pool) -> dict:
    return {r["name"]: r for r in pool.map(delivery_job, selected(["ZYGOTE COMP (Delivery)", "Pro-L 2"]))}


# ------------------------------------------------------------------------------------------------- main
PARTS = {"comp": part_comp, "distance": part_distance, "breath": part_breath, "room": part_room, "delivery": part_delivery}


def main():
    wanted = [a for a in sys.argv[1:] if a in PARTS] or list(PARTS)
    OUT.mkdir(parents=True, exist_ok=True)
    results = json.loads((OUT / "results.json").read_text()) if (OUT / "results.json").exists() else {}
    with ProcessPoolExecutor(int(os.environ.get("M13_WORKERS", "4"))) as pool:
        for part in wanted:
            started = dt.datetime.now()
            print(f"== {part}", flush=True)
            results[part] = dict(results.get(part, {}), **PARTS[part](pool))
            results[part + "_time"] = started.isoformat(timespec="seconds")
            (OUT / "results.json").write_text(json.dumps(results, indent=1, default=float), encoding="utf-8")
    print(f"results: {OUT / 'results.json'}")


if __name__ == "__main__":
    sys.stdout.reconfigure(line_buffering=True)
    main()

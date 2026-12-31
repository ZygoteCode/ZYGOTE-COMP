"""Milestone 14 evidence: smart loudness, READ TAKE and the assistant on real voices (docs/MEASUREMENT_PROTOCOL.md section 8.3).

Twelve takes: whole unaccompanied songs, an amateur, trained singers' songs, read speech. Every take is rendered with the
production engine and measured on the output:

  phrases     how far the loudness of the phrases is spread (dB, standard deviation weighted by their length); a phrase is
              voice between pauses of at least 150 ms; loudness = the ear's formula of the engine, re-implemented here
  windows     the same for windows of 400 ms with at least half of voice: what goes on inside the phrases counts too
  first       how far the first phrase is from the median of all
  LUFS        integrated loudness (BS.1770) against the target
  moves       dB per minute travelled by the delivery gain, in vowels and in the rest of the voice
  background  how much closer it came to the voice (dB), 0.2 s after the phrases on

LOUDNESS 0 % without a take is the engine of 0.4.1, bit for bit. The measure uses the same loudness formula as the law it
judges: part of the advantage is built in. No listening test.

The assistant is examined on sixteen other voices, none of them used to make it: it hears 15 s and proposes, and the
proposals are measured on the next 20 s (zygote_assistant_exam).

Material: local copies of the unaccompanied songs of Dai, Mauch and Dixon (2015), vocadito (CC BY 4.0), VocalSet (CC BY 4.0),
PTDB-TUG (ODbL 1.0) and AVID (CC BY 4.0), read from --data and --avid. Only the numbers are kept.

Usage:  .venv\\Scripts\\python.exe Analysis\\Python\\run_m14_loudness.py [--seconds 45]
"""
from __future__ import annotations

import argparse
import datetime as dt
import io
import subprocess
import sys
import zipfile
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from scipy.io import wavfile
from scipy.ndimage import binary_closing, binary_opening, uniform_filter1d
from scipy.signal import freqz, lfilter, resample_poly

sys.path.insert(0, str(Path(__file__).resolve().parent))
from zc.loudness import k_weighting  # noqa: E402
from zc.render import ROOT, render, renderer_path  # noqa: E402

FS, HOP = 48000, 480
CACHE = ROOT / "Analysis" / "Signals" / "generated" / "m14"
REPORT = ROOT / "Analysis" / "Reports" / "M14_REPORT.md"
EDGES = np.array([20, 300, 630, 1080, 1720, 2700, 4400, 7700, 15500], float)
TARGET = dict(defaults="Studio", loudnessTarget=3, truePeak=1)  # -16 LUFS
FIRM = dict(defaults="Studio", threshold=-32, ratio=3, syllable=0.3, ceiling=12)
WITH_TARGET = {"LOUDNESS 0 % (= 0.4.1)": TARGET, "LOUDNESS 100 %, dal vivo": dict(TARGET, loudness=1),
               "READ TAKE, LOUDNESS 0 %": dict(TARGET, take=1), "READ TAKE, LOUDNESS 50 %": dict(TARGET, take=1, loudness=0.5),
               "READ TAKE, LOUDNESS 100 %": dict(TARGET, take=1, loudness=1)}
WITHOUT = {"Studio, 0 %": dict(defaults="Studio"), "Studio, 100 % dal vivo": dict(defaults="Studio", loudness=1),
           "Studio più deciso, 0 %": FIRM, "Studio più deciso, 100 % dal vivo": dict(FIRM, loudness=1)}


def db(p):
    return 10 * np.log10(np.maximum(p, 1e-14))


# ---------------------------------------------------------------- the takes ------------------------------------------
def wav(p) -> np.ndarray:
    fs, x = wavfile.read(p)
    x = x.astype(np.float64) / {"int16": 32768.0, "int32": 2147483648.0}.get(x.dtype.name, 1.0)
    x = x.mean(axis=1) if x.ndim > 1 else x
    g = np.gcd(fs, FS)
    return x if fs == FS else resample_poly(x, FS // g, fs // g)


def decoded(p: Path, start: float, seconds: float) -> np.ndarray:
    r = subprocess.run(["ffmpeg", "-v", "error", "-ss", str(start), "-t", str(seconds), "-i", str(p), "-f", "f32le", "-ac", "1", "-ar", str(FS), "-"],
                       capture_output=True, check=True)
    return np.frombuffer(r.stdout, dtype=np.float32).astype(np.float64)


def levelled(x: np.ndarray) -> np.ndarray:
    """Active level -23 dB, peaks below -1 dBFS: one gain for the whole take."""
    n = int(0.05 * FS)
    e = db(np.mean(x[: x.size // n * n].reshape(-1, n) ** 2, axis=1))
    level = db(np.mean(10 ** (e[e > np.percentile(e, 95) - 20] / 10)))
    return x * 10 ** (min(-23.0 - level, -1.0 - 20 * np.log10(np.abs(x).max() + 1e-12)) / 20)


def files(d: Path, pattern: str) -> list[Path]:
    return sorted(p for p in d.rglob(pattern) if not p.name.startswith("._"))


def song(data: Path, singer: int, number: int, seconds: float) -> np.ndarray:
    return decoded(data / "Dai2015" / f"singer{singer:02d}song{number:02d}.mp3", 5.0, seconds)


def excerpts(data: Path, singer: str) -> np.ndarray:
    w, parts = np.hanning(2 * int(0.02 * FS)), []
    for p in files(data / "VocalSet" / "extracted" / "FULL" / singer / "excerpts", "*.wav")[:4]:
        y = wav(p)
        y[: w.size // 2] *= w[: w.size // 2]
        y[-w.size // 2:] *= w[w.size // 2:]
        parts.append(y)
    return np.concatenate(parts)


def reading(data: Path, talker: str, sentences: int) -> np.ndarray:
    d = data / "PTDB-TUG" / "extracted" / "SPEECH DATA" / ("FEMALE" if talker[0] == "F" else "MALE") / "MIC" / talker
    return np.concatenate([wav(p) for p in files(d, "*.wav")[5: 5 + sentences]])


def efforts(avid: Path, talker: str, rng) -> np.ndarray:
    """The same person reading normally, softly and loudly in turn."""
    with zipfile.ZipFile(avid) as z:
        mine = [n for n in z.namelist() if n.split("/")[-1].startswith(talker + "_") and "/SENT/" in n and not n.startswith("__MACOSX")]
        parts = []
        for how in ("normal", "soft", "normal", "loud", "soft", "normal"):
            c = sorted(n for n in mine if n.endswith(f"_{how}.wav"))
            parts += [wav(io.BytesIO(z.read(n))) for n in rng.choice(c, size=min(4, len(c)), replace=False)]
    return np.concatenate(parts)


def cached(recipes: dict) -> dict[str, np.ndarray]:
    CACHE.mkdir(parents=True, exist_ok=True)
    out = {}
    for name, make in recipes.items():
        f = CACHE / f"{name}.wav"
        if not f.exists():
            wavfile.write(f, FS, levelled(make()).astype(np.float32))
        out[name] = wav(f)
    return out


def takes(data: Path) -> dict[str, np.ndarray]:
    recipes = {f"song{s:02d}": (lambda s=s, k=k: song(data, s, k, 90.0)) for s, k in ((1, 1), (3, 1), (5, 1), (7, 1), (11, 1), (13, 3))}
    recipes["amateur13"] = lambda: wav(files(data / "vocadito" / "extracted", "vocadito_13.wav")[0])
    recipes.update({s: (lambda s=s: excerpts(data, s)) for s in ("female2", "male1", "male9")})
    recipes.update({"speech_" + s: (lambda s=s: reading(data, s, 14)) for s in ("F06", "M07")})
    return cached(recipes)


def unheard(data: Path, avid: Path) -> dict[str, np.ndarray]:
    recipes = {"x_" + s: (lambda s=s: excerpts(data, s)) for s in ("female1", "female4", "female8", "male2", "male4", "male8")}
    recipes.update({f"x_song{s:02d}": (lambda s=s, k=k: song(data, s, k, 60.0)) for s, k in ((2, 1), (4, 3), (8, 1), (10, 1))})
    recipes.update({"x_speech_" + s: (lambda s=s: reading(data, s, 12)) for s in ("F03", "F09", "M04", "M10")})
    rng = np.random.default_rng(5)
    recipes.update({"x_effort_" + s: (lambda s=s: efforts(avid, s, rng)) for s in ("sp11", "sp30")})
    return cached(recipes)


# ---------------------------------------------------------------- the measures ---------------------------------------
(B1, A1), (B2, A2) = k_weighting(FS)


def power(x: np.ndarray) -> np.ndarray:
    """K-weighted power of every 10 ms."""
    y = lfilter(B2, A2, lfilter(B1, A1, x))
    return (y[: y.size // HOP * HOP].reshape(-1, HOP) ** 2).mean(axis=1)


def ear(x: np.ndarray) -> np.ndarray:
    """Loudness of every 10 ms as the engine defines it: -0.691 + 30 log10 of the sum of the cube roots of eight band powers."""
    n, m = 2048, x.size // HOP
    w = np.hanning(n)
    pad = np.concatenate([np.zeros(n // 2), x, np.zeros(n)])
    f = np.fft.rfftfreq(n, 1 / FS)
    k = np.abs(freqz(B1, A1, worN=f, fs=FS)[1] * freqz(B2, A2, worN=f, fs=FS)[1]) ** 2
    out = np.empty(m)
    for a in range(0, m, 1000):
        i = (np.arange(a, min(a + 1000, m)) * HOP + HOP // 2)[:, None] + np.arange(n)[None, :]
        s = np.abs(np.fft.rfft(pad[i] * w, axis=1)) ** 2 * 2 / (n * np.sum(w ** 2)) * k
        bands = np.stack([s[:, (f >= lo) & (f < hi)].sum(axis=1) for lo, hi in zip(EDGES[:-1], EDGES[1:])])
        out[a:a + i.shape[0]] = -0.691 + 30 * np.log10(np.cbrt(np.maximum(bands, 1e-18)).sum(axis=0))
    return out


def mean_loudness(l: np.ndarray) -> float:
    return float(np.log10(np.mean(10 ** (0.03 * l))) / 0.03)


def phrases(x: np.ndarray):
    """(voice, phrases, pauses) of the input, frame by frame: sound above the noise, gaps shorter than 150 ms closed."""
    level = uniform_filter1d(db((x[: x.size // HOP * HOP].reshape(-1, HOP) ** 2).mean(axis=1)), 3)
    v = level > max(np.percentile(level, 3) + 9.0, np.percentile(level, 95) - 38.0)
    v = binary_opening(binary_closing(np.pad(v, 20), np.ones(15))[20:-20], np.ones(6))
    d = np.diff(np.r_[0, v.astype(int), 0])
    ph = [(a, b) for a, b in zip(np.flatnonzero(d == 1), np.flatnonzero(d == -1))
          if b - a >= 25 and level[a:b].max() > np.percentile(level, 95) - 26]
    voice, near = np.zeros(v.size, bool), np.zeros(v.size, bool)
    for a, b in ph:
        voice[a:b] = True
        near[max(0, a - 5): b + 20] = True
    return voice, ph, ~near & ~v


def integrated(p: np.ndarray) -> float:
    c = np.r_[0, np.cumsum(p)]
    st = np.arange(0, p.size - 39, 10)
    e = (c[st + 40] - c[st]) / 40
    e = e[-0.691 + db(e) > -70]
    return float(-0.691 + db(np.mean(e[db(e) > db(np.mean(e)) - 10])))


def measure(job) -> dict:
    x, settings, begin = job
    voice, ph, pause = phrases(x)
    r = render("avda", x[None, :], FS, settings, telemetry_every=HOP)
    lag = int(r.meta["latency_samples"])
    y = np.r_[r.output[0][lag:], np.zeros(lag)]
    l, py, px = ear(y), power(y), power(x)
    n = min(l.size, voice.size)
    ph = [(a, b) for a, b in ph if b < n - 5]
    loud = np.array([mean_loudness(l[a:b][l[a:b] > l[a:b].max() - 20]) for a, b in ph])
    counted = [i for i, (a, _) in enumerate(ph) if a >= begin * 100]
    w = np.array([ph[i][1] - ph[i][0] for i in counted], float)
    spread = np.sqrt(np.average((loud[counted] - np.average(loud[counted], weights=w)) ** 2, weights=w))
    lx = ear(x)[:n]
    mask = voice[:n] & (lx > mean_loudness(lx[voice[:n]]) - 16)
    windows = [mean_loudness(l[a:a + 40][mask[a:a + 40]]) for a in range(begin * 100, n - 40, 5) if mask[a:a + 40].sum() >= 20]
    g = r.column("target_gain")[:n]
    step, vowel = np.abs(np.diff(g, prepend=g[0])), r.column("nucleus")[:n] > 0.5
    gain = db(py[:n]) - db(px[:n])
    return dict(phrases=float(spread), windows=float(np.std(windows)), first=float(abs(loud[0] - np.median(loud))), lufs=integrated(py),
                vowels=float(step[vowel].sum() / max(vowel.sum(), 1) * 6000), rest=float(step[voice[:n] & ~vowel].sum() / voice[:n].sum() * 6000),
                background=float(gain[pause[:n]].mean() - gain[voice[:n]].mean()) if pause[:n].sum() > 30 else np.nan)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", default=str(ROOT.parent / "ZYGOTE-TUNE" / "Research" / "Datasets"))
    ap.add_argument("--avid", default=str(ROOT.parent / "ZYGOTE-GATE" / "ML" / "data" / "downloads" / "avid" / "Repositoty 2,full band.zip"))
    ap.add_argument("--seconds", type=int, default=45)
    ap.add_argument("--jobs", type=int, default=5)
    a = ap.parse_args()
    voices = {k: v[: a.seconds * FS] for k, v in takes(Path(a.data)).items()}
    jobs = [(x, s, 0) for s in WITH_TARGET.values() for x in voices.values()] + [(x, s, 5) for s in WITHOUT.values() for x in voices.values()]
    with ProcessPoolExecutor(a.jobs) as pool:
        results = list(pool.map(measure, jobs))
    n = len(voices)
    col = lambda i, key: np.array([r[key] for r in results[i * n:(i + 1) * n]])  # noqa: E731
    lines = [f"# M14 — Loudness intelligente e READ TAKE su voci vere\n\nGenerato da `Analysis/Python/run_m14_loudness.py` il {dt.date.today():%d/%m/%Y}: "
             f"{n} riprese, primi {a.seconds} s ciascuna, modo Studio. Definizioni nello script.\n",
             "## Con target −16 LUFS e true peak\n",
             "| | frasi: dislivello, dB (mediana / media) | prima frase fuori posto, dB | loudness, LUFS (mediana) | errore massimo, LU | guadagno, dB/min (vocali / resto) | sfondo contro la voce, dB |",
             "|---|---|---|---|---|---|---|"]
    for i, name in enumerate(WITH_TARGET):
        p, u = col(i, "phrases"), col(i, "lufs")
        lines.append(f"| {name} | {np.median(p):.2f} / {p.mean():.2f} | {np.median(col(i, 'first')):.1f} | {np.median(u):.2f} | {np.abs(u + 16).max():.2f} "
                     f"| {np.median(col(i, 'vowels')):.0f} / {np.median(col(i, 'rest')):.0f} | {np.nanmedian(col(i, 'background')):+.1f} |")
    lines += ["\n## Senza target, dal vivo, da 5 s in poi\n", "| | finestre di 400 ms, dB | frasi, dB | riprese con frasi più vicine / più lontane di oltre 0,05 dB |", "|---|---|---|---|"]
    k = len(WITH_TARGET)
    for j, name in enumerate(WITHOUT):
        i, z = k + j, k + j // 2 * 2
        d = col(i, "phrases") - col(z, "phrases")
        lines.append(f"| {name} | {col(i, 'windows').mean():.2f} | {col(i, 'phrases').mean():.2f} | {'–' if i == z else f'{int((d < -0.05).sum())} / {int((d > 0.05).sum())}'} |")
    names = [str(CACHE / f"{name}.wav") for name in unheard(Path(a.data), Path(a.avid))]
    exam = subprocess.run([str(renderer_path().with_name("zygote_assistant_exam.exe")), "--jobs", str(a.jobs), *names], capture_output=True, text=True, check=True).stdout
    lines += ["\n## L'assistente su voci mai viste\n", "Ha sentito 15 s di ognuna; le misure sono sui 20 s seguenti. I costi sono quelli dei suoi giudici "
              "(DSP_MATHEMATICS §20.3), in dB²: più bassi sono meglio. *Same amount for all*: le stesse ricette con la quantità comune.\n", exam.strip()]
    lines.append("\n**Limiti.** Il dislivello è misurato con la stessa formula di loudness che la legge pareggia: una parte del vantaggio sta nella misura. "
                 "Riprese pulite, una voce alla volta. Nessuna prova d'ascolto.")
    text = "\n".join(lines) + "\n"
    REPORT.write_text(text, encoding="utf-8")
    sys.stdout.reconfigure(encoding="utf-8")
    print(text)


if __name__ == "__main__":
    main()

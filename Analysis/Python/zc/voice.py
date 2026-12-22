"""Deterministic, labelled synthetic vocal corpus (docs/MEASUREMENT_PROTOCOL.md, section 3).

Purpose: repeatable measurements with known ground truth. It is NOT a substitute for real
recordings (section 7). Event statistics follow published values collected in RESEARCH section 5:
breaths 16-29 dB below speech and 200-600 ms long, stop aspiration 7-13 dB below the vowel,
pops 20-100 ms, sibilant energy mostly above 4 kHz, syllable rates 4.3-9.1/s, vibrato 5-7 Hz
with 23-38 % intensity modulation. Every such value is a parameter, so its influence is explicit.
"""
from __future__ import annotations

from dataclasses import dataclass, field

import numpy as np
from scipy import signal

from .signals import Segment, db_to_amp

# Formant frequencies / bandwidths (Hz) of a few vowels for an adult male voice (classic
# Peterson & Barney-like textbook values, rounded); scaled for higher voices.
VOWELS = {
    "a": ((730, 90), (1090, 110), (2440, 160), (3400, 250)),
    "e": ((530, 70), (1840, 100), (2480, 160), (3500, 250)),
    "i": ((270, 60), (2290, 100), (3010, 170), (3700, 250)),
    "o": ((570, 80), (840, 90), (2410, 160), (3400, 250)),
    "u": ((300, 60), (870, 90), (2240, 150), (3300, 250)),
}


@dataclass
class VoiceProfile:
    name: str
    f0: float                 # mean F0 (Hz)
    formant_scale: float      # 1.0 adult male, ~1.17 adult female
    sibilant_band: tuple      # (lo, hi) Hz of the /s/ noise band
    vowel_rms_db: float = -22.0


MALE = VoiceProfile("voce_maschile", 115.0, 1.0, (3800.0, 8500.0))
FEMALE = VoiceProfile("voce_femminile", 215.0, 1.17, (5000.0, 10500.0))


@dataclass
class Corpus:
    fs: float
    audio: np.ndarray                  # (samples,)
    segments: list[Segment] = field(default_factory=list)
    phrases: list[Segment] = field(default_factory=list)


def _resonator_sos(f: float, bw: float, fs: float) -> np.ndarray:
    """Second-order resonator (two-pole, unity DC gain) as one SOS section."""
    r = np.exp(-np.pi * bw / fs)
    theta = 2.0 * np.pi * f / fs
    a1, a2 = -2.0 * r * np.cos(theta), r * r
    b0 = 1.0 + a1 + a2
    return np.array([[b0, 0.0, 0.0, 1.0, a1, a2]])


def _band_noise(rng, n: int, lo: float, hi: float, fs: float, order: int = 4) -> np.ndarray:
    sos = signal.butter(order, [lo, min(hi, 0.45 * fs)], btype="band", fs=fs, output="sos")
    y = signal.sosfilt(sos, rng.normal(size=n + 2048))[2048:]
    return y / (np.sqrt(np.mean(y ** 2)) + 1e-12)


def _envelope(n: int, fs: float, attack: float, release: float) -> np.ndarray:
    env = np.ones(n)
    na, nr = max(1, int(attack * fs)), max(1, int(release * fs))
    na, nr = min(na, n // 2), min(nr, n // 2)
    env[:na] = np.sin(0.5 * np.pi * np.arange(na) / na) ** 2
    env[n - nr:] = np.cos(0.5 * np.pi * np.arange(nr) / nr) ** 2
    return env


def _vowel(rng, profile: VoiceProfile, vowel: str, dur: float, fs: float, f0: float,
           vibrato_hz: float = 0.0, vibrato_depth: float = 0.0, am_depth: float = 0.0,
           crescendo_db: float = 0.0) -> np.ndarray:
    n = int(dur * fs)
    t = np.arange(n) / fs
    jitter = 1.0 + 0.004 * signal.lfilter([0.02], [1, -0.98], rng.normal(size=n))
    inst_f0 = f0 * jitter * (1.0 + vibrato_depth * np.sin(2 * np.pi * vibrato_hz * t + rng.uniform(0, 2 * np.pi)))
    phase = 2 * np.pi * np.cumsum(inst_f0) / fs
    src = np.zeros(n)
    kmax = int(5000.0 / (f0 * 0.9))
    for k in range(1, kmax + 1):
        mask = (k * inst_f0) < 5000.0
        src += mask * np.sin(k * phase) / k
    # Breathy aspiration component of real phonation (keeps some HF energy in vowels).
    src += 0.02 * _band_noise(rng, n, 2000.0, 9000.0, fs)
    sos = np.vstack([_resonator_sos(f * profile.formant_scale, bw, fs) for f, bw in VOWELS[vowel]])
    y = signal.sosfilt(sos, src)
    y /= np.sqrt(np.mean(y ** 2)) + 1e-12
    gain = 1.0 + am_depth * np.sin(2 * np.pi * vibrato_hz * t)
    gain *= db_to_amp(1.0) ** (crescendo_db * t / max(dur, 1e-3))
    return y * gain * _envelope(n, fs, 0.02, 0.035)


def synthesize(profile: VoiceProfile, style: str, seconds: float, seed: int, fs: float = 48000.0,
               sibilance_offset_db: float = -10.0, pop_probability: float = 0.35,
               pop_level_db: tuple = (0.0, 8.0), pop_freq_hz: tuple = (25.0, 60.0),
               pop_model: str = "pulse", noise_floor_db: float = -66.0, stress_db: float = 0.0,
               syllable_jitter_db: float = 0.0, pop_hp_hz: float = 30.0, pop_hp_order: int = 2,
               breath_whistle_db: float | None = None, long_fricatives: float = 0.0) -> Corpus:
    """style: 'speech' or 'singing'. sibilance_offset_db: /s/ RMS relative to vowel RMS.
    pop_level_db: range of the pop peak relative to the vowel RMS.
    pop_model: 'pulse' = air-pressure pulse t/tau * exp(1 - t/tau) (tau 4-12 ms) through the
    2nd-order 30 Hz high-pass of a typical microphone/preamp chain, giving a broadband
    low-frequency thump; 'sine' = damped sinusoid in pop_freq_hz (synthetic worst case).
    stress_db: alternating strong/weak syllables (+stress_db / -stress_db on successive units);
    syllable_jitter_db: standard deviation of an extra random level per syllable. Both default
    to 0, which leaves the corpus (and its random sequence) exactly as in v0.1.
    pop_hp_hz / pop_hp_order: the microphone/preamp high-pass of the 'pulse' pops (default 30 Hz,
    2nd order, as in v0.1); a low-cut switch (80-120 Hz) moves a pop's energy above 60 Hz.
    breath_whistle_db: a whistled breath, a gliding 1.8-3.6 kHz tone added to every breath at this
    level relative to the breath noise (None: none). long_fricatives: probability, after a vowel in
    speech, of a word-medial long fricative glued to it (/f/: flat noise 1.2-9 kHz, or /h/: noise
    0.5-4 kHz, 150-350 ms, 14-22 dB below the vowel), labelled 'fricative'. Both draw from their own
    random generator, so with the defaults the corpus is exactly as before. The per-unit
    level offset is stored as the vowel segment's value."""
    rng = np.random.default_rng(seed)
    extra_rng = np.random.default_rng(seed + 7919)  # options that must not change the main sequence
    total = int(seconds * fs)
    out = np.zeros(total)
    segs: list[Segment] = []
    phrases: list[Segment] = []
    pos = int(0.4 * fs)
    vrms = db_to_amp(profile.vowel_rms_db)

    def place(x: np.ndarray, label: str, value: float = 0.0):
        nonlocal pos
        if pos >= total:  # a long final phrase may run past the end of the buffer
            pos += x.size
            return
        end = min(total, pos + x.size)
        out[pos:end] += x[: end - pos]
        segs.append(Segment(label, pos, end, value))
        pos = end

    while pos < total - int(2.0 * fs):
        phrase_start = pos
        phrase_db = rng.uniform(-6.0, 4.0)              # phrase-to-phrase dynamics
        n_units = rng.integers(6, 12) if style == "speech" else rng.integers(3, 6)
        for u in range(n_units):
            last = u == n_units - 1
            decl = -3.0 * u / max(n_units - 1, 1)        # declination over the phrase
            unit_db = phrase_db + decl + (-6.0 if last else 0.0)
            syl_db = 0.0
            if stress_db != 0.0:
                syl_db += stress_db if u % 2 == 0 else -stress_db
            if syllable_jitter_db > 0.0:
                syl_db += float(rng.normal(0.0, syllable_jitter_db))
            unit_db += syl_db
            amp = vrms * db_to_amp(unit_db)
            onset = rng.choice(["none", "sibilant", "stop", "stop"]) if style == "speech" else rng.choice(["none", "sibilant", "stop"])
            if onset == "sibilant":
                d = rng.uniform(0.08, 0.16)
                lo, hi = profile.sibilant_band
                x = _band_noise(rng, int(d * fs), lo, hi, fs) * _envelope(int(d * fs), fs, 0.015, 0.02)
                place(x * amp * db_to_amp(sibilance_offset_db), "sibilant")
            elif onset == "stop":
                pos += int(rng.uniform(0.02, 0.05) * fs)  # closure silence
                is_p = rng.uniform() < 0.5
                if is_p and rng.uniform() < pop_probability:
                    d = rng.uniform(0.04, 0.10)
                    t = np.arange(int(d * fs)) / fs
                    if pop_model == "sine":
                        f = rng.uniform(*pop_freq_hz)
                        popx = np.sin(2 * np.pi * f * t) * np.exp(-t / (d / 3.0))
                    else:
                        tau = rng.uniform(0.004, 0.012)
                        pulse = (t / tau) * np.exp(1.0 - t / tau)
                        hp = signal.butter(pop_hp_order, pop_hp_hz, btype="high", fs=fs, output="sos")
                        popx = signal.sosfilt(hp, pulse)
                        popx /= np.max(np.abs(popx)) + 1e-12
                    level = rng.uniform(*pop_level_db)  # pop peak relative to vowel RMS (dB)
                    place(popx * vrms * db_to_amp(phrase_db + level), "pop")
                else:
                    d = rng.uniform(0.010, 0.025)
                    burst = _band_noise(rng, int(d * fs), 1500.0, 7000.0, fs) * _envelope(int(d * fs), fs, 0.001, 0.008)
                    place(burst * amp * db_to_amp(-4.0), "stop_burst")
                    da = rng.uniform(0.03, 0.06)
                    asp = _band_noise(rng, int(da * fs), 2000.0, 8000.0, fs) * _envelope(int(da * fs), fs, 0.005, 0.01)
                    place(asp * amp * db_to_amp(-rng.uniform(7.0, 13.0)), "aspiration")
            vowel = str(rng.choice(list(VOWELS)))
            if style == "speech":
                dur = rng.uniform(0.09, 0.22) * (1.8 if last else 1.0)
                f0 = profile.f0 * (1.0 + 0.08 * rng.normal()) * (0.9 if last else 1.0)
                v = _vowel(rng, profile, vowel, dur, fs, f0)
            else:
                dur = rng.uniform(0.45, 1.4)
                f0 = profile.f0 * 2 ** (rng.integers(-5, 7) / 12.0)
                v = _vowel(rng, profile, vowel, dur, fs, f0, vibrato_hz=rng.uniform(5.5, 6.5),
                           vibrato_depth=0.015, am_depth=0.25, crescendo_db=rng.uniform(-4.0, 4.0))
            place(v * amp, "vowel_end" if last else "vowel", syl_db)
            if long_fricatives > 0.0 and style == "speech" and not last and extra_rng.uniform() < long_fricatives:
                d = extra_rng.uniform(0.15, 0.35)
                kind = extra_rng.choice(["f", "h"])
                lo, hi = (1200.0, 9000.0) if kind == "f" else (500.0, 4000.0)
                fr = _band_noise(extra_rng, int(d * fs), lo, hi, fs) * _envelope(int(d * fs), fs, 0.02, 0.03)
                place(fr * amp * db_to_amp(-extra_rng.uniform(14.0, 22.0)), "fricative")
            if style == "speech" and rng.uniform() < 0.25:
                pos += int(rng.uniform(0.02, 0.06) * fs)  # short intra-phrase gap
        phrases.append(Segment("phrase", phrase_start, pos, phrase_db))
        # Pause, optionally containing a breath framed by ~50 ms of silence.
        pause_start = pos
        pause = rng.uniform(0.35, 1.1)
        if rng.uniform() < 0.6 and pause > 0.4:
            pos += int(0.05 * fs)
            d = rng.uniform(0.2, min(0.6, pause - 0.15))
            br = _band_noise(rng, int(d * fs), 300.0, 2000.0, fs) * _envelope(int(d * fs), fs, 0.08, 0.12)
            level = -rng.uniform(16.0, 29.0)
            if breath_whistle_db is not None:
                t = np.arange(br.size) / fs
                f0w = extra_rng.uniform(1800.0, 3000.0)
                glide = f0w * (1.0 + 0.2 * t / max(t[-1], 1e-9))
                tone = np.sin(2 * np.pi * np.cumsum(glide) / fs) * _envelope(br.size, fs, 0.08, 0.12)
                br = br + tone * np.sqrt(np.mean(br ** 2) / np.mean(tone ** 2 + 1e-20)) * db_to_amp(breath_whistle_db)
            if pause_start < pos:
                segs.append(Segment("pause", pause_start, pos))
            place(br * vrms * db_to_amp(phrase_db + level), "breath", level)
            rest = pause_start + int(pause * fs)
            if rest > pos:
                segs.append(Segment("pause", pos, rest))
                pos = rest
        else:
            segs.append(Segment("pause", pause_start, pause_start + int(pause * fs)))
            pos = pause_start + int(pause * fs)

    segs = [Segment(s.label, s.start, min(s.end, total), s.value) for s in segs if s.start < total]
    phrases = [Segment(p.label, p.start, min(p.end, total), p.value) for p in phrases if p.start < total]
    noise = rng.normal(size=total + 4096)
    pink = signal.lfilter([0.049922035, -0.095993537, 0.050612699, -0.004408786],
                          [1, -2.494956002, 2.017265875, -0.522189400], noise)[4096:]
    out += pink / np.sqrt(np.mean(pink ** 2)) * db_to_amp(noise_floor_db)
    return Corpus(fs, out, segs, phrases)


def frame_labels(corpus: Corpus, frame_s: float = 0.010) -> tuple[np.ndarray, list[str]]:
    """Label per frame (label of the segment covering the frame centre; 'other' otherwise)."""
    hop = int(frame_s * corpus.fs)
    n_frames = corpus.audio.size // hop
    labels = np.array(["other"] * n_frames, dtype=object)
    for s in corpus.segments:
        a, b = s.start // hop, max(s.start // hop + 1, s.end // hop)
        labels[a:b] = s.label
    return labels, sorted(set(labels))



def synthesize_f0_schedule(profile: VoiceProfile, style: str, seconds: float, seed: int,
                           schedule: list[tuple[float, float]], fs: float = 48000.0, fade_s: float = 0.3,
                           noise_floor_db: float = -150.0, **kwargs) -> Corpus:
    """Same corpus (same seed: identical phrases, syllables, levels and labels) with its F0 shifted
    by schedule = [(start_s, semitones), ...], piecewise constant and crossfaded. Vocal effort
    changes F0 as well as level and spectral tilt; this lets a test change F0 without changing
    the content. The F0 shift only scales the synthesised pitch; every random draw is the same."""
    from dataclasses import replace
    from .acoustics import smooth_weights
    shifts = sorted({st for _, st in schedule})
    versions = {}
    base = None
    for st in shifts:
        c = synthesize(replace(profile, f0=profile.f0 * 2.0 ** (st / 12.0)), style, seconds, seed, fs=fs,
                       noise_floor_db=noise_floor_db, **kwargs)
        versions[st] = c.audio
        if base is None or st == 0.0:
            base = c
    n = base.audio.size
    starts = [int(s0 * fs) for s0, _ in schedule] + [n]
    win = np.hanning(2 * max(1, int(fade_s * fs)) + 1)
    win /= win.sum()
    y = np.zeros(n)
    for st in shifts:
        w = np.zeros(n)
        for k, (s0, v) in enumerate(schedule):
            if v == st:
                w[starts[k]:starts[k + 1]] = 1.0
        y += smooth_weights(w, win) * versions[st]
    return Corpus(fs, y, base.segments, base.phrases)

"""Vocal metrics with known ground truth (docs/MEASUREMENT_PROTOCOL.md, section 5).

All gain-reduction (GR) quantities are in dB, positive = attenuation. Frame size 10 ms.
"""
from __future__ import annotations

import numpy as np

from .voice import Corpus, frame_labels

FRAME_S = 0.010
VOWEL = ("vowel", "vowel_end")
CONSONANT = ("stop_burst", "aspiration", "sibilant")


def per_frame(x: np.ndarray, hop: int, n_frames: int, how: str = "mean") -> np.ndarray:
    x = x[: n_frames * hop].reshape(n_frames, hop)
    return x.mean(axis=1) if how == "mean" else x.max(axis=1)


def _db(p: float) -> float:
    return float(10.0 * np.log10(max(p, 1e-20)))


def evaluate(corpus: Corpus, gr: np.ndarray, out: np.ndarray, telemetry: dict | None = None) -> dict:
    fs = corpus.fs
    hop = int(FRAME_S * fs)
    labels, _ = frame_labels(corpus, FRAME_S)
    nf = labels.size
    grf = per_frame(gr, hop, nf)
    pin = per_frame(corpus.audio ** 2, hop, nf)
    pout = per_frame(out ** 2, hop, nf)
    is_vowel = np.isin(labels, VOWEL)
    m = {"vowel_gr_db": float(np.mean(grf[is_vowel]))}

    def local_extra(label: str, ctx_s: float) -> float:
        vals = []
        for s in corpus.segments:
            if s.label != label:
                continue
            a, b = s.start // hop, max(s.start // hop + 1, s.end // hop)
            c0, c1 = max(0, a - int(ctx_s / FRAME_S)), min(nf, b + int(ctx_s / FRAME_S))
            ctx = np.r_[c0:a, b:c1]
            ctx = ctx[is_vowel[ctx]]
            if ctx.size:
                vals.append(np.mean(grf[a:b]) - np.mean(grf[ctx]))
        return float(np.mean(vals)) if vals else float("nan")

    m["sibilant_extra_gr_db"] = local_extra("sibilant", 0.15)
    m["pop_extra_gr_db"] = local_extra("pop", 0.25)

    # GR on the 150 ms of vowel right after a pop, relative to the vowels before it.
    ducks = []
    for s in corpus.segments:
        if s.label != "pop":
            continue
        a, b = s.start // hop, s.end // hop
        after = np.arange(b, min(nf, b + 15))
        after = after[is_vowel[after]]
        before = np.arange(max(0, a - 40), a)
        before = before[is_vowel[before]]
        if after.size and before.size:
            ducks.append(np.mean(grf[after]) - np.mean(grf[before]))
    m["post_pop_duck_db"] = float(np.mean(ducks)) if ducks else float("nan")

    # Pop residual: change of the (<150 Hz) pop energy relative to the vowel level, output vs
    # input. Negative = the thump is attenuated relative to the voice (what a listener hears).
    is_pop = labels == "pop"
    if np.any(is_pop):
        from scipy import signal as _sig
        lp = _sig.butter(4, 150.0, btype="low", fs=fs, output="sos")
        pin_lf = per_frame(_sig.sosfilt(lp, corpus.audio) ** 2, hop, nf)
        pout_lf = per_frame(_sig.sosfilt(lp, out) ** 2, hop, nf)
        m["pop_residual_db"] = float((_db(pout_lf[is_pop].mean()) - _db(pout[is_vowel].mean()))
                                     - (_db(pin_lf[is_pop].mean()) - _db(pin[is_vowel].mean())))
    else:
        m["pop_residual_db"] = float("nan")

    vg = m["vowel_gr_db"]
    m["breath_rel_gain_db"] = float(vg - np.mean(grf[labels == "breath"])) if np.any(labels == "breath") else float("nan")
    m["pause_rel_gain_db"] = float(vg - np.mean(grf[labels == "pause"])) if np.any(labels == "pause") else float("nan")

    endings = []
    for ph in corpus.phrases:
        a, b = ph.start // hop, ph.end // hop
        lab = labels[a:b]
        g = grf[a:b]
        if np.any(lab == "vowel") and np.any(lab == "vowel_end"):
            endings.append(np.mean(g[lab == "vowel"]) - np.mean(g[lab == "vowel_end"]))
    m["ending_rel_gain_db"] = float(np.mean(endings)) if endings else float("nan")

    # Level consistency over 400 ms windows dominated by vowels.
    w, step = 40, 10
    lin, lout = [], []
    for i in range(0, nf - w, step):
        if np.mean(is_vowel[i:i + w]) >= 0.5:
            sel = is_vowel[i:i + w]
            lin.append(_db(np.mean(pin[i:i + w][sel])))
            lout.append(_db(np.mean(pout[i:i + w][sel])))
    m["level_std_in_db"] = float(np.std(lin))
    m["level_std_out_db"] = float(np.std(lout))

    def cvr(classes) -> float:
        c = np.isin(labels, classes)
        if not np.any(c):
            return float("nan")
        return (_db(pout[c].mean()) - _db(pout[is_vowel].mean())) - (_db(pin[c].mean()) - _db(pin[is_vowel].mean()))

    m["delta_cvr_db"] = cvr(CONSONANT)
    m["delta_cvr_sibilant_db"] = cvr(("sibilant",))
    m["delta_cvr_stop_db"] = cvr(("stop_burst", "aspiration"))

    # Phrase dynamics: range of phrase mean levels (vowel frames) before / after.
    pl_in, pl_out = [], []
    for ph in corpus.phrases:
        a, b = ph.start // hop, ph.end // hop
        sel = is_vowel[a:b]
        if np.any(sel):
            pl_in.append(_db(pin[a:b][sel].mean()))
            pl_out.append(_db(pout[a:b][sel].mean()))
    m["phrase_range_in_db"] = float(np.ptp(pl_in)) if pl_in else float("nan")
    m["phrase_range_out_db"] = float(np.ptp(pl_out)) if pl_out else float("nan")

    if telemetry is not None:
        m.update(detector_scores(corpus, labels, hop, telemetry))
    return m


def _pr(pred: np.ndarray, truth: np.ndarray) -> tuple[float, float]:
    tp = np.sum(pred & truth)
    fp = np.sum(pred & ~truth)
    fn = np.sum(~pred & truth)
    precision = tp / (tp + fp) if tp + fp else float("nan")
    recall = tp / (tp + fn) if tp + fn else float("nan")
    return float(precision), float(recall)


def _episodes_per_minute(mask: np.ndarray, minutes: float) -> float:
    """Number of contiguous runs of True per minute."""
    starts = np.flatnonzero(mask & ~np.r_[False, mask[:-1]])
    return float(starts.size / minutes) if minutes > 0 else float("nan")


def detector_scores(corpus: Corpus, labels: np.ndarray, hop: int, tel: dict) -> dict:
    nf = labels.size
    minutes = nf * FRAME_S / 60.0
    out = {}
    pairs = {
        "plosive": ("conf_plosive", ("pop",)),
        "sibilance": ("conf_sibilance", ("sibilant",)),
        "sibilance_vs_hf_noise": ("conf_sibilance", ("sibilant", "stop_burst", "aspiration")),
        "articulation": ("conf_articulation", ("stop_burst", "aspiration", "sibilant")),
        "lowlevel_vs_breath_pause": ("low_level", ("breath", "pause")),
    }
    collar = int(round(0.030 / FRAME_S))  # +-30 ms tolerance around labelled events (detector latency/decay)
    for name, (col, classes) in pairs.items():
        pred = per_frame(tel[col], hop, nf, "max") > 0.5
        truth = np.isin(labels, classes)
        near = np.convolve(truth.astype(float), np.ones(2 * collar + 1), mode="same") > 0
        scored = truth | ~near  # frames inside the collar but outside the event are not scored
        p, r = _pr(pred[scored], truth[scored])
        out[f"det_{name}_precision"] = p
        out[f"det_{name}_recall"] = r
        out[f"det_{name}_fp_per_min"] = _episodes_per_minute(pred & ~near, minutes)
        # Event-level recall: an event counts as found if any of its frames is detected.
        found = total = 0
        for s in corpus.segments:
            if s.label in classes:
                total += 1
                a, b = s.start // hop, max(s.start // hop + 1, s.end // hop)
                found += bool(np.any(pred[a:b]))
        out[f"det_{name}_event_recall"] = found / total if total else float("nan")
    active = per_frame(tel["activity"], hop, nf, "mean") > 0.5
    speech = ~np.isin(labels, ("pause", "other", "breath"))
    p, r = _pr(active, speech)
    out["det_activity_precision"], out["det_activity_recall"] = p, r
    return out

# ZYGOTE COMP

**An original adaptive vocal dynamics processor — VST3, C++20, JUCE.**
Deterministic, zero-latency DSP that treats sibilants, plosive pops, consonant onsets, breaths and
pauses differently from the vowels it levels.

![ZYGOTE COMP user interface](docs/images/zygote_comp_ui_v0.1.png)

> **Status: v0.1.0 — early development release.** The engine is verified by 58 automated tests and
> by measurements on a labelled synthetic vocal corpus. It has **not yet** been validated with
> listening tests or tuned on a corpus of real vocal recordings. Feedback is welcome.

---

## Why ZYGOTE COMP

A conventional compressor reacts to level and envelope. Voice, however, is made of very different
events that should not all receive the same gain reduction:

- a **plosive pop** should not duck the whole voice, and the thump itself should be reduced;
- **sibilants** should not pull the entire vocal down;
- **consonants** carry intelligibility and should not be flattened;
- **breaths and pauses** should not be pumped up by the compressor's release;
- a **sustained note** should not get the same release as a short syllable;
- an **expressive performance** should not be turned into a flat signal.

ZYGOTE COMP implements the **ZYGOTE Adaptive Vocal Dynamics Architecture (AVDA)**: cooperating
analysis engines that change *what the gain computers see* and *how they recover*, instead of
multiplying several independent gain reductions. Every adaptive decision is a product of
documented, explainable rules on features measured in dB. No neural networks, no cloud, no
machine-learning dependency.

## Highlights

- **Seven cooperating engines**: peak control, vocal leveling, articulation preservation,
  sibilance protection, plosive management, phrase memory and gain coordination.
- **Zero latency** by default; mono and stereo (linked gain keeps the stereo image).
- **Seven operating modes** that are different DSP strategies, not just presets: Natural, Studio,
  Intimate, Broadcast, Singing, Power Vocal, Transparent.
- **Split-band de-essing** only for sibilance that is excessive for *that* voice, and a **dynamic
  low cut only while a pop is happening** (no permanent high-pass).
- **Phrase memory**: two-stage, history-dependent release and gain freeze in pauses and breaths.
- **AUTO mode**: deterministic analysis of the voice that proposes and applies settings with
  hysteresis, never touching a control you have moved yourself.
- **Optional circuit-inspired colour** (FET-inspired, transformer-inspired), off by default and
  bit-exact when off.
- **123 authored factory presets** in 8 categories, plus user presets and favourites.
- **Clear metering**: input/output/gain-reduction meters and a scrolling view that shows each
  engine's contribution separately.
- **Real-time safe**: no allocations, locks or file access on the audio thread (enforced by tests);
  identical output for any host block size.

## How it works

```
 input ─► input gain ─┬─────────────────────────────────────────────────────────────► dry
                      │
          band analysis (TPT state-variable filters): very-low, plosive, body, sibilance, high
                      │
      ┌───────────────┼────────────────┬──────────────────┬─────────────────┐
  Phrase Memory   Articulation      Sibilance           Plosive        (context)
  activity, noise   detector         detector           detector
  floor, phrase        └── masks: remove each event from the detectors ──┘
  level, density                        │
      │                composite sidechains (never above unity gain)
      ▼                     │                          │
  Vocal Leveler  (RMS, soft knee, two-state         Peak Control (post-leveler domain,
  release memory, pause/breath freeze,              density-adaptive release, safety
  articulation relief, optional lift)               limiter referred to the real output)
      └──────────────────► Gain Coordinator ◄────────┘
                  GR = soft budget(GR_leveler + GR_peak)   (serial composition in dB)
                      │
   audio path:  gain × (input − de-ess bell cut − dynamic low shelf) ─► colour (optional) ─► mix ─► output
```

Key design choices (full equations in [docs/DSP_MATHEMATICS.md](docs/DSP_MATHEMATICS.md)):

- **Protections act on the sidechain, not as extra gain reductions.** A detected pop or sibilant is
  removed from what the compressor *sees*; the removal is built as a complement of the opposite band,
  `(1 − m)·x + m·HP(x)`, so it can never boost any frequency.
- **Peak control is computed after the leveler's reduction**, so adding the two reductions in dB is
  exactly a serial chain with a shared detector — no double counting and no added latency.
- **Release depends on gain-reduction history**: a slow memory state charges only during sustained
  compression, giving a fast partial release followed by a slow one (the behaviour documented for
  optical levelers, obtained without modelling a photocell).
- **Gated leveling**: in pauses and breaths the release slows towards a 5 s drift, so the noise
  floor is not lifted (a principle known from broadcast AGCs, adopted here, not claimed as new).

## Measured results

Equal-work comparison on the labelled synthetic vocal corpus: every processor's threshold is
calibrated so that vowels receive **6.0 dB** of average gain reduction; then side effects are
compared. Baselines are conventional designs from the literature (peak, RMS, crest-factor
adaptive, dual release, dual front-end with gate freeze), RMS and dual front-end also with an 80 Hz
sidechain high-pass. Lower is better.

"Best conventional" is the best value among all eight baseline configurations (which one in brackets).

| Scenario | Metric | Best conventional | **AVDA** |
|---|---|---|---|
| Harsh sibilance (+3 dB) | extra gain reduction on sibilants | +0.20 dB (E) | **−1.59 dB** |
| Male speech | pop thump left in the output (pop residual) | −0.57 dB (E) | **−1.92 dB** |
| Female speech | pop residual | +0.96 dB (C) | **+0.03 dB** |
| Strong pops (+10…+18 dB) | pop residual | **−4.93 dB (C)** | −3.80 dB |
| Strong pops | broadband reduction during / voice ducked after the pop | +4.35 / +0.10 dB (C) | +1.14 / −0.30 dB |
| Male speech | noise lifted in pauses | **2.10 dB (E)** | 3.94 dB |
| Male speech | level standard deviation | **1.41 dB (B + HPF)** | 1.46 dB |

What this shows, honestly: AVDA is clearly best at keeping harsh sibilance from pulling the voice
down and at reducing ordinary pops. On strong pops the crest-factor-adaptive baseline (C) removes
more of the thump by compressing the whole signal during the pop; AVDA removes less but with far
less broadband reduction (C is also the worst baseline on harsh sibilance, +1.54 dB, and attenuates
consonants, ΔCVR −1.8 dB). In pauses AVDA sits between fast compressors (~1.8 dB better) and slow
levelers (~1.8 dB worse), a deliberate trade-off with level consistency and phrase endings.
Per-engine ablation: sibilance engine ~1.6 dB on harsh sibilance, plosive engine 2.4–2.6 dB of pop
reduction, phrase memory ~2 dB less lift of noise and breaths. Full report, metrics and
limitations: [Analysis/Reports/M3_REPORT.md](Analysis/Reports/M3_REPORT.md).

*These numbers describe a synthetic corpus. They are not a claim of perceptual superiority;
listening tests and real recordings are the next validation step.*

## Installation (Windows)

1. Download `ZYGOTE-COMP-v0.1.0-windows-x64-VST3.zip` from
   [Releases](https://github.com/ZygoteCode/ZYGOTE-COMP/releases).
2. Extract it and copy the whole **`ZYGOTE COMP.vst3`** folder to
   `C:\Program Files\Common Files\VST3\` (administrator rights required).
3. Rescan plug-ins in your host. The plug-in appears as **ZYGOTE COMP** by **ZygoteCode**
   (category *Fx | Dynamics*).

Requirements: Windows 10/11 64-bit and a VST3 host. The binary uses the static MSVC runtime, so no
redistributable is needed. It is not code-signed yet. A standalone application is also provided.

## Quick start

1. Insert ZYGOTE COMP on a vocal track.
2. Pick a **mode**. A click also loads the mode's recommended settings; **Ctrl+click** changes only
   the processing strategy and keeps your settings.
3. Lower **Threshold** until the **GR** meter shows 3–6 dB on loud phrases.
4. Use **Amount** to dose everything at once (0 % is fully transparent).
5. Match levels with **Output**, or enable **AUTO GAIN** for loudness-matched comparisons.

Or enable **AUTO**, play 10–20 seconds of voice, and let it propose threshold, ratio, de-essing,
pop protection, lift and sidechain filtering.

## Operating modes

| Mode | Intended for | Strategy |
|---|---|---|
| Natural | expressive voice, minimal intervention | slow detector, strong phrase memory, peak control as safety only |
| Studio | general use | balanced values on every engine |
| Intimate | close-miked speech | strong pop protection, full pause freeze, upward lift |
| Broadcast | consistent speech | firm peak control, lift, full pause freeze |
| Singing | sung vocals, sustained notes | slow detector that does not track vibrato, high memory |
| Power Vocal | dense, upfront vocals | fast detector, tight peaks, no freeze |
| Transparent | predictable control | soft-knee RMS compressor with every adaptive behaviour disabled |

## Controls

| Control | Function |
|---|---|
| Threshold | level (power dB) where leveling starts; a full-scale sine reads −3 dB |
| Amount | depth of every dynamic action (gain reduction, lift, de-essing, pop cut) |
| Attack / Release | leveler time constants (63 % convention); Phrase Memory adds a slower second release stage |
| Ratio / Knee | leveler curve |
| Peak Ceiling | peak-control threshold relative to Threshold |
| Articulation | protects consonant onsets from compression |
| Sibilance / De-Ess / Sib Freq | keeps sibilants from driving compression; split-band cut of excessive sibilance |
| Plosive / Pop Cut / Pop Freq | keeps pops from driving compression; dynamic low shelf only during pops |
| Phrase Memory | history-dependent release and gain freeze in pauses and breaths |
| Lift | maximum upward leveling of quiet phrases, limited by the noise floor |
| SC HPF | high-pass filter of the detectors |
| Character / Drive | optional FET-inspired or transformer-inspired colour |
| Input / Output / Mix | gain staging and parallel processing |
| Auto Gain | slow, loudness-based make-up gain (~10 s) |
| AUTO / Apply Recommended / Auto Amount | automatic adaptation, see below |
| Bypass | click-free host bypass (20 ms crossfade) |

## AUTO mode

AUTO analyses only active voice — level distribution, dynamic range, phrase-to-phrase variation,
sibilance, pops, low-frequency balance and noise floor — and, once enough voice has been heard
(≈10 s), adjusts threshold, ratio, de-essing, pop protection, lift and sidechain HPF with hysteresis.
A control you move yourself is never touched again by AUTO; **Apply Recommended** applies everything
at once and clears those overrides. AUTO never tries to infer gender, identity, emotion or words.

## Presets

123 factory presets in eight categories: Spoken Voice, Singing, Microphone and Recording, Dynamic
Problems, Creative Processing, Broadcast and Loudness, Mode Starters, Utility. Each preset states its
intended source, intended result and limitations (preset menu **…** → *About this preset*). Presets
assume vocals peaking around −10…−6 dBFS; adjust Threshold or Input to your level.

User presets are stored as versioned, human-readable JSON in `Documents\ZYGOTE COMP\Presets\User`.
The factory library is authored in [Presets/Authoring/factory_presets.py](Presets/Authoring/factory_presets.py)
and every preset is regression-tested (finite output, bounded gain reduction, plausible level,
bit-for-bit reproducibility).

## Technical specifications

| | |
|---|---|
| Format | VST3 (Windows x64), Standalone |
| Latency | 0 samples |
| Channels | mono → mono, stereo → stereo (linked gain) |
| Sample rates | 44.1, 48, 88.2, 96, 176.4, 192 kHz |
| CPU (heaviest settings, stereo, one core of the development machine) | ~1.2 % at 44.1/48 kHz, ~2.6–3 % at 96 kHz, ~5–6 % at 192 kHz |
| Real-time safety | no allocation, locks or I/O on the audio thread; denormals flushed |

## Building from source

Requirements: Windows 10/11 x64, Visual Studio 2026 or 2022 with the C++ workload, Git. CMake and
Ninja bundled with Visual Studio are found automatically.

```powershell
.\scripts\fetch_dependencies.ps1   # JUCE 9.0.7 and Catch2 3.16.1, pinned
.\scripts\build.ps1                # Release build of plug-in, tools and tests, then runs all tests
```

Options: `-Config Debug`, `-Target <name>`, `-NoTests`, `-Clean`. Artifacts:
`build\release\Source\ZygoteComp_artefacts\Release\VST3\ZYGOTE COMP.vst3` and `...\Standalone\`.

## Testing and measurement

- **58 automated tests** (Catch2): DSP primitives against analytic responses, baselines, AVDA
  invariants (bit-exact transparency at Amount 0, zero allocations, block-size invariance,
  stability on silence/DC/square waves/NaN), plug-in integration, preset regression, AUTO, and
  **hosting of the built VST3** through JUCE's VST3 host implementation.
- **Python measurement harness** driving the production DSP through the offline renderer
  `zygote_render`:

```powershell
uv venv .venv --python 3.11; uv pip install --python .venv\Scripts\python.exe numpy scipy matplotlib
.venv\Scripts\python.exe Analysis\Python\run_m2_baselines.py     # static curves, time constants
.venv\Scripts\python.exe Analysis\Python\run_m3_comparison.py    # AVDA vs baselines, ablation
```

- Tools: `zygote_perf` (CPU cost), `zygote_ui_snapshot` (renders the editor to PNG without a host).

## Project structure

```
Source/DSP/            JUCE-independent C++20 DSP library (all signal processing)
Source/PluginProcessor, PluginEditor, Parameters, Presets, UI, Utilities   plug-in side
Tools/                 offline renderer, CPU measurement, UI snapshot
Tests/                 unit, integration, preset regression, VST3 hosting tests
Analysis/Python/       measurement harness, synthetic labelled vocal corpus
Presets/               factory presets (JSON) and their authoring script
docs/                  research, mathematics, architecture, protocol, manual, roadmap, log
```

## Documentation

The engineering documentation is currently written in **Italian**:
[research report](docs/RESEARCH.md) (sources, reference hardware, component physics, DSP
literature, vocal acoustics, commercial landscape, validation methods),
[DSP mathematics](docs/DSP_MATHEMATICS.md), [architecture](docs/ARCHITECTURE.md),
[measurement protocol](docs/MEASUREMENT_PROTOCOL.md), [user manual](docs/USER_MANUAL.md),
[roadmap](docs/DEVELOPMENT_ROADMAP.md), [development log](docs/DEVELOPMENT_LOG.md),
[changelog](CHANGELOG.md).

## Known limitations

- No lookahead: the first instants of a transient faster than the attack can exceed Peak Ceiling.
- Pops whose energy lies almost entirely above 60 Hz are detected less reliably.
- Detector thresholds are tuned on a synthetic corpus; tuning on licensed real recordings is pending.
- In pauses and breaths noise is lifted less than by a fast compressor but more than by a very slow
  leveler (trade-off for level consistency and intelligible phrase endings).
- Windows only for now; the binary is not code-signed.

## License

ZYGOTE COMP is free software licensed under the **GNU Affero General Public License v3.0**
(`AGPL-3.0-only`), see [LICENSE](LICENSE). It is built with JUCE 9 under the AGPLv3 option of JUCE's
dual licence. Third-party components and trademarks: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

VST is a registered trademark of Steinberg Media Technologies GmbH. LA-2A, 1176, dbx and SSL are
trademarks of their respective owners and are cited in the documentation only as engineering
references; ZYGOTE COMP is not affiliated with, endorsed by, or an emulation of any of them.

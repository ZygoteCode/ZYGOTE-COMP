# ZYGOTE COMP

**An original adaptive vocal dynamics processor — VST3, C++20, JUCE.**
Deterministic DSP that treats sibilants, plosive pops, consonant onsets, breaths and pauses
differently from the vowels it levels, brings **strong and weak syllables to one level**, brings
**a voice that moved away from the microphone back to the level of the close voice** (and, since 0.3,
takes part of the room away again), lowers **breaths**, and delivers to a **loudness target** under a
**true-peak ceiling**.

![ZYGOTE COMP user interface](docs/images/zygote_comp_ui_v0.3.png)

> **Status: v0.3.0.** The engine is verified by 126 automated tests and by measurements on labelled
> synthetic vocal material (synthetic voice, first-order room and microphone model); its vocal-effort
> cues were also checked on real singers (VocalSet). It has **not yet** been validated with listening
> tests or tuned on real speech recordings. Feedback is welcome.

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

Two things compressors handle particularly badly:

- **uneven syllables.** A compressor reacts to the instantaneous envelope: it cuts a strong syllable
  while deforming it, cannot lift a weak syllable without lifting everything, and its release makes
  each syllable's gain depend on the previous one;
- **changing distance.** When a talker leans back, the level drops, a directional microphone loses
  its low end and the room grows. A compressor or leveler cannot tell this apart from the talker
  deliberately speaking more softly, so it either flattens expression or ignores the movement.

ZYGOTE COMP implements the **ZYGOTE Adaptive Vocal Dynamics Architecture (AVDA)**: cooperating
analysis engines that change *what the gain computers see* and *how they recover*, instead of
multiplying several independent gain reductions. Every adaptive decision is a product of
documented, explainable rules on features measured in dB. No neural networks, no cloud, no
machine-learning dependency.

## Highlights

- **Cooperating engines**: peak control, vocal leveling, articulation preservation, sibilance
  protection, plosive management, phrase memory, gain coordination, **syllable-synchronous gain** and
  **distance compensation** (0.2), and **breath control**, **room reduction** and a **delivery stage**
  (0.3).
- **Syllable leveling**: one gain per syllable, held over its vowel, so strong syllables come down
  and weak ones come up without being reshaped. A *Target* control chooses where they meet (strong
  down to weak, typical, weak up to strong) and a *Tolerance* keeps natural stress contrast.
- **Distance compensation**: restores the level (and optionally the lost proximity-effect low end)
  of a voice that moved away, while changes of vocal effort — recognised by the darker spectral
  tilt and, in speech, the lower pitch of a softer voice — are largely left alone. Since 0.3 each
  vowel's tilt is compared with the talker's own tilt for that vowel, which shortens the averaging the
  recognition needs (measured: drops of 8–12 dB recognised in about 1.5 s, 5 dB in about 4 s). *LEARN
  CLOSE* fixes the reference.
- **Room reduction** (new in 0.3): lowers the late reverberation of a distant voice with a
  statistical model and a blind reverberation-time estimate, inside the lookahead (no extra latency).
- **Breath control** (new in 0.3): lowers audible breaths by up to 20 dB, leaving vowels and
  consonants alone.
- **Delivery** (new in 0.3): BS.1770-4 / EBU R128 meter (momentary, short-term, integrated, LRA, true
  peak), a loudness target (−23 / −19 / −16 / −14 LUFS) and an oversampled true-peak ceiling.
- **Zero latency** by default, **optional lookahead** (5–40 ms, reported to the host); mono and
  stereo (linked gain keeps the stereo image).
- **Seven operating modes** that are different DSP strategies, not just presets: Natural, Studio,
  Intimate, Broadcast, Singing, Power Vocal, Transparent.
- **Split-band de-essing** only for sibilance that is excessive for *that* voice, and a **dynamic
  low cut only while a pop is happening** (no permanent high-pass).
- **Phrase memory**: two-stage, history-dependent release and gain freeze in pauses and breaths.
- **AUTO mode**: deterministic analysis of the voice that proposes and applies settings with
  hysteresis, never touching a control you have moved yourself.
- **Optional circuit-inspired colour** (FET-inspired, transformer-inspired), off by default and
  bit-exact when off.
- **149 authored factory presets** in 10 categories, plus user presets and favourites.
- **Clear metering**: input/output/gain-reduction meters and a scrolling view that shows each
  engine's contribution separately, including syllable and distance gains.
- **Real-time safe**: no allocations, locks or file access on the audio thread (enforced by tests,
  with every engine and the lookahead active); identical output for any host block size.

## How it works

```
 input ─► input gain ─┬───────────────────────────────────────────────► (delayed by the lookahead) ─► dry
                      │
          band analysis (TPT state-variable filters): very-low, plosive, body, sibilance, high, K-weighted
                      │
      ┌───────────────┼────────────────┬──────────────────┬─────────────────┐
  Phrase Memory   Articulation      Sibilance           Plosive        (context)
  activity, noise   detector         detector           detector
  floor, phrase        └── masks: remove each event from the detectors ──┘
  level, density                        │
      │       H Syllable-Synchronous Gain ─┐   G_pre = g_syllable + g_distance
      │       I Distance Compensation    ──┘   (dB, applied before the leveler)
      ▼                     │                          │
  Vocal Leveler  (RMS, soft knee, two-state         Peak Control (post-leveler domain,
  release memory, pause/breath freeze,              density-adaptive release, safety
  articulation relief, optional lift)               limiter referred to the real output)
      └──────────────────► Gain Coordinator ◄────────┘
             GR = soft budget(GR_leveler + GR_peak);  gain = Amount · (G_pre + lift − GR)
                      │
   audio path (delayed by the lookahead):
   gain × (input − de-ess bell cut − dynamic low shelf) ─► proximity shelf ─► colour ─► mix ─► output
```

Key design choices (full equations in [docs/DSP_MATHEMATICS.md](docs/DSP_MATHEMATICS.md)):

- **Protections act on the sidechain, not as extra gain reductions.** A detected pop or sibilant is
  removed from what the compressor *sees*; the removal is built as a complement of the opposite band,
  `(1 − m)·x + m·HP(x)`, so it can never boost any frequency.
- **Peak control is computed after the leveler's reduction**, so adding the two reductions in dB is
  exactly a serial chain with a shared detector — no double counting and no added latency. The
  syllable and distance gains are composed the same way, before the leveler.
- **Release depends on gain-reduction history**: a slow memory state charges only during sustained
  compression, giving a fast partial release followed by a slow one (the behaviour documented for
  optical levelers, obtained without modelling a photocell).
- **Gated leveling**: in pauses and breaths the release slows towards a 5 s drift, so the noise
  floor is not lifted (a principle known from broadcast AGCs, adopted here, not claimed as new).

## Syllable leveling and distance compensation (0.2)

**Syllable-Synchronous Gain.** Vocalic nuclei are detected causally on the body band with dB
hysteresis and voicing/breath/pop gates. Each syllable's level is the maximum of a K-weighted
short-term loudness proxy over its nucleus; it is compared with a robust recursive estimate of the
recent syllable levels (a sliding median was rejected: with alternating stress it flips between the
two levels and the syllables swap places). The syllable receives one gain — a fraction of its
deviation beyond the tolerance, limited by Max Boost / Max Cut and by a 20 dB noise margin — held
over the nucleus; between nuclei the gain returns to 0 dB, so consonants keep their own level and the
background is not modulated. At zero latency cuts start about 10 ms and boosts about 25 ms into a
syllable; with 20–40 ms of lookahead the gain is in place before the syllable reaches the output.

**Distance Compensation.** A level deficit against the talker's own close reference is compensated
unless vocal effort explains it. Two cues say "effort": the spectral tilt (a softer voice is darker:
the alpha ratio rises by 0.4–0.7 dB per dB of level with vocal effort, while a talker who moves away
from a cardioid gets brighter) and, since 0.2.1, the pitch (effort raises F0 by about 5 Hz per dB;
distance does not change it). Either cue is enough. Pitch comes from a deterministic YIN tracker
over periodic vowel nuclei and is not used in the Singing mode, where it follows the melody. The
cues are measured inside vowel nuclei; the tilt is cleaned of each band's noise floor; modulation
depth (room) is a secondary cue only. The gain follows a 0.6 s vowel-nucleus level, leaves deficits
below ~5 dB to the leveler, rises with the response time, falls four times faster, holds in pauses,
and is limited so that only a voice at least 12 dB above the noise floor is lifted and the lifted
noise stays 25 dB below the close voice. Since 0.3 a linear-prediction formant tracker labels each
vowel, and the tilt is compared with the talker's own typical tilt for that vowel: the vowel-to-vowel
spread (3.4 dB on real singers) no longer has to be averaged away, so the slow cues use 0.8 s of vowels
instead of 2 s.

## Breath, room and delivery (new in 0.3)

**Breath.** A breath is recognised relative to the talker: well below the vowels, above the room
noise, without pitch (YIN periodicity), not a sibilant or a pop, not attached to a vowel, longer than a
consonant and shorter than a whispered passage. The attenuation is applied after the leveler and goes
through the same lookahead hold as every other reduction, so with lookahead it is in place when the
breath reaches the output.

**Room Reduction.** The late reverberation is estimated from the signal heard 64 ms earlier with the
statistical exponential-decay model of Lebart, Boucher & Denbigh (2001) and removed by spectral
gains in an STFT (sqrt-Hann, 75 % overlap, ~11 ms frames, smoothed across time and frequency against
musical noise). The STFT runs inside the lookahead, so it needs LOOKAHEAD 20 ms or more and adds no
latency of its own; the analysis keeps the original signal. The reverberation time is estimated
blindly from free decays; a two-slope path reads the room correctly even with a close talker, whose
direct sound drops sharply at every offset.

**Delivery.** The meter follows ITU-R BS.1770-4 and EBU R128 (EBU Tech 3341 / 3342 test cases pass).
The loudness target measures the BS.1770 loudness of the signal before its gain on a 20 s sliding gated
window and moves the gain slowly, holding it in pauses and breaths. The true-peak limiter detects peaks
on a 4x grid with parabolic refinement and a near-Nyquist guard, applies a lookahead hold, and adds
about 2.3 ms of latency (reported to the host); it passes the signal bit-exactly while not reducing.

## Measured results

### Syllables and distance (M10, labelled synthetic material)

Equal-work rule: conventional compressors are calibrated to give the **same within-phrase syllable
spread** as AVDA (with 20 ms lookahead); then side effects are compared. Male speech, alternating
±4 dB stress plus 2 dB random variation per syllable:

| Processor (same output spread 2.06 dB, input 5.09 dB) | Adjacent-syllable difference ↓ | Gain variation inside a syllable ↓ | Consonant/vowel ratio change | Noise lifted in pauses ↓ |
|---|---|---|---|---|
| **AVDA syllable engine, 20 ms lookahead** | **1.75 dB** (from 8.05) | 0.12 dB | +1.85 dB | **−0.45 dB** |
| AVDA syllable engine, zero latency | 1.66 dB | 0.53 dB | +1.72 dB | −0.22 dB |
| Fast RMS compressor (5/60 ms, 4:1) | 2.90 dB | 0.34 dB | +4.47 dB | +4.60 dB |
| Fast peak compressor (1/60 ms, 4:1) | 2.78 dB | 0.05 dB | +3.55 dB | +5.45 dB |
| AVDA v0.1 leveler (Studio, 4:1) | 2.55 dB | 0.46 dB | +6.30 dB | +4.60 dB |

Female speech behaves the same way (adjacent difference 1.9 dB vs 2.9–3.1 dB, pauses −0.2 dB vs
+3.8–4.2 dB). Sung vocals (Singing-mode sensitivity 6 dB): spread 4.40 → 1.83 dB with 0.11 dB of gain
variation inside notes, against 0.66–1.09 dB for the compressors at the same spread.

Distance: the talker moves between 8 cm and 25 / 40 / 80 cm from a cardioid in a room with a 0.8 m
critical distance (first-order model: 1/r direct field with proximity effect, constant reverberant
field). Vocal effort: the same talker, always at 8 cm, speaks 5 / 8 / 12 dB more softly with the
spectral tilt of lower effort, either at the same pitch (the singing case) or with the pitch lowered
by 0.25 semitones per dB (speech; a deliberately conservative half of the slope reported in the
literature). *Effort leak* = fraction of a deliberate effort drop that is undone.

| Processor | Close − far level, 40 cm (in 15.6 dB) | 25 cm (in 13.1 dB) | 80 cm (in 19.3 dB) | Effort leak −5 / −8 / −12 dB, tilt only ↓ | … with the pitch change ↓ |
|---|---|---|---|---|---|
| **AVDA distance, Effort Guard 75 %** | **3.3 dB** | **1.9 dB** | 7.2 dB | **3 / 10 / 3 %** | **5 / 4 / 3 %** |
| AVDA distance, Effort Guard 100 % | 3.3 dB | 1.9 dB | 7.2 dB | 0 / 4 / 0 % | 1 / 1 / 0 % |
| AVDA distance, Effort Guard 0 % | 3.3 dB | 1.8 dB | 7.2 dB | 74 / 89 / 80 % | 84 / 92 / 79 % |
| Slow RMS compressor (50/1000 ms, 4:1), same average correction | 4.7 dB | 4.1 dB | 5.4 dB | 67 / 69 / 70 % | 69 / 71 / 71 % |
| *v0.2.1, Effort Guard 75 %* | *3.3 dB* | *1.7 dB* | *7.2 dB* | *15 / 7 / 15 %* | *23 / 4 / 7 %* |
| *v0.2.0, Effort Guard 75 %* | *3.2 dB* | *2.3 dB* | *6.8 dB* | *21 / 27 / 36 %* | — |

With an omnidirectional microphone (no proximity effect) the residuals at 40 / 80 / 25 cm are
1.4 / 4.6 / 1.8 dB (v0.2.1: 1.5 / 4.5 / 3.5 dB).

What this shows, honestly: the syllable engine evens syllables with far smaller side effects than
compressors at the same evenness (it does not lift pauses and changes the consonant/vowel balance
much less); at zero latency it deforms the start of a syllable more than with lookahead. The distance
engine recovers ~12 dB of a 15.6 dB drop and, since 0.3, keeps 90–97 % of a deliberate effort change
(95–97 % when the pitch changes too, as in speech), while a slow compressor flattens effort and
distance alike. At 80 cm the noise margin limits the correction by design, and in the pauses of
distant passages the room noise rises by the gain applied (11–12 dB here): limit *Max Gain* if that
matters, or reduce the room tail with *Room*. Full tables, ablations and limitations:
[Analysis/Reports/M10_REPORT.md](Analysis/Reports/M10_REPORT.md).

### Breath, room and delivery (M11, labelled synthetic material)

| Measurement | Result |
|---|---|
| Breaths, Breath 12 dB (zero latency / 40 ms lookahead) | −5.9 / −7.0 dB male speech, −7.6 / −9.6 dB female speech, −7.7 / −8.9 dB singing |
| Breaths, Breath 20 dB (zero latency / 40 ms lookahead) | −7.9 / −9.4 dB, −10.4 / −14.7 dB, −11.8 / −14.1 dB |
| Vowels, phrase endings, sibilants, aspiration, stop bursts | within 0.1 dB at every setting |
| Room tail after phrases, Room 100 % (talker at 8 / 40 / 80 cm from a cardioid, T60 0.45 s) | −9.5 / −5.6 / −3.2 dB (at 80 cm the tail sits near the room noise, which is left alone) |
| Vowels with Room 100 % | −0.3 to −0.6 dB (the model's small attenuation of steady sound) |
| Room in synthetic rooms, DRR 0 dB, T60 0.3 / 0.6 / 1.0 s (unit tests) | tails −7.5 / −10.1 / −9.9 dB, voice −0.3 / −1.3 / −2.4 dB, T60 estimate within 10 % |
| Loudness target −23 / −16 / −14 LUFS (Broadcast, true peak −1 dBTP; independent BS.1770 measurement) | −22.97…−22.98 / −16.10…−16.37 / −14.49…−15.06 LUFS |
| True peak with TRUE PEAK on (independent 4x reference) | −1.00 dBTP in every case |

The −14 LUFS target falls short on dynamic material because the true-peak limiter has to work hard
there (up to 5–8 dB of limiting); the target is open-loop by design. Full tables:
[Analysis/Reports/M11_REPORT.md](Analysis/Reports/M11_REPORT.md).

### Vocal events (M3, re-measured with v0.2.0: unchanged within 0.01 dB; with v0.2.1 and v0.3.0: identical)

Equal-work comparison on the labelled synthetic vocal corpus: every processor's threshold is
calibrated so that vowels receive **6.0 dB** of average gain reduction; then side effects are
compared. Baselines are conventional designs from the literature (peak, RMS, crest-factor
adaptive, dual release, dual front-end with gate freeze), RMS and dual front-end also with an 80 Hz
sidechain high-pass. Lower is better. "Best conventional" is the best value among all eight baseline
configurations (which one in brackets).

| Scenario | Metric | Best conventional | **AVDA** |
|---|---|---|---|
| Harsh sibilance (+3 dB) | extra gain reduction on sibilants | +0.20 dB (E) | **−1.59 dB** |
| Male speech | pop thump left in the output (pop residual) | −0.57 dB (E) | **−1.92 dB** |
| Female speech | pop residual | +0.96 dB (C) | **+0.03 dB** |
| Strong pops (+10…+18 dB) | pop residual | **−4.93 dB (C)** | −3.80 dB |
| Strong pops | broadband reduction during / voice ducked after the pop | +4.35 / +0.10 dB (C) | +1.15 / −0.30 dB |
| Male speech | noise lifted in pauses | **2.10 dB (E)** | 3.94 dB |
| Male speech | level standard deviation | **1.41 dB (B + HPF)** | 1.46 dB |

AVDA is clearly best at keeping harsh sibilance from pulling the voice down and at reducing ordinary
pops. On strong pops the crest-factor-adaptive baseline (C) removes more of the thump by compressing
the whole signal during the pop; AVDA removes less but with far less broadband reduction. In pauses
AVDA sits between fast compressors and slow levelers, a deliberate trade-off with level consistency
and phrase endings. Full report: [Analysis/Reports/M3_REPORT.md](Analysis/Reports/M3_REPORT.md).

*All numbers describe synthetic material. They are not a claim of perceptual superiority; listening
tests and real recordings are the next validation step.*

## Installation (Windows)

1. Download `ZYGOTE-COMP-v0.3.0-windows-x64-VST3.zip` from
   [Releases](https://github.com/ZygoteCode/ZYGOTE-COMP/releases).
2. Extract it and copy the whole **`ZYGOTE COMP.vst3`** folder to
   `C:\Program Files\Common Files\VST3\` (administrator rights required).
3. Rescan plug-ins in your host. The plug-in appears as **ZYGOTE COMP** by **ZygoteCode**
   (category *Fx | Dynamics*).

Requirements: Windows 10/11 64-bit and a VST3 host. The binary uses the static MSVC runtime, so no
redistributable is needed. It is not code-signed yet. A standalone application is also provided.
Sessions and presets saved with 0.1 open in 0.2 and sound exactly as before (every new engine
starts off). Sessions saved with 0.2.0 keep their learned distance reference; its pitch part is
learned at the next *LEARN CLOSE*. Sessions and presets from 0.2 open in 0.3 with Breath, Room
Reduction, the loudness target and TRUE PEAK off.

## Quick start

1. Insert ZYGOTE COMP on a vocal track.
2. Pick a **mode**. A click also loads the mode's recommended settings; **Ctrl+click** changes only
   the processing strategy and keeps your settings.
3. Lower **Threshold** until the **GR** meter shows 3–6 dB on loud phrases.
4. Use **Amount** to dose everything at once (0 % is fully transparent).
5. Uneven syllables? Turn up **Syllable**. A talker drifting away from the microphone? Turn up
   **Distance** (and press **LEARN CLOSE** while they are close). For the best syllable leveling set
   **LOOKAHEAD** to 20–40 ms.
6. Match levels with **Output**, or enable **AUTO GAIN** for loudness-matched comparisons.

Or enable **AUTO**, play 10–20 seconds of voice, and let it propose threshold, ratio, de-essing,
pop protection, lift and sidechain filtering.

## Operating modes

| Mode | Intended for | Strategy | Suggested syllable / distance |
|---|---|---|---|
| Natural | expressive voice, minimal intervention | slow detector, strong phrase memory, peak control as safety only | off |
| Studio | general use | balanced values on every engine | off |
| Intimate | close-miked speech | strong pop protection, full pause freeze, upward lift | Syllable 20 % |
| Broadcast | consistent speech | firm peak control, lift, full pause freeze | Syllable 30 %, Distance 40 % |
| Singing | sung vocals, sustained notes | slow detector that does not track vibrato, high memory | Syllable 15 %, Sensitivity 6 dB |
| Power Vocal | dense, upfront vocals | fast detector, tight peaks, no freeze | Syllable 25 % |
| Transparent | predictable control | soft-knee RMS compressor with every adaptive behaviour disabled | off |

## Controls

| Control | Function |
|---|---|
| Threshold | level (power dB) where leveling starts; a full-scale sine reads −3 dB |
| Amount | depth of every dynamic action (gain reduction, lift, de-essing, pop cut, syllable and distance gains) |
| Attack / Release | leveler time constants (63 % convention); Phrase Memory adds a slower second release stage |
| **Syllable** | fraction of the syllable-to-syllable level difference that is corrected |
| Target / Max Boost / Max Cut | where syllables meet (weak ↔ strong) and the limits of the per-syllable gain |
| Tolerance / Speed / Sensitivity / Context | natural contrast kept, transition time, syllable splitting, reference length |
| **Distance** | fraction of a distance-caused level drop that is restored |
| Max Gain / Response / Effort Guard / Proximity | gain limit, reaction time, protection of deliberate dynamics, low-end restoration |
| LEARN CLOSE / AUTO REFERENCE | fix the close reference now / return to automatic tracking |
| Lookahead | Off (zero latency) or 5–40 ms, reported to the host |
| **Breath** | lowers breaths by up to 20 dB (DYNAMICS page) |
| **Room** | late-reverberation reduction (DISTANCE page; needs LOOKAHEAD 20 ms or more) |
| **Loudness Target** | Off, −23, −19, −16 or −14 LUFS integrated (DELIVERY page) |
| **True Peak** / Ceiling | oversampled true-peak limiter at the end of the chain (about 2.3 ms of latency) and its ceiling in dBTP; never switched by presets |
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
at once and clears those overrides. AUTO never tries to infer gender, identity, emotion or words, and
it does not touch the syllable and distance controls.

## Presets

149 factory presets in ten categories: Spoken Voice, Singing, Microphone and Recording, Dynamic
Problems, Creative Processing, Broadcast and Loudness, Mode Starters, Utility, **Syllable and
Distance** (Even Syllables, Strong Syllables Down, Weak Syllables Up, Distance Rescue, Moving
Presenter, Lean-Back Podcast Guest, ...) and, new in 0.3, **Delivery and Room** (Podcast Delivery −16
LUFS, Podcast Mono File −19 LUFS, Streaming Voice −14 LUFS, Broadcast R128 −23 LUFS, Breath Tamer,
Audiobook Breath Control, Singer Breath Softener, Roomy Interview Rescue, Lecture Hall Voice, Home
Office Call). In 0.2 every existing preset received an explicit setting for the two 0.2 engines (on
where the source benefits, off for multi-voice buses, character presets, fixed-distance headsets and
phone audio); 0.3 leaves existing presets unchanged. Presets never switch LOOKAHEAD or TRUE PEAK (both
change latency): turn TRUE PEAK on yourself with a loudness target, and use LOOKAHEAD 20 ms or more
with the room presets. Each preset states its intended source, intended result and limitations (preset menu **…** →
*About this preset*). Presets assume vocals peaking around −10…−6 dBFS; adjust Threshold or Input to
your level. Presets never change the lookahead.

User presets are stored as versioned, human-readable JSON in `Documents\ZYGOTE COMP\Presets\User`.
The factory library is authored in [Presets/Authoring/factory_presets.py](Presets/Authoring/factory_presets.py)
and every preset is regression-tested (finite output, bounded gain reduction, plausible level,
bit-for-bit reproducibility).

## Technical specifications

| | |
|---|---|
| Format | VST3 (Windows x64), Standalone |
| Latency | 0 samples by default; with lookahead `round(ms × fs / 1000)` samples (e.g. 960 at 48 kHz for 20 ms), reported to the host |
| Channels | mono → mono, stereo → stereo (linked gain) |
| Sample rates | 44.1, 48, 88.2, 96, 176.4, 192 kHz |
| Parameters | 39 (state version 2; older sessions are migrated) |
| CPU (worst case: every engine and stage, 20 ms lookahead, stereo, one core of the development machine) | ~5.3–7.7 % at 44.1/48 kHz, ~12–13 % at 96 kHz, ~25 % at 192 kHz ([PERF_v0.3](Analysis/Reports/PERF_v0.3.md)); room reduction and true peak cost only while on |
| Loudness | ITU-R BS.1770-4 / EBU R128 meter (EBU Tech 3341 / 3342 cases pass), targets −23 / −19 / −16 / −14 LUFS, true-peak ceiling −9…0 dBTP |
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

- **126 automated tests** (Catch2): DSP primitives against analytic responses, baselines, AVDA
  invariants (bit-exact transparency at Amount 0, zero allocations, block-size invariance,
  stability on silence/DC/square waves/NaN), syllable equalisation, distance versus effort, pitch
  and formant tracking, breath control, room reduction and reverberation-time estimation, BS.1770
  meter (EBU Tech 3341 / 3342), true-peak limiter against a 32x reference, loudness target, noise
  margins, lookahead latency and exact delays, session migration, plug-in integration, preset
  regression, AUTO, and **hosting of the built VST3** through JUCE's VST3 host implementation.
- **Python measurement harness** driving the production DSP through the offline renderer
  `zygote_render`:

```powershell
uv venv .venv --python 3.11; uv pip install --python .venv\Scripts\python.exe numpy scipy matplotlib
.venv\Scripts\python.exe Analysis\Python\run_m2_baselines.py            # static curves, time constants
.venv\Scripts\python.exe Analysis\Python\run_m3_comparison.py           # AVDA vs baselines, ablation
.venv\Scripts\python.exe Analysis\Python\run_m10_syllable_distance.py   # syllables, distance, effort
.venv\Scripts\python.exe Analysis\Python\run_m11_v03.py                 # breath, room, delivery loudness
```

- Real-voice studies (`run_vocalset_effort.py`, `run_vocalset_guard.py`) read a local copy of VocalSet
  (CC BY 4.0), which is never committed.

- Tools: `zygote_perf` (CPU cost), `zygote_ui_snapshot` (renders the editor to PNG without a host).

## Project structure

```
Source/DSP/            JUCE-independent C++20 DSP library (all signal processing)
Source/PluginProcessor, PluginEditor, Parameters, Presets, UI, Utilities   plug-in side
Tools/                 offline renderer, CPU measurement, UI snapshot
Tests/                 unit, integration, preset regression, VST3 hosting tests
Analysis/Python/       measurement harness, synthetic labelled vocal corpus, room/effort models
Presets/               factory presets (JSON) and their authoring script
docs/                  research, mathematics, architecture, protocol, manual, roadmap, log
```

## Documentation

The engineering documentation is currently written in **Italian**:
[research report](docs/RESEARCH.md) (sources, reference hardware, component physics, DSP
literature, vocal acoustics, commercial landscape, validation methods, and the syllable / distance
research of 0.2), [DSP mathematics](docs/DSP_MATHEMATICS.md), [architecture](docs/ARCHITECTURE.md),
[measurement protocol](docs/MEASUREMENT_PROTOCOL.md), [user manual](docs/USER_MANUAL.md),
[roadmap](docs/DEVELOPMENT_ROADMAP.md), [development log](docs/DEVELOPMENT_LOG.md),
[changelog](CHANGELOG.md).

## Known limitations

- Everything is tuned and measured on synthetic material (the effort cues were also checked on real
  singers); tuning on licensed real speech recordings and listening tests are pending.
- Without lookahead the first instants of a transient faster than the attack can exceed Peak
  Ceiling, and the gain of a weak syllable arrives after the start of the syllable.
- Syllable leveling follows vowel nuclei, not words: very fast, fused syllables are grouped; in
  singing use Sensitivity 6 dB or vibrato splits long notes.
- Distance compensation alone does not remove room reverberation (Room Reduction lowers the tail,
  with LOOKAHEAD 20 ms or more, but cannot make a far voice dry); in noisy rooms the noise margin
  limits the correction of very distant voices and the room noise in distant passages rises with the
  gain; at the default Effort Guard (75 %) 3–10 % of a deliberate effort drop is still undone in the
  measurements; in speech intonation also moves pitch, so a passage that is both lower and softer
  counts as effort; in singing a register change can look like an effort change, and on 20 real
  singers (long notes, Singing mode) a real effort change kept 96 % of its drop but a pure level drop
  was compensated only by about a third (37 %) — use the Singing mode, a lower Effort Guard or LEARN
  CLOSE for singers who move; on
  narrow-band (telephone) audio only the pitch cue works; distance changes that cost less than about
  5 dB are left to the leveler.
- Pops whose energy lies almost entirely above 60 Hz are detected less reliably.
- Breath: breaths made of narrow-band (whistling) noise read as voiced and are left alone; at high
  settings the tail of a weak word-initial fricative longer than ~100 ms can be lowered slightly.
- The loudness target is open-loop: when it needs heavy true-peak limiting the result falls slightly
  short. The room-reduction STFT and the true-peak limiter raise the CPU cost while they are on.
- Windows only for now; the binary is not code-signed.

## License

ZYGOTE COMP is free software licensed under the **GNU Affero General Public License v3.0**
(`AGPL-3.0-only`), see [LICENSE](LICENSE). It is built with JUCE 9 under the AGPLv3 option of JUCE's
dual licence. Third-party components and trademarks: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

VST is a registered trademark of Steinberg Media Technologies GmbH. LA-2A, 1176, dbx and SSL are
trademarks of their respective owners and are cited in the documentation only as engineering
references; ZYGOTE COMP is not affiliated with, endorsed by, or an emulation of any of them. Product
names cited in the research notes (e.g. Waves Vocal Rider, iZotope, Melodyne, Auphonic, WebRTC) are
used only to describe publicly documented prior art.
